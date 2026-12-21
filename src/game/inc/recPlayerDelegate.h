#ifndef _SS_RECPLAYER_DELEGATE_H_
#define _SS_RECPLAYER_DELEGATE_H_

// SimGui::RecPlayerDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of RecPlayer.gui, the recorded-game player: a list of the recordings\*.rec files with PLAY and delete, which also starts the
// next recording itself when the cursor has been still long enough.  sizeof 0x6c,
// base Delegate, persistent tag 'DGrp'.  The constructor is out of line; the destructor is the
// compiler's.  MainMenuDelegate (dlgMainMenu.cpp) starts this screen from its idle timer: startImmediateRecordingPlayback sets $Gui::PlayRecImm and onAdd backdates the clock by 14 s.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    preRender            refreshDepotPreview
//    onDialogPop          handleDeleteRecordingConfirm
//    onNewContentControl  handleRecorderMenuAction
//    onMessage            handleMainMenuTabAction
class RecPlayerDelegate : public Delegate
{
   typedef Delegate Parent;

   void playSelectedRecording();
   void populateRecordingList();
   void stripRecordingExtension( char *name );

public:
   // Control tags and messages of RecPlayer.gui.
   enum
   {
      TagRecordingList = IDLBX_DEMO_LIST,                 // GuiTextList of the recordings
      TagLeaveButton = IDSTR_CANCEL,                   // shown when the screen was reached from the multiplayer menus
      TagExitButton = IDSTR_EXIT,                    // shown when it was reached from the recorder's own menu
      TagPlayButton = IDSTR_PLAY,
      TagDeleteButton = IDSTR_DELETE,
      MsgPlay = TagPlayButton,
      MsgDelete = TagDeleteButton,
      MsgLeave = IDGUI_MAIN_MENU,                         // the screen is left
      MsgScreen = IDGUI_REC_PLAYER,                        // the tag of the screen's content control
      MsgShowError = IDDLG_ERROR,                     // the canvas shows the error dialog
      MsgOpenConfirm = IDDLG_CONFIRM,                   // the canvas shows the confirm dialog
      MsgConfirmYes = IDDLG_OK,                    // the dialog was answered YES
      StringDeletePrompt = IDSTR_ADN_VERIFY_DELETE,               // "delete %s?"
      DefaultMainMenuTab = IDMMT_MAIN
   };

   Canvas *m_canvas;
   SimTime m_idleStamp;                           // when the cursor last moved (or the last action)
   Point2I m_cursor;                              // where it was then
   float m_nextTimeOut;                           // $pref::NextRecordingTimeOut, the idle time before the next recording plays

   RecPlayerDelegate();
   DECLARE_PERSISTENT( RecPlayerDelegate );
   bool onAdd();
   void preRender();
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
