#ifndef _SSTASKCOMMANDEVENT_H_
#define _SSTASKCOMMANDEVENT_H_

#include <types.h>
#include <simBase.h>
#include <m_point.h>

//---------------------------------------------------------------------------------------------
// The task-command event, type 0x454 (SS_EV_TASK_COMMAND): Vehicle::processEvent hands it to the AI task
// owner (applyTaskCommandEvent) and Flyer::processEvent to applyNavigationOrder.
// Its derived record starts after SimEvent's 0x20 bytes.  Nothing in the image constructs one.
//---------------------------------------------------------------------------------------------
class TaskCommandEvent : public SimEvent
{
public:
   enum TaskCommand                // taskCommand; the first four match SSAiTaskOwner::AimMode
   {
      TaskCommandPoint = 1,        // a bare point
      TaskCommandObject = 2,       // an object and a point
      TaskCommandOrbit = 3,        // an object to orbit, with the angle and bias
      TaskCommandHeading = 4       // a heading
   };
   Int32      taskCommand;
   Point3F    targetPoint;       // the destination
   float      taskParam;
   float      taskBias;
   Int32      pointTargetMode;
   SimObject *taskTarget;        // the target object
   Int32      refsTargetMode;
};

#endif
