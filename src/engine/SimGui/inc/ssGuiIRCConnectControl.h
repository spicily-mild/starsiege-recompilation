#ifndef _SSGUIIRCCONNECTCONTROL_H_
#define _SSGUIIRCCONNECTCONTROL_H_

#include "simGuiCtrl.h"

namespace SimGui
{

class GuiIRCConnectControl : public Control
{
   typedef Control Parent;
public:
   DECLARE_PERSISTENT(GuiIRCConnectControl);
   GuiIRCConnectControl();
   ~GuiIRCConnectControl();
   void onWake();
   DWORD onMessage(SimObject *sender, DWORD msg);
};

}  // namespace SimGui

#endif
