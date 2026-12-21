#ifndef _SSPLAYERMANAGEREVENTS_H_
#define _SSPLAYERMANAGEREVENTS_H_

//
//
// Each class here is the original class under its original NAME, so the compiler-generated members
// (TaggedClass<T>::create/dump/initFields/~TaggedClass, the implicit destructors) carry the original
// symbol names. Every class was proved from its RTTI descriptor and its vtable.
//
//   class                       type   sizeof  registered here?
//   GameStatusEvent             0x45d  0x20  yes
//   PlayerResumeEvent           0x462  0x20  yes
//   ServerPriorityMessageEvent  0x465  0x120  yes
//   MissionEndNotifyEvent       0x45e  0x24  yes
//   PlayerSuicideEvent          0x463  0x24  yes
//   MissionInfoEvent            0x45b  0x60  yes
//   PlayerInfoEvent             0x458  0xa8  yes
//   PlayerReadyEvent            0x456  0x2c  yes
//   HostilitiesChangedEvent     0x468  0x20  yes
//   HudMapViewOffsetEvent       0x46e  0x28  yes
//   GameInfoEvent               0x46f  0x420  yes
//   CDAudioCommandEvent         0x471  0x128  yes
//   PreLoadEvent                0x472  0xa8  yes
//
// The original registration.  The TU's static initialiser constructs each class's
// TaggedClass<T> with tag == the event type (PlayerSuicideEvent's tag is 0x463, which
// getClassRep returns).  So persistent tag and
// event type are one number in the original game, as EventManager requires.
//
// The Tribes events that sat on original ids (TargetNameEvent 0x45d, DataBlockEvent 0x458 now on
// 0x47e, PlayerSkinEvent 0x462, PlayerSelectCmdrEvent 0x456) are gone or moved:
// AbstractTaggedClass::linkTag (Core/code/persist.CPP) overwrites fastTable[tag] with whichever
// registers last, so two classes on one tag would give one the other's wire tag.
//
// readPacket asks ssConsumeInboundEventOutcome, which tells a failed read (FAILED: "Invalid
// packet.", the packet stops, nothing is created) from a tag with no arm (NO_CASE: the admission
// list in ssJoinEvents.cpp and Persistent::create decide).
//
// THE addressee.  Every original constructor and several unpacks set the address to 0x273 -- 627, the
// original PlayerManager's object id (PlayerManagerId).  The tree's own
// PlayerManagerId is the same 627 since R4 (fear/inc/FearDcl.h); these bodies keep the literal.
//

#include <ssEventTypes.h>
#include <simBase.h>
#include <simEvDcl.h>
#include <joinEvents.h>
#include <string.h>
#include <m_point.h>

class SimManager;
class BitStream;
namespace Net { class PacketStream; }


//---------------------------------------------------------------------------------------------
// The two BASE-ONLY classes: their vtables carry SimEvent's own pack/unpack,
// so they add nothing but a type.  create: type; Guaranteed; Ordered.
class GameStatusEvent : public SimEvent
{
  public:
   GameStatusEvent()   { type = GameStatusEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );   // stable build: refused at a server
#line 63
   DECLARE_PERSISTENT( GameStatusEvent );                  // getClass (registered: no other class holds 0x45d now)
};

class PlayerResumeEvent : public SimEvent
{
  public:
   PlayerResumeEvent() { type = PlayerResumeEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   // The id-taking inline constructor handleTargetedVehicleEvent inlines: the id is
   // loaded before the base stores (the argument), then vtable, type, Guaranteed | Ordered, and the address
   // { 0, PlayerManagerId, id }.  Original has no standalone copy of either constructor.
   PlayerResumeEvent( Int32 id ) { type = PlayerResumeEventType; flags.set( Guaranteed ); flags.set( Ordered );
                                   address.set( PlayerManagerId, id ); }
   void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );   // stable build: refused at a server
#line 75
   DECLARE_PERSISTENT( PlayerResumeEvent );
};

//---------------------------------------------------------------------------------------------
// ServerPriorityMessageEvent -- 0x120 bytes: a 256-byte text.  The client's processEvent
// arm hands the event's text to appendCopiedStringToVector, the manager's
// priority-message queue.  create leaves the text uninitialised.
class ServerPriorityMessageEvent : public SimEvent
{
  public:
   char text[ 256 ];

   DECLARE_PERSISTENT( ServerPriorityMessageEvent );
   ServerPriorityMessageEvent() { type = ServerPriorityMessageEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   // The (id, text) inline constructor storeSecondaryManagerString inlines: the address
   // { 0, PlayerManagerId, id } and strncpy( text, msg, 0xff ) after the flags.
   // stable build: text[255] = 0 after the copy (retail leaves a 255+ character text unterminated; pack's strlen then ran on).
#line 91
   ServerPriorityMessageEvent( Int32 id, const char *msg ) { type = ServerPriorityMessageEventType; flags.set( Guaranteed ); flags.set( Ordered );
                                                             address.set( PlayerManagerId, id ); strncpy( text, msg, 0xff ); text[ 255 ] = 0; }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// MissionEndNotifyEvent -- 0x24 bytes: an owned string (the dtor delete[]s it).
// create (the default constructor) sets the type and a null string and NO flags.
class MissionEndNotifyEvent : public SimEvent
{
  public:
   char *message;                          // new[]'d by the constructor and by unpack

   MissionEndNotifyEvent() { type = MissionEndNotifyEventType; message = 0; }
   MissionEndNotifyEvent( Int32 managerId, const char *msg );
   virtual ~MissionEndNotifyEvent() { delete [] message; }
   DECLARE_PERSISTENT( MissionEndNotifyEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// PlayerSuicideEvent -- 0x24 bytes: the sender manager's id.  pack/unpack /
// are the base addressing plus one symmetric 4-byte field.
class PlayerSuicideEvent : public SimEvent
{
  public:
   Int32 senderManagerId;

   DECLARE_PERSISTENT( PlayerSuicideEvent );
   PlayerSuicideEvent() { type = PlayerSuicideEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   // The poster's inline constructor: type, the id, the two flags, then
   // the address { NULL, 0x273, 0x800 = ServerManagerId }.
   PlayerSuicideEvent( Int32 senderId )
   {
      type = PlayerSuicideEventType;
      senderManagerId = senderId;
      flags.set( Guaranteed );
      flags.set( Ordered );
      address.set( PlayerManagerId, ServerManagerId );
   }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// MissionInfoEvent -- 0x60 bytes: a 64-byte name.  create leaves it uninitialised.
class MissionInfoEvent : public SimEvent
{
  public:
   char missionName[ 64 ];

   MissionInfoEvent() { type = MissionInfoEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   MissionInfoEvent( Int32 managerId, const char *name );
   DECLARE_PERSISTENT( MissionInfoEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// PlayerInfoEvent -- 0xa8 bytes.  The two 64-byte strings and the byte are the same three fields a
// PlayerRep carries in its name members (inc/ssPlayerRep.h), but nothing here reads a rep.
class PlayerInfoEvent : public SimEvent
{
  public:
   char  name[ 64 ];
   char  squad[ 64 ];
   UInt8 team;
   Int32 playerId;

   PlayerInfoEvent()
   {
      type = PlayerInfoEventType;
      team = 0;
      name[0] = 0;
      squad[0] = 0;
      flags.set( Guaranteed );
      flags.set( Ordered );
   }
   PlayerInfoEvent( Int32 managerId, Int32 id, const char *nm, const char *sq, UInt8 tm );
   DECLARE_PERSISTENT( PlayerInfoEvent );                             // getClass (registered: DataBlockEvent no longer holds 0x458)
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// PlayerReadyEvent -- 0x2c bytes.  The default constructor (create) does NOT set the type
// or the flags: it zeroes the three fields and nothing else.
class PlayerReadyEvent : public SimEvent
{
  public:
   Int32 playerId;
   bool  ready;
   Int32 refusalCode;                      // 0, or the server's refusal 1..4 (forceReturnToShell's code)

   PlayerReadyEvent() { playerId = 0; ready = false; refusalCode = 0; }
   PlayerReadyEvent( Int32 managerId, Int32 id, bool rdy );
   DECLARE_PERSISTENT( PlayerReadyEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// HostilitiesChangedEvent -- 0x20 bytes.  Its body IS the global team hostility table: pack/unpack
// call packTeamMaskTable/unpackTeamMaskTable (packTeamHostility/unpackTeamHostility) and nothing
// else -- no SimEvent addressing on the wire.
class HostilitiesChangedEvent : public SimEvent
{
  public:
   HostilitiesChangedEvent() { type = HostilitiesChangedEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   DECLARE_PERSISTENT( HostilitiesChangedEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// HudMapViewOffsetEvent -- 0x28 bytes: the map view's origin, one Point2F, no SimEvent::pack.  The original sender
// (PlayerManager::saveMapViewAndFlush) builds it with the two-argument constructor inlined and the receiver
// (processEvent's 0x46e arm) hands `ev->offset` to saveMapViewAndFlush BY VALUE: both read it as one 8-byte struct.
class HudMapViewOffsetEvent : public SimEvent
{
  public:
   Point2F offset;                         // x, y (floats: the console command computes x - 4096, y + 4096)

   HudMapViewOffsetEvent()
   {
      type = HudMapViewOffsetEventType;
      flags.set( Guaranteed );
      flags.set( Ordered );
      offset.set( 0, 0 );
   }
   // The two-argument form, inlined at its one original site: type 0x46e, Guaranteed | Ordered, address
   // { 0, 0x273, the destination manager }, then the origin.
   HudMapViewOffsetEvent( Int32 managerId, Point2F origin )
   {
      type = HudMapViewOffsetEventType;
      flags.set( Guaranteed );
      flags.set( Ordered );
      address.set( PlayerManagerId, managerId );
      offset = origin;
   }
   DECLARE_PERSISTENT( HudMapViewOffsetEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// GameInfoEvent -- 0x420 bytes: a 1024-byte text, sent with its terminator.
class GameInfoEvent : public SimEvent
{
  public:
   char info[ 1024 ];

   DECLARE_PERSISTENT( GameInfoEvent );
   GameInfoEvent() { type = GameInfoEventType; flags.set( Guaranteed ); flags.set( Ordered ); }
   // The two-argument form, inlined at both original sites (storeManagerString and
   // onPlayerAdd): type 0x46f, Guaranteed | Ordered, address
   // { 0, 0x273, the destination manager }, then a non-null non-empty text strncpy'd 0x3ff with the
   // NUL at the buffer's end, otherwise info[0] = 0.
   GameInfoEvent( Int32 managerId, const char *text )
   {
      type = GameInfoEventType;
      flags.set( Guaranteed );
      flags.set( Ordered );
      address.set( PlayerManagerId, managerId );
      if( text && text[ 0 ] )
      {
         strncpy( info, text, sizeof( info ) - 1 );
         info[ sizeof( info ) - 1 ] = 0;
      }
      else
         info[ 0 ] = 0;
   }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// The CDAudioCommandEvent's command: the CDAudio call the client half makes.
enum CDAudioCommand { CDAudioSetPlaylist = 0, CDAudioStop = 1, CDAudioRestartPlaylist = 2, CDAudioClearPlaylist = 3 };

// CDAudioCommandEvent -- 0x128 bytes: a command word, a count, and up to 64 track dwords.
// create: command = 1, count = 0, and NO flags.
class CDAudioCommandEvent : public SimEvent
{
  public:
   Int32 command;
   Int32 count;
   Int32 tracks[ 64 ];

   DECLARE_PERSISTENT( CDAudioCommandEvent );
   CDAudioCommandEvent() { type = CDAudioCommandEventType; command = 1; count = 0; }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

//---------------------------------------------------------------------------------------------
// PreLoadEvent -- 0xa8 bytes: a 132-byte name and a dword after it.
class PreLoadEvent : public SimEvent
{
  public:
   char  name[ 132 ];
   Int32 managerId;                        // the asking manager's id on a request; the answering one on a reply

   DECLARE_PERSISTENT( PreLoadEvent );
   PreLoadEvent()
   {
      type = PreLoadEventType;
      name[0] = 0;
      managerId = 0;
      flags.set( Guaranteed );
      flags.set( Ordered );
   }
   // The inline constructor postPreloadRequest and the server's answer inline:
   // the vtable, type, the name (strncpy over 0x80 bytes, its last byte cleared), the sending
   // manager's id, the two flags.  The poster sets the address itself, after the allocation test.
   PreLoadEvent( Int32 senderManagerId, const char *preloadName )
   {
      type = PreLoadEventType;
      strncpy( name, preloadName, 128 );
      name[ 128 ] = 0;
      managerId = senderManagerId;
      flags.set( Guaranteed );
      flags.set( Ordered );
   }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

#endif
