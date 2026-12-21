#ifndef _SSCAMERAEASY_H_
#define _SSCAMERAEASY_H_

//
// simCameraEasy.h -- SimCameraEasy, Starsiege's client "easy" camera, recovered from Starsiege.exe
// The object the client registers under the name "easyCamera"; SimCameraEasyEvent (0x447,
// inc/ssCameraEvents.h) is addressed to it by name on unpack, and HercPlugin's client camera
// commands (combatCamera .. towerCamera) drive its binders directly.
//
// The class, from its rtti descriptor:
//     descriptor  sizeof 0x3d8  base SimObject at +0, public
//     typed member: Resource<SimActionMap> (descriptor)
// NOT PERSISTENT: vtable slot 5 is the inherited getClassRep, so no class rep and no tag;
// the only constructor call site is createEditorCameras (`new 0x3d8`).
//
// Overridden: 7 ~SimCameraEasy, 8 processEvent, 9 processQuery, 13
// onAdd, 18 onDeleteNotify. All others are SimObject's. Slot 23's word
// is the next table's descriptor (TS::RenderItem).
//
// Layout.  Every offset below is read from an instruction of the class's own code (the cited VA).
//

#include <types.h>
#include <simBase.h>
#include <ml.h>
#include <timer.h>
#include <resManager.h>
#include <ssControlAxis.h>

class SimActionMap;
class SimCameraQuery;
class SimObjectTransformQuery;
class SimCameraEasyEvent;
class PlayerPacketStreamClient;
class StreamIO;

// a bool with ONE writer in the image (PlayerPacketStreamClient::setFreeCameraFlagAndRestoreView,
// reached from the cycleCamera console command) and readers in the orbit, easy, fly and record code.
// Typed bool: the cycleCamera arm's `!flag` is the original form only for a bool.
extern bool gSSFreeCameraFlag;

//---------------------------------------------------------------------------------------------
// The binding block: exactly SimCameraEasyEvent's ten dwords from its payload, which is
// what the demo reader copies into it whole (a ten-dword copy) and what
// focusPlayerCamera clears (memset 0x28).
struct SSCameraEasyBinding
{
   SimObject *object0;              // the eye or subject; notify-linked
   SimObject *object1;              // the target; notify-linked
   Int32      side;                 // combat camera: 0 left, 1 right
   float      angle;                // combat camera: radians
   Point3F    objectOffset;
   Point3F    cameraOffset;         // modes 4/5: the camera's world position
};

// SimCameraEasy::mode, and the mode of the SimCameraEasyEvent that sets it (the event also carries 6, back to the player camera).
enum SimCameraEasyMode
{
   EasyCameraFree = 0,         // free flight
   EasyCameraCombat = 1,       // two objects and an angle
   EasyCameraBetween0 = 2,     // between two objects, eye on object0
   EasyCameraBetween1 = 3,     // between two objects, eye on object1
   EasyCameraAtObject = 4,     // at a point fixed to an object
   EasyCameraAtPoint = 5,      // at a fixed point
   EasyCameraPlayer = 6        // event only: focus the player's camera
};

//---------------------------------------------------------------------------------------------
class SimCameraEasy : public SimObject
{
   typedef SimObject Parent;

  public:
   // The camera mode.  0 free flight, 1 combat (two objects and an angle), 2/3 between two
   // objects (eye on object0 / object1), 4 at a point fixed to an object, 5 at a fixed point.
   Int32                  mode;
   TMat3F                 transform;
   Point3F                velocity;           // local linear rate: axes 0..2 x speed
   Point3F                worldVelocity;      // velocity through the rotation (listener)
   Point3F                angularRate;        // axis 3 (pitch), axis 4 (roll), axis 5 x turnRate
   float                  fov;                // $EasyCameraFOV
   float                  speed;              // $EasyCameraSpeed / 3.6
   float                  turnRate;
   bool                   turbo;              // IDACTION_TURBO toggles it: x5 rates
   UInt8                  active;             // set on gain focus / mount, cleared on loss
   UInt8                  playbackView;       // the PlayerPacketStreamClient is a playback client
   Int32                  recordCount;        // the demo writer's keyframe counter
   PlayerPacketStreamClient             *psc;                // onAdd's findObject( the PlayerPacketStreamClient )
   float                  lastTime;           // manager time at the last update
   Timer                  frameTimer;
   SSCameraEasyBinding    binding;
   // The six control axes (0x78 each), six named members: the constructor makes six direct calls to the
   // axis constructor and copies axis 0 into the rest with TimedTransition's implicit assignment.
   TimedTransition        axis0;              // move X
   TimedTransition        axis1;              // move Y / speed
   TimedTransition        axis2;              // move Z
   TimedTransition        axis3;              // pitch
   TimedTransition        axis4;              // roll
   TimedTransition        axis5;              // yaw
   Resource<SimActionMap> actionMap;          // "camera.sae"

   SimCameraEasy();
   ~SimCameraEasy();

   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   bool onAdd();
   void onDeleteNotify( SimObject *object );

   void loadActionMap();
   void popActionMap();
   void sampleAxes();
   void mountFrom( SimObject *prevCamera );
   bool onCameraQuery( SimCameraQuery *query );
   bool onTransformQuery( SimObjectTransformQuery *query );
   void update( float dt );
   void updateFree( float dt );
   void writeDemoState( StreamIO *stream );
   void writeDemoBinding();
   void readDemoRecord( StreamIO *stream );
   void release();
   void updateLookAt();
   void updateFixed();
   void updateBetween();
   void updateCombat();
   void keepAboveTerrain();
   void setObjects( SimObject *object0, SimObject *object1 );
   void bindCombat( SimObject *object0, SimObject *object1, float angle, Int32 side );
   void bindBetween( SimObject *object0, SimObject *object1, const Point3F &offset );
   void bindBetweenReversed( SimObject *object0, SimObject *object1, const Point3F &offset );
   void bindAtObject( SimObject *object, const Point3F &objectOffset, const Point3F &cameraOffset );
   void bindAtPoint( SimObject *object, const Point3F &objectOffset, const Point3F &position );
   bool getTerrainHeight( const Point3F &pos, float *height );
   bool onEasyEvent( const SimEvent *event );
   bool clockedByTimer();
};


#endif
