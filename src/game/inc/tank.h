#ifndef _TANK_H_
#define _TANK_H_

//=================================================================================================
//
//    RTTI descriptor  'Tank', sizeof 0xcf0, base Vehicle (0xb30) at +0, one destructible
//                                 member: Resource<SimActionMap> (descriptor)
//    vtable  (fifteen own slots)
//    constructors  Tank()                    the TaggedClass create's
//                     Tank( key, ownerClient )  the spawn's
//    destructor  a vtable slot; byte-for-byte ~Herc but the vtable
//    registration  TaggedClass<Tank>, tags 'TANK' (0x4b4e4154) and 0x10b
//
// The original Vehicle is this tree's Vehicle (inc/ssVehicleClass.h, the
// transcription, 0xb30 bytes), so that is the base, exactly as SSHercObject's.
//
// Replaces Tribes' `class Tank : public Vehicle` (fear/inc/tank.h, tank.cpp until today).
// That class is NOT in Starsiege.exe: its base was the Tribes Vehicle (since deleted; StaticBase, 2,384 B) where the
// original Tank's is the 0xb30 Vehicle on SimMovement, its sizeof was 2,400 against 0xcf0, and its
// whole datablock half -- Tank::TankData, registered as "TankData" with "maxGrade"/"suspension" by
// FearDynamicDataPlugin.cpp -- has no string in the original image ("TankData", "maxGrade",
// "suspension", "VehicleData": zero occurrences).  TankPersTag (fear/inc/FearDcl.h) went with it.
//
// Current overrides, including
// processQuery, are declared on Tank below; their callees live in their named modules.
//
// At its original tags. TaggedClass<Tank> takes 'TANK' and 0x10b, exactly as the original registration
// stores them. Until then the class sat at the Tribes tree tag TankPersTag and 'TANK' belonged to
// SSTankLoadout, a join stand-in that decoded the .fvh and returned no SimObject: a mission's tank records
// loaded and were dropped, so their groups stayed empty. The class now carries the original read (
// LZH wrap, Vehicle::read = ssRead, getVehicleDefinition). Overrides written as members: initState (both
// constructors end with it), onAdd, onRemove, onDeleteNotify, processArguments, inspectRead, inspectWrite;
// tank.cpp lists what is still the inherited Vehicle's.
//=================================================================================================

#include <ssVehicleClass.h>
#include <soundFX.h>
#include <timer.h>
#include <ssTimeSlice.h>
#include <resManager.h>
#include <ts_shapeInst.h>

class SimActionMap;
class SimObjectTransformEvent;
class SimActionEvent;
class Inspect;
class SimCameraQuery;
struct SimRenderQueryImage;

// The tread animation block (0x24 bytes; initState clears it with one memset).  createAnimationThreads
// (the client's spawn) builds the threads and finds the five sequence indices by name; updateLocomotionAnimation
// (each client tick) drives them.  The sequence names are original strings.
struct TankTreadAnimation
{
   UInt8   usesSequences;                       // 0 = the flat arm (rates only), 1 = the sequence arm: both tread sequences exist
   UInt8   animating;                    // the whole routine's gate: at least one tread sequence exists
   TS::ShapeInstance::Thread *leftTread;    // left tread
   TS::ShapeInstance::Thread *rightTread;   // right tread
   TS::ShapeInstance::Thread *singleTread;   // the single tread of a shape with one tread sequence ("Seq04_Read_Tread", else "Seq01_Tread")
   Int32   leftForward;                // "Seq03_Left_Tread" index
   Int32   leftReverse;                // "Seq05_Left_Rev"
   Int32   rightForward;               // "Seq02_Right_Tread"
   Int32   rightReverse;               // "Seq04_Right_Rev"
   Int32   standing;                       // "Seq06_stand"
};

// The replication-state member: the original constructors reach it by address and no store, an inline
// constructor that leaves only the address.  Same stand-in as the Herc's SSHercReplicateStamp (inc/herc.h).
// The real type is not recovered; the never-read `self` is a stand-in.  initState's memset of 0x54 bytes from here
// says the original member is a struct covering the whole replication block, as the Flyer's
// SSFlReplicateState.  Ruled out (each drops the lea): `{}` (also out of class, also declared first), no constructor,
// `{}` plus `~X() {}`, `{ reset(); }` with an empty inline reset, `{ AssertFatal(...); }` (compiled out to `{}`),
// `{ value; }`, `: value()` (stores 0), a base class with `{}`, Tribes' old darkstar SimTime shape (Sim/inc/simTime.h),
// and an empty inline member called on it from Tank's constructor body.  How bcc32 leaves such a lea elsewhere: an
// empty member constructor (Point3F, Box3F) followed later in the same constructor by an inline member call on that
// member (Vehicle's `aimLimitsFull.set(...)`, SimMovement's `boundingBox.fMin.set`): remove the call and the address-only load goes.
// Nothing in the Tank constructors touches the member later, so the cause here is still unknown.
class SSTankReplicateStamp
{
public:
   float value;
   SSTankReplicateStamp() { Int32 *self = (Int32 *) this; }
};

class Tank : public Vehicle
{
   typedef Vehicle Parent;

  public:
   // THE TANK'S OWN storage, at the offsets the original code uses -----------
   // (constructors, destructor and initState; the
   // names follow the offsets.)
   Resource<SimActionMap> controlActionMap; // the descriptor's one destructible member; the
                                          //         destructor unlocks it
   // The replicated movement snapshot (initState memset, 0x34 bytes): the ghost unpack fills it,
   // Tank::applyMovementSnapshotToTransform reads it.  Floats the original code moves as dwords.
   float   snapSampleTime;                 // the newest replicated sample's timestamp
   float   snapHeading;                // the replicated heading, radians
   float   snapYawRate;                   // the replicated yaw rate (the tracked object's aVelocity.z)
   Point3F snapPosition;               // the replicated position
   Point3F snapVelocity;                  // replicated velocity
   float   snapThrottle;                  // the replicated throttle command (the tracked object's throttleCommand): the LATE 6-bit value
                                          //         of packUpdate, the curThrottle write, read back by unpackUpdate;
                                          //         ssTankLoco turns it into throttleCommandRate copies it from the tracked object
   float   snapSteer;                     // the replicated steering command (the tracked object's steerCommand): the early 6-bit value
                                          //         of packUpdate, the curSteer writes, read back;
                                          //         turns it into steerCommandRate copies it from the tracked object
   float   snapAimAngle;                  // the replicated aim angle
   float   snapHullHeading;                    // the replicated hull heading
   SSTankReplicateStamp lastReplicateTime;           // the time of the last replicateSpawnState pass: its rate gate (now - this < 0.0167f returns) and
                                          //         its refresh.  no store; cleared by memset; warpMovementToEventTransform
                                          //         backdates it (snapshotTimeSlice.lastSlice minus 1.0f) so the next pass is never gated
   // The replication shadow And the quantised block: replicateSpawnState fills the second from the live
   // floats and keeps the first as what it last flagged; packUpdate sends the second.
   Int32   shadowUnused;                       // nothing in the image writes it
   Int32   sentTransformHeading;                  // \ the heading and the angle, 16 bits each, flagged together (0x1000)
   Int32   sentYawRate;                  // /
   Point3I sentVelocity;               // the linear velocity, 12 bits each (0x2000)
   Int32   sentThrottle;               // the throttle unit value, 0..62 (0x8000)
   Int32   sentSteer;                  // the steer unit value, 0..62 (0x10000)
   Int32   sentAimAngle;                  // \ the aim angle range value (5 bits) and the hull heading (8 bits): setMaskBits( 0x20 ) at once
   Int32   sentHullHeading;                // /
   Int32   curTimeScaled;                    // now * 256
   Int32   curTransformHeading;
   Int32   curYawRate;
   Point3I curVelocity;
   Int32   curThrottle;
   Int32   curSteer;
   Int32   curAimAngle;
   Int32   curHullHeading;
   Timer   updateAgeTimer;                // Timer; reset at the top of every unpackUpdate, and the client movement tick
                                          //         does nothing once its elapsed time passes 2.0f
   Timer   fullStateResendTimer;          // Timer; the server tick resets it and raises setMaskBits(0x1bdec) when its elapsed time passes 7.0f
   UInt8   snapshotReserved;
   UInt8   snapshotReceived;
   Int32   ghostState;                    // updateTrackedHeading's three-state arrival counter: bumped on entry, 1 = hard snap, 2 = skip the lag correction
   enum GhostState { GhostSnap = 1, GhostFirstArrival = 2 };   // ghostState counts ticks from these: 1 hard-snaps to the snapshot, 2 skips the lag correction
   float   arriveTime;                 // when the current sample is due
   float   prevSampleTime;                 // the previous sample's timestamp
   Point3F ghostVelocity;                 // the replicated linear velocity the client blends lVelocity toward (interpolateGhostVelocity)
   float   ghostYawRate;                  // the replicated yaw rate, the target for aVelocity.z
   float   ghostThrottle;                 // the replicated throttle command (copy of snapThrottle), the blend target for throttleCommand
   float   ghostSteer;                    // the replicated steering command (copy of snapSteer), the blend target for steerCommand
   bool    remoteTaskActive;              // the flag the sender writes from "the owner has an AI task" (] != 0, packUpdate) and unpackUpdate
                                          //         reads first; always OR'd with inDemoPlayback (gateBits)
   float   aimTarget;                     // the replicated aim angle advanceGroundMovement steps toward
   float   aimRate;                    // ( target - live ) / dt
   float   headingTarget;                 // the replicated hull heading advanceGroundMovement steps toward
   float   headingRate;                   // ( target - live ) / dt
   UInt8   initialSnapshotReceived;
   SSTimeSlice snapshotTimeSlice;            // the 0x0c-byte time-slice record (lastElapsed, prevSlice); initState memset
   UInt8   publishAsEvent;                       // (ssTankLoco.h OffPostEventC38) the 0x10-byte memset's last byte
   UInt8   publishAsEventPad[ 3 ];
   UInt8   steerLatch;                       // handleAxisInputEvent's 0x7a180 / 0x7a181 latch pair
   UInt8   steerLatchPad[ 7 ];
   float   steerHold;                  // the latched steering target (ssTankLoco.h OffSteerHoldC44): the yaw axis' current at 0x7a181
   UInt8   steerHeld;                  // the latch is armed
   UInt8   steerHeldPad[ 3 ];
   float   lookXHold;                      // the look-X axis' current, latched at 0x7a180
   float   desiredHeading;             // ssTankSteer.h: hullHeading + the matrix heading, wrapped into (-pi, pi]
   TankTreadAnimation treads;          // (0x24 bytes)
   TS::ShapeInstance::Thread *flashlightThread;   // advanced first, every client tick; "Seq04_FLASHLIGHT"
   UInt8   soundRunning;
   UInt8   soundStopped;
   SFX_HANDLE soundHandle;
   TMat3F *headTransform;              // the head node's transform, shared with its detail nodes
   float   hullHeading;                          // getHeading returns it
   float   throttleCommandRate;                          // (snapThrottle - throttleCommand) / dt; updateGroundLocomotionState adds dt * this to throttleCommand
   float   targetSpeed;
   float   throttle;                          // the throttle unit value, -1 .. 1 (ssTankLoco.h OffThrottleC94)
   float   acceleration;
   float   previousSpeed;
   float   previousYawRate;
   float   spareFloat;
   UInt8   aheadOfHeadingRequestReserved[ 4 ];
   UInt8   headingRequested;
   float   lookPitchStep;                          // scaleAndClampControlAxes' x, copied as a dword
   float   requestedHeading;                          // hullHeading + the axes' z, wrapped into (-pi, pi]
   Int32   clearedBlockHead;
   Point3F lastDesiredVelocity;           // the desired velocity of the previous tick: computeDropPlacement takes the change against it and stores the new one
                                          // zeroed by warpMovementToEventTransform
   Point3F groundNormal;               // the ground normal (Tank::respondToImpact, the slope code fills this); z is its cosine against up, x/y its horizontal lean
   float   contactTime;                // computeDropPlacement tests now - this < 0.2 before it steers the velocity
   float   impactTime;                 // the ghost re-impact clock (Tank::respondToImpact)
   UInt8   clearedBlockSpare[ 4 ];        // inside initState's memset; no reader recovered
   float   collisionEntryTime;              // initSpawnPhysics stores -1000.0f; the collision slot stamps it at entry
   UInt8   clearedBlockTail[ 8 ];         // inside initState's memset; no reader or writer in the image
   UInt8   lastTickPlaced;                    // "the last tick was the cheap terrain placement" latch (maybeUpdateLocomotionAnimation)

   // Both gate bytes sign-extended and OR'd: non-zero when either is up.  remoteTaskActive is a bool:
   // with two char operands bcc narrows the OR to byte registers; one bool operand keeps the original 32-bit sign-extend and or.
   Int32 gateBits() const { return remoteTaskActive | (signed char) inDemoPlayback; }

   // The two gate bytes as two signed chars OR'd (narrow `or r8,r8`): the form ssTankLoco.cpp's free controllers had in the original.
   bool eitherGateByteUp() const { return ( (Int32) (signed char) remoteTaskActive | (Int32) (signed char) inDemoPlayback ) != 0; }

   UInt8 eitherGateUp() const { return ( remoteTaskActive | (signed char) inDemoPlayback ) != 0; }

   // The ghost-interpolation override: bit 4 of the state flags (tested as a byte) or the inDemoPlayback gate.
   bool overrideUp() const { return testVehicleStateByteFlag( 0x10 ) || inDemoPlayback != 0; }

   DECLARE_PERSISTENT( Tank );

   // Tank::read: the persist read of a 'TANK' record (see tank.cpp).
   Persistent::Base::Error read( StreamIO &sio, int version, int user = 0 );

   // Tank::write: the persist write of a 'TANK' record (see tank.cpp).
   Persistent::Base::Error write( StreamIO &sio, int version, int user = 0 );

   Tank();
   Tank( Int32 key, Int32 ownerClient );
   ~Tank();

   // The Tank's own override: the Vehicle's reactor latch,
   // then on a client the engine loop starts or stops with it.
   void setReactorLatch( bool on );
   void respondToImpact( Int32 code );                                // ends by calling Vehicle::respondToImpact
   void setImpactDirection( const Point3F *impulse );
   void initializeDamageRegions();
   void initializeCockpitNodes();
   void loadShape( Int32 key );                                       // (overrides Vehicle::loadShape)
   void loadControlActionMap();                                       // pushes Herc.sae on the action handler

   void initState();
   DWORD packUpdate( Net::GhostManager *manager, DWORD mask, BitStream *stream ); // (r312a: overrides Vehicle::packUpdate)
   void unpackUpdate( Net::GhostManager *manager, BitStream *stream );
   void recordDemoState();                       // record heading to demo
   void readDemoState( StreamIO *stream );
   void stopLoopingSound();
   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   void selectAimTimeSlice();
   void updateEyeTransform();
   void updateViewpointNear( TSRenderContext *context );   // the same routine as Herc's and the flyer's
   bool queryLight( SimQuery *query );
   bool answerObjectTransformQuery( SimObjectTransformQuery *query );
   bool queryMountNode( SimQuery *query );
   bool queryCamera( SimCameraQuery *query );
   bool buildQueryRenderImage( SimRenderQueryImage *query );
   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   bool processArguments( int argc, const char **argv );
   void inspectRead( Inspect *inspector );
   bool addForce( int ftype, const Point3F &vector, bool ignoreMass = false );
   // The one-instruction answers, inline: the tank unit lays them out after its own code, in slot
   // order.  Vehicle's answers -1; Herc's and
   // Flyer's are the same seventeen bytes; Vehicle's other returns 0.0f.
   Int32 getPreviewAnimationSequenceIndex() { return 0; }
   const Point3F *getContactNormal() { return &groundNormal; }
   bool  isNotDestroyed() { return destructionState == 0; }
   float getHeading() { return hullHeading; }
   void computeAimedMountWorldTransform( TMat3F *out );
   Point3F *computeContactHalfExtents( Point3F *out );
   bool resolvePlaneContact( TMat3F *transform, Point3F *normal, float planeDist );
   bool resolveContactsAgainstSurfaces( SimMovement::MovementInfo *info );   // (ssDropPlacement.cpp); no caller in the image
   Point3F *getForwardVector( Point3F *out );                    // the transform's forward row, turned by the hull heading
   void scaleControlAxesBackToInput();
   void scaleAndClampControlAxes( const Point3F *axes );
   void inspectWrite( Inspect *inspector );
   void getRegionPoint( Int32 code, Point3F *out );
   void packVehicleState( BitStream *bs );
   void unpackVehicleState( BitStream *bs );

   // Direct (non-virtual) handlers Tank::processEvent reaches.
   bool handleAxisInputEvent( const SimActionEvent *event );
   bool warpMovementToEventTransform( const SimObjectTransformEvent *event );
   void replicateSpawnState();                                     // the live floats into the quantised block, the changed groups into setMaskBits
   ESShapeInstance *modelInstance() const { return esShapeInstance; }   // the 0x1bc-byte shape instance loadShape builds
   void spawnIntoWorld();                                          // Tank's override of the Vehicle spawn (ssTankSpawn in tank.cpp)
   void initSpawnPhysics();                                        // collision images, entity box, flags, mass, root container (tank.cpp)
   void createAnimationThreads();                                  // the client's tread and idle threads (tank.cpp)
   void applyTwoTimerRates();                                      // the look axes' per-tick yaw and pitch
   void advanceGroundMovement();                                   // the client's per-tick step of the stepped transform, the aim angle and the hull heading (ssTankLoco.cpp)
   void updateTrackedHeading();                                    // the client's ghost re-sync, a three-state arrival machine (ssTankLoco.cpp)
   void interpolateGhostVelocity();                                // the client's blend of the live motion toward the replicated record (ssTankLoco.cpp)
   void locoTestImage();                                           // a bare ret (ssTankLoco.cpp)
   void maybeUpdateLocomotionAnimation();                          // one tick of locomotion
   void updateLocomotionAnimation();                               // the client's per-tick tread animation (ssTankLoco.cpp)
   void tickAt30Hz();                                              // event 0x40a: the 1/30 s time-slice gate, then advanceObjectTick
   void advanceObjectTick();                                       // the per-slice body
   void updateDetailAndOrientation();                              // eases the aim/hull angles toward their targets and rebuilds the head matrix
   void computeDropPlacement();                                    // the server's per-tick movement advance (ssDropPlacement.cpp)
   void computeSlopeAlignedAxis( TMat3F *xform );                    // re-orients the stepped TMat3F to sit flat on groundNormal
   float selectTurnRateBandForAngle();                             // computeDropPlacement's speed target (ssDropPlacement.cpp)
   bool dropPlacementValid();
   void onTransformPublished();                                       // one `ret` (ssDropPlacement.cpp)
   bool takeTimeSliceIfElapsed( float interval );
   float computeClampedTurnStep();
   void sampleGroundNormalSmoothed( const float *pos, UInt8 smooth );
   void updateLoopingSoundPosition( const TMat3F *xform, const Vector3F *velocity );
   void startLoopingSound();
   void applyMovementSnapshotToTransform();
   float steerTowardDesiredHeading();
   float steeringRateCap();                                        // inline, four copies in integrateSteeringAndHeading (ssTankLoco.cpp)
   bool processCollision( SimMovement::MovementInfo *info );
   bool processCollisionImpacts( SimMovement::MovementInfo *info );   // the vehicle contact pass around the base processCollision
   void updateGroundLocomotionState();                             // the throttle command, target speed and acceleration (ssTankLoco.cpp)
   void integrateSteeringAndHeading();                             // the steering command and the yaw rate (ssTankLoco.cpp)
   bool reapplyOwnTransform();
   bool dispatchByMovementState( SSVehicleTickEvent *ev );
};


#endif
