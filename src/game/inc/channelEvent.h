#ifndef _SS_CHANNEL_EVENT_H_
#define _SS_CHANNEL_EVENT_H_

#include <ssEventTypes.h>
#include <simBase.h>

#define SS_CHANNEL_EVENT_KEY_BITS         16
#define SS_CHANNEL_EVENT_KEY_MAXIMUM      ( ( 1U << SS_CHANNEL_EVENT_KEY_BITS ) - 1 )
#define SS_CHANNEL_EVENT_CONFIGURE        0
#define SS_CHANNEL_VALUE_BITS             2
#define SS_CHANNEL_ACTIVE_SOUND_HANDLE_LIMIT_BITS  2
#define SS_CHANNEL_PENDING_CHAT_EVENT_LIMIT_BITS 3
#define SS_CHANNEL_INITIAL_ACTIVE_SOUND_HANDLE_LIMIT 1
#define SS_CHANNEL_INITIAL_PENDING_CHAT_EVENT_LIMIT  3
#define SS_CHANNEL_EVENT_BLOCK_OPERATION  1
#define SS_CHANNEL_EVENT_STOP_PLAYBACK    2

class BitStream;
namespace Net { class PacketStream; }

// Original ChannelEvent, type 0x46c (constructor).
class ChannelEvent : public SimEvent
{
public:
   Int32 eventKey;                         // producer uses a SimObject id or IDCH value
   Int32 operation;
   UInt8 activeSoundHandleLimit;           // operation 0 limit for concurrent SFX handles
   UInt8 pendingChatEventLimit;            // operation 0 limit for queued ChatEvents

   ChannelEvent();
   ChannelEvent( const ChannelEvent &event ) { *this = event; }
   DECLARE_PERSISTENT( ChannelEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *packet, BitStream *bits );
   virtual void unpack( SimManager *manager, Net::PacketStream *packet, BitStream *bits );
};


#endif
