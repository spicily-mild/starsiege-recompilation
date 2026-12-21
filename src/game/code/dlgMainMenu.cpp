#include <grdFile.h>              // the pool opens .dtb .dtf (default-argument literals), then .sae
#include "simGame.h"
#include "simGuiConsolePlugin.h"
#include "ssCdRomInfo.h"
#include "gwMain.h"
#include "ssRedbookMode.h"
#include "mainMenuDelegate.h"
#include "ssShellControls.h"
#include <cdAudio.h>
#include <ssHudManager.h>

bool setRedbookMusicMode( SimGui::Delegate *in_owner, SSRedbookMode in_mode );
void startShellMusic();
CDAudio *getRedbookDevice();
void loadModule( const char *in_pName );
#if STARSIEGE_VERSION >= 1004
extern bool gDatScriptsLoading;   // ssDatPlugin.cpp
#endif

namespace SimGui
{

// The attract timer: onAdd arms it, preRender posts a SimTimeEvent to the delegate once the
// cursor has been still for $pref::RecPlayTimeOut seconds, processEvent starts RecPlayer.gui.
#define MAINMENU_CANVAS_NAME                  "simCanvas"
#define MAINMENU_PLAY_RECORDING_IMMEDIATELY   "$Gui::PlayRecImm"
#define MAINMENU_LOAD_PLAYER_PREF_SCRIPT      "loadPlayerPref();"
#define MAINMENU_RECORDINGS_PATTERN           "recordings/*.rec"
#define MAINMENU_RECPLAY_TIMEOUT_VARIABLE     "$pref::RecPlayTimeOut"
#define MAINMENU_RECPLAY_TIMEOUT_DEFAULT      287.0f
#define MAINMENU_CMDLINE_JOIN_VARIABLE        "$CmdLineJoin"
#define MAINMENU_MULTIPLAYER_MODULE           "multiplayer"
#define MAINMENU_CMDLINE_JOIN_SCRIPT          "joinServer($CmdLineJoinAddr, $CmdLineJoinPassword);"
#define MAINMENU_CURSOR_ON_SCRIPT             "clientCursorOn();"
#define MAINMENU_ATTRACT_POST_DELAY           0.01f
#define MAINMENU_IRC_CONNECT_MESSAGE_VARIABLE "$IRCMsg::ConnectMsg"

//----------------------------------------------------------------------------------------------
//@WRITTEN 0x0053ce6c MainMenuDelegate::onMessage
// onMessage -- the whole main-menu dispatcher.
// Arms that return the message skip the Responder; the rest reach
// Responder::onMessage( the responder, sender, msg ) = Parent::onMessage.
//
DWORD MainMenuDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_TUTORIAL:
         if( ::setRedbookMusicMode( this, SSRedbookMode( 1 ) ) )
            canvas->onMessage( NULL, IDGUI_TUTORIAL );             // no canvas test: onAdd stored it
         return msg;
      case IDGUI_TRAINING:
         if( !::setRedbookMusicMode( this, SSRedbookMode( 3 ) ) )
            return msg;
         break;
      case IDSTR_MAIN_MENU:
         selectMainMenuTab( IDMMT_MAIN );
         break;
      case IDSTR_MULTIPLAYER:
         if( ::setRedbookMusicMode( this, SSRedbookMode( 3 ) ) )
         {
            ::loadModule( MAINMENU_MULTIPLAYER_MODULE );
            selectMainMenuTab( IDMMT_MP );
         }
         return msg;
      case IDSTR_SINGLEPLAYER:
         if( ::setRedbookMusicMode( this, SSRedbookMode( 2 ) ) )
            selectMainMenuTab( IDMMT_SP );
#if STARSIEGE_VERSION >= 1004
         // 1.004 reloads the game data whenever single player is chosen
         gDatScriptsLoading = true;
         Console->evaluate( "exec(\"datLoad.cs\");", true, 0, 0 );
         gDatScriptsLoading = false;
#endif
         return msg;
      case IDSTR_LOAD_GAME:
         Console->setBoolVariable( "$Gui::LoadGame", true );
         canvas->onMessage( NULL, IDGUI_SAVELOAD );
         break;
      case IDCMD_QUIT:
      {
         // findObject("simCanvas") cast to the GW canvas: the current device,
         // the fullscreen device; fullscreen = cur && cur == fs.
         GWCanvas *gw = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
         if( gw )
         {
            Console->setBoolVariable( "$pref::GWC::SIM_IS_FULLSCREEN",
                                      gw->getCurrentDevice() ? gw->getCurrentDevice() == gw->getFullScreenDevice() : false );
            GFXDevice *fs = gw->getFullScreenDevice();
            if( fs )
               Console->setVariable( "$pref::GWC::SIM_FS_DEVICE", gw->getDeviceName( fs->getDeviceId() ) );
         }
         Console->evaluate( "saveDefaultPrefs();", false );
         break;
      }
      case IDSMK_DYNAMIX:
      {
         const char *url = Console->getVariable( "$Gui::WebSiteOnDynaMovClick" );
         if( url && *url )
            Console->evaluate( "HTMLOpenAndGoWin(simCanvas,$Gui::WebSiteOnDynaMovClick);", true );
         break;
      }
      default:
         break;
   }
   return Parent::onMessage( sender, msg );
}

static const DWORD ssMainMenuTabTags[3] =
   { IDMMT_MAIN, IDMMT_MP, IDMMT_SP };

// The CD-ROM state record (ssCdRomInfo.h).  Its first word is the disc the game wants (set by
// setRedbookMusicMode, cleared by selectMainMenuTab); SSCdRomInfo::read scans the drives, and
// GuiCanvas::onDeviceChange rescans on a media change.  The getCDRomDrive console command (server id 158)
// also reads it.  MissionLighting.cpp declares `DWORD g_dwCDDrive = 0;` -- but that translation unit does not build
// in this project and produces no object.

//---------------------------------------------------------------------------------------------
// selectMainMenuTab -- a MainMenuDelegate member taking the tab.
// For each of the three tab tags, the panel found under the content control with that tag is made visible when it is
// the selected tab (setVisible), and when it is visible $Gui::MainMenuTab is set to the tab.  Tab 0x22ab1 also clears
// the CD mode global.  The mouse is reset at the end.
//
// The pattern is show-one-hide-the-rest: each tab panel is made visible only when it is the
// selected tag, and the console variable is written from inside the visibility test, so only the
// surviving panel records itself.  The body checks neither the canvas, the content control
// nor Console for null.
//
//@WRITTEN 0x0053d0a8 SimGui::MainMenuDelegate::selectMainMenuTab
void SimGui::MainMenuDelegate::selectMainMenuTab(Int32 in_tab)
{
   SimGui::Control *content = canvas->getContentControl();

   for (int i = 0; i < 3; i++)
   {
      SimGui::Control *ctrl = content->findControlWithTag(ssMainMenuTabTags[i]);
      if (ctrl)
      {
         ctrl->setVisible(in_tab == (Int32)ssMainMenuTabTags[i]);

         if (ctrl->isVisible())
            Console->setIntVariable("$Gui::MainMenuTab", in_tab);
      }
   }

   if (in_tab == IDMMT_MAIN)
      g_ssCdRom.mode = 0;

   canvas->resetMouse();
}

//----------------------------------------------------------------------------------------------
// onAdd.  It makes three calls between the canvas
// lookup and the idle timer, in this order:
//     setBoolVariable("$Gui::PlayRecImm", false)
//     evaluate("loadPlayerPref();", false)        -> stdlib.cs exec("playerPrefs.cs")
//     populateFileList(this)                      -> exec keymaps\<cfg>, export prefs
// then the idle-timer fields are set.
// The recordings are counted, not listed: the search handle is never closed.
//
//@WRITTEN 0x0053d14c SimGui::MainMenuDelegate::onAdd
bool MainMenuDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   canvas = static_cast<Canvas *>( manager->findObject( MAINMENU_CANVAS_NAME ) );
   Console->setBoolVariable( MAINMENU_PLAY_RECORDING_IMMEDIATELY, false );
   Console->evaluate( MAINMENU_LOAD_PLAYER_PREF_SCRIPT, false, 0, 0 );
   populateFileList();
   m_entered = true;
   m_idleStamp = manager->getCurrentTime();
   m_cursor = canvas->getCursorPos();
   m_recordingCount = 0;
   WIN32_FIND_DATA found;
   HANDLE search = FindFirstFile( MAINMENU_RECORDINGS_PATTERN, &found );
   if( search != INVALID_HANDLE_VALUE )
   {
      do
         m_recordingCount++;
      while( FindNextFile( search, &found ) );
   }
   m_recPlayTimeOut = Console->getFloatVariable( MAINMENU_RECPLAY_TIMEOUT_VARIABLE, MAINMENU_RECPLAY_TIMEOUT_DEFAULT );
   return true;
}

//----------------------------------------------------------------------------------------------
// preRender.  Three jobs, in order:
//     $CmdLineJoin (the command line named a server): load the multiplayer module, clear the flag, evaluate
//                 joinServer(...) and leave -- no idle timer on that frame;
//     the cursor is switched on again if something turned it off (Canvas::isCursorON);
//     the idle timer: with no recordings it is off; the idle stamp and cursor are re-taken whenever the app is
//                 inactive, the console is open or the cursor moved; once now - stamp > timeout a SimTimeEvent (type 0x400)
//                 is posted to this delegate 0.01 s ahead, and processEvent starts the recordings screen.
//
//@WRITTEN 0x0053d24c SimGui::MainMenuDelegate::preRender
void MainMenuDelegate::preRender()
{
   if( Console->getBoolVariable( MAINMENU_CMDLINE_JOIN_VARIABLE, false ) )
   {
      ::loadModule( MAINMENU_MULTIPLAYER_MODULE );
      Console->setBoolVariable( MAINMENU_CMDLINE_JOIN_VARIABLE, false );
      Console->evaluate( MAINMENU_CMDLINE_JOIN_SCRIPT, true, 0, 0 );
      return;
   }
   if( !canvas->isCursorON() )
      Console->evaluate( MAINMENU_CURSOR_ON_SCRIPT, true, 0, 0 );
   if( !m_recordingCount )
      return;
   if( !GWMain::foreground || SimGame::get()->getConsole()->active() || m_cursor != canvas->getCursorPos() )
   {
      m_idleStamp = manager->getCurrentTime();
      m_cursor = canvas->getCursorPos();
   }
   SimTime elapsed = manager->getCurrentTime();
   elapsed -= m_idleStamp;
   if( elapsed > m_recPlayTimeOut )
      SimTimeEvent::post( this, manager->getCurrentTime() + MAINMENU_ATTRACT_POST_DELAY );
}

//---------------------------------------------------------------------------------------------
// SimGui::MainMenuDelegate -- the owner of enterMainMenuScreen (class in inc/ssMainMenuDelegate.h).
//
// Identified from the vtable rather than from any call site: enterMainMenuScreen has no callers at
// all, because it is a virtual reached only through the per-screen entry slot.  SplashDelegate
// (applyDefaultPrefs), MainMenuDelegate (enterMainMenuScreen), DedicatedDelegate (the base no-op)
// and IntroDelegate (onNewContentControl) each fill it, so it is a per-screen entry hook
// that each shell screen overrides.
//
// That slot IS onNewContentControl, in simGuiDelegate.h's declaration order: preRender, onLoseDelegation,
// onGainDelegation,
// onRegainTopDelegation, onDialogPush, onDialogPop, onNewContentControl.  MainMenuDelegate
// replaces preRender and onNewContentControl.  So every
// MainMenu.gui load -- launch, and noCD3/noCD4's reload with $Gui::MainMenuTab set -- runs the
// body below.  Neither argument is read.
//
// CAMPAIGN's final active state: cleared, set by the first "campaign\\*"
// entry that is a directory not starting with '.', then cleared again when
// $me::enableMissionEditor is true.  Both installs' Scripts\autoexec.cs set that flag (the
// harness "enables the in-game console" line), which is why campaign is greyed with a
// populated Campaign\ directory.
// (The rule is inlined in onNewContentControl below.)

// enterMainMenuScreen.  The body
// tests nothing for null: not Console, not the canvas, not the content control, not
// the tag-dictionary strings handed to sprintf.
//@WRITTEN 0x0053d414 SimGui::MainMenuDelegate::onNewContentControl
void SimGui::MainMenuDelegate::onNewContentControl( SimGui::Control *, SimGui::Control * )
{
   m_entered = true;                                   // = 1

   startShellMusic();

   Console->setIntVariable( "$IRCMsg::ConnectMsg", 0 );

   // The default is the first tab's tag, which is also ssMainMenuTabTags[0] -- the two agreeing is
   // what identified that triple as the tab set.
   selectMainMenuTab( Console->getIntVariable( "$Gui::MainMenuTab", IDMMT_MAIN ) );

   Console->setVariable( "$Client::DropPoint", "" );
   Console->setVariable( "recorderFileName", "" );
   Console->setBoolVariable( "Gui::LoadingFromJoin", false );

   SimGui::HudManager::setViewportFlags( false, false );

   // Report the detected display defaults once, then clear the flag so it happens only on the
   // first entry.
   if( Console->getBoolVariable( "$Gui::DefaultPrefsInit", false ) )
   {
      Console->setBoolVariable( "$Gui::DefaultPrefsInit", false );

      Int32 speed  = Console->getIntVariable( "$Gui::DefaultPrefsSpeed", 0 );
      Int32 hz     = Console->getIntVariable( "$Gui::DefaultPrefsHz", 0 );
      bool  compat = Console->getBoolVariable( "$Gui::DefaultPrefsCompat", false );

      const char *which = SimTagDictionary::getString( getManager(), compat ? IDSTR_INTEL : IDSTR_NON_INTEL );

      char buf[512];
      sprintf( buf, SimTagDictionary::getString( getManager(), IDSTR_DEFUALT_PREFS_CREATED ), which, speed, hz );
      Console->setVariable( "Dlg::Status", buf );

      canvas->onMessage( this, IDDLG_STATUS );
   }

   // CD audio volume.  The preference stores an ATTENUATION: written as 1.0 - volume and applied as
   // setVolume(1.0 - pref).  Getting that inversion wrong makes the slider work backwards.
   {
      const char *vol = Console->getVariable( "$pref::CDAudioVolume" );
      CDAudio    *dev = getRedbookDevice();

      if( dev )
      {
         if( !vol || !vol[0] )
            Console->setFloatVariable( "$pref::CDAudioVolume", 1.0f - Redbook::getDesiredVolume() );

         dev->setVolume( 1.0f - Console->getFloatVariable( "$pref::CDAudioVolume", 0.5f ) );
      }
   }

   // Campaign is enabled only if at least one real subdirectory exists under campaign\.  This is
   // why the original greys it: there is no campaign directory in a fresh install.
   SimGui::ActiveCtrl *ctrl =
      static_cast<SimGui::ActiveCtrl *>( canvas->getContentControl()->findControlWithTag( IDSTR_CAMPAIGN ) );

   if( ctrl )
   {
      ctrl->active = false;                            // = 0

      WIN32_FIND_DATA wfd;
      HANDLE h = FindFirstFile( "campaign\\*", &wfd );
      if( h != INVALID_HANDLE_VALUE )
      {
         do
         {
            if( ( wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY )
                && wfd.cFileName[0] != '.' )
            {
               ctrl->active = true;
               break;
            }
         } while( FindNextFile( h, &wfd ) );

         FindClose( h );
      }

      // Inside the found-control arm (a missing control skips it):
      // the mission-editor flag greys campaign whatever the scan found.
      if( Console->getBoolVariable( "$me::enableMissionEditor", false ) )
         ctrl->active = false;
   }

   // With the same flag set, the multiplayer panel's first child
   // (the panel's objectList base, element 0) is cast to ActiveCtrl and greyed.  The
   // original code guards the panel and a non-empty list (the count) but stores
   // through the cast result unchecked.
   if( Console->getBoolVariable( "$me::enableMissionEditor", false ) )
   {
      SimGui::Control *panel = canvas->getContentControl()->findControlWithTag( IDMMT_MP );
      if( panel && panel->size() )
      {
         SimGui::ActiveCtrl *first = dynamic_cast<SimGui::ActiveCtrl *>( panel->front() );
         first->active = false;                        // = 0
      }
   }
}

// A KeyMaps\*.cs entry joins the list unless its first character is '_'
// -- which keeps _gameActions.cs, _defCamera.cs etc. out of it.  Inlined in
// populateFileList below.


//---------------------------------------------------------------------------------------------
// populateFileList.
// It makes a new TextList subclass, adds it to the manager, and adds every KeyMaps\*.cs file name not
// starting with '_' (FindFirstFile).
// The configuration is $client::InputConfig, or the IDADN_DEFAULT_KEY_MAP tag string when empty; its row
// becomes the selection (0 when not found).
// If the selected text is non-empty, exec("keymaps\\<it>") runs, $client::InputConfig is set, the client
// prefs are exported to playerPrefs.cs,
// and the list is marked for delete.  Otherwise a message box (tags 0x2003d, 0x1fbde) is shown and the program exits.
// Tag 0x2dc6c1 = 3000001 = IDADN_DEFAULT_KEY_MAP "Keyboard_Mouse.cs" (addendum.strings.cs:77).
// The list is a SimGui::GuiComboTextList (sizeof 0x304, whose other
// user is GuiComboPopUp::onAdd) and the selected row's text comes from GuiTextList::getSelectedText.
// The body reads the manager out of the owner at each use and keeps the list's text
// pointer across the evaluate: markForDelete only queues the list, so the text stays valid.
//@WRITTEN 0x0053d6bc SimGui::MainMenuDelegate::populateFileList
void SimGui::MainMenuDelegate::populateFileList()
{
   SimGui::GuiComboTextList *list = new SimGui::GuiComboTextList;
   manager->addObject( list );

   WIN32_FIND_DATA wfd;
   HANDLE h = FindFirstFile( "KeyMaps\\*.cs", &wfd );
   if( h != INVALID_HANDLE_VALUE )
   {
      do
      {
         if( wfd.cFileName[0] != '_' )
            list->addEntryBack( wfd.cFileName );
      } while( FindNextFile( h, &wfd ) );
      FindClose( h );
   }

   const char *text = Console->getVariable( "$client::InputConfig" );
   Int32 i = list->findEntry( ( text && *text ) ? text : SimTagDictionary::getString( IDADN_DEFAULT_KEY_MAP ) );
   if( i < 0 )
      i = 0;
   list->setSelectedIndex( i );

   text = list->getSelectedText();
   if( text && *text )
   {
      Console->evaluatef( "exec(\"keymaps\\\\%s\");", text );
      Console->setVariable( "$client::InputConfig", text );
   }
   else
   {
      SimCanvas *simCanvas = dynamic_cast<SimCanvas *>( manager->findObject( "simCanvas" ) );
      MessageBoxA( simCanvas->getHandle(),
                   SimTagDictionary::getString( manager, IDSTR_NO_CFG_FILES_IN_KEYMAPS ),
                   SimTagDictionary::getString( manager, IDSTR_ERROR ), 0x10010 );
      exit( 1 );
   }

   Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false );
   manager->deleteObject( list );
}

//----------------------------------------------------------------------------------------------
// publishIrcConnectMessage.  A message event (type 0x401) carries the IRC connect result in its
// message word; it is handed to the script side in $IRCMsg::ConnectMsg.  Returns true.
//
//@WRITTEN 0x0053d84c SimGui::MainMenuDelegate::publishIrcConnectMessage
bool MainMenuDelegate::publishIrcConnectMessage( const SimMessageEvent *event )
{
   Console->setIntVariable( MAINMENU_IRC_CONNECT_MESSAGE_VARIABLE, event->message );
   return true;
}

//----------------------------------------------------------------------------------------------
// startImmediateRecordingPlayback.  The idle timer's event: clear the disc prompt latch,
// set $Gui::PlayRecImm so RecPlayerDelegate::onAdd backdates its clock by 14 s, and push RecPlayer.gui
// through Canvas::onMessage.  Returns true.
//
//@WRITTEN 0x0053d864 SimGui::MainMenuDelegate::startImmediateRecordingPlayback
bool MainMenuDelegate::startImmediateRecordingPlayback()
{
   g_ssCdRom.promptLatched = false;
   Console->setBoolVariable( MAINMENU_PLAY_RECORDING_IMMEDIATELY, true );
   canvas->onMessage( NULL, IDGUI_REC_PLAYER );
   return true;
}

//----------------------------------------------------------------------------------------------
// processEvent.  The time event posted by preRender starts the recordings screen; a
// message event publishes the IRC connect result; everything else goes to the base class.
//
//@WRITTEN 0x0053d898 SimGui::MainMenuDelegate::processEvent
bool MainMenuDelegate::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         return publishIrcConnectMessage( static_cast<const SimMessageEvent *>( event ) );
      case SimTimeEventType:
         return startImmediateRecordingPlayback();
      default:
         return Parent::processEvent( event );
   }
}


// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

};
//---------------------------------------------------------------------------------------------
// The main-menu delegate's callees: the CD music-mode gate its
// onMessage calls, and the key-map list its onAdd builds.
//---------------------------------------------------------------------------------------------

// The mode mask setRedbookMusicMode tests.  SSCdRomInfo::read (main.cpp) zeroes
// it and sets bits only for a DRIVE_CDROM carrying the right label.
// The prompt latch: set here, cleared in onDeviceChange, onAction and
// startImmediateRecordingPlayback.
// They are g_ssCdRom.foundMask and g_ssCdRom.promptLatched (ssCdRomInfo.h).
//

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0053d8b8 setRedbookMusicMode
// setRedbookMusicMode -- takes the mode; returns a bool.
// The mode is stored first, before the test.  If it intersects the found-drive mask, return 1.  If the
// prompt latch is set, return 0.
// Otherwise set the latch, close the Redbook device if there is one, and tell the canvas to show the prompt
// for the stored mode; return 0.
// The stored word is g_ssCdRom.mode (the CD-ROM state record, ssCdRomInfo.h); this store is the
// mode, so the "drive number" reading of that word is at best partial (recorded, not renamed).
// It calls Canvas::onMessage: tags 0x1add6..8 fall in its dialog range.
bool setRedbookMusicMode( SimGui::Delegate *in_owner, SSRedbookMode in_mode )
{
   g_ssCdRom.mode = in_mode.mode;
   if( in_mode.mode & g_ssCdRom.foundMask )
      return true;
   if( g_ssCdRom.promptLatched )
      return false;
   g_ssCdRom.promptLatched = true;
   CDAudio *dev = getRedbookDevice();
   if( dev )
      dev->close();
   switch( g_ssCdRom.mode )                         // original: no canvas test
   {
      case CdDiscFirst:
         static_cast<SimGui::MainMenuDelegate *>( in_owner )->getCanvas()->onMessage( NULL, IDDLG_1ST_CD_REQUEST );
         break;
      case CdDiscSecond:
         static_cast<SimGui::MainMenuDelegate *>( in_owner )->getCanvas()->onMessage( NULL, IDDLG_2ND_CD_REQUEST );
         break;
      case CdDiscEither:
      default:
         static_cast<SimGui::MainMenuDelegate *>( in_owner )->getCanvas()->onMessage( NULL, IDDLG_EITHER_CD_REQUEST );
         break;
   }
   return false;
}
