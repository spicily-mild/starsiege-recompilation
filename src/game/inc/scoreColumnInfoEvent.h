#ifndef _SSSCOREBOARDROWS_H_
#define _SSSCOREBOARDROWS_H_

//
// The scoreboard column-HEADER stream, recovered from Starsiege.exe.  See.
//
//     176 bytes
//     254 bytes
//
// Nothing here carries a scoreboard ROW. What is streamed is the two vectors of column header
// Strings that PlayerManager::buildScoreboardColumns builds out of
// `$ScoreBoard::PlayerColumnHeader%d` and `$ScoreBoard::TeamColumnHeader%d`.
//
// Everything declared here is therefore named ...ScoreboardColumn... rather than ...Row....
//

#include <ssEventTypes.h>
#include <simBase.h>
#include <FearDcl.h>

class PlayerManager;
class BitStream;
namespace Net { class PacketStream; }


//---------------------------------------------------------------------------------------------
// The event, original type 0x45f, allocation 0x1c4 = 452 bytes.
//
// 0x34 + 400 == 0x1c4 exactly, so the payload limit and the allocation are the same number seen
// from two ends.  That is why the limit below is not a guess.
enum { SS_SCOREBOARD_COLUMN_PAYLOAD = 400 };

// The type is the original 0x45f, and it is the persistent tag too.  The normal demo-playback path constructs events by their persistent
// tag; the Starsiege-connect path dispatches it too. It was a free index (FearTypeRange + 52)
// while the tree's Tribes VoiceEvent held 0x45f; r358a moved that event to 0x47f.  0x45f = FearTypeRange + 29.

class ScoreColumnInfoEvent : public SimEvent
{
  public:
   bool  playerColumns;
   Int32 total;
   Int32 start;
   Int32 taken;
   Int32 byteTotal;
   char  payload[SS_SCOREBOARD_COLUMN_PAYLOAD];

   ScoreColumnInfoEvent() : playerColumns( true ), total( 0 ), start( 0 ), taken( 0 )
   {
      type = ScoreColumnInfoEventType;
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
   }
   ScoreColumnInfoEvent( Int32 destManagerId, PlayerManager *pm, bool players, Int32 startIndex );

   DECLARE_PERSISTENT( ScoreColumnInfoEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );

   void appendStringToScoreboardColumn( PlayerManager *pm ) const;
};


#endif
