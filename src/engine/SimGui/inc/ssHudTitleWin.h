#ifndef _SS_HUD_TITLE_WIN_H_
#define _SS_HUD_TITLE_WIN_H_

#include <ssHudControls.h>

namespace SimGui {

class HudTitleWin : public HudSimpleText
{
   typedef HudSimpleText Parent;
public:
   DECLARE_PERSISTENT(HudTitleWin);
   Int32 titlePadding[ResourceSetCount];

   HudTitleWin();
   Persistent::Base::Error read(StreamIO &stream, int version, int user);
   Persistent::Base::Error write(StreamIO &stream, int version, int user);
   void inspectRead(Inspect *inspector);
   void inspectWrite(Inspect *inspector);
   void onWake();
   void setCanvasMeetsMinimumResolution(Int32 resolution);
   bool containsPoint(Point2I point);
   void onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect);
   Int32 getMouseCursorTag();
   Int32 titleHeight(Int32 resolution);
   bool containsControlRecursive(Control *container, Control *target);
};

}
#endif
