#ifndef _SS_SAVELOAD_DELEGATE_H_
#define _SS_SAVELOAD_DELEGATE_H_

// SimGui::SaveLoadDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssCampaignSquadState.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of SaveLoad.gui, the save and load screen of the single-player campaign: one list of savedGames\* files, a name edit
// for saving, and a preview of the pilot, squad and campaign the selected file holds.
// (Responder), base Delegate, persistent tag 'DGsl'.  The constructor is out of line; the destructor
// is the compiler's.
//
// The screen has two modes, set from $Gui::LoadGame when it is entered: SAVE (0) shows the name edit, LOAD (1) shows the list with the
// LOAD and delete buttons.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    preRender            refreshDepotPreview
//    onDialogPop          handleSaveLoadConfirmDelete
//    onNewContentControl  initSaveLoadScreen
//    onMessage            handleSaveLoadScreenMessage (Responder thunk)
class SaveLoadDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Screen modes.
   enum
   {
      ModeSave = 0,
      ModeLoad = 1
   };

   // Control tags and messages of SaveLoad.gui.
   enum
   {
      TagSavePanel = IDSLG_PNL_SAVE,                     // shown in SAVE mode, takes the focus
      TagLoadPanel = IDSLG_PNL_LOAD,                     // shown in LOAD mode
      TagFileList = IDSLG_LST_FILES,                      // GuiTextList of the files in the savedGames directory
      TagFileNameEdit = IDSLG_EDT_FILENAME,                  // GuiTextEdit, the name a game is saved under
      TagPilotFace = IDSLG_BMP_HEAD,                     // BitmapCtrl: the head of the saved player
      TagPilotName = IDSLG_TXT_NAME,                     // SimpleText
      TagSquadName = IDSLG_TXT_SQUAD,                     // SimpleText
      TagCampaignName = IDSLG_TXT_MISSION,                  // SimpleText: the last of the roster's string entries
      TagLoadButton = IDSLG_BTN_LOAD,                    // GuiButton
      TagSaveButton = IDSLG_BTN_SAVE,
      TagDeleteButton = IDSLG_BTN_DELETE,                  // GuiButton
      TagBackButton = IDSLG_BTN_CANCEL,
      TagTitle = IDSLG_TXT_BANNER,                         // SimpleText: the screen's title
      MsgFileSelected = TagFileList,
      MsgFileNameEntered = TagFileNameEdit,
      MsgLoad = TagLoadButton,
      MsgSave = TagSaveButton,
      MsgDelete = TagDeleteButton,
      MsgBack = TagBackButton,
      MsgLeaveSave = IDGUI_SP_MAIN,                     // the canvas leaves the screen, SAVE mode
      MsgLeaveLoad = IDGUI_MAIN_MENU,                     // the same, LOAD mode
      MsgShowError = IDDLG_ERROR,                     // the canvas shows the error dialog
      MsgOpenConfirm = IDDLG_CONFIRM,                   // the canvas shows the confirm dialog
      MsgConfirmYes = IDDLG_OK,                    // the dialog was answered YES
      StringSaveTitle = IDSTR_SAVE_CAMPAIGN_SCREEN,
      StringLoadTitle = IDSTR_LOAD_CAMPAIGN_SCREEN,
      StringLoadFailed = IDSTR_GAME_LOAD_FAILURE,                 // $Dlg::Error
      StringDeleteConfirm = IDSTR_GAME_CONFIRM_DELETE,              // $Dlg::Confirm
      StringOverwriteConfirm = IDSTR_GAME_COMFIRM_SAVE,           // $Dlg::Confirm
      StringNameMissing = IDSTR_GAME_SAVE_EMPTY                 // $Dlg::Error
   };

   enum
   {
      FILE_NAME_SIZE = 0x34
   };

   Canvas *m_canvas;
   Int32 m_mode;                                  // ModeSave or ModeLoad
   char m_fileName[ FILE_NAME_SIZE ];             // the text of the name edit

   SaveLoadDelegate();
   DECLARE_PERSISTENT( SaveLoadDelegate );
   bool onAdd();
   void preRender();
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );

private:
   void setSaveLoadScreenMode( Int32 mode );
   void populateSavedGamesList();
   const char *getSaveLoadFileNameFromField();
   void createSaveCampaignControls( SSCampaignRoster *roster );
   void commitSaveGameFromField();
   void populateSaveLoadCampaigns();
   void confirmDeleteSavedGame();
   void loadSelectedSavedGame();
   void requestSavedGameDeleteConfirm();
   void returnToShellOrPlayCinematic( bool toMenu );
   void announceSaveOrLoadPrompt();
};


} // namespace SimGui

#endif
