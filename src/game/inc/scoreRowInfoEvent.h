#ifndef _SSSCOREROWINFOEVENT_H_
#define _SSSCOREROWINFOEVENT_H_

//
// ScoreRowInfoEvent, the event the client's PlayerManager::processEvent receives as type 0x460: the cells of ONE
// scoreboard row, packed end to end.  Its server constructor builds it; the persistent factory
// constructs a default instance, which unpack fills before delivery.
//
//     byte   1 for a player row, 0 for a TEAM row
//     int    the row id: the client id, or the team index 0..3
//     int    bytes used in the tail
//     char[0x320]   the cells, each NUL-terminated, packed end to end   (0x2c + 0x320 = 0x34c, the allocation)
//
#include <ssEventTypes.h>
#include <PlayerManager.h>
#include <ssMissionLifecycle.h>


class ScoreRowInfoEvent : public SimEvent
{
  public:
   bool  isPlayerRow;
   Int32 rowId;
   Int32 payloadLen;
   char  payload[ SS_SCOREROW_PAYLOAD_MAX ];

   ScoreRowInfoEvent() : isPlayerRow( true ), rowId( 0 ), payloadLen( 0 )
   {
      type = ScoreRowInfoEventType;
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
   }
   ScoreRowInfoEvent( Int32 destId, bool playerRow, Int32 id,
                        const ScoreRowInfo *cells );
   DECLARE_PERSISTENT( ScoreRowInfoEvent );
   virtual void pack( SimManager *, Net::PacketStream *, BitStream * );
   virtual void unpack( SimManager *, Net::PacketStream *, BitStream * );

   // Takes the event and the string array.
   void copyNamesIntoPointerArray( ScoreRowInfo *names ) const;
};

#endif
