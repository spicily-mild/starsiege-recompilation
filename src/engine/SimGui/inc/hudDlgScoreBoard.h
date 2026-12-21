#ifndef _SS_HUD_DLG_SCORE_BOARD_H_
#define _SS_HUD_DLG_SCORE_BOARD_H_

// SimGui::HudDlgScoreBoard, the in-mission score board window (sizeof 0x284, base HudTitleWin,
// vtable, responder, persistent tag 'Ehsb' on the class record, getClassRep,
// factory).  The window is a HudTitleWin titled "SCORE BOARD" whose body is one
// GuiScoreBoardController (tag 'GSbc'); it sizes itself to the canvas and hands the controller its rectangle.
//
// Member evidence: constructor, onAdd, setCanvasMeetsMinimumResolution.  The original RTTI member list is
// empty (the controller is a raw pointer).

#include <ssHudTitleWin.h>

namespace SimGui {

class GuiScoreBoardController;

class HudDlgScoreBoard : public HudTitleWin
{
   typedef HudTitleWin Parent;
public:
   GuiScoreBoardController *m_controller;        // the score list, built by onAdd

   DECLARE_PERSISTENT(HudDlgScoreBoard);
   HudDlgScoreBoard();
   bool onAdd();
   void setCanvasMeetsMinimumResolution(Int32 resolution);
};

}
#endif
