//
// tank.cpp -- the Tank module: constructors, destructor, event handling, the 30 Hz tick, inspect and
// control-axis handlers.
// The class and its layout are in fear/inc/tank.h.
//
//
// Tank is a Vehicle subclass.  Its ghost reader and demo writer are implemented below; the matching packUpdate
// and demo playback remain separate virtual overrides.
//

#include <grdFile.h>              // the pool opens .dtb .dtf .sae
#include <ssSubsystemQueries.h> // the module's header statics: armour first
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHercQuery.h>
#include <ssDetailPreferences.h>
#include <ssActionCoordinator.h>
#include <simPlanet.h>
#include <g_surfac.h>
#include <soundFX.h>

#include <ssCampaignSquadState.h>
#include <tankShapeRecord.h>
#include <tank.h>
#include <simGame.h>
#include <ssTankLoopSound.h>
#include <vehicleRenderImage.h>
#include <weaponArray.h>
#include <ssAiManeuver.h>
#include <ssVehicleTick.h>
#include <weaponArrayMountEvent.h>
#include <ssHudManager.h>
#include <triggerCommand.h>
#include <simCameraOrbit.h>
#include <esfObjectTypes.h>
#include <ssAngles.h>

// Tank::initializeDamageRegions and its scratch vector are in ssTankImpact.cpp, the same translation unit;
// that unit's static construction and destruction come first, and the 'TANK' registration here follows.

// Vehicle::inspectRead and inspectWrite are Vehicle members; they are called qualified below.

// The Tank's own event handlers and helpers processEvent reaches (the tank and the event in registers; -pr).


// The Resource<SimActionMap> that ~Tank unlocks is Tank's own storage: at or above the Vehicle's end, inside Tank.
// ssTankGroundNormal.h keeps its byte offsets (its .cpp cannot include tank.h); these tie them to the members.

using namespace SSTankLoopSoundLayout;

extern bool  gSSCollisionDetail;

// The Tank definitions' registry, block size VectorDefaultBlockSize (5).
VectorPtr<void *> gSsTankDefinitions;

// The sound manager by id 0x15, through an inline that takes the SimManager as its own
// parameter, which is what a by-value inline parameter costs.
static inline Sfx::Manager *tlsFindSfx( SimManager *manager )
{
   return (Sfx::Manager *) manager->findObject( SfxSubsystemId );
}

// updateDetailAndOrientation's clamp: the value held to +-range.  The
// arguments are spilled to temporaries, so it is an inline taking floats by value.
static inline float clampToRange( float value, float range )
{
   if( value >= range )
      return range;
   if( -range >= value )
      return -range;
   return value;
}

//=================================================================================================
//
//
//=================================================================================================
// The element read goes through two inline accessors, as VectorPtr<T>::operator[] does --
// `(T&) Vector<void*>::operator[]( i )`, a reference cast over the base's element.
// That cast keeps Borland from strength-reducing the walk: the body reloads the registry
// on every trip and re-indexes the answer, where a plain `array[i]`
// hoists the pointer and steps it by four.
//
// A miss is silent.  The one production dereference of the answer
// (Tank::processArguments) faults on a null.  The mask accessors always read 0.
// SSTkShapeRecord is declared in inc/tankShapeRecord.h.
// tkShapeAt / tkRecordAt are in tankShapeRecord.h (Tank::Tank(long,long) scans the same registry inline).

//@WRITTEN 0x0042fde0 findVehicleShapeRecordByKey
void *findVehicleShapeRecordByKey( Int32 key )
{
   for( Int32 i = 0; i < gSsTankDefinitions.size(); i++ )
      if( tkRecordAt( i )->key == key )
         return tkRecordAt( i );
   return 0;
}

//---------------------------------------------------------------------------------------------
// Tank::initState.  It starts no transition of its own.  The Tank's counterpart of the Herc's and the Flyer's,
// called last by both constructors.  The two startTimedTransition calls are (axis, target 0.0f, width 0.25f),
// in source order.  The heading the initial axes steer to is 75 degrees.
//@WRITTEN 0x0042fe18 Tank::initState
void Tank::initState()
{
   hullHeading = 0;
   aimLimits.set( SS_DEGREES( 75.0 ), 0, 0 );
   aimLimitsFull.set( SS_DEGREES( 75.0 ), 0, 0 );
   requestedHeading = 0;
   lookPitchStep = 0;
   headingRequested = 0;
   throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
   throttleCommandRate = steerCommandRate = 0.0f;
   if( controlAxes[ 1 ] )
      controlAxes[ 1 ]->start( 0.0f, 0.25f );
   if( controlAxes[ 0 ] )
      controlAxes[ 0 ]->start( 0.0f, 0.25f );
   spareFloat = 0;
   forwardSpeed = 0;

   memset( &steerLatch, 0, 0x18 );
   memset( &clearedBlockHead, 0, 0x38 );
   memset( &snapshotReserved, 0, 0xc2c - 0xbec );
   memset( &snapSampleTime, 0, 0xb68 - 0xb34 );
   memset( &lastReplicateTime, 0, 0x54 );
   memset( &quantState, 0, 0x14 );
   memset( &snapshotTimeSlice, 0, 0x10 );
   memset( &treads, 0, sizeof( treads ) );

   soundHandle  = 0;
   soundRunning = 0;
   soundStopped = 0;
   explosionCarrierDebris = 0;
   throttleCommand = 0;
   throttle = 0;
   steerCommand = 0;

   TMat3F mat;
   mat.identity();
   SimMovement::setTransform( mat );

   acceleration = desiredSpeed = yawVelocity = spareFloat = 0.0f;
   previousSpeed = previousYawRate = targetSpeed = 0.0f;
   rightServos = leftServos = 1.0f;

   weaponArray = new WeaponArray;

   if( vehicleDefinition )
   {
      // The Pascal type list and the mount-code copy of the Flyer's initState: one index for both loops, incremented
      // between the load and the store.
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
   trackedTarget = 0;
   flashlightThread = 0;
   getVehicleDefinition();
}

//---------------------------------------------------------------------------------------------
// The default constructor, which TaggedClass<Tank>::create calls.  It runs the Vehicle constructor, sets the vtable,
// nulls the Resource<SimActionMap>, constructs the two Timers, sets the definition key to -1,
// then calls initState.
//@WRITTEN 0x00430114 Tank::Tank()
Tank::Tank()
{
   definitionId = NoDefinition;
   initState();
}

//---------------------------------------------------------------------------------------------
// The spawn's constructor.  The key is stored, then overwritten with the
// default 1, then put back if the tank record table holds it (first match; the count re-read on
// every pass); the record is looked up by the resulting key, the owner client stored,
// then initState.  The key is stored twice, as the constructor's source does.
//@WRITTEN 0x00430160 Tank::Tank(long,long)
Tank::Tank( Int32 key, Int32 ownerClient )
{
   definitionId = key;
   definitionId = 1;
   for( Int32 i = 0; i < gSsTankDefinitions.size(); i++ )
   {
      if( key == tkRecordAt( i )->key )
      {
         definitionId = key;
         break;
      }
   }
   vehicleDefinition = (VehicleDefinition *) findVehicleShapeRecordByKey( definitionId );
   ownerClientId = ownerClient;
   initState();
}

//---------------------------------------------------------------------------------------------
// The destructor.  The shape instance is deleted through its own
// table (flags 3), the Resource<SimActionMap> unlocks (its inline destructor),
// then ~Vehicle.
//@WRITTEN 0x004301fc Tank::~Tank
Tank::~Tank()
{
   if( esShapeInstance )
      delete esShapeInstance;
   // ~Vehicle is the base destructor, Vehicle::~Vehicle (ssVehicleClass.cpp): the compiler calls it after this body.
}

//=============================================================================================
// PART 1 -- the two time-slice gates (Tank and Flyer)
//=============================================================================================
//
// What it is.  A fixed-step gate.  The object carries the clock reading it last accepted; when the
// manager's clock has moved on by at least `interval`, the gate advances that reading, publishes
// the step it just took, and answers true.  Otherwise it changes nothing and answers false.
//
// The two callers of each copy supply the interval: 1/30 s from tickAt30Hz, or 1e-6 / 0.005 from
// selectEpsilonAndCompare depending on the object's gate byte.  Both callers, on a true
// answer, go on to run the class's tick body.
//
// The published step is not the tested delta, and the order matters.  The original code computes
// `now - last` is computed twice: once into a temporary for the comparison
// and once again, after the previous reading has been copied aside, straight into the elapsed
// field.  Both evaluations see the same clock, so they produce the same number --
// but the second one is what lands in the object, and it lands before the clock is advanced.  Written
// in that order here; collapsing it to one temporary would be the same value today and a different
// one the day anything is inserted between.
//
// There is no null test on the manager pointer; it is dereferenced at once.  Reproduced.
//---------------------------------------------------------------------------------------------

//---------------------------------------------------------------------------------------------
// The two bodies are each written over their own real class, so that each compiles
// to its own code.  `now` is a float
// local assigned from the manager's clock (a dword move, spilled); the difference is
// a float local too (stored and reloaded: the double rounding the compare
// sees), and the advance moves the spilled clock as a dword.
//---------------------------------------------------------------------------------------------
// Tank.
//@WRITTEN 0x00430260 Tank::takeTimeSliceIfElapsed
bool Tank::takeTimeSliceIfElapsed( float interval )
{
   float now = getManager()->getCurrentTime();
   float d   = now - snapshotTimeSlice.lastSlice;
   if( d >= interval )
   {
      snapshotTimeSlice.prevSlice   = snapshotTimeSlice.lastSlice;
      snapshotTimeSlice.lastElapsed = now - snapshotTimeSlice.lastSlice;
      snapshotTimeSlice.lastSlice   = now;
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// Tank::tickAt30Hz -- processEvent's tick arm.  The time-slice gate (Tank::takeTimeSliceIfElapsed,
// ssTimeSliceGates.cpp)
// with the period passed as a raw immediate, exactly 1/30; a taken slice advances the object.
//@WRITTEN 0x004302bc Tank::tickAt30Hz
void Tank::tickAt30Hz()
{
   if( takeTimeSliceIfElapsed( 1.0f / 30.0f ) )
   {
      advanceObjectTick();
   }
}

//@WRITTEN 0x004302d8 Tank::selectAimTimeSlice
void Tank::selectAimTimeSlice()
{
   float epsilon = inDemoPlayback ? SS_EPS_FLAG_SET : SS_EPS_FLAG_CLEAR;
   if( takeTimeSliceIfElapsed( epsilon ) )
      advanceObjectTick();
}

//=============================================================================================
// advanceObjectTick
//=============================================================================================
//
// THE TANK'S 30 Hz TICK BODY.  It is called from tickAt30Hz (ssHercEvents.cpp lists the three identical thunks and
// which advance* each calls).  It is void: no caller reads a result.
//
// One global decides whether any of it runs.  When it is non-zero the entire body
// is replaced by a three-way pick between updateTrackedHeading, interpolateGhostVelocity and
// replicateSpawnState -- and that arm returns, so advanceNetObjectSubsystems does not run either.
// ssVehicleTick.cpp names the global; no writer of it is known.
//
// The manager test appears four times and is `SimGame::get()->getManager(1) == this->manager`
// each time, re-evaluated from scratch -- the code does not cache it.  Kept as four calls
//  because collapsing them to one local would change what happens if the manager moves mid-tick;
// ssVehicleTick.cpp makes the same argument about the same four calls in the Herc twin.
//
// The two flag rewrites are rewrites, not ORs.  `and` the bits away, `or` the new value
// in.  ssSpawnState.cpp records the same Borland idiom in three different functions, and
//  its warning applies unchanged: a transcription that only ORed would agree until the first time
//  the condition went back to false.
//
// advanceNetObjectSubsystems always RUNS on any path that gets past the two early-outs and the
// global.  It is a JOIN: three skips land on it and so does the fallthrough
//  from the component block.  A transcription that put it inside the last `if` would drop it on
//  exactly the inputs the skips select for.
//
//@WRITTEN 0x00430320 Tank::advanceObjectTick
void Tank::advanceObjectTick()
{
   // a test of the low two flag bits -- either bit returns.  The original normalises the bool twice
   // between the test and the branch; it changes nothing.
   if( isRemoved() )
      return;

   if( previewMode != 0 )
      return;

   //------------------------------------------------------------------------------------------
   // The whole body below is skipped when this is set, and this arm returns.
   //
   // The three-way is byte-for-byte section A of the dispatcher above with the same two fields, so
   // gSSSuspended is read from two independent sites in this file and agrees with itself.
   //------------------------------------------------------------------------------------------
   if( gSSSuspended != 0 )
   {
      if( isGhost() )
      {
         if( snapshotReceived != 0 )
            updateTrackedHeading();
         else
            interpolateGhostVelocity();
      }
      else
      {
         replicateSpawnState();
      }
      return;
   }

   //------------------------------------------------------------------------------------------
   // A Timer, on the evidence of its getElapsed/reset pair and nothing else.
   //
   // 7.0f lives in the constant pool (the Herc's twin pool holds the same value).
   // The reset runs only on strictly greater.
   // A NaN elapsed does NOT reset (Borland's unordered rule).
   //------------------------------------------------------------------------------------------
   if( fullStateResendTimer.getElapsed() > 7.0f )
   {
      fullStateResendTimer.reset();
      setMaskBits( NetMaskFullState );
   }

   // The two flag rewrites: `and` the bits away, `or` the new value in -- a
   // rewrite, not an OR, so a condition going back to false clears the bit.
   {
      // The null test and the field read are on the SAME pointer, so a null
      // WeaponArray is never dereferenced.
      // BitSet32::set( mask, bool ) compiles to Borland's branchless `cond ? bit : 0`.
      type.set( SSArmedObjectType, weaponArray != 0 && weaponArray->weaponCount() != 0 );
   }
   {
      // TWO bits move together, 0x10000 and 0x20000, and they are set when the
      // destroyed latch is clear.
      type.set( 0x30000, destructionState == 0 );
   }

   // The subsystem arm.  Runs when the object is on manager 1 OR is locally simulated.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager
       || isLocallyOwned() )
   {
      if( isSubsystemUsable( &reactorState, snapshotTimeSlice.lastElapsed ) )
      {
         // The 0x800 kind is excluded; every other kind sets the bit.
         if( ownerClientId != 0x800 )
            setMaskBits( NetMaskReactorCharge );
      }
   }

   //------------------------------------------------------------------------------------------
   // A second, independent manager test -- server only, with no locally-simulated
   // fallback.  The Tank also reads the definition's restricted byte (creators store 0,
   // newDrone 1) and skips updateSensorState when it is SET; the same byte gates the
   // view shake and the aim block.  Each site reloads
   // the definition first, so it is re-read, not cached.
   //------------------------------------------------------------------------------------------
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager
       && vehicleDefinition->restricted == 0 )
      updateSensorState( snapshotTimeSlice.lastElapsed );

   // BOTH gates must be clear; the two fields the function opened with, RE-READ.
   // This is the only caller of the ssTankLoco cluster's entry.
   const bool idle = ( destructionState == 0 && previewMode == 0 );
   if( idle )
      maybeUpdateLocomotionAnimation();

   // Client ONLY, and gated a second time on the definition's restricted byte.
   if( isGhost()
       && vehicleDefinition->restricted == 0 )
      updateViewShake();

   //------------------------------------------------------------------------------------------
   // THE AIM / detail / component block.  A set restricted byte jumps to the join,
   // NOT to the return, so advanceNetObjectSubsystems still runs.
   //
   // The entry condition is three terms and it short-CIRCUITS: the null test sits
   // after both jumps, so a client, or a vehicle with the axes flag set, never touches the
   // WeaponArray pointer.
   //------------------------------------------------------------------------------------------
   if( vehicleDefinition->restricted == 0 )
   {
      if( isGhost()
          || headingRequested != 0
          || ( weaponArray != 0 && weaponArray->fireRequestMask != 0 ) )
      {
         // Three conditions, the last two inside the first.  The callee is the Tank's
         // own routine that reads the two look axes and writes the aim targets and the axes flag.
         if( isLocallyOwned()
             && !testVehicleStateByteFlag( 0x10 )
             && inDemoPlayback == 0 )
            applyTwoTimerRates();

         // Unconditional inside the block; a direct call, not the Herc's vtable slot.
         updateDetailAndOrientation();

         // A third manager test.  The force flag is true only for a server-owned object
         // that is NOT locally simulated -- this one ANDs where the subsystem arm ORed.
         //
         // The flag is a logical NOT, not `? 0 : 1`: bcc materialises `!( a || b )` as the branchy
         // a zero-or-one pushed argument, which the image has (a ternary of literals narrows or
         // takes the `inc` shortcut instead).  The parameter stays bool.
         //
         // an explicit load of the WeaponArray; the registers carry the addresses of two
         // members, and the flag is the single stack argument.
         weaponArray->updateAllMountTransforms( &weaponAimAngles, &publishedTransform,
            !( SimGame::get()->getManager( SimGame::SERVER ) != manager
               || isLocallyOwned() ) );
      }
   }

   // A JOIN, not the tail of the block above.  Always reached from here on.
   advanceNetObjectSubsystems( snapshotTimeSlice.lastElapsed );
}

//=============================================================================================
// updateDetailAndOrientation
//=============================================================================================
//
// Called directly from advanceObjectTick's aim block.  It eases the two aim
// quantities toward their targets: the range pair (toward its range target, limited by the range limit) and
// the hull yaw (toward its yaw target), each by at most the definition's rate in radians per second, and
// then rebuilds the head matrix from the yaw and finishes through the virtual scaleControlAxesBackToInput.
// A definition whose smooth-aim byte is clear snaps both targets.
//
// THE HULL-yaw arm compares the hull yaw WITH the range target (not the yaw target), where its twin above
// compares the range with the range target.  The compare is written that way on purpose.
//
//@WRITTEN 0x00430604 Tank::updateDetailAndOrientation
void Tank::updateDetailAndOrientation()
{
   headingRequested = 0;

   // A flag: the shape needs its detail level committed afterwards.  Set
   // for a locally simulated object or one whose WeaponArray has a fire request pending; cleared
   // below once both targets have been reached.
   bool detailDirty = isLocallyOwned()
                      || ( weaponArray != 0 && weaponArray->fireRequestMask != 0 );

   // Only a locally simulated object steers its aim; the server's own objects are
   // always eased, a client's only when bit 4 and the gate byte are clear.
   if( isLocallyOwned() )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager
          || ( !testVehicleStateFlag( 0x10 )
               && inDemoPlayback == 0 ) )
      {
         if( vehicleDefinition->isArtillery != 0 )
         {
            const float rate = 1.0f / snapshotTimeSlice.lastElapsed;
            const float limit = static_cast< TankDefinition * >( vehicleDefinition )->rotLimit;
            headingRequested = 1;

            // The range pair.
            const float rangeStep = ( lookPitchStep - aimAngles.x ) * rate;
            if( rangeStep > limit )
               aimAngles.x = snapshotTimeSlice.lastElapsed * limit + aimAngles.x;
            else if( -limit > rangeStep )
               aimAngles.x = -snapshotTimeSlice.lastElapsed * limit + aimAngles.x;
            else if( aimAngles.x == lookPitchStep )
            {
               headingRequested = 0;
               detailDirty = false;
            }
            else
               aimAngles.x = lookPitchStep;

            // The range value is clamped to +-aimLimits.x.
            aimAngles.x = clampToRange( aimAngles.x, aimLimits.x );

            // The hull yaw.
            const float yawStep = ( requestedHeading - hullHeading ) * rate;
            if( yawStep > limit )
               hullHeading = snapshotTimeSlice.lastElapsed * limit + hullHeading;
            else if( -limit > yawStep )
               hullHeading = -snapshotTimeSlice.lastElapsed * limit + hullHeading;
            else if( hullHeading == lookPitchStep )
            {
               headingRequested = 0;
               detailDirty = false;
            }
            else
               hullHeading = requestedHeading;
         }
         else
         {
            hullHeading = requestedHeading;
            aimAngles.x = lookPitchStep;
         }
      }
   }

   // The hull yaw as an EulerF( 0, 0, yaw ) built with integer moves, then its matrix
   // into the head node's rotation (EulerF::makeMatrix).
   EulerF hullYaw( 0, 0, hullHeading );
   hullYaw.makeMatrix( headTransform );

   if( detailDirty )
   {
      esShapeInstance->clearThreadOptimizations();
      esShapeInstance->commitDetailLevelAndUpdate();
   }

   scaleControlAxesBackToInput();
}

//---------------------------------------------------------------------------------------------
// Tank::processEvent -- Herc::processEvent's twin, with its own handlers for
// the 0x401, 0x405 and 0x40b arms and the Tank's tick shim.  A removed or deleted object answers false.  The case labels are one Borland
// switch: a compare tree above 0x414 (0x415, 0x433, 0x44a, 0x44b) and a jump table for 0x401..0x40b,
// six of whose entries are the default.  The bodies sit in this source order.
//   0x433 area damage, 0x401 movement state, 0x40b control axis, 0x405 warp, 0x44b area effect       return the callee's answer
//   0x44a  a ghost relays a WeaponArrayMountEvent to the server and answers true; a server tags the mask (0x80) and returns the WeaponArray's answer
//   0x40a  the tick; 0x403 gated on the dispatch flag; 0x414 HUD attach; 0x415 HUD detach                         break to the shared `return true`
//   anything else                                                                                      Vehicle::processEvent's answer
//@WRITTEN 0x0043089c Tank::processEvent
bool Tank::processEvent( const SimEvent *event )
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
         return handleAxisInputEvent( (const SimActionEvent *) event );

      case SS_EV_WARP_TRANSFORM:
         return warpMovementToEventTransform( (const SimObjectTransformEvent *) event );

      case SS_EV_AREA_EFFECT:
         return triggerAreaEffect( (const VehicleCollisionEvent *) event );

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
            hud->addHudElement( 0x0c );
            hud->addHudElement( 0x0f );
            hud->addHudElement( 0x0e );
            hud->addHudElement( 0x0d );
            if( gCampaignRoster.saveGameLoaded )
               hud->addHudElement( 0x10 );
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

//---------------------------------------------------------------------------------------------
// Tank::spawnIntoWorld -- the Tank's override of the Vehicle spawn (initSpawnedVehicle),
// reached by loadShape's last call.  Sets the movement type word, runs the Vehicle spawn, gives an AI controller its
// owner and profile (the controller's engage byte takes the same ordinary/restricted flag), re-runs the
// cockpit-node virtual,
// zeroes the movement state, starts the two control-axis transitions, builds the collision and physics (initSpawnPhysics) and
// stamps the clock.  Then the sides differ:
//   server  places the tank at its drop point (unless it has none), replicates the spawn state and runs the
//   two spawn scripts;
//   client  when it owns the vehicle: points the orbit camera at it and restores its HUD preferences (loadHudPrefs).
// and, on a client only, the tread threads are built and the engine loop starts.  Last, initStateDone = 1.
// `ordinary` is a bool made by one negated ||, and
// the engage byte is set through SSAiTaskOwner::setEngage.
//@WRITTEN 0x00430c10 Tank::spawnIntoWorld
void Tank::spawnIntoWorld()
{
   type = 0x230200;

   Vehicle::spawnIntoWorld();

   if( taskController )
   {
      VehicleDefinition *def = vehicleDefinition;
      bool ordinary = !( def->restricted || definitionId == 0x1f || definitionId == 0x20 );
      taskController->initTaskOwnerAndTarget( this, ordinary, def->collisionRadius );
      taskController->setEngage( ordinary );
   }

   initializeCockpitNodes();

   throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
   throttleCommandRate = steerCommandRate = 0.0f;

   if( controlAxes[ 1 ] )
      controlAxes[ 1 ]->start( 0.0f, 0.25f );
   if( controlAxes[ 0 ] )
      controlAxes[ 0 ]->start( 0.0f, 0.25f );

   spareFloat = 0;
   forwardSpeed = 0;

   initSpawnPhysics();

   snapshotTimeSlice.lastSlice = manager->getCurrentTime();

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      if( dropPointIndex != NoDropPoint )
         chooseDropPointTransform();

      replicateSpawnState();

      callVehicleScript( this, 2, &scriptOnAdd, idString );
      callVehicleScript( this, 2, &scriptOnEnabled, idString );
   }
   else if( isLocallyOwned() )
   {
      SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
      if( orbit )
         orbit->setTarget( this );
      loadHudPrefs();
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
   {
      createAnimationThreads();
      startLoopingSound();
   }

   initStateDone = 1;
}

//=================================================================================================
// Tank::startLoopingSound.
//
// It takes one argument and returns nothing.  Called from exactly one place, the top of
// Tank::updateLoopingSoundPosition above.
//
// Four vetoes before anything happens, and they are not one condition:
//    1. the loop is already running
//    2. a separate gate, nothing else here reads it
//    3. the definition has no looping sound (sound id -1)
//    4. the Sfx subsystem is absent
// Veto 3: the sentinel is -1, so a sound id of ZERO is a real sound.  Reading
// it as `if (!id)` would silence every vehicle whose sound is id 0 and nothing would report it.
//
// The velocity is a zeroed local, not the vehicle's velocity: three zero values
// are written into a local and its address is passed.  The vehicle's live velocity
// is what Tank::updateLoopingSoundPosition forwards every tick
// afterwards; the sound simply starts stationary.  Substituting the vehicle's velocity here is the tidier story
// and it is wrong.
//
// And the sound id is loaded twice: once to test, and again, with the
// datablock pointer, to pass it.  Reproduced as two reads: a call sits between
// them, so hoisting is a behaviour change, not a tidy.
//=================================================================================================
//@WRITTEN 0x00430dd0 Tank::startLoopingSound
void Tank::startLoopingSound()
{
   soundStopped = StartSetsStopped;
   if( !soundRunning && !previewMode && static_cast< TankDefinition * >( vehicleDefinition )->soundId != SoundIdNone )
   {
      Sfx::Manager *sfx = tlsFindSfx( getManager() );
      if( sfx )
      {
         // The zero velocity is a temporary built in the frame (integer zeros) and passed by its address;
         // the id is re-read.
         SFX_HANDLE handle = sfx->playAt( static_cast< TankDefinition * >( vehicleDefinition )->soundId, transform,
                                          Point3F( 0, 0, 0 ) );
         if( sfx->selectHandle( handle ) )
         {
            soundHandle  = handle;
            soundRunning = StartSetsRunning;
         }
      }
   }
}

// Preserve the stopped latch even when no sound is active.
//@WRITTEN 0x00430e68 Tank::stopLoopingSound
void Tank::stopLoopingSound()
{
   soundStopped = 1;
   if( soundRunning ) {
      soundRunning = 0;
      if( soundHandle ) {
         Sfx::Manager *sound = Sfx::Manager::find( manager );
         if( sound ) {
            sound->selectHandle( soundHandle );
            sound->stop();
            sound->release();
         }
         soundHandle = 0;
      }
   }
}

// The Tank's own members are read in place (`this->soundRunning`, a byte compare of the member): a named
// local copy of a state byte makes bcc32 load it into a register and `test` it, which the original bodies do not.

//=================================================================================================
// Tank::updateLoopingSoundPosition
//
// Return type void: the one call site discards it, and ssTankLoco.h declares it void.
//=================================================================================================
//@WRITTEN 0x00430ec8 Tank::updateLoopingSoundPosition
void Tank::updateLoopingSoundPosition( const TMat3F *xform, const Vector3F *velocity )
{
   if( !soundRunning && !soundStopped )
      startLoopingSound();
   if( soundRunning && soundHandle )
   {
      Sfx::Manager *sfx = tlsFindSfx( getManager() );
      if( sfx )
      {
         if( !sfx->selectHandle( soundHandle ) )
            stopLoopingSound();
         else
            sfx->setTransform( *xform, *velocity );
      }
   }
}

//---------------------------------------------------------------------------------------------
// Tank::setReactorLatch -- the Tank's override (setVehicleActiveAndSound).
// The Vehicle's latch body first, then, when this object has a manager and
// it is not the server's, the engine loop starts for a set flag and stops for a
// clear one.  Vehicle::unpackUpdate dispatches it for a ghost tank.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00430f40 Tank::setReactorLatch
void Tank::setReactorLatch( bool on )
{
   Vehicle::setReactorLatch( on );
   if( manager != 0
       && manager != SimGame::get()->getManager( SimGame::SERVER ) )
   {
      if( on )
         startLoopingSound();
      else
         stopLoopingSound();
   }
}

//---------------------------------------------------------------------------------------------
// Tank::onAdd -- Herc::onAdd's twin.  Vehicle::onAdd
// (qualified: the Parent:: call is direct); on a client (the object's manager is not the server's) with no
// image yet, a new VehicleRenderImage with an identity transform -- the
// constructor skipped when `new` answers null and the null stored anyway; then, when the definition key
// is positive (signed), the object's own shape-loading virtual with the key (Herc's is loadHercShape).
//@WRITTEN 0x00430f88 Tank::onAdd
bool Tank::onAdd()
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

   if( definitionId > 0 )
      loadShape( definitionId );
   return true;
}

//---------------------------------------------------------------------------------------------
// Tank::onDeleteNotify: Vehicle::onDeleteNotify and nothing else.  Flyer's
// override clears a notified-ref list first; the Tank's adds no behaviour of its own.
//@WRITTEN 0x00431058 Tank::onDeleteNotify
void Tank::onDeleteNotify( SimObject *object )
{
   Vehicle::onDeleteNotify( object );
}

//---------------------------------------------------------------------------------------------
// Tank::onRemove: Vehicle::onRemove first, then the engine loop stops.  Flyer's
// override stops the sound first; Herc's marks itself for deletion instead.
//@WRITTEN 0x00431060 Tank::onRemove
void Tank::onRemove()
{
   Vehicle::onRemove();
   stopLoopingSound();
}

// Tank::inspectRead -- Herc::inspectRead's twin.  The four payloads in tag
// order (name, id, position, heading), the Vehicle's inspectRead after them, then the object puts itself where the
// editor says: a SimObjectTransformEvent carrying a TMat3F built from the read heading and position, handed to its
// own processEvent.  The id is read and dropped.
//@WRITTEN 0x00431074 Tank::inspectRead
void Tank::inspectRead( Inspect *inspector )
{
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

   Vehicle::inspectRead( inspector );

   TMat3F mat( rot, pos );
   SimObjectTransformEvent event( mat );
   processEvent( &event );
}

//---------------------------------------------------------------------------------------------
// Tank::inspectWrite -- Herc::inspectWrite's twin.
// The object's name (an IString, empty when null), its id, the position, the heading computed from the transform,
// and then the Vehicle's own inspectWrite LAST.
//@WRITTEN 0x004311f0 Tank::inspectWrite
void Tank::inspectWrite( Inspect *inspector )
{
   inspector->write( IDITG_HERC_NAME, (Inspect::IString) getName() );
   inspector->write( IDITG_HERC_ID, (Int32) getId() );
   inspector->write( IDITG_HERC_POSITION, publishedTransform.p );
   inspector->write( IDITG_HERC_ROTATION, computeHeadingFromVector( &publishedTransform ) );
   Vehicle::inspectWrite( inspector );
}

//---------------------------------------------------------------------------------------------
// Tank::handleAxisInputEvent -- processEvent's control-axis arm: a SimActionEvent (action, device, sample).
// Herc's twin (Vehicle::handleVehicleControlAxisEvent, ssOnAddInit.cpp) and Flyer's open with the same guards;
// the Tank's arms differ: no crouch, and two actions latch the look-X / yaw axes' current value for the
// steering hold.
// The jump table is inside the body; the case bodies sit in this source order.
//@WRITTEN 0x004312d0 Tank::handleAxisInputEvent
bool Tank::handleAxisInputEvent( const SimActionEvent *ev )
{
   if( destructionState == 2 && ev->action == SS_ACT_999 )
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
      case IDACTION_YAW:
      {
         float v = ev->fValue;
         if( reactorState.rechargeEnabled )
         {
            if( ssPrefBackturnReversed )
               if( !( controlAxes[ 1 ]->current >= 0.0f ) )
                  v = -v;
            controlAxes[ 0 ]->applyClampedAxisValue( ev->device, v );
         }
         else
            controlAxes[ 0 ]->resetTimedTransition();
         break;
      }

      case IDACTION_MOVE_Y:
      case IDACTION_SPEED:
         if( reactorState.rechargeEnabled )
            controlAxes[ 1 ]->applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_STOP:
         if( reactorState.rechargeEnabled )
         {
            controlAxes[ 1 ]->resetTimedTransition();
            controlAxes[ 0 ]->resetTimedTransition();
         }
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

      case IDACTION_REVERSE_THROTTLE:
         throttleScale = -1.0f * throttleScale;
         break;

      case IDACTION_CENTER_TURRET:
         steerHeld = 0;
         steerLatch = 1;
         lookXHold = controlAxes[ 2 ]->current;
         break;

      case IDACTION_CENTER_BODY:
      {
         steerLatch = 0;
         steerHeld = 1;
         steerHold = controlAxes[ 0 ]->current;
         const float heading = computeHeadingFromVector( &publishedTransform );
         desiredHeading = hullHeading + heading;
         if( desiredHeading > M_PI )
            desiredHeading -= SS_TWO_PI_F;
         else if( desiredHeading < -M_PI )
            desiredHeading += SS_TWO_PI_F;
         break;
      }

      default:
         return handleInGameCommand( ev );
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The 0x401 arm.  Event sub-type 1 re-applies the object's own transform and answers true; any
// other sub-type answers whatever updateArtilleryState answers.
//@WRITTEN 0x004316a4 Tank::dispatchByMovementState
bool Tank::dispatchByMovementState( SSVehicleTickEvent *ev )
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

//@WRITTEN 0x004316bc Tank::buildQueryRenderImage
bool Tank::buildQueryRenderImage(SimRenderQueryImage *query)
{
   query->count = 0;
   if (!clientRenderImage->resourceManager)
      clientRenderImage->resourceManager = SimResource::get(manager);
   switch (destructionState) {
   case 1:
      return false;
   case 0: {
      publishAsEvent = 1;
      selectAimTimeSlice();
      publishAsEvent = 0;
      if (!vehicleDefinition->restricted)
         updateViewpointNear(query->renderContext);
      esShapeInstance->animateRoot();
      esShapeInstance->commitDetailLevelAndUpdate();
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

//@WRITTEN 0x00431a00 Tank::processQuery
bool Tank::processQuery( SimQuery *query )
{
   if( isRemoved() )
      return false;
   switch( query->type )
   {
      case SimRenderQueryImageType: return buildQueryRenderImage( (SimRenderQueryImage *) query );
      case SimObjectTransformQueryType: return queryLight( query );
      case SS_QUERY_MOUNT_NODE: return queryMountNode( query );
      case SimCameraQueryType: return queryCamera( (SimCameraQuery *) query );
      case SS_QUERY_WEAPON_ARRAY:
         setMaskBits( NetMaskMountState );
         return weaponArray->processQuery( query );
      case SimImageTransformQueryType:
         SimObjectTransformQuery *transformQuery;
         transformQuery = (SimObjectTransformQuery *) query;
         transformQuery->tmat = getTransform();
         break;
      default: return Vehicle::processQuery( query );
   }
   return true;
}

//@WRITTEN 0x00431abc Tank::queryCamera
bool Tank::queryCamera( SimCameraQuery *query )
{
   if( !hudAttached ) return false;
   selectAimTimeSlice();
   updateEyeTransform();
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

// Flyer's loadControlActionMap (flyerControl.cpp) in the tank's
// module -- the Herc.sae action map, pushed on the action handler unless the demo playback byte is up.
//@WRITTEN 0x00431b98 Tank::loadControlActionMap
void Tank::loadControlActionMap()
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

//@WRITTEN 0x00431c88 Tank::queryLight
bool Tank::queryLight( SimQuery *query )
{
   selectAimTimeSlice();
   return Vehicle::processQuery( query );
}

//---------------------------------------------------------------------------------------------
// Tank::scaleControlAxesBackToInput: the control axes' Point3F is copied to the input Point3F.
//@WRITTEN 0x00431ca4 Tank::scaleControlAxesBackToInput
void Tank::scaleControlAxesBackToInput()
{
   weaponAimAngles = aimAngles;
}

//---------------------------------------------------------------------------------------------
// Tank::scaleAndClampControlAxes.  The axes' x is kept as a dword; the target heading is the running
// heading plus the axes' z, wrapped into (-pi, pi] by repeated subtraction / addition of 2 pi (float)
// against the double pi and -pi; the "have axes" byte is set.
//@WRITTEN 0x00431ccc Tank::scaleAndClampControlAxes
void Tank::scaleAndClampControlAxes( const Point3F *axes )
{
   lookPitchStep = axes->x;
   requestedHeading = hullHeading + axes->z;
   while( requestedHeading > M_PI )
      requestedHeading -= 2.0f * (float) M_PI;
   while( requestedHeading < -M_PI )
      requestedHeading += 2.0f * (float) M_PI;
   headingRequested = 1;
}
