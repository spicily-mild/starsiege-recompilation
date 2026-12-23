//
// aiManeuverFiring.cpp -- the AI task and manoeuvre cluster, part II: computeAiThrottle,
// planApproachWithLineOfSight, computeManeuverHeading, initManeuverStateDefaults,
// scanForFiringOpportunity, and the line-of-fire and firing-cone helpers they call.
// Float compares are written in the sense of the original branch, so an unordered compare takes
// the same arm.
//

#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <aiManeuverFiring.h>
#include <tank.h>
#include <ssSubsysSensor.h>
#include <grdFile.h>                 // its default-argument literals (.dtb .dtf .sae) open the unit's string pool
#include <simAction.h>
#include <ssTaskCommandEvent.h>
#include <ssVehicleOrder.h>
#include <vehicleTaskRecord.h>
#include <ssAimTracking.h>
#include <ssHercQuery.h>
#include <herc.h>

#define Abs(x)   ((x) > 0 ? (x) : (-(x)))
#include <staticBase.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 28
class Vehicle;
#define AI_STOP_DISTANCE_NONE   9999.0f             // a macro, not a `const float`, which bcc32 loads from a data word instead of storing the immediate
UInt8 gSSEditEventStateCopy     = 0;
static const Int32 SSHC_TASK_PUSH_REASON    = SSAiTaskOwner::AiTaskCyclingMembers;
static const UInt8 SSHC_TASK_PUSH_FLAG      = 0;

// The ground-plane (x, y) part of a point.
static inline Point2F flatPoint( const Point3F &p )
{
   return Point2F( p.x, p.y );
}

// The owner's turn rate at its current speed, capped at 100 degrees per second.
static inline float steeringRateLimit( Vehicle *owner )
{
   float turn = ( owner->vehicleDefinition->steeringRateBase
                  + owner->vehicleDefinition->steeringRateSlope
                    * ( ( ( owner->forwardSpeed > 0.0f ) ? owner->forwardSpeed : -owner->forwardSpeed )
                        / owner->vehicleDefinition->maxSpeed ) )
                * owner->subsystemRates.steeringRate;
   return ( turn < SS_DEGREES( 100.0 ) ) ? turn : SS_DEGREES( 100.0 );
}



// The generator, defined here and nowhere else, constructed with m_random.h's default seed.
Random ssAiManeuverRandom;

static inline Point3F *p1Pos( Vehicle *veh ) { return &veh->transform.p; }


static inline float p1ClampRange( float r )
{
   return ( r > 1e+02f ) ? 1e+02f
        : ( ( r < 1e+01f ) ? 1e+01f : r );
}

// The heading store four arms repeat: d = target - owner, then the negated atan2 of d.
inline void SSAiTaskOwner::faceTarget()
{
   Point3F d = targetBlock.target->transform.p;
   d -= profile.owner->transform.p;
   nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )
}


using namespace SSLocoTerrainCloseLayout;
struct SSLtcTransformCopy { UInt32 d[ LtcMat3Dwords ]; };
#define SS_LS_FABS( v ) ( ( v ) > 0.0f ? ( v ) : -( v ) )
static inline float floatAbs( float v )
{
   return ( v > 0.0f ) ? v : -v;
}




static inline Point3F &ptAssign( Point3F &d, const Point3F &s ) { d.x = s.x; d.y = s.y; d.z = s.z; return d; }


static inline Herc               *hercOf( Vehicle *v ) { return static_cast<Herc *>( v ); }

using namespace SSAimTrackingConst;


// A cosine clamped into acos's domain, [-1, +1].
static inline float clampUnit( float c )
{
   return ( c >= 1.0f ) ? 1.0f : ( ( c <= -1.0f ) ? -1.0f : c );
}


struct SSAiScanSide
{
   float          angle;
   SSAiProbe      probe;
   UInt8          hit;
   UInt8          seen;
   float          bestDist;
   SSAiHitRecord  last;
};


// The speed an engine can give the vehicle: its energy-derived speed, held to the definition's top speed (the vehicle inspector's
// "current / maximum top speed", ssVehicleModule.cpp, spells the same expression in place).  A function of its own here: the print
// below evaluates it with the owner held in a register across both reads.
static inline float cappedEngineSpeed( Vehicle *v )
{
   return v->subsystemRates.energyValue() > v->vehicleDefinition->maxSpeed
             ? v->vehicleDefinition->maxSpeed
             : v->subsystemRates.energyValue();
}


// updateMaintainRangeTask's pool and computeBearingToTarget's.
namespace RangeConst
{
   const UInt32 RgThreeDegrees = 0x3d567750UL;
   const UInt32 RgEyeHeight    = 0x40400000UL;
   const UInt32 BrZero         = 0x00000000UL;
   const UInt32 BrOne          = 0x3f800000UL;
   const UInt32 BrMinusOne     = 0xbf800000UL;
}


namespace TraceConst
{
   // traceLineOfFire's pool.
   const UInt32 TrMinusOne     = 0xbf800000UL;  // -1.0f
   const UInt32 TrThree        = 0x40400000UL;  //  3.0f

   // The double 0.6108652353286743 = 35 degrees, as two immediates; cos() is called on it at run time.
   const UInt32 TrThirtyFiveLo = 0x40000000UL;
   const UInt32 TrThirtyFiveHi = 0x3fe38c35UL;

   // evaluateFiringConeOverlap2D's pool.
   const UInt32 ConeEpsilon    = 0x2b8cbcccUL;  //  1e-12f
   const UInt32 ConeZero       = 0x00000000UL;  //  0.0f
   const UInt32 ConeTwo        = 0x40000000UL;  //  2.0f
   const UInt32 ConeOne        = 0x3f800000UL;  //  1.0f
   const UInt32 ConeMinusOne   = 0xbf800000UL;  // -1.0f
   const UInt32 ConeTwentyDeg  = 0x3eb2b8c2UL;  //  0.34906584f, 20 degrees
}


// The global object vector: a Vector of object pointers with no constructor in the image, so its
// initial state is .bss zero.
VectorPtr<SimObject *> gSSAiTrackedObjects;






//@WRITTEN 0x00427024 SSAiTaskOwner::SSAiTaskOwner
SSAiTaskOwner::SSAiTaskOwner()
{
   // The members' own constructors run first, as in the original: the empty ones of nav, targetBlock, stamps and weave leave only their address
   // computations (the registers the memsets below push), and the BitSet32 inside scan stores the redundant zero.
   memset( &profile, 0, sizeof profile );
   memset( &nav, 0, sizeof nav );
   memset( &targetBlock, 0, sizeof targetBlock );
   memset( &stamps, 0, sizeof stamps );
   memset( &scan, 0, sizeof scan );
   memset( &stateBlock, 0, sizeof stateBlock );
   memset( &approach, 0, sizeof approach );
   memset( &weave, 0, sizeof weave );
   memset( &flags, 0, sizeof flags );
   memset( &latches, 0, sizeof latches );

   throttle = 0.0f;
   steer = 0.0f;

   flags.active = 1;
   flags.engage = 1;
   flags.noStall = 1;

   // A no-op given the state above.
   setStateIfPermitted( 0 );

   disabled = 0;

   stamps.d4 = 0;
   stamps.bankRef.clear();
}

void SSAiTaskOwner::aimClearTaskRuntimeFields()
{
   SSAiTaskOwner *task = this;
   // --- the eleven clears, in original order ---
   task->steer    = 0.0f;
   task->throttle       = 0.0f;
   task->nav.useAltGoal      = 0;
   task->stamps.prevTaskType    = 0;
   task->stamps.reverse     = 0;
   task->stamps.pendingMode = AimNone;
   task->stamps.abortRun       = 0;
   task->stateBlock.state    = ManeuverNone;
   task->targetBlock.eventSent   = 0;
   task->targetBlock.holdHeading = 0;
   task->targetBlock.leadBlend         = 0.0f;

   // The state argument is 0; the second parameter is a UInt8.
   task->setStateIfPermitted( 0 );

   // --- the three seeds, as immediates ---
   task->nav.arriveRadius = 20.0f;
   task->latches.runtimeLatch       = 0;
   task->latches.lineOfSightLatch       = 0;
   task->scan.probeZ        = 999.0f;
   task->scan.fireZ        = 999.0f;

   // --- arm one: three task types re-enter the push helper ---
   const Int32 taskType = task->stamps.taskType;
   if( taskType == SSAiTaskOwner::AiTaskApproach || taskType == SSAiTaskOwner::AiTaskNone || taskType == SSAiTaskOwner::AiTaskCyclingMembers )
   {
      task->stamps.pushed = 1;

      // The new task type is 1 and restamp is clear: this push does not re-enter the cluster root.
      task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskSteer, 0 );
   }

   // --- arm two: the owner's own permission byte, then a value that must not already be 3 ---
   if( task->profile.owner->isCampaignSquadMate )
   {
      if( task->nav.throttleIndex != 3 )
         task->nav.throttleIndex = ThrottleHigh;
   }
}

// Zeroes the task's target fields in order, pushes the previous target (no restamp), then zeroes
// the two remaining fields.
//@WRITTEN 0x00427208 SSAiTaskOwner::clearTaskTargetAndPushPrevious
void SSAiTaskOwner::clearTaskTargetAndPushPrevious()
{
   targetBlock.target = 0;
   throttle = 0.0f;
   steer = 0.0f;
   pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );
   stateBlock.state = ManeuverNone;
   stamps.mode = AimNone;
}

// stable build (a crash with 192 AI on the TDM To Your Knees map): the owner has ONE delete-notify link to an object, shared
// by the task's targetBlock.target and the vehicle's trackedTarget (SimObjectList::pushBack dedups). 1.004
// dropped it whenever the task let go of its target, even while trackedTarget still pointed there, so the
// vehicle was no longer told when that object was deleted. The task now drops the link only when the
// vehicle does not track the object; Vehicle::setTrackedTarget does the same for the task's target.
// stable build: this covers every slot sharing the link (Vehicle::releaseNotifyRef: trackedTarget,
// the nav marker, a Flyer's nav slots), not only trackedTarget.
static void ssAiReleaseTargetNotify( Vehicle *owner, Vehicle *target )
{
   owner->releaseNotifyRef( (SimObject *) target, Vehicle::NotifyRefTask );
}

#line 251
//@WRITTEN 0x0042723c SSAiTaskOwner::setOrbitTarget
void SSAiTaskOwner::setOrbitTarget( SimObject *target, SimObjectId tag, float orbitAngle, float bias )
{

   // BitSet32::test, then that UInt32 converted to bool: two materialisations, as in the original.
   if( target->isRemoved() )
      return;

   if( targetBlock.target != 0 )
      ssAiReleaseTargetNotify( profile.owner, targetBlock.target );   // stable build: the 200-AI target crash, see the helper

   targetBlock.target = (Vehicle *) target;
   targetBlock.targetFlag = targetBlock.target->getType().test( SSTankObjectType );
   profile.owner->deleteNotify( targetBlock.target );

   nav.eventPeriod = bias;
   {
      SimManager *m = profile.owner->getManager();
      nav.nextEventTime = (float) m->getCurrentTime() + bias;
   }
   profile.owner->deleteNotify( targetBlock.target );

   targetBlock.orbitAngle = orbitAngle;
   nav.throttleIndex = ThrottleCustom;
   approach.eventPayload = tag;
   stamps.mode = AimOrbit;
   aimClearTaskRuntimeFields();
   setTaskTargetMode( ManeuverStraightIn );
   flags.active = 1;
}

// With no target the mode is forced to 0.  Otherwise the mode is stored (mode 7 also arms a 5.0f
// timer); a vehicle whose definition flag is set is forced to mode 2, and the first time it is
// farther from the target than its primary-part threshold a message is posted to the owner through
// the manager's postCurrentEvent.
//@WRITTEN 0x00427308 SSAiTaskOwner::setTaskTargetMode
void SSAiTaskOwner::setTaskTargetMode( Int32 mode )
{
   SSAiTaskOwner *task = this;

   if( task->targetBlock.target == 0 )
   {
      task->stateBlock.state = ManeuverNone;
      return;
   }
   task->stateBlock.state = mode;
   task->stateBlock.subState = 0;
   if( task->stateBlock.state == ManeuverFormation )
      task->nav.arriveRadius = 5.0f;

   if( !task->profile.owner->vehicleDefinition->isArtillery )
      return;
   task->stateBlock.state = ManeuverSnipe;
   if( task->latches.runtimeLatch != 0 )
      return;

   // The owner's distance from the target against its primary-part threshold.
   if( m_distf( task->profile.owner->getTransform().p, task->targetBlock.target->getTransform().p )
       > task->profile.owner->getPrimaryPartThreshold() )
   {
      task->latches.runtimeLatch = 1;
      SimMessageEvent *ev = new SimMessageEvent;
      ev->message = 0x13;
      ev->address.set( task->profile.owner );
      ( (SimObject *) task->profile.owner->getManager() )->postCurrentEvent( ev );
   }
}

// stable build: $AI::formationModeFix (1 = on, 0 = 1.004). The only caller is alignToTerrainHeading,
// when a formation follower comes back from the cheap out-of-scope placement (ssMissionLoco.cpp,
// ssTankLoco.cpp). If its AI was frozen inside the approach turn (mode AimHeading, the real mode
// parked in pendingMode, computeApproachHeadingForState), pendingMode was dropped here and the
// follower stayed in AimHeading with task none for good: the root only refreshes the formation goal
// and restarts the task in AimObject (setTaskTargetAndStamp). The parked mode is put back first.
Int32 gSSAiFormationModeFix = 1;

#line 319
void SSAiTaskOwner::clearTaskTargetFields()
{
   SSAiTaskOwner *task = this;
   task->steer                = 0.0f;
   task->throttle             = 0.0f;
   task->nav.useAltGoal               = 0;
   task->stamps.reverse                  = 0;
   if( gSSAiFormationModeFix && task->stamps.pendingMode != AimNone )
      task->stamps.mode = task->stamps.pendingMode;
#line 326
   task->stamps.pendingMode              = AimNone;
}

// Finds the path record ahead of the current one (greater progress, same route key) that is
// nearest to it, and the index of the vehicle of the set it was counted at.  `j` advances only for
// the set's live vehicles, `i` for every object.  The result tests the out pointer, not whether
// anything was written.
//@WRITTEN 0x00427478 SSAiTaskOwner::findNearestWaypointAhead
bool SSAiTaskOwner::findNearestWaypointAhead( SimSet *set, const FormationDefinition *path,
                                         Int32 currentRecordIndex,
                                         Int32 *outObjectIndex, Int32 *outRecordIndex )
{
   Int32 j = 0;
   float best = 1.0e31f;
   for( Int32 i = 0; i < set->size(); i++ )
   {
      SimObject *obj = (*set)[ i ];
      if( !( obj->getType() & SimVehicleObjectType ) )
         continue;
      if( obj->flags.test( 0x3 ) )
         continue;
      if( path->point[ currentRecordIndex ].y < path->point[ j ].y )
      {
         float dist = Abs( path->point[ currentRecordIndex ].y - path->point[ j ].y );
         if( j != currentRecordIndex &&
             path->point[ j ].x == path->point[ currentRecordIndex ].x &&
             dist < best )
         {
            *outObjectIndex = i;
            *outRecordIndex = j;
            best = dist;
         }
      }
      j++;
   }
   return outObjectIndex != 0;
}

// the two locals are findNearestWaypointAhead's out
// parameters, the object index and the record index. The success arm is the one taken in
// practice: that callee returns `outObjectIndex != 0`, a pointer test, so with a real pointer it
// always returns true.
//@WRITTEN 0x0042755c SSAiTaskOwner::retargetToNearestWaypoint
void SSAiTaskOwner::retargetToNearestWaypoint()
{
   SSAiTaskOwner *task = this;
   Int32 objectIndex;
   Int32 recordIndex;

   SimGroup *container = task->profile.owner->getGroup();

   if( task->findNearestWaypointAhead( container, task->targetBlock.formation,
                                   task->targetBlock.waypointIndex,
                                   &objectIndex, &recordIndex ) )
   {
      task->setTargetObject( task->targetBlock.waypointTarget,
                             &task->targetBlock.formation->point[ task->targetBlock.waypointIndex ], 0 );
      task->targetBlock.holdHeading = 0;
   }
   else
   {
      task->setTargetObject( ( *container )[ objectIndex ],
                           &Point3F( task->targetBlock.formation->point[ task->targetBlock.waypointIndex ].x,
                                     task->targetBlock.formation->point[ task->targetBlock.waypointIndex ].y
                                   - task->targetBlock.formation->point[ recordIndex ].y,
                                     0.0f ), 0 );
      task->targetBlock.holdHeading = 1;
   }
}

// A target that is not a vehicle is set as a point object at the formation slot, with target mode
// 7.  A vehicle target stores the formation, the target and the slot, retargets to the nearest
// waypoint and sets target mode 7.
//@WRITTEN 0x00427630 SSAiTaskOwner::assignAiWaypointOrPathTarget
void SSAiTaskOwner::assignAiWaypointOrPathTarget( SimObject *target,
                                     const FormationDefinition *formation, Int32 slot )
{
   if( !( target->getType() & SimVehicleObjectType ) )
   {
      setTargetObject( target, (const Point3F *) &formation->point[ slot ], 0 );
      setTaskTargetMode( ManeuverFormation );
      return;
   }

   targetBlock.formation = formation;
   targetBlock.waypointTarget = target;
   targetBlock.waypointIndex = slot;
   retargetToNearestWaypoint();
   setTaskTargetMode( ManeuverFormation );
}


// The default lead blend, a literal in the function's pool (and an immediate store); SSAimTrackingConst::kDefaultHeight, a const
// float object, is emitted into _DATA instead.
#define SS_AI_TARGET_HEIGHT 25.0f
// setAiTargetObject has two arms, chosen on the target's type flags.  With the flag set it binds
// the object, copies the local point and derives a height.  With it clear it asks the object for
// its transform with a SimObjectTransformQuery, pushes the local point through it and hands the
// world point to setAiTargetPointClearingObject instead.  The third argument is a Point3F address;
// the fourth is an opaque value stored on the task and forwarded as that function's `tag`.
//@ 0x0042769c
void SSAiTaskOwner::setTargetObject( SimObject *target, const Point3F *localPoint, Int32 payload )
{
   // Either bit set and the whole call is a no-op, including the flags store at the end.
   if( target->isRemoved() )  // SimObject::Deleted | Removed
      return;

   if( targetBlock.target != 0 )
      ssAiReleaseTargetNotify( profile.owner, targetBlock.target );   // stable build: the 200-AI target crash, see the helper

   // Cleared unconditionally, before the arm is chosen, and rewritten on the object arm only.
   targetBlock.targetFlag = 0;

   // The type word is read once.
   if( target->getType() & kTgtMaskObject )
   {
      // The object arm.

      targetBlock.target = (Vehicle *) target;

      // Re-read from the object rather than reusing the value above.
      targetBlock.targetFlag = targetBlock.target->getType().test( kTgtMaskFlag9E );

      profile.owner->deleteNotify( targetBlock.target );

      // In original order.
      targetBlock.orbitAngle   = 0.0f;
      targetBlock.leadOffset = *localPoint;

      nav.throttleIndex = ThrottleCustom;
      nav.eventPeriod = 0;
      nav.nextEventTime = 0;
      approach.eventPayload = payload;
      stamps.mode = AimObject;

      aimClearTaskRuntimeFields();

      // Point3F::operator== against a zeroed local.
      if( targetBlock.leadOffset == Point3F( 0.0f, 0.0f, 0.0f ) )
      {
         // Three arms on the target's flags; each re-reads the type word.
         if( targetBlock.target->getType() & kTgtMaskShape )
         {
            // 25.0f + shape->[0x70]->[0x04].
            targetBlock.leadBlend = SS_AI_TARGET_HEIGHT + targetBlock.target->esShapeInstance->getShape().fRadius;
         }
         else
         {
            if( targetBlock.target->getType() & kTgtMaskShape2 )
            {
               targetBlock.leadBlend = SS_AI_TARGET_HEIGHT + ( (StaticShape *) targetBlock.target )->shapeInstance->getShape().fRadius;
            }
            else
            {
               // Stored as an immediate.
               targetBlock.leadBlend = SS_AI_TARGET_HEIGHT;
            }
         }
      }
   }
   else
   {
      // The point arm: the target's transform, by a SimObjectTransformQuery.
      SSObjectTransformQuery q;
      q.type = SS_QUERY_OBJECT_TRANSFORM;
      q.tmat.identity();

      // The query goes to the target, not to this.
      if( target->processQuery( (SimQuery *) &q ) )
      {
         // m_mul( const Point3F&, const TMat3F&, Point3F* ) inlines to exactly this call.
         Point3F world;
         m_mul( *localPoint, q.tmat, &world );

         setAiTargetPointClearingObject( (const float *) &world, (void *) payload );
      }
   }

   // A join: every path except the removed-target exit reaches it.
   flags.active = 1;
}

// Ask the object for its transform; if it answers, aim the task at the object with the heading of that
// transform turned by `offset`.
// The query's matrix is left as it was: the original body only fills in the query's type.
//@ 0x00427928
void SSAiTaskOwner::setAiTargetObjectAtHeading( SimObject *object, void *payload, float offset )
{
   SSObjectTransformQuery q;
   q.type = SS_QUERY_OBJECT_TRANSFORM;
   if( object->processQuery( (SimQuery *) &q ) )
      setAiTargetObjectWithParams( payload, computeHeadingFromVector( &q.tmat ) + offset );
}

// drops the pending target ( clearNotify( owner, target ) ),
// then target = 0 ; payload = target ; heading = param ; mode = 4, and clears
// the task's runtime fields. `param` is copied as a dword.
//@WRITTEN 0x00427970 SSAiTaskOwner::setAiTargetObjectWithParams
void SSAiTaskOwner::setAiTargetObjectWithParams( void *target, float param )
{
   if( targetBlock.target != 0 )
      ssAiReleaseTargetNotify( profile.owner, targetBlock.target );   // stable build: the 200-AI target crash, see the helper

   targetBlock.target  = 0;
   approach.eventPayload = (Int32) target;
   nav.heading  = param;
   stamps.mode  = AimHeading;
   aimClearTaskRuntimeFields();
}

// The by-id front end of setTargetObject: the owner's manager resolves the id with findObject and
// the result, null included, goes on with the caller's point and payload.
//@ 0x004279b4
void SSAiTaskOwner::setTargetObjectById( SimObjectId id, const Point3F *localPoint, Int32 payload )
{
   setTargetObject( profile.owner->getManager()->findObject( id ), localPoint, payload );
}

// Drops the target object (clearNotify through the owner) and installs a target point: mode word
// and flag set to 1, the two timers zeroed, then clearTaskRuntimeFields.
//@WRITTEN 0x004279e4 SSAiTaskOwner::setAiTargetPointClearingObject
void SSAiTaskOwner::setAiTargetPointClearingObject( const float *pt, void *tag )
{
   if( targetBlock.target != 0 )
      ssAiReleaseTargetNotify( profile.owner, targetBlock.target );   // stable build: the 200-AI target crash, see the helper

   targetBlock.target = 0;
   nav.goal = *(const Point3F *) pt;
   nav.throttleIndex = ThrottleMedium;
   nav.eventPeriod = 0;
   nav.nextEventTime = 0;
   approach.eventPayload = (Int32) tag;
   stamps.mode = AimPoint;
   aimClearTaskRuntimeFields();
}

// The sibling of setAiTargetPointClearingObject: drops the pending target and installs the point
// as the goal, but also sets the throttle index and leaves the two retarget timers alone.
//@WRITTEN 0x00427a40 SSAiTaskOwner::retargetTaskToPoint
void SSAiTaskOwner::retargetTaskToPoint( const Point3F *pt, Int32 throttleIndex, Int32 payload )
{
   if( targetBlock.target != 0 )
      ssAiReleaseTargetNotify( profile.owner, targetBlock.target );   // stable build: the 200-AI target crash, see the helper

   targetBlock.target = 0;
   nav.goal = *pt;
   nav.throttleIndex = throttleIndex;
   approach.eventPayload = payload;
   stamps.mode = AimPoint;
   aimClearTaskRuntimeFields();
}

// outSpeed is the length of the owner's velocity;
// outStopDistance comes from the speed and the engine's braking rate.
// The multiply order is the original order: regrouping the product changes the last bits.
void SSAiTaskOwner::getOwnerSpeedAndClosingRate( float *outSpeed, float *outStopDistance )
{
   // The whole of the first output: the length of the owner's velocity vector.
   *outSpeed = (float) m_Point3F_lenf(
                  (const Point3F *) &this->profile.owner->lVelocity );

   SSSubsystemRateRecord *rec = &this->profile.owner->subsystemRates;

   // The engine's braking rate at this speed (the Herc throttle's inline).
   const float x = rec->engineRate( *outSpeed, false );

   if( x == 0.0f )
      *outStopDistance = AI_STOP_DISTANCE_NONE;
   else
      *outStopDistance = -( *outSpeed * *outSpeed ) / ( 2.0f * x );
}

// writes one field, the 2-D distance to the goal. Only the x
// and y of the chosen point are read: a Point3F copy here would read a third float the original
// code does not.
//@WRITTEN 0x00427b74 SSAiTaskOwner::updateDistanceToOwner
void SSAiTaskOwner::updateDistanceToOwner()
{
   SSAiTaskOwner *task = this;
   // The alternate goal wins whenever the latch is set.
   Point3F *src = task->nav.useAltGoal ? &task->nav.altGoal
                                    : &task->nav.goal;

   // Two dwords, copied twice through the frame as emitted.
   Point2F d;
   Point2F a;
   a.x = src->x;
   a.y = src->y;
   d.x = a.x;
   d.y = a.y;

   Point3F *op = &task->profile.owner->transform.p;

   // point - owner, not the other way round.
   d.x -= op->x;
   d.y -= op->y;

   // The difference is copied once more for the length.
   Point2F c;
   c.x = d.x;
   c.y = d.y;

   float sumSq = c.x * c.x + c.y * c.y;
   task->nav.goalDistance = m_sqrt_RealF( sumSq );
}

// 2D: returns the angle between the two outputs.
// outFacing is the owner's transform row 1 (x, y) normalised; outToGoal is goal - position
// in 2D, normalised.  A degenerate goal (|d|^2 < 1e-12) returns 0.0f with outToGoal unnormalised.
//@WRITTEN 0x00427bf8 SSAiTaskOwner::getNormalizedFacing2D
float SSAiTaskOwner::getNormalizedFacing2D( Point2F *outFacing, Point2F *outToGoal )
{
   SSAiTaskOwner *task = this;
   // Row 1 copied whole (three dwords), then its x, y.
   Point3F row1;
   task->profile.owner->getTransform().getRow( 1, &row1 );
   Point2F r = row1;
   outFacing->x = r.x;
   outFacing->y = r.y;
   outFacing->normalize();

   const float *pos  = (const float *) &task->profile.owner->getTransform().p;
   const float *goal = task->nav.useAltGoal ? (const float *) &task->nav.altGoal
                                            : (const float *) &task->nav.goal;
   outToGoal->x = goal[ 0 ] - pos[ 0 ];
   outToGoal->y = goal[ 1 ] - pos[ 1 ];

   // The degenerate case returns 0.
   if( IsZero( outToGoal->len() ) )
      return 0.0f;

   outToGoal->normalize();

   // Facing is argument one.
   float d = m_dot( *outFacing, *outToGoal );

   // Clamp to [-1, +1].
   d = ( d >= 1.0f ) ? 1.0f : ( ( d <= -1.0f ) ? -1.0f : d );

   // acos through the 8-byte helper, narrowed to float.
   float ang = m_acos( d );
   return ang;
}

// 2D: returns a sign, not a perp-dot: -1.0f, 0.0f or +1.0f, and the sign
// is inverted relative to the cross product (the non-positive side gives +1.0f).
// The first argument is never read; it is kept because the callers pass it and dropping it would
// change the mangled name.
//@WRITTEN 0x00427de0 perpDot2D
float perpDot2D( SSAiTaskOwner *taskOwner, float *a, float *b )
{
   taskOwner;

   // The perpendicular of b, built in the frame one component at a time: the negated y first, then x.
   Point2F perp( -b[ 1 ], b[ 0 ] );

   // m_dot's inline.  d == perp . a == b[0]*a[1] - b[1]*a[0]
   const float d = m_dot( perp, *(const Point2F *) a );

   if( d == 0.0f )
   {
      // Point2F::operator==.
      return ( *(const Point2F *) b == *(const Point2F *) a ) ? 0.0f : 1.0f;
   }

   // d < 0 gives +1.0f; d > 0 gives -1.0f.
   return ( d > 0.0f ) ? -1.0f
                       :  1.0f;
}

// 427e: a member of SSAiTaskOwner (as a free function taking the
// task, the registers of `this` and outRate came out swapped).
//@ 0x00427eec
UInt8 SSAiTaskOwner::shouldAbortAttackRun( float *outTime, float *outRate, float dt, float turnLimit,
                                           float *outAngle )
{
   Point2F facing;
   Point2F toGoal;

   *outAngle = getNormalizedFacing2D( &facing, &toGoal );

   if( *outAngle > SS_DEGREES( 100.0 ) &&
       ( profile.ordinary || shouldEngageCurrentTarget() ) )
   {
      stamps.reverse = 1;
      *outAngle -= (float) M_PI;
   }
   else
   {
      stamps.reverse = 0;
   }

   // |angle| within one degree: both outputs integer zero, return 1.
   if( !( ( ( *outAngle > 0.0f ) ? *outAngle : -*outAngle ) > SS_DEGREES( 1.0 ) ) )
   {
      *outTime = 0.0f;
      *outRate = 0.0f;
      return 1;
   }

   *outRate = perpDot2D( this, &facing.x, &toGoal.x ) * ( *outAngle / dt );

   if( ( ( *outRate > 0.0f ) ? *outRate : -*outRate ) > turnLimit )
   {
      // Clamp outRate to [-turnLimit, +turnLimit] through an integer copy of it.
      const float v = *outRate;
      *outRate = ( v >= turnLimit )
                 ? turnLimit
                 : ( ( -turnLimit >= v ) ? -turnLimit : v );

      *outTime = *outAngle / *outRate;
      *outTime = ( *outTime > 0.0f ) ? *outTime : -*outTime;
      return 0;
   }

   *outTime = dt;
   return 1;
}

// the dt argument is a float on the stack (Borland does not
// pass floats in registers).
//@WRITTEN 0x00428030 SSAiTaskOwner::computeHeadingErrorWrapped
void SSAiTaskOwner::computeHeadingErrorWrapped( UInt8 force, float dt )
{
   SSAiTaskOwner *task = this;
   // The owner's own heading, from its transform -- not the target's.
   float heading = computeHeadingFromVector( &task->profile.owner->transform );
   float err = heading - task->nav.heading;

   // The wrap: both bounds are doubles, not narrowed to float (float(-3.14159265358979) is more
   // negative than the double, which would move the branch point), while the 2*pi added and
   // subtracted is a float.
   if( err < -M_PI )
      err = SS_TWO_PI_F + err;
   else if( err > M_PI )
      err -= SS_TWO_PI_F;

   // fabs, emitted as a select; inside the one-degree dead band the body runs on the complement.
   if( !( ( ( err > 0.0f ) ? err : -err ) > SS_DEGREES( 1.0 ) ) )
   {
      if( !force )
      {
         if( task->stateBlock.state == ManeuverRam )
         {
            task->steer = 0.0f;
            return;
         }
         task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskApproach, 1 );
         return;
      }
   }

   // The rate is negated.
   float rate = -( err / dt );

   // The owner's turn capability, from its speed and its datablock.  The same chain is written
   // out in each function that uses it, as in the original.
   Vehicle *owner = task->profile.owner;
   float lim;
   float turn  = ( owner->vehicleDefinition->steeringRateBase
                   + owner->vehicleDefinition->steeringRateSlope
                     * ( ( ( owner->forwardSpeed > 0.0f ) ? owner->forwardSpeed : -owner->forwardSpeed )
                         / owner->vehicleDefinition->maxSpeed ) )
                 * owner->subsystemRates.steeringRate;

   // min against 1.7453293f == 100 degrees per second.
   lim = ( turn < SS_DEGREES( 100.0 ) ) ? turn : SS_DEGREES( 100.0 );

   // Written as `==`: the original test is true when unordered.
   if( lim == 0.0f )
   {
      task->steer = 0.0f;
   }
   else
   {
      task->steer = rate / lim;
      float v = task->steer;
      task->steer =
         ( v >= 1.0f )
            ? 1.0f
            : ( ( v <= -1.0f ) ? -1.0f : v );
   }

   if( task->stateBlock.state != ManeuverRam )
      task->throttle = 0.0f;
}

// not a predicate; it returns nothing and its only effect is
// the two steering outputs.
void SSAiTaskOwner::shouldAbortAttackRun( float dt )
{
   SSAiTaskOwner *task = this;
   // Two 2-float slots, not Point3Fs.
   Point2F fb, fa;
   float err = task->getNormalizedFacing2D( &fb, &fa );

   // Above 100 degrees the run may be flown reversed, and the error is re-based.
   if( err > SS_DEGREES( 100.0 ) &&
       ( task->profile.ordinary ||
         task->shouldEngageCurrentTarget() ) )
   {
      task->stamps.reverse = 1;
      err -= (float) M_PI;
   }
   else
   {
      task->stamps.reverse = 0;
   }

   // Mode 2 with neither abort nor alternate goal set gives up immediately.
   if( task->stamps.mode == AimObject && !task->stamps.abortRun && !task->nav.useAltGoal )
   {
      task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskDriveToGoal, 1 );
      return;
   }

   // fabs, then the dead-band.  The push is reached both by falling out of the dead-band test and
   // by all three latches being clear.
   if( !( ( ( err > 0.0f ) ? err : -err ) > SS_DEGREES( 1.0 ) ) ||
       ( !task->flags.active &&
         !task->stamps.abortRun &&
         !task->nav.useAltGoal ) )
   {
      task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskDriveToGoal, 1 );
      task->stamps.cooling = 0;
      return;
   }

   float rate = err / dt;

   // The perp-dot sign multiplies the steering-rate limit.
   float denom = perpDot2D( task, &fb.x, &fa.x ) * steeringRateLimit( task->profile.owner );

   // Written as `==`: the original test is true when unordered.
   if( denom == 0.0f )
   {
      task->steer = 0.0f;
   }
   else
   {
      task->steer = rate / denom;
      float v = task->steer;
      task->steer =
         ( v >= 1.0f )
            ? 1.0f
            : ( ( v <= -1.0f ) ? -1.0f : v );
   }

   if( !task->stamps.cooling && err > SS_DEGREES( 20.0 ) )
   {
      // (err - pi) / (20deg - pi) maps [20 deg, 180 deg] onto [1, 0].
      task->throttle = ( err - (float) M_PI ) / ( SS_DEGREES( 20.0 ) - (float) M_PI );

      // Squared, and the reverse latch decides the sign of the square.
      if( task->stamps.reverse )
         task->throttle = task->throttle * task->throttle;
      else
         task->throttle = -( task->throttle * task->throttle );

      float v = task->throttle;
      task->throttle =
         ( v >= 1.0f )
            ? 1.0f
            : ( ( v <= -1.0f ) ? -1.0f : v );
   }
   else
   {
      task->throttle = 0.0f;
   }
}

// Drives to the goal (cooldown, alternate goal, arrival hands over to approach); its head is the same code as updateAvoidObstacle's.
//@WRITTEN 0x00428444 ssAiUpdateAiCooldownAndRange428444
void SSAiTaskOwner::updateDriveToGoal( float dt )
{
   SSAiTaskOwner *task = this;
   task->stamps.abortRun = 0;

   // The cooldown.  Two seconds after the stamp the latch clears and the task
   // continues; before that the two steering outputs are zeroed and the tick ends.
   if( task->stamps.cooling )
   {
      if( !( task->profile.owner->getManager()->getCurrentTime() - task->stamps.coolStamp < 2.0f ) )
      {
         task->stamps.cooling = 0;
      }
      else
      {
         task->throttle = 0.0f;
         task->steer    = 0.0f;
         return;
      }
   }

   // While the alternate goal is in use, drop it as soon as the owner has passed it: the test is
   // the dot of the owner's forward row against the goal-minus-owner vector.
   if( task->nav.useAltGoal )
   {
      Point3F fwd;
      task->profile.owner->transform.getRow( 1, &fwd );
      if( task->stamps.reverse )
         fwd *= -1.0f;

      Point3F d = task->nav.altGoal;
      d -= task->profile.owner->transform.p;

      if( !( m_dot( fwd, d ) > 0.0f ) )
      {
         task->nav.useAltGoal = 0;
         task->updateDistanceToOwner();
      }
   }

   // The second out-parameter is a stopping distance.
   float speed, stopDist;
   task->getOwnerSpeedAndClosingRate( &speed, &stopDist );

   // Only while the primary goal is in use.
   if( !task->nav.useAltGoal )
   {
      // Reached unless the owner is both beyond its stopping distance and beyond its arrival radius.
      if( !( task->nav.goalDistance > stopDist &&
             task->nav.goalDistance > task->nav.arriveRadius ) )
      {
         // In mode 2 a moving target defers the range push; a stationary one does not.
         // types.h IsZero( RealF ) on the target's speed.
         if( task->stamps.mode != AimObject ||
             IsZero( (float) m_Point3F_lenf(
                        (const Point3F *) &task->targetBlock.target->lVelocity ) ) )
         {
            task->approach.approachDistance = task->nav.goalDistance;
            task->approach.approachGain = task->throttle;
            task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskApproach, 1 );
            return;
         }
      }
   }

   // planApproachWithLineOfSight unconditionally.
   if( !task->stamps.stamped )
   {
      if( task->planApproachWithLineOfSight( stopDist ) )
      {
         if( task->scan.scanFlags.test( ScanForwardLineOfSight ) )
         {
            task->scanForFiringOpportunity();
            return;
         }
         task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskAvoidObstacle, 1 );
         return;
      }
   }

   // Time to the goal at the current speed; a stationary owner never gets there.
   float timeToGoal = ( speed == 0.0f ) ? 1e+31f : task->nav.goalDistance / speed;

   Int32 idx = task->nav.throttleIndex;

   // A stalled task skips the attack run and takes only the tail.
   if( !task->targetBlock.stalled )
   {
      // shouldAbortAttackRun returns the steering error (outA), the threshold it used
      // (outB) and the heading error (outC), and whether it raised its flag.
      float outA, outB, outC;
      float lim = steeringRateLimit( task->profile.owner );
      UInt8 r = task->shouldAbortAttackRun( &outB, &outA, dt, lim, &outC );

      // Only while the primary goal is in use: a wide heading error, or the goal inside two
      // seconds without the flag, hands over to task type 1.
      if( !task->nav.useAltGoal )
      {
         if( ( ( outC > 0.0f ) ? outC : -outC ) > SS_DEGREES( 45.0 ) || ( timeToGoal < 2.0f && !r ) )
         {
            if( task->stamps.mode != AimObject && task->flags.active )
            {
               task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskSteer, 1 );
               return;
            }
         }
      }

      task->steer = outA / lim;
      {
         float v = task->steer;
         task->steer = ( v >= 1.0f ) ? 1.0f : ( ( v <= -1.0f ) ? -1.0f : v );
      }

      if( task->stamps.mode == AimObject )
      {
         // Only outside the arrival radius, and only when not weaving.
         if( task->nav.goalDistance > task->nav.arriveRadius &&
             task->weave.weaveState == 0 )
         {
            // (|err| - 15 deg) / 75 deg, clamped to [0, 1]: the cap is scaled down
            // by the heading error and floored at the acceleration fraction.
            float u = ( ( ( outC > 0.0f ) ? outC : -outC ) - SS_DEGREES( 15.0 ) ) / SS_DEGREES( 75.0 );
            u = 1.0f - ( ( ( ( 0.0f > u ) ? 0.0f : u ) > 1.0f )
                            ? 1.0f
                            : ( ( 0.0f > u ) ? 0.0f : u ) );

            task->profile.throttleLevel[ SS_AI_THROTTLE_CAP ] *= u;
            task->profile.throttleLevel[ SS_AI_THROTTLE_CAP ] =
               ( task->profile.throttleLevel[ SS_AI_THROTTLE_CAP ] > task->profile.accelFraction )
                  ? task->profile.throttleLevel[ SS_AI_THROTTLE_CAP ] : task->profile.accelFraction;
            task->profile.throttleLevel[ SS_AI_THROTTLE_CAP_NEG ] = -task->profile.throttleLevel[ SS_AI_THROTTLE_CAP ];
         }
      }
      else
      {
         // A heading error inside the threshold, and not zigzagging: back to the first detent.
         if( !( ( ( outC > 0.0f ) ? outC : -outC ) >= outB ) && !task->flags.zigzag )
            idx = 0;
      }
   }

   // The tail.  The reverse latch picks the upper half of the eight-entry table.
   if( task->stamps.reverse )
      idx += 4;

   task->throttle = task->profile.throttleLevel[ idx ];

   if( task->flags.zigzag )
      task->computeThrottle();
}

// The second parameter is never read; it is kept because
// the caller pushes it and the function pops it.  The head is the same code as
// updateDriveToGoal's head; the body steers around the obstacle in the way.
//@WRITTEN 0x004288b8 SSAiTaskOwner::updateAvoidObstacle
void SSAiTaskOwner::updateAvoidObstacle( float /* unused */ )
{
   SSAiTaskOwner *task = this;
   task->stamps.abortRun = 0;

   if( task->stamps.cooling )
   {
      if( !( task->profile.owner->getManager()->getCurrentTime() - task->stamps.coolStamp < 2.0f ) )
      {
         task->stamps.cooling = 0;
      }
      else
      {
         task->throttle = 0.0f;
         task->steer    = 0.0f;
         return;
      }
   }

   // Drop the alternate goal once the owner has passed it.
   if( task->nav.useAltGoal )
   {
      Point3F fwd;
      task->profile.owner->transform.getRow( 1, &fwd );
      if( task->stamps.reverse )
         fwd *= -1.0f;

      Point3F d = task->nav.altGoal;
      d -= task->profile.owner->transform.p;

      if( !( m_dot( fwd, d ) > 0.0f ) )
      {
         task->nav.useAltGoal = 0;
         task->updateDistanceToOwner();
      }
   }

   float speed, stopDist;
   task->getOwnerSpeedAndClosingRate( &speed, &stopDist );

   // The range push, identical in shape to the one in updateDriveToGoal.
   if( !task->nav.useAltGoal )
   {
      if( !( task->nav.goalDistance > stopDist &&
             task->nav.goalDistance > task->nav.arriveRadius ) )
      {
         // types.h IsZero( RealF ) on the target's speed.
         if( task->stamps.mode != AimObject ||
             IsZero( (float) m_Point3F_lenf(
                        (const Point3F *) &task->targetBlock.target->lVelocity ) ) )
         {
            task->approach.approachDistance = task->nav.goalDistance;
            task->approach.approachGain = task->throttle;
            task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskApproach, 1 );
            return;
         }
      }
   }

   if( task->planApproachWithLineOfSight( stopDist ) )
   {
      // Line of sight: either shoot, or steer.
      if( task->scan.scanFlags.test( ScanForwardLineOfSight ) )
      {
         task->scanForFiringOpportunity();
         return;
      }

      // The steering magnitude: (stopDistance + 10) over the steer block's divisor, capped at 1.
      float u = ( stopDist + 1e+01f )
                / task->scan.nearestHit->distance;
      u = ( u < 1.0f ) ? u : 1.0f;

      // Three-way on the steer flags.  Bit 0 turns one way, bit 1 the other, and with neither set
      // the direction comes from a full rotation into the owner's frame.
      if( task->scan.scanFlags.test( ScanLeftBlocked ) )
      {
         task->steer = -u;
      }
      else if( task->scan.scanFlags.test( ScanRightBlocked ) )
      {
         task->steer = u;
      }
      else
      {
         // Which side the struck surface faces, in the owner's frame.
         Point3F out;
         m_mul( task->scan.hitCentre.normal, (RMat3F) task->profile.owner->getInvTransform(), &out );
         task->steer = ( out.x <= 0.0f ) ? u : -u;
      }

      {
         float v = task->steer;                           // an integer reload
         task->steer =
            ( v >= 1.0f )
               ? 1.0f
               : ( ( v <= -1.0f ) ? -1.0f : v );
      }

      // The bank command is the reciprocal of the steering magnitude, and the reverse
      // latch decides both its sign and which of the two per-index tables clamps it.
      if( task->stamps.reverse )
      {
         task->throttle = -1.0f / u;
         task->throttle =
            ( task->throttle > task->profile.throttleLevel[ SS_AI_THROTTLE_REVERSE + task->nav.throttleIndex ] )
               ? task->throttle : task->profile.throttleLevel[ SS_AI_THROTTLE_REVERSE + task->nav.throttleIndex ];
      }
      else
      {
         task->throttle = 1.0f / u;
         task->throttle =
            ( task->throttle < task->profile.throttleLevel[ task->nav.throttleIndex ] )
               ? task->throttle : task->profile.throttleLevel[ task->nav.throttleIndex ];
      }

      {
         float w = task->throttle;                              // an integer reload
         task->throttle =
            ( w >= 1.0f )
               ? 1.0f
               : ( ( w <= -1.0f ) ? -1.0f : w );
      }
   }
   else
   {
      // No line of sight: fall back to the table entry for this index.
      task->steer = 0.0f;

      // Give up on the obstacle once it is behind the owner.
      Point3F fwd;
      task->profile.owner->transform.getRow( 1, &fwd );
      if( task->stamps.reverse )
         fwd *= -1.0f;

      Point3F d = task->scan.nearestHit->point;
      d -= task->profile.owner->transform.p;

      if( !( m_dot( fwd, d ) >= 0.0f ) )
      {
         task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskDriveToGoal, 1 );
         return;
      }

      Int32 i = task->nav.throttleIndex;
      if( task->stamps.reverse )
         i += 4;
      task->throttle = task->profile.throttleLevel[ i ];
      return;
   }
}

// `object` is what the probe hit; the probe is a start Point3F and an end Point3F.  Sets the
// alternate goal to a point along the probe and pushes a new task.  A member of SSAiTaskOwner
// taking the hit's SimObject, as its callers have it; the container is the typed local.
//@WRITTEN 0x00428cd4 ssAiComputeDistanceToContainerBounds
void SSAiTaskOwner::computeDistanceToContainerBounds( SimObject *object, SSAiProbe *probe )
{
   SimContainer *box = (SimContainer *) object;
   Point3F v;

   BitSet32 boxFlags = box->type;
   if( boxFlags.mask() & 2 )
   {
      // The probe direction, normalised, times 40.
      v = probe->end;
      v -= probe->start;
      v.normalizef();
      v *= 40.0f;
   }
   else
   {
      Point3F c = box->getBoxCenter();

      Point3F span = box->getBoundingBox().fMax;
      span -= box->getBoundingBox().fMin;
      float radius = span.len() * 0.5f;

      Point3F toCentre = c;
      toCentre -= probe->start;
      Point3F dir = probe->end;
      dir -= probe->start;
      float len = dir.len();

      // dir is argument one.
      float along = m_dot( dir, toCentre ) / len + radius;

      v = dir;
      v *= along / len;
   }

   nav.altGoal = v;
   nav.altGoal += probe->start;

   Point3F fwd;
   profile.owner->transform.getRow( 1, &fwd );
   if( stamps.reverse )
      fwd *= -1.0f;

   stamps.stamped = 1;

   // Already on the alternate goal, or the new point is behind: task 1, distance first.
   // Otherwise task 2, push first.  An unordered dot takes the task-2 arm.
   if( nav.useAltGoal || m_dot( v, fwd ) < 0.0f )
   {
      nav.useAltGoal = 1;
      updateDistanceToOwner();
      pushPreviousTaskTarget( SSAiTaskOwner::AiTaskSteer, 1 );
   }
   else
   {
      nav.useAltGoal = 1;
      pushPreviousTaskTarget( SSAiTaskOwner::AiTaskDriveToGoal, 1 );
      updateDistanceToOwner();
   }
}

// Writes the probe's end point as (-500 sin a, 500 cos a, height) and traces it with flag 1.
//@WRITTEN 0x0042902c traceLineOfFireAtAngle
static bool traceLineOfFireAtAngle( SSAiTaskOwner *t, SSAiProbe *probe, SSAiHitRecord *hit, float angle, void *aux )
{
   SSAiTaskOwner *task = t;
   Point3F *end = &probe->end;
   const float x = m_sin( angle ) * -5e+02f;
   const float y = m_cos( angle ) * 5e+02f;
   const float z = task->scan.fireZ;
   end->x = x;
   end->y = y;
   end->z = z;

   return task->traceLineOfFire( probe, hit, 1, aux );
}

// Two probes, left (+10 degrees, start x = -w/2) and right (-10 degrees, start x = +w/2), swept
// outward in 10-degree steps for 17 iterations.  A probe that finds nothing sends the task to the
// last object seen on that side (or the steer block's object); a probe that hits a flagged object
// twice with the distance grown by more than 48 (left) or 96 (right) sends it to that object.
// 17 clean iterations: stamp the clock and push task 6.
//@WRITTEN 0x004290bc SSAiTaskOwner::scanForFiringOpportunity
void SSAiTaskOwner::scanForFiringOpportunity()
{
   SSAiTaskOwner *task = this;
   float         leftX;
   float         leftZ;
   float         rightX;
   float         rightZ;
   SSAiScanSide  L;
   SSAiScanSide  R;
   SSAiProbe     aux;
   SSAiHitRecord hit;

   // In original order.
   L.angle = SS_DEGREES( 10.0 );
   L.hit = L.seen = 0;
   L.bestDist = 0.0f;
   leftX = -task->profile.collisionRadius * 0.5f;
   leftZ = task->scan.fireZ;
   L.probe.start.x = leftX;
   L.probe.start.y = 0.0f;
   L.probe.start.z = leftZ;

   R.angle = -SS_DEGREES( 10.0 );
   R.hit = R.seen = 0;
   R.bestDist = 0.0f;
   rightX = task->profile.collisionRadius * 0.5f;
   rightZ = task->scan.fireZ;
   R.probe.start.x = rightX;
   R.probe.start.y = 0.0f;
   R.probe.start.z = rightZ;

   for( Int32 i = 0; i < 17; ++i )
   {
      // The left probe.
      if( !traceLineOfFireAtAngle( task, &L.probe, &hit, L.angle, &aux ) )
      {
         task->computeDistanceToContainerBounds( L.hit ? L.last.object
                                                    : task->scan.nearestHit->object, &aux );
         return;
      }
      BitSet32 leftFlags = hit.object->type;
      if( ( leftFlags.mask() & 2 ) )
      {
         if( L.seen && hit.distance - L.bestDist > 48.0f )
         {
            task->computeDistanceToContainerBounds( hit.object, &aux );
            return;
         }
         L.seen = 1;
         L.bestDist = hit.distance;
      }
      L.last  = hit;
      L.hit   = 1;
      L.angle = SS_DEGREES( 10.0 ) + L.angle;

      // The right probe.
      if( !traceLineOfFireAtAngle( task, &R.probe, &hit, R.angle, &aux ) )
      {
         task->computeDistanceToContainerBounds( R.hit ? R.last.object
                                                    : task->scan.nearestHit->object, &aux );
         return;
      }
      BitSet32 rightFlags = hit.object->type;
      if( ( rightFlags.mask() & 2 ) )
      {
         if( R.seen && hit.distance - R.bestDist > 96.0f )
         {
            task->computeDistanceToContainerBounds( hit.object, &aux );
            return;
         }
         R.seen = 1;
         R.bestDist = hit.distance;
      }
      R.last  = hit;
      R.hit   = 1;
      R.angle -= SS_DEGREES( 10.0 );
   }

   // The clock, as an integer dword; then two integer zeros; then task 6, no restamp.
   task->stamps.scanStampBits = task->profile.owner->getManager()->eventQueue.currentTimeBits();
   task->throttle     = 0.0f;
   task->steer  = 0.0f;
   task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskScanFire, 0 );
}

// `owner` is the task owner's vehicle, `other` another object; positions and velocities are 2D.
// Moving the same way (dot > 0): projects the other object forward by the time the owner needs to
// close the gap and returns 1 when the owner ends within twice the datablock's range of it.
// Otherwise: 1 when the headings are within 20 degrees of head-on, else a cone test built from
// the tangent of the angle.
//@WRITTEN 0x00429344 Vehicle::evaluateFiringConeOverlap2D
bool Vehicle::evaluateFiringConeOverlap2D( Vehicle *other )
{
   using namespace TraceConst;

   Point2F pa( transform.p.x, transform.p.y );
   Point2F pb( other->transform.p.x, other->transform.p.y );
   Point2F va( lVelocity.x, lVelocity.y );
   Point2F vb( other->lVelocity.x, other->lVelocity.y );

   // va is argument one.
   const float d = m_dot( va, vb );
   if( IsZero( d ) )
      return false;

   if( d > 0.0f )
   {
      // The time the this needs to close the gap.
      const float k = m_dist( pa, pb ) / va.len();
      if( !IsZero( k ) )
      {
         // Where the other object is after k, relative to the this's own motion.
         Point2F rel = vb;
         rel -= va;
         Point2F p = rel;
         p *= k;
         p += pb;

         if( 2.0f * maneuverVehicleOf( this )->vehicleDefinition->collisionRadius > m_dist( p, pa ) )
            return true;
      }
   }
   else
   {
      // Both velocities normalised.
      Point2F na = va;
      na.normalize();
      Point2F nb = vb;
      nb.normalize();

      // Clamped, then negated.
      const float cneg = -clampUnit( m_dot( na, nb ) );

      const float ang = m_acos( cneg );
      if( ang < SS_DEGREES( 20.0 ) )
         return true;

      const float radius = 2.0f * maneuverVehicleOf( this )->vehicleDefinition->collisionRadius;
      const float h      = radius / (float) tan( (double) ang );
      const float lim    = h / cneg;

      const float tt = ( m_dist( pa, pb ) - h ) / va.len();

      Point2F w = vb;
      w *= tt;
      if( w.len() < lim )
         return true;
   }
   return false;
}

// `segment` is a start Point3F then an end Point3F, in the owner's space; `hit` is the hit record;
// `flag` is a byte; `aux` is a nullable pointer to a world start/end pair.  The segment goes to
// world space through the owner's transform (reversed: negated, and raised by the owner's height),
// and a set bend flag bends the end point.  findLOS runs on the root container with the first
// mask; with the flag set and no hit, once more at the owner's height plus 3 with a second mask.
// A hit fills the record (object, world position, distance from the owner, world normal) and
// counts only when nothing below blocks it and it lies within the trace's reach.  The query's
// `detail` is never written by the original code, and it is left unwritten here: SimContainerQuery
// has no constructor, so the same stack garbage reaches findLOS.
//@WRITTEN 0x004299f4 SSAiTaskOwner::traceLineOfFire
bool SSAiTaskOwner::traceLineOfFire( SSAiProbe *segment, SSAiHitRecord *hit, UInt8 flag, void *aux )
{
   using namespace TraceConst;

   if( this->disabled )
      return 0;

   SimCollisionInfo  info;
   SimContainerQuery q;

   q.id   = this->profile.owner->getId();
   q.type = 0xffffffffUL;
   q.mask = SSSolidObjectTypes;

   if( this->stamps.reverse )
   {
      TMat3F m = *(const TMat3F *) &this->profile.owner->transform;
      m.p.z = this->profile.collisionRadius + m.p.z;

      Point3F s = segment->start;                                 // reused for the end point
      s *= -1.0f;
      m_mul( s, m, &q.box.fMin );

      s = segment->end;
      s *= -1.0f;
      m_mul( s, m, &q.box.fMax );
   }
   else
   {
      m_mul( segment->start,
             *(const TMat3F *) &this->profile.owner->transform, &q.box.fMin );
      m_mul( segment->end,
             *(const TMat3F *) &this->profile.owner->transform, &q.box.fMax );
   }

   // The world segment, to the caller, as integer copies.
   if( aux )
   {
      ( (Point3F *) aux )[ 0 ] = q.box.fMin;
      ( (Point3F *) aux )[ 1 ] = q.box.fMax;
   }

   if( this->stamps.requestedTarget )
   {
      Point3F d = q.box.fMax;
      d -= q.box.fMin;
      const float len = m_Point3F_lenf( &d );

      Point3F c;
      m_cross( d, *this->stamps.requestedTarget, &c );
      m_cross( c, *this->stamps.requestedTarget, &d );
      m_Point3F_normalizef( &d );

      d *= len;
      q.box.fMax = q.box.fMin;
      q.box.fMax -= d;
   }

   SimContainer *root = 0;
   root = findObject( (SimManager *) this->profile.owner->getManager(),
                      (SimObjectId) 7, root );
   UInt8 r = root->findLOS( q, &info, SimCollisionImageQuery::Normal );

   if( flag && !r )
   {
      q.box.fMin.z = this->profile.owner->transform.p.z + 3.0f;
      q.box.fMax.z = q.box.fMin.z;
      q.mask = 2;
      r = root->findLOS( q, &info, SimCollisionImageQuery::Normal );
   }

   UInt8 moving;
   UInt8 blocked;

   if( r )
   {
      hit->object = info.object;

      // In the global object vector -> blocked.  Count and array re-read every trip.
      blocked = 0;
      {
         Int32 i;
         for( i = 0; i < gSSAiTrackedObjects.size(); ++i )
         {
            if( gSSAiTrackedObjects[ i ] == hit->object )
            {
               blocked = 1;
               break;
            }
         }
      }

      // A flagged object whose first surface faces up by more than cos(35 degrees).
      // The flag word is copied and the copy's low byte tested.
      if( !blocked &&
          ( BitSet32( *(const BitSet32 *) &hit->object->type ).mask() & 2 ) )
      {
         if( cos( SS_DEGREES( 35.0 ) ) < info.surfaces[ 0 ].normal.z )
            blocked = 1;
      }

      // Manoeuvre 3 hitting its own target: blocked, and `moving` left unwritten (it is
      // never read on that path).
      if( !blocked && this->stateBlock.state == ManeuverRam && hit->object == this->targetBlock.target )
      {
         blocked = 1;
      }
      else
      {
         // Moving = flag 0x200 and a speed of at least 3.
         moving = ( BitSet32( *(const BitSet32 *) &hit->object->type ).mask() & SimVehicleObjectType ) &&
                  !( m_Point3F_lenf( (const Point3F *) &( (SimMovement *) hit->object )->lVelocity )
                     < 3.0f );
      }

      if( !blocked && moving && this->targetBlock.target )
      {
         bool exempt = false;
         SimGroup *set = this->targetBlock.target->getGroup();
         if( this->targetBlock.target->getType() & SimVehicleObjectType )
            exempt = ( this->targetBlock.target->ownerClientId != 0x800 );
         if( !exempt && this->stateBlock.state == ManeuverFormation && set )
         {
            if( set->find( set->begin(), set->end(), hit->object ) != set->end() )
               blocked = 1;
         }
      }

      // A moving hit is blocked unless the cone test says the paths overlap.
      if( !blocked && moving )
         blocked = !( this->profile.owner )->evaluateFiringConeOverlap2D( (Vehicle *) hit->object );

      if( !blocked )
      {
         m_mul( info.surfaces[ 0 ].position, info.surfaces.tWorld,
                (Point3F *) &hit->point );
         hit->distance = m_distf( hit->point, this->profile.owner->transform.p );

         // Within reach -> the normal through the rotation part of tWorld (copied: flags + 9 dwords).
         if( hit->distance - this->profile.collisionRadius < this->nav.goalDistance )
         {
            m_mul( info.surfaces[ 0 ].normal, (RMat3F) info.surfaces.tWorld, &hit->normal );
            return 1;
         }
      }
   }
   return 0;
}

// Takes a float reach.  One forward probe, then a left and a right probe, each at full height
// (flag 1) or at 0.1 (flag 0) as the previous tick's blocked and probed bits dictate; the side with
// the longer free distance becomes the steer block.  Three locals are compile-time true, each
// tested once before any write; they are reproduced as locals.
//@WRITTEN 0x0042a0c0 SSAiTaskOwner::planApproachWithLineOfSight
UInt8 SSAiTaskOwner::planApproachWithLineOfSight( float reach )
{
   SSAiProbe seg;

   if( disabled )
      return 0;

   reach = ( reach > 1e+01f ) ? reach : 1e+01f;

   UInt8 sidesOn   = 1;
   UInt8 leftOn    = 1;                                           // bl
   scan.scanFlags &= ~( ScanLeftBlocked | ScanRightBlocked | ScanForwardLineOfSight );
   UInt8 forwardOn = 1;                                           // al

   if( forwardOn )
   {
      // Reach 2x on the alternate goal, 4x otherwise.
      const float reachFar = nav.useAltGoal ? 2.0f * reach : 4.0f * reach;

      scan.probeZ += 1.0f;
      if( scan.probeZ > profile.collisionRadius )
         scan.probeZ = 0.1f;

      seg.start.set( 0.0f, 0.0f, scan.probeZ );
      seg.end.set( 0.0f, reachFar, scan.probeZ );

      if( traceLineOfFire( &seg, &scan.hitCentre, 1, 0 ) )
      {
         scan.fireZ = scan.probeZ;
         scan.scanFlags |= ScanForwardLineOfSight;
         scan.nearestHit = &scan.hitCentre;
         return 1;
      }
   }

   // Which left probe: high or low, from last tick's bits.
   UInt8 leftLow  = 0;                                            // dl
   UInt8 leftHigh = 0;                                            // al
   if( leftOn )
   {
      if( scan.scanFlags.test( ScanLeftBlockedLow ) )       leftLow  = 1;
      else if( scan.scanFlags.test( ScanLeftBlockedHigh ) )  leftHigh = 1;
      else if( scan.scanFlags.test( ScanLeftHighProbed ) )  leftLow  = 1;
      else                       leftHigh = 1;
      scan.scanFlags &= ~( ScanLeftBlockedHigh | ScanLeftBlockedLow | ScanLeftHighProbed | ScanLeftLowProbed );
   }

   // The same for the right side.
   UInt8 rightLow  = 0;
   UInt8 rightHigh = 0;                                           // bl
   if( sidesOn )
   {
      if( scan.scanFlags.test( ScanRightBlockedLow ) )        rightLow  = 1;
      else if( scan.scanFlags.test( ScanRightBlockedHigh ) )   rightHigh = 1;
      else if( scan.scanFlags.test( ScanRightHighProbed ) )  rightLow  = 1;
      else                        rightHigh = 1;
      scan.scanFlags &=
         ~( ScanRightBlockedHigh | ScanRightBlockedLow | ScanRightHighProbed | ScanRightLowProbed );
   }

   // Computed and stored; nothing reads it again.
   const float span = 2.0f * profile.collisionRadius;

   if( leftHigh )
   {
      seg.start.set( -profile.collisionRadius * 0.5f, 0.0f, profile.collisionRadius );
      seg.end.set( -2.0f * profile.collisionRadius, 2.0f * reach, profile.collisionRadius );
      scan.scanFlags.set( ScanLeftHighBlocked,
         traceLineOfFire( &seg, &scan.hitLeft, 1, 0 ) );
      scan.scanFlags |= ScanLeftHighProbed;
   }
   else if( leftLow )
   {
      seg.start.set( -profile.collisionRadius * 0.5f, 0.0f, 0.1f );
      seg.end.set( -2.0f * profile.collisionRadius, 2.0f * reach, 0.1f );
      scan.scanFlags.set( ScanLeftLowBlocked,
         traceLineOfFire( &seg, &scan.hitLeft, 0, 0 ) );
      scan.scanFlags |= ScanLeftLowProbed;
   }

   if( rightHigh )
   {
      seg.start.set( profile.collisionRadius * 0.5f, 0.0f, profile.collisionRadius );
      seg.end.set( 2.0f * profile.collisionRadius, 2.0f * reach, profile.collisionRadius );
      scan.scanFlags.set( ScanRightHighBlocked,
         traceLineOfFire( &seg, &scan.hitRight, 1, 0 ) );
      scan.scanFlags |= ScanRightHighProbed;
   }
   else if( rightLow )
   {
      seg.start.set( profile.collisionRadius * 0.5f, 0.0f, 0.1f );
      seg.end.set( 2.0f * profile.collisionRadius, 2.0f * reach, 0.1f );
      scan.scanFlags.set( ScanRightLowBlocked,
         traceLineOfFire( &seg, &scan.hitRight, 0, 0 ) );
      scan.scanFlags |= ScanRightLowProbed;
   }

   // Both sides blocked somewhere: compare their free distances.
   {
      if( scan.scanFlags.test( ScanLeftBlockedHigh | ScanLeftBlockedLow ) && scan.scanFlags.test( ScanRightBlockedHigh | ScanRightBlockedLow ) )
      {
         const float gap = scan.hitLeft.distance - scan.hitRight.distance;
         if( gap < 1.0f )
         {
            scan.scanFlags &= ~( ScanLeftBlocked | ScanRightBlocked );
            return 0;
         }
         if( scan.hitLeft.distance < scan.hitRight.distance )
         {
            scan.scanFlags &= ~ScanRightBlocked;
            scan.nearestHit = &scan.hitLeft;
            return 1;
         }
         scan.scanFlags &= ~ScanLeftBlocked;
         scan.nearestHit = &scan.hitRight;
         return 1;
      }
      else
      {
         if( scan.scanFlags.test( ScanRightBlocked ) )
         {
            scan.nearestHit = &scan.hitRight;
            return 1;
         }
         if( scan.scanFlags.test( ScanLeftBlocked ) )
         {
            scan.nearestHit = &scan.hitLeft;
            return 1;
         }
      }
   }
   return 0;
}

void SSAiTaskOwner::computeApproachHeadingForState( float /* unused */ )
{
   SSAiTaskOwner *task = this;
   // Any manoeuvre other than 0 or 7 is handed straight to the manoeuvre table.
   if( task->stateBlock.state != ManeuverNone && task->stateBlock.state != ManeuverFormation )
   {
      task->dispatchManeuverByType( 1 );
      return;
   }

   // In mode 2 the heading is taken from the target's transform, not the owner's.
   if( task->stamps.mode == AimObject )
   {
      task->nav.heading = computeHeadingFromVector(
                                 &task->targetBlock.target->transform );

      if( task->stateBlock.state == ManeuverFormation )
         task->nav.heading =
            task->targetBlock.formation
               ->heading[ task->targetBlock.waypointIndex ]
            + task->nav.heading;

      task->stamps.pendingMode = AimObject;
      task->stamps.mode        = AimHeading;
      task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskSteer, 1 );
      return;
   }

   UInt8 bail = 0;

   if( task->flags.active )
   {
      // Moving away from the goal ends the approach.
      Point3F d = task->nav.useAltGoal ? task->nav.altGoal : task->nav.goal;
      d -= task->profile.owner->transform.p;
      if( !( m_dot( d, task->profile.owner->lVelocity ) > 0.0f ) )
      {
         bail = 1;
      }
      else
      {
         // The approach ramp: distance over the remembered approach distance, times
         // the remembered gain, clamped.  Either divisor being non-positive zeroes the command.
         if( task->nav.goalDistance > 0.0f &&
             task->approach.approachDistance > 0.0f )
         {
            task->throttle = task->nav.goalDistance
                                / task->approach.approachDistance
                                * task->approach.approachGain;
            float v = task->throttle;
            task->throttle =
               ( v >= 1.0f )
                  ? 1.0f
                  : ( ( v <= -1.0f ) ? -1.0f : v );
         }
         else
         {
            task->throttle = 0.0f;
         }

         // Below the bank floor the approach is over.
         if( !( task->throttle >= task->profile.accelFraction ) )
            bail = 1;
      }
   }
   else
   {
      bail = 1;
   }

   // Every arm above arrives here, including both `bail = 1` shortcuts.
   if( task->stamps.pendingMode != AimNone )
      task->stamps.mode = task->stamps.pendingMode;

   if( !bail )
      return;

   if( task->flags.active )
      task->throttle = 0.0f;

   task->steer = 0.0f;

   // Restamp is clear here: this is the one push in the cluster that does not re-enter the root.
   task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );

   if( task->stateBlock.state == ManeuverFormation )
      return;
   if( task->stamps.mode == AimObject && task->targetBlock.eventSent )
      return;

   // The posted event: a 0x24-byte object, type 0x455, SimAddress triple written as (0, -1, 0),
   // The latch is set whether or not an event is posted.
   {
      LocalNavigationArrivedEvent ev( SS_AI_LOCAL_NAV_ARRIVED_EVENT, task->approach.eventPayload );
      task->profile.owner->processEvent( &ev );
   }

   task->targetBlock.eventSent = 1;
}

void SSAiTaskOwner::scanForFiringOpportunityIfCoolDownElapsed()
{
   SSAiTaskOwner *task = this;
   // The manager's float clock is moved as an integer dword into the frame and only then loaded as a float.
   float now = task->profile.owner->getManager()->getCurrentTime();

   float since = now - task->stamps.scanStamp;

   // The call happens on the complement of `<`, which is `>=`, so an unordered compare takes the skip.
   if( since >= 3.0f )
      task->scanForFiringOpportunity();
}

// when restamp is set it calls the cluster root back with the
// stamp incremented and the target nulled, so a task type change re-runs the whole dispatcher on
// the same tick under a new stamp.
void SSAiTaskOwner::pushPreviousTaskTarget( Int32 newTaskType, UInt8 restamp )
{
   stamps.cooling  = 0;
   stamps.prevTaskType = stamps.taskType;
   stamps.taskType = newTaskType;

   if( restamp )
      setTaskTargetAndStamp( 0,
                                 stamps.stamp + 1 );
}

// Called only from the root, and only while the task's maneuver state is 2.  The largest function
// in the cluster and the only one that touches the lead point.
//@WRITTEN 0x0042a874 SSAiTaskOwner::updateFacingFromVelocity
void SSAiTaskOwner::updateFacingFromVelocity( float dt )
{
   TMat3F *tm = &targetBlock.target->transform;
   TMat3F *om = &profile.owner->transform;

   // The goal: the target itself, a point pulled back from it towards the owner, or the lead
   // offset carried through the target's transform.
   if( targetBlock.leadOffset == Point3F( 0.0f, 0.0f, 0.0f ) )
   {
      if( targetBlock.leadBlend != 0.0f )
      {
         Point3F back = om->p;
         back -= tm->p;
         back.normalizef();
         back *= targetBlock.leadBlend;
         nav.goal = tm->p;
         nav.goal += back;
      }
      else
      {
         nav.goal = tm->p;
      }
   }
   else
   {
      m_mul( targetBlock.leadOffset, *tm, &nav.goal );
   }

   float dist = m_distf( nav.goal, om->p );

   targetBlock.stalled = 0;
   steer = 0.0f;

   if( targetBlock.holdHeading )
   {
      if( !( targetBlock.target->getType() & SimVehicleObjectType ) )
         retargetToNearestWaypoint();
   }

   if( stamps.taskType != SSAiTaskOwner::AiTaskNone && stateBlock.state == ManeuverFormation && stamps.taskType != SSAiTaskOwner::AiTaskAvoidObstacle )
   {
      if( !IsZero( targetBlock.target->steerCommand ) &&
          IsZero( targetBlock.target->lVelocity.lenf() ) )
      {
         // A stationary target: stall.
         targetBlock.stalled = 1;
         profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 0.0f;
      }
      else
      {
         Point3F rel = nav.goal;
         rel -= om->p;
         Point3F fwd;
         om->getRow( 1, &fwd );
         Point3F tvel = targetBlock.target->lVelocity;

         // On the ground plane: the target moving the owner's way, the goal behind the owner,
         // the target moving away from the goal.
         UInt8 converging = fwd.x * tvel.x + fwd.y * tvel.y > 0.0f;
         UInt8 behind     = fwd.x * rel.x + fwd.y * rel.y < 0.0f;
         UInt8 receding   = tvel.x * rel.x + tvel.y * rel.y < 0.0f;

         if( dist < 1.5e+02f && ( ( converging && behind ) || receding ) )
         {
            if( targetBlock.holdHeading )
            {
               targetBlock.stalled = 1;
               profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 0.0f;
               nav.heading = computeHeadingFromVector( &targetBlock.target->transform );
            }
            else
            {
               // How close the target's track passes the owner.
               tvel.normalizef();
               float rlen = rel.lenf();
               rel /= -rlen;
               float dp = rel.x * tvel.x + rel.y * tvel.y;
               dp = ( dp > 0.0f ) ? dp : -dp;
               dp = ( dp < 1.0f ) ? dp : 1.0f;
               // stable build: a NaN dp (rlen 0, owner on the target) passes both selects; m_acosSafe gives
               // it a value instead of a DOMAIN error.  Identical for dp in [0, 1].
               float miss = m_sin( m_acosSafe( dp ) ) * rlen;
#line 1953
               if( !( miss > nav.arriveRadius ) )
               {
                  // The pass is inside the arrival radius: stall and face the target.
                  targetBlock.stalled = 1;
                  profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 0.0f;
                  nav.heading = computeHeadingFromVector( &targetBlock.target->transform );
                  computeHeadingErrorWrapped( 1, dt );
               }
               else
               {
                  // Lead the target along its track.
                  tvel *= 2.0f * rlen * dp;
                  nav.goal += tvel;
               }
            }
         }
         else
         {
            // Far out or diverging: stall inside the arrival radius when more than 45 degrees off.
            rel.normalizef();
            float ang = m_acos( clampUnit( rel.x * fwd.x + rel.y * fwd.y ) );
            if( !( dist > nav.arriveRadius ) && ang > SS_DEGREES( 45.0 ) )
            {
               targetBlock.stalled = 1;
               profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 0.0f;
            }
         }
      }
   }

   if( !targetBlock.stalled )
   {
      // The target's speed on the ground plane.
      Vector3F &tv = targetBlock.target->lVelocity;
      Point2F hv( tv.x, tv.y );
      float hspd;
      if( tv.x == 0.0f && tv.y == 0.0f )
         hspd = 0.0f;
      else
         hspd = hv.len();

      // Seconds to the goal at the owner's speed.
#define SS_AI_ABS( x ) ( ( (x) > 0.0f ) ? (x) : -(x) )
      float eta = SS_AI_ABS( ( profile.owner->forwardSpeed != 0.0f )
                             ? dist / profile.owner->forwardSpeed : 9999.0f );
#undef SS_AI_ABS

      // Manoeuvres 3 and 4 run flat out; otherwise the cap follows the goal or the target.
      if( stateBlock.state == ManeuverRam || stateBlock.state == ManeuverStrafe )
      {
         profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 1.0f;
      }
      else if( eta > 1.0f )
      {
         profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = dist / dt * profile.invMaxSpeed;
      }
      else
      {
         float h = ( ( hspd > profile.acceleration ) ? hspd : profile.acceleration )
                   * profile.invMaxSpeed;
         profile.throttleLevel[ SS_AI_THROTTLE_CAP ] =
            ( ( ( profile.throttleLevel[ 0 ] > h ) ? profile.throttleLevel[ 0 ] : h ) > 1.0f )
               ? 1.0f
               : ( ( profile.throttleLevel[ 0 ] > h ) ? profile.throttleLevel[ 0 ] : h );
      }

      // With no this yet, a moving target, or an allowed stall outside the arrival radius,
      // starts this 1.
      if( stamps.taskType == SSAiTaskOwner::AiTaskNone )
      {
         if( !IsZero( hspd ) ||
             ( !flags.noStall && dist > nav.arriveRadius ) )
            stamps.taskType = SSAiTaskOwner::AiTaskSteer;
      }

      profile.throttleLevel[ SS_AI_THROTTLE_CAP ] =
         ( ( ( 1.0f < profile.throttleLevel[ SS_AI_THROTTLE_CAP ] )
                ? 1.0f : profile.throttleLevel[ SS_AI_THROTTLE_CAP ] )
           < 0.0f )
            ? 0.0f
            : ( ( 1.0f < profile.throttleLevel[ SS_AI_THROTTLE_CAP ] )
                   ? 1.0f : profile.throttleLevel[ SS_AI_THROTTLE_CAP ] );
   }

   profile.throttleLevel[ SS_AI_THROTTLE_CAP_NEG ] = -profile.throttleLevel[ SS_AI_THROTTLE_CAP ];
}

// the root of the cluster; it is the only caller of six of
// the others.
void SSAiTaskOwner::setTaskTargetAndStamp( const Point3F *target, Int32 stamp )
{
   SSAiTaskOwner *task = this;
   if( stamp == 0 )
      task->stamps.stamped = 0;

   task->stamps.stamp = stamp;
   task->stamps.requestedTarget = target;

   // The clock is moved as an integer dword into the frame first.
   float now = task->profile.owner->getManager()->getCurrentTime();
   float since = now - task->stamps.lastStampTime;

   // entirely rather than merged.
   if( !( since >= 0.1f ) )
      return;

   if( task->stamps.mode == AimObject )
      task->updateFacingFromVelocity( since );

   // The scheduled event: a non-zero deadline that the clock has passed, on a task with a
   // manoeuvre.
   if( task->nav.nextEventTime != 0.0f &&        // a ZF test, true when unordered
       task->nav.nextEventTime < now &&
       task->stateBlock.state != ManeuverNone )
   {
      // The same kind of event as in computeApproachHeadingForState, with type 0x467.  The
      // reschedule happens whether or not an event is posted.
      {
         task->profile.owner->processEvent( &LocalNavigationTimedOutEvent( LocalNavigationTimedOutEventType, task->approach.eventPayload ) );
      }

      task->nav.nextEventTime = task->nav.eventPeriod
                             + task->nav.nextEventTime;
   }

   task->updateDistanceToOwner();

   if( task->stateBlock.state )
      task->dispatchManeuverByType( 0 );

   // Task 0 stamps and leaves.
   if( task->stamps.taskType == SSAiTaskOwner::AiTaskNone )
   {
      task->stamps.lastStampTime = now;
      return;
   }

   // The dispatch: a jump table of eight entries; 0 only stamps.
   switch( (UInt32) task->stamps.taskType )
   {
      case SSAiTaskOwner::AiTaskSteer:
         // One index, two functions, chosen by the mode; this is the only place that reaches
         // either of them.
         if( task->stamps.mode == AimHeading )
            task->computeHeadingErrorWrapped( 0, since );
         else
            task->shouldAbortAttackRun( since );
         break;

      case SSAiTaskOwner::AiTaskDriveToGoal:  task->updateDriveToGoal( since );    break;
      case SSAiTaskOwner::AiTaskAvoidObstacle:  task->updateAvoidObstacle( since );          break;
      case SSAiTaskOwner::AiTaskApproach:  task->computeApproachHeadingForState( since );    break;
      case SSAiTaskOwner::AiTaskCyclingMembers: task->stamps.taskType = SSAiTaskOwner::AiTaskNone;                        break;
      case SSAiTaskOwner::AiTaskScanFire:  task->scanForFiringOpportunityIfCoolDownElapsed();break;
      case SSAiTaskOwner::AiTaskSettled:  task->initBankPreferenceForTask();                break;
      default: break;                                                      // 0 and > 7
   }

   task->stamps.lastStampTime = now;
}

// reached from index 7 of the root's jump table.
void SSAiTaskOwner::initBankPreferenceForTask()
{
   SSAiTaskOwner *task = this;
   float a;
   float d;
   float clamped;
   task->throttle = -1.0f;

   // The owner's own flag byte picks the sign of the steer preference.
   task->steer = !( task->profile.owner->getId() & 1 )
                              ? -0.6f
                              : 0.6f;

   // The owner's forward row, dotted with the reference vector.
   Point3F fwd;
   task->profile.owner->transform.getRow( 1, &fwd );
   d = m_dot( *(const Point3F *) &task->stamps.bankRef, fwd );

   // Clamp to [-1,+1], emitted as two nested selections.
   clamped = ( d >= 1.0f )
          ? 1.0f
          : ( ( d <= -1.0f ) ? -1.0f : d );

   // acos through the 8-byte-argument helper.
   a = (float) acos( (double) clamped );

   // 0.76794487f is 44 degrees.
   if( a >= SS_DEGREES( 44.0 ) )
      task->stamps.taskType = SSAiTaskOwner::AiTaskDriveToGoal;
}

// Every store lands on the task; the vehicle is only read back to reach its definition.  The
// dynamic_cast is VehicleDefinition to HercDefinition, so a Tank's TankDefinition takes the
// constant arm and a Herc's takes the derived one.  The tail reads the raw definition, not the cast
// result: a definition that fails the cast still supplies its values, and a null definition faults
// at the divide.
//@WRITTEN 0x0042b480 SSAiTaskOwner::initTaskOwnerAndTarget
void SSAiTaskOwner::initTaskOwnerAndTarget( Vehicle *vehicle, UInt8 flag, float radius )
{
   profile.owner = vehicle;
   profile.collisionRadius = radius;
   profile.ordinary = flag;

   VehicleDefinition *def = profile.owner->vehicleDefinition;

   HercDefinition *herc = dynamic_cast<HercDefinition *>( def );
   if( herc )
   {
      const float speed = herc->maxSpeed;
      profile.throttleLevel[ 0 ] = ( herc->animSpeedSecond - 0.01f ) / speed;
      profile.throttleLevel[ 1 ] = ( herc->animSpeedThird - 0.01f ) / speed;
      profile.throttleLevel[ 2 ] = 1.0f;
      profile.throttleLevel[ 4 ] = -1.0f;
      profile.throttleLevel[ 5 ] = -1.0f;
      profile.throttleLevel[ 6 ] = -1.0f;
   }
   else
   {
      profile.throttleLevel[ 0 ] = 0.35f;
      profile.throttleLevel[ 1 ] = 0.7f;
      profile.throttleLevel[ 2 ] = 1.0f;
      profile.throttleLevel[ 4 ] = -0.35f;
      profile.throttleLevel[ 5 ] = -0.7f;
      profile.throttleLevel[ 6 ] = -1.0f;
   }
   profile.throttleLevel[ SS_AI_THROTTLE_CAP ] = 1.0f;
   profile.throttleLevel[ SS_AI_THROTTLE_CAP_NEG ] = -1.0f;
   profile.invMaxSpeed = 1.0f / def->maxSpeed;
   profile.acceleration = def->minSpeed;
   profile.accelFraction = profile.acceleration * profile.invMaxSpeed;
}

// It returns nothing.
//
// Six ways out before the reaction, none of which writes anything:
//    state 0; the contact's type bit 1; the suppress byte; mode 3 with the contact being the
//    pending target (this one promotes first); no app-type bits with a state other than 1; and
//    the contact being in the global object vector.
// A member of SSAiTaskOwner: the reaction state is stamps.taskType, the suppress byte `disabled`, the collision mode
// stateBlock.state, the pending target targetBlock.target, the last reaction time stamps.coolStamp, the counter stamps.d4.
//@WRITTEN 0x0042b56c SSAiTaskOwner::shouldReact
void SSAiTaskOwner::shouldReact( SimObject *other )
{
   // State zero does nothing at all.
   if( stamps.taskType == SSAiTaskOwner::AiTaskNone )
      return;

   // The contact's flag dword is spilled to a slot nothing reads.
   if( other->getType() & SimTerrainObjectType )
      return;

   // A byte, not a dword.
   if( disabled != 0 )
      return;

   // Mode 3 with the contact being the pending target promotes first.
   if( stateBlock.state == ManeuverRam && other == targetBlock.target )
   {
      promoteCollisionState();
      return;
   }

   // The flags are re-read and the mask is 0x3000.
   if( !( other->getType() & SSStaticSceneryObjectTypes ) && stamps.taskType != SSAiTaskOwner::AiTaskSteer )
      return;

   // The contact being in the global object vector: the count and the
   // array base are both re-read every trip.
   for( Int32 i = 0; i < gSSAiTrackedObjects.size(); i++ )
      if( other == gSSAiTrackedObjects[ i ] )
         return;

   // Two bytes and one dword, in this order, all unconditional.
   stamps.cooling  = 1;
   stamps.abortRun = 1;
   stamps.taskType = SSAiTaskOwner::AiTaskSteer;

   float now = profile.owner->getManager()->getCurrentTime();

   // Strictly greater; the state test re-reads the 1 just stored.
   if( now - stamps.coolStamp > 5.0f || stamps.taskType == SSAiTaskOwner::AiTaskSettled )
      stamps.d4 = 0;
   else
   {
      // The settle happens on the third consecutive trip.
      stamps.d4++;
      if( stamps.d4 > 2 )
      {
         stamps.taskType = SSAiTaskOwner::AiTaskSettled;
         profile.owner->transform.getRow( 1, (Point3F *) &stamps.bankRef );
      }
   }

   stamps.coolStamp = now;
}

//@WRITTEN 0x0042b698 SSAiTaskOwner::shouldEngageCurrentTarget
UInt8 SSAiTaskOwner::shouldEngageCurrentTarget()
{
   SSAiTaskOwner *task = this;
   if( !( task->flags.engage &&
          ( task->stamps.mode != AimObject || IsZero( task->targetBlock.target->throttleCommand ) ) ) )
      return 0;

   // Mode 2 with a manoeuvre running, or manoeuvre 7: the geometric test.
   if( ( task->stamps.mode == AimObject && task->stateBlock.state != ManeuverNone ) ||
       task->stateBlock.state == ManeuverFormation )
   {
      Point3F toTarget = task->targetBlock.target->transform.p;
      const Point3F *op = &task->profile.owner->transform.p;
      toTarget -= *op;

      Point3F fwd;
      task->profile.owner->transform.getRow( 1, &fwd );

      if( m_asm_dot3( &toTarget, &fwd ) > 0.0f )
      {
         Point3F toGoal = *(const Point3F *) ( task->nav.useAltGoal ? &task->nav.altGoal : &task->nav.goal );
         toGoal -= *op;

         // Goal behind the target line.
         if( m_asm_dot3( &toGoal, &toTarget ) < 0.0f )
            return 1;
      }
      return 0;
   }

   {
      const float k = task->profile.owner->vehicleDefinition->maxReverseSpeed;
      if( k == 0.0f )
         return 0;
      return task->nav.goalDistance / -k <= 5.0f;
   }
}

// The task is cleared only when the deleted object is the task's current target; an unconditional
// clear would forget the target on notification of any object's death.  The three stores after the
// call stay after it: pushPreviousTaskTarget may read the task it is handed, and it writes the new
// task type, which this routine then clears.
void SSAiTaskOwner::clearTaskOnTargetDeleted( SimObject *in_deletedObject )
{
   // No null test: both original callers test the task pointer themselves.
   if( targetBlock.target != (Vehicle *) in_deletedObject )
      return;

   targetBlock.target = 0;
   throttle = 0.0f;
   steer = 0.0f;

   pushPreviousTaskTarget( SSHC_TASK_PUSH_REASON, SSHC_TASK_PUSH_FLAG );

   stateBlock.state = ManeuverNone;
   stamps.mode = AimNone;
   stamps.taskType = SSAiTaskOwner::AiTaskNone;
}

void SSAiTaskOwner::applyTaskCommandEvent( TaskCommandEvent *ev )
{
   switch( ev->taskCommand )
   {
      default:
         return;

      case TaskCommandEvent::TaskCommandPoint:
      {
         setAiTargetPointClearingObject( &ev->targetPoint.x,
                                           0 );

         const Int32 mode = ev->pointTargetMode;
         if( targetBlock.target != 0 )
            return;

         nav.throttleIndex = mode;
         return;
      }

      case TaskCommandEvent::TaskCommandObject:
         setTargetObject( ev->taskTarget,
                                                            &ev->targetPoint,
                                                            0 );
         setTaskTargetMode( ManeuverFormation );
         return;

      case TaskCommandEvent::TaskCommandOrbit:
         setOrbitTarget( ev->taskTarget,
                         0,
                         ev->taskParam,
                         ev->taskBias );
         setTaskTargetMode( ev->refsTargetMode );
         return;

      case TaskCommandEvent::TaskCommandHeading:
         // The third argument is a float, so it goes on the stack.
         setAiTargetObjectWithParams( 0,
                                        ev->taskParam );
         return;

   }
}

// Returns whether the target's forward row (transform row 1, optionally turned by the target's
// heading offset) points away from the owner: dot( (target - owner).xy, row.xy ) > 0.  With the
// offset flag set, the whole TMat3F is copied and pre-rotated about Z (TMat3F::preRotateZ).
//@WRITTEN 0x0042b900 SSAiTaskOwner::targetFacesAwayFromOwner
bool SSAiTaskOwner::targetFacesAwayFromOwner()
{
   SSAiTaskOwner *task = this;
   Point3F row;
   if( task->targetBlock.targetFlag )
   {
      Vehicle *tgt = task->targetBlock.target;
      SimMovement *mv = tgt;
      TMat3F m = mv->transform;
      m.preRotateZ( ((Tank *) tgt)->hullHeading );
      row.x = m.m[ 1 ][ 0 ];
      row.y = m.m[ 1 ][ 1 ];
      row.z = m.m[ 1 ][ 2 ];
   }
   else
   {
      TMat3F *xf = &task->targetBlock.target->transform;
      row.x = xf->m[ 1 ][ 0 ];
      row.y = xf->m[ 1 ][ 1 ];
      row.z = xf->m[ 1 ][ 2 ];
   }

   Point3F d = *p1Pos( task->targetBlock.target );
   d -= *p1Pos( task->profile.owner );

   return d.x * row.x + d.y * row.y > 0.0f;
}

// a jump table of seven entries on the manoeuvre state;
// index 0 and anything above 6 do nothing.  The second argument `go` is forwarded to every arm,
// and each arm reads it as its own second parameter.  This function declares it because the
// original call sites pass it.
void SSAiTaskOwner::dispatchManeuverByType( UInt8 go )
{
   SSAiTaskOwner *task = this;
   switch( task->stateBlock.state )
   {
      case ManeuverStraightIn:  task->computeManeuverHeading( go );       break;
      case ManeuverSnipe:  task->fwdUpdateMaintainRangeTask( go );   break;
      case ManeuverRam:  task->initManeuverStateDefaults( go );    break;
      case ManeuverStrafe:  task->updateOwnerRelativeGeometry( go );  break;
      case ManeuverFlank:  task->updateManeuverStateAndTarget( go ); break;
      case ManeuverCircle:  task->applyAttackManeuver( go );          break;
      default: break;
   }
}

// the owner's forward row with z zeroed (an integer store)
// against the direction to the target with z zeroed, the latter normalised; a target straight
// above or below (x and y both == 0.0f) returns 0.0f.  The acos is returned as the helper left
// it, with no store to a float slot.
//@WRITTEN 0x0042bb08 ssAiComputeBearingToTarget
float SSAiTaskOwner::computeBearingToTarget()
{
   float c;
   float clamped;

   // The owner is read through the task both times, as faceTarget() reads it: the second read is the first one's
   // load, held in a register across the copy of the target's position.
   Point3F fwd;
   profile.owner->transform.getRow( 1, &fwd );
   fwd.z = 0.0f;

   Point3F d = targetBlock.target->transform.p;
   d -= profile.owner->transform.p;
   d.z = 0.0f;

   // Written as `==`: the original tests are true when unordered.
   if( d.x == 0.0f && d.y == 0.0f )
      return 0.0f;

   d.normalizef();

   // d is argument one.
   c = m_dot( d, fwd );
   clamped = ( c >= 1.0f )
          ? 1.0f
          : ( ( c <= -1.0f ) ? -1.0f : c );

   return acos( clamped );
}

// A switch on the stage: stages 0, 1 and 3 have arms; anything else (2 included) exits.  Stage 0's
// out-of-range arm falls into stage 1, reproduced as a case fall-through.  nearRange and farRange
// are the band the owner keeps from the target.
//@WRITTEN 0x0042bc1c SSAiTaskOwner::updateMaintainRangeTask
void SSAiTaskOwner::updateMaintainRangeTask( UInt8 go, float nearRange, float farRange )
{
   switch( this->stateBlock.subState )
   {
      case MaintainRangeCheck:
      {
         float dist = m_distf( this->profile.owner->transform.p,
                               this->targetBlock.target->transform.p );
         dist -= this->nav.arriveRadius;

         // In range: an artillery piece within its primary part's reach, or between the two bounds.
         Vehicle *owner = this->profile.owner;
         if( ( owner->vehicleDefinition->isArtillery &&
               owner->getPrimaryPartThreshold() + this->nav.arriveRadius > dist ) ||
             ( !( farRange + this->nav.arriveRadius < dist ) &&
               !( nearRange - this->nav.arriveRadius > dist ) ) )
         {
            if( this->computeBearingToTarget() > SS_DEGREES( 3.0 ) )
            {
               // Turn toward the target: -atan2( d.x, d.y ), d = target - owner.
               Point3F d = this->targetBlock.target->transform.p;
               d -= this->profile.owner->transform.p;
               this->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )
               this->stamps.mode     = AimHeading;
               this->stamps.taskType = SSAiTaskOwner::AiTaskSteer;
               this->stateBlock.subState   = MaintainRangeTurn;
               break;
            }

            // Facing it within 3 degrees: stop.
            this->throttle        = 0.0f;
            this->steer           = 0.0f;
            this->stamps.taskType = SSAiTaskOwner::AiTaskNone;

            if( this->profile.owner->vehicleDefinition->isArtillery )
            {
               // Once per latch: a SimMessageEvent (type 0x401, 0x24 bytes) carrying message
               // 0x14, addressed (owner, -1, 0), posted through the owner's manager with
               // postCurrentEvent.
               if( !this->latches.lineOfSightLatch )
               {
                  this->latches.lineOfSightLatch = 1;

                  SimMessageEvent *ev = new SimMessageEvent;
                  ev->message = 0x14;
                  ev->address.set( this->profile.owner );
                  this->profile.owner->getManager()->postCurrentEvent( ev );
               }
               break;
            }

            {
               SimCollisionInfo info;
               SimContainerQuery q;
               q.id   = this->profile.owner->getId();
               q.type = 0xffffffffUL;
               q.mask = 0x3202;
               q.box.fMin = this->profile.owner->transform.p;
               q.box.fMin.z += 3.0f;
               q.box.fMax = this->targetBlock.target->transform.p;
               q.box.fMax.z += 3.0f;

               // The root container, then findLOS with detail Normal.
               SimContainer *root = 0;
               root = findObject( this->profile.owner->getManager(), SimRootContainerId, root );
               if( root->findLOS( q, &info, SimCollisionImageQuery::Normal ) &&
                   (void *) info.object != this->profile.owner &&
                   (void *) info.object != this->targetBlock.target )
                  setTaskTargetMode( ManeuverStraightIn );
            }
            break;
         }

         // Out of range: close in (stage 1).
         this->stamps.taskType   = SSAiTaskOwner::AiTaskDriveToGoal;
         this->stamps.mode       = AimObject;
         this->nav.throttleIndex = ThrottleCustom;
         this->stateBlock.subState     = MaintainRangeClose;
      }
      // Falls through into stage 1.

      case MaintainRangeClose:
      {
         if( go )
         {
            this->throttle    = 0.0f;
            this->steer = 0.0f;
            this->stamps.taskType = SSAiTaskOwner::AiTaskNone;
            this->stamps.mode     = AimHeading;
            this->stateBlock.subState   = MaintainRangeCheck;
            this->profile.owner->processEvent( &LocalNavigationArrivedEvent( SS_AI_LOCAL_NAV_ARRIVED_EVENT, this->approach.eventPayload ) );
            break;
         }

         float dist = m_distf( this->profile.owner->transform.p,
                               this->targetBlock.target->transform.p );
         dist -= this->nav.arriveRadius;

         float r;
         if( dist < nearRange )
            r = nearRange;
         else if( dist > farRange )
            r = farRange;
         else
         {
            this->stamps.taskType = SSAiTaskOwner::AiTaskNone;
            this->stateBlock.subState   = MaintainRangeCheck;
            break;
         }

         Point3F v = this->profile.owner->transform.p;
         v -= this->targetBlock.target->transform.p;
         v.normalizef();
         v *= r;
         v += this->targetBlock.target->transform.p;
         m_mul( v, this->targetBlock.target->invTransform,
                &this->targetBlock.leadOffset );

         if( this->stamps.taskType == SSAiTaskOwner::AiTaskNone )
            this->stamps.taskType = SSAiTaskOwner::AiTaskDriveToGoal;
         break;
      }

      case MaintainRangeTurn:
      {
         if( go )
         {
            this->throttle    = 0.0f;
            this->steer = 0.0f;
            this->stamps.taskType = SSAiTaskOwner::AiTaskNone;
            this->stamps.mode     = AimHeading;
            this->stateBlock.subState   = MaintainRangeCheck;
            this->profile.owner->processEvent( &LocalNavigationArrivedEvent( SS_AI_LOCAL_NAV_ARRIVED_EVENT, this->approach.eventPayload ) );
         }
         else
         {
            Point3F d = this->targetBlock.target->transform.p;
            d -= this->profile.owner->transform.p;
            this->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )
         }
         break;
      }

      default:
         break;
   }
}

// forwards `go` to updateMaintainRangeTask with the
// band 150.0f (near) to 350.0f (far).
//@WRITTEN 0x0042c304 SSAiTaskOwner::fwdUpdateMaintainRangeTask
void SSAiTaskOwner::fwdUpdateMaintainRangeTask( UInt8 go )
{
   SSAiTaskOwner *task = this;
   task->flags.engage      = 1;
   task->nav.arriveRadius = 5.0f;
   task->updateMaintainRangeTask( go,
                                150.0f,
                                350.0f );
}

// A five-entry jump table on the stage; above 4 it exits.  Stage 0 orbits the target at 85 units,
// stage 1 advances the orbit angle, stage 2 turns toward the target, stage 3 posts an event.
// Stage 1 with `go` set jumps into stage 2's body, written as a goto.
//@WRITTEN 0x0042c324 SSAiTaskOwner::computeManeuverHeading
void SSAiTaskOwner::computeManeuverHeading( UInt8 go )
{
   SSAiTaskOwner *task = this;
   task->flags.engage = 1;

   switch( task->stateBlock.subState )
   {
      case OrbitPlace:
      {
         task->nav.arriveRadius = 20.0f;
         task->stamps.taskType     = SSAiTaskOwner::AiTaskSteer;
         task->stamps.mode         = AimObject;
         task->stateBlock.subState       = OrbitAdvance;

         float a = task->targetBlock.orbitAngle;
         if( task->targetBlock.targetFlag )
            a = ( (Tank *) task->targetBlock.target )->hullHeading + a;

         task->targetBlock.leadOffset.set( m_cos( a ) * 85.0f, m_sin( a ) * 85.0f, 0.0f );

         // Into world space through the target's transform.
         Point3F world;
         m_mul( task->targetBlock.leadOffset, task->targetBlock.target->transform, &world );

         // Arrived -> stage 2, re-entered with `go` 0.
         if( !( m_distf( world, task->profile.owner->transform.p ) > task->nav.arriveRadius ) )
         {
            task->stateBlock.subState = OrbitAlign;
            task->computeManeuverHeading( 0 );
         }
         break;
      }

      case OrbitAdvance:
         // With `go` set, stage 1 runs on into stage 2.
         if( !go )
         {
            if( task->targetBlock.targetFlag )
            {
               // This time the sum is stored back.
               const float a = task->targetBlock.orbitAngle =
                  ( (Tank *) task->targetBlock.target )->hullHeading + task->targetBlock.orbitAngle;
               task->targetBlock.leadOffset.set( m_cos( a ) * 85.0f, m_sin( a ) * 85.0f, 0.0f );
            }
            break;
         }

      case OrbitAlign:
      {
         Point3F d = task->targetBlock.target->transform.p;
         d -= task->profile.owner->transform.p;
         task->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )

         // The owner's own heading minus it, wrapped against double bounds.
         const float h = computeHeadingFromVector(
                            &task->profile.owner->transform );
         float err = h - task->nav.heading;
         if( err < -M_PI )
            err += SS_TWO_PI_F;
         else if( err > M_PI )
            err -= SS_TWO_PI_F;

         if( !( ( ( err > 0.0f ) ? err : -err ) > SS_DEGREES( 1.0 ) ) )
         {
            task->throttle    = 0.0f;
            task->steer = 0.0f;
            task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );
            task->stateBlock.subState = OrbitHold;
            task->stamps.mode   = AimObject;
         }
         else
         {
            task->stamps.taskType = SSAiTaskOwner::AiTaskSteer;
            task->stamps.mode     = AimHeading;
            task->stateBlock.subState   = OrbitTurn;
         }
         break;
      }

      case OrbitTurn:
      {
         if( go )
         {
            task->throttle = 0.0f;
            task->steer    = 0.0f;
            task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );
            task->profile.owner->processEvent( &LocalNavigationArrivedEvent( SS_AI_LOCAL_NAV_ARRIVED_EVENT, task->approach.eventPayload ) );
            task->stateBlock.subState = OrbitHold;
            task->stamps.mode   = AimObject;
         }
         else
         {
            Point3F d = task->targetBlock.target->transform.p;
            d -= task->profile.owner->transform.p;
            task->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )
         }
         break;
      }

      case OrbitHold:
      {
         const Int32 type = task->stamps.taskType;
         if( type != SSAiTaskOwner::AiTaskNone && type != SSAiTaskOwner::AiTaskCyclingMembers )
            task->stateBlock.subState = OrbitAdvance;
         break;
      }

      default:
         break;
   }
}

// Compares the maneuver state against 1; it is not the field its only caller tests against 3.
//@WRITTEN 0x0042c7d8 SSAiTaskOwner::promoteCollisionState
void SSAiTaskOwner::promoteCollisionState()
{
   if( stateBlock.subState != 1 )
      return;

   stateBlock.subState = 2;
}

//@WRITTEN 0x0042c7ec SSAiTaskOwner::initManeuverStateDefaults
void SSAiTaskOwner::initManeuverStateDefaults( UInt8 go )
{
   SSAiTaskOwner *task = this;
   switch( task->stateBlock.subState )
   {
      case BackOffReset:
      {
         // `leadOffset.x = 0.0f` and `.set( 0, 0, 0 )` address each member off the task and differ.
         float *p = (float *) &task->targetBlock.leadOffset;
         *( (UInt32 *) &p[ 0 ] ) = 0;
         *( (UInt32 *) &p[ 1 ] ) = 0;
         *( (UInt32 *) &p[ 2 ] ) = 0;
         task->stamps.taskType   = SSAiTaskOwner::AiTaskSteer;
         task->stamps.mode       = AimObject;
         task->nav.throttleIndex = ThrottleCustom;
         task->stateBlock.subState     = BackOffWaitForGo;
         task->flags.active    = 0;
         break;
      }

      case BackOffWaitForGo:
         if( go )
         {
            task->stateBlock.subState = BackOffReset;
            task->initManeuverStateDefaults( 0 );
         }
         break;

      case BackOffBegin:
      {
         const float clock = task->profile.owner->getManager()->getCurrentTime();
         task->stateBlock.stamp = clock + 5.0f;
         task->stateBlock.subState    = BackOffReverse;

         // Both components ~zero -> heading an integer zero, else -atan2( x, y ).
         Point3F d = task->targetBlock.target->transform.p;
         d -= task->profile.owner->transform.p;
         if( IsZero( d.x ) && IsZero( d.y ) )
            task->nav.heading   = 0.0f;
         else
            task->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )

         task->stamps.taskType = SSAiTaskOwner::AiTaskSteer;
         task->stamps.mode     = AimHeading;
         task->stateBlock.subState   = BackOffReverse;
         task->throttle    = -1.0f;
         break;
      }

      case BackOffReverse:
      {
         if( task->profile.owner->getManager()->getCurrentTime() > task->stateBlock.stamp )
         {
            {
               LocalNavigationArrivedEvent ev( SS_AI_LOCAL_NAV_ARRIVED_EVENT, task->approach.eventPayload );
               task->profile.owner->processEvent( &ev );
            }
            task->stateBlock.subState = BackOffReset;
         }
         else
         {
            Point3F d = task->targetBlock.target->transform.p;
            d -= task->profile.owner->transform.p;
            task->nav.heading = -m_atanSafe( d.y, d.x );   // stable build: owner on the target's x/y gives 0, not atan2( 0, 0 )
            task->stamps.taskType = SSAiTaskOwner::AiTaskSteer;
            task->stamps.mode     = AimHeading;
         }
         break;
      }

      default:
         break;
   }
}

// A five-arm switch on the stage; `go` is read by arms 1-4.  Arm 0 jumps to arm 1's head when
// targetFacesAwayFromOwner is true, so arm 1's `go` test and its second targetFacesAwayFromOwner
// call run again; it is written as a fall-through for that reason.
//@ 0x0042ca8c
void SSAiTaskOwner::updateManeuverStateAndTarget( UInt8 go )
{
   flags.engage = 0;

   switch( (UInt32) stateBlock.subState )
   {
      case FlankPick:
         if( !targetFacesAwayFromOwner() )
         {
            // Pick the nearer of the two points abeam the target at the current range.
            Point3F P;
            float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
            if( targetBlock.targetFlag )
            {
               m_mul( profile.owner->transform.p, targetBlock.target->invTransform, &P );
               AngleF a = ((Tank *) targetBlock.target)->hullHeading;
               float c = m_cos( a ) * r;
               float s = m_sin( a ) * r;
               Point3F A( -c, -s, 0.0f );
               Point3F B( c, s, 0.0f );
               if( m_distf( A, P ) < m_distf( B, P ) )
               {
                  targetBlock.leadOffset = A;
                  stateBlock.side = 0;
               }
               else
               {
                  targetBlock.leadOffset = B;
                  stateBlock.side = 1;
               }
            }
            else
            {
               Point3F A( -r, 0.0f, 0.0f );
               Point3F B( r, 0.0f, 0.0f );
               m_mul( profile.owner->transform.p, targetBlock.target->invTransform, &P );
               targetBlock.leadOffset = ( m_distf( A, P ) < m_distf( B, P ) ) ? A : B;
            }

            stamps.taskType   = SSAiTaskOwner::AiTaskSteer;
            stamps.mode       = AimObject;
            nav.throttleIndex = ThrottleCustom;
            stateBlock.subState  = FlankMove;
            break;
         }
         // a target facing away goes straight to the orbit

      case FlankMove:
         if( go || targetFacesAwayFromOwner() )
         {
            stamps.taskType  = SSAiTaskOwner::AiTaskSteer;
            stamps.mode      = AimObject;
            stateBlock.subState = FlankOrbit;

            AngleF ang = targetBlock.orbitAngle;
            if( targetBlock.targetFlag )
               ang += ((Tank *) targetBlock.target)->hullHeading;

            float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
            targetBlock.leadOffset.set( m_cos( ang ) * r, m_sin( ang ) * r, 0.0f );
         }
         else if( targetBlock.targetFlag )
         {
            float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
            AngleF a = ((Tank *) targetBlock.target)->hullHeading;
            if( stateBlock.side == 0 )
               targetBlock.leadOffset.set( m_cos( a ) * -r, m_sin( a ) * -r, 0.0f );
            else
               targetBlock.leadOffset.set( m_cos( a ) * r, m_sin( a ) * r, 0.0f );

            // The offset, through the target's transform, becomes the goal.
            m_mul( targetBlock.leadOffset, targetBlock.target->transform, &nav.goal );
         }
         break;

      case FlankOrbit:
         if( go )
         {
            faceTarget();
            stamps.taskType  = SSAiTaskOwner::AiTaskSteer;
            stamps.mode      = AimHeading;
            stateBlock.subState = FlankTurn;
         }
         else if( targetBlock.targetFlag )
         {
            AngleF ang = targetBlock.orbitAngle;
            ang += ((Tank *) targetBlock.target)->hullHeading;

            float r = p1ClampRange( m_distf( profile.owner->transform.p, targetBlock.target->transform.p ) );
            targetBlock.leadOffset.set( m_cos( ang ) * r, m_sin( ang ) * r, 0.0f );
            m_mul( targetBlock.leadOffset, targetBlock.target->transform, &nav.goal );
         }
         break;

      case FlankTurn:
         if( go )
         {
            throttle = 0.0f;
            steer    = 0.0f;
            pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );
            {
               LocalNavigationArrivedEvent ev( SS_AI_LOCAL_NAV_ARRIVED_EVENT, approach.eventPayload );
               profile.owner->processEvent( &ev );
            }
            stamps.mode      = AimObject;
            stateBlock.subState = FlankHold;
         }
         else
            faceTarget();
         break;

      case FlankHold:
         if( go )
         {
            faceTarget();
            stamps.taskType  = SSAiTaskOwner::AiTaskSteer;
            stamps.mode      = AimHeading;
            stateBlock.subState = FlankTurn;
         }
         break;

      default:
         break;
   }
}

// Stage 0 picks a flanking point, stage 1 tracks it, anything else returns.  Stage 1 can re-enter
// stage 0 through a direct self-call with `go` 0.  The three random draws are from the generator
// ssAiManeuverRandom: getInt( 2 ) is 0..2 inclusive; the third draw is 10 + 60 * r / 2^32.
//@WRITTEN 0x0042d80c ssAiUpdateOwnerRelativeGeometry
void SSAiTaskOwner::updateOwnerRelativeGeometry( UInt8 go )
{
   switch( stateBlock.subState )
   {
   case GeometryPick:
   {
      // Pick a forward detent: the fastest when the target is far off, else at random.
      Point2F owner2 = flatPoint( profile.owner->transform.p );
      Point2F target2 = flatPoint( targetBlock.target->transform.p );
      UInt32 detent = m_dist( target2, owner2 ) > 3.3e+02f ? ThrottleHigh : ssAiManeuverRandom.getInt( (UInt32) 2 );
      switch( detent )
      {
      case ThrottleLow:
         stateBlock.pickedThrottle = profile.throttleLevel[ ThrottleLow ];
         break;
      case ThrottleMedium:
         stateBlock.pickedThrottle = profile.throttleLevel[ ThrottleMedium ];
         break;
      case ThrottleHigh:
         stateBlock.pickedThrottle = profile.throttleLevel[ ThrottleHigh ];
         break;
      }

      // A flanking point beside the target, on a random side, 10 to 70 units out and pulled 100
      // units away from the owner's line.
      Point3F d = profile.owner->transform.p;
      d -= targetBlock.target->transform.p;

      if( ssAiManeuverRandom.getInt( (UInt32) 2 ) == 0 )
      {
         targetBlock.leadOffset.set( -d.y, d.x, 0.0f );
         stateBlock.side = 0;
      }
      else
      {
         targetBlock.leadOffset.set( d.y, -d.x, 0.0f );
         stateBlock.side = 1;
      }

      targetBlock.leadOffset.normalizef();
      targetBlock.leadOffset *= ssAiManeuverRandom.getFloat( 1.0f ) * 6e+01f + 1e+01f;

      Point3F away = targetBlock.leadOffset;
      away -= d;
      away.normalizef();
      away *= 1e+02f;
      targetBlock.leadOffset += away;

      nav.goal = targetBlock.target->transform.p + targetBlock.leadOffset;

      stamps.taskType   = SSAiTaskOwner::AiTaskSteer;
      stamps.mode       = AimObject;
      nav.throttleIndex = ThrottleCustom;
      stateBlock.subState  = GeometryTrack;

      profile.throttleLevel[ SS_AI_THROTTLE_CAP ] *= stateBlock.pickedThrottle;

      stateBlock.stampBits = profile.owner->getManager()->eventQueue.currentTimeBits();
      break;
   }
   case GeometryTrack:
   {
      if( go )
      {
         {
            LocalNavigationArrivedEvent ev( SS_AI_LOCAL_NAV_ARRIVED_EVENT, approach.eventPayload );
            profile.owner->processEvent( &ev );
         }
         stateBlock.subState = GeometryPick;
         return;
      }

      // Steer for the flanking point beside the target.
      nav.goal = targetBlock.target->transform.p + targetBlock.leadOffset;
      updateDistanceToOwner();

      // Three seconds after the pick, a target moving the owner's way at over 15 picks again.
      if( profile.owner->getManager()->getCurrentTime() - stateBlock.stamp > 3.0f )
      {
         float along = m_dot( targetBlock.target->lVelocity, profile.owner->lVelocity );
         float speed = targetBlock.target->lVelocity.lenf();
         if( along > 0.0f && speed > 15.0f )
         {
            stateBlock.subState = GeometryPick;
            updateOwnerRelativeGeometry( 0 );
         }
      }

      // Within 59 degrees of the owner's heading and the goal within 330: re-apply the picked
      // detent.
      Point3F fwd;
      profile.owner->transform.getRow( 1, &fwd );
      Point3F dir = targetBlock.target->transform.p;
      dir -= profile.owner->transform.p;
      dir.normalizef();
      float c = m_dot( fwd, dir );
      c = ( c >= 1.0f ) ? 1.0f : ( ( c <= -1.0f ) ? -1.0f : c );
      if( m_acos( c ) < SS_DEGREES( 59.0 ) && !( nav.goalDistance > 3.3e+02f ) )
         profile.throttleLevel[ SS_AI_THROTTLE_CAP ] *= stateBlock.pickedThrottle;
      break;
   }
   default:
      break;
   }
}

// A switch on the stage.  Stage 0 initialises and falls into stage 1; stages 2 and 3 test `go`
// directly.
//@WRITTEN 0x0042def0 SSAiTaskOwner::applyAttackManeuver
void SSAiTaskOwner::applyAttackManeuver( UInt8 go )
{
   SSAiTaskOwner *task = this;

   switch( (UInt32) task->stateBlock.subState )
   {
      case AttackStart:
         task->stamps.taskType   = SSAiTaskOwner::AiTaskSteer;
         task->stamps.mode       = AimObject;
         task->nav.throttleIndex = ThrottleCustom;
         task->stateBlock.subState  = AttackOrbit;

         task->stateBlock.range = m_distf( task->targetBlock.target->transform.p, task->profile.owner->transform.p );
         task->stateBlock.step  = 5e+01f / task->stateBlock.range;
         // falls into state 1

      case AttackOrbit:
      {
         // The owner's bearing in the target's frame.
         Point3F p;
         m_mul( task->profile.owner->transform.p, task->targetBlock.target->invTransform, &p );
         float ang = ( p.x == 0.0f && p.y == 0.0f ) ? 0.0f : m_atan( p.x, p.y );

         float diff = task->targetBlock.orbitAngle - ang;
         if( task->targetBlock.targetFlag )
            diff = ((Tank *) task->targetBlock.target)->hullHeading + diff;

         // Wrap against double pi, add/subtract a float 2pi.
         if( diff < -M_PI )
            diff = SS_TWO_PI_F + diff;
         else if( diff > M_PI )
            diff -= SS_TWO_PI_F;

         // |diff| against 4 degrees.
         if( ( ( diff > 0.0f ) ? diff : -diff ) > SS_DEGREES( 4.0 ) )
         {
            ang = ( ( diff > 0.0f ) ? task->stateBlock.step
                                                    : -task->stateBlock.step ) + ang;
            task->targetBlock.leadOffset.set( m_cos( ang ) * task->stateBlock.range,
                                                         m_sin( ang ) * task->stateBlock.range,
                                                         0.0f );
         }
         else
         {
            task->faceTarget();
            task->stamps.taskType  = SSAiTaskOwner::AiTaskSteer;
            task->stamps.mode      = AimHeading;
            task->stateBlock.subState = AttackHold;
         }
         break;
      }

      case AttackHold:
         if( go )
         {
            task->throttle = 0.0f;
            task->steer    = 0.0f;
            task->pushPreviousTaskTarget( SSAiTaskOwner::AiTaskCyclingMembers, 0 );
            task->profile.owner->processEvent( &LocalNavigationArrivedEvent( SS_AI_LOCAL_NAV_ARRIVED_EVENT, task->approach.eventPayload ) );
            m_mul( task->profile.owner->transform.p, task->targetBlock.target->invTransform,
                   &task->targetBlock.leadOffset );
            task->stamps.mode      = AimObject;
            task->stateBlock.subState = AttackRelease;
         }
         else
            task->faceTarget();
         break;

      case AttackRelease:
         if( go )
         {
            task->faceTarget();
            task->stamps.taskType  = SSAiTaskOwner::AiTaskSteer;
            task->stamps.mode      = AimHeading;
            task->stateBlock.subState = AttackHold;
         }
         break;

      default:
         break;
   }
}

// The name of the maneuver a task is in (a jump table over `stateBlock.state`), for the debug print below.
//@ 0x0042e404
const char *SSAiTaskOwner::maneuverName()
{
   switch( stateBlock.state )
   {
      case ManeuverStraightIn: return "StraightIn";
      case ManeuverSnipe: return "Snipe";
      case ManeuverRam: return "Ram";
      case ManeuverStrafe: return "Strafe";
      case ManeuverFlank: return "Flank";
      case ManeuverCircle: return "Circle";
      case ManeuverFormation: return "Formation";
      case ManeuverNone: return "No Maneuver";
   }
   return "?";
}

// n = 60 beyond 200 units, else (int)(0.3 * distance), the int widened back to float and truncated
// again.  n == 0 gives 0.  Otherwise the next weave distance is getInt() * 2^-32 * n, and the
// result is 1.  The generator is ssAiManeuverRandom.
//@WRITTEN 0x0042e46c SSAiTaskOwner::rollRandomWithinRange
UInt8 SSAiTaskOwner::rollRandomWithinRange()
{
   SSAiTaskOwner *task = this;
   const Int32 n = (Int32) ( ( task->nav.goalDistance > 2e+02f )
                             ? 6e+01f
                             : (float) (Int32) ( task->nav.goalDistance * 0.3f ) );
   if( n == 0 )
      return 0;

   task->weave.weaveLimit = ssAiManeuverRandom.getFloat( n );
   return 1;
}

// A weave: the side (0 off, 1, 2), the reference direction, where the weave started and how far to
// run before switching sides.
//@WRITTEN 0x0042e4f8 SSAiTaskOwner::computeThrottle
void SSAiTaskOwner::computeThrottle()
{
   // Off, and already throttling past 0.1: leave it.
   if( this->weave.weaveState == 0 )
   {
      if( ( ( this->steer > 0.0f ) ? this->steer
                                              : -this->steer ) > 0.1f )
         return;
   }

   if( this->nav.goalDistance < 1.0f )
   {
      this->weave.weaveState = 0;
      return;
   }

   Point2F pos = flatPoint( this->profile.owner->transform.p );

   Point3F row1;
   this->profile.owner->transform.getRow( 1, &row1 );
   Point2F fwd( row1.x, row1.y );

   Point2F toGoal( this->nav.goal.x, this->nav.goal.y );
   toGoal -= pos;
   toGoal.normalize();

   if( this->weave.weaveState == 0 )
   {
      this->weave.weaveOrigin = pos;
      this->weave.weaveDir    = toGoal;
      this->weave.weaveState  = 1;
      if( !rollRandomWithinRange() )
      {
         this->weave.weaveState = 0;
         return;
      }
   }
   else if( this->stamps.mode == AimObject )
   {
      // Re-aim the reference at the goal from where the weave started.
      this->weave.weaveDir( this->nav.goal.x, this->nav.goal.y );
      this->weave.weaveDir -= this->weave.weaveOrigin;
      this->weave.weaveDir.normalize();
   }

   // Which side of the reference the owner faces: 0 (parallel), 1, 2.
   Point2F perp( -fwd.y, fwd.x );
   const float s = m_dot( perp, this->weave.weaveDir );
   Int32 side;
   if( IsZero( s ) )
      side = 0;
   else
      side = ( s < 0.0f ) ? 1 : 2;

   if( side == this->weave.weaveState )
   {
      // Distance run along the reference since the weave started.
      const float c = clampUnit( m_dot( fwd, this->weave.weaveDir ) );
      const float along = m_dist( pos, this->weave.weaveOrigin ) * c;

      if( !( along < this->weave.weaveLimit ) )
      {
         this->weave.weaveState = ( this->weave.weaveState == 1 ) ? 2 : 1;
         this->weave.weaveOrigin = pos;
         this->weave.weaveDir    = toGoal;
         if( !rollRandomWithinRange() )
         {
            this->weave.weaveState = 0;
            return;
         }
      }
   }

   // toGoal is argument one.
   const float g = clampUnit( m_dot( toGoal, fwd ) );

   if( !( g > 0.0f ) )
   {
      this->weave.weaveState = 0;
      this->steer = 0.0f;
      return;
   }

   // 30 degrees or more off the goal while facing the weave's own side: no throttle.
   if( m_acos( g ) < SS_DEGREES( 30.0 ) || side != this->weave.weaveState )
      this->steer = ( this->weave.weaveState == 1 ) ? 1.0f : -1.0f;
   else
      this->steer = 0.0f;
}

// The name of the throttle mode a task is in: its index into the throttle table, 0..3.
//@WRITTEN 0x0042ea24 SSAiTaskOwner::throttleModeName
const char *SSAiTaskOwner::throttleModeName()
{
   switch( nav.throttleIndex )
   {
      case ThrottleLow: return "Low";
      case ThrottleMedium: return "Medium";
      case ThrottleHigh: return "High";
      case ThrottleCustom: return "Custom";
   }
   return "?";
}

// The AI's throttle debug print: in the absolute mode (1) the throttle level's name, the
// throttle command, the speed that command asks for (the engine's speed, held to the definition's top speed, times the command) and the
// speed the owner has; in the relative mode (2) the maneuver, the target's name and the maneuver's sub-state as a letter.
//@ 0x0042ea54
void SSAiTaskOwner::printThrottleDebug()
{
   switch( stamps.mode )
   {
      case AimPoint:
         Console->printf( "Absolute, %s, throttle:%f, target Speed:%f, actual speed:%f", throttleModeName(),
                          (double) throttle,
                          (double) ( cappedEngineSpeed( profile.owner ) * throttle ),
                          (double) m_Point3F_len( &profile.owner->lVelocity ) );
         break;
      case AimObject:
         Console->printf( "%s: %s, state=%c", maneuverName(), targetBlock.target->getName(),
                          (char) stateBlock.subState + 'A' );
         break;
   }
}

// Copies the target's whole TMat3F (13 dwords, flags word included) to matOut and writes the lead
// point through the target's transform to pointOut.  The target is read twice, and the second read
// is after the copy: if matOut aliases the task the copy can change the target and the multiply
// then uses the new value, so hoisting one read is a different program.  The matrix is copied as
// dwords, not floats, so a signalling NaN is not canonicalised.  The target is not tested for null.
void SSAiTaskOwner::copyOwnerTransformAndPoint( void *matOut, float *pointOut )
{
   SSAiTaskOwner *task = this;
   *(SSLtcTransformCopy *) matOut = *(const SSLtcTransformCopy *) &task->targetBlock.target->transform;

   m_mul( task->targetBlock.leadOffset, task->targetBlock.target->transform, (Point3F *) pointOut );
}

// With no owner the check is skipped; with an owner whose permit bit is clear the call is
// refused.  A change of state stores it, clears the weave side, and in maneuver 4 with a non-zero
// state sets the follow-up value to 1.0f (an immediate).
//@WRITTEN 0x0042ebc0 SSAiTaskOwner::setStateIfPermitted
void SSAiTaskOwner::setStateIfPermitted( UInt8 state )
{
   SSAiTaskOwner *task = this;      // the original argument is untyped; every caller passes a task owner

   // No null test on `this` itself: the owner is read through it unconditionally.
   Vehicle *owner = task->profile.owner;

   // The permission is inverted: a null owner is permitted.
   if( owner != 0 )
   {
      Int32 permitted = ( owner->orderFlagsByte( 1 ) & SSSS_OWNER_PERMIT_BIT ) != 0;
      if( !permitted )
         return;
   }

   if( task->flags.zigzag == state )
      return;

   task->flags.zigzag = state;
   task->weave.weaveState = 0;

   if( task->stateBlock.state == ManeuverStrafe && state != 0 )
      task->stateBlock.pickedThrottle = 1.0f;
}

// Append to the global object list (HercPlugin's console callback calls it twice).
//@WRITTEN 0x0042ec0c appendGlobalObject
void appendGlobalObject( SimObject *in_object )
{
   gSSAiTrackedObjects.push_back( in_object );
}

//@WRITTEN 0x0042ec44 clearGlobalObjectVector
void clearGlobalObjectVector( void )
{
   gSSAiTrackedObjects.clear();
}
