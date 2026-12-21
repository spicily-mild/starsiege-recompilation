#ifndef _SSGUISHUTDOWNNOTIFY_H_
#define _SSGUISHUTDOWNNOTIFY_H_

#include "simGuiCtrl.h"

namespace SimGui
{

// tag SGks, sizeof 0x1ac (Control's: no fields of its own)
// over Control's: slots 5, 7 (destructor, the
// implicit one), 8 processEvent, 44 onWake and 53 onMessage (the primary-vtable slot Borland gives
// an override of Responder::onMessage).  Its constructor is implicit, inlined into the factory
// It is in no shell .gui: a dialog builds it.
class GuiShutDownNotifyController : public Control
{
   typedef Control Parent;
public:
   DECLARE_PERSISTENT(GuiShutDownNotifyController);
   void showPanel(DWORD tag);
   bool processEvent(const SimEvent *event);
   void onWake();
   DWORD onMessage(SimObject *sender, DWORD msg);
};

}  // namespace SimGui

#endif
