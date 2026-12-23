#ifndef _SS_CHAT_EVENT_H_
#define _SS_CHAT_EVENT_H_

#include <simBase.h>
#include <channelEvent.h>
#include <m_point.h>

class SimManager;
class BitStream;
namespace Net { class PacketStream; }
class StreamIO;

#define SS_CHAT_DEMO_RECORD_TAG                    9
#define SS_CHAT_RECIPIENT_BITS                     12
#define SS_CHAT_SENDER_BITS                        10
#define SS_CHAT_TEAM_BITS                          4
#define SS_CHAT_CHANNEL_BITS                       16
#define SS_CHAT_RECIPIENT_NAME_LENGTH_BITS         6
#define SS_CHAT_TEXT_LENGTH_BITS                   9
#define SS_CHAT_ORIGIN_ID_BITS                     32
#define SS_CHAT_ORIGIN_COMPONENT_BITS              24
#define SS_CHAT_ORIGIN_WORLD_SCALE_INITIAL         65536.0f
extern float ssChatOriginWorldUnitsPerWireUnit;
extern float ssChatOriginWireUnitsPerWorldUnit;
#define SS_CHAT_RECIPIENT_NAME_CAPACITY             65
#define SS_CHAT_TEXT_CAPACITY                       513
#define SS_CHAT_RECIPIENT_MASK_LIMIT                16
#define SS_CHAT_TEAM_NAME_BUFFER_CAPACITY           64
#define SS_CHAT_TEAM_SEPARATOR                      ","
#define SS_CHAT_LOG_TEXT_WITH_VALUE_AND_TEXT        "%s %s->%s: (%s) %s"
#define SS_CHAT_LOG_TEXT_WITH_NAME_AND_TEXT         "%s %s->%s: (%s) %s"
#define SS_CHAT_LOG_TEXT                            "%s %s->%s: %s"
#define SS_CHAT_LOG_VALUE                           "%s %s->%s: (%s)"
#define SS_CHAT_LOG_NAME                            "%s %s->%s: (%s)"
#define SS_CHAT_TEXT_CHUNK_CAPACITY                  0x200

#define SS_CHAT_DISPATCHER_CLASS_TAG                 0x286

// The short text fields and optional origin follow the exact constructor and
// codec accesses.
class ChatEvent : public SimEvent
{
public:
   Int32 senderId;
   Int32 recipient;
   UInt8 senderTeamMask;
   Int32 channelId;
   Int32 messageReference;
   char messageName[ SS_CHAT_RECIPIENT_NAME_CAPACITY ];
   char text[ SS_CHAT_TEXT_CAPACITY ];
   bool hasOrigin;
   Int32 originId;
   Point3F origin;

   ChatEvent();
   ChatEvent( const ChatEvent &event ) { *this = event; }
   DECLARE_PERSISTENT( ChatEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *packet, BitStream *bits );
   virtual void unpack( SimManager *manager, Net::PacketStream *packet, BitStream *bits );

   void packDemoRecord( StreamIO *stream ) const;
   void unpackDemoRecord( StreamIO *stream );
};

class ChatDispatcher : public SimObject
{
public:
   VectorPtr<ChatEvent *> pendingEvents;

   ChatDispatcher();
   DECLARE_PERSISTENT( ChatDispatcher );
   virtual bool processEvent( const SimEvent *event );
   virtual bool onChatEvent( const ChatEvent *event );
   virtual bool onChannelEvent( const ChannelEvent *event );

   // Borland fastcall: this/recipient/channel in registers; remaining arguments
   // are pushed left to right, with origin nearest the return address.
   void routeMessage( Int32 recipient, Int32 channelId, const char *text,
                      const char *messageName, Int32 messageReference, float delay,
                      Int32 originId, const Point3F *origin );

   void splitLongChatMessage( Int32 recipient, Int32 senderId, UInt8 senderTeamMask,
                              Int32 channelId, const char *text, const char *messageName,
                              Int32 messageReference, Int32 originId, const Point3F *origin );
};


#endif
