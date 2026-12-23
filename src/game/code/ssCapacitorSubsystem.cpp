//
// ssCapacitorSubsystem.cpp -- the capacitor (shield reserve) subsystem module of the original: the
// record's constructor, the reserve clamp and gauge, the overdraw draw, bindCapacitor, the capacitor type registry
// with its find-or-create, the generator the overdraw draws from, and the unit's static
// initialiser (the registry, then the generator).
//
#include <ssSubsystemQueries.h>
#include <simBase.h>
#include <new.h>
#include <aiBayesNet.h>
#include <ssSubsysSensor.h>
#include <ssLocoState.h>
#include <ssSubsystemState.h>
#include <ssSubsystemAccessors.h>
#include <ssSubsystemRecords.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleClass.h>
#include <datPlugin.h>
#include <simDamageEv.h>
#include <m_random.h>
#include <ssRandomScale.h>

// The draw the original compiler inlines at each site: call getInt ; low = result ; high = 0 ; widened as an unsigned 64-bit integer ;
// times 2^-32 ; times a local 1.0f ; plus 0.0f.  The 1.0f is a stack local stored as an immediate, not a pool.  Each of the
// three modules that draw (capacitor, ECM, thermal) carries its own copy, as the original's did.
static inline float unitDraw( Random &g )
{
   float one = 1.0f;
   return (double) (UInt32) g.getInt() * SS_RANDOM_UNIT_F * one + 0.0f;
}

// initScaledRecordWithUnitFactor: three members = 0 ; the last = 1.0f.
//@WRITTEN 0x0040f4e8 SSVehScaledRecord::SSVehScaledRecord
SSVehScaledRecord::SSVehScaledRecord()
{
   typeRow = 0;
   damageEntry = 0;
   level = 0.0f;
   invMaxHits = 1.0f;
}

//---------------------------------------------------------------------------------------------
// Clamp the reserve to its computed capacity, IN place.
//---------------------------------------------------------------------------------------------
//
// The capacity product is computed twice and the second computation uses the opposite
// It is written twice here on purpose.  Hoisting it into a local is a different program at the x87
// rounding level: the original code lets the first product be rounded to 32 bits by the compare, which
// takes it from memory, and then recomputes from scratch, and this file does not claim the
// difference is unobservable.  It is the tidier story, and the tidier story is the usual shape of
// a wrong transcription.
//
void SSScaledRecord::clampReserveToCapacity()
{
   SSScaledRecord *rec = this;
   // component[0x1c] * rec[0x0c] * def[0xb4], compared against rec[0x00].
   //
   // A `>=` test: an exactly-equal reserve is not rewritten.  The compare is
   // capacity-vs-current, so the branch is taken when capacity >= current, i.e. when there is
   // nothing to clamp.
   if( !( rec->damageEntry->curHits
          * rec->invMaxHits
          * rec->typeRow->capacity
          < rec->level ) )
      return;

   // Recomputed, not reused.  See the block comment above.
   rec->level =
        rec->damageEntry->curHits
      * rec->invMaxHits
      * rec->typeRow->capacity;
}

VectorPtr<CapacitorDefinition*> gSsCapacitorRegistry;                    // newCapacitor's rows (capacitorFindOrCreate)

//---------------------------------------------------------------------------------------------
// The three file-STATIC generators.  Each is a Random built by a static initialiser with the seed
// 0x8377, and each is read by exactly one function (tools/find_imm.py: two sites apiece plus the
// initialiser):
//     Initialiser  the same, seed 0x8377
//     Initialiser  the same, seed 0x8377
// The seed is the original one, so the sequences start where the original ones do -- unlike
// unlike, whose seeder is untraced.  The initialiser looks like two tVector
// constructors, but its second half is this
// Random (Random::Random, not tVector<void*>::tVector).
//---------------------------------------------------------------------------------------------
Random gSSCapacitorReserveRandom;     // drawFromSubsystemReserve

//---------------------------------------------------------------------------------------------
// drawFromSubsystemReserve -- 293 code + 15 pool = 308 real bytes, `ret 0x8`.
// The reserve record, the level slot and the vehicle arrive in registers; scale (parameter 4)
// and the manager flag (read as a BYTE) are on the stack.
//
//     definition == 0 || item == 0 -> return 1
//     40f554  clampReserveToSubsystemCapacity( rec )          ; for its side effect
//     40f559  rec[0] + *slot > scale (else branch when not greater) ->
//                 rec[0] = rec[0] - ( scale - *slot ) ; *slot = scale
//             else *slot = rec[0] + *slot ; rec[0] = 0          ; an integer store of 0
//     40f57f  byte flag == 0 -> return 1
//             draw >= def[0xbc] -> return 1
//     40f5c7  SimDamageEvent: collisionInfo 0, damageValue = -( *slot + rec[0] ) * 0.3f,
//             damageType 6 ; vehicle->processEvent( &ev )
//     40f63e  *slot = 0 ; rec[0] = 0 ; return 0
//
// Pools: 2^-32, 0.0f, 0x3e99999a = 0.3f.
//
// The return value is al: 1 on the two early exits, 0 after the damage
// event.
//---------------------------------------------------------------------------------------------
// (kSSSSReserveDamageScale = 0.3f is now a literal at its use, so it lands in the function's own pool.)

//@WRITTEN 0x0040f530 SSScaledRecord::drawFromSubsystemReserve
// Codegen notes (r427s, measured): the level slot is read through `levelSlot` itself.  A second local
// (`float *slot = levelSlot`) makes bcc32 keep both and spill a register, so the original frame (0x5c) and the
// original early zero tests of the reserve are lost.  The two draw tests are ONE `&&` condition so the original
// layout appears: both late `return true` exits share the single return, and the vehicle's
// processEvent call is inline.
bool SSScaledRecord::drawFromSubsystemReserve( float *levelSlot, Vehicle *vehicle,
                                   float scale, Int32 isManagerOne )
{
   if( typeRow == 0 || damageEntry == 0 )
      return true;

   clampReserveToCapacity();

   if( level + *levelSlot > scale )
   {
      level = level - ( scale - *levelSlot );
      *levelSlot = scale;
   }
   else
   {
      *levelSlot = level + *levelSlot;
      level = 0.0f;
   }

   if( (UInt8) isManagerOne != 0
       && unitDraw( gSSCapacitorReserveRandom )
          < typeRow->overdrawDamageChance )
   {
      SimDamageEvent ev;
      ev.damageValue   = -( *levelSlot + level ) * 0.3f;
      ev.damageType    = SimDamageEvent::Internal;
      ev.collisionInfo = 0;
      vehicle->processEvent( &ev );

      *levelSlot = 0;
      level = 0.0f;
      return false;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The gauge fraction -- clamp first, then divide.
//---------------------------------------------------------------------------------------------
//
// The call is made for its side effect and the numerator is read after it.
// A transcription that loads rec[0x00] before the call, or that treats the clamp as a pure
// function of the record, returns a ratio above 1.0 in exactly the case the clamp exists for.
// That is the one thing a summary of this function loses.
float SSScaledRecord::drawSubsystemGaugeIfActive()
{
   SSScaledRecord *rec = this;
   const CapacitorDefinition *def = rec->typeRow;

   // Both refusals fall into the same exit AND return 0.0f.  Note
   // this one branches on equality with 0.0f where the twin guard branches on inequality:
   // same meaning, opposite encoding, and worth not "unifying".
   if( !def || def->capacity == 0.0f || !rec->damageEntry )
      return 0.0f;

   rec->clampReserveToCapacity();

   // The definition pointer is re-read after the call rather than reused from
   // that register.  Nothing in the callee writes it, so this is a codegen artefact -- recorded because
   // it is the shape a reader mistakes for "the callee may rebind the definition".
   def = rec->typeRow;

   return rec->level / def->capacity;
}

//@WRITTEN 0x0040f6a8 SSScaledRecord::bindCapacitor
void SSScaledRecord::bindCapacitor( Int32 key, Damage::Component *entry, Reactor *state )
{
   typeRow = 0;
   damageEntry = 0;
   invMaxHits = ( entry && entry->curHits > 0.0f ) ? 1.0f / entry->maxHits : 1.0f;
   for( Int32 i = 0; i < gSsCapacitorRegistry.size(); i++ )
      if( key == gSsCapacitorRegistry[ i ]->id )
      {
         typeRow = gSsCapacitorRegistry[ i ];
         damageEntry = entry;
         level = typeRow->capacity;
         state->addCallbackEntry( &level, 0, typeRow->capacity, typeRow->rechargeRate );
         break;
      }
}

//@WRITTEN 0x0040f74c capacitorFindOrCreate
void *capacitorFindOrCreate( Int32 key )
{
   for( Int32 i = 0; i < gSsCapacitorRegistry.size(); i++ )
      if( key == gSsCapacitorRegistry[ i ]->id )
         return gSsCapacitorRegistry[ i ];

   CapacitorDefinition *rec = new CapacitorDefinition;                      // size 0xc0
   gSsCapacitorRegistry.push_back( rec );
   return rec;
}
