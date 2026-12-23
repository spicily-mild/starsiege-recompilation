#ifndef _SSGUITABLIST_H_
#define _SSGUITABLIST_H_

#include "simGuiSimpleText.h"
#include "guiTabCtrl.h"

namespace SimGui
{

   class GuiTabList : public SimpleText
   {
   public:
      DECLARE_PERSISTENT(GuiTabList);
      Control *findHitControl(const Point2I &pt);
      void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
      void renderChild(Control *ctrl, GFXSurface *sfc, Point2I offset, const Box2I &updateRect);

      // Round 12C.  GTtl is SimGui::GuiTabList (0x2e0, its factory writes
      // vtable and responder vtable).  Its responder slot 14 is the
      // thunk: the tab strip consumes its tabs' 0x22665 (repaint,
      // return) and forwards everything else to the plain Responder::onMessage.
      // That is why the original's delegate sees 0x23155 from the general tab and never 0x22665.
      DWORD onMessage(SimObject *sender, DWORD msg);
   };

}  // namespace SimGui

#endif
