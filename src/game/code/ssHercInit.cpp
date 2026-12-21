//
// ssHercInit.cpp -- the Herc's construction, state reset and 30 Hz aim tick, the
// vehicle-definition table they scan, and the movement-mode member table.
//
// ssHcConsolePrintf is variadic, so it is __cdecl in an otherwise __fastcall tree; its declaration
// comes from <ssHercSlots2.h> unedited so that the mangled name stays the same.
//

#include <grdFile.h>        // its default-argument literals (.dtb .dtf .sae) open the string pool
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

                                    //   findGlobalRecordByKey, ssHcGlobalRecordTable*

#include <hercRegions.h>
#include <herc.h>
#include <vehicleRenderImage.h>
#include <weaponArray.h>
#include <ssDetailPreferences.h>
#include <simPlanet.h>
#include <g_surfac.h>
#include <soundFX.h>
#include <simCameraOrbit.h>
#include <ssVehicleTick.h>
#include <simGame.h>
// A macro because the original sites branch straight off the compare.
#define SS_TICK_ON_SERVER( v ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == (SimManager *) ( v )->getManager() )
#include <ssCampaignSquadState.h>
#include <ssSpawnState.h>
#include <ssHercQuery.h>
#include <weaponArrayMountEvent.h>
#include <ssHudManager.h>
#include <ssActionCoordinator.h>
#include <triggerCommand.h>
#include <ssOnAddInit.h>
#include <ssSquadOrder.h>
#define SS_AXIS_DEFAULT_WIDTH 0.25f    // imm 0x3e800000, a literal
// A macro, because each original site builds its own two constants and selects by address.
#define SS_AXIS_CLAMP_UNIT( v )   max( min( ( v ), 1.0f ), -1.0f )
class Vehicle;
class Herc;

using namespace SSHercSlotLayout;


// The herc-only definition table, built like the
// all-chassis registry in ssVehicleDefs.cpp.  newHerc appends the record it built; duplicates are
// permitted and nothing removes one.  The scan below dereferences entries unchecked.
class SSWeaponTypeDefinition;
// gSsWeaponTypes (the weapon type table newWeapon appends to) is defined in ssWeapon.cpp: the weapon module's static initialiser builds it.
VectorPtr<VehicleDefinition *> gSsHercDefinitions;   // block size VectorDefaultBlockSize (5), as the original static constructor


#include <footprints.h>

// The twenty slots are Herc members taken by address: a table holds twelve-byte member pointers ({ function, 0, 0 }),
// one row per movement mode, the server column then the client column.
HercMovementMode ssHercMovementModes[ 20 ] = {
   &Herc::animApplySelectedSequence,       &Herc::animApplySelectedSequenceClient, // 0
   &Herc::animMode1Server,                 &Herc::animMode1Client,
   &Herc::animMode2Server,                 &Herc::animMode2Client,
   &Herc::animMode3Server,                 &Herc::animMode3Client,
   &Herc::selectMovementAnimSequence,      &Herc::updateRateScaledSeq4A,
   &Herc::updateAnimChannelCommon,         &Herc::updateRateScaledSeq4B,
   0,                                      0,
   &Herc::animMode7Server,                 &Herc::animMode7Client,
   &Herc::animMode8Server,                 &Herc::animMode8Client,
   &Herc::animMode9Server,                 &Herc::animMode9Client
};

//@WRITTEN 0x0049c19c findGlobalRecordByKey
void *findGlobalRecordByKey( long in_key )
{
   for( Int32 i = 0; i < gSsHercDefinitions.size(); i++ )         // the count re-read every pass
      if( gSsHercDefinitions[ i ]->definitionId == in_key )
         return gSsHercDefinitions[ i ];
   return 0;
}


// WeaponArray helpers, declared here rather than in ssWeaponArray.h, which many units include.


extern "C" const char *ssVehicleDefModel( Int32 id );
extern "C" Int32       ssVehicleDefExists( Int32 id );
extern "C" Int32      ssVehicleDefComponents( Int32 id, Int32 *codes, float *hits, Int32 max );

// Herc::initState: resets the herc's state; both constructors call it last. Stores are
// in the original order. The definition block runs only when a record was found (the spawn
// constructor): the hard-point count is a byte and becomes byte 0 of the Pascal type list the
// WeaponArray takes, followed by the default weapons; the default mountable codes go one per mount
// point. getVehicleDefinition then re-sums mass, combat value and tech level.
//@WRITTEN 0x0049c1d4 Herc::initState
void Herc::initState()
{
   throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
   throttleCommandRate = steerCommandRate = 0.0f;
   movementResetWord = 0;

   // Both slots are nulled by the Vehicle constructor, so in a constructor both tests fail.
   if( controlAxes[ 1 ] )
      controlAxes[ 1 ]->start( 0.0f, 0.25f );
   if( controlAxes[ 0 ] )
      controlAxes[ 0 ]->start( 0.0f, 0.25f );

   surfaceLiftValue = 0.0f;
   forwardSpeed = 0;

   // The five memsets.  lastReplicateTime is where replicateSpawnState keeps its rate gate's previous timestamp.
   memset( clearedRun, 0, 0x30 );
   memset( trackedReserved, 0, 0x40 );
   memset( &snapshotStamp, 0, 0x34 );
   memset( &lastReplicateTime, 0, 0x54 );
   memset( &quantState, 0, 0x14 );

   terrainMaterialType = NoTerrainMaterial;
   packedStatusValid = 0;

   // onRemove's notify source; the Vehicle constructor does not write it, so a Herc gets 0 here.
   explosionCarrierDebris = 0;
   throttleCommand = 0;
   throttle = 0;
   steerCommand = 0;

   TMat3F mat;
   mat.identity();
   SimMovement::setTransform( mat );

   memset( &previousMovementMode, 0, 0x7c );
   previousMovementMode = movementMode = nextMovementMode = MoveStand;
   (Int32 &) snapshotTimeSlice.lastElapsed = 0;
   acceleration = desiredSpeed = yawVelocity = surfaceLiftValue = 0.0f;
   previousSpeed = prevYawVelocity = targetSpeed = 0.0f;
   rightServos = leftServos = 1.0f;

   weaponArray = new WeaponArray;

   if( vehicleDefinition )
   {
      Int32           i;
      SSMountTypeList list;
      list.bytes[ 0 ] = vehicleDefinition->hardPoints.size();
      for( i = 0; i < list.bytes[ 0 ]; )
      {
         list.bytes[ 1 + i ] = vehicleDefinition->defaultWeapons[ i ];
         i++;
      }
      weaponArray->setTypeList( &list );

      for( i = 0; i < vehicleDefinition->mountPointDefinitions.size(); )
      {
         mountState.mountCodes[ i ] = vehicleDefinition->defaultMountables[ i ];
         i++;
      }
   }

   updateAgeTimer.reset();
   fullStateResendTimer.reset();
   getVehicleDefinition();
}

// Herc::Herc() -- TaggedClass<Herc>::create's constructor: the definition key is -1,
// then initState.
//@WRITTEN 0x0049c470 Herc::Herc()
Herc::Herc()
{
   footprints = 0;
   Parent::definitionId = NoDefinition;
   initState();
}

// Herc::Herc( key, ownerClient ) -- the spawn constructor. The key is stored, then
// overwritten with the default 1, then put back if the definition table holds a record with it;
// an id absent from the table (a tank's, a typo) silently becomes key 1. The first store is dead
// but is the original code's.
//@WRITTEN 0x0049c4c4 Herc::Herc(long,long)
Herc::Herc( Int32 key, Int32 ownerClient )
{
   Parent::definitionId = key;                   // overwritten next, as in the original
   footprints = 0;
   Parent::definitionId = 1;
   for( Int32 i = 0; i < gSsHercDefinitions.size(); i++ )
   {
      if( key == gSsHercDefinitions[ i ]->definitionId )
      {
         Parent::definitionId = key;
         break;
      }
   }
   vehicleDefinition = (VehicleDefinition *) findGlobalRecordByKey( Parent::definitionId );
   ownerClientId = ownerClient;
   initState();
}

// Herc::~Herc: deletes the shape instance; ~Vehicle does the rest.
//@WRITTEN 0x0049c568 Herc::~Herc
Herc::~Herc()
{
   if( esShapeInstance )
      delete esShapeInstance;
}

//@WRITTEN 0x0049c5cc Herc::takeAimTimeSlice
bool Herc::takeAimTimeSlice(float minimum)
{
   float now = manager->getCurrentTime();
   float elapsed = now - snapshotTimeSlice.lastSlice;
   if (elapsed >= minimum)
   {
      snapshotTimeSlice.prevSlice = snapshotTimeSlice.lastSlice;
      snapshotTimeSlice.lastElapsed = now - snapshotTimeSlice.lastSlice;
      snapshotTimeSlice.lastSlice = now;
      return true;
   }
   return false;
}

// Herc::tickAt30Hz: runs the aim tick once a 1/30 s slice has elapsed. Tank and Flyer
// have byte-identical copies; selectAimTimeSlice below is a different rule (it picks its period
// on a flag).
void Herc::tickAt30Hz()
{
   // The period must be exactly 0x3d088889; 0.0333333f is nine ulps below it.
   if( takeAimTimeSlice( 1.0f / 30.0f ) )
      advanceAimingObjectTick();
}

//@WRITTEN 0x0049c644 Herc::selectAimTimeSlice
void Herc::selectAimTimeSlice()
{
   float epsilon = inDemoPlayback ? SS_EPS_FLAG_SET : SS_EPS_FLAG_CLEAR;
   if (takeAimTimeSlice(epsilon)) advanceAimingObjectTick();
}

// Herc::advanceAimingObjectTick: the 30 Hz body. When is set it does
// only a tracked-heading, ghost-velocity or spawn-state pick. The manager test is repeated at
// each site, not cached; the two flag rewrites on the object type clear and set bits (an OR
// alone would differ once a condition goes false); advanceNetObjectSubsystems runs on every
// path past the two early-outs.
void Herc::advanceAimingObjectTick()
{
   if( isRemoved() )
      return;

   if( previewMode != 0 )
      return;

   // The whole body below is skipped when this is set.
   if( gSSSuspended != 0 )
   {
      if( isGhost() )
      {
         if( trackedUpdatePending != 0 )
            updateTrackedHeading();
         else
            interpolateGhostVelocity();
      }
      else
      {
         replicateSpawnStateAndMark();
      }
      return;
   }

   // Full-state resend every seven seconds.
   if( fullStateResendTimer.getElapsed() > 7.0f )     // a literal: original pools it, in the code segment
   {
      fullStateResendTimer.reset();
      setMaskBits( NetMaskFullState );
   }

   // The two object-type flag rewrites.
   {
      // A null WeaponArray short-circuits before the count is read.
      type.set( SSArmedObjectType, weaponArray != 0 && weaponArray->weaponCount() != 0 );
   }
   {
      // Two bits (0x10000, 0x20000) move together and are set when the destroyed marker is clear.
      type.set( SSAliveObjectTypes, destructionState == 0 );
   }

   // The shield arm: on the server manager or locally simulated.
   if( ( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
       || isLocallyOwned() )
   {
      if( isSubsystemUsable( &reactorState,
                                   snapshotTimeSlice.lastElapsed ) )
      {
         // The 0x800 kind is excluded; every other kind sets the bit.
         if( ownerClientId != 0x800 )
            setMaskBits( NetMaskReactorCharge );
      }
   }

   // Server-side only; unlike the arm above there is no locally-simulated fallback.
   if( ( SimGame::get()->getManager( SimGame::SERVER ) == getManager() ) )
      updateSensorState( snapshotTimeSlice.lastElapsed );

   // Both gates must be clear; the fields are re-read, not reusing the entry test.
   const bool animates = destructionState == 0 && previewMode == 0;
   if( animates )
      maybeUpdateLocomotionAnimation();

   if( isGhost() )
      updateViewShake();

   // The aim block: entered on the client, or on a server whose WeaponArray has a fire request
   // pending. A client with a null WeaponArray still enters.
   {
      if( isGhost()
          || ( weaponArray != 0 && weaponArray->fireRequestMask != 0 ) )
      {
         if( isLocallyOwned() && !aimDriven() )
         {
            computeAimSolutionInLocalSpace();
         }

         scaleControlAxesBackToInput();

         // The flag is set only for a server-owned object that is not locally simulated:
         // `!( not-server-manager || locally simulated )`, passed straight in.
         weaponArray->updateAllMountTransforms( &weaponAimAngles,
                                                           &publishedTransform,
                                                           !( !( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
                                                              || isLocallyOwned() ) );
      }
   }

   // A join, not the tail of the block above: always reached.
   advanceNetObjectSubsystems( snapshotTimeSlice.lastElapsed );
}

// Herc::processEvent: dispatches the herc's events. Most ids fall to
// Vehicle::processEvent. Event 0x405 makes it return false, and the tick, gated and HUD arms
// return true whatever they called. The mount arm's operator new result is used unchecked, as
// original.
//@WRITTEN 0x0049c93c Herc::processEvent
bool Herc::processEvent( const SimEvent *event )
{
   Herc *herc = this;

   if( herc->isRemoved() )
      return false;

   // One switch in the original case order: the dense 0x401..0x40b run becomes a jump table and
   // the sparse remainder a compare tree.
   switch( event->type )
      {
      case SS_EV_AREA_DAMAGE:
         return herc->applyAreaDamageAndImpulse( (SimDamageEvent *) event );

      case SS_EV_MOVEMENT_STATE:
         return herc->dispatchByMovementState( (SSVehicleTickEvent *) event );

      case SS_EV_CONTROL_AXIS:
         return herc->handleVehicleControlAxisEvent( static_cast<const SimActionEvent *>( event ) );

      case SS_EV_WARP_TRANSFORM:                               // inherited (always false)
         return herc->warpMovementToEventTransform( (const SimObjectTransformEvent *) event );

      case SS_EV_AREA_EFFECT:                                  // inherited (always true)
         return herc->triggerAreaEffect( (const VehicleCollisionEvent *) event );

      case SS_EV_WEAPON_ARRAY_MOUNT:
         if( herc->isGhost() )
            {
            // Build a WeaponArrayMountEvent and post it.
            const WeaponArrayMountEvent *in = static_cast<const WeaponArrayMountEvent *>( event );
            WeaponArrayMountEvent *out = new WeaponArrayMountEvent;
            out->mountIndex = in->mountIndex;
            out->itemTypeId = in->itemTypeId;
            out->address.set( ServerManagerId, ServerManagerId );
            herc->manager->postCurrentEvent( out );
            return true;
            }
         else
            {
            // The return is the weapon array's own processEvent result.
            herc->setMaskBits( Vehicle::NetMaskMountState );
            return herc->weaponArray->processEvent( event );
            }

      case SS_EV_TICK:
         {
         herc->tickAt30Hz();

         if( SimGame::get()->getManager( SimGame::SERVER ) == herc->manager || herc->isLocallyOwned() )
            herc->shieldRecord.updateEnableState(
               (const TMat3F *) &herc->publishedTransform,
               ((SSVehicleTickEvent *) event)->value );

         if( herc->footprints != 0 )
            herc->footprints->updateContainer();

         return true;
         }

      case SS_EV_FORWARD_IF_NOT_DESTROYED:
         if( herc->destructionState == 0 )
            herc->Vehicle::processEvent( event );                 // return discarded
         break;

      case SS_EV_HUD_ATTACH:
         {
         herc->hudAttached = 1;

         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
            herc->manager->findObject( (SimObjectId) HudManagerId ) );

         if( hud != 0 )
            {
            hud->eventSetNotifiedRefs( herc );

            // The id list is data and its order is kept.
            hud->addHudElement( 0x02 );
            hud->addHudElement( 0x01 );
            hud->addHudElement( 0x03 );
            hud->addHudElement( 0x06 );
            hud->addHudElement( 0x07 );
            hud->addHudElement( 0x0c );
            hud->addHudElement( 0x0f );
            hud->addHudElement( 0x0e );
            hud->addHudElement( 0x0d );

            // Element 0x10 is campaign-only; the flag is the saved-game-loaded one.
            if( gCampaignRoster.saveGameLoaded )
               hud->addHudElement( 0x10 );

            if( herc->shieldRecord.componentHudHandle() )
               hud->addHudElement( 0x05 );
            }

         // Zeroed whether or not the cast succeeded.
         herc->aimAngles.set();

         herc->Vehicle::processEvent( event );                       // return discarded
         break;
         }

      case SS_EV_HUD_DETACH:
         {
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
            herc->manager->findObject( (SimObjectId) HudManagerId ) );
         if( hud != 0 )
            hud->eventSetNotifiedRefs( 0 );
         herc->hudAttached = 0;
         break;
         }

      default:
         return herc->Vehicle::processEvent( event );
      }

   return true;
}
#ifndef __clang__
#define SS_VINLINE inline   /* clang: empty (port/compat/borland_compat.h), see port/notes/LINK.md */
#endif
// Herc::spawnIntoWorld: the herc's part of spawning. The object type is a base-class
// field that this derived routine overwrites, as in the original; it shares storage with Starsiege's flags
// word, so the herc has no bit in the collision mask the engine's findLOS tests.
void Herc::spawnIntoWorld()
{
   type = SSHercLayout::SpawnObjectType;

   Vehicle::spawnIntoWorld();

   // Only an AI's herc has a task controller.
   if( taskController )
      taskController->initTaskOwnerAndTarget( this, 0, vehicleDefinition->collisionRadius );

   // Dispatched a second time here, as in the original; the damage-region tables are built elsewhere.
   initializeCockpitNodes();

   // The three stores run last to first.
   previousMovementMode = movementMode = nextMovementMode = MoveStand;

   // Caches each sequence's duration divided by its root displacement ("seconds per unit" for
   // walk, run and reverse). The shape holder measures the displacements.
   cacheSequenceTimings();

   // Seven floats and one dword, all zero, in the original store order.
   throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
   throttleCommandRate = steerCommandRate = 0.0f;
   movementResetWord = 0;          // an integer store, not an fst

   // The two timed transitions, throttle axis first (the original order).
   {
      TimedTransition *throttleAxis = controlAxes[ 1 ];
      if( throttleAxis )
         throttleAxis->start( 0.0f, 0.25f );

      TimedTransition *yawAxis = controlAxes[ 0 ];
      if( yawAxis )
         yawAxis->start( 0.0f, 0.25f );
   }

   surfaceLiftValue = 0.0f;
   forwardSpeed = 0;

   // Physics is initialised after the sequence timings and the transitions, not before.
   initCollisionAndPhysics();

   snapshotTimeSlice.lastSlice = manager->getCurrentTime();

   // The server and the client take quite different arms.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      // Called unless the drop point index is -1; the mission's drop points give the transform and
      // terrain snap, delivered as a 0x405 transform event.
      if( dropPointIndex != NoDropPoint )
         chooseDropPointTransform();

      // The ghost mask replicateSpawnState returns is not applied: it would raise ghost bits that
      // packUpdate does not encode.
      replicateSpawnStateAndMark();

      // The onAdd and onEnabled scripts.
      callVehicleScript( this, 2,
                           (char **) &scriptOnAdd,
                           idString );
      callVehicleScript( this, 2,
                           (char **) &scriptOnEnabled,
                           idString );
   }
   else
   {
      // The client arm: the manager is not the server manager.
      if( isLocallyOwned() )
      {
         SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
         if( orbit )
            orbit->setTarget( this );
         loadHudPrefs();
      }
   }

   // The last store on both arms; its meaning is not known.
   initStateDone = 1;
}

// Herc::onRemove: calls Vehicle::onRemove, then queues the footprints child for
// deletion with the manager and clears the field (onDeleteNotify clears it again when the delete
// lands). Tank and Flyer order their own work differently; the three are not interchangeable.
//@WRITTEN 0x0049ce44 Herc::onRemove
void Herc::onRemove()
{
   Vehicle::onRemove();                                       // Vehicle::onRemove first
   if( footprints )
   {
      manager->deleteObject( footprints );
      footprints = 0;
   }
}


// Herc::onAdd: Vehicle::onAdd, then on a client a render image, then the shape load
// (loadShape runs here, after registration). The definition id is set before registration by
// whoever built the herc; a herc with no id (-1) registers without a shape.
//@WRITTEN 0x0049ce6c Herc::onAdd
bool Herc::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager
       && !clientRenderImage )
   {
      clientRenderImage = new VehicleRenderImage;                        // original 0x2e4-byte image
      clientRenderImage->transform.identity();
      clientRenderImage->shapeInstance = 0;
   }

   const Int32 def = Vehicle::definitionId;
   if( def > 0 )
      loadShape( def );
   return true;
}

// Herc::onDeleteNotify: forgets the footprints child when it is the object being
// deleted (an unconditional clear would forget it on any object's death), before the base runs.
//@WRITTEN 0x0049cf3c Herc::onDeleteNotify
void Herc::onDeleteNotify( SimObject *object )
{
   if( footprints == object )
      footprints = 0;

   Vehicle::onDeleteNotify( object );
}


// Herc::inspectRead: Tank::inspectRead's twin. Reads name, id, position and heading in
// tag order, then Vehicle::inspectRead, then moves the object where the editor says with a
// SimObjectTransformEvent (type 0x405) handed to its own processEvent. The id is read and dropped.
//@WRITTEN 0x0049cf54 Herc::inspectRead
void Herc::inspectRead( Inspect *insp )
{
   char    name[ Inspect::MAX_STRING_LEN + 1 ];
   Point3F pos;
   EulerF  rot( 0, 0, 0 );
   Int32   id;

   insp->read( IDITG_HERC_NAME, name );
   insp->read( IDITG_HERC_ID, id );
   insp->read( IDITG_HERC_POSITION, pos );
   insp->read( IDITG_HERC_ROTATION, rot.z );
   rot.set( 0, 0, rot.z );
#if STARSIEGE_VERSION >= 1004
   manager->assignName( this, name );   // 1.004: the name read is the object's name
#endif

   Vehicle::inspectRead( insp );

   TMat3F mat( rot, pos );
   SimObjectTransformEvent event( mat );
   processEvent( &event );
}


// Herc::inspectWrite: Tank::inspectWrite's twin. Writes the name (an IString, empty
// when null), id, position and heading, then Vehicle::inspectWrite last.
//@WRITTEN 0x0049d0d0 Herc::inspectWrite
void Herc::inspectWrite( Inspect *insp )
{
   insp->write( IDITG_HERC_NAME, (Inspect::IString) getName() );
   insp->write( IDITG_HERC_ID, (Int32) getId() );
   insp->write( IDITG_HERC_POSITION, publishedTransform.p );
   insp->write( IDITG_HERC_ROTATION, computeHeadingFromVector( &publishedTransform ) );
   Vehicle::inspectWrite( insp );
}


extern bool  gSSCollisionDetail;

// Vehicle::handleVehicleControlAxisEvent: a vehicle's response to a control-axis action.
// Mode 2 swallows id 999; a non-zero mode lets only the three look actions through; a dead pilot
// accepts no input. IDACTION_MOVE_Y (500014) and IDACTION_SPEED (500020) share one arm. The
// default arm forwards to Vehicle::handleInGameCommand. The meaning of the mode word and of several
// vehicle flag bits is not known.
class SimActionEvent;

// The two integrating look arms (ids 500010 and 500011) are the same code on different axes. A
// macro, because the original code carries the arm twice. Only a device value of exactly 1
// integrates, clamped and scaled by 300; the other path does not clamp here.
#define SS_AXIS_ARM_INTEGRATE_OR_APPLY( vehicle, axisIndex, ev )                                   \
   if( ev->device == 1 )                            \
      ( vehicle )->controlAxes[ axisIndex ]->advanceTimedTransition(                                \
                                SS_AXIS_CLAMP_UNIT( ev->fValue ) * 300.0f );                 \
   else                                                 /* NOT clamped here */         \
      ( vehicle )->controlAxes[ axisIndex ]->applyClampedAxisValue( ev->device, ev->fValue )

//@ 0x0049d1b0
bool Vehicle::handleVehicleControlAxisEvent( const SimActionEvent *ev )
{
   // Mode 2 swallows id 999 and answers true.
   if( destructionState == Removed &&
       ev->action == SS_ACT_999 )
      return true;

   // When the mode word is non-zero only the three look actions get through. The disjunction is
   // kept as a named bool, as the compiler materialised it.
   const Int32 action = ev->action;
   const bool  passesWhenModeSet =
      ( action == IDACTION_LOOK_X ||
        action == IDACTION_LOOK_Y ||
        action == IDACTION_LOOK_CENTER );

   if( destructionState != 0 &&
       !passesWhenModeSet )
      return false;

   // A this whose pilot (damage entry key 0x43) is destroyed accepts no control input. The
   // pilot entry may be null.
   {
      Damage::Component *pilot = regionRecord;
      if( pilot && pilot->queued )
         return false;
   }

   switch( ev->action )
   {
      // Id 500017, the yaw axis. With the "$pref::backturnReversed" preference the sample is
      // negated while the throttle axis is going backwards. The sign test is negated on purpose: a
      // NaN `current` takes the negate. An unpowered this resets only this axis.
      case IDACTION_YAW:
      {
         float v = ev->fValue;

         if( reactorState.rechargeEnabled )
         {
            if( ssPrefBackturnReversed )
            {
               const TimedTransition *b = controlAxes[ 1 ];
               // No null test on the axis, as in the original.
               if( !( b->current >= 0.0f ) )
                  v = -v;
            }

            controlAxes[ 0 ]->applyClampedAxisValue(
                                     ev->device, v );
         }
         else
            controlAxes[ 0 ]->resetTimedTransition();
         break;
      }

      // Ids 500014 and 500020 share this arm. An unpowered this still answers true, so the
      // event is consumed; every guarded arm below does the same.
      case IDACTION_MOVE_Y:
      case IDACTION_SPEED:
         if( !reactorState.rechargeEnabled )
            break;
         controlAxes[ 1 ]->applyClampedAxisValue(
                                  ev->device, ev->fValue );
         break;

      // Id 500019, stop: resets both axes, throttle first, neither null-tested.
      case IDACTION_STOP:
         if( !reactorState.rechargeEnabled )
            break;
         controlAxes[ 1 ]->resetTimedTransition();
         controlAxes[ 0 ]->resetTimedTransition();
         break;

      // Id 500022: stop's resets, then a toggle that is independent of them: the powered test
      // guards only the resets, so an unpowered this still toggles. The toggled command flag
      // (0x20) and its gate (status bit 0x40) are not understood.
      case IDACTION_CROUCH:
         if( reactorState.rechargeEnabled )
         {
            controlAxes[ 1 ]->resetTimedTransition();
            controlAxes[ 0 ]->resetTimedTransition();
         }

         // Reached whether or not the resets ran.
         if( statusFlags.test( 0x40u ) )
            commandFlags ^= 0x20u;
         break;

      // Ids 500010 and 500011, the two integrating look axes.
      case IDACTION_LOOK_X:
         SS_AXIS_ARM_INTEGRATE_OR_APPLY( this, 2, ev );
         break;

      case IDACTION_LOOK_Y:
         SS_AXIS_ARM_INTEGRATE_OR_APPLY( this, 3, ev );
         break;

      // Id 500012, look centre: retargets both look axes to zero at the default width, with no
      // null test on either axis.
      case IDACTION_LOOK_CENTER:
         controlAxes[ 2 ]->retarget( 0.0f, SS_AXIS_DEFAULT_WIDTH );
         controlAxes[ 3 ]->retarget( 0.0f, SS_AXIS_DEFAULT_WIDTH );
         break;

      // Id 500001, fire: the sign of the sample sets or clears status bit 0x1 (a NaN clears it).
      // The bit's meaning is not known.
      case IDACTION_FIRE:
         if( ev->fValue > 0.0f )
            statusFlags |= SS_VEHICLE_STATUS_FIRE_HELD;
         else
            statusFlags &= ~SS_VEHICLE_STATUS_FIRE_HELD;
         break;

      // Id 500093: negates one float on the this (written as the multiply the original code
      // performs). What the float holds is not known.
      case IDACTION_REVERSE_THROTTLE:
         throttleScale =
            -1.0f * throttleScale;
         break;

      // Every other id is forwarded, and its answer is returned unchanged.
      default:
         return handleInGameCommand( ev );
   }

   return true;
}

// Herc::dispatchByMovementState: sub-type 1 reapplies the herc's transform and
// returns true; every other sub-type returns updateArtilleryState's answer.
//@WRITTEN 0x0049d4e0 Herc::dispatchByMovementState
bool Herc::dispatchByMovementState( SSVehicleTickEvent *ev )
{
   switch( ev->subType )
      {
      case 1:
         reapplyOwnTransform();
         break;
      default:
         return updateArtilleryState( ev );
      }

   return true;
}

//@WRITTEN 0x0049d4f8 Herc::buildRenderImage
bool Herc::buildRenderImage(SimRenderQueryImage *query)
{
   query->count = 0;
   if (!clientRenderImage->resourceManager)
      clientRenderImage->resourceManager = SimResource::get(manager);
   switch (destructionState) {
   case Destroyed:
      return false;
   case Alive: {
      mountRenderUpdateActive = 1;
      selectAimTimeSlice();
      mountRenderUpdateActive = 0;
      updateViewpointNear(query->renderContext);
      clientRenderImage->transform = publishedTransform;
      clientRenderImage->root = ::findObject(manager, SimRootContainerId, clientRenderImage->root);
      if (!clientRenderImage->resourceManager)
         clientRenderImage->resourceManager = SimResource::get(manager);
      clientRenderImage->lightDirection = SimPlanet::shadowDirection;
      clientRenderImage->castShadow = castsShadow;
      clientRenderImage->shapeDetailScale = ssVehicleShapeDetailScale;
      clientRenderImage->shadowRenderFactor = ssVehicleShadowRenderFactor;
      if (gSSCollisionDetail) {
         clientRenderImage->collisionBounds = getBoundingBox();
         clientRenderImage->collisionCenter = vehicleDefinition->collisionCenter;
         clientRenderImage->collisionRadius = vehicleDefinition->collisionRadius;
      }
      weaponArray->refreshAllMountRenderState();
      if (getContainer())
         clientRenderImage->hazeValue = getContainer()->getHazeValue(*query->renderContext,
            clientRenderImage->transform.p);
      query->image[query->count] = clientRenderImage;
      query->count++;
      weaponArray->processQuery(query);
      clientRenderImage->shape = clientRenderImage->shapeInstance;
      clientRenderImage->shadowDetailScale = ssVehicleShadowDetailScale;
      TSRenderContext *renderContext = query->renderContext;
      if (castsShadow && !clientRenderImage->groundMaterialEnabled)
         clientRenderImage->preRenderShadow(*renderContext, manager->getCurrentTime());
      const float nearDistance = renderContext->getCamera()->getNearDist();
      Point3F cameraPoint;
      m_mul(clientRenderImage->transform.p, renderContext->getCamera()->getTWC(), &cameraPoint);
      clientRenderImage->sortValue = cameraPoint.y <= nearDistance ? 0.99f : nearDistance / cameraPoint.y;
      bool alphaCapable = (renderContext->getSurface()->getCaps() & 1) != 0;
      char translucentNoGround = (alphaCapable || clientRenderImage->shadowSettings.blurMethod != 0) &
         !clientRenderImage->groundMaterialEnabled;
      if (translucentNoGround || (clientRenderImage->groundMaterialEnabled && alphaCapable))
         clientRenderImage->itype = SimRenderImage::Translucent;
      else
         clientRenderImage->itype = SimRenderImage::Normal;
      return true;
   }
   }
   return false;
}

//@WRITTEN 0x0049d818 Herc::processQuery
bool Herc::processQuery( SimQuery *query )
{
   if (isRemoved()) return false;
   switch (query->type) {
   case SimRenderQueryImageType:
      return buildRenderImage((SimRenderQueryImage *)query);
   case SimObjectTransformQueryType:
      return queryObjectTransform(query);
   case SS_QUERY_MOUNT_NODE:
      return queryMountNode((SSMountNodeQuery *)query);
   case SimCameraQueryType:
      return queryCamera((SimCameraQuery *)query);
   case SS_QUERY_WEAPON_ARRAY:
      setMaskBits( NetMaskMountState );
      return weaponArray->processQuery(query);
   case SimImageTransformQueryType:
      {
         SimImageTransformQuery *imageQuery = (SimImageTransformQuery *)query;
         imageQuery->transform = transform;
      }
      break;
   default:
      return Vehicle::processQuery(query);
   }
   return false;
}

//@WRITTEN 0x0049d8d4 Herc::queryCamera
bool Herc::queryCamera(SimCameraQuery *query)
{
   if (!hudAttached) return false;
   selectAimTimeSlice();
   updateEyeTransform();
   query->cameraInfo.fov = updateScopeRangeExtents();
   query->cameraInfo.nearPlane = hudAttached ? SS_CAMERA_NEAR_PLANE_ON : SS_CAMERA_NEAR_PLANE_OFF;
   query->cameraInfo.farPlane = gSSCameraFarPlaneOverride > 0.0f
      ? gSSCameraFarPlaneOverride : SS_CAMERA_FAR_PLANE_DEFAULT;
   query->cameraInfo.tmat = eyeTransform;
   findHudObject(manager)->refreshCanvasGeometry(&query->cameraInfo);
   Sfx::Manager *sfx = Sfx::Manager::find(manager);
   if (sfx)
      sfx->setListenerTransform(query->cameraInfo.tmat, Point3F(0.0f, 0.0f, 0.0f));
   return true;
}

// Herc::loadControlActionMap: loads Herc.sae and pushes it on the
// SimActionHandler bound to the herc, which is how the player's keys reach the herc's
// processEvent. Reached when the herc is mounted as the camera. On a client it also clears the
// ActionCoordinator's orbitActionMapActive.
void Herc::loadControlActionMap()
{
   if( inDemoPlayback )
      return;

   // The old resource is unlocked by the Resource's own inline unlock.
   if( !(bool) controlActionMap )
      controlActionMap = SimResource::get( getManager() )->load( "Herc.sae", true );   // no null test on the manager

   if( (bool) controlActionMap )
      SimActionHandler::find( getManager() )->push( this, (SimActionMap *) controlActionMap );

   // On a client; no null test.
   if( getManager() != SimGame::get()->getManager( SimGame::SERVER ) )
      findHudObject( getManager() )->orbitActionMapActive = 0;
}

//@WRITTEN 0x0049daa0 Herc::queryObjectTransform
bool Herc::queryObjectTransform(SimQuery *query)
{
   selectAimTimeSlice();
   return Vehicle::processQuery(query);
}

// Herc::getAnimationThread: the animation thread; the base, Tank and
// Flyer slots return zero. The original name is not known.
//@WRITTEN 0x0049db34 Herc::getAnimationThread
SS_VINLINE TS::ShapeInstance::Thread *Herc::getAnimationThread()
{
   return animationThread;
}


// Herc::getPreviewAnimationSequenceIndex: returns 6. Vehicle returns -1
// and Flyer 0; what the number means is not known.
//@WRITTEN 0x0049db3c Herc::getPreviewAnimationSequenceIndex
SS_VINLINE Int32 Herc::getPreviewAnimationSequenceIndex()
{
   return SSHCKindCode;
}


// Herc::getContactNormal: the address of the herc's contact normal, a
// Point3F. The base answer is world up.
//@WRITTEN 0x0049db44 Herc::getContactNormal
SS_VINLINE const Point3F *Herc::getContactNormal()
{
   return &contactNormal;
}

//@ 0x0049db4c
SS_VINLINE bool Herc::isNotDestroyed()
{
   return destructionState == 0;
}


// Herc::getHeading: the aim angles' z. The original routine copies all
// three components (the by-value return of getAimAngles) before reading z; the base returns 0.
//@WRITTEN 0x0049db60 Herc::getHeading
SS_VINLINE float Herc::getHeading()
{
   return getAimAngles().z;
}
