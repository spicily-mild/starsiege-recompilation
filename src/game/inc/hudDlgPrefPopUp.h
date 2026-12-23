#ifndef _SS_HUD_DLG_PREF_POPUP_H_
#define _SS_HUD_DLG_PREF_POPUP_H_

#include <ssHudTitleWin.h>
#include <simGuiScrollCtrl.h>

namespace SimGui {

class HudDlgPrefPopUp : public HudTitleWin
{
   typedef HudTitleWin Parent;
public:
   class Layout {
   public:
      Layout() {}
      Int32 padding;
      Int32 scrollBitmapTag;
      Point2I scrollPosition;
      Point2I scrollExtent;
      Int32 labelHeight;
      Int32 sliderHeight;
      Int32 buttonWidth;
      Int32 comboTextDelta;
      Int32 buttonTextDelta;
      Int32 buttonHeight;
   };

   Layout m_layout[ResourceSetCount];
   GuiScrollCtrl *m_scroll;
   ActiveCtrl *m_content;

   DECLARE_PERSISTENT(HudDlgPrefPopUp);
   HudDlgPrefPopUp();
   bool onAdd();
   void onRemove();
   void onWake();
   DWORD onMessage(SimObject *sender, DWORD message);
   void setCanvasMeetsMinimumResolution(Int32 resolution);
   void populateKeyMapList();
};

}
#endif
