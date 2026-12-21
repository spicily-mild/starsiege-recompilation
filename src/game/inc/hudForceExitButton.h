#ifndef _SS_HUD_FORCE_EXIT_BUTTON_H_
#define _SS_HUD_FORCE_EXIT_BUTTON_H_

#include <ssHudButton.h>

namespace SimGui {

// RTTI, persistent tag ESfe.
class HudForceExitButton : public HudButton
{
   typedef HudButton Parent;
public:
   bool abortCampaign; // passed to getSimCanvas by onAction

   DECLARE_PERSISTENT(HudForceExitButton);
   HudForceExitButton();
   void onAction();
   void inspectRead(Inspect *inspector);
   void inspectWrite(Inspect *inspector);
   Persistent::Base::Error read(StreamIO &stream, int version, int user);
   Persistent::Base::Error write(StreamIO &stream, int version, int user);
};

}
#endif
