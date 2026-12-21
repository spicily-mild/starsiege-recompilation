#ifndef _SSESPARTEVENTS_H_
#define _SSESPARTEVENTS_H_


#include <ssEventTypes.h>
#include <simBase.h>
#include <m_point.h>

class SimManager;
class BitStream;
namespace Net { class PacketStream; }


class ESDestroyEvent : public SimEvent
{
  public:
   UInt8   part;
   Point3F offset;
   Point3F direction;

   ESDestroyEvent() { type = ESDestroyEventType; }
   DECLARE_PERSISTENT( ESDestroyEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

class ESRegenEvent : public SimEvent
{
  public:
   UInt8 part;

   ESRegenEvent() { type = ESRegenEventType; }
   DECLARE_PERSISTENT( ESRegenEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};


#endif
