//
// ssThermalSubsystem.cpp -- the thermal diffuser subsystem module of the original: its series (the
// armour query and the thermal pair only), the record's constructor, setEnabledState and the proximity tick, bindThermal,
// the thermal type registry with its find-or-create, the generator the tick draws from,
// and the unit's static initialiser.
//
#include <ssSubsystemQueries.h>
#include <ssThermalQueries.h>
#include <ssVehicleClass.h>
#include <projectile.h>
#include <ssRandomScale.h>

// The draw the original compiler inlines at each site (see ssCapacitorSubsystem.cpp).
static inline float unitDraw( Random &g )
{
   float one = 1.0f;
   return (double) (UInt32) g.getInt() * SS_RANDOM_UNIT_F * one + 0.0f;
}

//@WRITTEN 0x0040fde8 SSThermalRecord::SSThermalRecord
SSThermalRecord::SSThermalRecord()
{
   typeRow = 0;
   damageEntry  = 0;
   enabled  = 0;
   drainSatisfied    = 1;
   elapsed       = 0.0f;
   drainAccumulator = 0.0f;
   owner  = 0;
}

// The Vehicle's copy of the enabled-state setter; it equals the one above except for two call displacements.
//@ 0x0040fe0c
void SSEnabledRecord::setThermalEnabledState( UInt8 state, Reactor *context )
{
   SSEnabledRecord *rec = this;
   // No context: store the state and stop.  This arm DOES write.
   if( !context )
   {
      *(UInt8 *) &rec->enabled = state;
      return;
   }

   const UInt8 was = rec->enabled;

   // The no-change early-out is the safety property, not an optimisation (see ssSubsystemEnable.cpp):
   // without it, enabling an already-enabled subsystem registers a second callback entry and nothing
   // downstream notices until the callback fires twice.
   if( was == state )
      return;

   // No sink: return without storing the state at all.  Eight instructions above, the
   // no-context arm DID store it.  Two early-outs, two different behaviours.  A reader who merges
   // them loses one or the other, and neither loss shows up as a compile error.
   if( !rec->typeRow )
      return;

   // a test and branch.  Only a subsystem that WAS on is unregistered.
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

class ThermalDiffuserDefinition;
VectorPtr<ThermalDiffuserDefinition*> gSsThermalRows;
Random gSSThermalProximityRandom;    // updateThermalProximity

static inline const ThermalDiffuserDefinition *thermalRow( const SSEnabledRecord *rec )
{
   return (const ThermalDiffuserDefinition *) rec->typeRow;
}

void SSEnabledRecord::updateThermalProximity( const Point3F *position, SimContainer *peer,
                                 float delta, Reactor *context )
{
   if( enabled != 0 && drainSatisfied == 0 )
   {
      setThermalEnabledState( 0, context );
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
   q.box.fMin -= thermalRow( this )->radius;
   q.box.fMax += thermalRow( this )->radius;
   peer->findIntersections( q, &list );

   for( Int32 i = 0; i < list.size(); i++ )
   {
      Projectile *p = (Projectile *) list[ i ];
      if( p->definitionRecord->homesOnHeat == 0 )
         continue;
      if( ( p->targetNotifyRegistered ? p->targetObject : 0 ) != owner )
         continue;

      // A missile homing on the owner inside the radius loses its target with a chance that falls
      // off with the square of its distance.
      Point3F d = p->getTransform().p - *position;
      float chance = 1.0f - m_asm_dot3( &d, &d ) / ( thermalRow( this )->radius * thermalRow( this )->radius );
      chance = thermalRow( this )->strength * chance;
      if( unitDraw( gSSThermalProximityRandom ) * unitDraw( gSSThermalProximityRandom ) < chance )
         p->setTargetObject( 0, 2 );
   }
}

//@WRITTEN 0x004100d4 SSEnabledRecord::bindThermal
void SSEnabledRecord::bindThermal( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   damageEntry = 0;
   for( Int32 i = 0; i < gSsThermalRows.size(); i++ )
      if( key == gSsThermalRows[ i ]->id )
      {
         typeRow = gSsThermalRows[ i ];
         damageEntry = entry;
         break;
      }
}

// the twin of findOrCreateBatteryTypeRow over with a 0xc4-byte row.
//@WRITTEN 0x00410120 findOrCreateThermalTypeRow
ThermalDiffuserDefinition *findOrCreateThermalTypeRow( Int32 key )
{
   for( int i = 0; i < gSsThermalRows.size(); i++ )
      if( key == gSsThermalRows[ i ]->id )
         return gSsThermalRows[ i ];
   ThermalDiffuserDefinition *row = new ThermalDiffuserDefinition;
   gSsThermalRows.push_back( row );
   return row;
}
