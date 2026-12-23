//
// ssTurbineBoostSubsystem.cpp -- the turbine boost subsystem module of the original: the record's
// constructor, its guarded accessors, bindBooster, the booster type registry with its find-or-create,
// and the unit's static initialiser.
//
#include <ssSubsystemQueries.h>
#include <simBase.h>
#include <new.h>
#include <ssSubsysSensor.h>
#include <ssLocoState.h>
#include <ssSubsystemState.h>
#include <ssSubsystemAccessors.h>
#include <ssSubsystemRecords.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleClass.h>
#include <datPlugin.h>

// initSubsystemRecord: three members = 0 ; a byte = 0.
//@WRITTEN 0x0040edc8 SSVehTurbineBoostRecord::SSVehTurbineBoostRecord
SSVehTurbineBoostRecord::SSVehTurbineBoostRecord()
{
   typeRow = 0;
   damageEntry = 0;
   level = 0.0f;
   boostActive = 0;
}

//---------------------------------------------------------------------------------------------
// Flip the booster through the guarded setter and answer the state it ended in.
// Nothing in the image calls it.
//@WRITTEN 0x0040eddc SSTurbineBoostRecord::toggleActive
bool SSTurbineBoostRecord::toggleActive()
{
   setActiveGuarded( !boostActive );
   return boostActive;
}

//=============================================================================================
//
//   SSTurbineBoostRecord::setActiveGuarded   41 code + 0 align + 0 pool = 41 real bytes
//
//=============================================================================================
//
// Every exit is a plain return and the function has no return value -- a refusal is
// indistinguishable, from the caller, from a success.  DO NOT ADD A bool.
//
void SSTurbineBoostRecord::setActiveGuarded( bool state )
{
   // NO definition bound: do nothing at all -- not even record the request.
   if( !typeRow )
      return;

   // Already in the requested state: nothing, and in particular the charge test below
   // is NOT run.  A caller that re-asserts `on` every tick does not re-check the charge.
   if( state == boostActive )
      return;

   // The charge test is reached only on a turn-ON; turning off is unconditional.  A NaN charge
   // is refused (the test is false for it) and a charge equal to the demand is permitted.
   if( !boostActive && !( level >= typeRow->drainRate ) )
      state = false;

   boostActive = state;
}

//=============================================================================================
//
//   SSTurbineBoostRecord::locoSubsystemPerformanceFactor   48 code + 0 align + 4 pool = 52 real bytes
//
//=============================================================================================
//
// Measured pool: 1.0f, and it is the ONLY constant in the function:
// the same dword serves the early-out, the subtraction and the addition.  Three uses, one literal.
//
// This is the cluster-C record and the guard is not cluster B's.  It tests the definition
// the definition and the active BYTE, and it never looks at the entry or at the destroyed flag.
// The byte-wide compare against zero is what fixes the active flag as a byte here.
//
float SSTurbineBoostRecord::locoSubsystemPerformanceFactor()
{
   const SSTurbineBoostRecord *rec = this;
   const BoosterDefinition *const def = rec->typeRow;

   if( !def || rec->boostActive == 0 )
      return 1.0f;

   // In the instruction order: (def[0xb4] - 1.0f), times the entry's
   // scalar, times the record's own rate (invMaxHits) -- invMaxHits, NOT level: this record carries its
   // charge and its precomputed rate.  Then + 1.0f.
   return ( ( ( def->performanceScale - 1.0f )
              * rec->damageEntry->curHits )
            * rec->invMaxHits )
          + 1.0f;
}

//---------------------------------------------------------------------------------------------
// A guarded divide that
//---------------------------------------------------------------------------------------------
//
// Quoted as bytes because a pool constant written down as a number is a number somebody already
// believed.
float SSTurbineBoostRecord::turbineBoostLevelOverDef()
{
   const SSTurbineBoostRecord *rec = this;

   // A null test, then a float compare against a pool constant.
   //
   // The two guards share one exit and the sharing is the behaviour.  An unbound definition
   // and a divisor of exactly 0.0f both return 0.0f and are indistinguishable to the caller.
   // Writing this as two separate returns would be the same program; writing it as ONE test that
   // happens to cover both -- e.g. leaving out the null check because "the divisor would fault
   // anyway" -- is not.
   //
   // The compare is FALSE when unordered, so a NaN divisor takes the 0.0f
   // arm as well.  That falls out of the encoding and is not a separate test.
   if( !rec->typeRow || rec->typeRow->capacity == 0.0f )
      return 0.0f;

   // Load the numerator, divide by the definition's capacity, return.  The numerator is the RECORD's own level.
   return rec->level / rec->typeRow->capacity;
}

//=============================================================================================
//
//   SSTurbineBoostRecord::drainSubsystemCharge   63 code + 1 align + 4 pool = 68 real bytes
//
//=============================================================================================
//
// Measured pool: 0.0f.
//
// The float is spilled and the register slots stay empty -- the callee pops the operand, which is
// read from the stack.  That is the -pr float rule and it is why this declaration cannot be
// "tidied" into taking the delta in a register.
void SSTurbineBoostRecord::drainSubsystemCharge( float delta )
{
   SSTurbineBoostRecord *rec = this;
   const BoosterDefinition *const def = rec->typeRow;

   // No definition: return without even running the floor test.  A this
   // with a negative charge and no definition is left negative.
   if( !def )
      return;

   // An inactive subsystem skips the drain -- and falls through to the floor test
   // anyway, which is how a this that went negative while active is shut down on a later tick.
   if( rec->boostActive != 0 )
   {
      // `fsubr` IS `mem - st(0)`.  st(0) holds def[0xbc]*delta and
      // the memory operand is the charge, so this is charge - demand*dt and NOT demand*dt - charge.
      rec->level =
         rec->level
         - ( def->drainRate * delta );
   }

   // A NaN charge fails the `>= 0.0f` test, so it takes the shut-off arm.
   if( !( rec->level >= 0.0f ) )
   {
      // The call comes first and the zero second, so the callee sees the negative charge.
      // It changes nothing today -- the state passed is 0, the always-permitted arm, which never
      // reads the charge -- but zeroing first would be a latent behavioural difference and is not
      // a tidier spelling of the same thing.
      rec->setActiveGuarded( 0 );

      // An integer store of zero, not an
      // a float store of 0.0f.  The same 32 bits either way; recorded because the instruction is not the
      // one a float assignment produces.
      rec->level = 0.0f;
   }
}

VectorPtr<BoosterDefinition*> gSsBoosterRegistry;                        // newBooster's rows (boosterFindOrCreate)

//@WRITTEN 0x0040eecc SSTurbineBoostRecord::bindBooster
void SSTurbineBoostRecord::bindBooster( Int32 key, Damage::Component *entry, Reactor *state )
{
   typeRow = 0;
   damageEntry = 0;
   for( Int32 i = 0; i < gSsBoosterRegistry.size(); i++ )
      if( key == gSsBoosterRegistry[ i ]->id )
      {
         typeRow = gSsBoosterRegistry[ i ];
         damageEntry = entry;
         if( damageEntry && damageEntry->maxHits > 0.0f )
            invMaxHits = 1.0f / damageEntry->maxHits;
         level = typeRow->capacity;
         state->addCallbackEntry( &level, 0, typeRow->capacity, typeRow->rechargeRate );
         break;
      }
}

// The key comes in by register and the registry is the row type's own global.
// The scan re-reads count and array on every pass; the new row is built in line by its head
// constructor (flagged as a booster, a null allocation appends the null) and appended by Vector::push_back.
//@WRITTEN 0x0040ef70 boosterFindOrCreate
void *boosterFindOrCreate( Int32 key )
{
   for( Int32 i = 0; i < gSsBoosterRegistry.size(); i++ )                 // count re-read
      if( key == gSsBoosterRegistry[ i ]->id )
         return gSsBoosterRegistry[ i ];

   BoosterDefinition *rec = new BoosterDefinition;
   gSsBoosterRegistry.push_back( rec );
   return rec;
}
