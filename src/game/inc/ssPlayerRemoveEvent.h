#ifndef _SSPLAYERREMOVEEVENT_H_
#define _SSPLAYERREMOVEEVENT_H_


#include <simBase.h>

class BitStream;
namespace Net { class PacketStream; }

class PlayerRemoveEvent : public SimEvent
{
public:
   int pid;

   PlayerRemoveEvent();

   static void post(SimManager *manager, int removeId, int destManagerId);

   void pack(SimManager *manager, Net::PacketStream *ps, BitStream *bs);
   void unpack(SimManager *manager, Net::PacketStream *ps, BitStream *bs);

   DECLARE_PERSISTENT(PlayerRemoveEvent);
};

#endif
