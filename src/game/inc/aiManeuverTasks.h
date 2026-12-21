//
// Declarations for the AI maneuver tasks, kept apart from inc/ssAiManeuver.h.  What this header adds:
//
//   * the three maneuver arms at their original arity.  All three read a flag as a second argument, and
//     dispatchManeuverByType forwards it (its arms pass it through untouched).
//     The one-argument declarations inc/ssAiManeuver.h carried for all six arms were deleted
// Arms 1-3 are in inc/ssAiManeuver.h.
//   * a helper called only by
//     the first arm, cited nowhere in the tree before this round.
//   * ssAiManeuverRandom, the Random the geometry arm draws from (and
//     rollRandomWithinRange's).  Defined in ssAiManeuver.cpp and nowhere else.
//   * the 0x24-byte event they build on the stack and hand to the
//     owner's processEvent virtual.
//

#ifndef _SSAIMANEUVERDECL_H_
#define _SSAIMANEUVERDECL_H_

class SSAiTaskOwner;

#include <ssEventTypes.h>
#include <ssAiManeuver.h>
#include <m_random.h>


extern Random ssAiManeuverRandom;


//---------------------------------------------------------------------------------------------
// The two local navigation events an AI task posts to its owner.  Both are 0x24-byte SimEvents with one
// payload dword, each its own original class (find_rtti.py), and the
// stack frames store each class's own vtable:
//   LocalNavigationArrivedEvent    type 0x455
//   LocalNavigationTimedOutEvent   type 0x467
// The constructors write exactly the fields SimEvent's own default construction writes here: flags 0
// (BitSet32()), the SimAddress triple NULL / -1 / 0 (SimAddress()).  The time and
// sourceManagerId are NOT written by the original code either.  The payload is the task's payload member.
// The event is delivered by a direct processEvent call and never packed.
//---------------------------------------------------------------------------------------------
class LocalNavigationArrivedEvent : public SimEvent
{
public:
   Int32 payload;

   LocalNavigationArrivedEvent( Int32 in_type, Int32 in_payload ) { type = in_type; payload = in_payload; }
};

class LocalNavigationTimedOutEvent : public SimEvent
{
public:
   Int32 payload;

   LocalNavigationTimedOutEvent( Int32 in_type, Int32 in_payload ) { type = in_type; payload = in_payload; }
};


#define SS_AI_LOCAL_NAV_ARRIVED_EVENT   0x455    // Vehicle::processEvent's 0x455 arm

#endif
