#ifndef _SS_RECRUIT_DELEGATE_H_
#define _SS_RECRUIT_DELEGATE_H_

// SimGui::RecruitDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssCampaignSquadState.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of the squad recruiting screen: a list of the pilots of the campaign's roster that may still join the squad, with the
// selected pilot's summary beside it.  sizeof 0x7c, base Delegate,
// persistent tag 'DGrc'.  The constructor is out of line and leaves every member as the allocation had it; the destructor
// is written out, as in the original, so it stores the vtables at entry.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    onNewContentControl  refreshRecruitScreen
//    onMessage            handleSquadScreenMessage (Responder thunk)
class RecruitDelegate : public Delegate
{
   typedef Delegate Parent;

   void markAvailableRecruits();
   void populateRecruitList();

public:
   // Control tags and messages of the screen's .gui.
   enum
   {
      TagPilotList = IDPRC_CTRL_LIST_AVAILABLE,                     // GuiTextList of the pilots that may be recruited
      TagRecruitButton = IDPRC_CTRL_BTN_RECRUIT,                 // active while the list has an entry
      TagPilotSummary = IDPRC_CTRL_PILOTSUMMARY,                  // GuiPilotSummaryCtrl
      TagEmptyNotice = IDPRC_CTRL_TEXT_NOPILOTS,                   // shown instead of the list when no pilot is left
      MsgSelect = IDPRC_MSG_PILOT_SELECTED,                        // a row of the list was picked
      MsgRecruit = TagRecruitButton,              // the pilot is taken into the squad
      MsgLeave = IDGUI_SP_MAIN                          // the screen is left
   };

   enum
   {
      AVAILABLE_COUNT = 0x20                      // roster record ids are below this
   };

   Canvas *m_canvas;
   UInt8 m_available[ AVAILABLE_COUNT ];          // by roster record id: the pilot is free to be recruited

   RecruitDelegate();
   ~RecruitDelegate();
   DECLARE_PERSISTENT( RecruitDelegate );
   bool onAdd();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
