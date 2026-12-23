#ifndef _SSHERCOBJECT_H_
#define _SSHERCOBJECT_H_

//
// Herc -- the original Herc as a laid-out C++ object, derived from Vehicle.  Its own storage follows
// Vehicle's.  Only fields recovered from a routine or measured live are named; the rest is explicit
// padding.  ssHerc.h carries the recovered offsets.
//
#include <ssVehicleClass.h>
#include <ssHerc.h>
#include <ssShapeNodes.h>
#include <ssDamage.h>
#include <ssSubsystemState.h>
#include <hercTaskTarget.h>
#include <ssSequenceTimings.h>
#include <ssTimeSlice.h>
#include <timer.h>
#include <resManager.h>

class ResourceObject;                   // inc/resManager.h
class SimActionMap;
class Footprints;


// Stand-in for lastReplicateTime, whose class is not recovered (Tank's and Flyer's are the same shape): a dword
// that replicateSpawnState compares as a float and refreshes as a dword.  The original constructor
// only takes its address, which bcc32 -O2 keeps.
class SSHercReplicateStamp
{
public:
   float value;
   SSHercReplicateStamp() { Int32 *self = (Int32 *) this; }
};


// The Herc, the last class between SimContainer and a constructible Herc.  Several fields its
// constructor writes (the definition id, the owner client id, the loadout) lie in Vehicle's storage;
// the Herc only initialises them.
class Herc : public Vehicle
{
   typedef Vehicle Parent;

  public:
   // Persist tag 257, from the original table.
   DECLARE_PERSISTENT( Herc );

   // Original Herc virtual, also used by name-based creation.
   bool processArguments( int argc, const char **argv );

   // Herc::read, the persist read of a 'HERC' record (a mission file's herc, a saved .fvh):
   // the stream wrapped in an LZH decompressor, Vehicle::read over the wrapper, one more
   // byte, getVehicleDefinition, then the caller's stream status.
   Persistent::Base::Error read( StreamIO &sio, int version, int user = 0 );

   // Herc::write, writes the vehicle through an LZH compressor.
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   // Herc::onDeleteNotify: the child object is forgotten if it is the deleted object, then
   // Vehicle::onDeleteNotify.  Body in ssHercInit.cpp.
   void onDeleteNotify( SimObject *object );

   // Herc::onRemove: Vehicle::onRemove first, then the child object is queued for deletion.
   void onRemove();

   // No ghost fields are declared: the reader stores them raw.

   // Herc::unpackUpdate. Chains to the parent first.
   void unpackUpdate( Net::GhostManager *, BitStream * );

   // Herc::packUpdate, chaining Vehicle::packUpdate.  An override of SimNetObject::packUpdate: no new
   // vtable slot.
   DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs );

   // Herc::inspectRead / inspectWrite: the object's name, id, position and heading, then the Vehicle's
   // own.  Bodies in ssHercInit.cpp.
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );

   // buildScopeAndCameraInfo is not overridden: the original Herc inherits Vehicle's.

   virtual Int32 getPreviewAnimationSequenceIndex();             // Herc's per-chassis kind code (6)
   virtual const Point3F *getContactNormal();
   virtual bool isNotDestroyed();
   virtual float getHeading();                                   // aimAngles.z, through a by-value copy
   virtual void computeAimedMountWorldTransform( TMat3F *out );
   virtual void getRegionPoint( Int32 code, Point3F *out );
   bool answerObjectTransformQuery( SimObjectTransformQuery *query );   // nothing calls it (Tank, Flyer alike)
   virtual void loadControlActionMap();             // loadHercResource: pushes Herc.sae on the action handler
   virtual void respondToImpact( Int32 code );
   virtual void packVehicleState( BitStream *bs );      // the base writer, then the two 10-bit aim codes
   virtual void unpackVehicleState( BitStream *bs );    // the base reader, then the aim codes
   virtual void recordDemoState();                   // (ssVehicleGhost.cpp): the per-update heading record for the demo recorder
   virtual void readDemoState( StreamIO *stream );      // (ssSpawnState.cpp): the five floats recordDemoState writes

   // The animation members, all non-virtual.  The movement-mode ones are the twelve-byte member pointers
   // of the table ({ function, 0, 0 }, server then client) that applyAnimSequenceChange indexes by
   // movementMode (ssLocoTerrain.cpp).
   void animApplySelectedSequence();
   void animApplySelectedSequenceClient();                   // (ssAnimMovementModes.cpp): table modes 0, 1, 7 client
   void animMode1Server();                                   // (ssAnimSelect.cpp): same body as mode 0
   void animMode7Server();
   void animMode1Client();
   void animMode7Client();
   void animMode2Server();
   void animMode2Client();
   void animMode3Server();
   void animMode3Client();
   void animMode8Server();
   void animMode8Client();
   void animMode9Server();
   void animMode9Client();
   void selectMovementAnimSequence();                        // (ssAnimSelect.cpp): table mode 4 server
   void updateAnimChannelCommon();                           // table mode 5 server
   void updateRateScaledSeq4A();                             // (ssAnimRate.cpp): table mode 4 client
   float clampedSteeringRate() const;                        // inlined into both rate-scaled hubs (ssAnimRate.cpp)
   void updateRateScaledSeq4B();                             // (ssAnimRate.cpp): table mode 5 client
   void animComputeSequenceAndRate( float *rateOut, Int32 *sequenceOut );
   void animComputeSequenceAndRateClient( float *rateOut, Int32 *sequenceOut );   // (ssAnimMovementModes.cpp): the same without the hard-landing guard; nothing calls it
   void advanceAnimationAndResetRoot( Int32 sequence );
   void animSetSequenceAndRate( Int32 sequence );
   void refreshAnimSequence();

   // Spawn-time members, called by spawnIntoWorld and the replication tick.
   void cacheSequenceTimings();
   void initCollisionAndPhysics();
   bool warpMovementToEventTransform( const SimObjectTransformEvent *event );   // event 0x405 (Tank has the twin)
   void applyMovementSnapshotToTransform();
   void replicateSpawnStateAndMark();                        // (ssSpawnState.cpp): replicateSpawnState's mask, then setMaskBits

   // The locomotion tick members, non-virtual: the 30 Hz tick -> advanceAimingObjectTick ->
   // maybeUpdateLocomotionAnimation, and what that calls.
   void tickAt30Hz();                                        // takeAimTimeSlice(1/30), then advanceAimingObjectTick
   void advanceAimingObjectTick();
   void maybeUpdateLocomotionAnimation();
   void advanceMovementForElapsedTime();
   void updateSteeringLocomotion();
   void updateThrottleLocomotion();
   float yawRateAtCurrentSpeed();                           // inlined three times in updateSteeringLocomotion/B (ssLocoState.cpp)
   void computeDropPlacementTimed();
   bool reapplyOwnTransform();                               // (ssMissionLoco.cpp): the Flyer's and the Tank's
   void locoTestImage();                                     // (ssLocoTerrain.cpp): calls SimMovement's protected getSelfImage / getImageList / testImage on this
   void updateTrackedHeading();
   void interpolateGhostVelocity();
   bool dispatchByMovementState( SSVehicleTickEvent *ev );   // (ssHercInit.cpp): sub-type 1 reapplies the transform, else updateArtilleryState
   void applyAnimSequenceChange( bool restart );             // (ssLocoTerrain.cpp): the caller of the member-pointer table
   void applyPackedAnimationStatus( const SSPackedAnimStatus *rec );
   Int32 selectGaitStateFromMotion();

   // The base ends at 0xb30; this class's first own field is the one below.

   Resource<SimActionMap> controlActionMap; // original: Resource<SimActionMap>, as Tank.actionMap and Flyer.actionMap; ~Herc unlocks it
   Footprints  *footprints;                // the Herc ctor writes 0; created by the animation step (ssAnimSelect.cpp), Footprints::updateContainer each tick
   // The interpolation snapshot, 0xb38..0xb6c: updateTrackedHeading fills it from the ghost parent when a
   // saved game is loaded, and the Herc reader (unpackUpdate) fills heading / turn rate / unit / aim yaw / aim pitch
   // from the wire; ssAimApplyMovementSnapshotToTransform and updateTrackedHeading apply it.
   float  snapshotStamp;                    // the timestamp the interpolation interval is measured from
   float  snapshotHeading;                  // heading of the snapshot's transform, radians
   float  snapshotTurnRate;                 // the source's aVelocity.z, copied as a dword; the reader dequantises it as a heading
   Point3F snapshotPosition;                // the snapshot's transform position
   Point3F snapshotLinearVelocity;          // the source's linear velocity
   float  snapshotThrottle;                 // the source's throttleCommand (the speed command); throttleCommandRate = (this - throttleCommand) / dt
   float  snapshotSteer;                    // the source's steerCommand (the turn command); steerCommandRate = (this - steerCommand) / dt
   float  snapshotAimYaw;                   // the source's aimAngles.x
   float  snapshotAimPitch;                 // the source's aimAngles.z
   SSHercReplicateStamp lastReplicateTime;             // the time of the last replicateSpawnState pass: the rate gate's previous timestamp, read as a float and stored as a dword
   UInt8  replicationReserved[ 4 ];
   Int32  sentHeadingQuant;                   // last-sent heading, compared with curB9C then overwritten
   Int32  sentAngleQuant;                     // last-sent angle1c0
   Point3I sentVelocityQuant;                  // last-sent velocity triple
   Int32  sentThrottle;                   // last-sent throttle
   Int32  sentSteerCommand;                   // last-sent steerCommand
   Point2I sentRangePairQuant;                // last-sent range pair
   Int32  curTimeScaled;                    // time * 256, computed every pass and never compared
   Int32  curHeadingQuant;                    // freshly computed heading
   Int32  curAngleQuant;                      // freshly computed angle1c0
   Point3I curVelocityQuant;                   // freshly computed velocity triple (0..4095 quantiser)
   Int32  curThrottle;                    // freshly computed throttle, written by ssVehiclePack
   Int32  curSteerCommand;                    // freshly computed steerCommand
   Point2I curRangePairQuant;                 // freshly computed range pair
   Timer        updateAgeTimer;               // reset at the top of every unpackUpdate; the movement advance does nothing once its elapsed time passes 2.0f; the Tank's updateAgeTimer
   Timer        fullStateResendTimer;               // exactly 0x18 later; the server tick resets it and raises setMaskBits(0x1bdec) past 7.0f; the Tank's twin
   UInt8  trackedReserved[ 1 ];
   UInt8  trackedUpdatePending;             // a ghost whose byte is set runs updateTrackedHeading, otherwise interpolateGhostVelocity; updateTrackedHeading clears it first
   Int32  trackPhase;                       // updateTrackedHeading's phase counter (1 = apply the snapshot at once, 2 = interpolate), clamped at 300
   enum TrackPhase { TrackSnap = 1, TrackFirstArrival = 2 };   // trackPhase counts ticks from these: 1 applies the snapshot at once, 2 skips the lag correction
   float  trackTargetTime;                  // the manager time the current interpolation interval ends at
   float  trackLastStamp;                   // the snapshotStamp the interval was last computed from
   Point3F trackedLinearVelocity;           // a copy of snapshotLinearVelocity
   float  trackedTurnRate;                  // a copy of snapshotTurnRate
   float  trackedThrottle;                  // a copy of snapshotThrottle
   float  trackedSteer;                     // a copy of snapshotSteer
   UInt8  aimGate;                          // with vehicleStateFlags bit 0 and inDemoPlayback, gates the heading block
   Point2F trackedAimTarget;              // x: a copy of snapshotAimYaw, y: of snapshotAimPitch (Flyer's aimTarget)
   Point2F trackedAimRate;                // x: (snapshotAimYaw - aimAngles.x) / dt, y: the pitch's; zeroed together by one set()
   // The inline predicates updateTrackedHeading expands: bit 4 of the state flags (tested as a byte) or the demo gate, and aimGate or the demo gate.
   bool aimDriven() const { return testVehicleStateByteFlag( 0x10 ) || inDemoPlayback != 0; }
   bool aimGateSet() const { return aimGate != 0 || inDemoPlayback != 0; }
   bool   airborneVeto;                  // when set the vehicle is never treated as airborne (testImage)
   UInt8  airborneVetoReserved[ 3 ];
   UInt8        packedStatusValid;      // the gate byte cacheSequenceTimings tests; the ctor
                                        //         zeroes it, Herc::unpackUpdate sets it
   SSPackedAnimStatus packedStatus;     // the 28-byte record unpackUpdate reads and
                                        //         applyPackedAnimationStatus applies; the pack side
                                        //         (Herc::packAnimationStatus) fills and sends it whole.
   // The movement modes: each is also the index of the shape sequence the mode plays (ssHercMovementModes is
   // indexed by it).  Walk, Run and Sprint are the gaits selectGaitStateFromMotion picks by speed (Run at or above
   // gaitThresholdLow, Sprint at or above gaitThresholdHigh); Crouch is the stand-down mode the crouch command
   // (status bit 0x10) selects; the turn modes are the two turn-in-place rates (turn rate past the
   // definition's animAngle selects the fast one); mode 6 has no animation.
   enum MovementMode
   {
      MoveWalk      = 0,
      MoveRun       = 1,
      MoveStand     = 2,
      MoveCrouch    = 3,
      MoveTurnSlow  = 4,
      MoveTurnFast  = 5,
      MoveSprint    = 7,
      MoveFalling   = 8,
      MoveLanded    = 9    // the recovery after a fall, back to MoveStand
   };
   Int32        previousMovementMode;                 // spawnIntoWorld writes 2
   Int32        movementMode;                 // spawnIntoWorld writes 2
   Int32        nextMovementMode;                 // spawnIntoWorld writes 2
   float modeInverseRate[ 9 ];            // per movement mode: animation seconds per metre (seconds per radian for the turn modes 4 and 5, K * duration(sequence 4)); cacheSequenceTimings fills it, animSetSequenceAndRate indexes it by movementMode
   UInt8  modeInverseRateReserved[ 4 ];
   float transitionAnimRate;               // the playback rate while the thread is InTransition: the movement modes take its magnitude (mode 2 scales it by the speed into the thread time scale; mode 3 computes and discards it)
   float  gaitThresholdLow;                 // the lower gait speed threshold selectGaitStateFromMotion tests: desiredSpeed / targetSpeed both at or above it -> state 1; cacheSequenceTimings copies the definition's animSpeedSecond here as a dword
   float  gaitThresholdHigh;                // the higher one, tested first -> state 7; the definition's animSpeedThird, copied the same way
   Int32  clearedAtCache;                   // cacheSequenceTimings stores 0; nothing recovered reads it
   UInt8  clearedAtCacheReserved[ 16 ];
   float  defMaxSpeed;                      // the definition's maxSpeed copied as a dword
   UInt8  defMaxSpeedReserved[ 8 ];
   float  threadTimeScale;              // applyPackedAnimationStatus stores record word +4 here; cacheSequenceTimings stores 1.0f first; Herc::packAnimationStatus sends it
   SSTimeSlice snapshotTimeSlice;   // the 0x0c-byte time-slice record ssTakeTimeSliceIfElapsed takes (lastElapsed, lastSlice, prevSlice)
   UInt8  snapshotTimeSliceReserved[ 4 ];      // snapshotTimeSlice.lastSlice follows: spawnIntoWorld sets it; replicateSpawnState copies it as a dword into lastTimeB6C
   Int32  movementResetWord;                          // zeroed with the throttle/steer commands by initState, spawnIntoWorld and the transform event; no reader recovered
   UInt8  mountRenderUpdateActive;
   float  throttleCommandRate;                         // (snapshotThrottle - throttleCommand) / dt -- the Tank's throttleCommandRate
   float  targetSpeed;
   float  throttle;                          // the throttle unit value in [-1,1] (the Tank'): replicateSpawnState quantises it to 0..62 and packUpdate sends it
   float  acceleration;                         // the third link of initState's zeroing chain -- the Tank's acceleration
   float  previousSpeed;                         // spawn zeroes it; ssAnimMovementModes compares its sign with desiredSpeed's -- the Tank's previousSpeed
   float  prevYawVelocity;
   float surfaceLiftValue;   // named from its use
   float  surfaceAltitude;                      // height of the position above the surface under it; testImage writes it on four paths
   UInt8  clearedRun[ 4 ];                    // start of the 0x30-byte run the ctor clears
   float  lastHardLandingTime;                // the manager time of the last hard-landing notify; processCollision reads it
   float contactTime;   // zeroed by initHercCollisionAndPhysics; processCollision stores the manager time of a terrain contact
   Point3F lastDesiredVelocity;                         // initHercCollisionAndPhysics zeroes its three dwords; ssLocoTerrain keeps the last desired velocity in it
   Point3F contactNormal;                          // initHercCollisionAndPhysics writes (0, 0, 1.0f); processCollision publishes the most upward contact normal here
   Int32  footstepSurfaceType;                    // selects ordinary (0) or alternate (1) footfall effects
   enum FootstepSurface { FootstepTerrain = 0, FootstepZed = 1 };   // footstepSurfaceType: terrain (dust, footprints, terrain footfall) or the IDSFX_FOOTFALL_ZED one
   enum FootTrigger { TriggerRightFoot = 1, TriggerLeftFoot = 2 };    // animProcessTriggerFrames: the foot-down frames of the walk, right using mount 10, left mount 11 (the trigger numbers are the ones Tribes' Player::updateAnimation reads: 1 right foot fall, 2 left)
   UInt8  lastTickCheapPlaced;              // latch: the last server tick used the cheap terrain placement (set when the AI task owner's target is out of scope, cleared every other tick; re-aligns to the terrain heading on the way back)
   Int32  terrainMaterialType;              // the material type under the herc; NoTerrainMaterial before there is one
   enum { NoTerrainMaterial = -1 };
   TS::ShapeInstance::Thread *animationThread;

   // Herc::Herc(), the TaggedClass<Herc>::create's constructor: the Vehicle constructor, the vtable, the
   // Resource member, the two Timers, the child pointer nulled, the definition key -1, then initState.
   Herc();

   // Herc::Herc( key, ownerClient ), the spawn's constructor: the key is stored, overwritten with the
   // default 1, put back when the herc-only record table holds it, the record found by the resulting key
   // and the owner client stored, then initState.
   Herc( Int32 key, Int32 ownerClient );

   // Herc::initState, 668 B, called last by both constructors.
   void initState();

   // Herc::~Herc: deletes the shape instance; controlActionMap unlocks
   // itself; ~Vehicle runs the rest.
   ~Herc();


   // loadHercShape (a virtual overriding Vehicle::loadShape): stores the definition id and its record,
   // loads the shape resource (VehicleDef::model is the file name) and unlocks the previous handle after
   // the load, builds the ShapeInstance (an ESShapeInstance, base TS::ShapeInstance), publishes it,
   // builds the weapon slots, node pairs and the node and sequence lists (with the server test), and
   // ends by calling the spawnIntoWorld virtual, which PlayerManager calls itself.  Returns true when
   // the shape handle is populated; the ResourceManager is cg.resManager here.
   void loadShape( Int32 key );   // overrides Vehicle::loadShape

   // Herc::onAdd: Vehicle::onAdd, the client-only shadow block, then, after registration, a call of the
   // load virtual when the definition id is set, which is where its Damage build runs with the server
   // byte.  An override of SimObject::onAdd; no new vtable slot and no data member.
   bool onAdd();

   Int32  definitionId() const         // in the Vehicle's storage
   {
      return Vehicle::definitionId;
   }

   // initSpawnedVehicle sets the vehicle up: the cockpit nodes, the loadout over the mounts, the three
   // control axes and the copy of axis 3, the subsystem sink and source, the callback entry and the
   // clamp on the record, the reactor-latch tail, on the server the subsystem enable and limit,
   // the material list and shadow setup (the damage-region build), the pilot entry (key 0x43), the
   // mount array, loadVehicleAiAndAmbient and the nav marker.  Calls to the manager and the shape
   // instance's internals are the parts the .cpp does not make.
   void initializeDamageRegions();                   // damage region build
   void initializeCockpitNodes();                                   // cockpit nodes/detail

   // The damage-region tables are not members: on the original they live on the definition record
   // (this->[0x204]), per vehicle type, and VehicleDefinition owns both vectors.

   // spawnIntoWorld (a virtual): sets the object's flags, runs initSpawnedVehicle, the AI task owner init
   // when it is set, the three movement modes = 2 (stored descending), cacheSequenceTimings, zeroes the
   // throttle and steer words, starts the timed transitions of the two axes (target 0, width 0.25f),
   // initHercCollisionAndPhysics, stores the manager time, and on the server replicates the spawn state
   // and runs the trigger script calls; on a client with the state flag's bit 0 set it looks up
   // "orbitCamera" and loads the HUD prefs.  The last store sets the spawned flag.
   void spawnIntoWorld();

   // Answers the engine's collision-image query so a projectile can hit this herc: findLOS asks each
   // candidate for its collision surfaces through a SimCollisionImageQuery, and an object that does not
   // answer is never hit.
   virtual bool processQuery( SimQuery *query );
   void updateEyeTransform();
   bool queryCamera(SimCameraQuery *query);
   bool queryObjectTransform(SimQuery *query);
   bool takeAimTimeSlice(float minimum);
   void selectAimTimeSlice();
   bool queryMountNode(struct SSMountNodeQuery *query);
   void updateViewpointNear(TSRenderContext *context);
   bool buildRenderImage(struct SimRenderQueryImage *query);

   // Original Herc virtual returning the ShapeInstance::Thread the animation routines pass to thread
   // methods.  The name is local; the original name is not recovered.
   virtual TS::ShapeInstance::Thread *getAnimationThread();

   // processEvent: the console command reloadObject sends a SimTriggerEvent (type 0x420) here.  On the
   // original Herc's jump table covers 0x401..0x40b and everything else falls to Vehicle::processEvent,
   // whose `case 0x420` calls updateWeaponChargeAndMounts; here the arm sits on Herc and the
   // fall-through to Parent stands in for that default.  The return is the inherited one: an
   // Activate/Deactivate/Toggle sent to a herc answers false.
   virtual bool processEvent( const SimEvent *event );

   // Herc's processCollision (2,977 B): overrides SimMovement::processCollision, which
   // SimMovement::march reaches through the table.  The body is in ssHercCollision.cpp; its middle pass
   // is the base (SimMovement::processCollision).
   virtual bool processCollision( SimMovement::MovementInfo *info );

   // Original, a SimMovement virtual.
   virtual bool addForce( int ftype, const Point3F &vector, bool ignoreMass = false );

   // buildDisplayName (ssHercObject.cpp): server only. Builds the team display tag plus
   // suffix (tags 0x1fc77 default, 0x2003e) into an 0x50-byte buffer, sets it on the nav marker
   // and sets its mask bits from the team. Returns at once for a vehicle with no marker.
   void buildDisplayName();

   // Inline in the original code (applyAnimSequenceChange) and twice in maybeUpdateLocomotionAnimation.
   void zeroYawVelocityDeadBand();     // a yaw velocity inside the definition's minimum rotation velocity is dropped to zero
   void invokeMovementMode();          // the movement-mode table's server or client member for the current mode
   UInt8 * packAnimationStatus( UInt8 *out );
   void animProcessTriggerFrames();
};

// The movement-mode dispatch table (ssLocoTerrain.cpp): one row per mode, the server member then the client member.
typedef void ( Herc::*HercMovementMode )();
extern HercMovementMode ssHercMovementModes[ 20 ];

#include <ssVehicleDefClasses.h>

inline void Herc::zeroYawVelocityDeadBand()
{
   if( yawVelocity < static_cast< const HercDefinition * >( vehicleDefinition )->minYawVelocity )
   {
      if( -static_cast< const HercDefinition * >( vehicleDefinition )->minYawVelocity < yawVelocity )
         yawVelocity = 0.0f;
   }
}

inline void Herc::invokeMovementMode()
{
   if( isGhost() )
      ( this->*ssHercMovementModes[ movementMode * 2 + 1 ] )();
   else
      ( this->*ssHercMovementModes[ movementMode * 2 ] )();
}


//---------------------------------------------------------------------------------------------
// The damage table: the 28 entries of the Damage object. The key is the component
// id (the interned declaration name's global id), not the index into the 53-entry region-name table
// at and not the IDCOM_* display tag.
//
//     0x00 Head   0x01 Pelvis   0x02/0x03 LeftPod/RightPod   0x04/0x05 LeftThigh/RightThigh
//     0x06/0x07 LeftLeg/RightLeg   0x08/0x09 LeftCalf/RightCalf   0x0a/0x0b LeftFoot/RightFoot
//     0x40 Armor   0x41 LeftServos   0x42 RightServos   0x43 Pilot
//
// Sixteen entries come from the definition; the other twelve come from the loadout (eight fitted
// components at key 0x45, four weapons at key 0x36).
//
// pullOff fires once per weapon, after deleteMountedItem on the WeaponArray,
// and strips the mounted weapons (the four key-54 entries) and nothing else. It is reached by damage
// as well: an entry whose quantised health byte is zero is enqueued, and the walk pulls
// off the enqueued keys in [0x33,0x40). One damageObject( 8253, 60000.0 ) reaches pullOff in a single
// process (12 hits) and tears the table down.

// The herc chassis's vital-region byte table is a Vehicle member.

// pullOff's decision on the rebuild: latch guard, window, vital byte; a vital region
// sets destructionState = 1 (markVehicleDestroyed) and destructionRegionId = code.

#endif
