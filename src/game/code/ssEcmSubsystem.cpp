//
// ssEcmSubsystem.cpp -- the ECM subsystem module of the original: its series (the armour query and
// the ECM pair only), the record's constructor, setEnabledState and the proximity tick, bindEcm, the ECM type registry
// with its find-or-create, the generator the tick draws from, and the unit's static
// initialiser (the registry, then the generator).
//
#include <ssSubsystemQueries.h>
#include <ssEcmQueries.h>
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
#include <m_random.h>
#include <m_dot.h>
#include <simContainer.h>
#include <projectile.h>
#include <ssRandomScale.h>

// The draw the original compiler inlines at each site (see ssCapacitorSubsystem.cpp).
static inline float unitDraw( Random &g )
{
   float one = 1.0f;
   return (double) (UInt32) g.getInt() * SS_RANDOM_UNIT_F * one + 0.0f;
}

// The record arrives in a register.  Void.  A true leaf.
//@WRITTEN 0x0040f8d8 SSEcmRecord::SSEcmRecord
SSEcmRecord::SSEcmRecord()
{
   typeRow = 0;
   damageEntry  = 0;
   enabled  = 0;
   drainSatisfied    = 1;                  // the only non-zero store in the body
   drainAccumulator = 0.0f;
   elapsed       = 0.0f;
   owner  = 0;
}

//---------------------------------------------------------------------------------------------
// One body, two original emissions, four tree names.
//---------------------------------------------------------------------------------------------
//
// Written once and exposed twice, because the image really does contain two emissions and the
// tree really does key by VA.  Both wrappers are thin and neither is "the real one".
//
// The argument slot that costs a session if it is guessed.  Measured, three readings that agree:
//   * The code pushes 0x51ba43b7 first and sink[0xbc] second.
//   * Borland __fastcall pushes its stack arguments left to right, so the first push is the
//     Leftmost declared stack parameter and lands in the second stack slot.
//     (ssSubsystemEnable.cpp:40-52, which had this backwards until 2026-09-05.)
//   * Reactor::addCallbackEntry's own body reads the second stack slot into `entry.cap` and the first into
//     `entry.rate` -- ssSubsystemState.cpp:299-301.
//   SO 0x51ba43b7 IS THE `cap` argument AND sink[0xbc] IS THE `rate` argument.
//
//   And the two files disagree on what to call that slot, which is worth writing down because
//   It is exactly how the error would come back.  ssSubsystemState.cpp calls entry[0] `cap`;
//   ssSubsystemEnable.cpp:53-56 calls the same entry[0] `rate` and entry[1] `defB8`. The
//   Positions agree everywhere and only the names collide. This file uses ssSubsystemState.h's
//   spelling because that is the declaration being called.
//
// 0x51ba43b7 is the single-precision value 1.0e11, bit for bit.  (Older note follows.)  As an IEEE single it is ~1.0e11,
// which is not a plausible rate or cap; this file records the bytes and claims nothing about the
// meaning.  A float literal written from the decoded value would not reproduce the bits exactly.
//
//@ 0x0040f8fc
// The Vehicle's ECM emission.
void SSEnabledRecord::setEcmEnabledState( UInt8 state, Reactor *context )
{
   SSEnabledRecord *rec = this;
   // No context: store the state and stop.  This arm DOES write.
   if( !context )
   {
      *(UInt8 *) &rec->enabled = state;   // a byte copy, not a bool assignment
      return;
   }

   const UInt8 was = rec->enabled;

   // THE NO-CHANGE early-out is the safety property, not an optimisation.
   // ssSubsystemEnable.cpp:27-31 already documents WHY for that one: without it,
   // enabling an already-enabled subsystem registers a second callback entry and nothing
   // downstream notices until the callback fires twice.  This is a second, unrelated address
   // carrying the same idiom, and that file's reasoning transfers unchanged.
   if( was == state )
      return;

   // No sink: return without storing the state at all.  Eight instructions above, the
   // no-context arm DID store it.  Two early-outs, two different behaviours.  A reader who merges
   // them loses one or the other, and neither loss shows up as a compile error.
   if( !rec->typeRow )
      return;

   // A test and branch.  Only a subsystem that WAS on is unregistered.
   if( was != 0 )
      context->removeCallbackEntry( &rec->drainAccumulator );

   if( state != 0 )
   {
      context->addCallbackEntry( &rec->drainAccumulator,
                          &rec->drainSatisfied,
                          1.0e11f,
                          ( (const ECMDefinition *) rec->typeRow )->drainRate );

      // Set after the call, not before, and the constructor has already set it to 1
      // once -- so this is a re-assert, not the only writer.  See SS_ENABLE_REGISTERED.
      rec->drainSatisfied = 1;
   }

   // The state is stored last, after both callbacks have run.
   *(UInt8 *) &rec->enabled = state;   // a byte copy, not a bool assignment (which would normalise the value to 0 or 1)
}

class ECMDefinition;
VectorPtr<ECMDefinition*> gSsEcmRegistry;   // newECM's rows (ecmFindOrCreate)
Random gSSEcmProximityRandom;    // updateEcmProximity

//---------------------------------------------------------------------------------------------
// the ECM and thermal-diffuser ticks.  Once per whole second of
// accumulated time, every radar-homing (ECM) or heat-homing (diffuser) missile inside the row's
// radius that is locked on the owner may lose its target.  The two bodies differ only in the
// enable function, the definition byte and the generator.
//---------------------------------------------------------------------------------------------
// The bound type rows of the two proximity records, re-read through the record at every use.
static inline const ECMDefinition *ecmRow( const SSEnabledRecord *rec )
{
   return (const ECMDefinition *) rec->typeRow;
}

void SSEnabledRecord::updateEcmProximity( const Point3F *position, SimContainer *peer,
                                 float delta, Reactor *context )
{
   if( enabled != 0 && drainSatisfied == 0 )
   {
      setEcmEnabledState( 0, context );
      return;
   }

   drainAccumulator = 0.0f;

   if( enabled == 0 )
      return;
   if( peer == 0 )
      return;
   if( typeRow == 0 )
      return;

   // Once per whole second of accumulated time.
   Int32 before = (Int32) elapsed;
   elapsed = delta + elapsed;
   if( before == (Int32) elapsed )
      return;

   SimContainerQuery q;
   SimContainerList list;
   q.id   = -1;
   q.type = (UInt32) -1;
   q.mask = 0x20000000;
   q.box.fMin  = q.box.fMax = *position;
   q.box.fMin -= ecmRow( this )->radius;
   q.box.fMax += ecmRow( this )->radius;
   peer->findIntersections( q, &list );

   for( Int32 i = 0; i < list.size(); i++ )
   {
      Projectile *p = (Projectile *) list[ i ];
      if( p->definitionRecord->homesOnRadar == 0 )
         continue;
      if( ( p->targetNotifyRegistered ? p->targetObject : 0 ) != owner )
         continue;

      // A missile homing on the owner inside the radius loses its target with a chance that falls
      // off with the square of its distance.
      Point3F d = p->getTransform().p - *position;
      float chance = 1.0f - m_asm_dot3( &d, &d ) / ( ecmRow( this )->radius * ecmRow( this )->radius );
      chance = ecmRow( this )->strength * chance;
      if( unitDraw( gSSEcmProximityRandom ) * unitDraw( gSSEcmProximityRandom ) < chance )
         p->setTargetObject( 0, 2 );
   }
}

//@WRITTEN 0x0040fbc4 SSEnabledRecord::bindEcm
void SSEnabledRecord::bindEcm( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   damageEntry = 0;
   for( Int32 i = 0; i < gSsEcmRegistry.size(); i++ )
      if( key == gSsEcmRegistry[ i ]->id )
      {
         typeRow = gSsEcmRegistry[ i ];
         damageEntry = entry;
         break;
      }
}

//@WRITTEN 0x0040fc10 ecmFindOrCreate
void *ecmFindOrCreate( Int32 key )
{
   for( Int32 i = 0; i < gSsEcmRegistry.size(); i++ )                     // count re-read
      if( key == gSsEcmRegistry[ i ]->id )
         return gSsEcmRegistry[ i ];

   ECMDefinition *rec = new ECMDefinition;
   gSsEcmRegistry.push_back( rec );
   return rec;
}
