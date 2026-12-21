#ifndef _SSCAMERAWAYPOINT_H_
#define _SSCAMERAWAYPOINT_H_

//
// simCameraWaypoint.h -- SimCameraWaypoint, one stop of Starsiege's camera path, recovered from
// Starsiege.exe. RTTI descriptor, sizeof 0x1a0, base SimMarker at +0,
// destructor. Bodies in ssCameraPath.cpp: the whole original module
// (this class, its path SimCameraPathRep and the group of both,
// SimCameraPathGroup) is that one file.
//
// Persistent and ghosted through its base.  Tag 'SCPW' (0x57504353), persist number 0x10f; vtable
// 53 vtable slots: SimMarker's with read, write, ~
// processEvent, inspectRead, inspectWrite, getDefaultShape
// (returns 0xf424e, SimMarker's own returns the pyramid) and onSimObjectTransformEvent
// overridden.  The ghost pack/unpack are SimMarker's.
//
// A waypoint IS a marker: its position and orientation are its transform.  What the class adds is
// the camera's field of view (0.6 radians) and the rate the camera eases toward at the
// stop (20.0), and a way to hand its whole state to the path as one 0x24-byte Data record
// (SimCameraWaypoint::Data, the element of the path's Vector).  A further member is set by the constructor
// and read by nothing in the module.
//

#include <types.h>
#include <simBase.h>
#include <simMarker.h>
#include <m_point.h>
#include <m_quat.h>
#include <ssTags.h>

class SimMessageEvent;

class SimCameraWaypoint : public SimMarker
{
   typedef SimMarker Parent;

  public:
   // The waypoint as the path keeps it (0x24 bytes: a fixed stride).  Position and
   // orientation are the curve's control points; the camera's field of view and ease-to rate at the
   // stop follow.  The wire and the file carry this record whole.
   // Nested: the path unit's type descriptor names "Vector<SimCameraWaypoint::Data>".
   struct Data
   {
      Point3F position;
      QuatF   orientation;
      float   fov;
      float   rate;
   };

   DECLARE_PERSISTENT( SimCameraWaypoint );

   float    fov;                    // 0.6 (0x3f19999a); the editor reads degrees into it
   float    rate;                   // 20.0 (0x41a00000)
   Int32    unreadWord;              // 0, read by nothing in the module

   SimCameraWaypoint();

   // Slot 11/12: the editor's two ids 0x61b48 (fov) and 0x61b49 (rate), then two action buttons.
   void inspectRead( Inspect *inspect );
   void inspectWrite( Inspect *inspect );
   bool processEvent( const SimEvent *event );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   void registerOwnerNetClass();
   bool getDirection( Point3F *out );
   void getData( Data *out );
   void setData( const Data *data );

  protected:
   // The shape the marker shows in the editor: not SimMarker's pyramid (the vtable's slot 45).
   Int32 getDefaultShape() { return IDCOMEDIT_SHP_5M_ARROW_YELLOW; }
   bool  onSimObjectTransformEvent( const SimObjectTransformEvent *event );

  private:
   bool onMessage( const SimMessageEvent *event );
};


#endif
