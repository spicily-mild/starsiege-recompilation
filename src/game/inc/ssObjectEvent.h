// ssObjectEvent.h -- the generic object event Vehicle::processEvent's handlers take.  Split out of
// ssAreaDetach.h so ssChatterArms.cpp (which cannot include that header) can use it too.
#ifndef _SSOBJECTEVENT_H_
#define _SSOBJECTEVENT_H_

#include <simBase.h>

// Vehicle::processEvent's generic object events (0x455 notifyDetachAndDeleteObject, the detach arm
// family): a SimEvent followed by the part / attachment code.  notifyDetach reads it as
// a dword (itoa), the other arms as a byte.
class SSObjectEvent : public SimEvent
{
public:
   Int32 partCode;                    // the part code / attachment slot
   Int32 eventCode;                    // handleObjectEventWithChatter's SS_OBJEV_* bit
   Int32 targetId;                      // the id the record-building arms carry into the order
   void *payload;                 // the flag arms' truth value (tested for non-null); the order arms' point pointer
   Int32 value;                   // setChatterSubjectAndTaskTarget's subject
};

#endif
