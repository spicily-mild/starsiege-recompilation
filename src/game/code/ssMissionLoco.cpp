//
// ssMissionLoco.cpp -- the mission-status and locomotion cluster, transcribed from Starsiege.exe.
//
// Each body keeps the original's order, store order included.
//

#include <ssControlAxisQueries.h>    // the header statics lead the module, in the original order
#include <ssAngles.h>
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ts_shapeInst.h>

#include <simGame.h>
#include <herc.h>
#include <ssCampaignSquadState.h>
#include <ssLocoTerrain.h>
#include <simTerrain.h>
#include <ssAiManeuver.h>
#include <ssLocoState.h>

// The vehicle's own members, reached through the typed classes.
static inline Herc *asHerc( Vehicle *v ) { return static_cast< Herc * >( v ); }
static inline const HercDefinition *hercDefinitionOf( Vehicle *v ) { return static_cast< const HercDefinition * >( v->vehicleDefinition ); }

// The three controllers below are the Herc's: their original signature is the Vehicle base, so the receiver is narrowed once.
static inline Herc *hercOf( Vehicle *vehicle ) { return static_cast<Herc *>( vehicle ); }

class Vehicle;
float computeHeadingFromVector( const RMat3F *transform );


// updateTrackedHeading's immediate (inc/ssAimTracking.h's SSAimTrackingConst, whose const floats would put header data at the start of
// the unit's _DATA).
enum { kPhaseResetAt = 300 };


// gSsScopeFrame is the counter Vehicle::buildScopeAndCameraInfo increments once
// per container scoping pass, compared against a per-object stamp: `scopeFrameStamp ==
// gSsScopeFrame` reads "this vehicle was visited by the current pass", i.e. it is near enough the
// camera to be scoped. It is defined elsewhere; a private copy here was never incremented.


// One vehicle's locomotion for one tick; the caller gates it on the vehicle not being destroyed
// and a second gate byte being clear. Nothing in the body touches an
// animation. Sections: A, a conditional head (a client runs one of two ghost updates; a server
// runs three state gates and an AI-visibility test whose only output is `usePlacement`);
// B, aiming state or a two-float reset; C, the server/client split, both halves ending in the
// dead-band clamp and the movement-mode dispatch (the inlines Herc::zeroYawVelocityDeadBand and
// Herc::invokeMovementMode); D, testImage and a server-only state replication. B, C and D are
// unconditional.

//@ 0x0049dc80
void Herc::maybeUpdateLocomotionAnimation()
{
   bool usePlacement = false;

   // Section A.
   if( isGhost() )
   {
      // Client: one byte chooses between the two updates.
      if( trackedUpdatePending != 0 )
         updateTrackedHeading();
      else
         interpolateGhostVelocity();
   }
   else if( ssMissionStartFlag != 0
            && gSSEditEventState == 0
            && destructionState == 0 )
   {
      // Stable build: a vehicle loaded client-side on a server has no task controller (the field holds a small
      // value, not a pointer); leave the tick (memstar ExeFixes.cpp:1855, vehicleSpawnCrash1: cmp edx,0xFFFF; jle exit).
      if( (UInt32) taskController <= 0xFFFF )
         return;

#line 71
      // The AI visibility test: nobody is looking, so do not run the expensive locomotion.
      if( taskController->stateBlock.state == ManeuverFormation
          && scopeFrameStamp != gSsScopeFrame
          && ( ( taskController->targetBlock.target->getType() & SimVehicleObjectType ) == 0
               || taskController->targetBlock.target->scopeFrameStamp != gSsScopeFrame ) )
         usePlacement = true;
      else
         taskController->setTaskTargetAndStamp( &contactNormal, 0 );
   }

   // Section B: two different calls, not one. The else arm stores steerCommand then
   // throttleCommand, one value written to two places (a right-to-left assignment chain).
   if( !usePlacement && destructionState == 0 )
   {
      updateSteeringLocomotion();
      updateThrottleLocomotion();
   }
   else
   {
      throttleCommand = steerCommand = 0.0f;
   }

   // Section C, the server/client split: original world 1 is the server, so equal is the server arm.
   if( ( SimGame::get()->getManager( SimGame::SERVER ) == getManager() ) )
   {
      if( usePlacement )
      {
         // The cheap path: snap onto the terrain and remember that this tick did so; the dead
         // band and the movement-mode dispatch are skipped entirely.
         placeObjectOnTerrainWithHeading();
         lastTickCheapPlaced = 1;
      }
      else
      {
         // Coming back from the cheap path: the second condition is the same task state the
         // head tested, re-read, not cached.
         if( lastTickCheapPlaced != 0
             && taskController->stateBlock.state == ManeuverFormation )
            alignToTerrainHeading();

         // Cleared unconditionally, including when the test above failed.
         lastTickCheapPlaced = 0;

         zeroYawVelocityDeadBand();
         invokeMovementMode();
         computeDropPlacementTimed();
      }
   }
   else
   {
      // The client arm: the same dead band and dispatch, no terrain placement and no drop placement.
      advanceMovementForElapsedTime();
      zeroYawVelocityDeadBand();
      invokeMovementMode();
   }

   // Section D, reached from every arm above, including the cheap path. The manager identity is
   // asked a second time rather than reusing the first answer, as the original does.
   locoTestImage();

   // The result is discarded: the original's caller does not read it either.
   if( ( SimGame::get()->getManager( SimGame::SERVER ) == getManager() ) )
      replicateSpawnStateAndMark();
}



extern Random ssAreaRandom;


// The centre of one mounted item, in world space or in the vehicle's object space. The flag
// parameter is read as a byte, so only its low byte is significant.
//
// Exits: the shape record not ready leaves centreOut untouched (ssDeathPredicate.cpp passes a bare
// stack array and then subtracts it, so on that path the caller reads its own uninitialised
// memory; reproduced as is); no object at the mount, and an ObjectInstance of neither kind, write
// {0,0,0}; the simple mount gives the transform's own position; the box centre comes in object
// and world space.
//
// The two dynamic_cast targets are TS::ShapeInstance::ShapeObjectInstance (tried first) and
// TS::ShapeInstance::PluginObjectInstance, from the type descriptors; both classes exist in
// Ts/inc/ts_shape.h and ts_shapeInst.h, which is why the branch uses their member names.

// TS::ObjectInstance's virtual at slot 0x38 is `getBox( ShapeInstance*, Box3F& )`, the fifteenth
// virtual; it is called with the box passed as &sixFloats.


// Vehicle::placeObjectOnTerrainWithHeading and ssMlInvokeMovementMode are defined in
// another unit beside the helpers they share.

// The Herc copy of the Tank routine ssTkSelectTurnRateBandForAngle (ssDropPlacement.cpp), with
// three substitutions: the angle member, the direction pair, and the narrow band (18 degrees
// against the Tank's 25). Returns the answer on the x87 stack. Every comparison is written with
// the operator whose Borland lowering is the original's branch (`>` where it skips on less-or-equal,
// `!( >= )` where it skips on greater-or-equal).
// The three band edges, as float literals promoted to double for cos(): the original pushes the
// promoted constant as two immediates.
#define SS_LT_NARROW_ANGLE   SS_DEGREES( 18.0 )
#define SS_LT_MID_ANGLE      SS_DEGREES( 35.0 )
#define SS_LT_WIDE_ANGLE     0.69813168f

// The larger of two floats by reference, taking the second when the first is not greater (so a NaN first argument picks it).
static inline const float &largerOf( const float &a, const float &b )
{
   return a > b ? a : b;
}

// Client only: the ghost/prediction tick, run on the arm the caller takes when the vehicle's
// manager is not the server's. Three steps: run one movement step through SimMovement and
// publish the resulting transform (a posted 0x401 event or setTransformChecked); derive the
// forward speed from the live transform and the linear velocity and seed three members with it;
// advance the ghost interpolation of the two aim angles, each towards its replicated target with
// an arrival clamp. The entry test is a ceiling, not a floor: it returns when the timer has run
// more than 2.0 seconds, so a long stall produces no movement rather than one enormous step.

//@WRITTEN 0x0049defc Herc::advanceMovementForElapsedTime
void Herc::advanceMovementForElapsedTime()
{
   Point3F angVel;
   TMat3F stepped;
   Point3F row1;

   // The compare is made on the extended-precision value Timer::getElapsed leaves in ST0; a
   // float local, or the float-returning ssTickTimerGetElapsed adapter, rounds it first.
   if( updateAgeTimer.getElapsed() > 2.0f )
      return;

   // The time slice's first float is pushed rather than passed in a register.
   setTimeSlice( snapshotTimeSlice.lastElapsed );

   // The angular velocity is replaced by ( 0, 0, yawRate ) unless either gate byte is set. The
   // z component is read into a scratch first, then x and y are zeroed, then the scratch is
   // copied into z.
   if( aimGate == 0 && inDemoPlayback == 0 )
   {
      const float yawRate = yawVelocity;

      angVel.x = 0.0f;
      angVel.y = 0.0f;
      angVel.z = yawRate;

      setAngulerVelocity( angVel );
   }

   // One movement step; the out parameter is a TMat3F.
   updateMovement( &stepped );

   // Publishing the result takes one of two routes on one byte. The 0x401 event is a
   // SimMessageEvent; the allocation skips construction on null but still writes its message.
   if( mountRenderUpdateActive != 0 )
   {
      SimMessageEvent::post( this, 1 );

      // The stepped matrix, not the object's own.
      publishedTransform = stepped;
   }
   else
   {
      // The matrix goes by value (52 bytes) and the callee cleans the stack; the tree's
      // declaration takes a pointer and that remodelling is reused here.
      setPosition( stepped, true );

      // The source here is the object's own transform, not the stepped matrix: setPosition has
      // installed it by now, so the two are the same value by a different route.
      publishedTransform = getTransform();
   }

   // The forward speed: row 1 of the live transform (the forward axis) dotted with the linear
   // velocity; the arguments are ( row1, linearVelocity ).
   {
      transform.getRow( 1, &row1 );

      forwardSpeed =
         m_dot( row1, lVelocity );
   }

   desiredSpeed = forwardSpeed;
   targetSpeed = desiredSpeed;

   // The second early return, in source terms:
   //     if( ( flags5d8 & 1 ) && !( ( flags5d8 & 0x10 ) || gate2fd ) ) return;
   // Bit 0 is "locally simulated", so such a vehicle skips the ghost interpolation below unless
   // one of the two overrides is set: it has no ghost to interpolate. Both flag tests are
   // BitSet32::test; the override is a bool materialised from an `||`.
   if( vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
   {
      const bool override =
         vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN )
         || inDemoPlayback != 0;

      if( !override )
         return;
   }

   // The ghost interpolation of the two aim angles, twice over, identically: step the live angle
   // along its rate, and when it reaches or passes the replicated value, snap and stop.
   //
   // The arrival test is a two-arm `||` and the second arm is not the mirror of the first
   // (rate > 0 && angle >= target; rate < 0 && angle <= target). A rate of exactly 0.0f takes
   // neither arm and the angle is left alone; "clamp whenever it overshoots" would be wrong. A
   // NaN rate leaves both angles untouched.
   {

      // The yaw angle.
      aimAngles.x = snapshotTimeSlice.lastElapsed
                                 * trackedAimRate.x
                                 + aimAngles.x;

      if( ( trackedAimRate.x > 0.0f
            && aimAngles.x >= trackedAimTarget.x )
          || ( trackedAimRate.x < 0.0f
               && aimAngles.x <= trackedAimTarget.x ) )
      {
         // A dword copy and a zero store, in that order.
         aimAngles.x      = trackedAimTarget.x;
         trackedAimRate.x = 0.0f;
      }
      {
         const float v = aimAngles.x;
         const float lim = aimLimits.x;
      }

      // The pitch angle: the same block, same order, other three fields.
      aimAngles.z = snapshotTimeSlice.lastElapsed
                                   * trackedAimRate.y
                                   + aimAngles.z;

      if( ( trackedAimRate.y > 0.0f
            && aimAngles.z >= trackedAimTarget.y )
          || ( trackedAimRate.y < 0.0f
               && aimAngles.z <= trackedAimTarget.y ) )  // e18e
      {
         aimAngles.z      = trackedAimTarget.y;
         trackedAimRate.y  = 0.0f;
      }
      {
         const float v = aimAngles.z;
         const float lim = aimLimits.z;
      }
   }
}

//@WRITTEN 0x0049e1c0 Vehicle::selectTurnRateBandForAngle
float Vehicle::selectTurnRateBandForAngle()
{
   const float cosAngle = asHerc( this )->contactNormal.z;
   coefficient.friction = 2.0f;
   float band = 1.0f;
   Point2F normalXY;
   float alignment;                                                  // the dot product and then the loss
   float zero;                                                       // compared against by address
   Point3F fwd;
   Point3F want;

   // A cosAngle at or above the narrow cosine skips the whole ladder.
   if( cos( SS_LT_NARROW_ANGLE ) > cosAngle )
   {
      if( !( cos( SS_LT_MID_ANGLE ) >= cosAngle ) )
      {
         // ( ( cosAngle - cos(35) ) / ( cos(18) - cos(35) ) + 1.0 ) * 0.5; cos(35) is called twice.
         band = (float) ( ( ( cosAngle - cos( SS_LT_MID_ANGLE ) ) /
                            ( cos( SS_LT_NARROW_ANGLE ) - cos( SS_LT_MID_ANGLE ) ) + 1.0f ) * 0.5f );
      }
      // The ghost bit (state flags bit 0).
      else if( testGhostBit( 1 ) )
      {
         band = 0.3f;
      }
      else if( !( cos( SS_LT_WIDE_ANGLE ) >= cosAngle ) )
      {
         // The 0.5 is on the numerator here, not on the quotient as in the first ramp.
         band = (float) ( ( ( cosAngle - cos( SS_LT_WIDE_ANGLE ) ) * 0.5f ) /
                          ( cos( SS_LT_MID_ANGLE ) - cos( SS_LT_WIDE_ANGLE ) ) );
      }
      else
      {
         coefficient.friction = 0.0f;
         band = 0.0f;
      }
   }

   // lVelocity with z overwritten by 0, then the fast normalise (Point3F::normalizef).
   const Point3F *velocity = &lVelocity;
   fwd.x = velocity->x;
   fwd.y = velocity->y;
   fwd.z = velocity->z;
   fwd.z = 0.0f;
   fwd.normalizef();

   // The desired direction: two dwords read, z written zero with no load; the normal's z is the
   // cosine read at the top, not part of this vector.
   normalXY.x = asHerc( this )->contactNormal.x;
   normalXY.y = asHerc( this )->contactNormal.y;
   want.x = normalXY.x;
   want.y = normalXY.y;
   want.z = 0.0f;
   want.normalizef();

   // A two-component dot, clamped at zero from below only (a NaN dot also takes 0).
   alignment = fwd.x * want.x + fwd.y * want.y;
   zero = 0.0f;
   alignment = 1.0f - largerOf( alignment, zero );

   // base - base * loss * ( 1 - band ), the base being the desired speed.
   return desiredSpeed
        - desiredSpeed * alignment * ( 1.0f - band );
}


//@WRITTEN 0x0049e3e0 Herc::computeDropPlacementTimed
void Herc::computeDropPlacementTimed()
{
   // Two gates in opposite directions: the steering block runs only when the terrain-contact
   // stamp is recent (under 0.2s) and the hard-landing stamp is stale (over 0.5s).
   float now = getManager()->getCurrentTime();
   if( now - contactTime < 0.2f && now - lastHardLandingTime > 0.5f )
   {
      // How far the forward speed is from what the turn-rate band asks for, per slice.
      float accel = ( selectTurnRateBandForAngle() - forwardSpeed )
                    / snapshotTimeSlice.lastElapsed;

      Point3F dv;
      Point3F body;
      body.x = 0.0f;
      body.y = accel;
      body.z = 0.0f;
      m_mul( body, RMat3F( transform ), &dv );
      float dt = snapshotTimeSlice.lastElapsed;
      dv.x = dt * dv.x;
      dv.y = dt * dv.y;
      dv.z = dt * dv.z;

      Point3F desired;
      Point3F want( 0.0f, desiredSpeed, 0.0f );
      m_mul( want, RMat3F( transform ), &desired );

      Point3F dDesired = desired;
      dDesired -= lastDesiredVelocity;
      lastDesiredVelocity = desired;

      if( m_dot( dDesired, dv ) > 0.0f )
      {
         dv.x = dDesired.x + dv.x;
         dv.y = dDesired.y + dv.y;
         dv.z = dDesired.z + dv.z;
      }

      float len = dv.lenf();
      Point3F tmp;
      m_cross( dv, contactNormal, &tmp );
      m_cross( tmp, contactNormal, &dv );
      dv.normalizef();
      dv *= len;

      lVelocity.x -= dv.x;
      lVelocity.y -= dv.y;
      lVelocity.z -= dv.z;
   }

   setTimeSlice( snapshotTimeSlice.lastElapsed );
   setAngulerVelocity( Vector3F( 0.0f, 0.0f, yawVelocity ) );

   TMat3F moved;
   updateMovement( &moved );

   if( stepPosition( moved, 0.1f, 5.0f ) )
      altVelocity.lastProgressTime = getManager()->getCurrentTime();
   else if( setPosition( moved ) )
      altVelocity.lastProgressTime = getManager()->getCurrentTime();
   else if( getManager()->getCurrentTime() - altVelocity.lastProgressTime > 2.0f )
   {
      esDamageRecord.resetWeaponChargeState( 0, -99999.9f );
      areaRunPartDestructionWalk( 0 );
   }

   publishedTransform = transform;
   TMat3F &xf = transform;

   Point3F row1;
   row1.x = xf.m[1][0];
   row1.y = xf.m[1][1];
   row1.z = xf.m[1][2];
   forwardSpeed = m_dot( row1, lVelocity );

   if( publishedTransform.p.x < -11000.0f || publishedTransform.p.x > 11000.0f ||
       publishedTransform.p.y < -11000.0f || publishedTransform.p.y > 11000.0f )
   {
      dropPointIndex = DropPointInGroup;
      chooseDropPointTransform();
   }
}

// The vehicle's ground-contact update for one tick, in order: bail out if there is no terrain;
// altitude above the terrain under (x,y); a downward ray for anything else under the vehicle,
// the altitude re-taken from whichever surface is higher; push the vehicle up out of anything it
// has sunk into; decide whether it is airborne and confirm that with a collision test one unit
// lower; drive the movement mode (leave mode 8, or enter it if the fall would last a second);
// finally look up the terrain material the vehicle stands on. It calls the real
// computeDropPlacement-like routine once.
//
// The altitude field is written on four different paths (terrain, the ray's surface, after being
// pushed up out of a surface, zeroed); collapsing them loses the distinction between "0.001
// above the thing I was inside" and "exactly on the ground".

// Magic constants of the ground-contact test. Each is a literal in the image's constant pool or an
// immediate, so each is a literal here (a named global would land in DATA, not in the pool).
#define SS_ML_NO_GROUND_Z        ( -1.0e30f )   // "nothing under us"
#define SS_ML_RAY_FLOOR_Z        ( -999.0f )    // far end of the downward ray
#define SS_ML_LIFT_EPSILON       0.001f         // how far above a surface a sunken vehicle is pushed
#define SS_ML_AIRBORNE_ALTITUDE  0.5f           // above this the vehicle may be airborne
#define SS_ML_PROBE_DROP         1.0f           // the confirming collision test is one unit lower; also the minimum fall time
#define SS_ML_FALL_TIME_NUMER    ( -2.0f )      // t^2 = -2 * altitude / gravity.z
#define SS_ML_ROOT_CONTAINER_ID  7              // SimRootContainerId
#define SS_ML_MASK_FLOOR_QUERY   0x2000         // the ray's SimContainerQuery::mask
#define SS_ML_COLLIDE_SELF_BIT   2              // SimMovement::collisionMask bit cleared around the image queries


// The absolute value the original uses is not fabsf: it is `( x > 0.0f ) ? x : -x`. For x ==
// 0.0f it yields negative zero, and a NaN yields -NaN; neither matters downstream, but fabsf()
// would not be the emitted branch. A macro, not an inline taking a float: every site re-loads the
// operand from its home on both arms; a by-value parameter was spilled to a frame slot.
#define lsAbsByBranch( x ) ( ( (x) > 0.0f ) ? (x) : -(x) )

// The yaw-rate curve, inlined three times in the original with the same instructions apart from
// the scratch slots, so one source expression written once. Each site reads the vehicle
// definition twice and uses the first read only for the divisor. The cap is part of the same
// expression, `if( r >= 1.7453293f ) r = 1.7453293f`; a NaN takes the `r` arm, not the constant.
inline float Herc::yawRateAtCurrentSpeed()
{
   // One expression kept on the FPU stack with no intermediate store, then stored once to the
   // scratch slot and compared from there against the cap.
   const float r = ( vehicleDefinition->steeringRateBase
                     + vehicleDefinition->steeringRateSlope
                       * ( lsAbsByBranch( forwardSpeed )
                           / vehicleDefinition->maxSpeed ) )
                   * subsystemRates.steeringRate;

   return ( r < SS_DEGREES( 100.0 ) ) ? r : SS_DEGREES( 100.0 );
}


//@ 0x0049e888
bool Herc::reapplyOwnTransform()
{
   return setPosition( publishedTransform, true );
}

//@WRITTEN 0x0049e8cc Herc::updateSteeringLocomotion
void Herc::updateSteeringLocomotion()
{

   // The previous yaw rate is latched, as a dword copy, before anything overwrites it.
   prevYawVelocity = yawVelocity;

   // The outer gate:
   //     if( ( locallySimulated && !aimGate && !gate2FD ) || taskIsDriving() ) { ... }
   //     else                                                                  { ghost }
   // and taskIsDriving is asked again, from scratch, right after: two separate reads of the task
   // controller, not a cached one. The first test is BitSet32::test stored to a bool, and the
   // task test is the inline SSAiTaskOwner::hasTask, null-checked here unlike the same test
   // inside the throttle controller.
   if( ( testGhostBit( 0x1 )
         && aimGate == 0
         && inDemoPlayback == 0 )
       || ( taskController != 0
            && taskController->hasTask() ) )
   {
      // The same question again, re-read; this time a false answer means local rather than ghost.
      if( taskController != 0
          && taskController->hasTask() )
      {
         // The AI arm. The steer value is the task's own, but only when the mission has started
         // and the edit-event byte is clear; otherwise zero. The one store is common to both
         // arms, which is why this is a conditional expression and not two stores.
         steerCommand =
            ( gSSEditEventStateCopy != 0
              || ssMissionStartFlag == 0 )
            ? 0.0f
            : taskController->steer;

         // The curve, then the steer value; the clamped rate is multiplied by the member.
         yawVelocity = yawRateAtCurrentSpeed()
                                     * steerCommand;

         return;
      }

      // The local arm.
      if( ownerClientId == 0x800 )
      {
         // Two zero stores through two different registers, in this order.
         steerCommand   = 0.0f;
         yawVelocity = 0.0f;
         return;
      }

      // controlAxes[ 0 ] holds a pointer to the axis, not the axis.
      const float axisNow =
         ssAxisSample( controlAxes[ 0 ] );

      // The original is a subtracting compare chain, not a jump table: the three destinations
      // are { 2, 4, 5 }, { 3, 8, 9 } and everything else (modes 0 and 1 wrap and land in the
      // default).
      switch( movementMode )
      {
         case MoveCrouch:
         case MoveFalling:
         case MoveLanded:
            steerCommand = 0.0f;
            break;

         case MoveStand:
         case MoveTurnSlow:
         case MoveTurnFast:
            // Bit 0x10 of the status flags suppresses the axis entirely.
            if( statusFlags.test( 0x10 ) )
               steerCommand = 0.0f;
            else
               steerCommand = axisNow;
            break;

         default:
            // The servo-difference arm: ( RightServos - LeftServos ) * 0.25f is added to the
            // axis, so a damaged leg steers the machine on its own.
            steerCommand =
               ( rightServos - leftServos )
               * 0.25f
               + axisNow;
            break;
      }

      // The rate, sided: a right turn is capped at +1 and scaled by the right servos, a left turn
      // capped at -1 and scaled by the left servos, and exactly zero produces exactly zero. The
      // sided scale reaches ST1 first and the curve multiplies into it, the reverse of the AI
      // arm's operand order.
      if( steerCommand > 0.0f )
      {
         yawVelocity = rightServos
                     * ( ( steerCommand < 1.0f ) ? steerCommand : 1.0f )
                     * yawRateAtCurrentSpeed();
      }
      else if( steerCommand < 0.0f )
      {
         yawVelocity = leftServos
                     * ( ( steerCommand > -1.0f ) ? steerCommand : -1.0f )
                     * yawRateAtCurrentSpeed();
      }
      else
      {
         yawVelocity = 0.0f;
      }

      // The same global movement scale the throttle controller applies.
      yawVelocity = controlInputScale
                                  * yawVelocity;
   }
   else
   {
      // The ghost arm: steerCommandRate is ( snapshot - live ) / dt, so this is the replication
      // of the steer value stepped forward one tick. The yaw rate is not derived at all: it is
      // copied, as a dword, from the Z component of the replicated angular velocity. The dead
      // band is a pair of doubles, 0.01 and -0.01.
      steerCommand = snapshotTimeSlice.lastElapsed
                                * steerCommandRate
                                + steerCommand;

      yawVelocity = aVelocity.z;

      if( yawVelocity
             < 0.01
          && yawVelocity
             > -0.01 )
         yawVelocity = 0.0f;
   }

   // The tail, reached by the local and ghost arms (the AI arm returned above): a yaw rate whose
   // magnitude is below the definition's minRotVel is thrown away, but only when the machine is
   // not moving forward at all, so it is legal to turn slowly while driving and not while
   // standing still. `desiredSpeed == 0.0f` is true for a NaN with this compiler, so an
   // unordered comparison falls through into the zero store.
   {

      if( yawVelocity > 0.0f )
      {
         if( yawVelocity < vehicleDefinition->minYawVelocity
             && desiredSpeed == 0.0f )
            yawVelocity = 0.0f;
      }
      else if( yawVelocity < 0.0f )
      {
         // The threshold is negated and put on the left of the compare, so the test is
         // `-minRotVel < yawRate`; the operand order decides which way the unordered case falls.
         if( -vehicleDefinition->minYawVelocity < yawVelocity
             && desiredSpeed == 0.0f )
            yawVelocity = 0.0f;
      }
   }
}

// The throttle controller. It reads the speed control axis into the throttle command and
// derives from it a target speed, an acceleration and the integrated forward speed. The first
// branch is the client/server split, inside this function: the client arm interpolates the
// command along its replicated rate, clamps, publishes and returns; everything else is the
// server.
//
// Four speed limits and one dead band come from the original scripts: minPosVel is a minimum
// magnitude, so the target is pushed away from zero to it (it looks like a maximum because the
// forward side picks the larger of the two and the reverse side the smaller); the reverse floor
// is negative, so `max` is the clamp; two throttle positions that would produce exactly minPosVel,
// inside which the target speed is zero; and the engine cap, computed from the engine sub-object
// and halved.
//
// The engine's acceleration rate is inlined four times in the original, identical except for the
// last multiply, whose rate field depends on the sign of the speed error and the sign of the
// throttle: accelerate (the first rate field) when the machine is pushed away from zero, brake
// (the second) when pushed towards it. The sites have no null check on the engine sub-object,
// though the speed-cap block earlier does; reproduced.


//@WRITTEN 0x0049ecf0 Herc::updateThrottleLocomotion
void Herc::updateThrottleLocomotion()
{

   bool crouchBit = false;
   bool taskIsApproach = false;

   // The client arm: the ghost interpolation of the throttle, with a saturating clamp. The clamp
   // is asymmetric in its constants on purpose: it tests against +-0.99f (a pool entry) and
   // stores +-1.0f (an immediate), so a value between 0.99 and 1.0 is left alone and one above
   // 0.99 snaps to exactly 1.0. isGhost is BitSet32::test returned as a bool.
   if( isGhost() )
   {
      throttleCommand = snapshotTimeSlice.lastElapsed
                                   * throttleCommandRate
                                   + throttleCommand;

      if( throttleCommand > 0.99f )
         throttleCommand = 1.0f;
      else if( throttleCommand < -0.99f )  // ed4e
         throttleCommand = -1.0f;

      throttle = throttleCommand;

      // Dead, and in the original: the evaluation of an assignment whose target is never used
      // again on this path, the same expression the local arm puts into a live variable.
      {
         bool statusBitSet =
            statusFlags.test( 0x10 );
      }
      return;
   }

   // The server arm. The controller only runs once more than half a second has passed since
   // the hard-landing stamp; otherwise the throttle is zeroed and the speed loop below still runs.
   if( getManager()->getCurrentTime()
       - lastHardLandingTime > 0.5f )
   {
      // Bit 0 of the state flags, then, only if it is clear, the AI task's kind. The second test
      // does not null-check the task controller, where the steering controller's identical test
      // does; reproduced.
      if( testGhostBit( 0x1 )
          || taskController->hasTask() )
      {
         // The AI arm: the same pair of globals, in the same order, as the steering controller's
         // AI arm, and here the task's kind is also latched, because the approach task suppresses the
         // acceleration clamp further down.
         SSAiTaskOwner *task = taskController;

         // One store for both arms (a conditional expression); the kind is latched in a local.
         throttleCommand =
            ( gSSEditEventStateCopy != 0
              || ssMissionStartFlag == 0 )
            ? 0.0f
            : ( taskIsApproach = task->isApproachTask(),
                task->throttle );

         // The turbine boost pins the throttle open.
         if( turbineBoostRecord.typeRow != 0
             && turbineBoostRecord.boostActive != 0 )
            throttleCommand = 1.0f;

         throttle = throttleCommand;
         throttle = controlInputScale
                                         * throttle;

         // The AI arm never touches `crouchBit`, so it stays false for the rest of the body.
      }
      else
      {
         // The local arm. The axis pointer is loaded once and used for both the call and the
         // sample-scale multiply, so the two touch one object.
         if( turbineBoostRecord.typeRow != 0
             && turbineBoostRecord.boostActive != 0 )
         {
            throttleCommand = 1.0f;
         }
         else
         {
            TimedTransition *axis = controlAxes[ 1 ];
            throttleCommand =
               ssAxisSample( axis )
               * axis->sampleScale;
         }

         // The servo average, ( RightServos + LeftServos ) * 0.5f capped at 1.0, scales the
         // throttle; the steering controller uses the same two damage ratios as a difference.
         const float servoAvg = ( rightServos
                                + leftServos ) * 0.5f;

         throttle =
            ( ( servoAvg < 1.0f ) ? servoAvg : 1.0f )
            * throttleCommand;

         throttle = controlInputScale
                                         * throttle;

         // Bit 0x20 of the command flags; the crouch arm is its only writer. Live only on this arm.
         crouchBit = commandFlags.test( 0x20 );
      }
   }
   else
   {
      throttle = 0.0f;
   }

   if( subsystemRates.typeEntry == 0 )
   {
      desiredSpeed = 0.0f;
      return;
   }

   // The engine's speed cap: the same shape as SSSubsystemRateRecord::engineRate but without
   // the load lerp and with a null check on the engine sub-object, ending in a different field.
   // The middle arm loads a double zero where the first arm loads a float zero, so the source
   // spells two differently typed zero literals; collapsing them to one 0.0f would erase that.
   float speedCap = subsystemRates.energyValue();

   // The turbine's performance factor, if the boost exists at all.
   if( turbineBoostRecord.typeRow != 0 )
      speedCap = turbineBoostRecord.locoSubsystemPerformanceFactor()
                 * speedCap;

   // The target speed: zeroed outright when the machine is unpowered (the reactor latch byte
   // being zero ignores control input), and also when it is crouched without the AI driving it.
   // The second dereference of the task controller is again unguarded.
   if( !( reactorState.rechargeEnabled != 0
          && ( !crouchBit || taskController->hasTask() ) ) )
   {
      targetSpeed = 0.0f;
   }
   else
   {

      if( throttle > ((HercDefinition *) vehicleDefinition)->minToReverseSpeedRatio
          && throttle < ((HercDefinition *) vehicleDefinition)->minToMaxSpeedRatio )  // efb9
      {
         // Inside the dead band the machine simply does not try to move.
         targetSpeed = 0.0f;
      }
      else if( throttle > 0.0f )
      {
         // Forward: the cap scales the throttle, then minPosVel is a floor.
         targetSpeed = speedCap * throttle;

         targetSpeed =
            ( targetSpeed > vehicleDefinition->minSpeed )
            ? targetSpeed
            : vehicleDefinition->minSpeed;
      }
      else
      {
         // Reverse: maxRevPosVel is negative, so `-maxRevPosVel * throttle` with a non-positive
         // throttle is a non-positive target; then -minPosVel is the ceiling and -speedCap the
         // floor, in that order.
         targetSpeed =
            -vehicleDefinition->maxReverseSpeed
            * throttle;

         targetSpeed =
            ( -vehicleDefinition->minSpeed > targetSpeed )
            ? targetSpeed
            : -vehicleDefinition->minSpeed;           // f057/5d/60

         targetSpeed =
            ( -speedCap < targetSpeed )
            ? targetSpeed
            : -speedCap;
      }
   }

   // The error, and the one place the loop is short-circuited: when the machine is within 0.1
   // m/s of its target and its animation thread's state is exactly 1, the acceleration is zeroed
   // and the speed snaps. The thread is dereferenced without a null check, and 0.1 is a double.
   const float speedError = targetSpeed
                          - desiredSpeed;

   if( lsAbsByBranch( speedError ) < 0.1
       && animationThread->getState() == 1 )
   {
      acceleration = 0.0f;
      desiredSpeed = targetSpeed;
   }
   else
   {
      // The four quadrants; the rate field alternates rather than pairing with the sign.
      float rate;

      if( targetSpeed > desiredSpeed )
      {
         if( throttle > 0.0f )
            rate = subsystemRates.engineRate( desiredSpeed, true );
         else
            rate = subsystemRates.engineRate( desiredSpeed, false );
      }
      else
      {
         if( throttle > 0.0f )
            rate = subsystemRates.engineRate( desiredSpeed, false );
         else
            rate = subsystemRates.engineRate( desiredSpeed, true );
      }

      // The same turbine factor as the cap, applied a second time to the rate.
      if( turbineBoostRecord.typeRow != 0 )
         rate = turbineBoostRecord.locoSubsystemPerformanceFactor()
                * rate;

      // How many ticks' worth of rate the error is: error / ( rate * dt ), not the other way
      // round; getting that backwards makes the clamp below read as its own inverse. More than one
      // tick's worth saturates to the full rate, signed, unless the AI task is the approach task, in which
      // case the proportional term is used however large it is.
      const float ticks = speedError
                        / ( rate * snapshotTimeSlice.lastElapsed );

      if( lsAbsByBranch( ticks ) > 1.0f
          && !taskIsApproach )
         acceleration = ( ticks > 0.0f ) ? rate : -rate;
      else
         acceleration = rate * ticks;
   }

   // The integration, then a clamp per quadrant. The speed as it was is kept, as a dword copy,
   // before the forward speed moves.
   previousSpeed = desiredSpeed;

   desiredSpeed = acceleration
                             * snapshotTimeSlice.lastElapsed
                             + desiredSpeed;

   if( desiredSpeed > 0.0f )
   {
      if( targetSpeed < 0.0f )
      {
         // Moving forward but asked to reverse: only the cap applies.
         desiredSpeed =
            ( desiredSpeed < speedCap )
            ? desiredSpeed : speedCap;
      }
      else
      {
         // Forward and asked forward: minPosVel is a floor and the cap a ceiling. The floor is
         // recomputed inside the second arm rather than reused, the ordinary shape of a nested
         // `?:` with this compiler.
         desiredSpeed =
            ( ( ( desiredSpeed > vehicleDefinition->minSpeed )
                ? desiredSpeed
                : vehicleDefinition->minSpeed )
              < speedCap )
            ? ( ( desiredSpeed > vehicleDefinition->minSpeed )
                ? desiredSpeed
                : vehicleDefinition->minSpeed )
            : speedCap;
      }
   }
   else if( desiredSpeed < 0.0f )
   {
      if( targetSpeed > 0.0f )
      {
         // Moving backwards but asked forward: only maxRevPosVel applies, and it is negative, so
         // the clamp that keeps the speed above it is a `max`.
         desiredSpeed =
            ( desiredSpeed > vehicleDefinition->maxReverseSpeed )
            ? desiredSpeed
            : vehicleDefinition->maxReverseSpeed;
      }
      else
      {
         desiredSpeed =
            ( ( ( -vehicleDefinition->minSpeed > desiredSpeed )
                ? desiredSpeed
                : -vehicleDefinition->minSpeed )
              > vehicleDefinition->maxReverseSpeed )
            ? ( ( -vehicleDefinition->minSpeed > desiredSpeed )
                ? desiredSpeed
                : -vehicleDefinition->minSpeed )     // f534 .. f53d
            : vehicleDefinition->maxReverseSpeed;

         // -speedCap on the left of the compare.
         desiredSpeed =
            ( -speedCap < desiredSpeed )
            ? desiredSpeed
            : -speedCap;
      }
   }
}

// Applies a transform carried by the event, but first does a free-space search: before the
// object is moved it asks the container database whether anything else already occupies the
// destination, and raises the destination in Z until nothing does. The return value is always
// false, so Herc::processEvent returns false for event 0x405.
//
// The query record is a SimContainerQuery: the object's id, type -1, mask 0x4200, detail 0 and
// the box.
//
// The retry counter is never incremented, as in the original: the counter is set outside the
// loop and nothing in the body writes it, so the hundred-attempt guard never fires and the only
// exit is the container query coming back empty. That terminates wherever the search eventually
// finds empty space and hangs otherwise; `attempt++` would be a divergence on a reachable path,
// so it is left as in the original.
//@WRITTEN 0x0049f5a4 Herc::warpMovementToEventTransform
bool Herc::warpMovementToEventTransform( const SimObjectTransformEvent *ev )
{
   TMat3F xf = ev->tmat;

   // The whole search runs only on manager 1.
   if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      // One scalar out of the definition, used for all three axes, doubled.
      const float radius = vehicleDefinition->collisionRadius;
      Point3F extent( radius, radius, radius );
      extent *= 2.0f;

      // The container is the manager's object 7, the same slot and id the other placement code uses.
      SimContainer *container = static_cast<SimContainer *>( manager->findObject( (SimObjectId) 7 ) );
      SimContainerQuery query;
      query.id     = getId();
      query.type   = (UInt32) -1;
      query.mask   = 0x4200;
      query.detail = 0;
      register Int32 attempts = 0;
      do
      {
         query.box.fMin = xf.p;
         query.box.fMin -= extent;
         query.box.fMax = xf.p;
         query.box.fMax += extent;

         SimContainerList list;
         container->findIntersections( query, &list );                      // the answer discarded
         if( list.size() == 0 )
            break;
         xf.p.z += 10.0f;
      } while( attempts < 0x64 );
   }

   // With the HUD attached the object is not moved; only three dwords are recorded.
   if( hudAttached )
      cockpitPoint = ev->tmat.p;
   else
   {
      // The transform actually applied: the event's rotation, the possibly-raised position.
      (void) SimMovement::setPosition( xf, true );                          // by value

      // The object's own transform, after the move.
      publishedTransform = transform;

      // The store order is the original's.
      throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
      throttleCommandRate = steerCommandRate = 0.0f;
      movementResetWord = 0;

      // Speed axis first, then yaw.
      if( controlAxes[ 1 ] )
         controlAxes[ 1 ]->start( 0.0f, 0.25f );
      if( controlAxes[ 0 ] )
         controlAxes[ 0 ]->start( 0.0f, 0.25f );

      surfaceLiftValue = 0.0f;
      forwardSpeed = 0;
      lastDesiredVelocity.set();

      // A zero vector built on the stack and handed to setLinearVelocity.
      setLinearVelocity( Vector3F( 0.0f, 0.0f, 0.0f ) );

      // The manager test again, on the same field, for the replication tail.
      if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
      {
         // Backdates a time by one second.
         lastReplicateTime.value = snapshotTimeSlice.lastSlice - 1.0f;
         replicateSpawnStateAndMark();
         setMaskBits( NetMaskPositionReset );
      }
   }
   return false;
}

//@WRITTEN 0x0049f8fc Herc::locoTestImage
void Herc::locoTestImage()
{
   // No terrain, no work: a whole-function guard.
   SimTerrain *terrain = terrainObject;
   if( !terrain )
      return;

   // The "nothing under us" sentinel is stored twice.
   float groundZ = SS_ML_NO_GROUND_Z;
   Point3F pos = transform.p;

   // The terrain height under (x,y).
   CollisionSurface surface;
   if( terrain->getSurfaceInfo( Point2F( pos.x, pos.y ), &surface ) )
      groundZ = surface.position.z;

   // The first of four writes of the altitude.
   surfaceAltitude = pos.z - groundZ;

   // A downward ray for anything under the herc that is not the terrain. The query's detail
   // member is never written (the original leaves it as the frame had it) and fMax is filled
   // before fMin.
   SimCollisionInfo info;
   SimContainerQuery query;
   query.id   = -1;
   query.type = (UInt32) -1;
   query.mask = SS_ML_MASK_FLOOR_QUERY;
   query.box.fMax.set( pos.x, pos.y, SS_ML_RAY_FLOOR_Z );
   query.box.fMin.set( pos.x, pos.y, pos.z + static_cast< HercDefinition * >( vehicleDefinition )->terrainBoxOffsetZ );

   SimContainer *root = 0;
   root = findObject( getManager(), SS_ML_ROOT_CONTAINER_ID, root );

   float hitZ = SS_ML_NO_GROUND_Z;                            // set before the call
   bool hit = false;
   if( root->findLOS( query, &info, SimCollisionImageQuery::Normal ) )
   {
      // The first surface's point into world space.
      CollisionSurface *first = &info.surfaces[ 0 ];
      Point3F world;
      m_mul( first->position, info.surfaces.tWorld, &world );
      hitZ = world.z;

      // Take the higher of the two surfaces (a NaN is ignored).
      if( hitZ > groundZ )
         surfaceAltitude = pos.z - hitZ;

      hit = true;
   }

   // Pushed up out of whatever it is inside; the second arm is gated on there having been no
   // ray hit.
   if( pos.z < hitZ )
   {
      pos.z = hitZ + SS_ML_LIFT_EPSILON;
      surfaceAltitude = pos.z - hitZ;                       // recomputed, 0.001 above the thing hit
      surfaceLiftValue = 0.0f;
   }
   else if( pos.z < groundZ && !hit )
   {
      pos.z = groundZ + SS_ML_LIFT_EPSILON;
      surfaceAltitude = 0.0f;                               // zero here, not 0.001
      surfaceLiftValue = 0.0f;
   }

   // Airborne? The two byte fields are vetoes.
   hit = surfaceAltitude > SS_ML_AIRBORNE_ALTITUDE && !contact && !airborneVeto;

   // Confirm it with a real collision test one unit lower.
   if( hit )
   {
      Point3F point = pos;
      point.z -= SS_ML_PROBE_DROP;

      // The declaration is the construction (imageList, collisionList, collidedList, each block
      // size 5) and the closing brace the destruction; the other MovementInfo fields are never
      // initialised because the overload called reads only imageList and collisionList.
      SimMovement::MovementInfo minfo;

      collisionMask &= ~SS_ML_COLLIDE_SELF_BIT;
      SimMovement::ImageList *images = &minfo.imageList;
      getImageList( point, images );

      // Lower the herc's own image by one unit too, and leave it.
      SimCollisionImage *self = getSelfImage();
      self->transform.p.z -= SS_ML_PROBE_DROP;

      // SimMovement::testImage returns collisionList.empty(): false means a hit.
      if( !SimMovement::testImage( self, &minfo ) )
         hit = false;

      collisionMask |= SS_ML_COLLIDE_SELF_BIT;
   }

   // The movement mode: "stop falling" and "start falling" are mutually exclusive.
   if( movementMode == MoveFalling )
   {
      // Already falling: landed when no longer airborne.
      if( !hit )
      {
         nextMovementMode = MoveLanded;

         // z is saved across the call and restored.
         float savedZ = pos.z;
         applyAnimSequenceChange( true );
         pos.z = savedZ;
      }
   }
   else if( hit )
   {
      // Airborne and not yet falling: t^2 = -2 * altitude / gravity.z, and only a fall of at
      // least one second commits to the falling mode.
      float t2 = ( SS_ML_FALL_TIME_NUMER * surfaceAltitude )
                 / terrainObject->getContainerProperties().gravity.z;
      if( t2 > 0.0f )
      {
         // The fast square-root approximation, not the CRT sqrt; a NaN root skips.
         float t = m_sqrtf( t2 );
         if( !( t < SS_ML_PROBE_DROP ) )
         {
            nextMovementMode = MoveFalling;
            applyAnimSequenceChange( true );
         }
      }
   }

   // The terrain material under the herc: -1 unless every link of the chain answers (grid
   // file, its material list, the cell's material).
   terrainMaterialType = NoTerrainMaterial;
   {
      GridFile *gridFile = terrainObject ? terrainObject->getGridFile() : 0;
      if( gridFile )
      {
         TSMaterialList *materials = gridFile->getMaterialList();
         if( materials )
         {
            GridBlock::Material *cell = terrainObject->getMaterial( Point2F( pos.x, pos.y ) );
            if( cell )
               terrainMaterialType = materials->getMaterial( cell->index ).fParams.fType;
         }
      }
   }
}

//@WRITTEN 0x0049fd84 Herc::interpolateGhostVelocity
void Herc::interpolateGhostVelocity()
{
   Herc *h = this;
   float inv, wLive, wTarget;

   if( !( h->snapshotTimeSlice.lastSlice > h->trackTargetTime ) )
      return;

   if( gCampaignRoster.saveGameLoaded != 0 && h->inDemoPlayback == 0 )
      return;

   if( !( h->snapshotTimeSlice.prevSlice >= h->trackTargetTime ) )
   {
      inv     = 1.0f / h->snapshotTimeSlice.lastElapsed;
      wLive   = ( h->trackTargetTime - h->snapshotTimeSlice.prevSlice ) * inv;
      wTarget = ( h->snapshotTimeSlice.lastSlice - h->trackTargetTime ) * inv;

      if( h->isGhost() )
      {
         h->lVelocity.x = h->lVelocity.x * wLive + h->trackedLinearVelocity.x * wTarget;
         h->lVelocity.y = h->lVelocity.y * wLive + h->trackedLinearVelocity.y * wTarget;
         h->lVelocity.z = h->lVelocity.z * wLive + h->trackedLinearVelocity.z * wTarget;
         h->throttleCommand    = h->throttleCommand * wLive + h->trackedThrottle * wTarget;
         h->throttleCommandRate = 0.0f;
      }

      if( h->vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
         return;

      h->aVelocity.z = h->aVelocity.z * wLive + h->trackedTurnRate * wTarget;
      h->steerCommand     = h->steerCommand * wLive + h->trackedSteer * wTarget;
      h->steerCommandRate = 0.0f;
      return;
   }

   if( h->isGhost() )
   {
      h->lVelocity = h->trackedLinearVelocity;
      h->throttleCommand = h->trackedThrottle;
      h->throttleCommandRate = 0.0f;
   }

   if( h->vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
   {
      bool run = h->aimGate != 0 || h->inDemoPlayback != 0;
      if( !run )
         return;
   }

   h->aVelocity.z = h->trackedTurnRate;
   h->steerCommand = h->trackedSteer;
   h->steerCommandRate = 0.0f;
}

// The Herc copy of the Tank's ssTankSnapshot.cpp routine, with the Herc's own fields substituted
// (sample time, previous sample, arrival time, clocks, gate byte, snapshot position and heading);
// the two aim rates are adjacent on the Herc. The event block, the null hazard, the by-value
// setTransformChecked and the two predicates are the Tank's. Each path is one
// `publishedTransform.set( EulerF( 0, 0, h ), pos )`.
//@WRITTEN 0x0049ff90 Herc::applyMovementSnapshotToTransform
void Herc::applyMovementSnapshotToTransform()
{
   // The newest sample's time becomes "the previous sample"; the manager's clock becomes the
   // arrival time and both of the object's own clocks.
   trackLastStamp = snapshotStamp;
   trackTargetTime = getManager()->getCurrentTime();
   snapshotTimeSlice.lastSlice = trackTargetTime;
   snapshotTimeSlice.prevSlice = trackTargetTime;

   // Locally simulated, and the aim gate clear, and the demo gate clear: the live heading.
   if( isLocallyOwned() && aimGate == 0 && inDemoPlayback == 0 )
   {
      publishedTransform.set( EulerF( 0, 0, computeHeadingFromVector( &publishedTransform ) ), snapshotPosition );
      lVelocity.set( 0, 0, 0 );
   }
   else
   {
      publishedTransform.set( EulerF( 0, 0, snapshotHeading ), snapshotPosition );
      lVelocity.set( 0, 0, 0 );
      aVelocity.set( 0, 0, 0 );
   }

   if( mountRenderUpdateActive != 0 )
   {
      SimMessageEvent::post( this, 1 );
   }
   else
      setPosition( publishedTransform, true );

   // Not the first predicate negated: the aim gate is absent here.
   if( !isLocallyOwned() || aimDriven() )
   {
      aimAngles.x = snapshotAimYaw;
      aimAngles.z = snapshotAimPitch;
      trackedAimRate.set();
   }
}

// The rest samples a snapshot object, gates on
// a phase counter, latches two timestamps and derives a linear velocity and three more rates.
// The name is kept because inc/ssVehicleTick.h promises that spelling to its caller. It
// extrapolates the vehicle's own state towards a snapshot taken from the ghost parent, over the
// interval between two latched timestamps, and expresses every difference as a per-second rate.
// Four failure arms all force the phase counter to 1 and call applyMovementSnapshotToTransform;
// three of them then return and the fourth falls through.
//
//@WRITTEN 0x004a01d8 Herc::updateTrackedHeading
void Herc::updateTrackedHeading()
{
   // Cleared first and incremented on every call, before any gate.
   trackedUpdatePending = 0;
   trackPhase += 1;

   // Two gates on the snapshot copy only.
   if( gCampaignRoster.saveGameLoaded != 0 && inDemoPlayback == 0 )
   {
      Vehicle *src = getGhostParent();

      TMat3F *snapXf = &src->transform;

      snapshotHeading = computeHeadingFromVector( snapXf );

      // Copied as a dword and never used arithmetically in this function.
      snapshotTurnRate = src->aVelocity.z;

      snapshotSteer = src->steerCommand;

      // The angles come by value each time (EulerF's copy constructor), one component of each copy.
      snapshotAimYaw = src->getAimAngles().x;
      snapshotAimPitch = src->getAimAngles().z;

      snapshotPosition = snapXf->p;

      snapshotLinearVelocity = src->lVelocity;

      // Last, after the vector.
      snapshotThrottle = src->throttleCommand;
   }

   const float now = getManager()->getCurrentTime();

   // The interval, from the snapshot stamp back to the latched one.
   float dt = snapshotStamp - trackLastStamp;

   // Taken for an unordered result, so a NaN interval returns.
   if( dt < 0.01f )
      return;

   // Over the ceiling: reset and return.
   if( dt > 0.6f )
   {
      trackPhase = TrackSnap;
      applyMovementSnapshotToTransform();
      return;
   }

   // The clamp is suppressed while the global is set.
   if( gCampaignRoster.saveGameLoaded == 0 && trackPhase >= kPhaseResetAt )
      trackPhase = TrackSnap;

   // A switch with two cases.
   switch( trackPhase )
   {
      case TrackSnap:
         // The only arm that neither latches nor extrapolates.
         applyMovementSnapshotToTransform();
         return;

      case TrackFirstArrival:
         break;

      default:
      {
         // `elapsed` is measured from the other latch, the arrival time.
         const float elapsed = now - trackTargetTime;

         // The reset when dt*0.5 >= dt-elapsed.
         if( dt - elapsed > dt * 0.5f )
         {
            dt -= elapsed;
         }
         else
         {
            // This arm does not return: it resets and falls into the block below.
            trackPhase = TrackSnap;
            applyMovementSnapshotToTransform();
         }
         break;
      }
   }

   // The common block; phase 2 arrives here directly.
   const float target = now + dt;

   // Reset when the sum is below `now`.
   if( target < now )
   {
      trackPhase = TrackSnap;
      applyMovementSnapshotToTransform();
      return;
   }

   trackTargetTime = target;
   trackLastStamp = snapshotStamp;

   // Computed once and reused by all the rates below.
   const float inv = 1.0f / dt;

   // The linear velocity, against the vehicle's own transform position.
   lVelocity.x = ( snapshotPosition.x - publishedTransform.p.x ) * inv;
   lVelocity.y = ( snapshotPosition.y - publishedTransform.p.y ) * inv;
   lVelocity.z = ( snapshotPosition.z - publishedTransform.p.z ) * inv;

   // A dead band written out three times, each arm re-reading its component and zeroing it with
   // an integer store.
   if( lVelocity.x > -0.1f && lVelocity.x < 0.1f )
      lVelocity.x = 0.0f;

   if( lVelocity.y > -0.1f && lVelocity.y < 0.1f )
      lVelocity.y = 0.0f;

   if( lVelocity.z > -0.1f && lVelocity.z < 0.1f )
      lVelocity.z = 0.0f;

   // A straight copy of the snapshot velocity, dword by dword.
   trackedLinearVelocity = snapshotLinearVelocity;

   // The rate first, then the raw copy, both from the snapshot throttle, in that order.
   throttleCommandRate = ( snapshotThrottle - throttleCommand ) * inv;
   trackedThrottle = snapshotThrottle;

   if( !isLocallyOwned() || aimDriven() )
   {
      // The rate then the raw copy, twice; the pairs are not interleaved.
      trackedAimRate.x = ( snapshotAimYaw - aimAngles.x ) * inv;
      trackedAimTarget.x = snapshotAimYaw;

      trackedAimRate.y = ( snapshotAimPitch - aimAngles.z ) * inv;
      trackedAimTarget.y = snapshotAimPitch;
   }

   // The same shape again with the aim gate in place of the 0x10 bit; the heading block below
   // runs when it holds, otherwise the function returns.
   if( !isLocallyOwned() || aimGateSet() )
   {
      // The heading block: the snapshot heading minus the
      // current one, in that order, at x87 precision before the narrowing store.
      float delta = (float) ( snapshotHeading
                              - computeHeadingFromVector( &publishedTransform ) );

      // The two bounds are doubles and the step is a float.
      if( delta > M_PI )
         delta -= 6.28318548f;
      else if( delta < -M_PI )
         delta = 6.28318548f + delta;

      // x and y are literal zeros, the three stores ascending.
      aVelocity.set( 0.0f, 0.0f, delta * inv );

      trackedTurnRate = snapshotTurnRate;

      // The rate is written to the steer-rate member, not to the other rate block.
      steerCommandRate = ( snapshotSteer - steerCommand ) * inv;
      trackedSteer = snapshotSteer;
   }
}

