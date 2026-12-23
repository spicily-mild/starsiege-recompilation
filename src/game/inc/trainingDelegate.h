#ifndef _SS_TRAINING_DELEGATE_H_
#define _SS_TRAINING_DELEGATE_H_

// SimGui::TrainingDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssCampaignScriptBlocks.h"
#include "ssTags.h"

namespace SimGui
{

class TrainingDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Control tags of training.gui.
   enum
   {
      TagMissionList = IDTRN_LBX_TRAINING,                   // IDTRN_LBX_TRAINING: GuiTextList of the missions
      TagMissionPicture = IDTRN_BMP_DISP,                // IDTRN_BMP_DISP: GuiBitmapCtrl with the mission's picture
      TagStartButton = IDSTR_START                    // IDSTR_START
   };
   // The messages the controls send: Start and the list send their own tags, EXIT the shell's back message.
   enum
   {
      MsgBackToShell = IDGUI_MAIN_MENU,                   // EXIT: back to the main menu
      MsgStart = TagStartButton,
      MsgMissionSelected = TagMissionList         // a row of the list was chosen
   };

   Canvas *m_canvas;
   Vector<TrainingMission *> m_missions;   // the list's missions, in row order

   TrainingDelegate();
   DECLARE_PERSISTENT( TrainingDelegate );
   bool onAdd();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );

   void updateStartButtonEnabled();
   void updateMissionPreviewBitmap();
   void startSelectedMission();
   void fillMissionList();
};


} // namespace SimGui

#endif
