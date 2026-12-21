//
// ssCloakSubsystem.cpp -- the cloak subsystem module of the original: its full series (armour,
// control axis, ECM and thermal pairs, run timer), the cloak effect timing and drain functions, the record's constructor,
// the definition binder, bindCloak, the cloak type registry with its find-or-create, and the unit's
// static initialiser.
//
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simBase.h>
#include <new.h>
#include <stdlib.h>
#include <aiBayesNet.h>
#include <ssSubsysSensor.h>
#include <ssSubsystemState.h>
#include <ssSubsystemRecords.h>
#include <ssSubsystemEnable.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleClass.h>
#include <datPlugin.h>

// (pool 0.5f). FALSE
// with no type, and false until half a second has passed since the stamp; a NaN is false too
// (the `>=` skip is not taken), which `<` reproduces.
//@WRITTEN 0x00410a60 SSVehicleCloakRecord::markSubsystemDueAfterHalfSecond
bool SSVehicleCloakRecord::markSubsystemDueAfterHalfSecond( float now )
{
   if( this->typeEntry == 0
       || now - this->armStamp < 0.5f )
      return false;
   this->engageDelayElapsed = 1;
   return true;
}

//---------------------------------------------------------------------------------------------
// maybeTriggerRandomEffect -- 171 code + 1 pad + 4 pool = 176 real bytes, `ret 0x4`.
// The record is the vehicle's cloak record, the vehicle arrives as a hidden argument, and the manager's time is the parameter.
//
//     definition == 0 -> ret
//     enabled byte == 0 -> ret
//     effect byte == 0 -> setEffectFlagAndPlay( vehicle, 0 ) ; ret
//     timer-armed byte != 0 ->
//                 time > the timer's end (the compare skips on NaN) -> clear the byte ;
//                                                          setEffectFlagAndPlay( vehicle, 1 )
//                 ret                            ; either WAY: the random arm is not reached
//             level = the entry's current level * the record's scale  ; stored to a float local
//             level > the definition's limit -> ret
//             roll > _ftol( (level - 1.0f) * the record's factor ) + 100  -> setEffectFlagAndPlay( v, 0 )
//
// Pool = 0x3f800000 (1.0f).  _ftol truncates toward zero, which is what the (Int32)
// cast does under Borland (ssTankLoco.cpp:59).  The order is rand first, then the float chain.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00410a90 SSVehicleCloakRecord::maybeTriggerRandomEffect
void SSVehicleCloakRecord::maybeTriggerRandomEffect( Vehicle *vehicle, float managerTime )
{
   SSVehicleCloakRecord *cloak = this;

   if( cloak->typeEntry == 0 )
      return;
   if( cloak->engageDelayElapsed == 0 )
      return;

   if( cloak->drainSatisfied == 0 )
   {
      vehicle->setEffectFlagAndPlay( 0 );
      return;
   }

   if( cloak->clearedOnArm != 0 )
   {
      if( managerTime > cloak->effectDeadline )
      {
         cloak->clearedOnArm = 0;
         vehicle->setEffectFlagAndPlay( 1 );
      }
      return;
   }

   const Damage::Component *entry = cloak->component;
   if( entry == 0 )
      return;

   float level = entry->curHits * cloak->invMaxHits;
   if( level > cloak->typeEntry->dropRollLevel )
      return;

   if( ( rand() % 100 ) > (Int32) ( ( level - 1.0f ) * cloak->invRollScale ) + 100 )
      vehicle->setEffectFlagAndPlay( 0 );
}


// PUSH order, then
// the 0 is pushed first (cap, the callee's third word) and the rate second -- the same
// left-to-right rule inc/ssSubsystemState.h:253 records.  The sink is the SLOT of the
// vehicle's reactor and is handed on as the state block.
//@WRITTEN 0x00410b40 SSVehicleCloakRecord::setEffectCallbackRegistered
void SSVehicleCloakRecord::setEffectCallbackRegistered( UInt8 on, Reactor *sink )
{
   if( on )
   {
      sink->addCallbackEntry( &this->drainLevel,
                          &this->drainSatisfied,
                          0.0f, effectDrainRate( sink ) );
      return;
   }
   sink->removeCallbackEntry( &this->drainLevel );
}

// A 3-float pool (0.0f, 1.0f, 2.0f).  It returns the drain rate in ST(0).
// rate = 1.1 * (the sink's type's limit, or 0), and
// when the record's level is above its type's limit the rate is scaled by 1 + (2*(v/limit - 1))^2.
// A NaN comparison does not scale (`>` is false for a NaN).
//@WRITTEN 0x00410b78 SSVehicleCloakRecord::effectDrainRate
float SSVehicleCloakRecord::effectDrainRate( Reactor *sinkSlot )
{
   float k    = 1.1f;
   float base = ( sinkSlot->type != 0 )
              ? sinkSlot->type->outputRate
              : 0.0f;
   float rate = k * base;

   // The vehicle's mass above the cloak row's limit (drainLimit) raises the drain.
   if( this->bind.mass > this->typeEntry->drainLimit )
   {
      float t = ( this->bind.mass / this->typeEntry->drainLimit
                  - 1.0f ) * 2.0f;
      rate = ( t * t + 1.0f ) * rate;
   }
   return rate;
}

// `ret 4`: the time is a stack argument.
//@WRITTEN 0x00410c00 SSVehicleCloakRecord::armEffectUnlessSuppressed
void SSVehicleCloakRecord::armEffectUnlessSuppressed( float now )
{
   if( this->armSuppressed != 0 )
      return;
   this->engageDelayElapsed = 0;
   this->clearedOnArm       = 0;
   this->armStamp           = now;
}

//---------------------------------------------------------------------------------------------
// ssClearCloakSubsystemRecord / 12 instructions, ending.
// That name is wrong: there is no array, no group index
// and no weapon reference in the routine, and the Vehicle's cloak record is the one it clears. one call site:
// this file's constructor.
//
//
// No derive call, and the reason is structural rather than an omission: the cloak record has no
// cached rate fields for a derive to fill.  Its three reciprocals are written
// by the entry binder and by nothing else, and this routine does not clear them either.
//
// The order is the original order even though every store is a zero and none of them can interact.
// Kept because this is a transcription, and reordering it would make the next reader compare a
// listing against a body that does not match it.
//
//@WRITTEN 0x00410c1c SSVehicleCloakRecord::SSVehicleCloakRecord
SSVehicleCloakRecord::SSVehicleCloakRecord()
{
   typeEntry    = 0;
   bind.present = 0;
   component    = 0;
   effectDeadline         = 0.0f;
   clearedOnArm = 0;
   armSuppressed = 0;
   armStamp         = 0.0f;

   // NOT cleared, and the original does not clear them either: a dword and an eight-byte run (no writer
   // anywhere in the image), bind.mass, bind.def, invMaxHits,
   // invDefBC, invRollScale, alignPadC.
}

//---------------------------------------------------------------------------------------------
// It is not a no-op: it writes three fields.
//
//
// Its one call site is the NEXT statement after the other's, in the same function, with the same
// two arguments recomputed identically:
//
//
// And there is no derive call.  The other one ends in one and this does not; the record it writes has
// no cached rate fields for a derive to fill.  Do not "fix" that by adding one.  See the header for
// why this is a different record type and not the same one shifted by four bytes.
//
//---------------------------------------------------------------------------------------------
void SSVehicleCloakRecord::bindSubsystemDefinition( float totalMass,
                                const VehicleDefinition *def )
{
   bind.present = 1;
   bind.mass    = totalMass;
   bind.def     = def;

   // NO derive.  The original routine returns here.
}

VectorPtr<CloakDefinition*>         gSsCloakRows;

//@WRITTEN 0x00410c50 SSVehicleCloakRecord::bindCloak
void SSVehicleCloakRecord::bindCloak( Int32 key, Damage::Component *entry )
{
   typeEntry = 0;
   component = 0;
   invMaxHits = 0;
   for( Int32 i = 0; i < gSsCloakRows.size(); i++ )
      if( key == gSsCloakRows[ i ]->id )
      {
         typeEntry = gSsCloakRows[ i ];
         component = entry;
         if( component && component->maxHits > 0.0f )
            invMaxHits = 1.0f / component->maxHits;
         if( typeEntry->defBC > 0.0f )
            invDefBC = 100.0f / typeEntry->defBC;
         else
            invDefBC = 1.0e8f;
         if( typeEntry->rollScale > 0.0f )
            invRollScale = 100.0f / typeEntry->rollScale;
         else
            invRollScale = 1.0e8f;
         break;
      }
}

// the twin of findOrCreateBatteryTypeRow with a 0xc8-byte row.
//@WRITTEN 0x00410d30 findOrCreateCloakTypeRow
CloakDefinition *findOrCreateCloakTypeRow( Int32 key )
{
   for( int i = 0; i < gSsCloakRows.size(); i++ )
      if( key == gSsCloakRows[ i ]->id )
         return gSsCloakRows[ i ];
   CloakDefinition *row = new CloakDefinition;
   gSsCloakRows.push_back( row );
   return row;
}
