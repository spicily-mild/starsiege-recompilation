//
// ssVehicleParts.cpp -- the sub-objects the original Vehicle constructor builds in
// place.  See inc/ssVehicleParts.h for the layouts and what is NOT modelled, and
//
// ssNanoRepairRecord.cpp -- the nano repair subsystem module of the original: its series (the
// armour query only), the record constructor, the charge consumption, bindRepair, the repair type registry
// with its find-or-create, and the unit's static initialiser.
//
#include <ssSubsystemQueries.h>
#include <ssVehicleParts.h>
#include <simBase.h>
#include <new.h>
#include <aiBayesNet.h>
#include <ssSubsysSensor.h>
#include <ssSubsystemState.h>
#include <ssSubsystemRecords.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleClass.h>
#include <datPlugin.h>
#include <simDamageEv.h>
#include <ssDamageEntries.h>


//---------------------------------------------------------------------------------------------
// Construct the nanoRepair record.
//
// The ghidra name is wrong about the body.  It is not a no-op; it is four stores.
//
//     It stores zero in three dwords and 1 in a byte flag, then returns the record.
//
// No disagreement.
//
// `level` is never written, and that is the finding worth carrying out of this function.
// This one does not touch level at all, so a freshly constructed nanoRepair record holds whatever
// the allocator left there. Whether the component binder is required to write it before anything
// Reads it is not established. The transcription reproduces the omission rather than papering over
// it, and states it here instead.
//
// The flag byte IS SET TO 1, and what it enables is not recovered.  It is a byte store, not a
// dword; writing 1 as an Int32 would also clear the three bytes after it, which the original code does not.
//
//@WRITTEN 0x004101f4 SSNanoRepairRecord::SSNanoRepairRecord
SSNanoRepairRecord::SSNanoRepairRecord()
{
   typeRow = 0;
   damageEntry = 0;
   enabled = 1;                  // a BYTE
   invMaxHits = 0;

   // `level` is deliberately not written.  See above.  Do not "fix" this.
}

//---------------------------------------------------------------------------------------------
// tryConsumeSubsystemCharge, `ret 0x8`.
// The record is the vehicle's nanoRepair record; the Damage object and the vehicle arrive as hidden
// arguments, delta is parameter 4 (pushed first) and the out flag parameter 5.
//
// It returns false on every path.  The two
// early outs and the tail all return zero.  The caller's two setMaskBits(4)
// tests on the result therefore never fire from here; only the out flag matters.
//
//     *flag = 0                          ; before any return
//     definition == 0 || enabled byte == 0 || entry == 0 -> return 0
//     amount > entry's current level -> return 0   (the compare continues on NaN)
//     SimDamageEvent on the stack: type 0x433,
//             projectileId -1, motion vector 0, origin 0, team 0 -- the tree's
//             constructor, member for member (inc/ssAreaDetach.h:66) -- then collisionInfo
//             0, damageValue = amount, damageType 6 (SimDamageEvent::Internal).
//             a global is zeroed in the middle of the stores (ssEntryBudgetLeftOver).
//     vehicle->processEvent( &ev )
//     damage's virtual( damage, entry, 0, left, 0, 1 )   ; pushes: left, 0, 1
//     *flag = ( sumActiveMountDrain( damage ) != before )
//
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00410208 SSNanoRepairRecord::tryConsumeSubsystemCharge
bool SSNanoRepairRecord::tryConsumeSubsystemCharge( ESDamage *damage, Vehicle *vehicle,
                                    float delta, UInt8 *outFlag )
{
   *outFlag = 0;

   if( typeRow == 0 || enabled == 0 || damageEntry == 0 )
      return false;

   UInt32 before = damage->packRegionDamageStates();

   float amount = typeRow->repairRate * delta
                * damageEntry->curHits * invMaxHits;
   if( amount > damageEntry->curHits )
      return false;

   SimDamageEvent ev;
   ev.damageType    = SimDamageEvent::Internal;
   ev.damageValue   = amount;
   ev.collisionInfo = 0;
   ssEntryBudgetLeftOver = 0.0f;
   vehicle->processEvent( &ev );

   Damage::Component *entry = damageEntry;
   float left = amount - ssEntryBudgetLeftOver;
   damage->apply( entry, 0, left, 0, 1 );

   *outFlag = ( damage->packRegionDamageStates() != before );
   return false;
}

VectorPtr<RepairModDefinition*>        gSsRepairRows;

//@WRITTEN 0x0041032c SSNanoRepairRecord::bindRepair
void SSNanoRepairRecord::bindRepair( Int32 key, Damage::Component *entry, Reactor *state )
{
   typeRow = 0;
   damageEntry = 0;
   for( Int32 i = 0; i < gSsRepairRows.size(); i++ )
      if( key == gSsRepairRows[ i ]->id )
      {
         typeRow = gSsRepairRows[ i ];
         damageEntry = entry;
         if( damageEntry && damageEntry->maxHits > 0.0f )
            invMaxHits = 1.0f / damageEntry->maxHits;
         else
            invMaxHits = 1.0f;
         state->addCallbackEntry( &level, &enabled, 0.0f, typeRow->drainRate );
         break;
      }
}

// the twin of findOrCreateBatteryTypeRow with a 0xbc-byte row.
//@WRITTEN 0x004103cc findOrCreateRepairTypeRow
RepairModDefinition *findOrCreateRepairTypeRow( Int32 key )
{
   for( int i = 0; i < gSsRepairRows.size(); i++ )
      if( key == gSsRepairRows[ i ]->id )
         return gSsRepairRows[ i ];
   RepairModDefinition *row = new RepairModDefinition;
   gSsRepairRows.push_back( row );
   return row;
}
