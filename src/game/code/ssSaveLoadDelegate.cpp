#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "saveLoadDelegate.h"
#include "simGuiBitmapCtrl.h"
#include "guiTextEdit.h"
#include "guiButton.h"
#include "ssShellControls.h"
#include <grdFile.h>

#define SAVELOAD_CANVAS_NAME "simCanvas"
#define SAVELOAD_LOAD_GAME_VARIABLE "$Gui::LoadGame"
#define SAVELOAD_NO_AUTO_CREATE_VARIABLE "$Gui::NoAutoCreate"
#define SAVELOAD_CONFIRM_DELETE_VARIABLE "$Gui::SaveLoadConfirmDelete"
#define SAVELOAD_DELAYED_SAVE_VARIABLE "$Gui::SaveLoadDelayedSave"
#define SAVELOAD_CONFIRM_VARIABLE "Dlg::Confirm"
#define SAVELOAD_ERROR_VARIABLE "Dlg::Error"
#define SAVELOAD_SEARCH_PATTERN "savedGames\\*"
#define SAVELOAD_FILE_FORMAT "savedGames\\%s"
#define SAVELOAD_MENU_SCRIPT "guiLoad(\"SPMain.gui\");"
#define SAVELOAD_PATH_SIZE 0x40

// Defined in simGuiPersTags.cpp.
extern bool validateShellFileName( const char *name, SimGui::Canvas *canvas );
// Defined in ssCampaignScreen.cpp.
namespace SimGui { extern void playPreDebriefCinematic( SimManager *manager, SimGui::Canvas *canvas ); }

namespace SimGui
{

//@WRITTEN 0x0054418c SimGui::SaveLoadDelegate::SaveLoadDelegate
SaveLoadDelegate::SaveLoadDelegate()
   : m_canvas( 0 )
{
}

//@WRITTEN 0x005441c4 SimGui::SaveLoadDelegate::onNewContentControl
void SaveLoadDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   if( Console->getBoolVariable( SAVELOAD_LOAD_GAME_VARIABLE, false ) )
      setSaveLoadScreenMode( ModeLoad );
   else
      setSaveLoadScreenMode( ModeSave );
   createSaveCampaignControls( 0 );
   populateSavedGamesList();
   m_canvas->rebuildTabList();
   Control *content = m_canvas->getContentControl();
   if( m_mode == ModeSave && gCampaignRoster.saveGameLoaded )
   {
      createSaveCampaignControls( &gCampaignRoster );
      m_canvas->makeFirstResponder( content->findControlWithTag( TagFileNameEdit ) );
   }
   if( m_mode == ModeLoad )
   {
      GuiTextList *list = dynamic_cast<GuiTextList *>( content->findControlWithTag( TagFileList ) );
      if( list->getNumEntries() )
      {
         list->setSelectedIndex( 0 );
         populateSaveLoadCampaigns();
      }
   }
}

//@WRITTEN 0x005442a0 SimGui::SaveLoadDelegate::onAdd
bool SaveLoadDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( SAVELOAD_CANVAS_NAME ) );
   return true;
}

// The destructor is the compiler's own, emitted in ssDelegateRegistrations.cpp.

// Shows the name edit (SAVE) or the list with its buttons (LOAD), and titles the screen.
//@WRITTEN 0x005442dc SimGui::SaveLoadDelegate::setSaveLoadScreenMode
void SaveLoadDelegate::setSaveLoadScreenMode( Int32 mode )
{
   m_mode = mode;
   Control *content = m_canvas->getContentControl();
   switch( mode )
   {
      case ModeSave:
      {
         Control *panel = content->findControlWithTag( TagSavePanel );
         panel->becomeFirstResponder();
         panel->setVisible( true );
         panel = content->findControlWithTag( TagLoadPanel );
         panel->setVisible( false );
         SimpleText *title = static_cast<SimpleText *>( content->findControlWithTag( TagTitle ) );
         title->setText( SimTagDictionary::getString( manager, StringSaveTitle ) );
         break;
      }
      case ModeLoad:
      {
         Control *panel = content->findControlWithTag( TagSavePanel );
         panel->setVisible( false );
         panel = content->findControlWithTag( TagLoadPanel );
         panel->becomeFirstResponder();
         panel->setVisible( true );
         SimpleText *title = static_cast<SimpleText *>( content->findControlWithTag( TagTitle ) );
         title->setText( SimTagDictionary::getString( manager, StringLoadTitle ) );
         break;
      }
   }
}

// Fills the list with the files of savedGames\ (not the "." entries) and previews the selection.
// (The search handle is never closed, as in the original.)
//@WRITTEN 0x005443cc SimGui::SaveLoadDelegate::populateSavedGamesList
void SaveLoadDelegate::populateSavedGamesList()
{
   WIN32_FIND_DATA found;
   if( !Console->getBoolVariable( SAVELOAD_NO_AUTO_CREATE_VARIABLE, false ) )
   {
      Control *content = m_canvas->getContentControl();
      GuiTextList *list = dynamic_cast<GuiTextList *>( content->findControlWithTag( TagFileList ) );
      list->clearEntries();
      HANDLE search = FindFirstFile( SAVELOAD_SEARCH_PATTERN, &found );
      if( search != INVALID_HANDLE_VALUE )
      {
         do
         {
            if( found.cFileName[ 0 ] != '.' )
               list->addEntryBack( found.cFileName );
         }
         while( FindNextFile( search, &found ) );
      }
      populateSaveLoadCampaigns();
   }
}

// The file the screen works on: the text of the name edit in SAVE mode (null when empty), the selected row in LOAD mode.
//@WRITTEN 0x00544470 SimGui::SaveLoadDelegate::getSaveLoadFileNameFromField
const char *SaveLoadDelegate::getSaveLoadFileNameFromField()
{
   Control *content = m_canvas->getContentControl();
   if( m_mode == ModeSave )
   {
      GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( content->findControlWithTag( TagFileNameEdit ) );
      edit->getText( m_fileName );
      if( !m_fileName[ 0 ] )
         return 0;
      return m_fileName;
   }
   if( m_mode == ModeLoad )
   {
      GuiTextList *list = dynamic_cast<GuiTextList *>( content->findControlWithTag( TagFileList ) );
      return list->getSelectedText();
   }
   return 0;
}

// Shows the pilot's face, the pilot's name, the squad's name and the campaign of a loaded roster, or blanks them.
//@WRITTEN 0x00544510 SimGui::SaveLoadDelegate::createSaveCampaignControls
void SaveLoadDelegate::createSaveCampaignControls( SSCampaignRoster *roster )
{
   if( !Console->getBoolVariable( SAVELOAD_NO_AUTO_CREATE_VARIABLE, false ) )
   {
      Control *content = m_canvas->getContentControl();
      BitmapCtrl *face = dynamic_cast<BitmapCtrl *>( content->findControlWithTag( TagPilotFace ) );
      SimpleText *pilotName = dynamic_cast<SimpleText *>( content->findControlWithTag( TagPilotName ) );
      SimpleText *squadName = dynamic_cast<SimpleText *>( content->findControlWithTag( TagSquadName ) );
      SimpleText *campaignName = dynamic_cast<SimpleText *>( content->findControlWithTag( TagCampaignName ) );
      if( roster )
      {
         face->setBitmap( roster->player.headMedia );
         pilotName->setText( roster->player.name );
         squadName->setText( roster->squadName );
         campaignName->setText( roster->stringEntries.size() ? roster->stringEntries.last() : 0 );
      }
      else
      {
         face->setBitmap( 0 );
         pilotName->setText( "" );
         squadName->setText( "" );
         campaignName->setText( "" );
      }
   }
}

// Saves the campaign under the name in the edit, when it is a valid file name.
//@WRITTEN 0x005446a0 SimGui::SaveLoadDelegate::commitSaveGameFromField
void SaveLoadDelegate::commitSaveGameFromField()
{
   const char *name = getSaveLoadFileNameFromField();
   if( validateShellFileName( name, m_canvas ) )
   {
      if( gCampaignRoster.saveGame( name ) )
      {
         populateSavedGamesList();
         returnToShellOrPlayCinematic( true );
      }
      else
         m_canvas->onMessage( 0, MsgShowError );
   }
}

// SAVE mode: the selected file's name goes into the edit.  LOAD mode: the selected file is loaded into a roster of its own and
// previewed, and LOAD and delete are enabled when that worked.
//@WRITTEN 0x005446f4 SimGui::SaveLoadDelegate::populateSaveLoadCampaigns
void SaveLoadDelegate::populateSaveLoadCampaigns()
{
   Control *content = m_canvas->getContentControl();
   GuiTextList *list = dynamic_cast<GuiTextList *>( content->findControlWithTag( TagFileList ) );
   if( m_mode == ModeSave )
   {
      GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( content->findControlWithTag( TagFileNameEdit ) );
      const char *selected = list->getSelectedText();
      if( selected )
      {
         edit->setText( selected );
         edit->setUpdate();
      }
      list->setSelectedIndex( -1 );
   }
   if( m_mode == ModeLoad )
   {
      GuiButton *loadButton = dynamic_cast<GuiButton *>( content->findControlWithTag( TagLoadButton ) );
      GuiButton *deleteButton = dynamic_cast<GuiButton *>( content->findControlWithTag( TagDeleteButton ) );
      const char *selected = list->getSelectedText();
      if( selected )
      {
         SSCampaignRoster preview;
         if( preview.loadSavedGame( selected ) )
         {
            createSaveCampaignControls( &preview );
            loadButton->active = true;
            deleteButton->active = true;
         }
         else
         {
            createSaveCampaignControls( 0 );
            loadButton->active = false;
            deleteButton->active = false;
         }
      }
      else
      {
         loadButton->active = false;
         deleteButton->active = false;
      }
      loadButton->setUpdate();
      deleteButton->setUpdate();
   }
}

// SAVE: a name that is already a file asks before it is overwritten, a new one is saved at once, no name is an error.
//
//@WRITTEN 0x005448f8 SimGui::SaveLoadDelegate::confirmDeleteSavedGame
void SaveLoadDelegate::confirmDeleteSavedGame()
{
   char path[ SAVELOAD_PATH_SIZE ];
   const char *name = getSaveLoadFileNameFromField();
   if( name )
   {
      sprintf( path, SAVELOAD_FILE_FORMAT, name );
      bool exists = GetFileAttributes( path ) != 0xffffffff;
      if( exists )
      {
         Console->setBoolVariable( SAVELOAD_CONFIRM_DELETE_VARIABLE, false );
         Console->setVariable( SAVELOAD_CONFIRM_VARIABLE, SimTagDictionary::getString( manager, StringOverwriteConfirm ) );
         m_canvas->onMessage( 0, MsgOpenConfirm );
      }
      else
         commitSaveGameFromField();
   }
   else
   {
      Console->setVariable( SAVELOAD_ERROR_VARIABLE, SimTagDictionary::getString( manager, StringNameMissing ) );
      m_canvas->onMessage( 0, MsgShowError );
   }
}

// LOAD: the selected file becomes the campaign, then the screen hands over to the campaign's cinematic.
//@WRITTEN 0x005449b0 SimGui::SaveLoadDelegate::loadSelectedSavedGame
void SaveLoadDelegate::loadSelectedSavedGame()
{
   const char *name = getSaveLoadFileNameFromField();
   if( name )
   {
      bool loaded = gCampaignRoster.loadSavedGame( name );
      if( loaded )
         loaded = gCampaignRoster.installLoadedCampaign();
      if( loaded )
         returnToShellOrPlayCinematic( false );
      else
      {
         Console->setVariable( SAVELOAD_ERROR_VARIABLE, SimTagDictionary::getString( manager, StringLoadFailed ) );
         m_canvas->onMessage( 0, MsgShowError );
      }
   }
}

// LOAD: Delete asks first, naming the file.
//@WRITTEN 0x00544a20 SimGui::SaveLoadDelegate::requestSavedGameDeleteConfirm
void SaveLoadDelegate::requestSavedGameDeleteConfirm()
{
   const char *name = getSaveLoadFileNameFromField();
   if( name )
   {
      Console->setBoolVariable( SAVELOAD_CONFIRM_DELETE_VARIABLE, true );
      Console->setVariable( SAVELOAD_CONFIRM_VARIABLE, SimTagDictionary::getString( manager, StringDeleteConfirm ) );
      m_canvas->onMessage( 0, MsgOpenConfirm );
   }
}

// A saved game goes back to the single-player menu; a loaded one starts the campaign's cinematic.
//@WRITTEN 0x00544a74 SimGui::SaveLoadDelegate::returnToShellOrPlayCinematic
void SaveLoadDelegate::returnToShellOrPlayCinematic( bool toMenu )
{
   if( toMenu )
      Console->evaluate( SAVELOAD_MENU_SCRIPT, true, 0, 0 );
   else
      playPreDebriefCinematic( manager, m_canvas );
}

// The back button leaves the screen with the message of the mode it was in.
//@WRITTEN 0x00544a9c SimGui::SaveLoadDelegate::announceSaveOrLoadPrompt
void SaveLoadDelegate::announceSaveOrLoadPrompt()
{
   DWORD msg = 0;
   if( m_mode == ModeSave )
      msg = MsgLeaveSave;
   else if( m_mode == ModeLoad )
      msg = MsgLeaveLoad;
   m_canvas->onMessage( 0, msg );
}

// The messages of the screen's controls; every one falls through to the base class.
//@WRITTEN 0x00544ac8 SimGui::SaveLoadDelegate::onMessage
DWORD SaveLoadDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgBack:
         announceSaveOrLoadPrompt();
         break;
      case MsgFileSelected:
         populateSaveLoadCampaigns();
         break;
      case MsgSave:
         if( m_mode == ModeSave )
            confirmDeleteSavedGame();
         break;
      case MsgLoad:
         if( m_mode == ModeLoad )
            loadSelectedSavedGame();
         break;
      case MsgDelete:
         if( m_mode == ModeLoad )
            requestSavedGameDeleteConfirm();
         break;
      case MsgFileNameEntered:
         if( m_mode == ModeSave )
            confirmDeleteSavedGame();
         break;
   }
   return Parent::onMessage( sender, msg );
}

// The confirm dialog closed: YES on a delete confirm deletes the file; YES on an overwrite confirm lets preRender save.
// (The flag the delete confirm sets is read back here.)
//@WRITTEN 0x00544b6c SimGui::SaveLoadDelegate::onDialogPop
Int32 SaveLoadDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   if( dialogGui->getTag() == MsgOpenConfirm && message == MsgConfirmYes )
   {
      bool deleting = Console->getBoolVariable( SAVELOAD_CONFIRM_DELETE_VARIABLE, false );
      bool saving = !deleting;
      if( deleting )
      {
         char path[ SAVELOAD_PATH_SIZE ];
         sprintf( path, SAVELOAD_FILE_FORMAT, getSaveLoadFileNameFromField() );
         DeleteFile( path );
         populateSavedGamesList();
      }
      if( saving )
         Console->setBoolVariable( SAVELOAD_DELAYED_SAVE_VARIABLE, true );
   }
   return 0;
}

// An overwrite the player confirmed is saved here, one frame after the dialog closed.
//@WRITTEN 0x00544bf0 SimGui::SaveLoadDelegate::preRender
void SaveLoadDelegate::preRender()
{
   if( Console->getBoolVariable( SAVELOAD_DELAYED_SAVE_VARIABLE, false ) )
   {
      Console->setBoolVariable( SAVELOAD_DELAYED_SAVE_VARIABLE, false );
      commitSaveGameFromField();
   }
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

