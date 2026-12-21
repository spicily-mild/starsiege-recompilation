#ifndef _SSCAMERAFLY_H_
#define _SSCAMERAFLY_H_

//
// simCameraFly.h -- SimCameraFly, Starsiege's client free-fly camera, recovered from Starsiege.exe. The
// object the client names "flyCamera": the PlayerPacketStreamClient finds it by that name (bindCameras
// slot), focusCamera("flyCamera") mounts it, and the demo recorder writes its path
// (recordCameraPathToDemo) and reads it back.
//
// The class, from its rtti descriptor:
//     descriptor  sizeof 0x490  base SimCollideable at +0
// NOT PERSISTENT: vtable slot 5 is the inherited getClass, so there is no class rep and
// no tag.  The only constructor call site is createEditorCameras (`new 0x490 ; call
// `), this tree's ActionCoordinator::coordinatorCreateCameras.
//
// THE vtable, 45 slots: SimCollideable's with four overrides -- 7 ~SimCameraFly
// 8 processEvent, 9 processQuery, 13 onAdd.  Slot 14 is
// the inherited onRemove and slot 18 the inherited onDeleteNotify, so the
// class keeps no notify link and clears nothing when the PlayerPacketStreamClient's camera slots die.
//
// THE BASE.  The constructor's first call is SimCollideable's constructor; every base
// offset the class touches is the tree's SimCollideable's: transform (13 dwords), type,
// netFlags, SimObject id, manager, collisionMask, boundingBox.
//
// What it is.  A six-axis flyer: the six control axes (three translation, three rotation)
// are sampled into two input vectors, a linear state and an angular state
// integrate them (drag-limited: top speed = maxSpeed), and the result is moved through the
// collision world as a sphere (radius 1.75) up to three times, sliding along what it hits.
//
// Layout.  Every offset below is read from an instruction of the class's own code (the cited VA).
//

#include <types.h>
#include <simBase.h>
#include <simCollideable.h>
#include <simCollision.h>
#include <ml.h>
#include <resManager.h>
#include <ssControlAxis.h>
#include <ssCameraAxis.h>


class SimActionMap;
class SimCameraQuery;
class SimObjectTransformQuery;
class SimActionEvent;
class PlayerPacketStreamClient;
class StreamIO;

//---------------------------------------------------------------------------------------------
// The linear half (11 dwords).  The constructor clears all of it; the
// speed setter sets maxSpeed, thrust, follow and derives the
// drag from the first two.  Integrated by projectPointThroughLens.
class SSFlyLinearState
{
public:
   Point3F position;
   float   maxSpeed;                // the speed the drag balances the thrust at
   float   thrust;                  // the input is scaled by it
   float   drag;                    // thrust / maxSpeed^2, applied to the velocity squared
   float   follow;                  // how fast the acceleration follows the input
   float   gravity;                 // subtracted from the acceleration's z (never set)
   Point3F velocity;

   // all eleven dwords cleared.  The register loads of the input vectors before the call
   // are the Point3F members' own construction, not arguments.
   SSFlyLinearState();

   // called with ( 1.0, 0.5, 0.3 ) times a speed tunable.  Borland's
   // __fastcall pushes its stack arguments left to right, so these are in source order.
   void setSpeeds( float maxSpeed, float thrust, float follow );
   void flyProjectRotated( const Point3F &input, const RMat3F &rotation, float dt );
   void projectPoint( const Point3F &input, float dt );
};

// The angular half (11 dwords): the orientation quaternion first.  The constructor
// sets the quaternion to the identity (an EulerF of zeros) and clears the rest; the
// setter is the linear one's twin on the shifted fields.  Integrated by
// integratePositionStep.
class SSFlyAngularState
{
public:
   QuatF   orientation;
   float   maxRate;
   float   thrust;
   float   drag;                    // thrust / maxRate^2
   float   follow;
   Point3F velocity;

   SSFlyAngularState();
   void setRates( float maxRate, float thrust, float follow );
   void integrateOrientation( const Point3F &input, float dt );
};

//---------------------------------------------------------------------------------------------
class SimCameraFly : public SimCollideable
{
   typedef SimCollideable Parent;

  public:
   bool                    mounted;          // the mount arm sets it, unmount clears
   bool                    turbo;
   float                   lastTime;
   Point3F                 linearInput;      // axes 0..2, each sampled times its scale
   Point3F                 angularInput;     // axes 3..5 (the order 3, 4, 5 of the sampling)
   SSFlyLinearState        linear;
   SSFlyAngularState       angular;
   Resource<SimActionMap>  actionMap;        // "camera.sae"
   SimCollisionSphereImage collisionImage;   // radius 1.75
   PlayerPacketStreamClient              *psc;              // onAdd's findObject( 0x27c ), no notify link
   TimedTransition           axis0;             // strafe (action 500013)
   TimedTransition           axis1;             // forward / speed (500014, 500020)
   TimedTransition           axis2;             // up / down (500015)
   TimedTransition           axis3;             // pitch (500016)
   TimedTransition           axis4;             // roll (500018)
   TimedTransition           axis5;             // yaw (500017)

   SimCameraFly();
   ~SimCameraFly();

   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   bool onAdd();

   bool onCameraQuery( SimCameraQuery *query );
   bool onTransformQuery( SimObjectTransformQuery *query );
   void sampleAxes();
   void integrate( float dt );
   void recordCameraPathToDemo( StreamIO *stream );
   void readDemoRecord( StreamIO *stream );
   void snapshotTarget( SimObject *target );
   bool onActionEvent( const SimActionEvent *event );
   void loadActionMap();

};


// The out-of-line pieces of the module (ssCameraFly.cpp), free functions in the original
// image too: the two clamp / projection helpers and the nine inline copies that open the TU.
void clampToWindow( float *v, float center, float window );



#endif
