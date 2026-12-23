#ifndef _SS_HUD_BUTTON_H_
#define _SS_HUD_BUTTON_H_

#include <simGuiSimpleText.h>

namespace SimGui {

// SimGui::HudButton:, sizeof 0x2e4.
class HudButton : public SimpleText
{
   typedef SimpleText Parent;
public:
   DECLARE_PERSISTENT(HudButton);

   bool drawBackground;

   HudButton();
   void onMouseEnter(const Event &event);
   void onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect);
   Persistent::Base::Error write(StreamIO &stream, int version, int user);
   Persistent::Base::Error read(StreamIO &stream, int version, int user);
   void inspectRead(Inspect *inspector);
   void inspectWrite(Inspect *inspector);
};

}
#endif
