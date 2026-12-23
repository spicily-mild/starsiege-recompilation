#ifndef _SSONADDINIT_H_
#define _SSONADDINIT_H_

//
// ssOnAddInit.h -- the two sub-objects Vehicle::onAdd allocates and constructs; the
// code is in ssOnAddInit.cpp.
//
//   SSAiTaskOwner::SSAiTaskOwner   the AI task owner, 0x19c bytes
//   TimedTransition::TimedTransition   one control axis (inc/ssControlAxis.h), 0x78 bytes
//
// Each allocation is an operator new of a fixed size followed by a null test that skips the
// constructor and stores the null anyway (the task owner into its Vehicle member; then
// the four control axes into theirs). Both constructors return `this`.
//
// The task owner constructor calls setStateIfPermitted( this, 0 ), a no-op there (the state word
// is zeroed and the permit flag is already 0) but called as in the original. Its ten memsets tile the body from the
// state word to the end in the
// original order, not sorted; a few bytes at the head and at the tail are never written. A few redundant
// stores are kept.
//
// The task owner's members are mostly read through raw offsets by ssAiManeuver and the AI leaves.
class SSAiTaskVec3
{
public:
   Int32 x, y, z;

   void clear() { x = 0; y = 0; z = 0; }
};

class Vehicle;
class SimObject;

// The block the constructor clears first and initTaskOwnerAndTarget fills: the owning
// vehicle, the definition's collision radius, a flag, and the throttle table derived from the owner's definition.
//
// The table is throttle, not steer. The AI's pick of a level is stored to the task's first word by
// updateAvoidObstacle, and the vehicles read the first word as the speed command and
// the second as the turn command (Tank: yaw rate = steeringRateCap * the turn command;
// Tank::steerCommand, the replicated steering value, is the turn command). Entries 0..2 are the forward detents,
// entry 3 the forward cap that updateFacingFromVelocity rescales every tick; entries 4..7 are the same four
// in reverse (cap = -cap). The index into the table is task.nav.throttleIndex, +4 while task.reverse is set.
enum
{
   SS_AI_THROTTLE_CAP        = 3,   // table entry the facing update rewrites; 1.0f at construction
   SS_AI_THROTTLE_REVERSE    = 4,   // added to the index when the task is running in reverse
   SS_AI_THROTTLE_CAP_NEG    = 7    // -[SS_AI_THROTTLE_CAP]
};

// The bits of SSAiTaskScan::scanFlags that ssAiPlanApproachWithLineOfSight sets and clears.  The left and right
// pairs are "blocked" (with which probe height found it) and "probed" (which probe ran last tick).
enum
{
   ScanLeftBlocked           = 0x001,
   ScanRightBlocked          = 0x002,
   ScanForwardLineOfSight    = 0x004,
   ScanLeftBlockedHigh       = 0x008,
   ScanLeftBlockedLow        = 0x010,
   ScanRightBlockedHigh      = 0x020,
   ScanRightBlockedLow       = 0x040,
   ScanLeftHighProbed        = 0x080,
   ScanLeftLowProbed         = 0x100,
   ScanRightHighProbed       = 0x200,
   ScanRightLowProbed        = 0x400,
   ScanLeftHighBlocked       = ScanLeftBlocked | ScanLeftBlockedHigh,
   ScanLeftLowBlocked        = ScanLeftBlocked | ScanLeftBlockedLow,
   ScanRightHighBlocked      = ScanRightBlocked | ScanRightBlockedHigh,
   ScanRightLowBlocked       = ScanRightBlocked | ScanRightBlockedLow
};

struct SSAiTaskProfile
{
   Vehicle *owner;       // the vehicle
   float  collisionRadius;                 // the definition's collision radius (the stack argument); the scan's probe half-width
   UInt8  ordinary;                   // initTaskOwnerAndTarget's cl
   float throttleLevel[ 8 ];   // forward detents low/high/full ( ( definition[0x18c], [0x190] - 0.01 ) / maxSpeed, or 0.35f / 0.7f / 1.0f ), the cap (1.0f), then the negatives
   float  invMaxSpeed;            // 1.0f / definition[0x7c]
   float  acceleration;                  // definition[0x78], copied as a dword
   float  accelFraction;             // acceleration * invMaxSpeed
};

// One probe result of scanForFiringOpportunity: the object the probe struck, the surface normal there, the
// distance along the probe and the point struck (0x20 bytes).  The task keeps three (left, centre, right).
struct SSAiHitRecord
{
   SimObject *object;
   Point3F normal;            // rotated into the owner's frame, its x picks the side to turn away to
   float   distance;
   Point3F point;             // the point struck; the avoid arm subtracts the owner's position from it
};

enum SSAiManeuver                  // stateBlock.state, named as maneuverName() prints it
{
   ManeuverNone = 0,
   ManeuverStraightIn = 1,
   ManeuverSnipe = 2,
   ManeuverRam = 3,
   ManeuverStrafe = 4,
   ManeuverFlank = 5,
   ManeuverCircle = 6,
   ManeuverFormation = 7
};

enum SSAiThrottleMode { ThrottleLow = 0, ThrottleMedium = 1, ThrottleHigh = 2, ThrottleCustom = 3 };   // nav.throttleIndex

struct FormationDefinition;
class SSAiTaskOwner
{
  public:
   // stamps.taskType, the task the owner is running; setTaskTargetAndStamp's switch dispatches on it.
   enum TaskType
   {
      AiTaskNone = 0,              // no task
      AiTaskSteer = 1,             // turns to the heading error (computeHeadingErrorWrapped / shouldAbortAttackRun); the default start
      AiTaskDriveToGoal = 2,       // updateDriveToGoal: drives to the goal; set when the target is behind or mode 2 gives up
      AiTaskAvoidObstacle = 3,     // updateAvoidObstacle: steers around what planApproachWithLineOfSight found in the way
      AiTaskApproach = 4,          // computeApproachHeadingForState
      AiTaskCyclingMembers = 5,    // the squad guard walks its group; the dispatch clears it back to none
      AiTaskScanFire = 6,          // scanForFiringOpportunityIfCoolDownElapsed
      AiTaskSettled = 7            // initBankPreferenceForTask: the collision reaction settled on the third trip
   };
   // stamps.mode, what the task is aimed at; printThrottleDebug calls AimPoint "Absolute" and AimObject "relative".
   enum AimMode
   {
      AimNone = 0,                 // no target
      AimPoint = 1,                // a goal point (setAiTargetPointClearingObject, retargetTaskToPoint)
      AimObject = 2,               // a target object, with a maneuver (setTargetObject)
      AimOrbit = 3,                // orbits the target (setOrbitTarget)
      AimHeading = 4               // holds a heading (setAiTargetObjectWithParams)
   };
   // stateBlock.subState: each maneuver update function has its own stages, 0 first.  Where a stage has
   // no name here the function has no arm for it.
   enum MaintainRangeState { MaintainRangeCheck = 0, MaintainRangeClose = 1, MaintainRangeTurn = 3 };   // updateMaintainRangeTask
   enum OrbitState { OrbitPlace = 0, OrbitAdvance = 1, OrbitAlign = 2, OrbitTurn = 3, OrbitHold = 4 };   // computeManeuverHeading
   // initManeuverStateDefaults: Reset aims at the target with a custom throttle; WaitForGo resets again once `go`;
   // Begin starts the five-second reverse (promoteCollisionState moves WaitForGo to it); Reverse runs it until the time is up.
   enum BackOffState { BackOffReset = 0, BackOffWaitForGo = 1, BackOffBegin = 2, BackOffReverse = 3 };
   enum FlankState { FlankPick = 0, FlankMove = 1, FlankOrbit = 2, FlankTurn = 3, FlankHold = 4 };      // updateManeuverStateAndTarget
   enum GeometryState { GeometryPick = 0, GeometryTrack = 1 };                                         // updateOwnerRelativeGeometry
   enum AttackState { AttackStart = 0, AttackOrbit = 1, AttackHold = 2, AttackRelease = 3 };           // applyAttackManeuver
   // The two outputs the vehicle reads, and a disable byte.
   float throttle;    // speed command, -1..+1.  Written as an integer zero by several arms
   float steer;       // turn command, -1..+1 (heading error / turn limit)
   UInt8  disabled;                 // non-zero: planApproachWithLineOfSight returns 0; squad orders set it (ssSquadOrder.cpp:2315)
   SSAiTaskProfile profile;           // (0x38 bytes)
   struct SSAiTaskNav               // (0x34 bytes): where the task is steering to
   {
      SSAiTaskNav() {}
      Point3F goal;                  // the point the task steers at
      UInt8  useAltGoal;             // selects altGoal over goal
      Int32  throttleIndex;          // index into profile.throttleLevel
      Point3F altGoal;
      float  goalDistance;           // updateDistanceToOwner's only output: 2-D distance owner -> goal
      float heading;   // radians; computeHeadingFromVector of the transform, or that plus a waypoint offset
      float  eventPeriod;            // added to nextEventTime when the event is posted
      float  nextEventTime;
      float arriveRadius;   // within this the owner has arrived; 20.0f after clearTaskRuntimeFields
   } nav;
   struct SSAiTaskTarget            // (0x28 bytes)
  {
      SSAiTaskTarget() {}
      Vehicle *target;  // the task's target vehicle (maybeUpdateLocomotionAnimation reads its flags and scope stamp)
      SimObject *waypointTarget;       // the object retargetToNearestWaypoint re-targets to
      Point3F leadOffset;                                              // target-local lead offset; zero = no lead, else run through the target's transform
      float orbitAngle;   // radians (written back; A:)
      float leadBlend;   // how far the goal is pulled back towards the owner when there is no lead
      Int32  waypointIndex;        // retargetToNearestWaypoint's current record (the formation slot); also the index of the heading offset
      const FormationDefinition *formation;   // the formation: point[], heading[]
      UInt8  eventSent;            // latch: set when the event is posted
      UInt8  stalled;              // cleared at the top of updateFacingFromVelocity, set on its four give-up arms
      UInt8  targetFlag;           // squad orders set it from the target's type bit; the orbit arm reads it as its live latch
      UInt8  holdHeading;          // keep the stored heading instead of retargeting
   } targetBlock;
   struct SSAiTaskStamps            // (0x44 bytes): the task type and its bookkeeping
   {
      SSAiTaskStamps() {}
      float  lastStampTime;        // the clock when setTaskTargetAndStamp last ran
      Int32  taskType;
      Int32  prevTaskType;         // pushPreviousTaskTarget's whole point
      Int32  mode;
      Int32  pendingMode;          // writes 2; folds it into mode
      UInt8  cooling;              // gate of the cooldown check; cleared by pushPreviousTaskTarget
      UInt8  stamped;              // gate of the approach plan; cleared by setTaskTargetAndStamp when its stamp is zero
      UInt8  abortRun;             // cleared at the top of both cooldown/range updates
      Int32  pushed;               // clearTaskRuntimeFields writes 1 on the arm that pushes the previous target
      UInt8  reverse;              // run in reverse: negates the owner's forward vector, picks the negative half of the throttle table
      const Point3F *requestedTarget;   // the point to steer at (setTaskTargetAndStamp's second argument), or none
      union { float scanStamp; UInt32 scanStampBits; };   // clock at the last firing scan
      float  coolStamp;            // clock when the cooldown began
      Int32  stamp;                // setTaskTargetAndStamp's third argument; pushPreviousTaskTarget passes it back plus one
      UInt8  reservedAfterStamp[ 4 ];     // never referenced
      Int32  d4;
      SSAiTaskVec3 bankRef;        // dotted against the owner's forward row by initBankPreferenceForTask
   } stamps;
   void setThrottleIndexUnlessTargeted( Int32 index ) { if( targetBlock.target == 0 ) nav.throttleIndex = index; }   // the chatter subject command (Vehicle::setChatterSubjectAndTaskTarget)
   bool hasTask() const { return stamps.taskType == AiTaskNone ? false : true; }   // the owner's task type is set (Tank::integrateSteeringAndHeading, updateGroundLocomotionState)
   bool isApproachTask() const { return stamps.taskType == AiTaskApproach ? true : false; }
   // The task's throttle, latching whether the task is the approach task (the locomotion's acceleration clamp is off then):
   // Tank::updateGroundLocomotionState and the Herc's.  A static inline taking the task differs.
   float throttleNotingApproach( bool &isApproach ) const { isApproach = isApproachTask(); return throttle; }
   struct SSAiTaskState             // (0x1c bytes)
  {
      Int32 state;               // the task state: 7 = settled (maybeUpdateLocomotionAnimation); the second switch, dispatchManeuverByType
      Int32 subState;            // the arm's own state ('s table)
      union { float stamp; UInt32 stampBits; };   // the clock at the geometry pick; the maneuver's deadline
      Int32 side;                // which side was picked, 0 or 1
      float range;               // |target - owner| at the attack start
      float step;
      float pickedThrottle;      // the forward detent picked /19/24; multiplies the cap
  } stateBlock;
   struct SSAiTaskScan              // (0x70 bytes): scanForFiringOpportunity's results
   {
      BitSet32 scanFlags;           // which probes are blocked / seen (bit 0..2,; masks set)
      SSAiHitRecord *nearestHit;    // the hit the avoid arm steers around (its distance and point)
      SSAiHitRecord hitLeft;
      SSAiHitRecord hitCentre;
      SSAiHitRecord hitRight;
      float probeZ;   // stepped by 1.0f and wrapped to 0.1f; 999.0f after clearTaskRuntimeFields
      float fireZ;    // latched, read by the scan; 999.0f after clearTaskRuntimeFields
   } scan;
   struct SSAiTaskApproach          // (0x0c bytes)
   {
      float  approachDistance;      // the goal distance when the approach began
      float approachGain;   // the throttle then in force, copied as a dword
      Int32  eventPayload;          // the only payload either posted event carries
   } approach;
   struct SSAiTaskWeave             // (0x18 bytes): computeAiThrottle's zigzag
   {
      SSAiTaskWeave() {}
      Int32  weaveState;            // 0 / 1 / 2
      Point2F weaveDir;
      Point2F weaveOrigin;
      float  weaveLimit;            // rollRandomWithinRange's only output
   } weave;
   struct SSAiTaskFlags             // (4 bytes): bytes 0..2 are set to 1 by the constructor, byte 3 is the state byte
   {
      UInt8  active;
      UInt8  engage;                // reads; and set it; updateManeuverStateAndTarget clears it on entry
      UInt8  noStall;
      UInt8  zigzag;                // the state byte SSAiTaskOwner::setStateIfPermitted owns (ssAiStateNet.cpp:252 passes zigzag764 > 0.5f); gates computeAiThrottle
   } flags;
   struct SSAiTaskLatches           // (2 bytes)
   {
      UInt8  runtimeLatch;          // cleared by clearTaskRuntimeFields; no reader found
      UInt8  lineOfSightLatch;      // updateMaintainRangeTask tests and sets it
   } latches;

   SSAiTaskOwner();

   void faceTarget();                                // the heading from the owner to the target
   void updateManeuverStateAndTarget( UInt8 go );    // the state 5 arm of the maneuver dispatch
   void updateOwnerRelativeGeometry( UInt8 go );
   // the alternate goal past the object a probe hit (40 units along the probe for terrain, else past
   // the object's box), then the task that drives to it.
   void computeDistanceToContainerBounds( SimObject *object, struct SSAiProbe *probe );
   // the angle, in the ground plane, between the owner's forward row and the direction to the target.
   float computeBearingToTarget();
   // true when the heading error is within a degree; else outRate is the turn rate (clamped to
   // turnLimit) and outTime how long it takes.  outAngle is the heading error (reversed past 100 degrees).
   UInt8 shouldAbortAttackRun( float *outTime, float *outRate, float dt, float turnLimit, float *outAngle );

   // Takes a vehicle, a flag and a radius: bind the owner and derive its
   // steering profile from the owner's definition (a HercDefinition, by the dynamic_cast it makes).
   void initTaskOwnerAndTarget( Vehicle *vehicle, UInt8 flag, float radius );
   // The engage byte's setter: a by-value parameter; a plain assignment stores through the owner.
   void setEngage( bool on ) { flags.engage = on; }
   const char *throttleModeName();                      // "Low", "Medium", "High", "Custom" or "?" by nav.throttleIndex
   const char *maneuverName();                           // the name of stateBlock.state
   void printThrottleDebug();                            // the throttle / maneuver debug line

   // Takes a target, a local point and a payload: aim the task at an object, or at the
   // world point the object's transform turns localPoint into.
   void setTargetObject( SimObject *target, const Point3F *localPoint, Int32 payload );

   // setTargetObject with the target looked up by id through the owner's manager.
   void setTargetObjectById( SimObjectId id, const Point3F *localPoint, Int32 payload );

   // Takes a reach: one forward probe, then a left and a right one; the side with the
   // longer free distance becomes scan.nearestHit.
   UInt8 planApproachWithLineOfSight( float reach );

   // Takes the other object: react to a collision contact (the Tank's and the Herc's collision walks).
   void shouldReact( SimObject *other );
   // stateBlock.subState 1 -> 2.
   void promoteCollisionState();
   void pushPreviousTaskTarget( Int32 newTaskType, UInt8 restamp );
   void setTaskTargetMode( Int32 mode );
   void setStateIfPermitted( UInt8 state );
   void aimClearTaskRuntimeFields();
   void setAiTargetPointClearingObject( const float *pt, void *tag );
   void setAiTargetObjectWithParams( void *target, float param );
   void applyTaskCommandEvent( class TaskCommandEvent *ev );
   void setOrbitTarget( SimObject *target, SimObjectId tag, float orbitAngle, float bias );
   bool findNearestWaypointAhead( SimSet *set, const FormationDefinition *path, Int32 currentRecordIndex, Int32 *outObjectIndex, Int32 *outRecordIndex );   // uses no member
   void setTaskTargetAndStamp( const Point3F *target, Int32 stamp );
   void clearTaskOnTargetDeleted( SimObject *in_deletedObject );
   void updateDistanceToOwner();
   bool traceLineOfFire( SSAiProbe *segment, SSAiHitRecord *hit, UInt8 flag, void *aux );
   void retargetToNearestWaypoint();
   void scanForFiringOpportunity();
   void copyOwnerTransformAndPoint( void *matOut, float *pointOut );
   bool targetFacesAwayFromOwner();
   UInt8 shouldEngageCurrentTarget();
   UInt8 rollRandomWithinRange();
   void initManeuverStateDefaults( UInt8 go );
   void getOwnerSpeedAndClosingRate( float *outSpeed, float *outStopDistance );
   float getNormalizedFacing2D( Point2F *outFacing, Point2F *outToGoal );
   void fwdUpdateMaintainRangeTask( UInt8 go );
   void computeManeuverHeading( UInt8 go );
   void computeHeadingErrorWrapped( UInt8 force, float dt );
   void setAiTargetObjectAtHeading( SimObject *object, void *payload, float offset );
   void retargetTaskToPoint( const Point3F *pt, Int32 throttleIndex, Int32 payload );
   void clearTaskTargetFields();
   void clearTaskTargetAndPushPrevious();
   void assignAiWaypointOrPathTarget( SimObject *target,
                                     const FormationDefinition *formation, Int32 slot );
   void updateMaintainRangeTask( UInt8 go, float nearRange, float farRange );
   void updateFacingFromVelocity( float dt );
   void updateAvoidObstacle( float /* unused */ );
   void dispatchManeuverByType( UInt8 go );
   void computeThrottle();
   void applyAttackManeuver( UInt8 go );
   void updateDriveToGoal( float dt );
   void shouldAbortAttackRun( float dt );
   void scanForFiringOpportunityIfCoolDownElapsed();
   void initBankPreferenceForTask();
   void computeApproachHeadingForState( float /* unused */ );
};


// TimedTransition::TimedTransition (declared in inc/ssControlAxis.h), four per vehicle.
// Its stores: three 16-byte blocks zeroed (the modes), Timer::Timer and
// Timer::reset on holdTimer, the state = 1, and zeros in six more fields, the last a byte.
//
// It also writes a trailing byte, which TimedTransition (0x74 bytes, ending at
// latchValue) has no member for; the object is 0x78. `target` and `velocityLimit`
// are left unwritten, as in the original; initModeFlags sets velocityLimit at spawn.


#endif
