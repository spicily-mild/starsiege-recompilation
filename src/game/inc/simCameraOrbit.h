#ifndef _SSCAMERAORBIT_H_
#define _SSCAMERAORBIT_H_

//
// simCameraOrbit.h -- SimCameraOrbit, Starsiege's client orbit camera, recovered from Starsiege.exe
// The object the client names "orbitCamera": SimCameraOrbitEvent (0x445, inc/ssCameraEvents.h) is
// addressed to it by name on unpack, SimCameraOrbitKilledByEvent (0x474) by its fixed id (the
// constructor presets it), and focusCamera("orbitCamera") mounts it.
//
// The class, from its rtti descriptor (tools/find_rtti.py SimCameraOrbit): derived from SimCollideable.
// NOT PERSISTENT: the inherited getClassRep is not overridden, so there is no class rep and no tag.
// The constructor call site is createEditorCameras, this tree's
// ActionCoordinator::coordinatorCreateCameras.  The query-driven camera labels are HudManager-owned
// HudSimpleText controls; the manager methods are typed in ssHudManager.h.
//
// THE vtable: SimCollideable's with six overrides -- ~SimCameraOrbit, processEvent, processQuery,
// onAdd, onRemove, onDeleteNotify.
//
// THE BASE.  The constructor's first call is SimCollideable's constructor, and every base member the
// class touches is the tree's SimCollideable's: the transform (13 dwords, copied by processQuery),
// collisionMask, boundingBox, and the SimObject id, manager, type and SimNetObject netFlags.
//
// Layout.  Every member below is read from an instruction of the class's own code.
//

#include <types.h>
#include <simBase.h>
#include <simCollideable.h>
#include <simCollision.h>
#include <ml.h>
#include <resManager.h>
#include <ssControlAxis.h>

class SimActionMap;
class SimActionEvent;
class SimCameraQuery;
class SimObjectTransformQuery;
class SimCameraOrbitEvent;
class PlayerPacketStreamClient;
class StreamIO;

//---------------------------------------------------------------------------------------------
// The orbit and its rates: three floats (distance, azimuth, incidence) with NO constructor.  The
// constructor shows it: a Point3F member whose address the body takes leaves its address hoisted out
// of the member-constructor phase (targetOffset), while these members are each loaded by address
// where they are cleared.  They are compared exactly (writeDemoState), never with Point3F's epsilon
// `!=` that targetOffset gets.  The name is ours.
struct SSOrbitVector
{
   float x, y, z;
};

//---------------------------------------------------------------------------------------------
// The demo-record block: the constructor clears all 0x38 bytes at once (one memset).  writeDemoState
// keeps the last values it wrote here and emits only what changed; readDemoRecord reads into it while
// the free camera is on.
struct SSCameraOrbitDemoState
{
   Int32         netIndex;          // the target's net index, 4 bytes, flag 0x01
   Point3F       targetOffset;      // the target offset, 12 bytes, flag 0x02
   SSOrbitVector axisRates;         // the axis rates, 12 bytes, flag 0x04
   SSOrbitVector orbitRates;        // the orbit rates, 12 bytes, flag 0x08
   SSOrbitVector orbit;             // the orbit, 12 bytes, flag 0x10
   UInt8   pending;                 // set when a record was read under the free camera
};

//---------------------------------------------------------------------------------------------
class SimCameraOrbit : public SimCollideable
{
   typedef SimCollideable Parent;

  public:
   UInt8                   mounted;          // the mount arm sets it, unmount clears
   UInt8                   orbitChanged;
   UInt8                   pitchZooms;       // action 500132: 500016 drives the distance, not the incidence
   UInt8                   azimuthLatch;     // 500017 / 500018's dead-zone latch
   double                  lastTime;         // manager time, stored as a double
   char                    killerName[ 128 ];   // the 0x474 event's name (strcpy)
   float                   minDistance;      // onAdd 0; setTarget: 1.75 + r + 0.5, or 5.0
   float                   maxDistance;      // $SimCameraOrbit::maxDist, default 200
   UInt8                   reservedBeforeTarget[ 4 ];   // not touched by this class's code
   Point3F                 targetPosition;   // the target's transform position
   Point3F                 targetOffset;
   SSOrbitVector           axisRates;
   SSOrbitVector           clearedRates;         // only ever cleared (z)
   SSOrbitVector           orbitRates;       // distance / azimuth / incidence per second
   SSOrbitVector           orbit;            // distance 20.0 / azimuth pi / incidence 0 (resetOrbit);
                                             //        compared and written as one Point3F
   TMat3F                  targetTransform;
   SimCollisionSphereImage collisionImage;   // radius 1.75
   TimedTransition         distanceAxis;     // three constructor calls, not an array loop
   TimedTransition         azimuthAxis;
   TimedTransition         incidenceAxis;
   UInt8                   reservedAfterAxes[ 4 ];
   SimObject              *target;           // notify-linked
   SimObject              *watched;          // notify-linked by nothing here; cleared on delete
   Int32                   zero3c8;          // ctor 0, nothing else
   UInt8                   lockPending;      // onOrbitEvent saves the old orbit here
   SimObject              *lockTarget;
   SSOrbitVector           lockOrbit;        // the orbit saved by onOrbitEvent
   UInt8                   playbackView;     // onAdd: the PlayerPacketStreamClient is a playback client
   PlayerPacketStreamClient              *psc;              // onAdd's findObject( 0x27c )
   SSCameraOrbitDemoState  demo;
   Resource<SimActionMap>  actionMap;        // "cameraOrbit.sae"

   SimCameraOrbit();
   ~SimCameraOrbit();

   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );

   void resetOrbit();
   void updateHudLabelText();
   void setOrbit( SimObject *object, float dist, float azim, float incid );
   bool onActionEvent( const SimActionEvent *event );
   void startAxisTransitions();
   void restartAxes();
   bool onCameraQuery( SimCameraQuery *query );
   bool onTransformQuery( SimObjectTransformQuery *query );
   void sampleAxes();
   void update();
   void placeAtLineOfSight( TMat3F *tmat, const Point3F *from );
   void buildTransform( TMat3F *out, float dt, SimObjectTransformQuery query );
   void writeDemoState( StreamIO *stream );
   void readDemoRecord( StreamIO *stream );
   bool getTerrainHeight( const Point2F &pos, float *height );
   bool findGroundHeight( const Point3F &pos, float *height );
   void loadActionMap();
   void setTarget( SimObject *object );
   void cycleTarget( Int32 direction );
   bool onOrbitEvent( const SimEvent *event );
};


// Three free bodies of the module: one clamps *v to [-limit, limit] (no caller in the image);
// another clamps *v to [center - window, center + window] (readDemoRecord's three calls); and the
// third is an empty body (its one caller, in the server console callback's orbitCamera arm,
// esBasePlugin.cpp, passes the camera and the target in registers; it reads neither).
void clampSymmetric( float *v, float limit );
void orbitCameraIgnoreSetTarget( SimObject *camera, SimObject *target );

#endif
