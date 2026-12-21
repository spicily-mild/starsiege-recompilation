//
// ssSensorAiModule.cpp -- the original's sensor and AI module as one unit: code (the header statics) ..
// its string pool.. (no initialised statics).  Every function of that range is
// here, in address order.
//
// loadVehicleAiAndAmbient calls findCampaignEntryByField. Its constant
// pool is: 2^-32 (the random scale), 0.9f, 0.0 and 15.0 (timer 6's base period);
//
// The routine reads no file: SimVolume::open calls ResourceManager::addVolume( fileName ),
//
// as an array of 0x138-byte records, a weapon-mount array; loadTargetingBayesNet
//
// The campaign roster and the pilot data-block category are the original globals (gCampaignRoster,
// gCampaignDataBlocks); an unresolved id takes the original miss paths.
#include <grdFile.h>
#include <ssAngles.h>
#include <simAction.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <weaponArray.h>
#include <simVolume.h>
#include <string.h>                      // stable build: stricmp
#line 24
#include <ssCampaignSquadState.h>
#include <BayesNet.h>
#include <ssSubsysSensor.h>
#include <ssSensorNet.h>

static inline void eulerFromMatrix( void *eulerOut, const void *rMat3F )
{
   ( (EulerF *) eulerOut )->set( *(const RMat3F *) rMat3F );
}
#include <ssMountGroup.h>
#include <aiTargeting.h>
#define SS_VEHICLE_STATE_TARGET_SCORE_ARMED  0x80UL   // ssVehicleClass.h: bit 7 of the vehicle state flags, the target scorer's gate

#include <aiBayesNet.h>
#include <staticBase.h>

#include <ssVehicleOrder.h>
#include <simGame.h>
#include <ssTickTargetGate.h>
#include <projectile.h>
class Vehicle;



// -- placed bodies this section calls (declared here, not included: the ss* headers collide) --
class Reactor;
extern float ssEntryBudgetLeftOver;
struct SSHcSetTargetOps;
struct SSHcSetTargetInputs;
struct SSSetTargetActions;



class SSMount;

static inline float pointDistance( const Point3F &a, const Point3F &b )
{
   Point3F t = a;
   t -= b;
   return t.len();
}

extern "C" float __cdecl m_sqrt_RealF( const float a );


bool      teamsHostile( UInt8 aMask, UInt8 bMask );
Int32     bitMaskToIndex( UInt8 mask );
#include <ssTeamRelation.h>
#include <ssOnAddInit.h>
#include <ssRandomScale.h>

static inline bool maskTeamsHostile( UInt8 aMask, UInt8 bMask )
{
   if( !aMask || !bMask )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( aMask ) ] & bMask ) != 0;
}
Int32     getAttachmentTargetId( SimObject *target );
WeaponArray *classifyTargetVisibility( SimObject *simMovement );
Point3F   aimPointWorld( SimObject *object );

// The weapon array's mount component, bounds-tested against its own count, as every body below
// inlines it. The mount stride is 0x138.
static inline Weapon *mountComponent( WeaponArray *weaponArray, Int32 i )
{
   return i < weaponArray->mounts.size() ? weaponArray->mounts.address()[ i ].mount.shippedWeapon : 0;
}

static inline SSVehicleMountSpawnRecord *mountAiRecord( Vehicle *vehicle, Int32 i )
{
   return &vehicle->mountRecords[ i ];
}


extern Random ssGameRandom;
extern "C" float __cdecl m_sqrt_RealF( const float a );
extern "C" RealF __cdecl m_Point3F_len( const Point3F * );

// Forward declarations: the unit's functions are in address order and call one another both ways.
static void refreshPartRangesToTarget( Vehicle *vehicle );
using namespace SSMountGroupLayout;
using namespace SSAiStateNetCloseLayout;




// The shield component's capacity, read the way the original tick reads it each time: the record's
// component pointer is tested and loaded again.
static inline float shieldCapacity( SSShieldRecord *rec )
{
   return rec->shieldComponent != 0 ? rec->shieldComponent->spawnLimit : SSSS_SENSOR_ZERO;
}

static inline Int32 hitCandidateKey( SimContainer *hit )
{
   return static_cast<Projectile *>( hit )->ownerObjectId;
}


static inline Weapon *mountItemChecked( WeaponArray *wa, Int32 i )
{
   return wa->getMountItem( i );
}


inline float clampSymmetricValue( float v, float limit )
{
   return v >= limit ? limit : ( -limit >= v ? -limit : v );
}


// The mount fetch, including its bounds guard; inlined at every use site in all four bodies and
// identical at each.
// The guard is an inlined Vector::operator[] guard, reproduced even where it is dead
// (inc/ssMountGroup.h section 1 says where it is live: the Turret pair, whose loop bound comes
// from a different object). The weapon array pointer is re-read from the receiver on every
// iteration, not hoisted.
static inline Weapon *mountWeaponAt( WeaponArray *weaponArray, Int32 i )
{
   if( i < weaponArray->mounts.size() )
      return weaponArray->mounts[ i ].mount.shippedWeapon;

   return 0;
}

static inline Int32 mountGroupOf( Weapon *weapon )
{
   return weapon->typeId;
}


static inline Weapon *hardPointAt( WeaponArray *weaponArray, Int32 i )
{
   if( i < weaponArray->mounts.size() )
      return weaponArray->mounts[ i ].mount.shippedWeapon;

   return 0;
}


// The global Random is defined in ssVehicleModule.cpp (the Vehicle module's static initialiser builds it).


// The draws are Darkstar's inline Random::getFloat( min, max ) (m_random.h) on ssGameRandom;
// `range` is 1.1f - 0.9f. Each period is written factor * draw: the
// guard's pilotRecord load is still valid for the first factor, which bcc32 then multiplies in
// after the call; with draw * factor it re-reads.


// stable build: the SimVolume each campaign pilot id (1..15) mounted last,
// by object id; 0 = none. Looked up again on each use, so a deleted volume or another manager
// gives 0 back from findPilotSoundVolume and a new one is made.
static SimObjectId sPilotSoundVolumeId[ 0x10 ] = { 0 };

static SimVolume *findPilotSoundVolume( SimManager *mgr, Int32 profile, const char *volName )
{
   if( mgr == 0 || profile <= 0 || profile >= 0x10 || volName == 0 )
      return 0;
   SimObjectId id = sPilotSoundVolumeId[ profile ];
   if( id == 0 )
      return 0;
   SimVolume *vol = dynamic_cast<SimVolume *>( mgr->findObject( id ) );
   if( vol == 0 || vol->getFileName() == 0 || stricmp( vol->getFileName(), volName ) != 0 )
      return 0;
   return vol;
}

#line 173
// stores the profile, reloads when the vehicle is registered.
// loadVehicleAiAndAmbient is the Vehicle member; it reads the manager from this->manager itself.
//@WRITTEN 0x0047c698 Vehicle::setAiProfileAndReload
void Vehicle::setAiProfileAndReload( Int32 profile )
{
   aiProfileId = profile;
   if( getManager() != 0 )
      loadVehicleAiAndAmbient();
}

// The order of the two draws per timer is observable: each DeltaTimer::set call takes its period
// first and its start scale second, so the period's draw is made
// first, from the one shared generator; swapping them swaps every later draw in the process.
// DeltaTimer::set( period, repeat, startScale ) sets elapsed = period * startScale.
//@WRITTEN 0x0047c6ac Vehicle::loadVehicleAiAndAmbient
CampaignState *Vehicle::loadVehicleAiAndAmbient()
{
   // Resolve the entry record: id == -1, or the displayOnly byte, suppresses the whole routine.
   if( aiProfileId == -1 || displayOnly != 0 )
   {
      pilotRecord = 0;
   }
   else
   {

      // id == 0 or id >= 16 goes to the registry scan.
      if( aiProfileId != 0 && aiProfileId < 0x10 )
      {
         pilotRecord = gCampaignRoster.findCampaignEntryByField( aiProfileId );

         if( pilotRecord != 0 )
         {
            if( pilotRecord->soundVolName != 0 )
            {
               // sizeof( SimVolume ) is 0x70 original; the record owns the volume pointer and
               // this routine writes it.
               // stable build: retail 1.000 (0x47B0BC) makes a new volume on
               // every load (each vehicle, each setPilotId), and the older ones stay in the manager
               // and in the resource manager's volume list. Reuse the one this pilot id already
               // mounted in this manager. The record's pointer is not trusted for that (copies of
               // the record share it and the manager may have deleted the volume); the id is looked
               // up again and checked for type and file name.
               SimVolume *mounted = findPilotSoundVolume( manager, aiProfileId, pilotRecord->soundVolName );
               if( mounted != 0 )
                  pilotRecord->volume = mounted;
               else
               {
                  pilotRecord->volume = new SimVolume;
#line 210

                  manager->addObject( pilotRecord->volume );

                  // Mounts an archive; it does not read it.
                  pilotRecord->volume->open( pilotRecord->soundVolName );

                  // this branch also runs for a negative id other than -1 when a roster record
                  // carries one, so the table index is range-checked (review)
                  if( aiProfileId > 0 && aiProfileId < 0x10 )
                     sPilotSoundVolumeId[ aiProfileId ] = pilotRecord->volume->getId();
               }
#line 215
            }
            // else: record found, no filename -- fall straight through to the timers.
         }
         else
         {
            // A miss clears the record and writes -1 back over the id, so a second call takes the
            // first branch above and never searches again.
            pilotRecord = 0;
            aiProfileId = -1;
         }
      }
      else
      {
         // The registry scan. No volume is mounted on this path; that is a real asymmetry between
         // the two branches. The id is re-read each iteration.
         Vector<DataBlockManager::Entry> &registry = gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_PILOT ];
         for( Int32 i = 0; i < registry.size(); i++ )
         {
            CampaignState *rec = (CampaignState *) registry[ i ].object;
            if( rec->recordId == aiProfileId )
            {
               pilotRecord = rec;
               break;
            }
         }
      }
   }

   // Everything below is gated on a resolved record.  Five of the seven timers take their period
   // from the record's AI factors, scaled by a draw in [0.9, 1.1); the sixth has a fixed 0.3
   // second period and no jitter draw; the seventh jitters a fixed 15 second base.  All repeat,
   // each with an independent start phase in [0, 1).
   if( pilotRecord != 0 )
   {
      selectionChangedTimer.set( pilotRecord->aiFactors[ SS_PILOT_AI_targetFreq ] * ssGameRandom.getFloat( 0.9f, 1.1f ), true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      aiSubNetworkTimer.set( pilotRecord->aiFactors[ SS_PILOT_AI_trackFreq ] * ssGameRandom.getFloat( 0.9f, 1.1f ), true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      componentAiTimer.set( pilotRecord->aiFactors[ SS_PILOT_AI_fireFreq ] * ssGameRandom.getFloat( 0.9f, 1.1f ), true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      firingLineTimer.set( pilotRecord->aiFactors[ SS_PILOT_AI_LOSFreq ] * ssGameRandom.getFloat( 0.9f, 1.1f ), true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      orderTimer.set( pilotRecord->aiFactors[ SS_PILOT_AI_orderFreq ] * ssGameRandom.getFloat( 0.9f, 1.1f ), true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      selectionContainsTimer.set( 0.3f, true, ssGameRandom.getFloat( 0.0f, 1.0f ) );
      aiStateTimer.set( ssGameRandom.getFloat( 0.9f, 1.1f ) * 15.0f, true, ssGameRandom.getFloat( 0.0f, 1.0f ) );

      loadTargetingBayesNet( vehicleDefinition->aiNames[ 0 ] );
      loadPilotSkillBayesNet( vehicleDefinition->aiNames[ 1 ] );
      loadDetectionBayesNet( vehicleDefinition->aiNames[ 2 ] );
      loadAggressionBayesNet( vehicleDefinition->aiNames[ 3 ] );

      // The weapon-array scale: aiFactors[1], a float, passed by value to createScaledInstanceRecord
      if( weaponArray != 0 )
      {
         weaponArray->createScaledInstanceRecord( pilotRecord->aiFactors[ SS_PILOT_AI_accuracy ] );
      }
   }

   return pilotRecord;
}

// The four Bayes-net loaders. All four resolve the resource manager through findObject( 2 )
// SimResource it finds; all four load the net blocking and let the Resource destructor do the
// unlock on every path.

void Vehicle::updateSensorState( float delta )
{
   // The seven-test gate, in original order.
   if( gSSSimStep == SSSS_SENSOR_ZERO )                   // NaN returns too
      return;
   if( !vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
      return;
   if( pilotRecord == 0 )
      return;
   if( destructionState != 0 )
      return;
   if( ssMissionStartFlag == 0 )
      return;
   if( gSSEditEventState != 0 )
      return;
   if( orderFlags.test( SS_VEHICLE_ORDER_SENSOR_UPDATE_BLOCK ) )
      return;

   // The order event: a tracked target exists and its type word does not carry 0x10000.
   if( trackedTarget != 0 &&
       !trackedTarget->getType().test( SSTargetableObjectType ) )
   {
      // Clears bit 7 of the same word the gate above read as a byte, before the event is built.
      vehicleStateFlags.clear( SS_VEHICLE_STATE_TARGET_SCORE_ARMED );

      ssPostSquadOrder( SSSS_ORDER_SPEAK, this, SSSS_ORDER_CODE, SSSS_ORDER_TARGET, 0, 0 );
   }

   // Six timer updates, in original order (0x8d8 before 0x8c8); only the last result is used.
   (void) selectionChangedTimer.update( delta );
   (void) aiSubNetworkTimer.update( delta );
   (void) componentAiTimer.update( delta );
   (void) firingLineTimer.update( delta );
   (void) aiStateTimer.update( delta );
   if( selectionContainsTimer.update( delta ) )
      reactToNearbyHostile();

   // The shield block. readTimerIfRunning returns the 1e31 sentinel for a stopped timer, so a
   // stopped timer takes the else arm.
   if( blastAlertTimer.elapsed() < SSSS_SENSOR_HOLD_SECONDS )
   {
      taskController->setStateIfPermitted( 1 );

      if( ( mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_SHIELD_CAPACITOR >> 16 ) ) != 0 )
      {
         // The capacity is read three times: the null test and the zero test, then again for the
         // fraction, then again as the argument.
         if( shieldCapacity( &shieldRecord ) != SSSS_SENSOR_ZERO )
         {
            // level / defB4, the 0..1 fraction; no zero
            // guard; compared against a double.
            if( (double) ( shieldRecord.strength / shieldCapacity( &shieldRecord ) ) < SSSS_SHIELD_LOW_FRACTION )
            {
               // The float is parameter 4 and the manager flag parameter 5.
               shieldCapacitorRecord.drawFromSubsystemReserve( &shieldRecord.strength,
                                             this,
                                             shieldCapacity( &shieldRecord ),
                                             SS_VEH_ON_SERVER( this ) );

               // SSSubsystemEnable::clampDirty on the shield record.
               shieldRecord.clampDirty = 1;
            }
         }
      }
   }
   else
   {
      // False for a NaN, so a NaN heat clears the state.
      taskController->setStateIfPermitted( zigzag > SSSS_HEAT_THRESHOLD );
   }

   // The sensor sweep. The position is passed by value (twelve bytes) as parameter 4 and the
   // delta as parameter 5. The identical call appears in advanceNetObjectSubsystems.
   sensorRecord.updateContacts( this, 0,
                             transform.p, delta );

   // The selection timer's pending bit, not gated on the tracked target.
   if( vehicleStateFlags.test( SS_VEHICLE_STATE_SELECTION_TRACKED ) )
   {
      if( selectionChangedTimer )
         onSelectionChanged();
   }

   // The four target-gated dispatches. All four share one gate and each consumes its own timer's
   // pending bit; the bits are consumed only when the gate passes, so a this with no target
   // accumulates them. The 0x888 arm calls two functions, the second not conditional on anything
   // else.
   if( trackedTarget != 0 &&
       vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) )
   {
      if( firingLineTimer )
         checkTargetInFiringLine();

      if( aiSubNetworkTimer )
      {
         evaluateAiSubNetwork();
         updatePartCentroid();
      }

      if( componentAiTimer )
         updateComponentsAndAi();

      if( aiStateTimer )
         updateAiStateFromNetwork();
   }

   // Chatter, arm one: no tracked target. The timer is reset only when all three conditions hold;
   // the squawk flag gates the message, not the reset.
   {
      Timer *chatTimer = &chatterTimer;

      if( chatTimer->getElapsed() > noTargetChatterPeriod &&
          trackedTarget == 0 &&
          blastAlertTimer.elapsed() > SSSS_CHAT_HOLD_SECONDS )
      {
         if( gSquawkChatEnabled != 0 )
            (void) maybePostRandomChatMessage( 0x25, 4,
                                                        SSSS_CHAT_PROBABILITY, 0.0f, 0 );

         chatTimer->reset();
      }
   }

   // Chatter, arm two: has a tracked target. The four candidate messages are tried in order until
   // one is posted; each call returns 0 when its own probability roll fails. The squawk flag gates
   // the messages but not the reset on this arm either.
   {
      Timer *chatTimer = &chatterTimer;

      if( chatTimer->getElapsed() > hasTargetChatterPeriod &&
          trackedTarget != 0 )
      {
         if( gSquawkChatEnabled != 0 )
         {
            if( !maybePostRandomChatMessage( 0x16, 4, SSSS_CHAT_PROBABILITY, 0.0f, 0 ) &&
                !maybePostRandomChatMessage( 0x2b, 1, SSSS_CHAT_PROBABILITY, 0.0f, 0 ) &&
                !maybePostRandomChatMessage( 0x12, 2, SSSS_CHAT_PROBABILITY, 0.0f, 0 ) )
               (void) maybePostRandomChatMessage( 0x06, 2, SSSS_CHAT_PROBABILITY, 0.0f, 0 );
         }

         chatTimer->reset();
      }
   }

   // The command queue pop: only the last entry is looked at. The vector is a pointer array
   // (element size 4) even though the entries themselves are records.
   if( trackedTarget != 0 )
      return;
   if( orderList.size() == 0 )
      return;

   if( orderList.last()->kind == 2 )
      popOwnerCommandEntry();
}

// The suppress tests are orderFlags.test(), buf is declared after the order, and a StaticShape's team comes through
// StaticShape::getTeam() (Int32), which widens the byte.
void Vehicle::reactToNearbyHostile()
{
   if( trackedTarget != 0 )
      return;
   if( orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )
      return;

   SimContainerQuery query;
   SimContainer *container;
   SimContainer **cursor;

   query.id = 0;
   query.type = -1;
   query.mask = SS_AI_BOX_QUERY_MASK;
   query.detail = SimContainerQuery::DefaultDetail;

   // The minimum corner: the position, then reduced by the half extent.
   query.box.fMin = getTransform().p;

   // Three immediate stores of 40.0f into a Point3F local.
   Point3F half( SS_AI_BOX_HALF_EXTENT, SS_AI_BOX_HALF_EXTENT, SS_AI_BOX_HALF_EXTENT );

   query.box.fMin -= half;

   // The maximum corner: the position again, then raised.
   query.box.fMax = getTransform().p;
   query.box.fMax += half;

   SimContainerList hits;
   container = (SimContainer *) getManager()->findObject( SS_AI_CONTAINER_OBJECT_ID );
   container->findIntersections( query, &hits );

   // The cursor is initialised from the data pointer once; the end is recomputed from both the
   // count and the data pointer on every iteration.
   for( cursor = hits.address(); cursor != hits.address() + hits.size(); cursor++ )
   {
      SimObject *cand;
      UInt8 mask;

      cand = getManager()->findObject( hitCandidateKey( *cursor ) );

      if( cand == 0 )         continue;
      if( cand == this )   continue;

      // Two spellings of a team mask, chosen by two different class flags; the default when
      // neither is set is 0, which teamsHostile's own guard then rejects.
      mask = 0;
      if( ( cand->getType() & SS_AI_TYPE_VEHICLE_TEAM ) != 0 )
         mask = (UInt8) ( (Vehicle *) cand )->team;
      else if( ( cand->getType() & SS_AI_TYPE_STATIC_TEAM ) != 0 )
         mask = ( (StaticShape *) cand )->getTeam();

      // Both masks go through stack bytes first and the guard is the original one.
      bool hostile = teamsHostile( (UInt8) team, mask );
      if( !hostile ) continue;

      if( trackedTarget != 0 )
         continue;
      if( idIsInSelection( cand->getId() ) )
         continue;
      if( orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )
         continue;
      if( areAllPartsIntact() )
         continue;

      {
         queueAttackOrder( this, cand->getId() );

         char  buf[ 8 ];

         itoa( cand->getId(), buf, SS_AI_ITOA_RADIX );
         callVehicleScript( this, SS_AI_SCRIPT_ARGC,
                              &scriptOnAttacked,
                              idString,
                              buf );
         blastAlertTimer.start();
         maybePostRandomChatMessage( SS_AI_CHAT_BASE_INDEX,
                                              SS_AI_CHAT_WEIGHT,
                                              SS_AI_CHAT_PROBABILITY, // pushed first -> parameter 4
                                              0.0f,
                                              0 );
      }

      break;
   }

}

// the mean of the aim points of every mounted weapon that can
// currently hit the tracked target; failing that, the target's own position. That point is
// carried into the aim node's local frame and turned into an orientation, which is handed to two
// vehicle vtable slots: the turret-aiming convergence point. It also posts one 0x401 message
// event (sub-code 0x13) per weapon that has no firing solution; the
// class is the one inc/ssDamageState.h models.
void Vehicle::updatePartCentroid()
{
   // The accumulator is zeroed in ascending order, x then y then z: Point3F::set()'s three
   // statements, not a `x=y=z=0` chain.
   aimConvergencePoint.set( 0.0f, 0.0f, 0.0f );

   Int32 solved = 0;

   // The bound is re-read from the weapon array every iteration, and unlike updateWeaponFiring
   // this loop has no twelve-mount cap: it runs to the array's own count.
   for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
   {
      // The same in-body bound re-check and the same 312 stride.
      Weapon *w = mountItemChecked( weaponArray, i );
      if( !w )
         continue;

      // 56-byte per-mount records.
      SSVehicleMountSpawnRecord *slot = &mountRecords[ i ];

      // solveInterceptPoint( weapon, this, target, &slot->aimPoint, 0.0f, MODE ): the mode is
      // a field here, this.aimSolveMode, where updateWeaponFiring and
      // computeAimSolutionInLocalSpace both pass the literal 2.

      // Stored, then re-read from the record for the branch; a caller reads the store.
      slot->aimSolved = (UInt8) w->solveInterceptPoint( this, trackedTarget,
                                         slot->aimPoint(), 0.0f, aimSolveMode );

      if( slot->aimSolved != 0 )
      {
         aimConvergencePoint += *slot->aimPoint();
         solved++;
      }
      else if( vehicleDefinition->isArtillery != 0 )
      {
         SimMessageEvent *ev = new SimMessageEvent;

         ev->message = SS_SN_MSG_SUBCODE_LOST_PART;
         ev->address.set( this );

         getManager()->postCurrentEvent( ev );
      }
   }

   if( solved != 0 )
   {
      // acc / count; the branch above is the zero guard.
      aimConvergencePoint /= (float) solved;
   }
   else
   {
      // With nothing solved the centroid is the target's position, copied as three dwords. The
      // tracked target is dereferenced without a null test, and the loop above may have run zero
      // times precisely because there is no target.
      aimConvergencePoint = ( (SimMovement *) trackedTarget )->transform.p;
   }

   // The class flags decide which of two ways the point reaches the node frame, and the two are
   // not equivalent: one inverts the node transform, the other merely subtracts its position. A
   // this whose aim node is rotated relative to the hull gets a different answer from each.
   Point3F up, local, side;

   // By value through SimObject::getType(); the Tank class bit.
   if( getType() & SS_VEHICLE_TYPE_TANK )
   {
      // Into the this's own frame first (the world-to-local transform).
      Point3F inVehicle;
      m_mul( aimConvergencePoint, invTransform, &inVehicle );

      // The node transform, copied by value out of the shape instance (a 52-byte layout; see
      // inc/ssSensorNet.h).
      TMat3F node = esShapeInstance->getTransform( aimNodeIndex );

      // The original bytes are inc/m_mat3.h's TMat3F::inverse() expanded in place (812 of this
      // function's 1,919 bytes). A singular matrix is left uninverted rather than zeroed, and a
      // NaN determinant takes that path too; no guard is added (the same reading
      // inc/ssAimTracking.h records for computeAimSolutionInLocalSpace).
      node.inverse();

      m_Point3F_TMat3F_mul( &inVehicle, &node, &local );
   }
   else
   {
      // Into the this's frame, then the node's position alone is subtracted; its rotation is
      // ignored on this path.
      m_mul( aimConvergencePoint, invTransform, &local );

      const Point3F &np = esShapeInstance->getTransform( aimNodeIndex ).p;

      // local - node.p.
      local.x -= np.x;
      local.y -= np.y;
      local.z -= np.z;
   }

   // Normalise, unguarded: `*this *= 1.0f/len()` with m_Point3F_len,
   // not the approximate one updateSensorContacts uses.
   float len = m_Point3F_len( &local );
   float inv = SS_SN_ONE / len;
   local.x = inv * local.x;
   local.y = inv * local.y;
   local.z = inv * local.z;

   Point3F axisX;
   axisX.x = SS_SN_ONE;
   axisX.y = 0.0f;
   axisX.z = 0.0f;

   m_asm_cross3( &axisX, &local, &side );

   float len2 = m_Point3F_len( &side );
   float inv2 = SS_SN_ONE / len2;
   side.x = inv2 * side.x;
   side.y = inv2 * side.y;
   side.z = inv2 * side.z;

   m_asm_cross3( &local, &side, &up );

   // The flags word is -1, the original constant: every Matrix_Has* bit is set, including
   // Matrix_HasScale, so anything that later inverts this matrix takes the adjoint arm rather
   // than the transpose arm even though the basis is orthonormal.
   RMat3F basis;
   basis.flags = -1;

   basis.m[0][0] = up.x;    basis.m[0][1] = up.y;    basis.m[0][2] = up.z;
   basis.m[1][0] = local.x; basis.m[1][1] = local.y; basis.m[1][2] = local.z;
   basis.m[2][0] = side.x;  basis.m[2][1] = side.y;  basis.m[2][2] = side.z;

   EulerF euler;
   eulerFromMatrix( &euler, &basis );

   scaleAndClampControlAxes( (const Point3F *) &euler );
   scaleControlAxesBackToInput();

   setMaskBits( NetMaskRangePair );
}

//@WRITTEN 0x0047daa4 Vehicle::updateComponentsAndAi
void Vehicle::updateComponentsAndAi()
{
   if( vehicleDefinition->isArtillery != 0 )
   {
      if( notifyArtilleryOutOfAmmo() )
         return;
   }

   refreshPartRangesToTarget( this );
   updateMountReadyFlags();

   if( orderFlags.test( SS_VEHICLE_ORDER_ARTILLERY_HOLD ) )
      return;

   weaponArray->updateAllMountTransforms(
      &weaponAimAngles, &publishedTransform, false );

   for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
   {
      Weapon *comp = mountComponent( weaponArray, i );
      if( comp == 0 || mountAiRecord( this, i )->targetingBayesNet == 0 )
         continue;

      computeTargetRangeAndBearing( comp, i );
      mountAiRecord( this, i )->targetingBayesNet->evaluateNetwork();

      // A NaN takes the skip.
      if( !( mountAiRecord( this, i )->netFire > 0.5f ) )
         continue;

      setEffectFlagAndPlay( 0 );
      setMaskBits( NetMaskMountFlag0 << i );
      weaponArray->fireMountIfReady( i, this,
                            mountAiRecord( this, i )->aimPoint(),
                            trackedTarget, 2 );

      if( comp->typeDefinition->hasChargeTime != 0
          && trackedTarget->getType().test( 0x200 ) )
         ( (Vehicle *) trackedTarget )->applyEnabledStateChange( ownerClientId, SSSS_LOCK_INCOMING );

      comp->chargeStartTime = comp->getManager()->getCurrentTime();
      gatherPartStateForComponent( i );
   }
}

// For each mount, the projectile definition's range over the distance to the tracked target, plus
// 0.5, capped at 1.0, stored in the mount's AI record.  Called by updateVehicleComponentsAndAi.
//@WRITTEN 0x0047dc44 refreshPartRangesToTarget
static void refreshPartRangesToTarget( Vehicle *vehicle )
{
   float dist = vehicle->aiDistanceToObject( vehicle->trackedTarget );

   for( Int32 i = 0; i < vehicle->weaponArray->mounts.size(); i++ )
   {
      Weapon *comp = mountComponent( vehicle->weaponArray, i );
      if( comp == 0 )
         continue;

      float range = comp->projectileDef->range;
      float r     = range / dist;
      mountAiRecord( vehicle, i )->netRange = min( 1.0f, r + 0.5f );
   }
}

// The same three-way split as the Turret's, on a Vehicle, writing into the mount records instead
// of an inline float array.  The count is the mount array's own, so hardPointAt's guard is dead
// here, unlike the Turret's; that is why the two are not one function.
void Vehicle::updateMountReadyFlags()
{
   Int32 i;

   // The WeaponArray pointer and the count are both re-read every iteration.
   for( i = 0; i < weaponArray->mounts.size(); ++i )
   {
      Weapon *const mount = hardPointAt( weaponArray, i );

      // A null mount writes nothing; the charge byte is tested again inside Weapon::charged().
      if( mount != 0 && mount->typeDefinition->hasChargeTime )
         mountRecords[ i ].netWeaponLock = mount->charged();
      else if( mount != 0 )
         mountRecords[ i ].netWeaponLock = 1.0f;
   }
}

// a callee of updateVehicleComponentsAndAi: staggers the
// next-fire times of every other mount in mount n's group so a group of k identical weapons fires
// evenly across one interval. It counts the mounts sharing mount n's type id (c[0x4c], with no
// null test on c); with one or none it returns. per = interval( c ) / same; it
// returns when per >= the pilot record's fireFreq factor. Then for each other mount j in the
// group whose interval is not 0.0f (a NaN is skipped too),
// cj[0x80] = the manager's time + per.
//@WRITTEN 0x0047ddc0 Vehicle::gatherPartStateForComponent
void Vehicle::gatherPartStateForComponent( Int32 n )
{
   Weapon *comp = mountComponent( weaponArray, n );

   Int32 same = 0;
   for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
   {
      Weapon *ci = mountComponent( weaponArray, i );
      if( ci == 0 )
         continue;
      if( ci->typeId == comp->typeId )
         same++;
   }

   if( same <= 1 )
      return;

   float per = comp->fireInterval() / (float) same;
   if( per >= pilotRecord->aiFactors[ SS_PILOT_AI_fireFreq ] )
      return;

   Int32 j = nextMountInSameGroup( n );
   while( j != n )
   {
      Weapon *cj = mountComponent( weaponArray, j );
      if( cj != 0 && cj->fireInterval() != 0.0f )
      {
         float fireAt = getManager()->getCurrentTime() + per;
         cj->nextFireTime = fireAt;
      }
      j = nextMountInSameGroup( j );
   }
}

// The Turret's walk written out again for the Vehicle's mount array.  A null slot is skipped, and
// the group is read off the current mount at each compare.
Int32 Vehicle::nextMountInSameGroup( Int32 n )
{
   // The starting mount, through the same bounds-checked fetch; an `n` past the array end yields
   // null here and the function refuses.
   Weapon *cur = mountWeaponAt( weaponArray, n );

   if( !cur )
      return SsMountGroupNone;

   // Forward, from n+1.
   for( Int32 i = n + 1; i < weaponArray->mounts.size(); i++ )
   {
      Weapon *s = mountWeaponAt( weaponArray, i );

      if( s && mountGroupOf( s ) == mountGroupOf( cur ) )
         return i;
   }

   // The wrap, bounded by n.
   for( Int32 i = 0; i < n; i++ )
   {
      Weapon *s = mountWeaponAt( weaponArray, i );

      if( s && mountGroupOf( s ) == mountGroupOf( cur ) )
         return i;
   }

   return SsMountGroupNone;
}

// One BayesNetInstance per weapon mount, replacing whatever instance the mount held.  There is no
// pilot-record test (the other three loaders have one); the loop runs while every bind succeeds.
//@WRITTEN 0x0047dfe4 Vehicle::loadTargetingBayesNet
bool Vehicle::loadTargetingBayesNet( char *netName )
{
   if( !*netName )
      return false;

   ResourceManager *rm = SimResource::get( manager );
   if( rm )                                                         // a null manager skips to the shared `return false`
   {
      Resource<BayesNet> bn( rm->load( netName, true ) );
      if( bool( bn ) )
      {

         bool ok = true;
         for( Int32 i = 0; ok && i < weaponArray->mounts.size(); i++ )
         {
            delete mountRecords[ i ].targetingBayesNet;
            mountRecords[ i ].targetingBayesNet = new BayesNetInstance( bn );

            ok &= ( mountRecords[ i ].targetingBayesNet != 0 );
            ok &= mountRecords[ i ].targetingBayesNet->registerStateVariable( "Range", &mountRecords[ i ].netRange );
            ok &= mountRecords[ i ].targetingBayesNet->registerStateVariable( "Weapon Lock", &mountRecords[ i ].netWeaponLock );
            ok &= mountRecords[ i ].targetingBayesNet->registerStateVariable( "Weapon Ready", &mountRecords[ i ].netWeaponReady );
            ok &= mountRecords[ i ].targetingBayesNet->registerStateVariable( "Fire", &mountRecords[ i ].netFire );
         }
         return ok;
      }
   }
   return false;
}

// Retail 1.000 (0x47CBC0) replaces the previous instance without deleting it; the stable build
// deletes it first. The registerStateVariable results are discarded, and every path
// returns false, even for a fully bound net.
#line 858
//@WRITTEN 0x0047e1cc Vehicle::loadPilotSkillBayesNet
bool Vehicle::loadPilotSkillBayesNet( char *netName )
{
   if( !pilotRecord )
      return false;
   if( !*netName )
      return false;

   ResourceManager *rm = SimResource::get( manager );
   if( rm )                                                         // a null manager skips to the shared `return false`
   {
      Resource<BayesNet> bn( rm->load( netName, true ) );
      if( bool( bn ) )
      {

         // stable build: free the instance of an earlier load (setPilotId reloads)
         delete pilotSkillNet;
#line 873
         pilotSkillNet = new BayesNetInstance( bn );
         bool bound = ( pilotSkillNet != 0 );
         pilotSkillNet->registerStateVariable( "Veteran", &veteranInput );
         pilotSkillNet->registerStateVariable( "Rookie", &rookieInput );
         pilotSkillNet->registerStateVariable( "armed", &armedInput );
         pilotSkillNet->registerStateVariable( "unarmed", &unarmedInput );
         pilotSkillNet->registerStateVariable( "Left", &leftInput );
         pilotSkillNet->registerStateVariable( "Right", &rightInput );
         pilotSkillNet->registerStateVariable( "Straight", &straightInput );
         pilotSkillNet->registerStateVariable( "targetLeftBody", &targetLeftBodyOutput );
         pilotSkillNet->registerStateVariable( "targetRightBody", &targetRightBodyOutput );
         pilotSkillNet->registerStateVariable( "targetBody", &targetBodyOutput );
         pilotSkillNet->registerStateVariable( "targetWeapon", &targetWeaponOutput );
         pilotSkillNet->registerStateVariable( "targetRandom", &targetRandomOutput );
      }
   }
   return false;
}

// Twenty-nine binds, ANDed together.
//@WRITTEN 0x0047e3a0 Vehicle::loadDetectionBayesNet
bool Vehicle::loadDetectionBayesNet( char *netName )
{
   if( !pilotRecord )
      return false;
   if( !*netName )
      return false;

   ResourceManager *rm = SimResource::get( manager );
   if( rm )                                                         // a null manager skips to the shared `return false`
   {
      Resource<BayesNet> bn( rm->load( netName, true ) );
      if( bool( bn ) )
      {

         // stable build: free the instance of an earlier load (setPilotId reloads);
         // retail 1.000 0x47CD94 overwrites it
         delete detectionNet;
         detectionNet = new BayesNetInstance( bn );
#line 909
         bool ok = ( detectionNet != 0 );
         ok &= detectionNet->registerStateVariable( "TrgtYes", &targetTouchedInput );
         ok &= detectionNet->registerStateVariable( "TrgtNo", &targetUntouchedInput );
         ok &= detectionNet->registerStateVariable( "TFYes", &blastAlertActiveInput );
         ok &= detectionNet->registerStateVariable( "TFNo", &blastAlertExpiredInput );
         ok &= detectionNet->registerStateVariable( "Undetected", &undetectedInput );
         ok &= detectionNet->registerStateVariable( "Detected", &detectedInput );
         ok &= detectionNet->registerStateVariable( "Targetuers1", &targetSlotFirstInput );
         ok &= detectionNet->registerStateVariable( "Targetuers2", &targetSlotSecondInput );
         ok &= detectionNet->registerStateVariable( "Targetuersn", &targetSlotLaterInput );
         ok &= detectionNet->registerStateVariable( "AgrHi", &aggressionHighInput );
         ok &= detectionNet->registerStateVariable( "AgrLo", &aggressionLowInput );
         ok &= detectionNet->registerStateVariable( "fitHi", &fitnessHighInput );
         ok &= detectionNet->registerStateVariable( "fitLo", &fitnessLowInput );
         ok &= detectionNet->registerStateVariable( "Frontal", &frontalInput );
         ok &= detectionNet->registerStateVariable( "Behind", &behindInput );
         ok &= detectionNet->registerStateVariable( "armed", &armedInput );
         ok &= detectionNet->registerStateVariable( "unarmed", &unarmedInput );
         ok &= detectionNet->registerStateVariable( "DmgHi", &targetDamageHighInput );
         ok &= detectionNet->registerStateVariable( "DmgMed", &targetDamageMedInput );
         ok &= detectionNet->registerStateVariable( "DmgLo", &targetDamageLowInput );
         ok &= detectionNet->registerStateVariable( "circle", &circleOutput );
         ok &= detectionNet->registerStateVariable( "flank", &flankOutput );
         ok &= detectionNet->registerStateVariable( "zigzag", &zigzag );
         ok &= detectionNet->registerStateVariable( "snipe", &snipeOutput );
         ok &= detectionNet->registerStateVariable( "ram", &ramOutput );
         ok &= detectionNet->registerStateVariable( "straffe", &straffeOutput );
         ok &= detectionNet->registerStateVariable( "straightstop", &straightStop );
         ok &= detectionNet->registerStateVariable( "Veteran", &veteranInput );
         ok &= detectionNet->registerStateVariable( "Rookie", &rookieInput );
         return ok;
      }
   }
   return false;
}

//@WRITTEN 0x0047e73c Vehicle::loadAggressionBayesNet
bool Vehicle::loadAggressionBayesNet( char *netName )
{
   if( !pilotRecord )
      return false;
   if( !*netName )
      return false;

   ResourceManager *rm = SimResource::get( manager );
   if( rm )                                                         // a null manager skips to the shared `return false`
   {
      Resource<BayesNet> bn( rm->load( netName, true ) );
      if( bool( bn ) )
      {

         // stable build: free the instance of an earlier load (setPilotId reloads);
         // retail 1.000 0x47D130 overwrites it
         delete aggressionNet;
         aggressionNet = new BayesNetInstance( bn );
#line 961
         bool ok = ( aggressionNet != 0 );
         ok &= aggressionNet->registerStateVariable( "agrHi", &aggressionHighInput );
         ok &= aggressionNet->registerStateVariable( "agrLo", &aggressionLowInput );
         ok &= aggressionNet->registerStateVariable( "imArmed", &ownArmedInput );
         ok &= aggressionNet->registerStateVariable( "imUnarmed", &ownUnarmedInput );
         ok &= aggressionNet->registerStateVariable( "fitHi", &fitnessHighInput );
         ok &= aggressionNet->registerStateVariable( "fitLo", &fitnessLowInput );
         ok &= aggressionNet->registerStateVariable( "retreat", &netRetreat );
         return ok;
      }
   }
   return false;
}

// Writes the mount AI record's score and aim point; every early exit leaves the score 0.  The
// score is the sum of up to five terms over the term count: charge (the weapon must have charged
// long enough, else exit), ammo (none left exits), energy (after topping up), aim (one minus a
// slope times the target's distance from the aim line, forced to -10000 when the target is
// behind) and time (the fraction of the flight time elapsed), each weighted by one minus the
// distance over the definition's range.  With the artillery flag the score is instead 1 or 0
// on the aim's cosine.
//@WRITTEN 0x0047e8d4 Vehicle::computeTargetRangeAndBearing
void Vehicle::computeTargetRangeAndBearing( Weapon *w, Int32 i )
{
   mountRecords[ i ].netWeaponReady = 0.0f;

   if( w == 0 )
      return;
   if( !w->ready() )
      return;
   if( !mountRecords[ i ].aimSolved )
      return;

   Int32 terms = 0;
   float score = 0.0f;

   float dist = aiDistanceToObject( trackedTarget );
   float frac = 1.0f - dist / w->projectileDef->range;

   mountRecords[ i ].netWeaponReady = 0.0f;

   // The two tests share one return label, so the range test below reloads the definition.
   if( !vehicleStateFlags.test( SS_VEHICLE_STATE_TARGET_SCORE_ARMED )
       || !( dist > w->projectileDef->armDistance ) )
      return;
   if( dist > w->projectileDef->range )
      return;

   if( w->typeDefinition->hasChargeTime != 0 )
   {
      if( !w->charged() )
         return;
      score += frac;
      terms++;
   }

   bool usesAmmo = w->typeDefinition->usesAmmo;
   if( usesAmmo )
   {
      if( w->ammoCount == 0 )
         return;
      score += (float) w->ammoCount / (float) w->ammoCapacity * frac;
      terms++;
   }

   bool usesEnergy = !usesAmmo;
   if( usesEnergy )
   {
      if( w->energyFraction() < 0.1f
          && ( mountState.mountedTypeBytes[ 1 ] & ( SS_MOUNTED_TYPE_CAPACITOR >> 8 ) ) != 0
          && blastAlertTimer.elapsed() < 10.0f )
      {
         float capacity = reactorState.capacity();
         float want     = reactorState.levelFraction()
                          * capacity;

         if( !( capacity > 0.01 ) )
            return;

         if( !capacitorRecord.drawFromSubsystemReserve( &want, this, capacity,
                                            SS_VEH_ON_SERVER( this ) ) )
            return;

         reactorState.setLevelClamped( want / capacity );
      }

      if( frac > 0.0f )
         score += w->energyFraction() * frac;
      else
         score += frac;
      terms++;
   }

   Point3F toAim, toTarget;
   TMat3F  xform;
   computeAimedMountWorldTransform( &xform );

   float len = pointDistance( xform.p, *mountRecords[ i ].aimPoint() );

   // m_mul( Point3F( 0, len, 0 ), xform, &aim ).
   m_mul( Point3F( 0.0f, len, 0.0f ), xform, &*mountRecords[ i ].muzzleAimPoint() );

   toAim = *mountRecords[ i ].muzzleAimPoint();
   toAim -= xform.p;
   toTarget = aimConvergencePoint;
   toTarget -= xform.p;

   float dot    = m_asm_dot3( &toAim, &toTarget );
   float cosang = dot / ( toAim.len() * toTarget.len() );

   if( cosang < 0.0f )
      score = -10000.0f;

   float offLine;
   if( cosang * cosang >= 0.9999f )
      offLine = 0.0f;
   else
      offLine = m_sqrt( 1.0f - cosang * cosang ) * len;

   if( w->typeDefinition->hasChargeTime != 0 )
      score += 1.0f - ( 1.0L / 30.0L ) * offLine;
   else
      score += 1.0f - 0.2L * offLine;
   terms++;

   float elapsed = getManager()->getCurrentTime() - w->chargeStartTime;
   float flight  = dist / w->projectileSpeed;
   if( w->typeDefinition->hasChargeTime != 0 )
      flight += 2.0f * flight * ( 1.0f - frac );

   score += min( 1.0f, elapsed / flight );
   terms++;

   // The artillery byte replaces the average with an alignment verdict.
   if( vehicleDefinition->isArtillery != 0 )
   {
      if( cosang < 0.9999f )
         score = 0.0f;
      else
         score = 1.0f;
   }
   else
      score /= terms;

   mountRecords[ i ].netWeaponReady = score;
}

// |other->position - this->position|, the vector being other -
// vehicle (the subtraction's order; for a length it makes no difference). The call is
// m_Point3F_len, __cdecl.
//
// A Vehicle member: as a free function taking the vehicle, its registers and other's came out swapped.
//@WRITTEN 0x0047eed8 Vehicle::aiDistanceToObject
float Vehicle::aiDistanceToObject( SimObject *other )
{
   if( other != 0 )
      return m_dist( ( (SimMovement *) other )->transform.p,
                     transform.p );
   return 0.0f;
}

//@WRITTEN 0x0047ef48 Vehicle::onSelectionChanged
void Vehicle::onSelectionChanged()
{
   SimObject *cand = pickBestTarget();

   if( orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )
   {
      setTrackedTarget( cand );
      return;
   }

   if( cand != trackedTarget )
   {
      SimObjectId id = cand ? cand->getId() : 0;

      if( cand != 0 && trackedTarget == 0
          && cand->getType().test( SSTargetableObjectType ) )
         (void) maybePostRandomChatMessage( 0x1f, 1, 0.25f, 0.0f, 0 );

      char buf[ 12 ];
      itoa( id, buf, 10 );
      callVehicleScript( this, 3, &scriptOnNewTarget,
                           idString, buf );

      queueAttackOrder( this, id );
   }

   if( vehicleDefinition->isArtillery != 0 )
      return;
   if( trackedTarget == 0 )
      return;

   evaluateBayesNetIfPresent();
   if( !( (double) netRetreat > 0.6 ) )
      return;

   queueRetreatOrder( this );
   (void) maybePostRandomChatMessage( 0x1c, 2, 0.25f, 3.0f, 0 );
}

//@WRITTEN 0x0047f0f0 Vehicle::pickBestTarget
SimObject *Vehicle::pickBestTarget()
{
   Vector<Sensor::Blip> &contacts = sensorRecord.contacts;
   if( pilotRecord == 0 )
      return 0;

   float best    = -1.0f;
   SimObject *bestObj = 0;

   if( trackedTarget != 0 &&
       trackedTarget->getType().test( SSTargetableObjectType ) )
   {
      bestObj = trackedTarget;
      best    = bestTargetScore;
      if( trackedTarget->getType().test( 0x200 )
          && ( (Vehicle *) trackedTarget )->isRetreating() )
      {
         best = (float) ( best * 0.95 );
         if( best < 0.01 )
         {
            best    = -1.0f;
            bestObj = 0;
         }
      }
   }
   else
      bestTargetScore = 0;

   for( Sensor::Blip *e = contacts.begin();
        e != contacts.end();
        e++ )
   {
      if( !e->objectFlags.test( 0x10000 ) )
         continue;
      if( !e->objectFlags.test( 0x800200 ) )
         continue;
      if( !maskTeamsHostile( (UInt8) team, e->teamMask ) )
         continue;
      if( idIsInSelection( e->objectId ) )
         continue;
      if( !( e->distance < pilotRecord->aiFactors[ SS_PILOT_AI_activateDist ]
             || trackedTarget && trackedTarget->getId() == e->objectId
                && pilotRecord->aiFactors[ SS_PILOT_AI_activateDist ] + pilotRecord->aiFactors[ SS_PILOT_AI_deactivateBuff ] > e->distance ) )
         continue;

      SimObject *obj = getManager()->findObject( (SimObjectId) e->objectId );
      if( obj == 0 )
         continue;
      if( obj->getType().test( 0x200 ) && ( (Vehicle *) obj )->isRetreating() )
         continue;

      // TERM 1, range: 2 * ( 1 - distance / range ).
      e->targetScore = 0;
      e->targetScore = ( 1.0f - e->distance / pilotRecord->aiFactors[ SS_PILOT_AI_activateDist ] ) * 2.0f
                               + e->targetScore;

      Point3F rel, fwd;
      TMat3F xform;
      computeAimedMountWorldTransform( &xform );

      rel = e->position;
      rel -= xform.p;

      Point3F ahead( 0.0f, e->distance, 0.0f );
      m_Point3F_TMat3F_mul( &ahead, &xform, &fwd );
      fwd -= xform.p;

      const float dot    = m_asm_dot3( &rel, &fwd );
      const float cosA   = dot / ( m_Point3F_len( &rel ) * m_Point3F_len( &fwd ) );
      const float miss   = m_sqrt( 1.0f - cosA * cosA ) * e->distance;
      e->targetScore = (float) ( ( 1.0 - (double) miss / ( (double) e->distance * 0.35 ) )
                                         + e->targetScore );

      Point3F row1;
      getRotation().getRow( 1, &row1 );
      Point3F vRot;
      m_mul( ( (SimMovement *) obj )->getLinearVelocity(), (RMat3F) getRotation(), &vRot );
      const float closing = m_asm_dot3( &row1, &vRot );
      const float speed   = m_Point3F_len( &( (SimMovement *) obj )->lVelocity );
      if( speed != 0.0f )
      {
         e->targetScore = closing / speed + e->targetScore;
         e->targetScore = (float) ( fabs( (double) ( closing / speed ) ) + e->targetScore );
      }

      // TERM 4, formation count: 1 - (n-1)/2 for the tracked one, 1 - n/2 otherwise (signed /2).
      if( trackedTarget != 0 && trackedTarget->getId() == e->objectId )
         e->targetScore = (float) ( 1 - ( getAttachmentTargetId( obj ) - 1 ) / 2 )
                                  + e->targetScore;
      else
         e->targetScore = (float) ( 1 - getAttachmentTargetId( obj ) / 2 )
                                  + e->targetScore;

      WeaponArray *w = classifyTargetVisibility( obj );
      if( w != 0 )
      {
         if( w->weaponCount() == 0 )
            e->targetScore -= 2.0f;
         else
            e->targetScore = (float) ( w->weaponCount() / w->mounts.size() )
                                     + e->targetScore;
      }

      for( Int32 i = 0; i < touchList.size(); i++ )
         if( touchList[ i ].id == e->objectId )
            e->targetScore = 1.0f + e->targetScore;

      // TERM 7, line of fire: ( score + 3 ) * 1.5 when clear, score - 2 when not.
      Point3F aim = aimPointWorld( obj );
      if( isTargetInLineOfFire( &aim, (SimObjectId) e->objectId ) )
      {
         e->targetScore = 3.0f + e->targetScore;
         e->targetScore = 1.5f * e->targetScore;
      }
      else
         e->targetScore -= 2.0f;

      const float calm = 1.0f - pilotRecord->aiFactors[ SS_PILOT_AI_skill ];
      e->targetScore = (float) ( (double) ssGameRandom.getInt() * SS_RANDOM_UNIT * calm * 2.0
                                         + e->targetScore );

      // TERM 9, +0.5 for the live tracked target.
      if( trackedTarget != 0 && trackedTarget->getId() == e->objectId
          && trackedTarget->getType().test( SSTargetableObjectType ) )
         e->targetScore = e->targetScore + 0.5f;

      if( orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )
      {
         if( taskController->targetBlock.target != 0
             && taskController->targetBlock.target->getId() == e->objectId )
            e->targetScore = e->targetScore * 4.0f;
      }

      if( trackedTarget != 0 )
         if( trackedTarget->getId() == e->objectId && best == bestTargetScore )
            best = 0.0f;

      if( e->targetScore > best )
      {
         best    = e->targetScore;
         bestObj = obj;
      }
   }

   bestTargetScore = best;
   return bestObj;
}

// Seven input neurons, one evaluateNetwork call and five outputs; the winner chooses the aim
// solve mode, one of five.  The inputs are three pairs and a singleton: two values and their
// complements, the positive and negated halves of one signed value, and an absolute value.  Both
// geometry vectors are flattened to the ground plane and normalised without a zero test; the
// perpendicular is flipped to this vehicle's side.  The choice is first-past-the-post, not a
// maximum: the incumbent output is cached once and every compare uses the cache.
void Vehicle::evaluateAiSubNetwork()
{
   SimMovement *target;
   WeaponArray *vis;

   if( pilotSkillNet == 0 )
      return;

   target = dynamic_cast<SimMovement *>( trackedTarget );
   if( target == 0 )
      return;

   // Input ONE and its complement.  The value is copied as a DWORD from a field of
   // another object and then read back as a float; written that way.
   veteranInput =
      pilotRecord->aiFactors[ SS_PILOT_AI_skill ];
   rookieInput = SS_AI_ONE - veteranInput;

   // Input TWO: a ratio of two integers (two integer conversions), not of two floats.
   vis = classifyTargetVisibility( target );
   if( vis != 0 )
   {
      const Int32 n = vis->weaponCount();
      armedInput = (float) n / (float) vis->mounts.size();
   }
   else
   {
      armedInput = 0.0f;
   }
   unarmedInput = SS_AI_ONE - armedInput;

   // THE delta, target minus self, then flattened, then normalised.
   Point3F d = target->getTransform().p;
   d -= getTransform().p;
   d.z = 0.0f;
   d.normalize();

   // THE ground-PLANE PERPENDICULAR: ( d.y, -d.x, 0 ).
   Point3F perp( d.y, -d.x, 0.0f );

   // THE TARGET'S forward -- ROW 1 of its transform, flattened, then normalised.
   Point3F targetForward;
   target->getTransform().getRow( 1, &targetForward );
   targetForward.z = 0.0f;
   targetForward.normalize();

   // MY forward, row 1 of MY transform, flattened -- and NOT normalised.
   Point3F myForward;
   getTransform().getRow( 1, &myForward );
   myForward.z = 0.0f;

   // dot( myForward, perp ); a NaN dot flips the perpendicular.
   if( m_dot( myForward, perp ) < SS_AI_ZERO )
      perp *= SS_AI_MINUS_ONE;

   // Three zeroes, and the third slot is never read again.
   Point3F dots( 0.0f, 0.0f, 0.0f );

   dots.y = m_dot( d, targetForward );
   dots.x = m_dot( perp, targetForward );

   // fabs on a double.
   straightInput = (float) fabs( (double) dots.y );

   // The signed input, split.  The two arms store the two fields in opposite orders.
   if( dots.x < SS_AI_ZERO )
   {
      leftInput = 0.0f;
      rightInput = -dots.x;
   }
   else
   {
      rightInput = 0.0f;
      leftInput = dots.x;
   }

   pilotSkillNet->evaluateNetwork();

   // The incumbent is cached ONCE and every compare uses the cache.
   const float incumbent = targetBodyOutput;
   aimSolveMode = SS_AI_AIM_BODY;

   if( targetWeaponOutput > incumbent )
   {
      aimSolveMode = SS_AI_AIM_WEAPON;
      return;
   }
   if( targetLeftBodyOutput > incumbent )
   {
      aimSolveMode = SS_AI_AIM_LEFT_BODY;
      return;
   }
   if( targetRightBodyOutput > incumbent )
   {
      aimSolveMode = SS_AI_AIM_RIGHT_BODY;
      return;
   }
   if( targetRandomOutput > incumbent )
   {
      aimSolveMode = SS_AI_AIM_RANDOM;
   }
}

//@ 0x0047fb0c
bool Vehicle::hasVectorId( UInt32 id )
{
   for( Vector<unsigned int>::iterator itr = knownIds.begin(); itr != knownIds.end(); itr++ )
      if( *itr == id )
         return true;
   return false;
}

// the second emission of ssComponentRotation.cpp's one-step angle wrap (byte-identical
// with its own pool).  Nothing in the image calls this copy.
//@ 0x0047fb40
static float wrapAngleOnce( float a )
{
   if( a > M_PI )
      a -= SS_TWO_PI_F;
   else if( a < -M_PI )
      a = SS_TWO_PI_F + a;
   return a;
}

// Maps an input-unit steering pair into wire units and clamps it: aimAngles.x is the input's x
// scaled by aimLimits.x over aimLimitsFull.x, clamped to +-aimLimits.x, and z likewise.  The y
// component is never read or written.
//@WRITTEN 0x0047fb94 Vehicle::scaleAndClampControlAxes
void Vehicle::scaleAndClampControlAxes( const Point3F *axes )
{
   aimAngles.x = axes->x * aimLimits.x / aimLimitsFull.x;

   aimAngles.z = axes->z * aimLimits.z / aimLimitsFull.z;

   aimAngles.x = clampSymmetricValue( aimAngles.x, aimLimits.x );

   aimAngles.z = clampSymmetricValue( aimAngles.z, aimLimits.z );
}

bool Vehicle::isTargetInLineOfFire( const Point3F *targetPoint, SimObjectId expectedId )
{

   // The definition's escape hatch, tested before anything is built.
   if( vehicleDefinition->isArtillery )
      return true;

   // SimCollisionInfo's own constructor and surfaces-vector destructor are the engine's, so this
   // is a plain local.
   SimCollisionInfo info;

   SimContainerQuery query;

   query.id   = getId();
   query.type = 0xffffffff;
   query.mask = 0xffffffff;

   // The ray runs from my aim point to the caller's target point.
   Point3F aim = aimPointWorld( this );

   query.box.fMin = aim;
   query.box.fMax = *targetPoint;

   // The world container, through the manager: the id is 7, SimRootContainerId
   // (inc/simEvDcl.h:42). findObject takes one argument.
   SimContainer *root = 0;
   root = findObject( getManager(), SimRootContainerId, root );

   // Cast the ray, then ask who was hit. Two null checks are missing as in the original: `root`'s vtable
   // is loaded with no test, and info.object is dereferenced with no test once
   // findLOS says true; either faults in the original.
   return root->findLOS( query, &info, SimCollisionImageQuery::Normal ) &&
          info.object->getId() == expectedId;
}

// no return value; the answer is written into the vehicle.
void Vehicle::checkTargetInFiringLine()
{
   Point3F point;
   Point3F aim = aimPointWorld( trackedTarget );

   point = aim;

   bool inLine = isTargetInLineOfFire( &point, trackedTarget->getId() );

   vehicleStateFlags.set( SS_VEHICLE_STATE_TARGET_SCORE_ARMED, inLine );
}

// sets the evidence, runs the evaluator, takes the argmax of
// six output nodes, applies two post-network overrides, publishes one boolean, returns the winner.
//
// The readiness sum over a weapon array is emitted twice by the original compiler, inlined, with
// different share expressions: the vehicle's own array divides two integers converted to float,
// the target's does an integer `1 / count`, so a target with two or more mounts
// contributes zero. Reproduced without repair.
//@WRITTEN 0x0047fdb4 Vehicle::aiEvaluateStateNetwork
Int32 Vehicle::aiEvaluateStateNetwork()
{
   if( pilotRecord == 0 )
      return 0;

   // The run timer ramp.  A NaN takes the body.  0.1 is an x87
   // long double.
   {
      const float t = blastAlertTimer.elapsed();

      blastAlertActiveInput = 0.0f;
      if( t < 10.0f )
         blastAlertActiveInput = (float) ( 1.0f - 0.1L * (long double) t );
      blastAlertExpiredInput = 1.0f - blastAlertActiveInput;
   }

   // Two floats copied as dwords off the pilot record (aiFactors[0] and [2]).
   veteranInput = pilotRecord->aiFactors[ 0 ];
   rookieInput = 1.0f - veteranInput;
   aggressionHighInput = pilotRecord->aiFactors[ 2 ];
   aggressionLowInput = 1.0f - aggressionHighInput;

   // This vehicle's weapon readiness summed over its mounts.
   ownArmedInput = 0.0f;

   if( weaponArray != 0 )
   {
      const float share = (float) weaponArray->weaponCount()
                          / (float) weaponArray->mounts.size();

      for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
      {
         Weapon *item = weaponArray->getMountItem( i );

         if( item != 0 && item->typeDefinition->usesAmmo != 0 )
            ownArmedInput = (float) item->ammoCount * share / (float) item->ammoCapacity
                            + ownArmedInput;
         else if( item != 0 )
            ownArmedInput = item->energyFraction() * share
                            + ownArmedInput;
      }
   }
   ownUnarmedInput = 1.0f - ownArmedInput;

   if( trackedTarget != 0 )
   {
      SimMovement *target = (SimMovement *) trackedTarget;
      armedInput = 0.0f;

      Int32 j;
      WeaponArray *targetArray =
            classifyTargetVisibility( target );
      if( targetArray != 0 )
      {
         const float share = (float) ( 1 / targetArray->mounts.size() );

         for( j = 0; j < targetArray->mounts.size(); j++ )
         {
            Weapon *item = (Weapon *) targetArray->mountedItem( j );

            if( item != 0 )
            {
               if( item->typeDefinition->usesAmmo != 0 )
                  armedInput = (float) item->ammoCount * share / (float) item->ammoCapacity
                                + armedInput;
               else
                  armedInput = item->energyFraction() * share
                                + armedInput;
            }
         }
      }
      unarmedInput = 1.0f - armedInput;

      // The target's damage, split three ways across four arms.
      float dmg = 1.0f - objectHealthFraction( target );
      if( dmg >= 0.67f )
      {
         targetDamageHighInput = ( dmg - 0.67f ) * 3.0f * 0.5f + 0.5f;
         targetDamageMedInput = ( 1.0f - targetDamageHighInput ) * 0.67f;
         targetDamageLowInput = 1.0f - targetDamageMedInput;
      }
      else if( dmg <= 0.33f )
      {
         dmg = 1.0f - dmg;
         targetDamageLowInput = ( dmg - 0.67f ) * 3.0f * 0.5f + 0.5f;
         targetDamageMedInput = ( 1.0f - targetDamageLowInput ) * 0.67f;
         targetDamageHighInput = 1.0f - targetDamageMedInput;
      }
      else if( dmg >= 0.5f )
      {
         targetDamageMedInput = ( 0.5f - dmg ) * 6.0f * 0.5f + 0.5f;
         targetDamageLowInput = ( 1.0f - targetDamageMedInput ) * 0.67f;
         targetDamageHighInput = 1.0f - targetDamageLowInput;
      }
      else
      {
         targetDamageMedInput = ( 1.0f - ( dmg - 0.5f ) * 6.0f ) * 0.5f + 0.5f;
         targetDamageHighInput = ( 1.0f - targetDamageMedInput ) * 0.67f;
         targetDamageLowInput = 1.0f - targetDamageLowInput;
      }

      // The target's slot index as three one-hot inputs.
      Int32 slot = targetSlotIndex();
      targetSlotFirstInput = ( slot == 0 ) ? 1.0f : 0.0f;
      targetSlotSecondInput = ( slot == 1 ) ? 1.0f : 0.0f;
      targetSlotLaterInput = ( slot > 1 ) ? 1.0f : 0.0f;

      Point3F row1;
      TMat3F xform;
      Point3F rel;
      computeAimedMountWorldTransform( &xform );

      getTransform().getRow( 1, &row1 );
      m_mul( target->lVelocity, (RMat3F) xform, &rel );
      const float dot = m_dot( row1, rel );
      const float len = target->lVelocity.len();

      if( len != 0.0f )
      {
         if( -dot > 0.0f )
         {
            frontalInput = -dot / len;
            behindInput = 1.0f - frontalInput;
         }
         else
         {
            behindInput = dot / len;
            frontalInput = 1.0f - behindInput;
         }
         detectedInput = frontalInput * 0.5f;
      }
   }

   // Is the tracked target's id in the touch list?
   targetTouchedInput = 0.0f;
   for( Int32 k = 0;
        k < touchList.size()
        && targetTouchedInput == 0.0f
        && trackedTarget != 0;
        k++ )
   {
      if( trackedTarget != 0
          && trackedTarget->getId() == touchList[ k ].id )
         targetTouchedInput = 1.0f;
   }
   targetUntouchedInput = 1.0f - targetTouchedInput;
   detectedInput = targetTouchedInput * 0.5f + detectedInput;
   undetectedInput = 1.0f - detectedInput;

   detectionNet->evaluateNetwork();

   fitnessHighInput = objectHealthFraction( this );
   fitnessLowInput = 1.0f - fitnessHighInput;

   Int32 mode = 1;
   float best = -1.0f;

   // A tracked target that is not a vehicle buries the ram output.
   if( trackedTarget != 0 && !trackedTarget->getType().test( 0x200 ) )
      ramOutput = -1000.0f;

   // A vehicle target that is already committed halves the snipe output when it
   // faces away from the cone.
   if( trackedTarget != 0
       && trackedTarget->getType().test( 0x200 )
       && vehicleStateFlags.test( SS_VEHICLE_STATE_TARGET_SCORE_ARMED ) )
   {
      SSAiTaskOwner *ctl = ( (Vehicle *) trackedTarget )->taskController;
      if( ctl->stateBlock.state != ManeuverSnipe )
      {
         if( (double) ( (Vehicle *) trackedTarget )->getContactNormal()->z
             < cos( SS_DEGREES( 22.0 ) ) )
            snipeOutput = 3.0f * snipeOutput;
      }
   }

   if( weaponArray != 0 )
   {
      if( weaponArray->maxMountedItemRange()
          < aiDistanceToObject( trackedTarget ) )
         snipeOutput = -1000.0f;
   }

   // The argmax of the six outputs.
   if( circleOutput > best ) { best = circleOutput; mode = 6; }
   if( flankOutput > best ) { best = flankOutput; mode = 5; }
   if( snipeOutput > best ) { best = snipeOutput; mode = 2; }
   if( ramOutput > best ) { best = ramOutput; mode = 3; }
   if( straffeOutput > best ) { best = straffeOutput; mode = 4; }
   if( straightStop > best ) { mode = 1; }

   if( ownUnarmedInput == 1.0f )
      mode = 3;

   if( vehicleDefinition->isArtillery != 0 )
   {
      mode = 2;
      zigzag   = 0.0f;
   }

   // Publish one boolean (a NaN heat clears it) and return the mode.
   taskController->setStateIfPermitted( zigzag > 0.5f );
   return mode;
}

//@WRITTEN 0x004805e0 Vehicle::evaluateBayesNetIfPresent
void Vehicle::evaluateBayesNetIfPresent()
{
   if( aggressionNet != 0 )
      aggressionNet->evaluateNetwork();
}

// A walk over the weapon array's mounts that stays true only while every mounted item's type has
// its flag set and the item's own pointer is null.  An empty slot leaves the verdict alone.
//@WRITTEN 0x004805f4 Vehicle::areAllPartsIntact
bool Vehicle::areAllPartsIntact()
{
   if( weaponArray == 0 )
      return 1;

   bool ok = 1;
   Int32 i  = 0;

   while( ok != 0 && i < weaponArray->mounts.size() )
   {
      Weapon *item = weaponArray->mountedItem( i );

      if( item != 0 )
      {
         if( item->typeDefinition->usesAmmo != 0 )
            ok = item->ammoCount == 0;
         else
            ok = 0;
      }
      i++;
   }

   orderFlags.set( 0x2000000, ok );

   if( ok != 0 && !testVehicleStateFlag( 0x1000 ) )
   {
      vehicleStateFlags |= 0x1000;
      (void) maybePostRandomChatMessage( 0x29, 2, 1.0f, 0.0f, 0 );
   }
   return ok;
}
