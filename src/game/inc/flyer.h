#ifndef _FLYER_H_
#define _FLYER_H_
#include <ssDamageDecl.h>

//=================================================================================================
// Flyer -- the original starsiege class, under its original name.
//
//    RTTI descriptor  'Flyer', sizeof 0xf50, base Vehicle (0xb30) at +0, flags 0x3
//    vtable  77 slots, destructor at slot 7; 32 of them are the Flyer's own
//    members the descriptor lists (in this order):
//                     Resource<SimActionMap>     (descriptor)
//                     Resource<TS::Shape>        (descriptor)
//                     Resource<TS::Shape>
//                     SimRenderDefaultImage[4]   (4 x 0x4c = 0x130)
//    constructors  Flyer()                  the TaggedClass create's
//                     Flyer( key, ownerClient ) the spawn's
//    destructor  a vtable slot
//    registration  TaggedClass<Flyer>, tags 'FLYR' (0x52594c46) and 0x112
//
// The original Vehicle is this tree's Vehicle (inc/ssVehicleClass.h, the
// transcription, 0xb30 bytes), so that is the base, exactly as the Herc's and the Tank's.
//
// The layout below is the FY round's, re-based on the present Vehicle: every field the Flyer's own code
// touches is a named member at its original offset. Offsets appear in comments only.
//
// THE TAG.  TaggedClass<Flyer> takes 'FLYR' and 0x112 (the original registration stores both).
//=================================================================================================

#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>
#include <ssTaskCommandEvent.h>
#include <soundFX.h>
#include <timer.h>
#include <resManager.h>
#include <m_point.h>
#include <simRenderGrp.h>
#include <ts_shape.h>
#include <ts_shapeInst.h>

class SimActionMap;
class SimActionEvent;
class SimEvent;
class Inspect;
class SimPreLoadManager;
class SSVehicleTickEvent;
class TimedTransition;
namespace TS { class ShapeInstance; }



//---------------------------------------------------------------------------------------------
// The events the Flyer's own processEvent arms read (their classes are not recovered; only the fields the arms read are named).
//---------------------------------------------------------------------------------------------
class SSFlWarpEvent : public SimEvent               // 0x405: the world transform the object is placed at
{
public:
   TMat3F transform;                               // 13 dwords copied; its position is the event's p
};

class SSFlObjectChatterEvent : public SimEvent      // 0x464: a command code (Vehicle's IssueOrderEvent)
{
public:
   UInt8   speak;
   Int32   command;                                   // the command: a single bit
   Int32   objectId;                                    // an object id
   union { const Point3F *point; Int32 value; }; // a destination point, or an integer
   Int32   param;
};


//---------------------------------------------------------------------------------------------
// The navigation block in the Flyer (0x6c bytes) -- the autopilot state.  The constructor
// stores build the first dword (owner) to 0x44; the walk
// reads and writes the rest.  owner comes first (initState stores `this`).
//---------------------------------------------------------------------------------------------
// SSFlNavigation::phase, the arm of the walk that runs next; the arms fall through in this order.
enum SSFlNavPhase
{
   NavPhaseReplan = 0,    // plan the cruise altitude, pick climb or steer
   NavPhaseClimb,         // climb to the cruise altitude
   NavPhaseTurning,       // steer: turning towards the destination
   NavPhaseAligned,       // steer: aligned (enter above 0.99, leave below 0.85)
   NavPhaseClose,         // close approach
   NavPhaseDescend,       // descend, then arrive
   NavPhaseArrived,       // hold station or re-plan
   NavPhaseWaypointHop    // the waypoint hop
};

class SSFlNavigation
{
public:
   enum TurnState { TurnFar = 0, TurnClose = 1, TurnFinal = 2 };   // turnState
   SimObject *owner;                    // the Flyer; the notify callback's receiver (initState stores `this`)
   UInt8      enabled;                  // the "navigation drives the flyer" byte (ctor 1; tick)
   UInt8      tickByte;                 // cleared every tick by the walk
   SimObject   *refObject;              // the notified target object (setNotifiedRefs_i006's slot)
   SimMovement *refMover;               // its SimMovement view
   SimSet      *refSet;                 // its SimSet view (a patrol set)
   Point3F    effective;                // the destination actually steered to
   Point3F    raw;                      // the destination as given
   Int32      phase;                    // the walk's phase (0 = re-plan .. 7)
   Int32      state;                    // 0 active, 1 held, 2 cleared (ctor 1)
   Int32      band;                     // the range band 0..3
   Int32      cmdMode;                  // the command mode (ctor 1)
   UInt8      announced;                // the one-shot arrival latch
   UInt8      cmdFlag;                  // the command flag / set latch (ctor 0)
   float      cmdFloat0;                // (ctor 50.0)
   float      cmdFloat1;                // (ctor 100.0)
   float      cruiseAltitude;           // derived in arm 0 from the definition
   float      range2D;                  // the horizontal range to the destination
   Int32      turnState;                // the ground approach state 0..2 (computeGroundOrientation, reads and advances it)
   Point2F    deltaXY;                  // (dx, dy) to the destination
   float      axisX;                    // the three attitude axes, zeroed every tick
   float      axisY;
   float      axisZ;
   float      throttle;                 // setNormalizedControlInput's output

   // initState's store of the owner goes through a register (a register copy, then a store): the shape of an
   // inline setter.
   void setOwner( SimObject *o ) { owner = o; }

   // --- the navigation block's own routines; `this` is the block, the owner (the Flyer) notifies
   void setRefMover( SimMovement *mover );
   void setRefSet( SimSet *set );
   void setRefObject( SimObject *object );
   void clearMatchingNotifiedRef( SimObject *object );
   void hold();                                                       // state held, phase re-plan
   void clearTarget();
   void setTarget( SimObject *object, const Point3F &pos );
   void advanceToNextTargetInSet();

   // The inline constructor (default Flyer() and the spawn's are byte-identical): the stores in order.
   SSFlNavigation()
   {
      refObject = 0;
      refSet    = 0;
      refMover  = 0;
      owner     = 0;
      state     = 1;
      phase     = NavPhaseReplan;
      enabled   = 1;
      cmdFloat0 = 50.0f;                                      // 0x42480000
      cmdFloat1 = 100.0f;                                     // 0x42c80000
      cmdMode   = 1;
      cmdFlag   = 0;
   }
};


//---------------------------------------------------------------------------------------------
// The replication state: the last-sent values and the quantised block the
// pack side sends.  The Flyer constructor takes its address (an address-only load)
// and stores nothing.  An empty `{}` body does not reproduce it (tested); the never-read `self` is a stand-in, the
// forms ruled out are listed at SSTankReplicateStamp (inc/tank.h).
//---------------------------------------------------------------------------------------------
class SSFlReplicateState
{
public:
   float   replicateStamp;                // the delta detector's last-pass clock; memset
   Int32   replicateSpare;
   Point3I sentAngle;                     // the last-sent attitude (the shadow of txAngle), 16 bits each
   Point3I sentRate;                      // the last-sent angular rate
   Point3I sentVelocity;                  // the last-sent velocity
   Int32   sentScaled[ 2 ];               // the last-sent 5-bit pair
   Int32   txTime;                        // the quantised clock (always written)
   Point3I txAngle;                       // the quantised attitude, 16 bits each
   Point3I txRate;                        // the quantised angular rate
   Point3I txVelocity;                    // the quantised velocity, 12 bits each
   Int32   txScaled[ 2 ];                 // the quantised 5-bit pair

   SSFlReplicateState() { void *self = this; }
};

class Flyer : public Vehicle
{
   typedef Vehicle Parent;

  public:
   // THE FLYER'S OWN storage ------------------------------------------------
   Resource<SimActionMap> controlActionMap; // "Herc.sae" (loaded by the vehicle's loadControlActionMap); ctor nulls it
   Int32   activeSound;                // the looping sound id now playing (0 = none); initState memset
   SFX_HANDLE loopHandle;              // the looping engine sound
   float   rxTime;                     // the received clock (10 bits); memset
   EulerF  rxAngles;                   // the received attitude, 16 bits each
   EulerF  rxAngleRates;               // the received attitude rate, 16 bits each
   Point3F rxPosition;                 // the received position (from the quantiser)
   Point3F rxVelocity;                 // the received velocity (12 bits each)
   float   rxScaled[ 2 ];              // the received 5-bit pair (the aim and its range)
   SSFlReplicateState repl;               // 0x64 bytes: the replication state; the constructor stores nothing into it
   Timer   rxAgeTimer;                      // Timer, reset -- the quantiser's
   Timer   maskRefreshTimer;                      // Timer, the 7 s mask-bit refresh
   TMat3F  rxTransform;                // the received transform; the server-side copy
   UInt8   receiveResetHead;                        // initState memset (0x3c bytes)
   UInt8   rxTimeValid;                // 1 once a clock has been received; 0 = take the airborne path
   Int32   rxCounter;                  // the received-sample counter (wraps at 300)
   enum RxPhase { RxSnap = 1, RxFirstArrival = 2 };   // rxCounter counts samples from these: 1 applies the snapshot at once, 2 skips the lag correction
   float   renderTime;                 // the time being solved for
   float   rxTimeLast;                 // the previous received clock
   Point3F prevLinear;                 // the previous sample's linear triple
   Point3F prevAngular;                // the previous sample's orientation triple
   bool        inputGate;                     // a gate flag, a bool because two char operands are OR'd narrow
   Point2F aimTarget;                  // x: the target aimAngles.x is integrated toward; y: the one for aimAngles.z
   Point2F aimRate;                    // their rates; zeroed together by one inline set()
   float   tickDt;                     // THE TICK'S dt (the time-slice block, memset)
   float   objectClock;                      // the object's own clock
   float   clockPrev;                  // the clock one slice ago
   UInt8   correcting;                 // set: the step posts a 0x401 event instead of re-placing the object
   UInt8   correctingPad[ 3 ];
   UInt8   grounded;                   // (smFlags & 0x80); memset (0x58 bytes)
   UInt8   disabledC8D;                   // condition 1 of the onDisabled gate
   UInt8   firedLatch;                      // the once latch
   UInt8   firedPad;
   float   groundClearance;                   // clearance above the ground (32000 = none)
   Point3F acceleration;               // ( previous velocity - velocity ) / dt
   float   pitchNoise;                      // the pitch noise (computeSubsystemHealthRatios' output)
   float   rollNoise;
   float   yawNoise;
   float   healthRatioCAC;                // the mean of the four ratios, then penalised
   Int32   destroyedEntries;           // how many of the four control entries are destroyed (updateBodyNodeOrientation)
   float   bodyHeight;                 // the body node's height above the ground plane, cached (0 = not yet computed)
   RMat3F  bodyOrientation;            // the body node's orientation from the three live control points
   float   bodyHeightScale;            // bodyHeight, halved unless all four entries are destroyed
   SSFlNavigation nav;                    // the navigation block (see SSFlNavigation)
   Point3F halfExtents;                // half the shape's box (initVehicleCollisionBox)
   bool        orientationGate;                     // the third gate on the orientation update
   TimedTransition *firstAxis;                // built by onAdd; initState nulls it first
   TimedTransition *secondAxis;
   bool    soundOn;                    // the animation/sound gate byte
   Resource<TS::Shape> shapeResA;       // ctor nulls it; the destructor unlocks it
   Resource<TS::Shape> shapeResB;
   Damage::Component *podEntries[ 4 ];       // the pods' damage entries (codes 0x2a, 0x2c, 0x2b, 0x2d)
   Damage::Component *controlEntry;          // the code-0x32 damage entry
   Damage::Component *ctlEntries[ 4 ];              // the control damage entries (codes 0x2e, 0x30, 0x2f, 0x31)
   SimRenderDefaultImage images[ 4 ];
   TS::ShapeInstance *podShapesA[ 4 ];   // the pods' shape instances, array A (buildVehicleRenderImage news 0x108 B each; ~Flyer deletes [i], i < def)
   TS::ShapeInstance *podShapesB[ 4 ];   // array B (~Flyer deletes its elements)
   TS::ShapeInstance::Thread *podThreads[ 4 ];   // the extra animation threads, one per pod (loadVehicleShape zeroes them; advanceExtraAnimationThreads walks podCount of them)
   TS::ShapeInstance::Thread *podThreadsA[ 4 ]; // native 0x439e77
   TS::ShapeInstance::Thread *podThreadsB[ 4 ]; // native 0x439f60
   Point3F podPoints[ 4 ];             // vector_new_ldtc_ of Point3F (ctor, a bare ret)
   UInt8   podPointsPad[ 4 ];
   TS::ShapeInstance::Thread *loadThread;

   DECLARE_PERSISTENT( Flyer );

   Flyer();
   Flyer( Int32 key, Int32 ownerClient );
   ~Flyer();

   // --- THE FLYER'S OWN overrides, each at its original vtable slot (the vtable is the compiler's; the class declares no new slot)
   DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs );
   float decodeAimPitch( Int32 n ) { return (float)( (long double)n / 30.0L * 2.0f * aimLimits.x - aimLimits.x ); }
   float decodeAimYaw( Int32 n )   { return (float)( (long double)n / 30.0L * 2.0f * aimLimits.z - aimLimits.z ); }
   void unpackUpdate( Net::GhostManager *gm, BitStream *bs );
   Persistent::Base::Error read( StreamIO &sio, int version, int user = 0 );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   void onPreLoad( SimPreLoadManager *loader );
   bool addForce( int ftype, const Point3F &vector, bool ignoreMass = false );
   void packVehicleState( BitStream *bs );                    // the second wire path, writer
   void unpackVehicleState( BitStream *bs );
   void initializeDamageRegions();                                    // the damage-region build and the sheddable regions
   void loadShape( Int32 key );
   void spawnIntoWorld();
   bool processQuery( SimQuery *q );
   bool buildQueryRenderImage( SimRenderQueryImage *query );
   bool buildOrbitCameraQuery( SimCameraQuery *query );
   void activateOrbitCamera();                        // the eye transform behind it
   bool answerTransformQuery( SimQuery *q );                // the 0x401 arm: the epsilon tick, then Vehicle::processQuery
   void getPosition( Point3F *out );
   bool answerObjectTransformQuery( SimObjectTransformQuery *query );   // nothing calls it (Tank, Herc alike)
   bool answerTransformAndVelocityQuery( SimQuery *q );   // the 0x495 arm: the shared record copy, then TRUE
   void initVehicleCollisionBox();
   void selectEpsilonAndCompare();
   void respondToImpact( Int32 code );
   Int32 getPreviewAnimationSequenceIndex();
   bool  isNotDestroyed();
   void scaleControlAxesBackToInput();
   void getRegionPoint( Int32 code, Point3F *out );
   Point3F *getForwardVector( Point3F *out );

   bool processArguments( int argc, const char **argv );
   void computeAimedMountWorldTransform( TMat3F *out );
   void loadControlActionMap();
   void recordDemoState();
   void readDemoState( StreamIO *stream );

   // --- the looping sound
   void setActiveLoopingSound( Int32 sound );
   void chainLoopingSoundWhenDone();

   bool processEvent( const SimEvent *event );

   // --- processEvent's arms (ssFlyerEvents.cpp, ssFlyerEventArms.cpp)
   bool reapplyOwnTransform();
   bool dispatchByMovementState( SSVehicleTickEvent *ev );
   bool handleVehicleControlAxisEvent( const SimActionEvent *ev );
   bool settleVehicleOntoTerrain( const SSFlWarpEvent *ev );
   bool applyNavigationOrder( const TaskCommandEvent *ev );
   bool handleVehicleCommandCode( const SSFlObjectChatterEvent *ev );
   void pickPatrolDestination( Int32 objectId );

   // --- the per-tick movement pair and its leaves (ssFlyerMovement.cpp)
   void advanceMovingObjectTick();
   void tickMovement();
   void advanceMovementAnimation();
   void updateVehicleAnimationState();
   void advanceAnimationDirectional();
   void advanceExtraAnimationThreads();
   void computeSubsystemHealthRatios();
   void interpolateGroundMovementState();
   void tickAt30Hz();                                                    // the 1/30 s time-slice gate, then advanceMovingObjectTick (ssFlyerMovement.cpp)
   bool takeTimeSliceIfElapsed( float interval );                        // the 1/30 s gate's clock, the Tank's twin

   // --- the movement leaves (ssFlyerLeaves*.cpp)
   void integrateMovementStep();
   bool processCollision( MovementInfo *info );
   bool resolveCollisionSurface( const Point3F *point, const Point3F *normal, MovementInfo *info );
   void postCollisionAreaEffect( const Point3F *point, float normalSpeed, float normalAlignment );
   void applyMovementForces( float input );
   bool aimDriven() const { return testVehicleStateByteFlag( 0x10 ) || inDemoPlayback != 0; }   // bit 4 (as a byte) or the demo gate: Herc::aimDriven's twin
   void applyGroundedMovementSnapshot();
   void updateAirborneMovementState();
   void updateBodyNodeOrientation();
   static void copyVectorWithAxisSigns( Point3F *dst, Int32 mask, const Point3F *src );
   void stepMovementAndCaptureTransform();
   void replicateMovementAt60Hz();
   void computeAimSolutionWithoutDisturbingAim();
   void selectGaitFromGroundSlope();
   void updateMovementNavigation();
   void buildOrientationFromCosine( float pitch, float roll, float yaw );
   float definitionPitchRate();
   float definitionRollRate();                                           // (noOp_i006) def->rollRate
   float definitionYawRate();                                            // (noOp_i007) def->yawRate
   static float controlGain( float x, float limit );                     // (noOp_i008) x < -1: -limit; x > 1: limit; else x * limit

   // --- the ground navigation leaves
   void setNormalizedControlInput( float x );
   void updateGroundNavigationState();
   bool buildGroundAlignedMatrix();
   void computeGroundSlope( const Point2F *direction, float speed );
   float dequantiseAim( Int32 n ) const;                                  // inline in flyerMotion.cpp: the 10-bit unscale of unpackVehicleState //
   void alignBodyToGroundNormal( float speed );
   bool computeGroundOrientation( const Point2F &deltaXY );

   // --- construction and spawn
   void resetMovement();
   void initState();                      // called last by both constructors
   const FlyerDefinition *definition() const { return static_cast<const FlyerDefinition *>( vehicleDefinition ); }
};


#endif
