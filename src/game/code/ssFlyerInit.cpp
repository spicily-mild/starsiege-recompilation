
#include <grdFile.h>              // the pool opens .dtb .dtf .sae
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <flyer.h>
#include <weaponArray.h>

#include <simGame.h>
#include <ssActionCoordinator.h>
#include <simPreLoadManager.h>
#include <vehicleRenderImage.h>
#define FL_QUANTISE_ANGLE16( dst, radians ) \
   { \
      float t = (float) ( ( (radians) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) ); \
      (dst) = (Int32) ( ( t > 1.0f ? t - (Int32) t \
                                   : t < -1.0f ? t - ( (Int32) t - 1 ) \
                                               : t ) * 65534.0f + 0.5f ); \
   }
#define FL_NAV_JITTER( axis, noiseMember )                                                                     \
   {                                                                                                           \
      float noise = ( noiseMember );                                                                           \
      float span = noise - 0.0f;                                                                               \
      ( axis ) = (float) ( (long double) ( axis )                                                              \
                           - ( ( (long double) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F * span + 0.0f ) \
                               + 0.5f * ( noiseMember ) ) );                                                   \
   }
class Vehicle;
#include <ssHercQuery.h>
#include <ssHercEvents.h>
#include <simCameraOrbit.h>
#include <soundFX.h>
extern const Int32 flPodCodes[ 4 ];
extern const Int32 flCtlCodes[ 4 ];
#include <ssAreaDetach.h>
#include <weaponArrayMountEvent.h>
#include <ssHudManager.h>
#include <ssVehicleTickEvent.h>
#include <ssLocoTick.h>
#define SSFM_NO_GROUND_BITS       0x46fa0000UL   // 32000.0f, stored as an integer move
#include <ssDetailPreferences.h>
#include <simPlanet.h>
#include <g_surfac.h>
#include <ssRandomScale.h>

enum { SSFLSfxSubsystemId = 0x15 };
static inline Sfx::Manager *flsFindSfx( SimManager *manager )
{
   return (Sfx::Manager *) manager->findObject( SSFLSfxSubsystemId );
}

#include "FearPlayerPSC.h"
void clearGlobalObjectVector( void );
inline void Vehicle::setOwnerPsc( PlayerPacketStreamClient *psc ) { ownerPsc = psc; psc->ssSetControlObject( this ); }
SSComponent *findRegistryEntryByKey( Int32 key );
const char  *describeLoadoutItemTag( UInt32 typeBit );
#ifndef __clang__
#define SS_VINLINE inline   /* clang: empty (port/compat/borland_compat.h), see port/notes/LINK.md */
#endif

// The element read is the original VectorPtr<T>::operator[] -- a reference cast over the base
// Vector's element -- which is what keeps the walk from being strength-reduced: the original body
// reloads the array every trip and re-indexes the answer.
struct SSFiFlyerDefRecord
{
   Int32 reserved;
   Int32 key;
};
VectorPtr<void *> gSsFlyerDefinitions;

static inline void               *&fiDefAt    ( Int32 i ) { return gSsFlyerDefinitions[ i ]; }
static inline SSFiFlyerDefRecord *&fiDefRecord( Int32 i ) { return (SSFiFlyerDefRecord *&) fiDefAt( i ); }

// The registry scan every vehicle class has, over the flyer table: the first match on the key
// wins and a miss answers NULL.
//@WRITTEN 0x004383e8 findFlyerDefinition
FlyerDefinition *findFlyerDefinition( Int32 key )
{
   for( Int32 i = 0; i < gSsFlyerDefinitions.size(); i++ )
      if( fiDefRecord( i )->key == key )
         return (FlyerDefinition *) fiDefRecord( i );
   return 0;
}


// The Flyer's counterpart of the Herc's resetVehicleMovementState, called last by both Flyer
// constructors.  The identity transform is built on an uninitialised local, so the transform's
// other flag bits are whatever the frame held.
//@WRITTEN 0x00438420 Flyer::initState
void Flyer::initState()
{
   aimLimits.set( 0, 0, 0 );
   aimLimitsFull.set( 0, 0, 0 );
   firstAxis = 0;
   secondAxis = 0;
   resetMovement();

   memset( &receiveResetHead, 0, 0x3c );
   memset( &rxTime, 0, 0x3c );
   memset( &repl, 0, 0x64 );
   memset( &quantState, 0, 0x14 );
   memset( &tickDt, 0, 0x10 );
   memset( &grounded, 0, 0x58 );
   memset( &activeSound, 0, 8 );

   podShapesA[ 0 ] = 0;
   podShapesA[ 1 ] = 0;
   podShapesA[ 2 ] = 0;
   podShapesA[ 3 ] = 0;
   podShapesB[ 0 ] = 0;
   podShapesB[ 1 ] = 0;
   podShapesB[ 2 ] = 0;
   podShapesB[ 3 ] = 0;
   explosionCarrierDebris = 0;
   throttleCommand = 0;
   steerCommand = 0;

   TMat3F mat;
   mat.identity();
   SimMovement::setTransform( mat );

   desiredSpeed = yawVelocity = 0.0f;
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

   nav.setOwner( this );
   rxAgeTimer.reset();
   maskRefreshTimer.reset();
   trackedTarget = 0;
   getVehicleDefinition();
}


// The default constructor, the one TaggedClass<Flyer>::create uses.
//@WRITTEN 0x00438688 Flyer::Flyer()
Flyer::Flyer()
{
   definitionId = NoDefinition;
   initState();
}


// The spawn's constructor.  The key is stored, then overwritten with the default 1, then put
// back if the flyer registry holds it; the definition is looked up by the resulting key and the
// owner client stored, then initState runs.
//@WRITTEN 0x00438768 Flyer::Flyer(long,long)
Flyer::Flyer( Int32 key, Int32 ownerClient )
{
   definitionId = key;
   definitionId = 1;
   for( Int32 i = 0; i < gSsFlyerDefinitions.size(); i++ )
   {
      if( key == fiDefRecord( i )->key )
      {
         definitionId = key;
         break;
      }
   }
   vehicleDefinition = findFlyerDefinition( definitionId );
   ownerClientId = ownerClient;
   initState();
}


// Deletes the shape instance and the pod shape-instance arrays of each of the definition's pods;
// the render image vector and the resources are released by their own destructors, then ~Vehicle.
//@WRITTEN 0x00438898 Flyer::~Flyer
Flyer::~Flyer()
{
   if( esShapeInstance )
      delete esShapeInstance;

   if( definition() )
   {
      for( Int32 i = 0; i < definition()->podCount; i++ )
      {
         delete podShapesA[ i ];
         delete podShapesB[ i ];
      }
   }
   // ~Vehicle is the base destructor, Vehicle::~Vehicle (ssVehicleClass.cpp): the compiler calls it after this body, as the original one does
}

// SimMovement::setTransform is protected; the original caller is a member of a class
// derived from it.  Flyer derives Vehicle, which derives SimMovement, so Flyer::initState
// calls it as SimMovement::setTransform( mat ) -- the same direct call with the same `this`.

// The navigation block's notified references drop the deleted object, then Vehicle::onDeleteNotify.
//@WRITTEN 0x00438998 Flyer::onDeleteNotify
void Flyer::onDeleteNotify( SimObject *object )
{
   nav.clearMatchingNotifiedRef( object );
   Vehicle::onDeleteNotify( object );
}

// Zeroes five floats and gives each of the four control axes that is present a 0.25 second
// transition toward 0.
//@WRITTEN 0x004389b8 Flyer::resetMovement
void Flyer::resetMovement()
{
   throttleCommand = steerCommand = desiredSpeed = yawVelocity = 0.0f;
   steerCommandRate = 0.0f;
   if( controlAxes[ 1 ] )
      controlAxes[ 1 ]->start( 0.0f, 0.25f );
   if( firstAxis )
      firstAxis->start( 0.0f, 0.25f );
   if( secondAxis )
      secondAxis->start( 0.0f, 0.25f );
   if( controlAxes[ 0 ] )
      controlAxes[ 0 ]->start( 0.0f, 0.25f );
   forwardSpeed = 0;
}


// The Tank's routine again over the Flyer's own time-slice members.
//@WRITTEN 0x00438a48 Flyer::takeTimeSliceIfElapsed
bool Flyer::takeTimeSliceIfElapsed( float interval )
{
   float now = getManager()->getCurrentTime();
   float d   = now - objectClock;
   if( d >= interval )
   {
      clockPrev = objectClock;
      tickDt    = now - objectClock;
      objectClock = now;
      return true;
   }
   return false;
}

// The Flyer's tick shim: when the time slice (1/30 second) has elapsed, advances the object.
// Flyer::processEvent calls it for the timer event.
//@WRITTEN 0x00438aa4 Flyer::tickAt30Hz
void Flyer::tickAt30Hz()
{
   if( takeTimeSliceIfElapsed( 1.0f / 30.0f ) )
      advanceMovingObjectTick();
}

// The tick gated by a small epsilon chosen by a flag, as the Tank's is.  Processing a movement
// query catches the flyer's tick up before the answer.
//@WRITTEN 0x00438ac0 Flyer::selectEpsilonAndCompare
void Flyer::selectEpsilonAndCompare()
{
   float epsilon = inDemoPlayback ? 1e-06 : 0.01;
   if( takeTimeSliceIfElapsed( epsilon ) )
      advanceMovingObjectTick();
}

// The Flyer's 30 Hz tick, the twin of the Herc's advanceAimingObjectTick.
//@WRITTEN 0x00438b08 Flyer::advanceMovingObjectTick
void Flyer::advanceMovingObjectTick()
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
         if( rxTimeValid != 0 )
            updateAirborneMovementState();
         else
            interpolateGroundMovementState();
      }
      else
         replicateMovementAt60Hz();
      return;
   }

   // Compared on the extended value (item: no float round), then reset and re-flag.
   {
      Timer *t = &maskRefreshTimer;
      if( t->getElapsed() > 7.0f )
      {
         t->reset();
         setMaskBits( NetMaskFullState );
      }
   }

   type.set( 0x40000UL, weaponArray != 0 && weaponArray->weaponCount() != 0 );
   type.set( 0x30000UL, destructionState == 0 );

   // Server-owned OR locally simulated.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager
       || isLocallyOwned() )
   {
      if( isSubsystemUsable( &reactorState,
                                   tickDt ) )
         setMaskBits( NetMaskReactorCharge );
   }

   // BOTH gates clear.
   const bool bothGatesClear = ( destructionState == 0 && previewMode == 0 );
   if( bothGatesClear )
      tickMovement();

   if( isGhost() )
      updateViewShake();

   {
      if( isGhost() || ( weaponArray != 0 && weaponArray->fireRequestMask != 0 ) )
      {
         if( isLocallyOwned()
             && !testVehicleStateByteFlag( 0x10 )
             && inDemoPlayback == 0 )
            computeAimSolutionWithoutDisturbingAim();

         scaleControlAxesBackToInput();

         weaponArray->updateAllMountTransforms( &weaponAimAngles,
                                                   &publishedTransform, false );
      }
   }

   // A JOIN: always reached past the two early-outs.
   advanceNetObjectSubsystems( tickDt );
}

//=================================================================================================
//
// A non-zero gate byte (previewMode) or a negative id both coerce the id to 0 (silence).  Nothing happens when the id is
// already the active one.  Otherwise: no sound subsystem -> the active id is cleared (not set) and the routine leaves; an old
// handle is selected, stopped, released and zeroed; a non-zero new id starts at the vehicle's transform with the vehicle's
// velocity; the id is stored LAST, from both arms that reach it.
//=================================================================================================
//@WRITTEN 0x00438d48 Flyer::setActiveLoopingSound
void Flyer::setActiveLoopingSound( Int32 sound )
{
   Int32 id = sound;
   if( previewMode != 0 || id < 0 )
      id = 0;

   if( id != activeSound )
   {
      Sfx::Manager *sfx = flsFindSfx( getManager() );
      if( !sfx )
      {
         activeSound = 0;
         return;
      }
      if( loopHandle )
      {
         sfx->selectHandle( loopHandle );
         sfx->stop();
         sfx->release();
         loopHandle = 0;
      }
      if( id )
         loopHandle = sfx->playAt( id, transform, lVelocity );
      activeSound = id;
   }
}

//=================================================================================================
// Called each tick (advanceMovingObjectTick).
//
// With a sound active and the sound manager present: select the playing handle, then
//   * the active sound is the definition's startupSound one and it has finished  -> switch to flySound's;
//   * the active sound is flySound's: below the 0.5 health-ratio threshold (healthRatioCAC, a strict compare) switch
//     to damagedFlySound's;
//   * else the active sound is damagedFlySound's: above the threshold (strict) switch to flySound's;
//   * else the active sound is shutdownSound's and it has finished -> silence.
// The first test runs unconditionally before the chain (its outcome can change the active sound the second test reads, which is
// why both reload activeSound); the three-way chain is an if/else-if.  The transform and velocity go to the handle last,
// whichever arm ran.
//=================================================================================================
//@WRITTEN 0x00438ddc Flyer::chainLoopingSoundWhenDone
void Flyer::chainLoopingSoundWhenDone()
{
   if( activeSound == 0 )
      return;

   Sfx::Manager *sfx = flsFindSfx( getManager() );
   if( !sfx )
      return;

   sfx->selectHandle( loopHandle );

   if( definition()->startupSound == activeSound )
   {
      if( sfx->isDone() )
         setActiveLoopingSound( definition()->flySound );
   }

   if( definition()->flySound == activeSound )
   {
      if( healthRatioCAC < 0.5f )
         setActiveLoopingSound( definition()->damagedFlySound );
   }
   else if( definition()->damagedFlySound == activeSound )
   {
      if( healthRatioCAC > 0.5f )
         setActiveLoopingSound( definition()->flySound );
   }
   else if( definition()->shutdownSound == activeSound )
   {
      if( sfx->isDone() )
         setActiveLoopingSound( 0 );
   }

   sfx->setTransform( transform, lVelocity );
}

// A removed object answers false.  The area damage, movement state, control axis, settle and area
// effect events return their callee's answer; the navigation order always answers true and the
// command code false (both are Flyer-only overrides of events Vehicle handles itself); the tick
// and HUD attach and detach events break to a shared true; anything else is Vehicle::processEvent's.
//@WRITTEN 0x00438ef8 Flyer::processEvent
//=================================================================================================
bool Flyer::processEvent( const SimEvent *event )
{
   if( isRemoved() )
      return false;

   switch( event->type )
   {
      case SS_EV_AREA_DAMAGE:
         return applyAreaDamageAndImpulse( (SimDamageEvent *) event );

      case SS_EV_MOVEMENT_STATE:
         return dispatchByMovementState( (SSVehicleTickEvent *) event );

      case SS_EV_CONTROL_AXIS:
         return handleVehicleControlAxisEvent( (const SimActionEvent *) event );

      case SS_EV_WARP_TRANSFORM:
         return settleVehicleOntoTerrain( (const SSFlWarpEvent *) event );

      case SS_EV_AREA_EFFECT:
         return triggerAreaEffect( (const VehicleCollisionEvent *) event );

      case SS_EV_TASK_COMMAND:
         return applyNavigationOrder( (const TaskCommandEvent *) event );

      case SS_EV_OBJECT_CHATTER:
         return handleVehicleCommandCode( (const SSFlObjectChatterEvent *) event );

      case SS_EV_WEAPON_ARRAY_MOUNT:
         if( isGhost() )
         {
            const WeaponArrayMountEvent *in = static_cast<const WeaponArrayMountEvent *>( event );
            WeaponArrayMountEvent *out = new WeaponArrayMountEvent;
            out->mountIndex = in->mountIndex;
            out->itemTypeId = in->itemTypeId;
            out->address.set( ServerManagerId, ServerManagerId );
            manager->postCurrentEvent( out );
            return true;
         }
         else
         {
            setMaskBits( NetMaskMountState );
            return weaponArray->processEvent( event );
         }

      case SS_EV_TICK:
      {
         tickAt30Hz();
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager
             || isLocallyOwned() )
            shieldRecord.updateEnableState( &publishedTransform,
                                            static_cast<const SSVehicleTickEvent *>( event )->value );
         return true;
      }

      case SS_EV_FORWARD_IF_NOT_DESTROYED:
         if( destructionState == 0 )
            Vehicle::processEvent( event );
         break;

      case SS_EV_HUD_ATTACH:
      {
         hudAttached = 1;
         SimGui::HudManager *hud =
            dynamic_cast<SimGui::HudManager *>( manager->findObject( (SimObjectId) HudManagerId ) );
         if( hud )
         {
            hud->eventSetNotifiedRefs( this );
            hud->addHudElement( 0x02 );
            hud->addHudElement( 0x01 );
            hud->addHudElement( 0x03 );
            hud->addHudElement( 0x06 );
            hud->addHudElement( 0x07 );
            hud->addHudElement( 0x0f );
            hud->addHudElement( 0x0e );
            hud->addHudElement( 0x0d );
            if( shieldRecord.componentHudHandle() )
               hud->addHudElement( 0x05 );
         }
         aimAngles.set();
         Vehicle::processEvent( event );
         break;
      }

      case SS_EV_HUD_DETACH:
      {
         SimGui::HudManager *hud =
            dynamic_cast<SimGui::HudManager *>( manager->findObject( (SimObjectId) HudManagerId ) );
         if( hud )
            hud->eventSetNotifiedRefs( 0 );
         hudAttached = 0;
         break;
      }

      default:
         return Vehicle::processEvent( event );
   }
   return true;
}

// What loadVehicleShape ends with: sets the type word, runs initSpawnedVehicle (damage regions,
// weapon mounts, axes and the 30 Hz tick registration) and sets up each control axis present.
//@WRITTEN 0x00439298 Flyer::spawnIntoWorld
void Flyer::spawnIntoWorld()
{
   type = 0x2030200;

   Vehicle::spawnIntoWorld();

   if( firstAxis )
   {
      firstAxis->initModeFlags( false, 1.0f, 1.0f );
      firstAxis->setMode2Vector( true, 2.0f, 0.0f, 0.0f );
      firstAxis->setMode1Vector( true, 2.0f, 0.0f, 0.0f );
      firstAxis->setMode0Vector( true, 8.0f, 0.0f, 0.0f );
   }
   if( secondAxis )
   {
      secondAxis->initModeFlags( false, 1.0f, 1.0f );
      secondAxis->setMode2Vector( true, 2.0f, 0.0f, 0.0f );
      secondAxis->setMode1Vector( true, 2.0f, 0.0f, 0.0f );
      secondAxis->setMode0Vector( true, 8.0f, 0.0f, 0.0f );
   }

   initializeCockpitNodes();
   resetMovement();
   initVehicleCollisionBox();

   objectClock = manager->getCurrentTime();

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      if( dropPointIndex != NoDropPoint )
         chooseDropPointTransform();

      replicateMovementAt60Hz();

      callVehicleScript( this, 2, (char **) &scriptOnAdd, idString );
      callVehicleScript( this, 2, (char **) &scriptOnEnabled, idString );
   }
   else
   {
      if( (bool) isLocallyOwned() )
      {
         // manager->findObject( "orbitCamera" ); a hit becomes the
         // orbit camera's target.
         SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
         if( orbit )
            orbit->setTarget( this );
      }
   }

   initStateDone = 1;
}

// The Herc's and Tank's onAdd plus a Flyer-only step: Vehicle::onAdd; on a client with no render
// image yet, the vehicle render image; then, unless the owner client is the server's, the two
// control axes; then, when the definition key is positive, the shape loader with the key.
//@WRITTEN 0x00439424 Flyer::onAdd
bool Flyer::onAdd()
{
   if( !Vehicle::onAdd() )
      return false;

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager
       && !clientRenderImage )
   {
      clientRenderImage = new VehicleRenderImage;
      clientRenderImage->transform.identity();
      clientRenderImage->shapeInstance = 0;
   }

   if( ownerClientId != ServerManagerId )
   {
      firstAxis = new TimedTransition;
      secondAxis = new TimedTransition;
   }

   if( definitionId > 0 )
      loadShape( definitionId );
   return true;
}

// Stops the looping sound, then Vehicle::onRemove; the Tank's order is the reverse.
//@WRITTEN 0x00439540 Flyer::onRemove
void Flyer::onRemove()
{
   setActiveLoopingSound( 0 );
   Vehicle::onRemove();
}

// Vehicle::inspectRead first, then the four payloads in tag order (name, id, position, heading;
// the id is read and dropped), and the object puts itself where the editor says through a
// transform event handed to its own processEvent.
//@WRITTEN 0x00439558 Flyer::inspectRead
void Flyer::inspectRead( Inspect *inspector )
{
   Vehicle::inspectRead( inspector );

   char    name[ Inspect::MAX_STRING_LEN + 1 ];
   Point3F pos;
   EulerF  rot( 0, 0, 0 );
   Int32   id;

   inspector->read( IDITG_HERC_NAME, name );
   inspector->read( IDITG_HERC_ID, id );
   inspector->read( IDITG_HERC_POSITION, pos );
   inspector->read( IDITG_HERC_ROTATION, rot.z );
   rot.set( 0, 0, rot.z );
#if STARSIEGE_VERSION >= 1004
   manager->assignName( this, name );   // 1.004: the name read is the object's name
#endif

   TMat3F mat( rot, pos );
   SimObjectTransformEvent event( mat );
   processEvent( &event );
}

// Vehicle::inspectWrite first, then the object's name, its id, its position and its heading.
//@WRITTEN 0x004396d4 Flyer::inspectWrite
void Flyer::inspectWrite( Inspect *inspector )
{
   Vehicle::inspectWrite( inspector );
   inspector->write( IDITG_HERC_NAME, (Inspect::IString) getName() );
   inspector->write( IDITG_HERC_ID, (Int32) getId() );
   inspector->write( IDITG_HERC_POSITION, publishedTransform.p );
   inspector->write( IDITG_HERC_ROTATION, computeHeadingFromVector( &publishedTransform ) );
}

// The Flyer's own axis handler (not the Herc's or the Tank's).  It opens with the guards of
// Tank::handleAxisInputEvent: in the second destruction mode with action 999 it answers true and
// does nothing; in any other non-zero mode it refuses all but the three look actions; a destroyed
// pilot entry refuses everything.
//@WRITTEN 0x004397b4 Flyer::handleVehicleControlAxisEvent
bool Flyer::handleVehicleControlAxisEvent( const SimActionEvent *ev )
{
   if( destructionState == Removed && ev->action == SS_ACT_999 )
      return true;

   const bool passesWhenModeSet = ( ev->action == IDACTION_LOOK_X
                                    || ev->action == IDACTION_LOOK_Y
                                    || ev->action == IDACTION_LOOK_CENTER );
   if( destructionState != 0 && !passesWhenModeSet )
      return false;

   if( regionRecord && regionRecord->queued )
      return false;

   switch( ev->action )
   {
      case IDACTION_PITCH:
         firstAxis->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_ROLL:
         secondAxis->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_YAW:
         controlAxes[ 0 ]->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_MOVE_Y:
      case IDACTION_SPEED:
         if( reactorState.rechargeEnabled )
            controlAxes[ 1 ]->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_LOOK_X:
         if( ev->device == 1 )
            controlAxes[ 2 ]->advanceTimedTransition(
                                      max( min( ev->fValue, 1.0f ), -1.0f ) * 300.0f );
         else
            controlAxes[ 2 ]->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_LOOK_Y:
         if( ev->device == 1 )
            controlAxes[ 3 ]->advanceTimedTransition(
                                      max( min( ev->fValue, 1.0f ), -1.0f ) * 300.0f );
         else
            controlAxes[ 3 ]->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_LOOK_CENTER:
         controlAxes[ 2 ]->retarget( 0.0f, 0.25f );
         controlAxes[ 3 ]->retarget( 0.0f, 0.25f );
         break;

      case IDACTION_FIRE:
         if( ev->fValue > 0.0f )
            statusFlags |= SS_VEHICLE_STATUS_FIRE_HELD;
         else
            statusFlags &= ~SS_VEHICLE_STATUS_FIRE_HELD;
         break;

      case IDACTION_STOP:
      case IDACTION_REVERSE_THROTTLE:
         break;

      default:
         return handleInGameCommand( ev );
   }
   return true;
}

// Event sub-type 1 re-applies the object's own transform and answers true; any other sub-type
// answers whatever updateArtilleryState answers.  The Tank has a twin.
//@WRITTEN 0x00439a58 Flyer::dispatchByMovementState
bool Flyer::dispatchByMovementState( SSVehicleTickEvent *ev )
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

// The translucent flag is a named char built in two statements (`= a || b;` then `&= !c;`): three mentions keep it in a register;
// Tank's and Herc's one-expression form (two mentions) gets a slot here.  The pod loop's tests are
// `if( !shape ) continue; if( podEntries[ i ] ) if( podEntries[ i ]->queued ) continue;` (the nested pair reloads the entry).
//@WRITTEN 0x00439a70 Flyer::buildQueryRenderImage
bool Flyer::buildQueryRenderImage( SimRenderQueryImage *query )
{
   if( !clientRenderImage->resourceManager )
      clientRenderImage->resourceManager = SimResource::get( manager );
   switch( destructionState )
   {
   case Destroyed:
      return false;
   case Alive:
   {
      correcting = 1;
      selectEpsilonAndCompare();
      correcting = 0;
      flagViewpointNear( query->renderContext );
      esShapeInstance->animateRoot();
      esShapeInstance->commitDetailLevelAndUpdate();
      clientRenderImage->transform = publishedTransform;
      clientRenderImage->root = ::findObject( manager, SimRootContainerId, clientRenderImage->root );
      if( !clientRenderImage->resourceManager )
         clientRenderImage->resourceManager = SimResource::get( manager );
      clientRenderImage->lightDirection = SimPlanet::shadowDirection;
      clientRenderImage->castShadow = false;
      clientRenderImage->shapeDetailScale = ssVehicleShapeDetailScale;
      clientRenderImage->shadowRenderFactor = ssVehicleShadowRenderFactor;
      weaponArray->refreshAllMountRenderState();
      SimContainer *container = getContainer();
      if( container )
         clientRenderImage->hazeValue = container->getHazeValue( *query->renderContext, clientRenderImage->transform.p );
      query->count = 1;
      query->image[ 0 ] = clientRenderImage;
      weaponArray->processQuery( query );
      clientRenderImage->shape = clientRenderImage->shapeInstance;
      clientRenderImage->shadowDetailScale = ssVehicleShadowDetailScale;
      TSRenderContext *renderContext = query->renderContext;
      if( castsShadow && !clientRenderImage->groundMaterialEnabled )
         clientRenderImage->preRenderShadow( *renderContext, manager->getCurrentTime() );
      const float nearDistance = renderContext->getCamera()->getNearDist();
      Point3F cameraPoint;
      m_mul( clientRenderImage->transform.p, renderContext->getCamera()->getTWC(), &cameraPoint );
      clientRenderImage->sortValue = cameraPoint.y <= nearDistance ? 0.99f : nearDistance / cameraPoint.y;
      const bool alphaCapable = ( renderContext->getSurface()->getCaps() & 1 ) != 0;
      char translucentNoGround = alphaCapable || clientRenderImage->shadowSettings.blurMethod != 0;
      translucentNoGround &= !clientRenderImage->groundMaterialEnabled;
      if( translucentNoGround || ( clientRenderImage->groundMaterialEnabled && alphaCapable ) )
         clientRenderImage->itype = SimRenderImage::Translucent;
      else
         clientRenderImage->itype = SimRenderImage::Normal;

      if( soundOn && ( !isLocallyOwned() || !hudAttached ) )
      {
         for( Int32 i = 0; i < definition()->podCount; ++i )
         {
            // Never read.  The original's frame has an untouched 12-byte slot here, after cameraPoint and below the
            // loop), a point for the m_mul below is the guess.  Without it the code is the same and every offset
            // above 0x5c is 12 lower.
            Point3F offset;
            if( alphaCapable && !podShapesA[ i ] )
            {
               ResourceManager *resources = SimResource::get( manager );
               if( i == 0 )
                  shapeResA = resources->load( definition()->exhaustShapeT, true );
               podShapesA[ i ] = new TS::ShapeInstance( shapeResA, *resources );
               podThreadsA[ i ] = podShapesA[ i ]->CreateThread();
               podThreadsA[ i ]->SetPosition( i * 0.2f );
            }
            else if( !podShapesB[ i ] )
            {
               ResourceManager *resources = SimResource::get( manager );
               if( i == 0 )
                  shapeResB = resources->load( definition()->exhaustShapeNT, true );
               podShapesB[ i ] = new TS::ShapeInstance( shapeResB, *resources );
               podThreadsB[ i ] = podShapesB[ i ]->CreateThread();
               podThreadsB[ i ]->SetPosition( i * 0.2f );
            }
            images[ i ].shape = alphaCapable ? podShapesA[ i ] : podShapesB[ i ];
            podThreads[ i ] = alphaCapable ? podThreadsA[ i ] : podThreadsB[ i ];
            if( !images[ i ].shape )
               continue;
            if( podEntries[ i ] )
               if( podEntries[ i ]->queued )
                  continue;
            query->image[ query->count++ ] = &images[ i ];
            static_cast<RMat3F &>( images[ i ].transform ) = static_cast<const RMat3F &>( clientRenderImage->transform );
            m_mul( podPoints[ i ], clientRenderImage->transform, &images[ i ].transform.p );
            images[ i ].itype = SimRenderImage::Translucent;
            images[ i ].sortValue = clientRenderImage->sortValue + 0.00001f;
            ( (TS::ShapeInstance *) images[ i ].shape )->animate();
         }
      }
      return true;
   }
   }
   return false;
}

//@WRITTEN 0x0043a098 Flyer::processQuery
bool Flyer::processQuery( SimQuery *q )
{
   if( isRemoved() )
      return false;

   switch( q->type )
   {
      case SimRenderQueryImageType:
         return buildQueryRenderImage( (SimRenderQueryImage *) q );
      case SimObjectTransformQueryType:
         return answerTransformQuery( q );
      case SS_QUERY_MOUNT_NODE:
         return answerTransformAndVelocityQuery( q );
      case SimCameraQueryType:
         return buildOrbitCameraQuery( (SimCameraQuery *) q );
      case SS_QUERY_WEAPON_ARRAY:
         setMaskBits( NetMaskMountState );
         return weaponArray->processQuery( q );
      case SimImageTransformQueryType:
      {
         SimImageTransformQuery *r = (SimImageTransformQuery *) q;
         r->transform = getTransform();
         break;
      }
      default:
         return Vehicle::processQuery( q );
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// -- buildOrbitCameraQuery, the 0x400 arm of processQuery: Herc::queryCamera's twin with the
// flyer's own tick gate and eye update.  Answers false until the HUD is attached; otherwise catches the tick up, rebuilds the
// eye transform (activateOrbitCamera), fills the camera record -- field of view from the scope range, near plane, far plane
// (the override global when above zero, else 1e7), the eye transform -- lets the HUD refresh its canvas geometry and hands the
// eye to the sound listener.
//@WRITTEN 0x0043a154 Flyer::buildOrbitCameraQuery
bool Flyer::buildOrbitCameraQuery( SimCameraQuery *query )
{
   if( !hudAttached )
      return false;
   selectEpsilonAndCompare();
   activateOrbitCamera();
   query->cameraInfo.fov = updateScopeRangeExtents();
   query->cameraInfo.nearPlane = hudAttached ? SS_CAMERA_NEAR_PLANE_ON : SS_CAMERA_NEAR_PLANE_OFF;
   query->cameraInfo.farPlane = gSSCameraFarPlaneOverride > 0.0f
      ? gSSCameraFarPlaneOverride : SS_CAMERA_FAR_PLANE_DEFAULT;
   query->cameraInfo.tmat = eyeTransform;
   findHudObject( manager )->refreshCanvasGeometry( &query->cameraInfo );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
      sfx->setListenerTransform( query->cameraInfo.tmat, Point3F( 0.0f, 0.0f, 0.0f ) );
   return true;
}

// Every chassis loads the same "Herc.sae" action map: the action handler learns this object's key
// bindings.  Unless playback is on, if the action map is not live it is loaded through the
// resource manager; when live it is pushed on the SimActionHandler with this object, and on a
// client the action coordinator's value is cleared.
//@WRITTEN 0x0043a230 Flyer::loadControlActionMap
void Flyer::loadControlActionMap()
{
   if( inDemoPlayback )
      return;

   if( !(bool) controlActionMap )
      controlActionMap = SimResource::get( getManager() )->load( "Herc.sae", true );

   if( (bool) controlActionMap )
      SimActionHandler::find( getManager() )->push( this, (SimActionMap *) controlActionMap );

   if( getManager() != SimGame::get()->getManager( SimGame::SERVER ) )
      findHudObject( getManager() )->orbitActionMapActive = 0;
}

//@WRITTEN 0x0043a320 Flyer::answerTransformQuery
bool Flyer::answerTransformQuery( SimQuery *q )
{
   selectEpsilonAndCompare();
   return Vehicle::processQuery( q );
}

//@WRITTEN 0x0043a33c Flyer::getPosition
void Flyer::getPosition( Point3F *out )
{
   *out = publishedTransform.p;
}

// Vehicle::onPreLoad first, then the definition's two exhaust shape names through the preload
// manager.
//@WRITTEN 0x0043a358 Flyer::onPreLoad
void Flyer::onPreLoad( SimPreLoadManager *loader )
{
   Vehicle::onPreLoad( loader );

   const FlyerDefinition *def = definition();
   if( !def )
      return;

   if( def->exhaustShapeT[ 0 ] )
      loader->preLoadTSShape( def->exhaustShapeT );
   if( def->exhaustShapeNT[ 0 ] )
      loader->preLoadTSShape( def->exhaustShapeNT );
}

//@WRITTEN 0x0043a534 Flyer::getPreviewAnimationSequenceIndex
SS_VINLINE Int32 Flyer::getPreviewAnimationSequenceIndex()
{
   return 0;
}

//@WRITTEN 0x0043a538 Vehicle::getContactNormal
SS_VINLINE const Point3F *Vehicle::getContactNormal()
{
#ifdef __clang__
   static Point3F up;   // clang: 1.004 returns the address of this local and the caller (ssSensorAiModule.cpp) reads 0,0,1 from the dead frame
#else
   Point3F up;
#endif
#line 974
   up.x = 0.0f;
   up.y = 0.0f;
   up.z = 1.0f;
   return &up;
}

// The "not already destroyed" test, the same as the Herc's and the Tank's.
//@WRITTEN 0x0043a554 Flyer::isNotDestroyed
SS_VINLINE bool Flyer::isNotDestroyed()
{
   return destructionState == 0;
}

// Copies one aim point to the other, member by member, as the Tank's twin does.
//@WRITTEN 0x0043a574 Flyer::scaleControlAxesBackToInput
SS_VINLINE void Flyer::scaleControlAxesBackToInput()
{
   weaponAimAngles = aimAngles;
}
