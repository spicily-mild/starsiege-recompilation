//
// dummyScopeObject.h -- DummyScopeObject, the original class used as the scope object.
//
// RTTI descriptor: sizeof 0x6c, SimNetObject its only base, destructor
// (~Vector<GhostRef> then ~SimObject).  The vtable is SimNetObject's slot for slot but
// two: the destructor and the LAST slot, SimNetObject::buildScopeAndCameraInfo,
// which overrides it (1170 B).
//
// What it is.  The server-side PlayerPacketStreamClient builds one in onAdd
// (`new 0x6c`, SimNetObject ctor, vtable, its PSC member = the PSC, addObject,
// deleteNotify) and keeps it in the PSC.  PlayerPacketStreamClient::readPacket names it the ghost
// manager's scope object (setScopeObject) when the client's PSC block carries the
// scope-position tail, so a client with no controlled vehicle -- a camera, a replay -- still gets a
// scope: the box around the PSC's scope position.  It is never ghosted itself.
#ifndef _SSDUMMYSCOPE_H_
#define _SSDUMMYSCOPE_H_

#include <simNetObject.h>

class PlayerPacketStreamClient;

class DummyScopeObject : public SimNetObject
{
   typedef SimNetObject Parent;
public:
   PlayerPacketStreamClient *psc;                // the owning PlayerPacketStreamClient; its control object and scope position

   // Inline, as the original onAdd inlines it: SimNetObject ctor, vtable, psc = the PSC.
   DummyScopeObject( PlayerPacketStreamClient *owner ) { psc = owner; }
   void buildScopeAndCameraInfo( Net::GhostManager *gm, CameraInfo *cam );
};


#endif
