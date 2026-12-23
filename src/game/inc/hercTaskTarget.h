//
// hercTaskTarget.h -- the base Vehicle::onDeleteNotify and SSAiTaskOwner::clearTaskOnTargetDeleted.
//
// Both are transcriptions of the original, and the first reaches the second by a tail call.  The body of
// onDeleteNotify makes three calls: two removals over an id table and a name table (not SimObjectList
// members: one masks an id and walks a hash chain, the other takes a modulo) and one SimObjectList::pushBack.
// The two removals are therefore hooks, not calls, and each announces itself when null.
//
// Every null ops member is loud.  ssVehicleClass.h grants a degradation contract -- a null `ops`, or a null
// member within it, leaves that side effect unperformed and the rest of the teardown still runs -- and that
// contract is how a teardown quietly does less than the original.  So in this file the contract is narrowed:
// every ops struct carries a matching `nullOps` bitmask in its actions record, and the bit for a member is set
// at the point the original code would have made the call.  A bit that is set says "the original performs a
// side effect here and this tree did not"; it is neither an error nor a success, and it must never be invisible.
#ifndef _SS_HERC_SLOTS_CLOSE_H_
#define _SS_HERC_SLOTS_CLOSE_H_

class SSAiTaskOwner;
class Herc;

#include <sim.h>
#include <ml.h>

#include <shapeGroupRep.h>
#include <ssVehicleClass.h>
// forward declarations (TF2b)
struct SSSetTargetActions;
struct SSTargetQuery;
class Vehicle;
class SimObject;


//=================================================================================================
// 3 -- clearTaskOnTargetDeleted.
//
// The guard is the routine.  It acts only when the deleted object IS the task's current target; on a mismatch
// it is a no-op.  An unconditional clear looks equivalent and would forget the task's target on notification of
// ANY object's death.
//
//     task->target = 0     the target slot
//     task->opcode = 0     the task type/opcode word
//     task->param = 0
//     SSAiTaskOwner::pushPreviousTaskTarget( task, 5, 0 )
//     a task flag = 0
//     a task member = 0
//     task->type = 0
//
// Its one callee is a direct call, as in the original: SSAiTaskOwner::pushPreviousTaskTarget is in the image
// and reached by many callers.
//=================================================================================================



#endif // _SS_HERC_SLOTS_CLOSE_H_
