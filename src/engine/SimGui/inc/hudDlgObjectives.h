#ifndef _SS_HUD_DLG_OBJECTIVES_H_
#define _SS_HUD_DLG_OBJECTIVES_H_

// SimGui::HudDlgObjectives, the in-mission objectives window (sizeof 0x2fc, base HudTitleWin,
// vtable, responder, persistent tag 'Ehdo' on the class record, getClass,
// factory).  Constructor.  It lists every objective of the loaded mission brief (gSsPrimaryObjectives,
// gSsSecondaryObjectives) under two headings: a SimpleText with the objective's status right-aligned beside a TextWrap with its
// short text, inside a scroll control.  The rows are rebuilt whenever the objective count changes.
//
// Member evidence: constructor (stores), onAdd, buildHudTextBlock, setCanvasMeetsMinimumResolution
// (the only reader of the Layout cells), the RTTI member list (the Layout array, the two Vectors).

#include <ssHudTitleWin.h>
#include <simGuiScrollCtrl.h>
#include <simGuiSimpleText.h>
#include <guiTextWrap.h>
#include <tVector.h>

namespace SimGui {

class HudDlgObjectives : public HudTitleWin
{
   typedef HudTitleWin Parent;
public:
   // One cell per resolution, 0x24 B (the array's element constructor is empty).
   class Layout {
   public:
      Layout() {}
      Int32 padding;                 // gap between rows and around the scroll view
      Int32 scrollBitmapTag;         // the scroll bar's bitmap array
      Int32 activeFontTag;           // status font of an objective that is not completed or failed
      Int32 failedFontTag;
      Int32 completedFontTag;
      Int32 minimumHeight;           // window height before the rows are laid out
      Int32 maximumHeight;           // the window grows to fit its rows up to this
      Point2I scrollPosition;        // set by onAdd
   };

   Layout m_layout[ResourceSetCount];
   Vector<SimpleText *> m_texts;                 // [0] primary heading, one status per primary objective, secondary heading, one status per secondary objective
   Vector<GuiTextWrap *> m_wraps;                // one short text per objective, in the same order
   GuiScrollCtrl *m_scroll;
   ActiveCtrl *m_content;                        // the scroll view's content
   Int32 m_visiblePrimaryCount;                  // primary objectives whose status is not "Ignore"
   Int32 m_visibleSecondaryCount;
   Int32 m_objectiveCount;                       // primary plus secondary objectives the rows were built for

   DECLARE_PERSISTENT(HudDlgObjectives);
   HudDlgObjectives();
   bool onAdd();
   void onRemove();
   void onPreRender();
   void setCanvasMeetsMinimumResolution(Int32 resolution);
   void buildHudTextBlock();
   void rebuildHudTextBlock();
};

}
#endif
