//
// ssSensorNet.cpp -- the sensor and AI-network cluster: updateWeaponFiring,
// updateSensorContacts and updatePartCentroid.
//
// ssSubsysSensor.h declared the update as a void free function; the original returns a bool, and it is now Sensor::updateContacts.
//

#include <grdFile.h>
#include <ssSubsystemQueries.h> // the module's series, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssSensorNet.h>
#include <sensorNetContact.h>
#include <ssCampaignSquadState.h>
#include <aiBayesNet.h>
#include <simGame.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>

static void getObjectWorldPosition( void *sensorRecord, SimObject *object, Point3F *out );
class Vehicle;



// A macro because the original sites branch straight off the compare (an inline bool function adds a normalising step).
// The cloak test below is a bool helper over BitSet32 for the same reason.
#define SS_SN_ON_SERVER( v ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == (v)->getManager() )



typedef Sensor::Blip SSSensorContact;

// The Vector<Sensor::Blip> at sensorRecord.contacts, seen through Vector<T>'s own layout for the
// element_count / array reads the sweep makes.
struct SSContactVector
{
   Int32            element_count;
   Int32            array_size;
   short            block_size;
   short            flags;
   SSSensorContact *array;
};


// The box half-extent: the sensor row's range for the current mode, read afresh for each side.
#define SS_SN_SENSOR_MODE_RANGE( s ) \
   ( ( (const SensorDefinition *) (s)->typeRow )->modes[ (s)->mode ].values[ SS_SENSOR_MODE_RANGE_INDEX ] )



// The 28-byte weapon group record; setReadyTime stores a by-value float spilled to the frame and
// moved as a dword, as the original cooldown does.
class SSSNGroup : public SSWeaponGroupSlots
{
public:
   void setReadyTime( float t ) { readyTime = t; }
};


// Declarations of bodies defined elsewhere.
class Reactor;                                            // inc/ssSubsystemState.h

static inline bool contactCloaked( Vehicle *v )
{
   return v->statusFlags.test( SS_VEHICLE_STATUS_CLOAKED );
}

// The charge-readiness test, `now - chargeStart >= chargeTime`; the original sites re-test
// isCharging and recompute it.
static inline bool weaponChargeReady( Weapon *w )
{
   if( w->typeDefinition->hasChargeTime == 0 )
      return false;
   return w->getManager()->getCurrentTime() - w->chargeStartTime >= w->typeDefinition->chargeTime;
}

// A mount's weapon, or null past the array's count. The records pointer is not null-tested, and
// both walkers re-read the count inside the iteration (the out-of-range case is dead while the
// loop bound holds).
static inline Weapon *mountItemChecked( WeaponArray *wa, Int32 i )
{
   return wa->getMountItem( i );
}

// The inlined distance helper: a copy of a, b subtracted in place, measured with the approximate
// lenf.
static inline float distf( const Point3F &a, const Point3F &b )
{
   Point3F t = a;
   t -= b;
   return t.lenf();
}

// Vector::push_back( blip ), inlined.
static inline void pushContact( SSContactVector *cv, const SSSensorContact &blip )
{
   ( (Vector<Sensor::Blip> *) cv )->push_back( blip );
}



// The array clock (the manager's current time), as a macro: an inline taking `void *` copies its argument.
#define SS_SN_ARRAY_NOW( wa )   ( (wa)->getManager()->getCurrentTime() )

// requestMountFire: validates the mount, applies the charge gate (a charging weapon
// needs the force byte), starts the mount's effect and sets its bit in the fire-request mask.

// re-derives the current group's readyTime once `now` has reached it: mode != 0 gives
// 0; otherwise the sum of the members' refire intervals over n*n is added to now, and a group with
// no member gives now.

class Vehicle;


// The sensor sweep copies the
// sensing vehicle's team mask into it once per completed sweep.
extern "C" UInt8 gSSSensorQueryByte = 0;




// The hostility predicate inlined at both sites, as in the original; teamsHostile (ssTeamRelation.cpp)
// is the same body out of line.
#include <ssTeamRelation.h>
Int32 bitMaskToIndex( UInt8 mask );
static inline bool maskTeamsHostile( UInt8 aMask, UInt8 bMask )
{
   if( !aMask || !bMask )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( aMask ) ] & bMask ) != 0;
}

static inline UInt8 aiContactTeamedFlags( const Sensor::Blip *contact )
{
   return ( (const UInt8 *) &contact->objectFlags )[ 2 ];
}




// The query parameter stays untyped in the signature (the mangled name is pinned); a typed local
// copy would take its own register, so it is cast per use.

// BitSet32::test on a word held in a register; a BitSet32 local would be spilled to the frame.
static inline UInt32 bitTest( UInt32 word, UInt32 m ) { return ( word & m ) != 0; }


// The sensor module's static initialiser builds the contact generator first, then
// the registry. The sensor record is the one newSensor and sensorMode (ssDatPlugin.cpp) fill; the
// sensor binder keeps the last matching registry entry (a later duplicate wins).
Random ssSensorRandom;
VectorPtr<MountableDefinition *> gSsSensorRegistry;

// The two contact classes of the comparator, after the registry. Unsigned, as the original
// compares are.
static UInt32 gAiContactClassA;
static UInt32 gAiContactClassB;


// The m_qsort comparator of updateSensorContacts.  It sorts by a hostility class first and by
// distance second: class 2 when the contact's teamed flag is clear, 0 when the contact is hostile
// to the sweeping vehicle, 1 otherwise.  So the nearest enemy comes first, then the other enemies
// by distance.
//@WRITTEN 0x0054fc84 compareSensorContacts
Int32 __cdecl compareSensorContacts( const void *a, const void *b )
{
   const Sensor::Blip *ca = (const Sensor::Blip *) a;
   const Sensor::Blip *cb = (const Sensor::Blip *) b;

   if( aiContactTeamedFlags( ca ) & SS_AI_CONTACT_FLAG_TEAMED )
      gAiContactClassA = maskTeamsHostile( gSSSensorQueryByte, ca->teamMask ) ? 0 : 1;
   else
      gAiContactClassA = 2;

   if( aiContactTeamedFlags( cb ) & SS_AI_CONTACT_FLAG_TEAMED )
      gAiContactClassB = maskTeamsHostile( gSSSensorQueryByte, cb->teamMask ) ? 0 : 1;
   else
      gAiContactClassB = 2;

   // Both globals are re-read here, b's first.
   if( gAiContactClassA < gAiContactClassB )  return -1;
   if( gAiContactClassA > gAiContactClassB )  return  1;

   // Both distances are re-loaded for the second test. A NaN distance returns -1 from the first.
   if( ca->distance < cb->distance )  return -1;
   if( ca->distance > cb->distance )  return  1;

   return 0;
}

// The sensor record; the sweep timer has a period of 1.0 and repeats.
//@WRITTEN 0x0054fd8c Sensor::Sensor
Sensor::Sensor()
{
   // sweepTimer and contacts are constructed first, in declaration order, by the member initialisers.
   typeRow = 0;
   detailScale = 1.0f;
   mode = 0;
   sweepRequest = 0;
   sweepTimer.set( 1.0f, true, 0.0f );
   ownTeamMask = 0;
   damageEntry = 0;
   cachedHits = 0.0f;
   sweepRate = 1.0f;
}

//@WRITTEN 0x0054fde4 Sensor::toggleMode
void Sensor::toggleMode()
{
   if( mode == 1 )
      mode = 0;
   else
      mode = 1;
}

// Sets the mode, clears the blips, sets the refresh flag and recomputes the range.
//@WRITTEN 0x0054fdf8 Sensor::setModeAndRefresh
void Sensor::setModeAndRefresh( Int32 mode )
{
   this->mode = mode;
   contacts.clear();
   sweepRequest = 1;
   refreshRange();
}

//@WRITTEN 0x0054fe0c Sensor::getMode
Int32 Sensor::getMode()
{
   return mode;
}

// Cycles the detail scale 0.25, 0.5, 0.75, 1.0 and back to 0.25.  A value between two steps rounds
// up to the next; 1.0 and above wraps to 0.25.
//@WRITTEN 0x0054fe10 Sensor::stepDetailScaleUp
void Sensor::stepDetailScaleUp()
{
   // Addressed off the record each time, not through a reference.
   if( detailScale < 0.25f )   { detailScale = 0.25f;  return; }
   if( detailScale == 0.25f )  { detailScale = 0.5f;   return; }
   if( detailScale < 0.5f )    { detailScale = 0.5f;   return; }
   if( detailScale == 0.5f )   { detailScale = 0.75f;  return; }
   if( detailScale < 0.75f )   { detailScale = 0.75f;  return; }
   if( detailScale == 0.75f )  { detailScale = 1.0f;   return; }
   if( detailScale < 1.0f )    { detailScale = 1.0f;   return; }
   detailScale = 0.25f;
}

//@WRITTEN 0x0054fec4 Sensor::recordScaledRange
float Sensor::recordScaledRange()
{
   if( !typeRow )
      return 0.0f;
   return ( (const SensorDefinition *) typeRow )->modes[ mode ].values[ SS_SENSOR_MODE_RANGE_INDEX ] * detailScale;
}

//@WRITTEN 0x0054fee8 Sensor::recordModeRange
float Sensor::recordModeRange()
{
   if( !typeRow )
      return 0.0f;
   return ( (const SensorDefinition *) typeRow )->modes[ mode ].values[ SS_SENSOR_MODE_RANGE_INDEX ];
}

//@WRITTEN 0x0054ff0c Sensor::selectContactCode
bool Sensor::selectContactCode( SSSensorQuery *q, float distance )
{

   // No table, no contact.
   const SensorDefinition *table = (const SensorDefinition *) typeRow;
   if( table == 0 )
      return false;

   const SSSensorModeRow *entry = &table->modes[ mode ];

   float acc = 0.0f;

   // In multiplayer a candidate carrying the force bit (bit 10) is detected with certainty and
   // the model never runs.
   if( !gCampaignRoster.saveGameLoaded && q->signatureFlags.test( SS_SNC_FORCE_CONTACT ) )
      return true;

   UInt32 flags = q->signatureFlags.mask();

   // The signature sum, in the original order 0..6, 8, 7, 9; bits 7 and 9 are scaled by the query's
   // ecm and diffuser scales. Every term rounds into the float32 accumulator.
   if( bitTest( flags, SS_SNC_SIG_BIT0 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 0 ];
   if( bitTest( flags, SS_SNC_SIG_BIT1 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 1 ];
   if( bitTest( flags, SS_SNC_SIG_BIT2 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 2 ];
   if( bitTest( flags, SS_SNC_SIG_BIT3 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 3 ];
   if( bitTest( flags, SS_SNC_SIG_BIT4 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 4 ];
   if( bitTest( flags, SS_SNC_SIG_BIT5 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 5 ];
   if( bitTest( flags, SS_SNC_SIG_BIT6 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 6 ];
   if( bitTest( flags, SS_SNC_SIG_BIT8 ) ) acc += entry->values[ SS_SNC_SIGNATURE + 8 ];
   if( bitTest( flags, SS_SNC_SIG_BIT7 ) )
      acc += entry->values[ SS_SNC_SIGNATURE + 7 ] * q->ecmScale;
   if( bitTest( flags, SS_SNC_SIG_BIT9 ) )
      acc += entry->values[ SS_SNC_SIGNATURE + 9 ] * q->diffuserScale;

   // One expression, with a double bias.
   acc = ( 1000.0f / ( distance + 0.001 ) ) * ( entry->values[ SS_SNC_BASE_CHANCE ] + acc );

   // The query's own weight, applied last.
   acc = q->signatureWeight * acc;

   // Certain: exactly 1.0f; a NaN carries on.
   if( acc >= 1.0f )
      return true;

   // Impossible: zero, negative and NaN return false.
   if( acc <= 0.0f )
      return false;

   // The roll: the dword is widened unsigned, and a draw scaling to exactly the probability wins.
   return ssSensorRandom.getInt() * 2.32830644e-10f <= acc;
}

//@WRITTEN 0x005500c0 getObjectWorldPosition
static void getObjectWorldPosition( void *sensorRecord, SimObject *object, Point3F *out )
{
   sensorRecord;
   // The cast is written at the site (an inline __DynamicCast), not through the out-of-line copy.
   SimMovement *moving = dynamic_cast<SimMovement *>( object );

   if( moving )
   {
      *out = moving->transform.p;
      return;
   }

   SimObjectTransformQuery q;                                            // type 0x401
   if( object->processQuery( &q ) )
      *out = q.tmat.p;
}

//@WRITTEN 0x00550138 Sensor::refreshTrackedObjectPositions
void Sensor::refreshTrackedObjectPositions( SimObject *owner )
{
   SimManager *objectManager = owner->getManager();
   for( Sensor::Blip *blip = contacts.begin(); blip != contacts.end(); ++blip )
   {
      SimObject *tracked = objectManager->findObject( blip->objectId );
      getObjectWorldPosition( this, tracked, &blip->position );
   }
}

//@WRITTEN 0x00550174 Sensor::updateContacts
bool Sensor::updateContacts( SimObject *v, UInt8 request, Point3F position, float delta )
{
   // The request is a byte parameter (it fixes the mangled name) and is OR-ed in, not stored.
   sweepRequest |= request;

   // The sensor's health is cached; when the damage entry's hit points have moved the range is
   // refreshed (the result is discarded) and the new value is copied across.
   if( damageEntry != 0 && damageEntry->curHits != cachedHits )
   {
      refreshRange();
      cachedHits = damageEntry->curHits;
   }

   // DeltaTimer::update, result unused.
   sweepTimer.update( delta );

   // The sensor is off (no bound row, or its damage entry is destroyed): the contact vector's
   // count is zeroed and its storage kept.
   if( typeRow == 0 ||
       ( damageEntry != 0 && damageEntry->queued != 0 ) )
   {
      ( (SSContactVector *) &contacts )->element_count = 0;
      return false;
   }

   // The tick (DeltaTimer's operator bool) or a pending request; neither goes to the shared tail:
   // request cleared, true.
   if( sweepTimer || sweepRequest != 0 )
   {
      // The container.
      SimContainer *container =
         (SimContainer *) v->getManager()->findObject( SS_SN_CONTAINER_OBJECT_ID );
      if( container == 0 )
         return false;

      // The random skip: with the sensor damaged a fraction of the sweeps are not performed, and
      // the function still returns true with the request byte not cleared. p is the sensor's
      // health fraction (curHits times invMaxHits).
      if( damageEntry != 0 )
      {
         float p = damageEntry->curHits * invMaxHits;
         if( p < 1.0f )
         {
            // The sum is formed before the rand call.
            Int32 pct = (Int32) ( p * 50.0f ) + 50;
            if( rand() % 100 > pct )
               return true;
         }
      }

      // The vector is emptied by count only.
      ( (SSContactVector *) &contacts )->element_count = 0;

      SimContainerQuery query;
      query.id   = v->getId();
      query.type = (UInt32) -1;
      query.mask = SS_SN_QUERY_MASK;
      // The detail member is not written.

      // The position is copied into min and max, then the half-extent (the sensor row's range for
      // the current mode) widens the box.
      query.box.fMin = position;
      query.box.fMax = position;
      query.box.fMin -= SS_SN_SENSOR_MODE_RANGE( this );
      query.box.fMax += SS_SN_SENSOR_MODE_RANGE( this );

      SimContainerList hits;
      container->findIntersections( query, &hits );

      SSSensorQuery sq;
      sq.type = SS_SN_QUERY_TYPE_SENSOR;
      sq.ecmScale = sq.diffuserScale = 0.0f;

      // The vehicle answers its own query first; the answer is tested and dropped.
      if( v->processQuery( (SimQuery *) &sq ) )
         ;

      ownTeamMask = sq.teamMask;

      SSSensorContact blip;
      for( Int32 i = 0; i < hits.size(); i++ )
      {
         // Deleting or deleted.
         if( ( (SimObject *) hits[ i ] )->isRemoved() )
            continue;

         getObjectWorldPosition( this, hits[ i ], &blip.position );

         // The class flags into the contact (through getType's by-value temporary).
         blip.objectFlags = ( (SimObject *) hits[ i ] )->getType();

         // A vehicle-type contact only counts while it is radar-visible (the
         // setVehicleRadarVisible console command's bit in the vehicle's status flags).
         if( ( blip.objectFlags & SimVehicleObjectType ) &&
             !( (Vehicle *) hits[ i ] )->statusFlags.test( SS_VEHICLE_STATUS_RADAR_VISIBLE ) )
            continue;

         // The id is read before the query; the candidate then answers the same query record, not
         // re-initialised (the signature weight is what the previous answer left).
         blip.objectId = ( (SimObject *) hits[ i ] )->getId();
         if( !( (SimObject *) hits[ i ] )->processQuery( (SimQuery *) &sq ) )
            continue;

         blip.teamMask = sq.teamMask;

         // The distance goes through an inlined helper that measures the approximate length.
         blip.distance = distf( position, blip.position );

         // A highlighted object's signature weight is multiplied by ten.
         if( blip.objectFlags & SS_OBJECT_TYPE_HIGHLIGHTED )
            sq.signatureWeight *= 10.0f;

         if( ! selectContactCode( &sq, blip.distance ) )
            continue;

         // The passive mode adds a line-of-sight test; any other mode appends unconditionally.
         switch( mode )
         {
            case SS_SN_SENSOR_MODE_PASSIVE:
            {
               SimCollisionInfo info;
               SimContainerQuery los;
               los.id   = 0;
               los.type = 0;
               los.mask = SS_SN_LOS_BLOCKER_MASK;
               // The detail member is not written.

               // The ray runs from the sensor, lifted 8, to the candidate, lifted 10.
               los.box.fMin = position;
               los.box.fMin.z += 8.0f;
               los.box.fMax = blip.position;
               los.box.fMax.z += 10.0f;

               if( !container->findLOS( los, &info, SimCollisionImageQuery::High ) )
                  pushContact( (SSContactVector *) &contacts, blip );
               break;
            }

            default:
               pushContact( (SSContactVector *) &contacts, blip );
               break;
         }
      }

      // The team mask reaches a global, once per completed sweep.
      gSSSensorQueryByte = ownTeamMask;

      // Sorted only when there is something to sort.
      if( ( (SSContactVector *) &contacts )->element_count != 0 )
         m_qsort( ( (SSContactVector *) &contacts )->array,
                  ( (SSContactVector *) &contacts )->element_count,
                  sizeof( SSSensorContact ),
                  (int (_USERENTRY *)( const void *, const void * )) compareSensorContacts );
   }

   sweepRequest = 0;
   return true;
}

//@WRITTEN 0x00550648 Sensor::bindSensor
void Sensor::bindSensor( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   damageEntry = 0;
   invMaxHits = 0;
   for( Int32 i = 0; i < gSsSensorRegistry.size(); i++ )
      if( key == gSsSensorRegistry[ i ]->id )
      {
         typeRow = gSsSensorRegistry[ i ];
         damageEntry = entry;
         if( damageEntry && damageEntry->maxHits > 0.0f )
            invMaxHits = 1.0f / damageEntry->maxHits;
      }
   if( typeRow )
   {
      sweepRequest = 1;
      refreshRange();
   }
}

//@WRITTEN 0x005506cc Sensor::refreshRange
void Sensor::refreshRange()
{

   // Nothing happens without the table; the table pointer is not kept live, it is re-read for
   // the period.
   if( typeRow == 0 )
      return;

   // The scale starts at zero and a missing type record leaves it there; the floor below, not
   // this branch, turns that into 0.1f. Skipping the floor along with the multiply would divide
   // by zero.
   float scale = 0.0f;

   Damage::Component *type = damageEntry;
   if( type != 0 )
      scale = type->curHits * invMaxHits;

   // The floor: exactly 0.1f and a NaN scale both take the constant. It is <stdlib.h>'s
   // reference-returning max template, as in the original.
   scale = max( scale, 0.1f );                                  // SS_SNC_RANGE_FLOOR, as a literal

   // The period is rounded to float32 here, before the timer or the reciprocal see it.
   float period = ( (const SensorDefinition *) typeRow )->rangeFactor / scale;

   // set( period, repeat = true, startScale = 0.0f ); the default for the last argument is
   // written out anyway.
   sweepTimer.set( period, true, 0.0f );

   sweepRate = 1.0f / period;
}

extern "C" void *ssSensorFindOrCreate( Int32 key )
{
   for( Int32 i = 0; i < gSsSensorRegistry.size(); i++ )
      if( key == gSsSensorRegistry[ i ]->id )
         return gSsSensorRegistry[ i ];
   MountableDefinition *rec = new SensorDefinition;
   gSsSensorRegistry.push_back( rec );
   return rec;
}
