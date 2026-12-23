#ifndef _SSHUDTIMEREVENT_H_
#define _SSHUDTIMEREVENT_H_

//
// HudTimerEvent -- the original HUD-timer event, under its original NAME.  Bodies in
//
// RTTI descriptor: 'HudTimerEvent'
// sizeof 0x12c, one base SimEvent, no destructible members, destructor.
// vtable, ten slots in the tree's Persistent::Base / SimEvent order:
//     slot 5 getClass   slot 6 pack   slot 7 unpack
//     slot 8 dump     (SimEvent's)              slot 9
// getClass/pack/unpack sit in the original HUD timer TU (SimGui::HudMtrTimer's, 0x00528xxx), which this
// tree does not have; the implicit destructor and a copy of the vtable were emitted in the ESBasePlugin
// TU, where setHudTimer's arm constructs the event.  TaggedClass<HudTimerEvent> has its own
// descriptor (sizeof 0x98) and getClass returns its instance.
//
// THE constructor is inline in the original source: setHudTimer (after
// operator new(0x12c)) runs SimEvent's, stores the vtable and type 0x46a, then timerMask = 7 and
// text[0] = 0.  No flags.
//
// Registered AT 0x46a. The tree's SSPlayerReadyEventType sat on 0x46a until it moved to SimRangeNum(
// FearTypeRange, 55 ) (inc/ssWaitRoomDelegate.h has the evidence that 55 is free in both builds). The
// original static initialiser registers TaggedClass<HudTimerEvent> with tag 0x46a
// and getClass returns it; IMPLEMENT_PERSISTENT_TAG is the same pair.
// Inbound, netEventManager.cpp admits 0x46a
// (ssInboundEventSupported) so Persistent::create builds this class and unpack addresses it to 0x275.
//
// The same initialiser builds the hud timer table: three 0x10c-byte records by
// vector_new (the element constructor sets its first byte to 1).  hudTimerSetState,
// the routine ActionCoordinator's case 0x46a calls once per selected timer, is the only
// writer this tree has; SSHudTimerRecord below is its record.
//
// THE addressee.  unpack sets the address to object 0x275 (629), the same id ActionCoordinator's
// processEvent case 0x46a serves (ssActionCoordinator.cpp SS_AC_HUD_TIMER_EVENT) and the id
// inc/ssHercQuery.h names ActionCoordinatorId.  It is the original number, kept.
//

#include <ssEventTypes.h>
#include <simBase.h>
#include <simEvDcl.h>

class SimManager;
class BitStream;
namespace Net { class PacketStream; }

#define SS_HUD_TIMER_EVENT_ADDRESSEE  0x275      // unpack's address.set(0x275)

class HudTimerEvent : public SimEvent
{
  public:
   // Which timers: setHudTimer ORs 1/2/4 for each '1'/'2'/'3' in its timerSet argument and takes
   // 7 for 'A'/'a'.  Packed in 3 bits.
   Int32 timerMask;
   char  text[ 256 ];                      // the header, strcpy'd; writeString/readString
   // The time in seconds.  Packed only when > 0, in 14 bits of quarter seconds; an unpacked event
   // without one carries -1.0f.
   float time;
   // setHudTimer stores 1 or -1 (the elapse direction); pack sends (direction == 1) and unpack
   // stores 1 or 0.  The asymmetry is the original code's.
   Int32 direction;

   HudTimerEvent() { type = HudTimerEventType; timerMask = 7; text[0] = 0; }
   DECLARE_PERSISTENT( HudTimerEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// One record of the HUD timer table (3 of them, 0x10c bytes each: the index arithmetic
// i*0x21*2+i = i*0x43 dwords and the vector_new element size 0x10c).
class SSHudTimerRecord
{
public:
   UInt8 idle;                             // 1 = no timer running; the element ctor's only store
   char  text[ 259 ];
   float endTime;                          // the manager clock at the set plus the event's time
   Int32 direction;                        // 1 when the event's direction > 0, else 0
   SSHudTimerRecord() { idle = 1; }
};

extern SSHudTimerRecord gSSHudTimerRecords[ 3 ];

// Applies one HudTimerEvent to timer `index`; false
// only when the timer is running, not yet due and the new time is positive.
namespace SimGui { bool hudTimerSetState( SimManager *manager, Int32 index, const char *text, float time, Int32 direction ); }

#endif
