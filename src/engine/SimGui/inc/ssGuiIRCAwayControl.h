#ifndef _SSGUIIRCAWAYCONTROL_H_
#define _SSGUIIRCAWAYCONTROL_H_

#include "simGuiCtrl.h"
#include "ircClient.h"

namespace SimGui
{

// tag Sira, sizeof 0x1b0 over Control's 0x1ac: slots 5
// (getClass), 7 (destructor: nothing of its own), 44 onWake and 53
// onMessage.  The IRC "away" dialog: it offers to come back when the client's own person is away,
// and otherwise asks for the away message.
class GuiIRCAwayControl : public Control
{
   typedef Control Parent;
public:
   IRCClient *client;   // object 46, bound in onWake

   DECLARE_PERSISTENT(GuiIRCAwayControl);
   GuiIRCAwayControl();
   ~GuiIRCAwayControl();
   void onWake();
   DWORD onMessage(SimObject *sender, DWORD msg);
};

}  // namespace SimGui

#endif
