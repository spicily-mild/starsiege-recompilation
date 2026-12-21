#ifndef _SSCAMERAPATHREP_H_
#define _SSCAMERAPATHREP_H_

//
// ssCameraPathRep.h -- SimCameraPathRep and SimCameraPathGroup, Starsiege's camera path, recovered
// from Starsiege.exe. Bodies in ssCameraPath.cpp, original module
// (with SimCameraWaypoint, inc/simCameraWaypoint.h, and the three span-cursor routines).
//
// The classes, from their rtti descriptors:
//     SimCameraPathRep    descriptor  sizeof 0xac  base SimContainer
//     SimCameraPathGroup  descriptor  sizeof 0x70  base SimGroup
//
// A path is a group.  The mission carries a SimCameraPathGroup (tag 'SCPG' 0x47504353, persist
// number 0x10e) holding SimCameraWaypoint markers (tag 'SCPW', 0x10f) and one
// SimCameraPathRep (tag 'SCPR' 0x52504353, persist number 0x10d).
// The group refuses a second rep with a message box and tells the rep to rebuild its
// waypoint list whenever a waypoint joins or any member leaves.  The rep is the ghost: on the server
// it re-reads every waypoint's Data record into its own Vector and sets mask bit 2; the
// client's copy is what the spline camera (inc/ssCameraSpline.h) watches.
//
//   Rep  Vector<SimCameraWaypoint::Data>, 16 bytes (count, then array)
//       The group's own name, a heap copy made by onNameChange, sent on mask bit 1
//       The id the ghost carries (the SERVER's SimObject id) -- the address the
//              spline camera posts its SplineUpdateEvent to, which the server's copy answers
//              (processEvent) by running the script function
//              "<path name>::camera::waypoint<N>" or "camera::waypoint<N>" with the rep's id
//   Group  the one rep (null until it is added)
//

#include <types.h>
#include <simBase.h>
#include <simContainer.h>
#include <tVector.h>
#include <simCameraWaypoint.h>

class SplineUpdateEvent;

// The persist tags, read from the static initialiser (FOURCC of the class, the
// number): the six values below are the original ones.
#define SS_CAMERA_PATH_REP_FOURCC        FOURCC( 'S', 'C', 'P', 'R' )   // 0x52504353
#define SS_CAMERA_PATH_REP_PERS_TAG      0x10d
#define SS_CAMERA_WAYPOINT_FOURCC        FOURCC( 'S', 'C', 'P', 'W' )   // 0x57504353
#define SS_CAMERA_WAYPOINT_PERS_TAG      0x10f
#define SS_CAMERA_PATH_GROUP_FOURCC      FOURCC( 'S', 'C', 'P', 'G' )   // 0x47504353
#define SS_CAMERA_PATH_GROUP_PERS_TAG    0x10e

class SimCameraPathRep : public SimContainer
{
   typedef SimContainer Parent;

  public:
   DECLARE_PERSISTENT( SimCameraPathRep );

   Vector<SimCameraWaypoint::Data> waypoints;   // the waypoint list
   char                           *pathName;    // heap copy of the group's name, or null
   SimObjectId                     netId;       // the id the span event is addressed to

   // The ghost update groups packUpdate / unpackUpdate carry.
   enum
   {
      NetMaskName      = 0x1,   // the path's name
      NetMaskWaypoints = 0x2    // every waypoint and its record
   };

   SimCameraPathRep();
   ~SimCameraPathRep();

   // Slot 11/12: empty overrides.
   void inspectRead( Inspect * );
   void inspectWrite( Inspect * );

   bool processEvent( const SimEvent *event );
   void onGroupAdd();
   void onNameChange( const char *name );
   DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream );
   void  unpackUpdate( Net::GhostManager *gm, BitStream *stream );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   void rebuildGroupMemberList();
   bool createCameraWaypoint( const SplineUpdateEvent *event );

   SimCameraWaypoint::Data *getNextPathNode( const Point3F *p );
   SimCameraWaypoint::Data *getPreviousPathNode( const Point3F *p );
   Int32             findPathNodeNearestPoint( const Point3F *p );
};


class SimCameraPathGroup : public SimGroup
{
   typedef SimGroup Parent;

  public:
   DECLARE_PERSISTENT( SimCameraPathGroup );

   SimCameraPathRep *path;                      // the group's one rep

   SimCameraPathGroup();

   SimObject *addObject( SimObject *object );
   void       removeObject( SimObject *object );

   void registerNetObjectClass();
};


#endif
