#ifndef _SSWEAPONARRAYMOUNTEVENT_H_
#define _SSWEAPONARRAYMOUNTEVENT_H_

// WeaponArrayMountEvent -- the original event class (: sizeof 0x28, one base SimEvent at +0),
// vtable, type 0x44a, 0x28 bytes: a SimEvent (vptr, type, flags, time, address,
// sourceManagerId) followed by the mount index and the item type id the WeaponArray reads
// (WeaponArray::processEvent).
//
// The inline constructor, read at Tank::processEvent (the Herc's and the Flyer's
// are the same sequence): the Persistent::Base vptr, the SimEvent vptr, flags
// cleared, the address constructed (0, -1, 0), this class's vptr, the type, then TWO separate ORs of the
// flag word, Guaranteed (1) and Ordered (8).  time and sourceManagerId are never written.
//
// Registered (r359a) under BOTH its tags -- the FOURCC 'WAME' and 0x44a (the static initialiser stores
// 0x454d4157 and 0x44a of TaggedClass) -- so a original client's mount request (the Tank/Herc/
// Flyer arms relay it to the server) builds this class in Persistent::create.  Persistent read/write are slots 0/1
// (pack and unpack), and getClass.
//
// THE WIRE is the two dwords, raw, and NO SimEvent addressing: the sender is a client, whose connection (the packet
// stream's id) names the PlayerRep whose vehicle is the addressee -- unpack looks the rep up on the PlayerManager (0x273)
// and addresses the event to that rep's vehicle, leaving the constructor's address when it has none.
#include <ssEventTypes.h>
#include <simBase.h>

class BitStream;
namespace Net { class PacketStream; }


class WeaponArrayMountEvent : public SimEvent
{
  public:
   Int32 mountIndex;      // the mount index (WeaponArray::putMountedItem's first argument)
   Int32 itemTypeId;     // the item type id; 0 unmounts

   WeaponArrayMountEvent()
   {
      type = WeaponArrayMountEventType;
      flags.set( Guaranteed );
      flags.set( Ordered );
   }

   DECLARE_PERSISTENT( WeaponArrayMountEvent );
   virtual Persistent::Base::Error read( StreamIO &sio, int version, int user );
   virtual Persistent::Base::Error write( StreamIO &sio, int version, int user );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

#endif
