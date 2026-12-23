//
// ssFlyerMovement.cpp -- the Flyer's movement, animation and ground-navigation module, original
// the header-static series (axis first), the definition rate readers and the
// gain, the animation advance, the body-node orientation, the tick and integration, the airborne and
// ground states, and SSFlNavigation.  Its data is the navigation and gait tables,
// then the string pool (.dtb .dtf .sae body).
//
#include <grdFile.h>                 // the pool opens .dtb .dtf .sae
#include <ssControlAxisQueries.h>    // the header statics lead the module, axis first
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <flyer.h>
#include <simGame.h>
static inline bool flBitTest( const BitSet32 &v, UInt32 m ) { return v.test( m ); }
static inline bool flBitTest( UInt32 v, UInt32 m ) { return ( (const BitSet32 &) v ).test( m ); }

static inline float flClampSymmetric( float v, float lim )
{
   // `v >= lim ? lim : ( -lim < v ? v : -lim )`, in the order the compares are made.
   if( v >= lim )
      return lim;
   if( -lim >= v )
      return -lim;
   return v;
}
#define FL_QUANTISE_ANGLE16( dst, radians ) \
   { \
      float t = (float) ( ( (radians) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) ); \
      (dst) = (Int32) ( ( t > 1.0f ? t - (Int32) t \
                                   : t < -1.0f ? t - ( (Int32) t - 1 ) \
                                               : t ) * 65534.0f + 0.5f ); \
   }

// The navigation state (nav.state) picks the update:
//     0: updateGroundNavigationState;
//     1: the destination (nav.effective) is first set to the flyer's own position, then
//        updateGroundNavigationState;
//     2: selectGaitFromGroundSlope;  any other state does nothing here.
// Then the three navigation outputs nav.axisX / axisY / axisZ are clamped to [-1, 1], and each gets a
// random jitter subtracted:   out -= ( R * 2^-32 * ( noise - 0 ) + 0 ) + 0.5 * noise
// with noise = pitchNoise / rollNoise / yawNoise and R the next word of the game generator.
static inline float flClampUnit( float v )
{
   return !( v < 1.0f ) ? 1.0f : !( v > -1.0f ) ? -1.0f : v;
}
#define FL_NAV_JITTER( axis, noiseMember )                                                                     \
   {                                                                                                           \
      float noise = ( noiseMember );                                                                           \
      float span = noise - 0.0f;                                                                               \
      ( axis ) = (float) ( (long double) ( axis )                                                              \
                           - ( ( (long double) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F * span + 0.0f ) \
                               + 0.5f * ( noiseMember ) ) );                                                   \
   }
#include <flyerNavigation.h>
class Vehicle;
#include <simCameraOrbit.h>
extern const Int32 flPodCodes[ 4 ];
extern const Int32 flCtlCodes[ 4 ];

// The node-instance table and shape pointer are protected in this tree (see flyer.cpp).
class SSFlBodyInstanceAccess : public TS::ShapeInstance
{
public:
   static TS::Shape *shape( TS::ShapeInstance *i )
   {
      return (TS::Shape *) ( (SSFlBodyInstanceAccess *) i )->fpShape;
   }
};

// ShapeObjectInstance::fObject is a public reference; the object's offset is Shape::Object::fObjectOffset.
static inline float flObjectOffsetZ( TS::ObjectInstance *o )
{
   return ( (TS::ShapeInstance::ShapeObjectInstance *) o )->fObject.fObjectOffset.z;
}
#include <ssAreaDetach.h>
#include <ssLocoTick.h>
#include <ssRandomScale.h>
#define SSFM_NO_GROUND_BITS       0x46fa0000UL   // 32000.0f, stored as an integer move

// The instance's node list and shape pointer are protected in this tree, so the readers reach them
// through a derived-type bridge, as ssShapeHolder.cpp does.
class SSFlInstanceAccess : public TS::ShapeInstance
{
public:
   static TS::ObjectInstance *firstObjectOfFirstNode( TS::ShapeInstance *i )
   {
      return ( (SSFlInstanceAccess *) i )->fNodeInstanceList[ 0 ]->fObjectList[ 0 ];
   }
   static NodeInstance *nodeInstance( TS::ShapeInstance *i, Int32 node )
   {
      return ( (SSFlInstanceAccess *) i )->fNodeInstanceList[ node ];
   }
   static TS::Shape *shape( TS::ShapeInstance *i )
   {
      return (TS::Shape *) ( (SSFlInstanceAccess *) i )->fpShape;
   }
};
extern Random ssGameRandom;
extern "C" float __cdecl m_asm_dot2( const Point2F *a, const Point2F *b );
extern "C" float __cdecl m_asm_dot3( const Point3F *a, const Point3F *b );
enum { SSFL_WALK_PROBE_MASK = 6, SSFL_WALK_PROBE_DETAIL = 3, SSFL_WALK_CONTAINER_ID = 7 };
static inline const Int32 &flMax( const Int32 &a, const Int32 &b ) { return ( a > b ) ? a : b; }

// The navigation tables, (the throttle fraction by [command mode][range band]) and (the climb
// scale by command mode); Flyer::updateGroundNavigationState reads them.
extern const float gFlThrottle[ 3 ][ 4 ] = { { 0.05f, 0.5f, 0.5f,  0.5f },
                                             { 0.05f, 0.6f, 0.75f, 0.75f },
                                             { 0.1f,  0.6f, 1.0f,  1.0f } };
extern const float gFlClimbScale[ 3 ]    = { 0.6f, 0.8f, 1.0f };

// The gait tables, (three floats, the per-gait scale) and (three rows of four ints, the per-gait rate by clearance column).
static const float gFlGaitScale[ 3 ]    = { 1.0f, 2.0f, 4.0f };
extern const Int32 gFlDescentRate[ 3 ][ 4 ] = { { -5, -10, -25, -50 }, { -10, -20, -50, -100 }, { -10, -20, -50, -100 } };
enum
{
   SSFM_ROOT_CONTAINER_ID = 7,
   SSFM_LOS_MASK          = 6,
   SSFM_LOS_DETAIL        = 3
};
#define SSFM_NO_GROUND_BITS       0x46fa0000UL   // 32000.0f, stored as an integer move


extern Random ssAreaRandom;

// The four tiny helpers buildOrientationFromCosine calls: three readers of the flyer
// definition's rotation rates and the gain.
//   ->pitchRate  (FlyerRot arg1, radians per unit input)
//   ->rollRate    (arg2)
//   ->yawRate     (arg3)
//   ( x, limit ):  x < -1 -> -limit;  x > 1 -> limit;  else x * limit
//@WRITTEN 0x0043c520 Flyer::definitionPitchRate
float Flyer::definitionPitchRate()
{
   return definition()->pitchRate;
}

//@WRITTEN 0x0043c530 Flyer::definitionRollRate
float Flyer::definitionRollRate()
{
   return definition()->rollRate;
}

//@WRITTEN 0x0043c540 Flyer::definitionYawRate
float Flyer::definitionYawRate()
{
   return definition()->yawRate;
}

//@WRITTEN 0x0043c550 Flyer::controlGain
float Flyer::controlGain( float x, float limit )
{
   if( x < -1.0f )
      return -limit;
   if( x > 1.0f )
      return limit;
   return x * limit;
}

// Pick the directional animation's playback rate from the ground clearance, then advance
// the single thread by the tick.  Exactly 15.0f takes the negative arm.
//@WRITTEN 0x0043c590 Flyer::advanceAnimationDirectional
void Flyer::advanceAnimationDirectional()
{
   if( groundClearance < 15.0f )
      loadThread->setTimeScale( 2.0f );
   else
      loadThread->setTimeScale( -2.0f );

   loadThread->AdvanceTime( tickDt );
}

// Advance every extra thread (the count is re-read from the definition each trip).
//@WRITTEN 0x0043c5d8 Flyer::advanceExtraAnimationThreads
void Flyer::advanceExtraAnimationThreads()
{
   if( soundOn == 0 )
      return;

   Int32 i = 0;
   TS::ShapeInstance::Thread **arr = &podThreads[ 0 ];

   while( i < definition()->podCount )
   {
      if( *arr != 0 )
         (*arr)->AdvanceTime( tickDt );
      i++;
      arr++;
   }
}

// Per-subsystem health ratios (current / max, 1.0 when the entry is absent) into the
// pitch/roll noise and the overall health factor.
//@WRITTEN 0x0043c61c Flyer::computeSubsystemHealthRatios
void Flyer::computeSubsystemHealthRatios()
{
   float r0, r1, r2, r3;

   if( podEntries[ 0 ] )
      r0 = podEntries[ 0 ]->curHits / podEntries[ 0 ]->maxHits;
   else
      r0 = 1.0f;
   if( podEntries[ 1 ] )
      r1 = podEntries[ 1 ]->curHits / podEntries[ 1 ]->maxHits;
   else
      r1 = 1.0f;
   if( podEntries[ 2 ] )
      r2 = podEntries[ 2 ]->curHits / podEntries[ 2 ]->maxHits;
   else
      r2 = 1.0f;
   if( podEntries[ 3 ] )
      r3 = podEntries[ 3 ]->curHits / podEntries[ 3 ]->maxHits;
   else
      r3 = 1.0f;

   pitchNoise = r2 * r3 - r0 * r1;

   if( ( r2 < 0.1f && r3 < 0.1f ) || ( r0 < 0.1f && r1 < 0.1f ) )
      pitchNoise = 5.0f * pitchNoise;

   rollNoise = r0 * r2 - r1 * r3;

   if( ( r0 < 0.1f && r2 < 0.1f ) || ( r1 < 0.1f && r3 < 0.1f ) )
      rollNoise = 5.0f * rollNoise;

   healthRatioCAC = ( r0 + r2 + r1 + r3 ) * 0.25f;

   Int32 degraded = 0;
   if( r2 < 0.1f ) degraded++;
   if( r3 < 0.1f ) degraded++;
   if( r0 < 0.1f ) degraded++;
   if( r1 < 0.1f ) degraded++;

   if( degraded >= 1 )
      healthRatioCAC = 0.5f * healthRatioCAC;
   if( degraded > 1 )
      healthRatioCAC = healthRatioCAC * 0.25f;

   Damage::Component *controlRec = controlEntry;
   if( controlRec == 0 )
      return;

   float r4 = controlRec->curHits / controlRec->maxHits;

   float lower = -r4;
   float upper = r4;
   float span  = upper - lower;

   yawNoise = ( (double) (UInt32) ssAreaRandom.getInt() * SS_RANDOM_UNIT_F * span + lower ) * 0.25f * 0.25f
              + 0.75f * yawNoise;
}

// ( dst, mask, src ).  Copies three floats, then applies a sign
// pattern selected by the low bits of `mask` (a control entry's index): x is negated when bit 0 is
// clear, y is negated when bit 1 is set, z is always negated.  (The corner of the half-extent box
// that control entry `mask` sits on.)
//@WRITTEN 0x0043c880 Flyer::copyVectorWithAxisSigns
void Flyer::copyVectorWithAxisSigns( Point3F *dst, Int32 mask, const Point3F *src )
{
   *dst = *src;
   if( !( mask & 0x1 ) )
      dst->x = -1.0f * dst->x;
   if( mask & 0x2 )
      dst->y = -1.0f * dst->y;
   dst->z = -1.0f * dst->z;
}

// Re-fits the body node to the four control entries. Nothing happens unless the first entry exists, or
// when the count of destroyed entries is unchanged since last time. Otherwise the three corner points of
// the half extents (lifted by the body height where their entry is destroyed) give a plane normal, which
// is flipped to point up and normalised; with the right and forward vectors it forms bodyOrientation,
// which is then inverted in place. bodyHeightScale is the body height, or half of it unless all four
// entries are destroyed.
//@WRITTEN 0x0043c8c8 Flyer::updateBodyNodeOrientation
void Flyer::updateBodyNodeOrientation()
{
   if( ctlEntries[ 0 ] == 0 )
      return;

   Int32 destroyed = 0;
   Int32 lastDestroyed;                                         // uninitialised as in the original
   Int32 lastIntact;
   Int32 i = 0;
   for( ; i < 4; i++ )
   {
      const Damage::Component *entry = (const Damage::Component *) ctlEntries[ i ];
      if( entry->queued )
      {
         destroyed++;
         lastDestroyed = i;
      }
      else
         lastIntact = i;
   }

   if( destroyed == 0 )
      return;
   if( destroyed == destroyedEntries )
      return;

   destroyedEntries = destroyed;
   grounded = 0;

   if( bodyHeight < 0.1f )
   {
      TS::ShapeInstance::NodeInstance *ni = esShapeInstance->getNode( SSFlBodyInstanceAccess::shape( esShapeInstance )->findNode( "body" ) );
      TS::ObjectInstance *obj = ni->fObjectList[ 0 ];
      Box3F box;
      obj->getBox( esShapeInstance, box );
      const float baseZ = ( box.fMin.z + ni->fpTransform->p.z ) + flObjectOffsetZ( obj );
      bodyHeight = ( halfExtents.z + baseZ ) + 1.0f;
   }

   if( destroyed != 3 )
      lastIntact = lastDestroyed;
   const Int32 pivot = lastIntact;
   const Int32 second = pivot ^ 0x1;
   const Int32 third = pivot ^ 0x2;

   Point3F p0, p1, p2;
   copyVectorWithAxisSigns( &p0, pivot, &halfExtents );
   if( ( (const Damage::Component *) ctlEntries[ pivot ] )->queued )
      p0.z = bodyHeight + p0.z;
   copyVectorWithAxisSigns( &p1, second, &halfExtents );
   if( ( (const Damage::Component *) ctlEntries[ second ] )->queued )
      p1.z = bodyHeight + p1.z;
   copyVectorWithAxisSigns( &p2, third, &halfExtents );
   if( ( (const Damage::Component *) ctlEntries[ third ] )->queued )
      p2.z = bodyHeight + p2.z;

   Point3F normal;
   Point3F edgeA( p0.x - p1.x, p0.y - p1.y, p0.z - p1.z );
   Point3F edgeB( p1.x - p2.x, p1.y - p2.y, p1.z - p2.z );

   m_cross( edgeA, edgeB, &normal );
   if( normal.z < 0.0f )
   {
      normal.x = -1.0f * normal.x;
      normal.y = -1.0f * normal.y;
      normal.z = -1.0f * normal.z;
   }
   const float normalLength = normal.len();
   const float normalInverse = 1.0f / normalLength;
   normal.x = normalInverse * normal.x;
   normal.y = normalInverse * normal.y;
   normal.z = normalInverse * normal.z;

   Point3F right;
   Point3F forward;
   Point3F up( 0.0f, 1.0f, 0.0f );
   m_cross( up, normal, &right );
   const float rightLength = right.len();
   const float rightInverse = 1.0f / rightLength;
   right.x = rightInverse * right.x;
   right.y = rightInverse * right.y;
   right.z = rightInverse * right.z;

   m_cross( normal, right, &forward );

   bodyOrientation.setRow( 0, right );
   bodyOrientation.setRow( 1, forward );
   bodyOrientation.setRow( 2, normal );

   bodyOrientation.inverse();

   bodyHeightScale = destroyed == 4 ? bodyHeight : 0.5f * bodyHeight;
}

// Advances the movement animation; reached only from the tick's client arm, and only with its enable bit set.
//@WRITTEN 0x0043cef0 Flyer::advanceMovementAnimation
void Flyer::advanceMovementAnimation()
{
   // The elapsed time is read once and kept in a local, which the compiler spills and reads back once.
   const float elapsed = rxAgeTimer.getElapsed();

   if( rxTimeValid != 0 )
      updateAirborneMovementState();
   else
      interpolateGroundMovementState();

   advanceAnimationDirectional();
   computeSubsystemHealthRatios();

   // The test is `!( elapsed >= 2.0f )`, not `elapsed < 2.0f`: it must also enter this block when elapsed is a NaN.
   if( destructionState == 0
       && !( elapsed >= 2.0f ) )
   {
      if( ( inputGate | (signed char) inDemoPlayback ) == 0
          && orientationGate == 0 )
      {
         // Three control axes are advanced and read in this order, the first two negated. They are three
         // separate statements because each call resets its axis; the third is the yaw axis, and which of
         // the other two is which is not known.
         const float a = -ssAxisSample( firstAxis );
         const float b = -ssAxisSample( secondAxis );
         const float c =  ssAxisSample( controlAxes[ 0 ] );

         buildOrientationFromCosine( a, b, c );
      }

      stepMovementAndCaptureTransform();
   }
   else
   {
      resetMovement();
   }

   if( isLocallyOwned() )
   {
      // The horizontal speed, sqrt( vx*vx + vy*vy), the speed in the ground plane, uses the engine's fast
      // square root, not the CRT's.
      const float groundSpeedSquared = lVelocity.x * lVelocity.x + lVelocity.y * lVelocity.y;
      forwardSpeed = m_sqrtf_RealF( groundSpeedSquared );
   }

   advanceExtraAnimationThreads();
   chainLoopingSoundWhenDone();
}

// ssFmUpdateMovement's last call. The elapsed-time
// compare against 2.0f is made on the extended value getElapsed leaves in ST0 and kept as a bool
// across the calls that follow, so the timer is read at the top.
//@WRITTEN 0x0043d014 Flyer::updateVehicleAnimationState
void Flyer::updateVehicleAnimationState()
{
   const bool stale = (&rxAgeTimer)->getElapsed() > 2.0f;

   if( rxTimeValid != 0 )
      updateAirborneMovementState();
   else
      interpolateGroundMovementState();

   advanceAnimationDirectional();

   // Step or reset: step = ( destroyed == 0 && !stale && mission started && edit state clear )
   // || SimGame::isPlayback.
   if( ( destructionState == 0 && !stale
         && ssMissionStartFlag != 0
         && gSSEditEventState == 0 )
       || SimGame::isPlayback )
      stepMovementAndCaptureTransform();
   else
      resetMovement();

   advanceExtraAnimationThreads();
   chainLoopingSoundWhenDone();
}

// The per-tick movement: one straight run with a single early return. It measures the ground clearance
// with a downward ray, updates the body node orientation, and on anything but the server manager only
// animates and returns; the server arm runs physics, the onDisabled script and replication.
//@WRITTEN 0x0043d0a4 Flyer::tickMovement
void Flyer::tickMovement()
{
   // Build the ray: the position goes into fMax first, then into fMin, then fMax's z drops.
   // The query's id, type and detail are never written, so findLOS reads whatever the frame held.
   SimContainerQuery query;

   query.box.fMin = query.box.fMax = getTransform().p;
   query.box.fMax.z -= 32000.0f;
   query.mask = SSFM_LOS_MASK;

   // The root container, by well-known id. No null test: a miss faults.
   SimContainer *container = 0;
   container = findObject( manager, SSFM_ROOT_CONTAINER_ID, container );

   // Declared here so the construction lands after findObject. Its generated destructor
   // (~RVector<CollisionSurface>) runs on both exits.
   SimCollisionInfo info;

   if( container->findLOS( query, &info, SimCollisionImageQuery::High ) )
   {
      // Take surface 0's intersection point into world space with the surface list's own
      // tWorld, then publish the clearance. No count test: findLOS returning true is the
      // guarantee (operator[](0) is a bare array read).
      Point3F hit;
      CollisionSurface *surface0 = &info.surfaces[ 0 ];
      m_Point3F_TMat3F_mul( &surface0->position,
                            &info.surfaces.tWorld,
                            &hit );

      groundClearance = getTransform().p.z
                                    - hit.z
                                    - halfExtents.z;
   }
   else
   {
      // A miss stores the ray's length, 32000.0f, as an integer move.
      (UInt32 &) groundClearance = SSFM_NO_GROUND_BITS;
   }

   updateBodyNodeOrientation();

   // The server manager against the object's own: "am I on the authoritative side". A client
   // falls into the animation-only arm below and returns.
   if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
   {
      if( isLocallyOwned() )
         advanceMovementAnimation();
      else
         updateVehicleAnimationState();

      return;
   }

   computeSubsystemHealthRatios();

   // The velocity before the step, kept for the difference taken at the bottom.
   Point3F previousVelocity = lVelocity;

   // The reset arm is taken when nav.enabled and ( the mission flag is clear or the second
   // global is set ): the negation of the Tank tick's "running normally" test.
   if( nav.enabled != 0
       && ( ssMissionStartFlag == 0
            || gSSEditEventState != 0 ) )
   {
      resetMovement();
   }
   else if( destructionState == 0 )
   {
      // nav.enabled is read again here, not reused from the test above.
      if( nav.enabled != 0 )
      {
         updateMovementNavigation();

         // Three floats pushed left to right, the callee cleaning them.
         buildOrientationFromCosine(
                                         nav.axisX,
                                         nav.axisY,
                                         nav.axisZ );

         applyMovementForces( nav.throttle );
      }
      else
      {
         applyMovementForces( throttleCommand );
      }

      integrateMovementStep();
   }

   // Fires `vehicle::onDisabled` once, with two arguments, the resolved script name and the object's id string.
   if( disabledC8D != 0
       && grounded != 0
       && firedLatch == 0 )
   {
      callVehicleScript( this,
                           2,
                           (char **) &scriptOnDisabled,
                           idString );

      firedLatch = 1;
   }

   advanceAnimationDirectional();
   replicateMovementAt60Hz();

   // Publishes ( previous velocity - current velocity ) / dt: old minus new, so the triple is
   // deceleration-positive. There is no divide-by-zero guard: the constructor zeroes dt, so a first tick
   // before the time-slice gate has run divides by 0.0f.
   previousVelocity -= lVelocity;

   const float inverseDt = 1.0f
                         / tickDt;

   previousVelocity.x *= inverseDt;
   previousVelocity.y *= inverseDt;
   previousVelocity.z *= inverseDt;

   // Three integer moves, not float stores, so a signalling NaN reaches the field unquieted.
   acceleration = previousVelocity;
}

// One step of the flyer's motion: set the time slice, update the linear velocity, apply gravity unless
// a force is active, update position and rotation, and move to the transform. The new transform is then
// copied over the world transform and grounded is taken from the movement flags (which also zeroes the
// velocity and the sound when set). A position outside +-22000 in x or y re-places the flyer at a drop point.
//@WRITTEN 0x0043d378 Flyer::integrateMovementStep
void Flyer::integrateMovementStep()
{
   setTimeSlice( tickDt );
   updateLinearVelocity();

   if( !isForceActive( 1 ) )
      lVelocity.z = lVelocity.z - 9.8f * tickDt;

   updatePosition( lVelocity, &publishedTransform );
   updateRotation( &publishedTransform );

   orientationGate = 0;
   stepPosition( publishedTransform, 0.1f, 5.0f );

   publishedTransform = *(const TMat3F *) &transform;

   grounded = (bool) movementFlags.test( AtRest );
   if( grounded )
   {
      lVelocity.set();
      soundOn = 0;
   }

   if( publishedTransform.p.x < -22000.0f || publishedTransform.p.x > 22000.0f
       || publishedTransform.p.y < -22000.0f || publishedTransform.p.y > 22000.0f )
   {
      dropPointIndex = DropPointInGroup;
      chooseDropPointTransform();
   }
}

//@WRITTEN 0x0043d4d4 Flyer::stepMovementAndCaptureTransform
void Flyer::stepMovementAndCaptureTransform()
{
   setTimeSlice( tickDt );
   updateMovement( &publishedTransform );

   if( correcting )
   {
      Flyer *self = this;
      SimMessageEvent *e = new SimMessageEvent;
      e->message = 1;
      self->postCurrentEvent( e );
   }
   else
      setPosition( publishedTransform, true );

   // A locally owned flyer skips the aim stepping unless bit 4 or the demo gate is up (the Tank/Herc form).
   if( !isLocallyOwned() || aimDriven() )
   {
      aimAngles.x = tickDt * aimRate.x + aimAngles.x;
      if( ( aimRate.x > 0.0f && !( aimAngles.x < aimTarget.x ) )
          || ( aimRate.x < 0.0f && !( aimAngles.x > aimTarget.x ) ) )
      {
         aimAngles.x = aimTarget.x;
         aimRate.x = 0.0f;
      }
      {
         const float v = aimAngles.x;
         const float lim = aimLimits.x;
         aimAngles.x = flClampSymmetric( v, lim );
      }

      aimAngles.z = tickDt * aimRate.y + aimAngles.z;
      if( ( aimRate.y > 0.0f && !( aimAngles.z < aimTarget.y ) )
          || ( aimRate.y < 0.0f && !( aimAngles.z > aimTarget.y ) ) )
      {
         aimAngles.z = aimTarget.y;
         aimRate.y = 0.0f;
      }
      {
         const float v = aimAngles.z;
         const float lim = aimLimits.z;
         aimAngles.z = flClampSymmetric( v, lim );
      }
   }
}

// Hands the object's own transform back to SimMovement::setPosition by value, force set; the bool it
// answers is the function's own. Tank and Herc have twins of this.
//@WRITTEN 0x0043d758 Flyer::reapplyOwnTransform
bool Flyer::reapplyOwnTransform()
{
   return setPosition( publishedTransform, true );
}

// Three stack floats, callee-cleaned, pushed left to
// right: the pitch, roll and yaw inputs (the navigation outputs nav.axisX / axisY /
// axisZ, or the pilot's).  Each input is clamped to [-1, 1], the vehicle's own noise (pitchNoise /
// rollNoise / yawNoise) added after the clamp, run through the gain against the definition's rate for
// its axis, and scaled by the vehicle's scalar (controlInputScale).  Those three radians-per-tick are an
// EulerF; its matrix is conjugated by the vehicle's own rotation,
//          result = ( inverse( R ) * M ) * R,      R = the transform matrix,
// whose Euler angles become the angular velocity.
// inverse( R ) is RMat3F::inverse inlined: the adjoint over the determinant when the matrix is
// flagged as scaled (bit 2), else the transpose.
//@WRITTEN 0x0043d79c Flyer::buildOrientationFromCosine
void Flyer::buildOrientationFromCosine( float pitchIn, float rollIn, float yawIn )
{
   // The three parameters are modified in place; the Euler triple is built from them last.
   pitchIn = flClampUnit( pitchIn );
   rollIn  = flClampUnit( rollIn );
   yawIn   = flClampUnit( yawIn );

   pitchIn = pitchNoise + pitchIn;
   rollIn  = rollNoise + rollIn;
   yawIn   = yawNoise + yawIn;

   pitchIn = controlGain( pitchIn, definitionPitchRate() );
   rollIn  = controlGain( rollIn, definitionRollRate() );
   yawIn   = controlGain( yawIn, definitionYawRate() );

   pitchIn = controlInputScale * pitchIn;
   rollIn  = controlInputScale * rollIn;
   yawIn   = controlInputScale * yawIn;

   RMat3F delta;
   EulerF( pitchIn, rollIn, yawIn ).makeMatrix( &delta );


   RMat3F inv = *(const RMat3F *) &transform;
   inv.inverse();

   RMat3F step;
   m_mul( inv, delta, &step );
   m_mul( step, *(const RMat3F *) &transform, &delta );

   EulerF angular;
   angular.set( delta );
   setAngulerVelocity( Vector3F( angular.x, angular.y, angular.z ) );
}

//
//   * a ghost (net flag IsGhost) returns at once; so does an object whose clearance is under 2.0 with no
//     climb input (soundOn cleared first);
//   * the "up" vector is the third row of the world matrix (transform's matrix[6..8]) with its z scaled by
//     the definition's lift scale, normalised;
//   * the lift available this tick: ( (1 - t) + t * typeEntry->liftBlend ) etc. from the thrust subsystem
//     record (subsystemRates), times dt and the health ratio -- 0 when the record is unbound;
//   * the vertical velocity is advanced by the world force's z (getForce( 1 )) and floored at the
//     definition's descent limit (setLinearVelocity when the floor bites);
//   * the pilot's input is scaled by controlInputScale and turned into a target vertical speed: climb input by the
//     definition's climb limit (eased down above 30000 clearance), descent input by its descent limit;
//   * the vertical thrust is applied along the up vector (up.z >= 0.001, x/y zeroed under autopilot),
//     capped so the vertical velocity never passes the target in either direction;
//   * the horizontal part of that impulse eases the horizontal velocity toward ( horizontal / range ) of
//     the definition's maximum speed, with 0.99 damping of the velocity perpendicular to it; when the
//     impulse has no horizontal part the horizontal velocity just decays by 0.99;
//   * setLinearVelocity, soundOn = 1 (the animation gate).
//@WRITTEN 0x0043db60 Flyer::applyMovementForces
void Flyer::applyMovementForces( float input )
{
   if( isGhost() )
      return;

   if( !( groundClearance >= 2.0f || input > 0.0f ) )
   {
      soundOn = 0;
      return;
   }

   // The up vector, scaled in z, and normalised.
   // `temp` is never used: the original frame has a 12-byte slot before `up`, and Tribes'
   // Flier::dynamics carries the same unused `Point3F temp;`.
   Point3F temp;
   Point3F up;
   getTransform().getRow( 2, &up );
   up.z *= definition()->liftScale;
   up.normalize();

   // The lift this tick, from the thrust subsystem record: unloaded (speed 0), so the load term is -0.0f.
   const float thrust = subsystemRates.accelerationAt( 0.0f ) * tickDt * healthRatioCAC;

   Point3F velocity = lVelocity;
   float verticalSpeed = velocity.z;

   Point3F force;
   getForce( 1, &force );
   const float forceStep = tickDt * force.z;
   verticalSpeed = forceStep + verticalSpeed;

   if( -forceStep > thrust )
      disabledC8D = 1;

   if( verticalSpeed < definition()->maxFallVelocity )
   {
      verticalSpeed = definition()->maxFallVelocity;
      velocity.z = verticalSpeed - forceStep;
      setLinearVelocity( velocity );
   }

   input = controlInputScale * input;
   float climbLimit = definition()->maxClimbSpeed;
   if( groundClearance > 30000.0f )
      climbLimit = (float) ( ( ( 32000.0f - groundClearance ) * 0.0005L ) * climbLimit );

   const float target = !( input < 0.0f )
      ? input * climbLimit
      : -input * definition()->maxFallVelocity;
   const bool atOrAboveTarget = ( target <= verticalSpeed );

   if( fabs( (double) up.z ) < 0.001f )
      up.z = 0.001f;

   if( nav.enabled != 0 && nav.tickByte != 0 )
   {
      up.x = up.y = 0.0f;
   }

   if( up.z > 0.0f )
   {
      Point2F horizontalXY;
      horizontalXY.x = up.x;
      horizontalXY.y = up.y;

      if( !atOrAboveTarget )
      {
         if( thrust * up.z + verticalSpeed < target )
         {
            up *= thrust;
         }
         else
         {
            const float fraction = ( target - verticalSpeed ) / up.z;
            up.x = fraction * up.x;
            up.y = fraction * up.y;
            up.z = fraction * up.z;
         }
         velocity.z = up.z + velocity.z;
      }

      const float horizontal = horizontalXY.len();

      if( horizontal > 1e-05f )
      {
         float fraction = horizontal / definition()->speedRange;
         if( fraction > 1.0f )
            fraction = 1.0f;
         const float maxSpeed = fraction * definition()->maxFlightSpeed;

         Point2F direction;
         direction.x = horizontalXY.x;
         direction.y = horizontalXY.y;
         const float inverseHorizontal = 1.0f / horizontal;
         direction.x = inverseHorizontal * direction.x;
         direction.y = inverseHorizontal * direction.y;

         const float along = m_asm_dot2( &direction, (const Point2F *) &velocity );

         Point2F across;
         across.x = direction.x;
         across.y = direction.y;
         const float negAlong = -along;
         across.x = negAlong * across.x;
         across.y = negAlong * across.y;
         across.x = velocity.x + across.x;
         across.y = velocity.y + across.y;
         across.x = 0.99f * across.x;
         across.y = 0.99f * across.y;

         float accel;
         if( along * 0.99f + fraction * thrust > maxSpeed )
            accel = maxSpeed - 0.99f * along;
         else
            accel = fraction * thrust;

         velocity.x = ( 0.99f * along * direction.x + across.x ) + accel * direction.x;
         velocity.y = ( 0.99f * along * direction.y + across.y ) + accel * direction.y;
      }
      else
      {
         velocity.x = 0.99f * velocity.x;
         velocity.y = 0.99f * velocity.y;
      }

      setLinearVelocity( velocity );
      soundOn = 1;
   }
   else
      soundOn = 0;
}

// Interpolate the received linear and angular samples to the render time.
//@WRITTEN 0x0043e074 Flyer::interpolateGroundMovementState
void Flyer::interpolateGroundMovementState()
{
   if( !( objectClock > renderTime ) )
      return;

   if( clockPrev < renderTime )
   {
      const float invDt  = 1.0f / tickDt;
      const float wLater = ( renderTime - clockPrev ) * invDt;
      const float wPrev  = ( objectClock - renderTime ) * invDt;

      lVelocity.x = lVelocity.x * wLater + prevLinear.x * wPrev;
      lVelocity.y = lVelocity.y * wLater + prevLinear.y * wPrev;
      lVelocity.z = lVelocity.z * wLater + prevLinear.z * wPrev;

      Int32 gx, gy;
      if( !isLocallyOwned()
          || ( gx = inputGate, gy = (signed char) inDemoPlayback, ( gx | gy ) != 0 )
          || orientationGate != 0 )
      {
         aVelocity.x = aVelocity.x * wLater + prevAngular.x * wPrev;
         aVelocity.y = aVelocity.y * wLater + prevAngular.y * wPrev;
         aVelocity.z = aVelocity.z * wLater + prevAngular.z * wPrev;
      }
      return;
   }

   lVelocity = prevLinear;

   Int32 gx, gy;
   if( !isLocallyOwned()
       || ( gx = inputGate, gy = (signed char) inDemoPlayback, ( gx | gy ) != 0 )
       || orientationGate != 0 )
   {
      aVelocity = prevAngular;
   }
}

// The received clock becomes the "previous" clock
// (rxTimeLast), the render time and BOTH object clocks become the manager's clock now, and then, by
// which kind of ghost this is:
//   local control and orientationGate clear:  the received position goes into publishedTransform.p, the object is
//       re-placed at its own transform (setPosition, force) and its linear velocity zeroed;
//   else a plain ghost (net flag IsGhost): the received angles (rxAngles, as an EulerF) and the
//       received position build a matrix (flags |= 2), the object is placed there (force) and BOTH the
//       linear and angular velocity zeroed;
// and finally, unless it is a local-control ghost with neither bit 4 nor inDemoPlayback, the aim angles take the
// received pair (rxScaled) and their rates are zeroed.
//@WRITTEN 0x0043e240 Flyer::applyGroundedMovementSnapshot
void Flyer::applyGroundedMovementSnapshot()
{
   rxTimeLast = rxTime;
   renderTime = getManager()->getCurrentTime();
   objectClock = renderTime;
   clockPrev = renderTime;

   if( isLocallyOwned() && orientationGate == 0 )
   {
      publishedTransform.p = rxPosition;
      setPosition( publishedTransform, true );
      lVelocity.set();
   }
   else if( isGhost() )
   {
      setPosition( TMat3F( rxAngles, rxPosition ), true );
      lVelocity.set();
      aVelocity.set();
   }

   if( !isLocallyOwned() || aimDriven() )
   {
      aimAngles.x = rxScaled[ 0 ];
      aimAngles.z = rxScaled[ 1 ];
      aimRate.set();
   }
}

// (the received-state interpolator).
//
//   rxTimeValid = 0; rxCounter++;  now = the manager's clock;  dt = rxTime - rxTimeLast;
//   dt < 0.01: nothing (an unchanged or reordered packet);
//   dt > 0.6 (a long gap): the counter restarts and the object is snapped (applyGroundedMovementSnapshot);
//   otherwise the counter wraps at 300 -> 1;
//   counter 1: snap and return;  counter 2: skip the ease;  any other: ease the render time toward the
//       received clock -- d = now - renderTime; if 0.5 * dt > d then dt -= d; else if d > 0 snap
//       (counter = 1) else dt *= 0.5;
//   renderTime = now + dt;  rxTimeLast = rxTime;  invDt = 1 / dt;
//   velocity = ( received position - position ) * invDt, each component inside ( -0.1, 0.1 ) zeroed;
//   prevLinear = the received velocity (rxVelocity);
//   unless a local-control ghost with inputGate | inDemoPlayback clear and orientationGate clear, the angular velocity
//       = Euler( inverse( R ) * M( received angles ) ) * invDt   (R = the world transform);
//   unless a local-control ghost with neither bit 4 nor inDemoPlayback, the aim rates =
//       ( received aim - aim ) * invDt, with the received aim as the targets.
//@WRITTEN 0x0043e3f4 Flyer::updateAirborneMovementState
void Flyer::updateAirborneMovementState()
{
   rxTimeValid = 0;
   rxCounter++;
   const float now = getManager()->getCurrentTime();
   float dt = rxTime - rxTimeLast;

   if( dt < 0.01f )
      return;

   if( dt > 0.6f )
   {
      rxCounter = RxSnap;
      applyGroundedMovementSnapshot();
   }
   else if( rxCounter >= 300 )
      rxCounter = RxSnap;

   switch( rxCounter )
   {
      case RxSnap:
         applyGroundedMovementSnapshot();
         return;
      case RxFirstArrival:
         break;
      default:
      {
         const float behind = now - renderTime;
         if( 0.5f * dt > behind )
            dt -= behind;
         else if( behind > 0.0f )
         {
            rxCounter = RxSnap;
            applyGroundedMovementSnapshot();
         }
         else
            dt = 0.5f * dt;
      }
   }

   const float renderTime = now + dt;
   this->renderTime = renderTime;
   rxTimeLast = rxTime;
   const float inverseDt = 1.0f / dt;

   lVelocity.x = ( rxPosition.x - publishedTransform.p.x ) * inverseDt;
   lVelocity.y = ( rxPosition.y - publishedTransform.p.y ) * inverseDt;
   lVelocity.z = ( rxPosition.z - publishedTransform.p.z ) * inverseDt;

   if( lVelocity.x > -0.1f && lVelocity.x < 0.1f )
      lVelocity.x = 0.0f;
   if( lVelocity.y > -0.1f && lVelocity.y < 0.1f )
      lVelocity.y = 0.0f;
   if( lVelocity.z > -0.1f && lVelocity.z < 0.1f )
      lVelocity.z = 0.0f;

   prevLinear = rxVelocity;

   bool gateUp;
   if( !testVehicleStateByteFlag( 0x01 )
       || ( gateUp = ( inputGate | (signed char) inDemoPlayback ) != 0 )
       || orientationGate != 0 )
   {
      RMat3F inv = *(const RMat3F *) &publishedTransform;
      inv.inverse();

      RMat3F delta;
      rxAngles.makeMatrix( &delta );
      RMat3F step;
      m_mul( inv, delta, &step );
      EulerF angular;
      angular.set( step );
      angular *= inverseDt;
      setAngulerVelocity( Vector3F( angular.x, angular.y, angular.z ) );
   }

   if( !isLocallyOwned() || aimDriven() )
   {
      aimRate.x = ( rxScaled[ 0 ] - aimAngles.x ) * inverseDt;
      aimTarget.x = rxScaled[ 0 ];
      aimRate.y = ( rxScaled[ 1 ] - aimAngles.z ) * inverseDt;
      aimTarget.y = rxScaled[ 1 ];
   }
}

// The warp arm of processEvent; always answers false. The event carries a world transform. When the
// eye flag (hudAttached) is set the arm only stores the event's position as the cockpit point and
// returns. Otherwise the world transform is replaced by the event's, and on the server the position is
// raised to the terrain height plus the box's half height if it is lower, then, up to 100 times, a
// container query for vehicles in the box around the position (excluding this object) raises it 10 units
// until none is found. Then, server or not, the transform is set with force, movement reset and
// velocity zeroed; on the server the replicate stamp is backdated one second so the next pass is not
// gated, the movement is replicated, and the position mask bit is set.
//@WRITTEN 0x0043e9bc Flyer::settleVehicleOntoTerrain
bool Flyer::settleVehicleOntoTerrain( const SSFlWarpEvent *ev )
{
   if( hudAttached )
   {
      cockpitPoint = ev->transform.p;
      return false;
   }

   publishedTransform = ev->transform;

   SimManager *mgr = getManager();
   if( mgr != 0 && mgr == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      float height;
      if( getTerrainHeight( &publishedTransform.p.x, &height ) )
      {
         if( publishedTransform.p.z - height < halfExtents.z )
            publishedTransform.p.z = height + halfExtents.z;
      }

      const float probe = definition()->settleExtent;
      Point3F extent( probe, probe, probe );
      extent *= 2.0f;

      SimContainer *container = static_cast<SimContainer *>( getManager()->findObject( (SimObjectId) 7 ) );
      SimContainerQuery query;
      query.id     = getId();
      query.type   = (UInt32) -1;
      query.mask   = 0x4200;
      query.detail = 0;

      Int32 attempts = 0;
      while( attempts++ < 100 )
      {
         query.box.fMin = publishedTransform.p;
         query.box.fMin -= extent;
         query.box.fMax = publishedTransform.p;
         query.box.fMax += extent;

         SimContainerList list;
         container->findIntersections( query, &list );
         if( list.size() == 0 )
            break;
         publishedTransform.p.z += 10.0f;
      }
   }

   (void) SimMovement::setPosition( publishedTransform, true );
   resetMovement();
   setLinearVelocity( Vector3F( 0.0f, 0.0f, 0.0f ) );

   mgr = getManager();
   if( mgr != 0 && mgr == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      repl.replicateStamp = objectClock - 1.0f;
      replicateMovementAt60Hz();
      setMaskBits( NetMaskPositionReset );
   }
   return false;
}

//@WRITTEN 0x0043ec90 Flyer::updateGroundNavigationState
void Flyer::updateGroundNavigationState()
{
   // The three attitude axes are zeroed every tick before anything else; whatever the arm does not
   // write stays zero.
   nav.axisX = nav.axisY = nav.axisZ = 0.0f;
   nav.tickByte = 0;

   // The mover target's velocity, copied into a frame slot that nothing reads.
   Point3F deadCopy;
   if( nav.refMover )
      deadCopy = nav.refMover->lVelocity;
   else
      deadCopy.set( 0.0f, 0.0f, 0.0f );

   // The effective point is a local-space offset when the target is a SimMovement and a world point when it
   // is not: a mover's point goes through the mover's own matrix, every tick.
   Point3F dest;
   if( nav.refMover )
      m_mul( nav.effective, nav.refMover->getTransform(), &dest );
   else
      dest = nav.effective;

   Point3F delta = dest - getTransform().p;

   // The range is horizontal: dz is excluded from the sqrt and tested on its own in four arms.
   float squared = delta.x * delta.x + delta.y * delta.y;
   nav.range2D = m_sqrt_RealF( squared );
   nav.deltaXY = delta;

   // The band: three definition radii, four bands, first match.
   const FlyerDefinition *def = definition();
   Int32 band;
   if     ( nav.range2D < def->approachRange ) band = 0;
   else if( nav.range2D < def->secondBandRange )     band = 1;
   else if( nav.range2D < def->thirdBandRange )     band = 2;
   else                                           band = 3;

   // The change flag is computed before the store: this tick's band against last tick's.
   const bool bandChanged = ( band != nav.band );
   nav.band = band;

   const float altitude = groundClearance;
   Point2F toTarget;
   float throttle;
   SimContainer *container = 0;
   Int32 mode = nav.cmdMode;
   container = findObject( manager, SSFL_WALK_CONTAINER_ID, container );

   switch( nav.phase )
   {
   case NavPhaseReplan:
      nav.throttle = 0.0f;
      nav.turnState = SSFlNavigation::TurnFar;
      nav.announced = 0;

      nav.cruiseAltitude = nav.cmdFloat0 * 1.5f;
      if( nav.cruiseAltitude > nav.cmdFloat1 )
         nav.cruiseAltitude = ( nav.cmdFloat0 + nav.cmdFloat0 ) * 0.5f;

      if( !grounded && nav.band <= 1 )
      {
         nav.phase = NavPhaseAligned;
         return;
      }
      else
         nav.phase = NavPhaseClimb;
      // Falls through into arm 1.

   case NavPhaseClimb:
      if( altitude < nav.cruiseAltitude )
      {
         buildGroundAlignedMatrix();
         setNormalizedControlInput( definition()->maxClimbSpeed * gFlClimbScale[ mode ] );
         return;
      }
      nav.phase = NavPhaseTurning;
      // Falls through into arm 2.

   case NavPhaseTurning:
   case NavPhaseAligned:
   {
      nav.turnState = SSFlNavigation::TurnFar;
      if( nav.band == 0 )
      {
         nav.phase = NavPhaseClose;
         return;
      }

      // The unit direction to the destination, from the 2D range already computed.
      toTarget.set( delta.x, delta.y );
      toTarget *= 1.0f / nav.range2D;

      // The vehicle's own heading: row 0 for the along-track dot, row 1 normalised in the plane.
      Point3F row0;
      getTransform().getRow( 0, &row0 );
      Point3F row1;
      getTransform().getRow( 1, &row1 );
      Point2F forward = row1;
      forward.normalize();

      const float alongTrack = lVelocity.x * row0.x + lVelocity.y * row0.y;

      // THE 2/3 HYSTERESIS: phase 2 is turning, phase 3 is aligned; enter 3 only above 0.99 with the along-track
      // component effectively zero, leave it below 0.85.
      if( nav.phase == NavPhaseTurning && nav.refMover == 0
          && m_dot( toTarget, forward ) > 0.99f
          && alongTrack * alongTrack < 0.1f )
         nav.phase = NavPhaseAligned;
      else if( nav.phase == NavPhaseAligned )
      {
         if( m_dot( toTarget, forward ) < 0.85f )
            nav.phase = NavPhaseTurning;
      }
      if( bandChanged )
         nav.phase = NavPhaseTurning;

      // The obstacle probe: a segment from the vehicle to where it will be in ten seconds, against the
      // collision mask, through the container. The SimCollisionInfo is built here and destroyed at the
      // bottom of the arm.
      SimContainerQuery query;
      query.box.fMin = getTransform().p;
      query.box.fMax = lVelocity;
      query.box.fMax *= 10.0f;
      query.box.fMax += query.box.fMin;
      query.mask = SSFL_WALK_PROBE_MASK;
      SimCollisionInfo info;

      if( groundClearance < nav.cmdFloat0 )
      {
         // Below the commanded floor: climb, whatever else is true.
         setNormalizedControlInput( definition()->maxClimbSpeed * gFlClimbScale[ mode ] );
      }
      else if( delta.z > 0.0f )
      {
         // `fdivr`: the range over the throttle, not the other way round.
         const float t = nav.range2D / ( gFlThrottle[ mode ][ band ] * definition()->maxFlightSpeed );
         if( t > 1.0f )
            setNormalizedControlInput( 2.0f * delta.z / t );
      }
      else if( container->findLOS( query, &info, SimCollisionImageQuery::High ) )
      {
         // Something is in the way: climb over it.
         setNormalizedControlInput( definition()->maxClimbSpeed * gFlClimbScale[ mode ] );
      }
      else if( groundClearance > nav.cmdFloat1 && -delta.z > nav.cmdFloat1 )
      {
         // Above the commanded ceiling and the destination well below: descend (the table holds integers).
         setNormalizedControlInput( (float) gFlDescentRate[ mode ][ 2 ] );
      }
      else
      {
         setNormalizedControlInput( 0.0f );
      }


      // With the waypoint flag set the band that chooses the throttle is floored at 2.
      if( nav.cmdFlag )
      {
         throttle = gFlThrottle[ mode ][ flMax( nav.band, 2 ) ];
      }
      else
         throttle = gFlThrottle[ mode ][ nav.band ];
      throttle = definition()->maxFlightSpeed * throttle;

      // Phase 2 gets the direction vector; phase 3 does not.
      if( nav.phase == NavPhaseTurning )
         computeGroundSlope( &toTarget, throttle );
      else
         alignBodyToGroundNormal( throttle );

      return;
   }

   case NavPhaseClose:
      if( nav.cmdFlag )
      {
         nav.phase = NavPhaseWaypointHop;
         return;
      }
      if( delta.z > 0.0f )
      {
         computeGroundOrientation( nav.deltaXY );
         setNormalizedControlInput( definition()->maxClimbSpeed * gFlClimbScale[ mode ] );
         return;
      }
      if( !computeGroundOrientation( nav.deltaXY ) )
      {
         setNormalizedControlInput( 0.0f );
         return;
      }
      nav.phase = NavPhaseDescend;
      // Falls through into arm 5.

   case NavPhaseDescend:
      if( delta.z < -1.0f && altitude > 1.0f && !grounded )
      {
         computeGroundOrientation( nav.deltaXY );
         // The descent column: floor( altitude / 50 ), clamped to 0..3 (0.02 is a ten-byte pool
         // entry; the conversion is _ftol).
         Int32 column = (Int32) ( 0.02L * (long double) altitude );
         if( column < 0 )
            column = 0;
         else if( column > 3 )
            column = 3;
         setNormalizedControlInput( (float) gFlDescentRate[ mode ][ column ] );
         return;
      }
      // the dead `jmp` an else leaves behind.

      // A held nav never announces an arrival: the only read of nav.state in the function.
      else if( nav.state != 1 )
      {
         char idbuf[ 10 ];
         if( nav.refObject )
            itoa( nav.refObject->getId(), idbuf, 10 );
         else
            idbuf[ 0 ] = '\0';
         callVehicleScript( this, 3, &scriptOnArrived, idString, idbuf );
         nav.announced = 1;
         nav.phase = NavPhaseArrived;
      }
      // Falls through into arm 6 (a held nav jumps straight there).

   case NavPhaseArrived:
      if( nav.band != 0 )
      {
         nav.phase = NavPhaseReplan;
         return;
      }
      if( altitude < 1.0f )
      {
         // On the ground: full negative throttle written directly, bypassing the clamp.
         nav.throttle = -1.0f;
         nav.axisX = nav.axisY = nav.axisZ = 0.0f;
         return;
      }
      if     ( delta.z >  2.0f ) setNormalizedControlInput(  10.0f );
      else if( delta.z < -2.0f ) setNormalizedControlInput( -10.0f );
      else                       setNormalizedControlInput(   0.0f );
      computeGroundOrientation( nav.deltaXY );
      return;

   case NavPhaseWaypointHop:
   {
      if( !nav.announced )
      {
         // The overshoot test: dot( delta, velocity ) < 0, or a horizontal speed below 5.
         if( m_dot( nav.deltaXY, lVelocity ) < 0.0f
             || ( lVelocity.x * lVelocity.x + lVelocity.y * lVelocity.y ) < 25.0f )
         {
            char idbuf[ 10 ];
            if( nav.refObject )
               itoa( nav.refObject->getId(), idbuf, 10 );
            else
               idbuf[ 0 ] = '\0';
            callVehicleScript( this, 3, &scriptOnArrived, idString, idbuf );
            nav.announced = 1;

            // The hop is guarded on the set slot, not on the waypoint flag.
            if( nav.refSet )
            {
               nav.advanceToNextTargetInSet();
               return;
            }
         }
      }

      // Steer on along the velocity when it is not negligible.
      Point2F v = lVelocity;
      if( m_dot( v, v ) > 0.1f )
      {
         v.normalize();
         throttle = gFlThrottle[ mode ][ 2 ] * definition()->maxFlightSpeed;
         computeGroundSlope( &v, throttle );
      }

      if( groundClearance < nav.cmdFloat0 )
      {
         setNormalizedControlInput( definition()->maxClimbSpeed * gFlClimbScale[ mode ] );
         return;
      }
      if( delta.z > 0.0f )
      {
         const float t = nav.range2D / gFlThrottle[ mode ][ band ] * definition()->maxFlightSpeed;
         if( t > 1.0f )
            setNormalizedControlInput( 2.0f * delta.z / t );
         return;
      }
      if( groundClearance > nav.cmdFloat1 && -delta.z > groundClearance )
      {
         Int32 column = (Int32) ( 0.02L * (long double) altitude );
         if( column < 0 )
            column = 0;
         else if( column > 3 )
            column = 3;
         setNormalizedControlInput( (float) gFlDescentRate[ mode ][ column ] );
         return;
      }
      setNormalizedControlInput( 0.0f );
      return;
   }
   }
}

// Phase 2's steering toward a direction (dirXY) at a speed:
//   * as alignBodyToGroundNormal, a near-vertical forward row (z beyond +-0.9) hands over to
//     buildGroundAlignedMatrix;
//   * d = dot2( forward, dirXY );  yaw axis = ( 1 - d ) * 3, negated when dot2( side, dirXY ) > 0;
//   * d > 0.75: steer the roll toward the VELOCITY's heading (when the horizontal speed squared is over
//     0.01): roll = ( 1 - dot2( forward, v ) ) * -1.5 * 0.5, negated when dot2( side, v ) < 0, then
//     clamped against the roll limit by the side row's z;
//   * otherwise (d <= 0.75): roll = ( 1 - d ) * -3 * 0.5, negated when dot2( side, dirXY ) > 0, then the
//     same clamp;  (with d > 0.75 and a slow velocity the roll is left as it was);
//   * d < 0.25 halves the speed;  then the shared pitch tail.
//@WRITTEN 0x0043f928 Flyer::computeGroundSlope
void Flyer::computeGroundSlope( const Point2F *direction, float speed )
{
   Point3F side;
   Point3F forward;
   Point3F up;
   transform.getRow( 0, &side );
   transform.getRow( 1, &forward );
   transform.getRow( 2, &up );

   if( forward.z > 0.9f || forward.z < -0.9f )
      buildGroundAlignedMatrix();
   else
   {
      const float forwardZ = forward.z;
      forward.z = 0.0f;
      const float length = forward.len();
      const float inverseLength = 1.0f / length;
      forward.x = inverseLength * forward.x;
      forward.y = inverseLength * forward.y;
      forward.z = inverseLength * forward.z;

      const float alignment = m_dot( forward, *direction );
      nav.axisZ = ( 1.0f - alignment ) * 3.0f;
      if( m_dot( side, *direction ) > 0.0f )
         nav.axisZ = -1.0f * nav.axisZ;

      if( alignment > 0.75f )
      {
         Point2F velocity = lVelocity;
         if( m_dot( velocity, velocity ) > 0.01 )
         {
            velocity.normalize();
            const float velocityAlignment = m_dot( forward, velocity );
            nav.axisY = ( 1.0f - velocityAlignment ) * -1.5f * 0.5f;
            if( m_dot( side, velocity ) < 0.0f )
               nav.axisY = -1.0f * nav.axisY;

            if( side.z > definition()->rollLimit + 0.1f )
               nav.axisY = side.z - definition()->rollLimit;
            else if( side.z < -definition()->rollLimit - 0.1f )
               nav.axisY = side.z + definition()->rollLimit;
         }
      }
      else
      {
         nav.axisY = ( 1.0f - alignment ) * -3.0f * 0.5f;
         if( m_dot( side, *direction ) > 0.0f )
            nav.axisY = -1.0f * nav.axisY;

         if( definition()->rollLimit + 0.1f < side.z )
            nav.axisY = side.z - definition()->rollLimit;
         else if( -definition()->rollLimit - 0.1f > side.z )
            nav.axisY = side.z + definition()->rollLimit;
      }

      if( alignment < 0.25f )
         speed = 0.5f * speed;

      up.z = definition()->liftScale * up.z;

      if( m_dot( up, up ) > 0.01f )
      {
         const float length2 = up.len();
         const float inverseLength2 = 1.0f / length2;
         up.x = inverseLength2 * up.x;
         up.y = inverseLength2 * up.y;
         up.z = inverseLength2 * up.z;
      }

      if( speed > definition()->maxFlightSpeed )
         speed = definition()->maxFlightSpeed;
      const float fraction = ( definition()->speedRange * speed ) / definition()->maxFlightSpeed;
      nav.axisX = ( m_dot( up, forward ) - fraction ) * 3.0f;

      if( definition()->pitchLimit + 0.1f < forwardZ )
         nav.axisX = definition()->pitchLimit - forwardZ;
      else if( -definition()->pitchLimit - 0.1f > forwardZ )
         nav.axisX = -forwardZ - definition()->pitchLimit;
   }
}

// Phase 3's steering: with the body near vertical (the
// forward row's z within +-0.9) it flattens the forward row, takes the roll axis straight from the side
// row's z and the pitch axis from the shared tail; steeper than that it hands over to
// buildGroundAlignedMatrix. The roll block is guarded by a test of a constant address, always true.
//@WRITTEN 0x0043fdac Flyer::alignBodyToGroundNormal
void Flyer::alignBodyToGroundNormal( float speed )
{
   Point3F side;
   Point3F forward;
   Point3F up;
   transform.getRow( 0, &side );
   transform.getRow( 1, &forward );
   transform.getRow( 2, &up );

   if( forward.z > 0.9f || forward.z < -0.9f )
      buildGroundAlignedMatrix();
   else
   {
      const float forwardZ = forward.z;
      forward.z = 0.0f;
      const float length = forward.len();
      const float inverseLength = 1.0f / length;
      forward.x = inverseLength * forward.x;
      forward.y = inverseLength * forward.y;
      forward.z = inverseLength * forward.z;
      nav.axisY = side.z;

      // The address of the RTL's cos tested for "above zero": cannot fail, but is compiled.
#ifdef __clang__
      if( true )   // Borland: the address of cos, above zero, always true
#else
      if( cos > 0 )
#endif
#line 1538
      {
         up.z = definition()->liftScale * up.z;

         if( m_dot( up, up ) > 0.01f )
         {
            const float length2 = up.len();
            const float inverseLength2 = 1.0f / length2;
            up.x = inverseLength2 * up.x;
            up.y = inverseLength2 * up.y;
            up.z = inverseLength2 * up.z;
         }

         if( speed > definition()->maxFlightSpeed )
            speed = definition()->maxFlightSpeed;
         const float fraction = ( definition()->speedRange * speed ) / definition()->maxFlightSpeed;
         nav.axisX = ( m_dot( forward, up ) - fraction ) * 3.0f;
      }

      if( definition()->pitchLimit + 0.1f < forwardZ )
         nav.axisX = definition()->pitchLimit - forwardZ;
      else if( -definition()->pitchLimit - 0.1f > forwardZ )
         nav.axisX = -forwardZ - definition()->pitchLimit;
   }
}

// The approach to a point (deltaXY is the offset to it) as a three-state machine on nav.turnState, whose
// clock is nav.range2D. The state goes 0 to 1 when the scaled range outgrows the speed, 1 to 2 when the
// range is under 25, and 2 back to 1 when health is under 0.75.
//   far:   when twice the scale exceeds the speed there is no request; otherwise a small tilt against the
//          velocity's sign on each axis.
//   close: the offset minus the velocity, scaled by the range, the approach fraction and the pitch limit.
//   final: the velocity is eased toward 0.6 times the offset (zeroed outright when slow and nearly there)
//          and the request is the close one's.
// Any other state requests nothing. The request times dt is conjugated into the body frame as the other
// leaves do. Returns true while health is under 0.75, or when the range is under 25 and the speed is low.
//@WRITTEN 0x0043ffb4 Flyer::computeGroundOrientation
bool Flyer::computeGroundOrientation( const Point2F &deltaXY )
{
   float requestA;                                                    // NOT initialised: the default case below leaves both as the frame had them
   float requestB;

   Point2F velocity = lVelocity;
   const float speedSquared = m_asm_dot2( &velocity, &velocity );

   Point3F up;
   transform.getRow( 2, &up );

   const float scale = ( nav.range2D / definition()->approachRange ) * 30.0f + 1.0f;

   if( nav.turnState == SSFlNavigation::TurnFar )
   {
      if( scale * scale > speedSquared )
         nav.turnState = SSFlNavigation::TurnClose;
   }
   if( nav.turnState == SSFlNavigation::TurnClose )
   {
      if( nav.range2D < 25.0f )
         nav.turnState = SSFlNavigation::TurnFinal;
   }
   if( nav.turnState == SSFlNavigation::TurnFinal )
   {
      if( healthRatioCAC < 0.75f )
         nav.turnState = SSFlNavigation::TurnClose;
   }

   switch( nav.turnState )
   {
      case SSFlNavigation::TurnFar:
      {
         const float speed = m_sqrt( speedSquared );
         float inverseSpeed = 1.0f / speed;
         float tiltX, tiltY;
         if( 2.0f * scale > speed )
         {
            tiltX = tiltY = 0.0f;
         }
         else
         {
            tiltX = ( velocity.x > 0.0f ? -0.05f : 0.05f ) * definition()->pitchLimit;
            tiltY = ( velocity.y > 0.0f ? -0.05f : 0.05f ) * definition()->pitchLimit;
         }
         requestA = ( up.y - tiltY ) * 2.0f;
         requestB = ( tiltX - up.x ) * 2.0f;
         break;
      }

      case SSFlNavigation::TurnClose:
      {
         const float inverseRange = ( nav.range2D < 0.01f ) ? 0.0f : 1.0f / nav.range2D;
         float approach = ( 0.75f * nav.range2D ) / definition()->approachRange;
         if( approach > 1.0f )
            approach = 1.0f;

         Point2F toGo = deltaXY - lVelocity;

         const float cx = toGo.x * inverseRange * approach * definition()->pitchLimit;
         const float cy = toGo.y * inverseRange * approach * definition()->pitchLimit;
         requestA = ( up.y - cy ) * 3.0f;
         requestB = ( cx - up.x ) * 3.0f;
         break;
      }

      case SSFlNavigation::TurnFinal:
      {
         Point2F target = deltaXY;
         target *= 0.6f;

         const float closing = (float) ( (long double) ( nav.range2D * 15.0f ) * 0.04L );
         if( speedSquared < 0.25f && closing < 0.5f )
         {
            lVelocity.x = lVelocity.y = 0.0f;
         }
         else
         {
            lVelocity.x = 0.95f * lVelocity.x;
            lVelocity.x = 0.05f * target.x + lVelocity.x;
            lVelocity.y = 0.95f * lVelocity.y;
            lVelocity.y = 0.05f * target.y + lVelocity.y;
         }
         setLinearVelocity( lVelocity );
         nav.tickByte = 1;

         const float inverseRange = ( nav.range2D > 0.01f ) ? 1.0f / nav.range2D : 0.0f;
         float approach = nav.range2D / definition()->approachRange;
         if( approach > 1.0f )
            approach = 1.0f;

         const float cx = deltaXY.x * inverseRange * approach * definition()->pitchLimit;
         const float cy = deltaXY.y * inverseRange * approach * definition()->pitchLimit;
         requestA = ( up.y - cy ) * 3.0f;
         requestB = ( cx - up.x ) * 3.0f;
         break;
      }

      default:
         break;
   }

   EulerF request( requestA * tickDt, requestB * tickDt, 0.0f );
   EulerF angular;
   RMat3F delta, result, step;
   RMat3F rotation = (const RMat3F &) transform;
   rotation.inverse();
   request.makeMatrix( &delta );
   m_mul( (const RMat3F &) transform, delta, &step );
   m_mul( step, rotation, &result );
   angular.set( result );
   nav.axisX = angular.x / tickDt;
   nav.axisY = angular.y / tickDt;
   nav.axisZ = angular.z / tickDt;

   if( healthRatioCAC < 0.75f )
      return true;
   return nav.range2D < 25.0f && speedSquared < 15.0f;
}

// The common tail of buildGroundAlignedMatrix and computeGroundOrientation (written out in both):
// the rotation EulerF( a, b, 0 ) is conjugated by the vehicle's own rotation,
//          result = ( R * M ) * inverse( R ),      R = the transform matrix,   M = EulerF( a, b, 0 ).makeMatrix
// and the Euler angles of the result divided by the tick's dt become the navigation axes.  It is
// not a shared inline: the frames put the locals in declaration order (request, angular, delta,
// result, step, rotation), which only function-level declarations give.
//
// Damps the body's tilt:
// the rotation request is ( rowZ.y, -rowZ.x ) * dt about x and y, conjugated into the body frame and handed
// out as the navigation axes.  Returns whether the horizontal speed is under 1.0 (squared).
//@WRITTEN 0x00440880 Flyer::buildGroundAlignedMatrix
bool Flyer::buildGroundAlignedMatrix()
{
   Point3F up;
   transform.getRow( 2, &up );
   const float tiltY = up.y;
   const float tiltX = -up.x;
   EulerF request( tiltY * tickDt, tiltX * tickDt, 0.0f );
   EulerF angular;
   RMat3F delta, result, step;
   RMat3F rotation = (const RMat3F &) transform;                      // flags + the 3x3
   rotation.inverse();
   request.makeMatrix( &delta );
   m_mul( (const RMat3F &) transform, delta, &step );
   m_mul( step, rotation, &result );
   angular.set( result );
   nav.axisX = angular.x / tickDt;
   nav.axisY = angular.y / tickDt;
   nav.axisZ = angular.z / tickDt;

   Point2F horizontal = lVelocity;
   const float speedSquared = m_asm_dot2( &horizontal, &horizontal );
   return speedSquared < 1.0f;
}

// A positive request is a fraction of the definition's climb speed, clamped to 1.0f; anything else is the
// negation over the descent speed, clamped to -1.0f. Stored into nav.throttle.
//@WRITTEN 0x00440cd4 Flyer::setNormalizedControlInput
void Flyer::setNormalizedControlInput( float x )
{
   if( x > 0.0f )
   {
      nav.throttle = x / definition()->maxClimbSpeed;
      if( nav.throttle > 1.0f )
         nav.throttle = 1.0f;
   }
   else
   {
      nav.throttle = -x / definition()->maxFallVelocity;
      if( nav.throttle < -1.0f )
         nav.throttle = -1.0f;
   }
}

// Builds the ground-aligned matrix,
// then picks the descent rate for the current gait: the altitude clearance (groundClearance) * 0.02
// truncated and clamped to the column 2..3, the rate table entry [ mode*4 + column ] (ints)
// times the per-mode scale (floats 1, 2, 4) as the float handed to
// setNormalizedControlInput.  The mode is the int gaitMode.
//@WRITTEN 0x00440d5c Flyer::selectGaitFromGroundSlope
void Flyer::selectGaitFromGroundSlope()
{
   buildGroundAlignedMatrix();

   Int32 column = (Int32) ( 0.02L * (long double) groundClearance );
   if( column < 2 )
      column = 2;
   else if( column > 3 )
      column = 3;

   const Int32 mode = gaitMode;
   setNormalizedControlInput(
      (float) gFlDescentRate[ mode ][ column ] * gFlGaitScale[ mode ] );
}

//@WRITTEN 0x00440dc8 Flyer::updateMovementNavigation
void Flyer::updateMovementNavigation()
{
   if( nav.state == 0 )
      updateGroundNavigationState();
   else if( nav.state == 1 )
   {
      nav.effective = transform.p;
      updateGroundNavigationState();
   }
   else if( nav.state == 2 )
      selectGaitFromGroundSlope();

   nav.axisX = flClampUnit( nav.axisX );
   nav.axisY = flClampUnit( nav.axisY );
   nav.axisZ = flClampUnit( nav.axisZ );

   FL_NAV_JITTER( nav.axisX, pitchNoise )
   FL_NAV_JITTER( nav.axisY, rollNoise )
   FL_NAV_JITTER( nav.axisZ, yawNoise )
}

// A three-way dynamic_cast classifier: each cast is guarded by the failure of the ones before it, so
// the classification is a first match (mover, then collideable, then set). A vehicle is both a
// SimMovement and a SimCollideable, so the order matters. A set of exactly one is unwrapped by tail
// recursion on its single member. The raw point is stored unmodified in all three cases; only the
// effective point is offset, by the collideable's own position, and only when the mover cast failed.
// A set target latches the set flag and hands over to the iterator.
//@WRITTEN 0x00441014 SSFlNavigation::setTarget
void SSFlNavigation::setTarget( SimObject *object, const Point3F &pos )
{
   if( refSet != 0 )
      cmdFlag = 0;

   setRefObject( 0 );
   setRefMover( 0 );
   setRefSet( 0 );

   SimMovement    *mover = 0;
   SimCollideable *coll  = 0;
   SimSet         *set   = 0;

   if( object != 0 )
      mover = dynamic_cast<SimMovement *>( object );
   if( object != 0 && mover == 0 )
      coll = dynamic_cast<SimCollideable *>( object );
   if( object != 0 && mover == 0 && coll == 0 )
      set = dynamic_cast<SimSet *>( object );

   if( set != 0 && set->size() == 1 )
   {
      setTarget( set->front(), pos );
      return;
   }

   state = 0;
   phase = NavPhaseReplan;
   effective = ( raw = pos );

   setRefSet( set );
   setRefMover( mover );

   if( set != 0 )
   {
      cmdFlag = 1;
      advanceToNextTargetInSet();
      return;
   }

   setRefObject( object );

   if( mover == 0 && coll != 0 )
      effective += coll->getTransform().p;
}

// a cyclic iterator over the target set.  It re-derives
// `end` twice (once to reject the empty set, once after the search), because `find` is a call.
// The first member is taken when no object is current; otherwise find( data, end, current ), one
// past it, wrapping to the first at the end.  find returns `end` when the current member is not in
// the set; `++hit` then makes it end + 1, the wrap test is false, and `*hit` reads one element
// past the vector. Not guarded, as in the original.  Then the same mover / collideable split as setTarget,
// the state active, the phase re-plan, the effective point restored from the raw point, and the
// collideable's position added when the mover cast failed.
//@WRITTEN 0x0044118c SSFlNavigation::advanceToNextTargetInSet
void SSFlNavigation::advanceToNextTargetInSet()
{
   if( !( refSet == 0 || refSet->end() == refSet->begin() ) )
   {
      SimObject *next;
      if( refObject == 0 )
         next = *refSet->begin();
      else
      {
         // SimSet::find (simBase.h): its by-value obj is the stack copy whose address ::find receives.
         SimSet::iterator hit = refSet->find( refSet->begin(), refSet->end(), refObject );
         hit++;
         if( hit != refSet->end() )
            next = *hit;
         else
            next = *refSet->begin();
      }

      setRefObject( next );

      SimMovement    *mover = 0;
      SimCollideable *coll  = 0;
      if( next != 0 )
         mover = dynamic_cast<SimMovement *>( next );
      if( next != 0 && mover == 0 )
         coll = dynamic_cast<SimCollideable *>( next );

      state = 0;
      phase = NavPhaseReplan;
      effective = raw;
      setRefMover( mover );

      if( mover == 0 )
         if( coll != 0 )
            effective += coll->getTransform().p;
   }
}

// Puts the navigation state into held and the phase to re-plan. The command arm for hold is its only
// caller. It first drops the same three references setTarget opens with, in the same order (object,
// mover, set).
// stable build: the Flyer has ONE delete-notify link per object, shared by the three nav
// slots, trackedTarget, the AI task's target and the nav marker (Vehicle::releaseNotifyRef). 1.004 cleared it
// whenever one nav slot let go, so another slot (setTarget on a vehicle puts it in refObject AND refMover) or
// trackedTarget / the task kept a pointer that was never cleared when the object was deleted.
static void flNavReleaseRef( SimObject *owner, SimObject *cur, Int32 slot )
{
   static_cast<Flyer *>( owner )->releaseNotifyRef( cur, slot );
}

// Vehicle::notifyRefHeldElsewhere's Flyer half: does a nav slot other than exceptSlot point at obj.
bool ssFlyerNavHoldsRef( Vehicle *vehicle, SimObject *obj, Int32 exceptSlot )
{
   Flyer *flyer = dynamic_cast<Flyer *>( vehicle );
   if( flyer == 0 )
      return false;
   const SSFlNavigation &nav = flyer->nav;
   if( exceptSlot != Vehicle::NotifyRefFlyerObject && nav.refObject != 0 && nav.refObject == obj )
      return true;
   if( exceptSlot != Vehicle::NotifyRefFlyerMover && nav.refMover != 0 && (SimObject *) nav.refMover == obj )
      return true;
   if( exceptSlot != Vehicle::NotifyRefFlyerSet && nav.refSet != 0 && (SimObject *) nav.refSet == obj )
      return true;
   return false;
}

#line 1894
//@WRITTEN 0x004412c8 SSFlNavigation::hold
void SSFlNavigation::hold()
{
   state = 1;
   phase = NavPhaseReplan;
}

//@WRITTEN 0x004412d8 SSFlNavigation::clearTarget
void SSFlNavigation::clearTarget()
{
   setRefObject( 0 );
   setRefMover( 0 );
   setRefSet( 0 );
   state = 2;
   phase = NavPhaseReplan;
}

//@WRITTEN 0x00441304 SSFlNavigation::setRefMover
void SSFlNavigation::setRefMover( SimMovement *mover )
{
   SimMovement *const cur = refMover;
   if( cur == mover )
      return;
   if( cur != 0 )
      flNavReleaseRef( owner, cur, Vehicle::NotifyRefFlyerMover );   // stable build: was owner->clearNotify( cur )
   if( mover != 0 )
      owner->deleteNotify( mover );
   refMover = mover;
}

//@WRITTEN 0x00441334 SSFlNavigation::setRefSet
void SSFlNavigation::setRefSet( SimSet *set )
{
   SimSet *const cur = refSet;
   if( cur == set )
      return;
   if( cur != 0 )
      flNavReleaseRef( owner, cur, Vehicle::NotifyRefFlyerSet );   // stable build: was owner->clearNotify( cur )
   if( set != 0 )
      owner->deleteNotify( set );
   refSet = set;
}

// The three notified-reference setters (object, mover, set) are three copies of one routine over three
// slots. The guard is `if( slot == obj ) return;` first, before either notify call; the old value is
// cleared before the new one is registered; the slot is written last. `owner` is loaded fresh for each call.
//@WRITTEN 0x00441364 SSFlNavigation::setRefObject
void SSFlNavigation::setRefObject( SimObject *object )
{
   SimObject *const cur = refObject;
   if( cur == object )
      return;
   if( cur != 0 )
      flNavReleaseRef( owner, cur, Vehicle::NotifyRefFlyerObject );   // stable build: was owner->clearNotify( cur )
   if( object != 0 )
      owner->deleteNotify( object );
   refObject = object;
}

// The notify callback. The three arms are not copies of one arm: each clears its own slot with a raw
// store (no clearNotify, no deleteNotify) and then calls the setter for a different slot (the object
// arm none, the set arm the object setter, the mover arm the set setter first). Every arm also puts the
// state into held and the phase to re-plan.
//@WRITTEN 0x00441394 SSFlNavigation::clearMatchingNotifiedRef
void SSFlNavigation::clearMatchingNotifiedRef( SimObject *object )
{
   if( object == refObject )
   {
      state = 1;
      phase = NavPhaseReplan;
      refObject = 0;
      // stable build: setTarget on a vehicle stores it in refObject AND refMover; 1.004
      // returned here with refMover still on the freed object, and updateGroundNavigationState read its
      // lVelocity and transform every tick after (state 1 still calls it). Same raw clear as this arm's own.
      if( (SimObject *) refMover == object )
         refMover = 0;
#line 1965
      return;
   }

   if( object == refSet )
   {
      state = 1;
      phase = NavPhaseReplan;
      refSet = 0;
      setRefObject( 0 );
      return;
   }

   if( object == refMover )
   {
      setRefSet( 0 );
      state = 1;
      phase = NavPhaseReplan;
      refMover = 0;
   }
}

// 0x454 arm.  Returns true.  Code 1: no object, the point is the destination
// outright; codes 2..4: the event's object and point.  An unknown code also returns true.
//@WRITTEN 0x004413f8 Flyer::applyNavigationOrder
bool Flyer::applyNavigationOrder( const TaskCommandEvent *ev )
{
   switch( ev->taskCommand )
   {
      case TaskCommandEvent::TaskCommandPoint:
         nav.setTarget( 0, ev->targetPoint );
         break;
      case TaskCommandEvent::TaskCommandObject:
      case TaskCommandEvent::TaskCommandOrbit:
      case TaskCommandEvent::TaskCommandHeading:
         nav.setTarget( ev->taskTarget, ev->targetPoint );
         break;
   }
   return true;
}

// The vehicle-command arm; always returns false. It is a comparison tree, not a jump table, because the
// labels are single bits. Seven arms have bodies and seven more are tested and given none: each is a
// command Vehicle's own handler implements and a Flyer drops.
//@WRITTEN 0x0044142c Flyer::handleVehicleCommandCode
bool Flyer::handleVehicleCommandCode( const SSFlObjectChatterEvent *ev )
{
   switch( (UInt32) ev->command )
   {
      case SSFlyerSlots6Layout::SSFL6CmdClearNav:
         nav.clearTarget();
         break;

      case SSFlyerSlots6Layout::SSFL6CmdSetNavTarget:
      {
         if( ev->point == 0 )
         {
            nav.setTarget( manager->findObject( (SimObjectId) ev->objectId ),
                           Point3F( 0.0f, 0.0f, 0.0f ) );
         }
         else
         {
            const Point3F &point = *ev->point;
            nav.setTarget( manager->findObject( (SimObjectId) ev->objectId ), point );
         }
         break;
      }

      case SSFlyerSlots6Layout::SSFL6CmdSetMode:
         nav.cmdMode = ev->param;
         if( nav.cmdMode > 2 )
            nav.cmdMode = 2;
         else if( nav.cmdMode < 0 )
            nav.cmdMode = 0;
         break;

      case SSFlyerSlots6Layout::SSFL6CmdSetTwoScalars:
         nav.cmdFloat0 = (float) ev->value;
         nav.cmdFloat1 = (float) ev->param;
         break;

      case SSFlyerSlots6Layout::SSFL6CmdSetFlag:
         nav.cmdFlag = ( ev->param != 0 );
         break;

      case SSFlyerSlots6Layout::SSFL6CmdPatrol:
         pickPatrolDestination( ev->objectId );
         break;

      case SSFlyerSlots6Layout::SSFL6CmdHoldNav:
         nav.hold();
         break;

      // Tested by name, given no body: each is a command Vehicle's own 0x464 handler implements and a Flyer drops.  One label each
      // (the compare tree tests every value separately; sharing a label would fold 1 and 2 into a range).
      case SSFlyerSlots6Layout::SSFL6CmdIgnored01:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored02:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored08:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored04M:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored08M:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored20M:
         break;
      case SSFlyerSlots6Layout::SSFL6CmdIgnored40M:
         break;
   }
   return false;
}

// The patrol command's body, with two destinations: (a) the manager resolves the id to an object that
// is a SimSet, and the destination is its member nearest to the flyer, steered to with a zero offset;
// (b) the manager resolves nothing, and the destination is a random point 250 units from the flyer.
// The sentinel test in (a) is inverted: findNearestSetMember returns an index or -1 for none, and the
// set's element is taken only when the answer is -1 (indexing data[-1]); every found index nulls the
// target. The random branch draws three values, each converted unsigned and scaled by 2^-32, so every
// component lands in [0,1) and the direction is confined to one octant; scale = 250 / |v| (one divide,
// three multiplies, unguarded).
//@WRITTEN 0x004415c0 Flyer::pickPatrolDestination
void Flyer::pickPatrolDestination( Int32 objectId )
{
   SimObject *obj = manager->findObject( (SimObjectId) objectId );

   if( obj != 0 )
   {
      SimSet *set = dynamic_cast<SimSet *>( obj );
      if( set != 0 )
      {
         const Int32 index = findNearestSetMember( set );
         obj = index == -1 ? (*set)[ index ] : 0;
      }
      Point3F zero( 0.0f, 0.0f, 0.0f );
      nav.setTarget( obj, zero );
      return;
   }
   // Three scalars, not a Point3F: the point is built from them field by field.
   float x = (float) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F;
   float y = (float) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F;
   float z = (float) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F;

   Point3F pt;
   pt.x = x;
   pt.y = y;
   pt.z = z;
   const float len   = pt.len();
   const float scale = 250.0f / len;

   pt.x *= scale;
   pt.y *= scale;
   pt.z *= scale;

   pt += transform.p;

   nav.setTarget( 0, pt );
}
