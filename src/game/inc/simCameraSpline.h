#ifndef _SSCAMERASPLINE_H_
#define _SSCAMERASPLINE_H_

//
// ssCameraSpline.h -- SimCameraSpline, Starsiege's client spline camera, recovered from Starsiege.exe. The
// object the client names "splineCamera": the PlayerPacketStreamClient finds it by that name (bindCameras
// slot), the mount event (0x414) hands it a camera path to fly along and the remount
// event (0x426) a new one.
//
// The class, from its rtti descriptor:
//     descriptor  sizeof 0xb0  base SimObject at +0
// NOT PERSISTENT: vtable slot 5 is the inherited getClass, so there is no class rep and no
// tag.  The only constructor call site is createEditorCameras (`new 0xb0`),
// this tree's ActionCoordinator::coordinatorCreateCameras.
//
// The destructor is inline.  A copy sits in the PlayerPacketStreamClient's own module, beside the class's RTTI
// descriptor -- the dynamic_cast bindCameras makes emitted the descriptor and the class's
// inline destructor there -- while SimCameraFly's destructor is in its own module, an
// out-of-line one.  So the destructor is defined here, in the header, and every module that needs it
// emits it.
//
// THE vtable, 23 slots: SimObject's with five overrides -- 7 ~SimCameraSpline,
// 8 processEvent, 9 processQuery, 13 onAdd, 18 onDeleteNotify
//
// What it is.  A camera that flies along a path of waypoints (a SimCameraPathRep's, RTTI:
// SimContainer base, sizeof 0xac, a waypoint list and a network id; that class is NOT
// in this tree, see ssCameraSpline.cpp).  The path is walked a span (two waypoints) at a time:
// the Catmull-Rom curve through the four waypoints around the span is sampled at 16 steps into a
// vector of 0x20-byte segment points (position, orientation, length), and the camera advances along
// the segments by its speed, which eases toward the span's own rate.  The camera joins the timer set
// (0xc) while it has a path; the timer event drops a trail marker when the $trail console variable is on.
//
// Layout.  Every offset below is read from an instruction of the class's own code (the cited VA).
//

#include <types.h>
#include <simBase.h>
#include <ml.h>
#include <tVector.h>
#include <resManager.h>
#include <simCameraWaypoint.h>

class SimActionMap;
class SimCameraQuery;
class SimObjectTransformQuery;
class SimCameraMountEvent;
class SimCameraRemountEvent;

//---------------------------------------------------------------------------------------------
// One waypoint of the path is the path's element, SimCameraWaypoint::Data (simCameraWaypoint.h; 0x24 bytes:
// the 0x24-byte waypoint).

//---------------------------------------------------------------------------------------------
class SimCameraSpline : public SimObject
{
   typedef SimObject Parent;

  public:
   // One sample of the curve: Vector<SimCameraSpline::SegmentPt> is the original template instance.
   struct SegmentPt
   {
      Point3F position;
      QuatF   orientation;
      float   length;               // the distance to the next sample (the last one's is unset)
   };

   Point3F                 position;         // the camera's place (onAdd clears it)
   QuatF                   orientation;      // onAdd (0, 0, 0, 1)
   float                   fov;              // onAdd 0.6; then the waypoints'
   float                   speed;            // eases toward rate by 0.05 on every timer tick
   float                   rate;             // the current span's waypoint rate
   float                   lastTime;         // manager time at the last advance
   Vector<SegmentPt>       segments;         // constructed with block size 5
   float                   segmentDistance;  // the distance travelled into the current segment
   float                   spanDistance;     // the distance into the current span (and the fov ratio)
   float                   spanLength;       // the span's total length: the segment lengths' sum
   Int32                   unreadWord;         // cleared by setWatchedTarget; read by nothing in the class
   SegmentPt              *segment;          // the current segment: points into segments' array
   SimCameraWaypoint::Data *node;             // the span's first waypoint
   SimCameraWaypoint::Data *nextNode;         // the span's last waypoint
   SimObject              *path;             // the watched path, notify-linked
   Int32                  *waypointCount;    // the path's waypoint list's count (and list)
   Resource<SimActionMap>  actionMap;        // "spline.sae"

   SimCameraSpline();
                                                                              // ~SimCameraSpline is implicit

   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   bool onAdd();
   void onDeleteNotify( SimObject *object );

   void setWatchedTarget( SimObject *target );
   void loadActionMap();
   void popActionMap();
   bool onActionEvent();
   bool onMount( const SimCameraMountEvent *event );
   bool onRemount( const SimCameraRemountEvent *event );
   bool onUnmount();
   bool onTimer();
   bool onCameraQuery( SimCameraQuery *query );
   bool onTransformQuery( SimObjectTransformQuery *query );
   void cacheSegments( SimCameraWaypoint::Data *start );
   void advance();
};


#endif
