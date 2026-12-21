#ifndef _SSPLAYERADDEVENT_H_
#define _SSPLAYERADDEVENT_H_

//
// The player-add announcement, recovered from Starsiege.exe.  See.
//
//     191 bytes
//     60 bytes   (the constructor)
//
// This tree already does this, and saying so is the point of transcribing it anyway. What this file
// adds is the original layout and the original field identities -- which fields travel, at what
// offsets, in what order, and which ClientRep fields they come from -- none of which the tree's
// version matches, because it embeds a whole ClientRep instead. It is a reference for the wire
// format, not a replacement for a working path. See the wiring section in the .cpp.
//

#include <ssEventTypes.h>
#include <simBase.h>
#include <FearDcl.h>

class BitStream;
namespace Net { class PacketStream; }


//---------------------------------------------------------------------------------------------
// The event, original type 0x44d, allocation 0xb4 = 180 bytes.
//
// The type is the original 0x44d, and it is the persistent tag too.  It was a free index (FearTypeRange + 53) while the tree's Tribes
// DeltaScoreEvent held 1101; r358a moved that event to 0x47c, so the original id is free.  The normal demo-playback path constructs
// events by their persistent tag. The Starsiege-connect path also dispatches this class.
// 0x44d = FearTypeRange + 11.

// The member layout follows the builder's stores and the pack and unpack routines, which read the same six
// fields in the same order. fieldAC sits between deaths and the team mask and nothing here reads or writes it,
// but it must exist: pack reads the team mask after it (leaving it out put the mask at the wrong displacement).
// The virtual slot order is that of MissionEndNotifyEvent (getClass, pack, unpack, SimEvent::dump, destructor).
class PlayerAddEvent : public SimEvent
{
  public:
   Int32 clientId;
   char  name[64];
   char  squad[64];
   Int32 kills;
   Int32 deaths;
   Int32 fieldAC;
   UInt8 teamMask;

   PlayerAddEvent();
   DECLARE_PERSISTENT( PlayerAddEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};


struct PlayerRep;   // inc/ssPlayerRep.h -- the record the six source fields are read from

// Builds one announcement from the source ClientRep and posts it to the destination manager id.
void postPlayerAddEvent( SimManager      *manager,
                           const PlayerRep *src,
                           Int32            destManagerId );

#endif
