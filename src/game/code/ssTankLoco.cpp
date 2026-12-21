//
// ssTankLoco.cpp -- the Tank's ground-locomotion cluster. Each body keeps the original order,
// including the store order of independent stores.
#include <grdFile.h>              // the pool opens .dtb .dtf .sae
#include <ssAngles.h>
#include <ssControlAxisQueries.h> // the module's header statics, axis first
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>

#include <ssLocoTick.h>
#include <ssOnAddInit.h>
#include <simTerrain.h>
#include <simGame.h>
#include <tank.h>
#include <ssVehicleDefClasses.h>
class Tank;
class Vehicle;

using namespace SSTankGroundLayout;

static int sUnknownData_ssTankLoco = 0;



// The wrap constants, kept as the image's pool entries (2*pi as a float, pi as a double).
// Macros, not static consts: a literal pools in the code segment after the function as in the original, a named const lands in DATA.
#define kTwoPi SS_TWO_PI_F
#define kPi    M_PI
#define kNegPi -M_PI

static inline UInt32 firstComponentBits( Point3F v )
{
   return *(const UInt32 *) &v.x;
}

// _ftol; a plain C cast has the same rule.
static inline Int32 sFtol( long double v )
{
   return (Int32) v;
}

// The two gate bytes this cluster always tests together: either byte non-zero.
static inline bool tkEitherGate( Tank *v )
{
   return v->eitherGateByteUp();
}

// The locally-simulated bit of the vehicle state flags.
static inline bool tkLocallySimulated( Tank *v )
{
   return ( v->vehicleStateFlags.mask() & 0x1UL ) != 0;
}


// One tank's locomotion for one tick.  On a client it is one of two ghost updates; on the server
// it is three state gates, then a test of whether anything is looking, which decides whether the
// expensive locomotion is skipped.
//@WRITTEN 0x00434064 Tank::maybeUpdateLocomotionAnimation
void Tank::maybeUpdateLocomotionAnimation()
{
   bool usePlacement = false;

   if( isGhost() )
   {
      // The client arm. The snapshot flag is a one-shot: updateTrackedHeading clears it, so the
      // non-zero arm is taken once.
      if( snapshotReceived != 0 )
         updateTrackedHeading();
      else
         interpolateGhostVelocity();
   }
   else if( ssMissionStartFlag != 0
            && gSSEditEventState == 0
            && destructionState == 0 )
   {
      // The server arm: all three gates above must pass (the two globals have opposite senses:
      // the first must be set, the second clear). usePlacement is set only when the AI task
      // owner's state is 7, this vehicle was not scoped this pass, and the task's target does not
      // rescue it (type bit 0x200 clear, or the target also not scoped this pass).
      if( taskController->stateBlock.state == ManeuverFormation
          && scopeFrameStamp != gSsScopeFrame
          && ( ( taskController->targetBlock.target->getType() & SimVehicleObjectType ) == 0
               || taskController->targetBlock.target->scopeFrameStamp != gSsScopeFrame ) )
         usePlacement = true;
      else
      {
         // The Herc passes its contact normal as the second argument here; the Tank passes null.
         taskController->setTaskTargetAndStamp( 0, 0 );
      }
   }

   // Section B: every arm of A arrives here. The two controllers run on both sides, so this is
   // not gated on the manager.
   if( !usePlacement && destructionState == 0 )
   {
      integrateSteeringAndHeading();
      updateGroundLocomotionState();
   }
   else
   {
      throttleCommand = steerCommand = 0.0f;
   }

   // Section C: the server/client split; an equal manager is the server arm.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      if( usePlacement )
      {
         // The cheap path: snap onto the terrain and remember that this tick did so.
         placeObjectOnTerrainWithHeading();
         lastTickPlaced = 1;
      }
      else
      {
         // Coming back from the cheap path; the task state is re-read.
         if( lastTickPlaced != 0
             && taskController->stateBlock.state == ManeuverFormation )
            alignToTerrainHeading();

         lastTickPlaced = 0;

         // The Herc runs a dead-band zero and a movement-mode dispatch here; the Tank has neither.
         computeDropPlacement();
      }
   }
   else
   {
      // The client arm; both calls are client-only.
      advanceGroundMovement();
      updateLocomotionAnimation();
   }

   // Section D: reached from every arm above. The Herc calls testImage here; the Tank calls an
   // empty routine, a real call site. The manager identity is asked a second time.
   locoTestImage();

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      replicateSpawnState();
}

// Samples the ground normal under a position, from the terrain and from a downward ray through
// the world, and publishes it into groundNormal.  With smooth == 0 (or after a snapshot) the
// normal is set outright, un-normalised; otherwise a 0.2/0.8 filter blends it in.
//@WRITTEN 0x004341e0 Tank::sampleGroundNormalSmoothed
void Tank::sampleGroundNormalSmoothed( const float *pos, UInt8 smooth )
{
   // The two defaults, never cleared again.
   float groundZ;
   Point3F normal;

   normal.x = 0.0f;
   normal.y = 0.0f;
   normal.z = 1.0f;
   groundZ  = -1.0e30f;

   // The terrain probe, skipped whole with no cached terrain.
   {
      SimTerrain *terrain = terrainObject;
      if( terrain != 0 )
      {
         CollisionSurface surface;

         if( terrain->getSurfaceInfo( Point2F( pos[ 0 ], pos[ 1 ] ), &surface ) )
         {
            // The height is surface.position.z, not surface.distance.  The failure path leaves
            // both defaults standing.
            groundZ  = surface.position.z;
            normal   = surface.normal;
         }
      }
   }

   // The downward ray; the collision info's surface vector is destroyed on every path.
   {
      SimCollisionInfo info;
      SimContainerQuery query;

      // The detail member is not written. fMax is stored first (the low end of the downward ray),
      // then fMin.
      query.id   = -1;
      query.type = -1;
      query.mask = QueryMask;

      query.box.fMax.set( pos[ 0 ], pos[ 1 ], -999.0f );
      query.box.fMin.set( pos[ 0 ], pos[ 1 ], pos[ 2 ] + 5.0f );

      SimContainer *root = 0;
      root = findObject( getManager(), RootContainerId, root );

      if( root->findLOS( query, &info, SimCollisionImageQuery::Normal ) )
      {
         // The first surface's position into world space through the list's own tWorld.
         Point3F world;
         float   hitZ = -1.0e30f;

         Point3F *hit = &info.surfaces.first().position;
         m_Point3F_TMat3F_mul( hit, &info.surfaces.tWorld, &world );
         hitZ = world.z;

         // Accepted when the hit is above the ground or the vehicle below it.
         if( hitZ > groundZ || pos[ 2 ] < groundZ )
         {
            // The normal goes through the rotation part of tWorld, via a 40-byte copy of it.
            Point3F *hitNormal = &info.surfaces.first().normal;
            RMat3F rot = *(RMat3F *) &info.surfaces.tWorld;
            m_Point3F_RMat3F_mul( hitNormal, &rot, &normal );
         }
      }

      // Uprighting: only z changes sign, so a downward-facing surface yields the normal mirrored
      // in the XY plane, not flipped. `normal = -normal` is a different vector, and fabs differs
      // from the negate on a negative zero.
      if( !( normal.z >= 0.0f ) )
         normal.z = -normal.z;

      // One of two publishes: a hard set when smooth == 0 or the snapshot latch is set, else the
      // smoothing filter.
      if( smooth == 0 || initialSnapshotReceived != 0 )
      {
         // The hard set: the latch is cleared first, then the three floats go across as integer
         // moves. It does not normalise; whatever the surface handed back is published as it
         // stands.
         initialSnapshotReceived = 0;
         groundNormal = normal;
      }
      else
      {
         // The filter, in the original grouping: the three 0.2 multiplies on the sample first, then
         // the three 0.8 multiplies on the field, then the three adds, then the normalise. The
         // weights do not sum to exactly 1.0f, so `w*n + (1-w)*old` is a different program.
         normal.x *= 0.2f;
         normal.y *= 0.2f;
         normal.z *= 0.2f;

         {
            

            groundNormal *= 0.8f;
            groundNormal += normal;
            groundNormal.normalize();
         }
      }

   }
}

// Rebuilds the caller's rotation (the caller's transform; only its rotation is rewritten, so the
// flags and translation survive) as a right-handed basis with the ground normal n as row 2:
// row 0 = normalize( oldRow1 x n ), row 1 = -normalize( row0 x n ), row 2 = n.
void Tank::computeSlopeAlignedAxis( TMat3F *xform )
{
   RMat3F  *rot = xform;                      // the caller passes &stepped, a TMat3F

   float    len;
   float    inv;
   float    len2;
   float    inv2;
   Point3F  a;
   Point3F  oldRow1;
   Point3F  b;


   // Save the second row before anything is written: it is both an input and an output, seeding
   // the first cross product here and receiving -b below. The copy is a dword copy, so a signed
   // zero or a NaN arrives bit for bit.
   rot->getRow( 1, &oldRow1 );

   // a = normalize( oldRow1 x n ). The cross is ( oldRow1, n, &a ); a reversed cross product
   // negates the result. The normalise is a division by the length rounded to float (named `len`
   // so the rounding is not skipped), not normalizef(), which uses a bit trick. There is no zero
   // guard: a normal parallel to oldRow1 gives a NaN, as in the original.
   m_cross( oldRow1, groundNormal, &a );

   len = a.len();
   inv = 1.0f / len;

   a.x *= inv;
   a.y *= inv;
   a.z *= inv;

   // b = normalize( a x n ): the same shape, with the same absence of a guard.
   m_cross( a, groundNormal, &b );

   len2 = b.len();
   inv2 = 1.0f / len2;

   b.x *= inv2;
   b.y *= inv2;
   b.z *= inv2;

   // b = -b, all three components: this negation is the handedness. Without it the basis is
   // left-handed and the vehicle mirrored. Written as the original multiply by the pooled -1.0f; a
   // unary minus would compile differently.
   b.x = -1.0f * b.x;
   b.y = -1.0f * b.y;
   b.z = -1.0f * b.z;

   // The nine stores are dword copies, so signed zeros and NaNs pass bit for bit. The flags and
   // the translation are not touched, and the matrix is not marked as carrying a rotation.
   rot->setRow( 0, a );
   rot->setRow( 1, b );

   rot->setRow( 2, groundNormal );
}

// Has the heading arrived at its target?  The caller advances the heading and folds it back into
// (-pi, pi], so on a tick that crosses the seam `cur` lands on the far side and `cur < prev` even
// though `rate > 0`; the first arm is the plain crossing test and the other two handle the seam.
bool classifySignedInputRange( float prev, float cur, float target, float rate )
{
   // A zero rate is arrival, and so is a NaN rate, which is why this is not written
   // `rate == 0.0f` (false for a NaN): it is the negation of the jump.
   if( !( rate != 0.0f ) )
      return true;

   // The positive-rate arm.
   if( rate > 0.0f )
   {
      // The plain crossing.
      if( prev < target && cur >= target )
         return true;

      // The two wrap arms: the heading moved down while the rate is positive (only the caller's
      // -2pi fold produces that) and the target was not swept on the way down.
      if( prev > cur && cur >= target )
         return true;
      if( prev > cur && target > prev )
         return true;
   }

   // The negative-rate arm, the exact mirror with every comparison reversed.
   else if( rate < 0.0f )
   {
      if( prev > target && cur <= target )
         return true;
      if( prev < cur && cur <= target )
         return true;
      if( prev < cur && target < prev )
         return true;
   }

   return false;
}

// Client only.  The entry test is a ceiling, not a floor: a tick stalled for more than two seconds
// does nothing rather than taking one enormous step.
//@WRITTEN 0x00434708 Tank::advanceGroundMovement
void Tank::advanceGroundMovement()
{
   float yawRate;
   SimObject *savedSelf;
   float step;
   float previous;
   TMat3F stepped;
   Point3F angularVelocity;
   Point3F row1;

   if( updateAgeTimer.getElapsed() > 2.0f )
      return;

   // The time slice is the tick's dt (the Herc pushes its own field here).
   setTimeSlice( snapshotTimeSlice.lastElapsed );

   // The angular velocity is replaced by ( 0, 0, yawRate ) unless either gate byte is set.
   if( !gateBits() )
   {
      yawRate = yawVelocity;
      angularVelocity.x = 0.0f;
      angularVelocity.y = 0.0f;
      angularVelocity.z = yawRate;

      setAngulerVelocity( angularVelocity );
   }

   // One movement step.
   updateMovement( &stepped );

   // Two Tank-only calls: the smoothed ground normal is sampled at the stepped position (the
   // 0.2/0.8 filter) and the slope-aligned axis is rebuilt from the stepped matrix.
   sampleGroundNormalSmoothed( &stepped.p.x, 1 );
   computeSlopeAlignedAxis( &stepped );

   // Publishing the result: two routes on one byte, copying different matrices into publishedTransform.
   if( publishAsEvent != 0 )
   {
      savedSelf = this;

      // The 0x401 SimMessageEvent. Original hazard, reproduced: the null test skips only the
      // constructor; the store below goes through the pointer.
      SimMessageEvent *ev = new SimMessageEvent;
      ev->message = 1;

      savedSelf->postCurrentEvent( ev );

      publishedTransform = stepped;
   }
   else
   {
      // The matrix goes by value.
      setPosition( stepped, true );

      // The source is the object's own transform: setPosition has installed it by now.
      publishedTransform = transform;
   }

   // The published transform and the linear velocity: what a Doppler-positioned looping sound needs.
   updateLoopingSoundPosition( &publishedTransform, &lVelocity );

   // The forward speed: row 1 of the live transform dotted with the linear velocity.
   {
      transform.getRow( 1, &row1 );

      forwardSpeed = m_dot( row1, lVelocity );
   }

   desiredSpeed = forwardSpeed;
   targetSpeed = desiredSpeed;

   // A locally owned Tank skips the ghost interpolation below unless the bit-4 override or the
   // inDemoPlayback gate is set.
   if( !isLocallyOwned() || overrideUp() )
   {

      // The aim angle: step along its rate, then clamp to the replicated target once past it. The
      // second arm is not the mirror of the first: a rate of exactly 0.0f takes neither, and a NaN
      // rate leaves the angle where the step put it.
      aimAngles.x = snapshotTimeSlice.lastElapsed * aimRate + aimAngles.x;

      if( aimAngles.x > aimTarget && aimRate > 0.0f )
         aimAngles.x = aimTarget;
      else if( !( aimAngles.x >= aimTarget ) && !( aimRate >= 0.0f ) )
         aimAngles.x = aimTarget;

      // The heading, stepped and wrapped into (-pi, pi] by repeated addition and subtraction of
      // 2*pi. Original non-termination hazard, reproduced: the upper loop exits on a NaN, but the
      // lower loop is taken when unordered, so a NaN step spins forever.
      step = snapshotTimeSlice.lastElapsed * headingRate;

      while( step > kPi )
         step -= kTwoPi;
      while( !( step >= kNegPi ) )
         step = kTwoPi + step;

      previous = hullHeading;

      hullHeading = step + hullHeading;

      // Single shots, not loops: the step was already wrapped, so one correction suffices.
      if( hullHeading > kPi )
         hullHeading -= kTwoPi;
      if( !( hullHeading >= kNegPi ) )
         hullHeading = kTwoPi + hullHeading;

      // The arrival test.
      if( classifySignedInputRange( previous, hullHeading, headingTarget, headingRate ) )
      {
         hullHeading = headingTarget;
         headingRate = 0;
      }
   }
}


// Tank::replicateSpawnState is in tank.cpp; the callers below reach it as
// vehicle->replicateSpawnState().

// The steering-rate cap, four inlined copies in the original bytes: the speed-scaled turn rate
// limited to 1.7453293 radians a second (100 degrees), with no guard on a zero max speed.
#define kSteeringRateMax SS_DEGREES( 100.0 )
inline float Tank::steeringRateCap()
{
   float rate = ( vehicleDefinition->steeringRateBase
                  + vehicleDefinition->steeringRateSlope
                    * ( ( forwardSpeed > 0.0f ? forwardSpeed : -forwardSpeed ) / vehicleDefinition->maxSpeed ) )
                * subsystemRates.steeringRate;
   return rate < kSteeringRateMax ? rate : kSteeringRateMax;
}

// Hands the object's own published transform back to SimMovement::setPosition by value, with
// force set; setPosition's answer is the function's answer.
//@WRITTEN 0x00434a74 Tank::reapplyOwnTransform
bool Tank::reapplyOwnTransform()
{
   return setPosition( publishedTransform, true );
}

// How fast to turn this tick: the signed turn rate toward the desired heading, limited by the
// steering-rate cap; it also records the heading the tick should reach.
//@WRITTEN 0x00434ab8 Tank::steerTowardDesiredHeading
float Tank::steerTowardDesiredHeading()
{
   // The desired heading minus the matrix heading.
   float err = (float) ( desiredHeading - computeHeadingFromVector( &publishedTransform ) );
   float out;
   float cap;
   float rate;
   float step;

   // The one-degree deadband, and the only place the latch is released. A NaN fails the test
   // and takes the release arm.
   if( !( ( ( err > 0.0f ) ? err : -err ) >= SS_DEGREES( 1.0 ) ) )
   {
      steerHeld = 0;
      return 0.0f;
   }

   // Fold the error into (-pi, pi] in one step; the compares are doubles, the correction a float.
   if( err > 3.1415926535897931 )
      err -= SS_TWO_PI_F;
   else if( !( err >= -3.1415926535897931 ) )
      err = SS_TWO_PI_F + err;

   // The steering-rate cap (a fifth copy). A NaN keeps the computed value.
   rate = ( vehicleDefinition->steeringRateBase
            + vehicleDefinition->steeringRateSlope
              * ( ( ( forwardSpeed > 0.0f ) ? forwardSpeed : -forwardSpeed )
                  / vehicleDefinition->maxSpeed ) )
          * subsystemRates.steeringRate;

   cap = ( !( rate >= SS_DEGREES( 100.0 ) ) ) ? rate : SS_DEGREES( 100.0 );

   // One tick's worth of turn.
   step = cap * snapshotTimeSlice.lastElapsed;

   // The sign. All four paths store +-cap (the inner compare picks only which rounding); the
   // step is read, never the error, so this is written as in the original.
   if( err > 0.0f )
   {
      if( err > step )
         out = cap;
      else
         out = step / snapshotTimeSlice.lastElapsed;
   }
   else
   {
      if( -step > err )
         out = -cap;
      else
         out = -step / snapshotTimeSlice.lastElapsed;
   }

   // The heading this tick should reach: heading - out*dt.
   requestedHeading = hullHeading - out * snapshotTimeSlice.lastElapsed;
   headingRequested = 1;

   return out;
}

// The held-heading rate limited to +-cap. An inline with both values by value: the original frame
// has the cap in a slot above steeringRateCap's own local, which no local `cap` gives.
static inline float clampToRate( float rate, float cap )
{
   return !( rate < cap ) ? cap : ( !( -cap < rate ) ? -cap : rate );
}
// The steering controller, run on both sides.  Produces steerCommand (-1..1) and yawVelocity
// (radians per second) from one of four sources: the ghost arm (no AI task: integrates
// steerCommand along its rate and takes the replicated yaw rate), the AI arm (the task's own
// steering), the player arm and the held-heading latch.
//@WRITTEN 0x00434c54 Tank::integrateSteeringAndHeading
void Tank::integrateSteeringAndHeading()
{
   // The tick's incoming yaw rate is kept for the next tick, copied as a dword.
   previousYawRate = yawVelocity;

   // The ghost arm is for a ghost or a gated tank that has no AI task; every other tank steers by the player or AI arm.
   if( ( isLocallyOwned() && gateBits() == 0 ) || ( taskController != 0 && taskController->hasTask() ) )
   {
      if( taskController != 0 && taskController->hasTask() )
      {
         // AI arm: the task's own steering, or none in the shell.  It returns without the dead band below.
         steerCommand = ( gSSEditEventStateCopy != 0 || ssMissionStartFlag == 0 ) ? 0.0f : taskController->steer;
         yawVelocity = steeringRateCap() * steerCommand;
         return;
      }

      // A client id of 2048 is the shell: no steering at all.
      if( ownerClientId == 0x800 )
      {
         steerCommand = 0.0f;
         yawVelocity = 0.0f;
         return;
      }

      // Player arm: the command comes off the steering axis.
      float axisSteer = ssAxisSample( controlAxes[ 0 ] );
      bool useAxis = true;

      if( steerHeld != 0 )
      {
         if( axisSteer != steerHold || reactorState.rechargeEnabled == 0 )
            steerHeld = 0;
         else
         {
            useAxis = false;
            yawVelocity = clampToRate( steerTowardDesiredHeading(), steeringRateCap() );
         }
      }

      if( useAxis )
      {
         if( desiredSpeed != 0.0f )
            steerCommand = ( rightServos - leftServos ) * 0.25f + axisSteer;
         else
            steerCommand = axisSteer;

         // Right turns use the right servo rate and clamp at +1, left turns the left rate and clamp at -1.
         if( steerCommand > 0.0f )
            yawVelocity = rightServos * ( steerCommand < 1.0f ? steerCommand : 1.0f ) * steeringRateCap();
         else if( !( steerCommand >= 0.0f ) )
            yawVelocity = leftServos * ( steerCommand > -1.0f ? steerCommand : -1.0f ) * steeringRateCap();
         else
            yawVelocity = 0.0f;
      }

      yawVelocity = controlInputScale * yawVelocity;
   }
   else
   {
      // Ghost arm: integrate the command along its replicated rate and take the yaw rate as replicated.
      steerCommand = snapshotTimeSlice.lastElapsed * steerCommandRate + steerCommand;
      yawVelocity = aVelocity.z;
      if( !( yawVelocity >= 0.01 ) && yawVelocity > -0.01 )
         yawVelocity = 0.0f;
   }

   // Final dead band against the definition's minimum, only for a stationary tank.
   if( yawVelocity > 0.0f )
   {
      if( yawVelocity >= vehicleDefinition->minYawVelocity )
         return;
      if( desiredSpeed != 0.0f )
         return;
      yawVelocity = 0.0f;
   }
   else
   {
      if( yawVelocity >= 0.0f )
         return;
      if( -vehicleDefinition->minYawVelocity >= yawVelocity )
         return;
      if( desiredSpeed != 0.0f )
         return;
      yawVelocity = 0.0f;
   }
}


// The throttle and speed controller, run on both sides.  Produces the throttle command (clamped to
// +-1), the target speed and the acceleration, and integrates the speed; a ghost only integrates
// the replicated throttle.
//@WRITTEN 0x00435128 Tank::updateGroundLocomotionState
void Tank::updateGroundLocomotionState()
{
   bool taskIsApproach = false;

   // Ghost half: integrate the replicated throttle, snapping to full within 1% of it.  This is all a ghost does.
   if( isGhost() )
   {
      throttleCommand = snapshotTimeSlice.lastElapsed * throttleCommandRate + throttleCommand;
      if( throttleCommand > 0.99f )
         throttleCommand = 1.0f;
      else if( !( throttleCommand >= -0.99f ) )
         throttleCommand = -1.0f;
      throttle = throttleCommand;
      return;
   }

   // Just after spawning, the throttle stays at zero for half a second.
   if( !( ( mountState.mountedTypeBytes[ 2 ] & 0x80 ) != 0 && getManager()->getCurrentTime() - impactTime < 0.5f ) )
   {
      if( isLocallyOwned() || taskController->hasTask() )
      {
         SSAiTaskOwner *task = taskController;
         // AI arm: the task's own throttle, or none in the shell.  The task is read without a null test on this path.
         // One float ternary: original loads 0.0 or the task throttle and stores once, noting the task state on the way.
         throttleCommand = ( gSSEditEventStateCopy != 0 || ssMissionStartFlag == 0 )
            ? 0.0f
            : task->throttleNotingApproach( taskIsApproach );

         if( turbineBoostRecord.typeRow != 0 && turbineBoostRecord.boostActive != 0 )
            throttleCommand = 1.0f;

         throttle = throttleCommand;
      }
      else
      {
         // Player arm: a boost forces full throttle, otherwise the throttle axis, scaled by the servos and the chassis.
         if( turbineBoostRecord.typeRow != 0 && turbineBoostRecord.boostActive != 0 )
            throttleCommand = 1.0f;
         else
         {
            TimedTransition *axis = controlAxes[ 1 ];
            throttleCommand = ssAxisSample( axis ) * axis->sampleScale;
         }

         float servoScale = ( rightServos + leftServos ) * 0.5f;
         throttle = ( servoScale < 1.0f ? servoScale : 1.0f ) * throttleCommand;
         throttle = controlInputScale * throttle;
      }
   }
   else
      throttle = 0.0f;

   // No engine bound: no speed, nothing more to do.
   if( subsystemRates.typeEntry == 0 )
   {
      desiredSpeed = 0.0f;
      return;
   }

   float torque = subsystemRates.energyValue();

   if( turbineBoostRecord.typeRow != 0 )
      torque = turbineBoostRecord.locoSubsystemPerformanceFactor() * torque;

   // Throttle dead band and target speed.
   if( ( throttle > static_cast<TankDefinition *>( vehicleDefinition )->minToReverseSpeedRatio && throttle < static_cast<TankDefinition *>( vehicleDefinition )->minToMaxSpeedRatio )
       || reactorState.rechargeEnabled == 0 )
      targetSpeed = 0.0f;
   else if( throttle > 0.0f )
   {
      // Forwards.  The larger of the target and the definition's minimum speed survives (original, not a speed cap).
      targetSpeed = torque * throttle;
      targetSpeed = targetSpeed > static_cast<TankDefinition *>( vehicleDefinition )->minSpeed
                    ? targetSpeed : static_cast<TankDefinition *>( vehicleDefinition )->minSpeed;
   }
   else
   {
      targetSpeed = -static_cast<TankDefinition *>( vehicleDefinition )->maxReverseSpeed * throttle;
      targetSpeed = -static_cast<TankDefinition *>( vehicleDefinition )->minSpeed > targetSpeed
                    ? targetSpeed : -static_cast<TankDefinition *>( vehicleDefinition )->minSpeed;
      targetSpeed = -torque < targetSpeed ? targetSpeed : -torque;
   }

   // Arrival snap: within a tenth of the target the speed is set outright with no acceleration.
   float gap = targetSpeed - desiredSpeed;
   if( !( ( gap > 0.0f ? gap : -gap ) >= 0.1 ) )
   {
      acceleration = 0.0f;
      desiredSpeed = targetSpeed;
   }
   else
   {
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

      if( turbineBoostRecord.typeRow != 0 )
         rate = turbineBoostRecord.locoSubsystemPerformanceFactor() * rate;

      // Ticks the gap would take to close at this rate (fdivr: gap / ( rate * dt )).
      float ticks = gap / ( rate * snapshotTimeSlice.lastElapsed );
      // More than one tick needed: full rate towards the target, unless the task state is 4.
      if( ( ticks > 0.0f ? ticks : -ticks ) > 1.0f && !taskIsApproach )
         acceleration = ticks > 0.0f ? rate : -rate;
      else
         acceleration = rate * ticks;
   }

   previousSpeed = desiredSpeed;
   desiredSpeed = acceleration * snapshotTimeSlice.lastElapsed + desiredSpeed;
}


// processEvent's transform arm: the event's matrix places the object.  On the server a free-space
// search first raises the target in Z by 10 until no object of the blocking types intersects a
// box of twice the collision radius.  Always answers false.  The retry counter is never
// incremented, so the hundred-attempt bound never fires.  A HUD-attached tank is not moved, only
// the event's point is recorded.
//@WRITTEN 0x004357c0 Tank::warpMovementToEventTransform
bool Tank::warpMovementToEventTransform( const SimObjectTransformEvent *ev )
{
   TMat3F xf = ev->tmat;

   if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      const float radius = vehicleDefinition->collisionRadius;
      Point3F extent( radius, radius, radius );
      extent *= 2.0f;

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
         container->findIntersections( query, &list );
         if( list.size() == 0 )
            break;
         xf.p.z += 10.0f;
      } while( attempts < 0x64 );
   }

   if( hudAttached )
      cockpitPoint = ev->tmat.p;
   else
   {
      (void) SimMovement::setPosition( xf, true );

      publishedTransform = transform;

      throttleCommand = steerCommand = acceleration = desiredSpeed = yawVelocity = 0.0f;
      throttleCommandRate = steerCommandRate = 0.0f;
      if( controlAxes[ 1 ] )
         controlAxes[ 1 ]->start( 0.0f, 0.25f );
      if( controlAxes[ 0 ] )
         controlAxes[ 0 ]->start( 0.0f, 0.25f );
      spareFloat = 0;
      forwardSpeed = 0;
      lastDesiredVelocity.set();
      setLinearVelocity( Vector3F( 0.0f, 0.0f, 0.0f ) );

      if( manager != 0 && manager == SimGame::get()->getManager( SimGame::SERVER ) )
      {
         lastReplicateTime.value = snapshotTimeSlice.lastSlice - 1.0f;
         replicateSpawnState();
         setMaskBits( NetMaskPositionReset );
      }
   }
   return false;
}

//@WRITTEN 0x00435b10 Tank::locoTestImage
void Tank::locoTestImage()
{
}

// The client ghost blend, the steady-state path (updateTrackedHeading is the one-shot re-sync).
// Runs only when the replicated sample's arrival instant falls inside this tick, and blends each
// live value towards its ghost target: live = live * (arrive - prev)/dt + ghost * (now - arrive)/dt.
// The snap arm (prev >= arrive) assigns the ghost value outright.
//@WRITTEN 0x00435b14 Tank::interpolateGhostVelocity
void Tank::interpolateGhostVelocity()
{
   // The negation of the strict form, not `now <= arrive`: the two differ on a NaN clock.
   if( !( snapshotTimeSlice.lastSlice > arriveTime ) )
      return;

   // With a saved game loaded the blend is skipped unless the inDemoPlayback gate is up.
   if( gCampaignRoster.saveGameLoaded != 0 && inDemoPlayback == 0 )
      return;

   if( !( snapshotTimeSlice.prevSlice >= arriveTime ) )
   {
      // The blend. The three coefficients are stored as float32 before use, so the rounding is
      // observable and the locals reproduce it.
      const float perSecond = 1.0f / snapshotTimeSlice.lastElapsed;
      const float liveWeight = ( arriveTime - snapshotTimeSlice.prevSlice ) * perSecond;
      const float ghostWeight = ( snapshotTimeSlice.lastSlice - arriveTime ) * perSecond;

      if( isGhost() )
      {
         lVelocity.x = lVelocity.x * liveWeight + ghostVelocity.x * ghostWeight;
         lVelocity.y = lVelocity.y * liveWeight + ghostVelocity.y * ghostWeight;
         lVelocity.z = lVelocity.z * liveWeight + ghostVelocity.z * ghostWeight;
         throttleCommand = throttleCommand * liveWeight + ghostThrottle * ghostWeight;
         throttleCommandRate = 0;
      }

      // The same nest as the snap arm's.
      if( vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) && !eitherGateUp() )
         return;

      aVelocity.z = aVelocity.z * liveWeight + ghostYawRate * ghostWeight;
      steerCommand = steerCommand * liveWeight + ghostSteer * ghostWeight;
      steerCommandRate = 0;
   }
   else
   {
      // The snap arm. Every store is a dword move, so a signalling NaN in a ghost record is
      // carried across unchanged.
      if( isGhost() )
      {
         lVelocity = ghostVelocity;
         throttleCommand = ghostThrottle;
         throttleCommandRate = 0;
      }

      // A nest: the inner gate is only reached when the vehicle is locally owned.
      if( vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) && !eitherGateUp() )
         return;

      aVelocity.z = ghostYawRate;
      steerCommand = ghostSteer;
      steerCommandRate = 0;
      return;
   }
}

// The teleport the ghost arrival machine (updateTrackedHeading) falls back to when interpolation
// is refused: the snapshot's position and heading become the transform, the velocity is cleared,
// and the transform is published.
//@WRITTEN 0x00435d34 Tank::applyMovementSnapshotToTransform
void Tank::applyMovementSnapshotToTransform()
{

   // The newest sample's time becomes the previous sample; the manager's clock becomes the
   // arrival time and both of the object's own clocks.
   prevSampleTime = snapSampleTime;
   arriveTime = getManager()->getCurrentTime();
   snapshotTimeSlice.lastSlice = arriveTime;
   snapshotTimeSlice.prevSlice = arriveTime;

   // Locally simulated with neither gate byte set recomputes the heading from the transform it
   // already has; everywhere else takes the replicated heading.
   if( isLocallyOwned() && !gateBits() )
   {
      publishedTransform.set( EulerF( 0, 0, computeHeadingFromVector( &publishedTransform ) ), snapPosition );
      lVelocity.set( 0, 0, 0 );
   }
   else
   {
      publishedTransform.set( EulerF( 0, 0, snapHeading ), snapPosition );
      lVelocity.set( 0, 0, 0 );
      aVelocity.set( 0, 0, 0 );
   }

   // Publish: as a 0x401 event, or by calling setPosition with the transform.
   if( publishAsEvent != 0 )
   {
      // The 0x401 SimMessageEvent, posted through SimObject's virtual.
      SimMessageEvent::post( this, 1 );
   }
   else
      setPosition( publishedTransform, true );

   // The tail runs on a ghost, and on a locally simulated object only when the override is up.
   if( !isLocallyOwned() || overrideUp() )
   {
      // Snap the two interpolated scalars to their targets and kill both rates.
      aimAngles.x = snapAimAngle;
      aimRate = 0;
      hullHeading = snapHullHeading;
      headingRate = 0;
   }
}

// The ghost re-sync, a one-shot (it clears the flag that selects it; the next tick takes
// interpolateGhostVelocity).  A three-state arrival machine on the counter it increments on entry:
// 1 hard-snaps, 2 skips the lag correction, anything else takes the full path, with a watchdog on
// top.
//@WRITTEN 0x00435f7c Tank::updateTrackedHeading
void Tank::updateTrackedHeading()
{
   float managerTime;
   float window;
   float lag;
   float arrive;
   float perSecond;
   float aimDifference;
   float headingDifference;
   float yawDifference;

   snapshotReceived = 0;
   ghostState += 1;

   // The capture. The gate reads the opposite way from interpolateGhostVelocity's: a clear
   // saveGameLoaded or a set inDemoPlayback suppresses it.
   if( gCampaignRoster.saveGameLoaded != 0 && inDemoPlayback == 0 )
   {
      // The ghost parent.
      Tank *tracked = (Tank *) getGhostParent();
      TMat3F *trackedXf = &tracked->transform;

      snapHeading = computeHeadingFromVector( trackedXf );

      snapYawRate = tracked->aVelocity.z;
      snapSteer = tracked->steerCommand;

      snapAimAngle = tracked->getAimAngles().x;
      snapHullHeading = tracked->hullHeading;

      snapPosition = trackedXf->p;

      snapVelocity = tracked->lVelocity;

      snapThrottle = tracked->throttleCommand;
   }

   // The arrival machine. snapSampleTime is only read here: the ghost unpack owns it.
   managerTime = getManager()->getCurrentTime();
   window = snapSampleTime - prevSampleTime;

   // The negation, so a NaN window returns.
   if( !( window >= 0.01f ) )
      return;

   if( window > 0.6f )
   {
      ghostState = GhostSnap;
      applyMovementSnapshotToTransform();
   }
   else if( gCampaignRoster.saveGameLoaded == 0 && ghostState >= 300 )
   {
      // A watchdog: after 300 ticks it resets itself without the snapshot call the other two
      // resets make.
      ghostState = GhostSnap;
   }

   switch( ghostState )
   {
      case GhostSnap:
         applyMovementSnapshotToTransform();
         return;

      case GhostFirstArrival:
         break;

      default:
         // The lag correction, reached only in the steady state: it is refused, and the machine
         // hard-resets, once the lag has eaten half the window.
         lag = managerTime - arriveTime;

         if( !( window - lag <= window * 0.5f ) )
         {
            window -= lag;
         }
         else
         {
            ghostState = GhostSnap;
            applyMovementSnapshotToTransform();
         }
         break;
   }

   // Both the state-2 arm and the corrected default arm land here.
   arrive = managerTime + window;

   if( !( arrive >= managerTime ) )
   {
      // A negative window, i.e. a sample from the future.  Hard snap.
      ghostState = GhostSnap;
      applyMovementSnapshotToTransform();
      return;
   }

   arriveTime = arrive;
   prevSampleTime = snapSampleTime;

   perSecond = 1.0f / window;

   lVelocity.x = ( snapPosition.x - publishedTransform.p.x ) * perSecond;
   lVelocity.y = ( snapPosition.y - publishedTransform.p.y ) * perSecond;
   lVelocity.z = ( snapPosition.z - publishedTransform.p.z ) * perSecond;

   // A +-0.1 dead band on each component, zeroed only when strictly inside it; a NaN is left alone.
   if( lVelocity.x > -0.1f )
      if( !( lVelocity.x >= 0.1f ) )
         lVelocity.x = 0.0f;
   if( lVelocity.y > -0.1f )
      if( !( lVelocity.y >= 0.1f ) )
         lVelocity.y = 0.0f;
   if( lVelocity.z > -0.1f )
      if( !( lVelocity.z >= 0.1f ) )
         lVelocity.z = 0.0f;

   ghostVelocity = snapVelocity;

   throttleCommandRate = ( snapThrottle - throttleCommand ) * perSecond;
   ghostThrottle = snapThrottle;

   // The same "locally owned unless overridden" nest advanceGroundMovement has; it guards the two
   // wrapped rates only.
   if( !isLocallyOwned() || overrideUp() )
   {
      // Two angle differences, each wrapped into (-pi, pi] by repeated addition and subtraction
      // of 2*pi, with the same original non-termination hazard as advanceGroundMovement: a NaN
      // difference spins forever.
      aimDifference = snapAimAngle - aimAngles.x;

      while( aimDifference > kPi )
         aimDifference -= kTwoPi;
      while( !( aimDifference >= kNegPi ) )
         aimDifference = kTwoPi + aimDifference;

      aimRate = aimDifference * perSecond;
      aimTarget = snapAimAngle;

      headingDifference = snapHullHeading - hullHeading;

      while( headingDifference > kPi )
         headingDifference -= kTwoPi;
      while( !( headingDifference >= kNegPi ) )
         headingDifference = kTwoPi + headingDifference;

      headingRate = headingDifference * perSecond;
      headingTarget = snapHullHeading;
   }

   // A different gate for the last block: `locally owned && !eitherGate` returns, where the block
   // above used the override and inDemoPlayback.
   if( !isLocallyOwned() || eitherGateUp() )
   {

      // The yaw rate: snapshot minus live. The wrap here is single-shot, not a loop: a difference
      // outside (-3pi, 3pi) is left unwrapped.
      yawDifference = snapHeading - computeHeadingFromVector( &publishedTransform );

      if( yawDifference > kPi )
         yawDifference -= kTwoPi;
      else if( !( yawDifference >= kNegPi ) )
         yawDifference = kTwoPi + yawDifference;

      aVelocity.set( 0.0f, 0.0f, yawDifference * perSecond );

      ghostYawRate = snapYawRate;

      steerCommandRate = ( snapSteer - steerCommand ) * perSecond;
      ghostSteer = snapSteer;
   }
}

// The tread animation, client only.  It drives at most three TS threads: their time scale is set
// from two derived rates (the yaw rate and the speed, each scaled by the definition) and their
// sequence is chosen from five stored indices.  The left tread takes -a + b, the right a + b, the
// third b alone.
//@WRITTEN 0x0043649c Tank::updateLocomotionAnimation
void Tank::updateLocomotionAnimation()
{
   // The flashlight thread is advanced first and unconditionally, before the animating gate.
   if( flashlightThread != 0 )
      flashlightThread->AdvanceTime( snapshotTimeSlice.lastElapsed );

   if( treads.animating == 0 )
      return;

   // The two rates. Both are stored as float32 and re-read, so the rounding is observable and the
   // locals reproduce it.
   TankDefinition *def = static_cast<TankDefinition *>( vehicleDefinition );
   const float a = yawVelocity * def->animSpeedFirst;
   const float b = desiredSpeed * def->animSpeedSecond;

   if( treads.usesSequences == 0 )
   {
      // The flat arm: three guarded rate stores and nothing else.
      if( treads.leftTread != 0 )
      {
         treads.leftTread->setTimeScale( -a + b );
         treads.leftTread->AdvanceTime( snapshotTimeSlice.lastElapsed );
      }

      if( treads.rightTread != 0 )
      {
         treads.rightTread->setTimeScale( a + b );
         treads.rightTread->AdvanceTime( snapshotTimeSlice.lastElapsed );
      }

      if( treads.singleTread != 0 )
      {
         // The third thread takes b alone, no yaw term.
         treads.singleTread->setTimeScale( b );
         treads.singleTread->AdvanceTime( snapshotTimeSlice.lastElapsed );
      }
      return;
   }

   // The sequence arm. `shape` is what getIndex needs to turn a Sequence pointer back into an index.
   const TS::Shape *shape = &modelInstance()->getShape();

   // A NaN yaw rate lands in the straight arm.
   if( a == 0.0f )
   {
      if( b == 0.0f )
      {
         // Stopped: both treads take the idle sequence.
         if( treads.leftTread->getSequence().getIndex( *shape ) != treads.standing )
            treads.leftTread->SetSequence( treads.standing, 0.0f, true );
         if( treads.rightTread->getSequence().getIndex( *shape ) != treads.standing )
            treads.rightTread->SetSequence( treads.standing, 0.0f, true );
      }
      else if( b > 0.0f )
      {
         // Straight ahead.
         if( treads.leftTread->getSequence().getIndex( *shape ) != treads.leftForward )
            treads.leftTread->SetSequence( treads.leftForward, 0.0f, true );
         if( treads.rightTread->getSequence().getIndex( *shape ) != treads.rightForward )
            treads.rightTread->SetSequence( treads.rightForward, 0.0f, true );
      }
      else
      {
         // Straight backwards.
         if( treads.leftTread->getSequence().getIndex( *shape ) != treads.leftReverse )
            treads.leftTread->SetSequence( treads.leftReverse, 0.0f, true );
         if( treads.rightTread->getSequence().getIndex( *shape ) != treads.rightReverse )
            treads.rightTread->SetSequence( treads.rightReverse, 0.0f, true );
      }
   }
   else
   {
      // Turning: each tread is decided on the sign of its own rate, compared as the rounded float32.
      const float left = -a + b;
      if( left > 0.0f )
      {
         if( treads.leftTread->getSequence().getIndex( *shape ) != treads.leftForward )
            treads.leftTread->SetSequence( treads.leftForward, 0.0f, true );
      }
      else
      {
         if( treads.leftTread->getSequence().getIndex( *shape ) != treads.leftReverse )
            treads.leftTread->SetSequence( treads.leftReverse, 0.0f, true );
      }

      const float right = a + b;
      if( right > 0.0f )
      {
         if( treads.rightTread->getSequence().getIndex( *shape ) != treads.rightForward )
            treads.rightTread->SetSequence( treads.rightForward, 0.0f, true );
      }
      else
      {
         if( treads.rightTread->getSequence().getIndex( *shape ) != treads.rightReverse )
            treads.rightTread->SetSequence( treads.rightReverse, 0.0f, true );
      }
   }

   // The common tail: both rates recomputed from a and b, not reusing `left`/`right`.
   treads.leftTread->setTimeScale( -a + b );
   treads.leftTread->AdvanceTime( snapshotTimeSlice.lastElapsed );
   treads.rightTread->setTimeScale( a + b );
   treads.rightTread->AdvanceTime( snapshotTimeSlice.lastElapsed );
}

// The client's tread threads, built once by spawnIntoWorld.  With all five tread sequences present
// the vehicle is in sequence mode; otherwise a thread is built at rate 1 for whichever of the
// right, left and single-tread sequences the shape has.
//@WRITTEN 0x00436804 Tank::createAnimationThreads
void Tank::createAnimationThreads()
{
   Int32 sequence = modelInstance()->findSequenceIndexByName( "Seq04_FLASHLIGHT" );
   if( sequence != -1 )
   {
      flashlightThread = modelInstance()->CreateThread();
      flashlightThread->SetSequence( sequence, 0.0f, true );
      flashlightThread->setTimeScale( 1.0f );
   }

   treads.rightForward = modelInstance()->findSequenceIndexByName( "Seq02_Right_Tread" );
   treads.leftForward  = modelInstance()->findSequenceIndexByName( "Seq03_Left_Tread" );
   sequence = modelInstance()->findSequenceIndexByName( "Seq04_Read_Tread" );
   treads.rightReverse = modelInstance()->findSequenceIndexByName( "Seq04_Right_Rev" );
   treads.leftReverse  = modelInstance()->findSequenceIndexByName( "Seq05_Left_Rev" );
   treads.standing         = modelInstance()->findSequenceIndexByName( "Seq06_stand" );
   if( sequence == -1 )
      sequence = modelInstance()->findSequenceIndexByName( "Seq01_Tread" );

   if( treads.rightForward != -1 && treads.leftForward != -1 && treads.rightReverse != -1
       && treads.leftReverse != -1 && treads.standing != -1 )
   {
      treads.usesSequences = 1;
      treads.animating = 1;

      treads.leftTread = modelInstance()->CreateThread();
      treads.leftTread->SetSequence( treads.leftForward, 0.0f, true );

      treads.rightTread = modelInstance()->CreateThread();
      treads.rightTread->SetSequence( treads.rightForward, 0.0f, true );
   }
   else if( treads.rightForward != -1 || treads.leftForward != -1 || sequence != -1 )
   {
      treads.animating = 1;

      if( treads.rightForward != -1 )
      {
         treads.rightTread = modelInstance()->CreateThread();
         treads.rightTread->setTimeScale( 1.0f );
         treads.rightTread->SetSequence( treads.rightForward, 0.0f, true );
      }

      if( treads.leftForward != -1 )
      {
         treads.animating = 1;
         treads.leftTread = modelInstance()->CreateThread();
         treads.leftTread->setTimeScale( 1.0f );
         treads.leftTread->SetSequence( treads.leftForward, 0.0f, true );
      }

      if( sequence != -1 )
      {
         treads.animating = 1;
         treads.singleTread = modelInstance()->CreateThread();
         treads.singleTread->setTimeScale( 1.0f );
         treads.singleTread->SetSequence( sequence, 0.0f, true );
      }
   }
}
