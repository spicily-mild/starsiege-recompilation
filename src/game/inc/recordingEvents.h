//
// recordingEvents.h -- the two events the original PlayerPacketStreamClient::processEvent handles
// besides the 0x40a tick.
//
//   RecordingMarkerEvent, 0x28 B, type 0x459
//       mode     0 = a seek: the payload is a time in seconds, anything else is ignored
//       time     a float; past the recording's end (the PSC's recording end) it ends playback, else it seeks
//   RecordingTimeoutEvent, 0x24 B, type 0x46d
//       id       the PSC's record id when posted; a stale id
//                      from an earlier recording does not end this one
#ifndef _SSRECORDINGEVENTS_H_
#define _SSRECORDINGEVENTS_H_

#include <ssEventTypes.h>
#include <simBase.h>


class RecordingMarkerEvent : public SimEvent
{
public:
   Int32 mode;
   float time;
   RecordingMarkerEvent() {}   // ffEvent sets the type and fields after the new
};

class RecordingTimeoutEvent : public SimEvent
{
public:
   Int32 id;
   RecordingTimeoutEvent() { type = RecordingTimeoutEventType; id = 0; }
   RecordingTimeoutEvent( Int32 timeoutId, float when, SimObjectId dest ) { type = RecordingTimeoutEventType; id = timeoutId; time = when; address.set( dest ); }
};


#endif
