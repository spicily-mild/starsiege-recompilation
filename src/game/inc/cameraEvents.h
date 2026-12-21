#ifndef _SSCAMERAEVENTS_H_
#define _SSCAMERAEVENTS_H_

//
// cameraEvents.h -- the two networked camera events of Starsiege's server camera console
// Commands, recovered from Starsiege.exe.
//
// SimCameraOrbitEvent (tag 0x445) and SimCameraEasyEvent (tag 0x447).
//
// Registration.  Each class is registered under its event type, the original way: the static
// initialisers (orbit, and easy) store the tag into the TaggedClass object and call linkTag.  Neither tag is
// taken in this tree.
//
// Pack and unpack are a matched pair and are written together.  Neither original pack calls
// SimEvent::pack: no base addressing goes on the wire.  The unpack instead SETS the address to a
// named object on the receiving manager ("orbitCamera" / "easyCamera"), so these events always
// land on the receiver's camera object.
//
// SimCameraOrbitKilledByEvent (0x474, the third class of the orbit module).  Its tag, 0x474 = 1140,
// is the original's; the join tags carry their original ids.
// Declared here under its original name and registered at 0x474 by the same static
// initialiser as the orbit event.  Its pack/unpack bodies are free functions;
// the members below hand the event to them.
//
// SplineUpdateEvent (0x473) is declared here too, beside the other camera events.
//

#include <ssEventTypes.h>
#include <simBase.h>
#include <m_point.h>
#include <bitstream.h>

class SimManager;
class SimNetObject;
class BitStream;
namespace Net { class PacketStream; }


//---------------------------------------------------------------------------------------------
// SimCameraOrbitEvent -- 0x30 bytes.  The target ghost and three orbit floats.
class SimCameraOrbitEvent : public SimEvent
{
  public:
   SimNetObject *target;            // ghost-index on the wire (10 bits behind a flag)
   float         distance;          // setOrbitCamera argv[2], default 20.0
   float         azimuth;           // radians; argv[3] degrees, default pi
   float         incidence;         // radians; argv[4] degrees, default 0.3491 (20 deg)

   DECLARE_PERSISTENT( SimCameraOrbitEvent );

   SimCameraOrbitEvent();
   void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// SimCameraEasyEvent -- 0x4c bytes.  The easy camera's mode, its one or two objects and two
// offsets.  Modes as the console arms of HercPlugin::consoleCallback set them: 1 setCombatCamera,
// 2 setDominantCamera, 4 setFlybyCamera, 5 setTowerCamera, 6 setPlayerCamera.
class SimCameraEasyEvent : public SimEvent
{
  public:
   Int32         mode;              // 4 bits on the wire
   SimNetObject *object0;           // ghost-index, 10 bits behind a flag
   SimNetObject *object1;           // ghost-index, 10 bits behind a flag
   Int32         side;              // 4 bits; setCombatCamera's "L | R" (R = 1)
   float         angle;             // radians; setCombatCamera argv[4] degrees
   Point3F       objectOffset;      // 12 raw bytes
   Point3F       cameraOffset;      // 12 raw bytes (setTowerCamera: the camera position)

   DECLARE_PERSISTENT( SimCameraEasyEvent );

   SimCameraEasyEvent();
   void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// CameraLockFocusEvent -- one byte, the lock.  Registered at its original tag 0x475.
// The constructor is inlined at its one poster, the
// cameraLockFocus arm of HercPlugin::consoleCallback: vtable and type, no
// flags -- the arm sets Guaranteed and Ordered itself. The receiver is ActionCoordinator (0x275),
// whose 0x475 arm sets $camera::lockFocus (ssActionCoordinator.cpp).

class CameraLockFocusEvent : public SimEvent
{
  public:
   bool lock;                       // one flag on the wire, no base addressing

   DECLARE_PERSISTENT( CameraLockFocusEvent );

   CameraLockFocusEvent() { type = CameraLockFocusEventType; }
   void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// SimCameraOrbitKilledByEvent (tag 0x474).
// The server names the killer to the victim's client: the poster is
// postTextEvent, addressed { 0, 0x278, client }.
// The wire is a 7-bit length and that many raw bytes, no SimEvent addressing; the unpack sets the
// address to { 0, 0x278, 0 } itself -- the receiver's orbit camera.

class SimCameraOrbitKilledByEvent : public SimEvent
{
  public:
   char name[ 128 ];               // the killer's name, NUL-terminated

   DECLARE_PERSISTENT( SimCameraOrbitKilledByEvent );

   SimCameraOrbitKilledByEvent();
   void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// SplineUpdateEvent -- one dword: the spline camera's poster (inside cachePathSegmentControlPoints) stores the
// nearest path node's index + 1 and posts it to the path group's manager id with flag 0x800; the receiver's
// handler runs a script callback named from it on the server.  Both halves carry the SimEvent addressing
// and then four raw bytes.
// The constructor is inlined at both of its sites (TaggedClass::create and the poster):
// flags |= Guaranteed, then |= Ordered, the type, the node = 0.

class SplineUpdateEvent : public SimEvent
{
  public:
   Int32 node;                      // the nearest waypoint's index + 1

   DECLARE_PERSISTENT( SplineUpdateEvent );

   SplineUpdateEvent()
   {
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
      type = SplineUpdateEventType;
      node = 0;
   }
   // The base addressing, then the node as four raw bytes of a local copy.
   void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
   {
      SimEvent::pack( manager, ps, bstream );
      bstream->write( node );
   }

   // The mirror: four bytes straight into the node.
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
   {
      SimEvent::unpack( manager, ps, bstream );
      bstream->read( &node );
   }
};


//---------------------------------------------------------------------------------------------
// The server's poster for the easy event: the
// event's objects are force-scoped for 30 s, then a heap copy goes to the PlayerManager
// (original id 0x273, this tree's PlayerManagerId -- the drop arm's precedent, ssSquadOrder.cpp).
void postCameraEasyEvent( SimManager *manager, const SimCameraEasyEvent *event );

// PlayerManager::broadcastCameraEasyEvent / broadcastCameraOrbitEvent (PlayerManager.h), the two camera arms of
// PlayerManager::processEvent: a copy of the event
// per GhostManager, Guaranteed|Ordered, addressed to that connection, posted on the
// PlayerManager's own manager.  Both answer true.

#endif
