#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "recPlayerDelegate.h"
#include "ssShellControls.h"
#include "dustManager.h"
#include "console.h"
#include <ssHudManager.h>

#define RECPLAYER_CANVAS_NAME "simCanvas"
#define RECPLAYER_MODULE_NAME "multiplayer"
#define RECPLAYER_MODULE_PATH_SIZE 0x200
#define RECPLAYER_MODULE_LENGTH 11                 // strlen of the module name
#define RECPLAYER_CAMPAIGN_DIRS_LIMIT 500
#define RECPLAYER_IMM_VARIABLE "$Gui::PlayRecImm"
#define RECPLAYER_TIMEOUT_VARIABLE "$pref::NextRecordingTimeOut"
#define RECPLAYER_TIMEOUT_DEFAULT 15.0f
#define RECPLAYER_IMM_BACKDATE 14.0f               // a screen entered to play at once starts the clock this far back
#define RECPLAYER_MAIN_TAB_VARIABLE "$Gui::MainMenuTab"
#define RECPLAYER_LOADING_VARIABLE "$Gui::RecLoading"
#define RECPLAYER_RECORDER_MAIN_VARIABLE "Gui::RecorderMain"
#define RECPLAYER_LAST_PLAYED_VARIABLE "Gui::LastMoviePlayed"
#define RECPLAYER_CONFIRM_VARIABLE "$Dlg::Confirm"
#define RECPLAYER_ERROR_VARIABLE "$Dlg::Error"
#define RECPLAYER_DELETE_CONFIRMED_VARIABLE "$RecPlayer::DeleteConfirmed"
#define RECPLAYER_FILE_TO_DELETE_VARIABLE "$RecPlayer::FileToDelete"
#define RECPLAYER_CURSOR_ON_SCRIPT "clientCursorOn();"
#define RECPLAYER_PLAY_SCRIPT "playDemo(\"recordings\\\\%s.rec\");"
#define RECPLAYER_FILE_FORMAT "recordings\\%s.rec"
#define RECPLAYER_SEARCH_PATTERN "recordings/*.rec"
#define RECPLAYER_EXTENSION ".rec"
#define RECPLAYER_EXTENSION_LENGTH 4
#define RECPLAYER_NAME_SIZE 0x100

#include <ssCpuPreferences.h>
extern void buildCampaignDirList( char *dest, int limit );
extern void startShellMusic();
extern DustManager *resolveEffectSubsystem( SimManager *manager );

namespace SimGui
{

//@WRITTEN 0x00541254 SimGui::RecPlayerDelegate::RecPlayerDelegate
RecPlayerDelegate::RecPlayerDelegate()
   : m_canvas( 0 )
{
}

// Entering the screen: the resource search path is set for the multiplayer module, the list is filled, and PLAY and delete start greyed
// out when nothing is selected.  Which of the two leave buttons shows depends on where the screen was entered from.
//@WRITTEN 0x0054128c SimGui::RecPlayerDelegate::onNewContentControl
void RecPlayerDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   startShellMusic();
   if( newGui->getTag() == MsgScreen )
   {
      char modulePath[ RECPLAYER_MODULE_PATH_SIZE ] = RECPLAYER_MODULE_NAME;
      buildCampaignDirList( modulePath + RECPLAYER_MODULE_LENGTH, RECPLAYER_CAMPAIGN_DIRS_LIMIT );
      loadModule( modulePath );
      Console->setIntVariable( RECPLAYER_MAIN_TAB_VARIABLE, DefaultMainMenuTab );
      Console->evaluate( RECPLAYER_CURSOR_ON_SCRIPT, true, 0, 0 );
      Control *leave = newGui->findControlWithTag( TagLeaveButton );
      Control *exit = newGui->findControlWithTag( TagExitButton );
      if( leave && exit )
      {
         if( Console->getBoolVariable( RECPLAYER_RECORDER_MAIN_VARIABLE, false ) )
         {
            leave->setVisible( true );
            exit->setVisible( false );
         }
         else
         {
            leave->setVisible( false );
            exit->setVisible( true );
         }
      }
      populateRecordingList();
      GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagRecordingList ) );
      if( list->getSelectedIndex() == -1 )
      {
         ActiveCtrl *button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagPlayButton ) );
         button->active = false;
         button->setUpdate();
         button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagDeleteButton ) );
         button->active = false;
         button->setUpdate();
      }
      SimGui::HudManager::setViewportFlags( true, false );
      DustManager *effects = resolveEffectSubsystem( manager );
      if( effects )
         effects->releaseAllPooledEffects();
   }
}

//@WRITTEN 0x005413ec SimGui::RecPlayerDelegate::onAdd
bool RecPlayerDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( RECPLAYER_CANVAS_NAME ) );
   m_canvas->setPlaybackInputOff( false );
   m_idleStamp = manager->getCurrentTime();
   if( Console->getBoolVariable( RECPLAYER_IMM_VARIABLE, false ) )
   {
      m_idleStamp -= RECPLAYER_IMM_BACKDATE;
      Console->setBoolVariable( RECPLAYER_IMM_VARIABLE, false );
   }
   m_cursor = m_canvas->getCursorPos();
   m_nextTimeOut = Console->getFloatVariable( RECPLAYER_TIMEOUT_VARIABLE, RECPLAYER_TIMEOUT_DEFAULT );
   return true;
}

// Every message restarts the idle clock.  Leave resets the main menu's tab and loading flag; PLAY starts the selected recording; delete
// asks first, naming the file in $Dlg::Confirm and keeping its path for the answer.
//@WRITTEN 0x005414c4 SimGui::RecPlayerDelegate::onMessage
DWORD RecPlayerDelegate::onMessage( SimObject *sender, DWORD msg )
{
   m_idleStamp = manager->getCurrentTime();
   switch( msg )
   {
      case MsgPlay:
         playSelectedRecording();
         break;
      case MsgDelete:
      {
         GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagRecordingList ) );
         if( list->getSelectedText() )
         {
            const char *prompt = SimTagDictionary::getString( StringDeletePrompt );
            char text[ RECPLAYER_NAME_SIZE ];
            sprintf( text, prompt, list->getSelectedText() );
            Console->setVariable( RECPLAYER_CONFIRM_VARIABLE, text );
            sprintf( text, RECPLAYER_FILE_FORMAT, list->getSelectedText() );
            Console->setVariable( RECPLAYER_FILE_TO_DELETE_VARIABLE, text );
            Console->setBoolVariable( RECPLAYER_DELETE_CONFIRMED_VARIABLE, false );
            m_canvas->onMessage( this, MsgOpenConfirm );
         }
         break;
      }
      case MsgLeave:
         Console->getIntVariable( RECPLAYER_MAIN_TAB_VARIABLE, DefaultMainMenuTab );
         Console->setBoolVariable( RECPLAYER_LOADING_VARIABLE, false );
         SimGui::HudManager::setViewportFlags( false, false );
         break;
   }
   return Parent::onMessage( sender, msg );
}

// A confirmed delete deletes the file here, once per frame; the screen keeps the idle clock while it is up.
//@WRITTEN 0x00541600 SimGui::RecPlayerDelegate::preRender
void RecPlayerDelegate::preRender()
{
   if( Console->getBoolVariable( RECPLAYER_DELETE_CONFIRMED_VARIABLE, false ) )
   {
      Console->setBoolVariable( RECPLAYER_DELETE_CONFIRMED_VARIABLE, false );
      GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagRecordingList ) );
      const char *file = Console->getVariable( RECPLAYER_FILE_TO_DELETE_VARIABLE );
      if( file && *file )
      {
         if( DeleteFile( file ) )
         {
            Int32 selection = list->getSelectedIndex();
            list->removeSelectedListRow();
            list->setSelectedIndex( selection >= list->getNumEntries() ? selection - 1 : selection );
            if( list->getSelectedIndex() == -1 )
            {
               ActiveCtrl *button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagPlayButton ) );
               button->active = false;
               button->setUpdate();
               button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagDeleteButton ) );
               button->active = false;
               button->setUpdate();
            }
         }
         else
         {
            LPVOID message;
            FormatMessage( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM, 0, GetLastError(), 0x400, (LPTSTR)&message, 0, 0 );
            Console->setVariable( RECPLAYER_ERROR_VARIABLE, (const char *)message );
            LocalFree( message );
            m_canvas->onMessage( this, MsgShowError );
         }
         Console->setVariable( RECPLAYER_FILE_TO_DELETE_VARIABLE, "" );
      }
   }
   Control *content = m_canvas->getContentControl();
   if( !content || content->getTag() == MsgScreen )
   {
      if( m_cursor != m_canvas->getCursorPos() )
      {
         m_idleStamp = manager->getCurrentTime();
         m_cursor = m_canvas->getCursorPos();
      }
      SimTime elapsed = manager->getCurrentTime();
      elapsed -= m_idleStamp;
      if( elapsed > m_nextTimeOut )
         playSelectedRecording();
   }
}

// The destructor is the compiler's own, emitted in ssDelegateRegistrations.cpp.

// Cuts a trailing ".rec" off the name.
//@WRITTEN 0x00541828 SimGui::RecPlayerDelegate::stripRecordingExtension
void RecPlayerDelegate::stripRecordingExtension( char *name )
{
   Int32 length = strlen( name );
   if( length >= RECPLAYER_EXTENSION_LENGTH )
   {
      if( !stricmp( length - RECPLAYER_EXTENSION_LENGTH + name, RECPLAYER_EXTENSION ) )
         name[ length - RECPLAYER_EXTENSION_LENGTH ] = 0;
   }
}

// Starts the selected recording and restarts the idle clock.
//@WRITTEN 0x00541858 SimGui::RecPlayerDelegate::playSelectedRecording
void RecPlayerDelegate::playSelectedRecording()
{
   Console->setBoolVariable( RECPLAYER_LOADING_VARIABLE, true );
   m_idleStamp = manager->getCurrentTime();
   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagRecordingList ) );
   const char *name = list->getSelectedText();
   if( name )
   {
      Console->setVariable( RECPLAYER_LAST_PLAYED_VARIABLE, name );
      Console->evaluatef( RECPLAYER_PLAY_SCRIPT, name );
   }
}

// Fills the list with the names of recordings/*.rec, without the extension, and selects the one after the last one played.
// (The search handle is never closed, as in the original.)
//@WRITTEN 0x005418e0 SimGui::RecPlayerDelegate::populateRecordingList
void RecPlayerDelegate::populateRecordingList()
{
   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagRecordingList ) );
   WIN32_FIND_DATA found;
   char name[ RECPLAYER_NAME_SIZE ];
   HANDLE search = FindFirstFile( RECPLAYER_SEARCH_PATTERN, &found );
   if( search != INVALID_HANDLE_VALUE )
   {
      do
      {
         strcpy( name, found.cFileName );
         stripRecordingExtension( name );
         list->addEntryBack( name );
      }
      while( FindNextFile( search, &found ) );
   }
   const char *lastPlayed = Console->getVariable( RECPLAYER_LAST_PLAYED_VARIABLE );
   Int32 selection = 0;
   if( lastPlayed && *lastPlayed )
   {
      selection = list->findEntry( lastPlayed );
      selection++;
      if( selection >= list->getNumEntries() )
         selection = 0;
   }
   if( selection < 0 )
      selection = 0;
   list->setSelectedIndex( selection );
}

// The delete confirm dialog closed: YES lets preRender delete the file, anything else forgets it.
//@WRITTEN 0x005419d4 SimGui::RecPlayerDelegate::onDialogPop
Int32 RecPlayerDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   switch( dialogGui->getTag() )
   {
      case MsgOpenConfirm:
         if( message == MsgConfirmYes )
            Console->setBoolVariable( RECPLAYER_DELETE_CONFIRMED_VARIABLE, true );
         else
         {
            Console->setBoolVariable( RECPLAYER_DELETE_CONFIRMED_VARIABLE, false );
            Console->setVariable( RECPLAYER_FILE_TO_DELETE_VARIABLE, "" );
         }
   }
   return 0;
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

