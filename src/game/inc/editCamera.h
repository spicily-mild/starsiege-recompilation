#ifndef _EDITCAMERA_H_
#define _EDITCAMERA_H_

//
// editCamera.h -- SimCameraEdit, Starsiege's mission-editor free camera, recovered from
// Starsiege.exe. It replaces Tribes' EditCamera (the same class one engine generation earlier:
// ~SimCameraEdit and setPos are FID-identical to the Tribes bodies), under the
// original name and at the original layout. (The Tribes header's guard was _SIMMOVEOBJ_H_, the same as
// simMoveobj.h's; this one has its own.)
//
// The class, from its rtti descriptor:
//     descriptor  sizeof 0x298  base SimMovement at +0, public
// Persistent by name: getClass answers the TaggedClass which the static
// initialiser builds with the default tag 'PERS' and the name "SimCameraEdit"
// (the static exit destroys it).  That is IMPLEMENT_PERSISTENT.
//
// THE vtable, 55 slots, SimMovement's with seven overrides: 5 getClass, 7
// ~SimCameraEdit, 8 processEvent, 9 processQuery, 10
// processArguments, 13 onAdd, 18 onDeleteNotify. Nothing is
// appended.
//
// What the tribes class had and this one does not: the loopback-stream check in onAdd and the watched
// packet stream (no member is left for it), the sky / terrain far plane
// (the camera query answers the original far-plane override or 1e7), the SimTimer / frame-end / focus
// event arms.  The camera is driven by SimCameraMountEvent / SimCameraUnmountEvent and advances
// itself whenever it is asked for the camera or handles an action.
//
// Layout.  Every offset below is read from an instruction of the class's own code (the cited VA).
//

#include <sim.h>
#include <move.h>
#include <simContainer.h>
#include <simMovement.h>
#include <simCollision.h>
#include <resManager.h>
#include <bitset.h>

class SimActionMap;

class SimCameraEdit : public SimMovement
{
   typedef SimMovement Parent;

  public:
   // The flags word: the three editor modifiers ($ME::Mod1..3), the turbo toggle and the
   // mounted (active) bit.
   enum
   {
      Mod1   = BIT( 0 ),
      Mod2   = BIT( 1 ),
      Mod3   = BIT( 2 ),
      Turbo  = BIT( 3 ),
      Active = BIT( 4 )        // set on mount, cleared on unmount
   };

   Point3F                 throttle;
   SimCollisionSphereImage collisionImage;     // (ctor), (the query answer)
   Resource<SimActionMap>  actionMap;
   float                   lastUpdate;
   BitSet32                flags;
   MoveLinear              movement;
   MoveLinear              rotation;           // pos = pitch/roll/yaw

   SimCameraEdit();
   ~SimCameraEdit();

   void           update();
   const Point3F &getPos();
   void           setPos( Point3F pos );
   void           loadActionMap();
   void           popActionMap();
   void           mountFrom( SimObject *prevCamera );
   void           resetSystemKeys();

   bool processArguments( int argc, const char **argv );
   bool onAdd();
   bool processEvent( const SimEvent *event );
   bool processQuery( SimQuery *query );
   void onDeleteNotify( SimObject *object );

   DECLARE_PERSISTENT( SimCameraEdit );
};


#endif
