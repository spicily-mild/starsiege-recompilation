#ifndef _SS_HUD_DLG_CHAT_H_
#define _SS_HUD_DLG_CHAT_H_

// SimGui::HudDlgChat, the in-mission "Chat.dlg" message box (sizeof 0x2b8, base HudTitleWin,
// vtable, responder, persistent tag 'Ehch' on the class record, getClassRep,
// factory).  The dialog is pushed by the action coordinator's tell-target / tell-team / tell-all
// actions (IDDLG_CHAT, "$Tell::Type", "$Tell::Target"); onWake reads those console variables and shows the matching prompt as the title.
// One GuiTextEdit child takes the typing; the first Enter its key code reports sends the line to the chat dispatcher and closes the dialog.
//
// Member evidence: constructor, onAdd, setCanvasMeetsMinimumResolution, onWake,
// onKeyDown.  The original RTTI member list for this class is empty (no destructible member); the layout array's element
// constructor is empty.  The class is registered in the persistent table between HudMtrCommand and HudDlgScoreBoard.

#include <ssHudTitleWin.h>
#include <guiTextEdit.h>

namespace SimGui {

class HudDlgChat : public HudTitleWin
{
   typedef HudTitleWin Parent;
public:
   // One cell per resolution, 0x14 B (the array's element constructor is empty).
   class Layout {
   public:
      Layout() {}
      Point2I editPosition;           // the text edit's position inside the dialog
      Point2I editExtent;             // the text edit's size (setCanvasMeetsMinimumResolution applies only the width)
      Int32 editHighlightFontTag;     // the text edit's highlight font (dimmed HUD font)
   };

   Layout m_layout[ResourceSetCount];
   GuiTextEdit *m_edit;                          // the typing field, built by onAdd
   Int32 m_tellType;                             // "Tell::Type": IDSTR_TELL_PLAYER / _TARGET / _TEAM / _ALL, also the title string tag
   Int32 m_tellTarget;                           // "Tell::Target": the player id a TELL_TARGET message goes to
   Int32 m_unused;                               // never read or written by any member

   DECLARE_PERSISTENT(HudDlgChat);
   HudDlgChat();
   bool onAdd();
   void onWake();
   void onKeyDown(const Event &event);
   void setCanvasMeetsMinimumResolution(Int32 resolution);
};

}
#endif
