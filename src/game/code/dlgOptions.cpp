#include "console.h"
#include "guiTextEdit.h"
#include <grdFile.h>                // the .sae/.dtb/.dtf default-argument literals start the pool
#include "gwDeviceManager.h"
#include "fearGuiSlider.h"
#include "guiTabCtrl.h"
#include "ssCpuPreferences.h"
#include "guiIRCServerFancyList.h"
#include "guiYNButton.h"
#include "ircClient.h"
#include "soundFX.h"
#include "optionsDelegate.h"


namespace SimGui
{


//==============================================================================================
// The OptionsDelegate overrides.
//
//==============================================================================================
}  // namespace SimGui -- the five helpers below are defined at global scope (link: they were
   //    declared inside SimGui and resolved to @SimGui@... names nothing defines)
void startShellMusic();
void stopCurrentSfx();
void restartMenuMusicHandle();
#include "ssInputConfig.h"
void splashSelect3DHardware( const char *name );
namespace SimGui
{

void createActionMaps();


// OptionsDelegate::OptionsDelegate -- out of line (Persistent create() calls it): SimObject::SimObject,
// Responder::Responder, then the Delegate and OptionsDelegate
// vtables.  It stores nothing else: `root` stays whatever the allocator left until onAdd sets it.
//@WRITTEN 0x0053a990 OptionsDelegate::OptionsDelegate
OptionsDelegate::OptionsDelegate()
{
}

// firstVisibleControlMessage -- no callers: the first of the three
// option panels that exists and is visible yields its tab's
// message; none visible yields the first tab's message.
//@WRITTEN 0x0053a9c0 OptionsDelegate::firstVisibleControlMessage
DWORD OptionsDelegate::firstVisibleControlMessage()
{
   static const DWORD panels[ 3 ] = { IDOPT_PNL_GENERAL, IDOPT_PNL_GRAPHICS, IDOPT_PNL_CHAT };
   static const DWORD tabs[ 3 ] = { IDOPT_TAB_GENERAL, IDOPT_TAB_GRAPHICS, IDOPT_TAB_CHAT };
   SimGui::Control *content = root->getContentControl();
   for( int i = 0; i < 3; i++ )
   {
      SimGui::Control *c = content->findControlWithTag( panels[ i ] );
      if( c && c->isVisible() )
         return tabs[ i ];
   }
   return tabs[ 0 ];
}

// selectOptionsTab: for each of the three panel tags,
// ctrl->setVisible(tab == tag), then content->setUpdate().
//@WRITTEN 0x0053aa1c OptionsDelegate::selectOptionsTab
void OptionsDelegate::selectOptionsTab( DWORD tab )
{
   static const DWORD tabs[ 3 ] = { IDOPT_PNL_GENERAL, IDOPT_PNL_GRAPHICS, IDOPT_PNL_CHAT };
   SimGui::Control *content = root->getContentControl();
   for( int i = 0; i < 3; i++ )
   {
      SimGui::Control *c = content->findControlWithTag( tabs[ i ] );
      if( c )
         c->setVisible( tab == tabs[ i ] );
   }
   content->setUpdate();
}

// refreshOptionControlsFromTagTable: for each page's slider palette,
// every child that is a GuiSlider pulls its console
// variable's current value (GuiSlider::syncControlToConsoleVariable).  The default arm
// calls it after Prefs<mhz>.cs has reset the preferences.
//@WRITTEN 0x0053aa6c OptionsDelegate::refreshOptionControlsFromTagTable
void OptionsDelegate::refreshOptionControlsFromTagTable()
{
   static const DWORD palettes[ 2 ] = { IDOPT_PLT_GENERAL, IDOPT_PLT_GRAPHICS };
   SimGui::Control *content = root->getContentControl();
   for( int i = 0; i < 2; i++ )
   {
      SimGui::Control *palette = content->findControlWithTag( palettes[ i ] );
      if( palette )
      {
         for( SimGui::Control::iterator c = palette->begin(); c < palette->end(); c++ )
         {
            SimGui::GuiSlider *slider = dynamic_cast<SimGui::GuiSlider *>( *c );
            if( slider )
               slider->syncControlToConsoleVariable();
         }
      }
   }
}

// focusControlByTagIfEnabled: find the tag, dynamic_cast to
// GuiTabCtrl, and if the cast holds: an active tab gets
// onAction (GuiTabCtrl::onAction), and either way it becomes the first
// responder (Canvas::makeFirstResponder).  With 0x23155 that is the
// "optmsg 0x23155" row between onNewContentControl and the flush.
//@WRITTEN 0x0053aae8 OptionsDelegate::focusControlByTagIfEnabled
void OptionsDelegate::focusControlByTagIfEnabled( DWORD tag )
{
   SimGui::Control *content = root->getContentControl();
   SimGui::GuiTabCtrl *tab = dynamic_cast<SimGui::GuiTabCtrl *>( content->findControlWithTag( tag ) );
   if( tab )
   {
      if( tab->active )
         tab->onAction();
      root->makeFirstResponder( tab );
   }
}

// getSelectedOptionScriptValue -- the key-map combo 0x2315d's list, getScriptValue of the selection.
// NULL when nothing is selected, passed on as in the original.
//@WRITTEN 0x0053ab50 OptionsDelegate::getSelectedOptionScriptValue
const char *OptionsDelegate::getSelectedOptionScriptValue()
{
   return ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDOPT_CBX_INPUT_CONFIG ) )->getContentTextList()->getSelectedText();
}

// syncSoundSystemSelection: select the entry named by $pref::soundSystem
// (entry 0 when empty or absent), show it, then applySoundSystemSelection.
//@WRITTEN 0x0053ab74 OptionsDelegate::syncSoundSystemSelection
void OptionsDelegate::syncSoundSystemSelection()
{
   GuiComboBox *combo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM );
   GuiTextList *list = combo->getContentTextList();
   const char *pref = Console->getVariable( "$pref::soundSystem" );
   Int32 e = 0;
   if( pref && *pref )
      e = list->findEntry( pref );
   if( e <= -1 )
      e = 0;
   list->setSelectedIndex( e );
   combo->updateTextFromListSelection();
   applySoundSystemSelection();
}

// selectDirectSoundEntry -- no callers: select the sound-system combo's
// entry named IDSTR_DIRECT_SOUND (entry 0 when absent) and show it.
//@WRITTEN 0x0053abdc OptionsDelegate::selectDirectSoundEntry
void OptionsDelegate::selectDirectSoundEntry()
{
   GuiComboBox *combo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM );
   GuiTextList *list = combo->getContentTextList();
   Int32 e = list->findEntry( SimTagDictionary::getString( manager, IDSTR_DIRECT_SOUND ) );
   if( e <= -1 )
      e = 0;
   list->setSelectedIndex( e );
   combo->updateTextFromListSelection();
}

// The arms, with a 15-entry jump table for
// 0x23165..0x23173 (entries 0x23166..69 and 0x2316c..6f go to the Responder).  An arm
// that ends in `return 1` returns 1, one that ends in `return 0` returns 0, the rest reach
// Responder::onMessage( the responder, sender, msg ).
//@WRITTEN 0x0053ac30 OptionsDelegate::onMessage
DWORD OptionsDelegate::onMessage( SimObject *sender, DWORD msg )
{
   int prefMhz;                                     // the default arm's preference script clock
   SimGui::GuiIRCServerFancyList::IRCServer *sel;
   char bufA[ 256 ];                                 // frame 0x410: four 256-byte arm buffers
   char bufB[ 256 ];
   char bufC[ 256 ];
   char bufD[ 256 ];
   switch( msg )
   {
      case IDOPT_BTN_NEW_CONFIG:
         saveDisplayOptions();
         Console->setBoolVariable( "$Gui::InputConfigFromSim", false );
         createActionMaps();
         Console->evaluate( "exec(\"_newKeyMap.cs\");", true );
         root->onMessage( NULL, IDGUI_INPUT_CONFIG );
         return 0;
      case IDOPT_BTN_EDIT_CONFIG:
         saveDisplayOptions();
         Console->setBoolVariable( "$Gui::InputConfigFromSim", false );
         createActionMaps();
         Console->setVariable( "$Gui::ModifyInputConfig", getSelectedOptionScriptValue() );
         Console->evaluate( "exec($Gui::ModifyInputConfig);", true );
         root->onMessage( NULL, IDGUI_INPUT_CONFIG );
         return 0;
      case IDSTR_DEFAULT_UC:
         writePreferenceGuarded( 0, 0, &prefMhz, 0 );
         Console->evaluatef( "exec(\"Prefs%i.cs\");", prefMhz );
         Console->evaluatef( "exec(\"IRCDefaults.cs\");" );
         refreshOptionControlsFromTagTable();
         loadGameplayOptionCheckboxes();
         loadPacketRateSetting();
         if( Console->getBoolVariable( "$pref::playShellMusic", true ) )
            startShellMusic();
         else
            stopCurrentSfx();
         break;
      // stable build: on focus loss the two boxes are stored only inside the ranges OK checks
      // (applyOptionsSettings: packet rate 4..15, record time >= 0); any other text is replaced by the value in force, so an
      // empty box left by a tab switch or Cancel no longer stores a packet rate of 0.
#line 202
      case IDSTR_PACKET_RATE:
      {
         SimGui::TextEdit *edit = (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDSTR_PACKET_RATE );
         edit->getText( bufA );
         long v = atol( bufA );
         if( v >= 4 && v <= 15 )
            Console->setIntVariable( "$pref::packetRate", v );
         else
         {
            Int32 cur = Console->getIntVariable( "$pref::packetRate", 10 );   // shown as loadPacketRateSetting shows it
            if( cur < 4 )   cur = 4;
            if( cur > 0xf ) cur = 0xf;
            sprintf( bufA, "%d", cur );
            edit->setText( bufA );
         }
#line 205
         break;
      }
#line 206
      case IDOPT_EDT_RECORD_TIME_LIMIT:
      {
         SimGui::TextEdit *edit = (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDOPT_EDT_RECORD_TIME_LIMIT );
         edit->getText( bufB );
         long v = atol( bufB );
         if( v >= 0 )
            Console->setIntVariable( "$pref::RecordTimeOut", v );
         else
         {
            Int32 cur = Console->getIntVariable( "$pref::RecordTimeOut", 0 );   // 0 is shown as "", as loadPacketRateSetting does
            if( cur > 0 )
            {
               sprintf( bufB, "%d", cur );
               edit->setText( bufB );
            }
            else
               edit->setText( "" );
         }
#line 209
         break;
      }
#line 210
      case IDOPT_TAB_CHAT:     selectOptionsTab( IDOPT_PNL_CHAT ); break;
      case IDOPT_TAB_GENERAL:  selectOptionsTab( IDOPT_PNL_GENERAL ); break;
      case IDOPT_TAB_GRAPHICS: selectOptionsTab( IDOPT_PNL_GRAPHICS ); break;
      case IDSTR_WINDOWED_MODE:   applyWindowedModeSelection(); return 1;
      case IDSTR_FULLSCREEN_MODE: populateDeviceLists(); applySelectedDevice(); return 1;
      case IDSTR_FULLSCREEN_RES:  applySelectedResolution(); return 1;
      case IDSTR_3D_HARDWARE_TYPE: handle3DHardwareSelection(); return 1;
      case IDSTR_OKAY:
         if( applyOptionsSettings() )
         {
            resetOptionsGuiVars();
            applySoundSystemSelection();
            createActionMaps();
            Console->setVariable( "$Gui::ModifyInputConfig", "" );
            Console->evaluate( "setFullscreenDevice(simCanvas, $pref::GWC::SIM_FS_DEVICE);", false );
            Console->evaluate( "setWindowedDevice(simCanvas, $pref::GWC::SIM_WINDOWED_DEVICE);", false );
            Console->evaluate( "saveDefaultPrefs();", false );
            Console->setIntVariable( "$Gui::MainMenuTab", IDMMT_MAIN );
            Console->setVariable( "$client::InputConfig", getSelectedOptionScriptValue() );
            Console->evaluate( "exec(strcat(\"keymaps\\\\\", $client::InputConfig));", true );
            Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false );
            splashSelect3DHardware( Console->getVariable( "$pref::3DCardType" ) );
            restartMenuMusicHandle();
            root->onMessage( this, IDGUI_MAIN_MENU );     // IDGUI_MAIN_MENU "MainMenu.gui"
         }
         return 1;
      case IDSTR_CANCEL:
         resetOptionsGuiVars();
         createActionMaps();
         Console->setVariable( "$Gui::ModifyInputConfig", "" );
         Console->evaluate( "exec($client::InputConfig);", true );
         Console->evaluate( "purgeResources();", false );
         Console->evaluate( "purgeResources();", false );
         Console->evaluate( "exec(\"defaultPrefs.cs\");", false );
         syncSoundSystemSelection();
         Console->setIntVariable( "$Gui::MainMenuTab", IDMMT_MAIN );
         splashSelect3DHardware( Console->getVariable( "$pref::3DCardType" ) );
         restartMenuMusicHandle();
         root->onMessage( this, IDGUI_MAIN_MENU );
         return 1;
      case IDSTR_INVERT_REVERSE_TURN: Console->setBoolVariable( "$pref::backturnReversed", true );  return 1;
      case IDSTR_REVERSE_TURN: Console->setBoolVariable( "$pref::backturnReversed", false ); return 1;
      case IDSTR_CHAT_CENSOR: Console->setBoolVariable( "$pref::chatCensor", true );  return 1;
      case IDSTR_NO_CHAT_CENSOR: Console->setBoolVariable( "$pref::chatCensor", false ); return 1;
      case IDOPT_BTN_YES_VSYNC: Console->setBoolVariable( "$pref::waitForVSync", true );  return 1;
      case IDOPT_BTN_NO_YSYNC: Console->setBoolVariable( "$pref::waitForVSync", false ); return 1;

      case IDOPT_BTN_YES_RECORD_PROMPT: Console->setBoolVariable( "$pref::PromptToRecord", true );  return 1;
      case IDOPT_BTN_NO_RECORD_PROMPT: Console->setBoolVariable( "$pref::PromptToRecord", false ); return 1;
      case IDSTR_SOFTWARE_TRANSLUCENCY: Console->setBoolVariable( "$pref::softwareTranslucency", true );  return 1;
      case IDSTR_SOFTWARE_TRANSLUCENCY_OFF: Console->setBoolVariable( "$pref::softwareTranslucency", false ); return 1;
      case IDSTR_CD_AUDIO_ON: Console->setBoolVariable( "$pref::CDAudioOn", true );  return 1;
      case IDSTR_CD_AUDIO_OFF: Console->setBoolVariable( "$pref::CDAudioOn", false ); return 1;
      case IDSTR_SHELL_MUSIC_ON:
         if( Console->getBoolVariable( "$pref::playShellMusic", true ) )
            ;
         Console->setBoolVariable( "$pref::playShellMusic", true );
         startShellMusic();
         return 1;
      case IDSTR_SHELL_MUSIC_OFF:
         Console->setBoolVariable( "$pref::playShellMusic", false );
         stopCurrentSfx();
         return 1;
      case IDOPT_CHT_LST_SERVERS:
      {
         sel = ( (SimGui::GuiIRCServerFancyList *)
            root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS ) )->getSelected();
         if( sel )
         {
            SimGui::ActiveCtrl *editBtn = (SimGui::ActiveCtrl *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_EDIT_SERVER );
            SimGui::ActiveCtrl *removeBtn = (SimGui::ActiveCtrl *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_DELETE_SERVER );
            if( stricmp( sel->name, SimTagDictionary::getString( manager, IDSTR_DEFAULT_IRC_SERVER ) ) != 0 )
            {
               editBtn->active = true;
               removeBtn->active = true;
            }
            else
            {
               editBtn->active = false;
               removeBtn->active = false;
            }
            editBtn->setUpdate();
            removeBtn->setUpdate();
         }
         break;
      }
      case IDOPT_CHT_BTN_EDIT_SERVER:
      {
         SimGui::GuiIRCServerFancyList::IRCServer *edit = ( (SimGui::GuiIRCServerFancyList *)
            root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS ) )->getSelected();
         if( edit )
         {
            Console->setVariable( "$IRCMsg::EditServer", edit->name );
            Console->setVariable( "$IRCMsg::EditPort", edit->port );
            Console->setBoolVariable( "$IRCMsg::Editing", true );
            sprintf( bufC, "guiPushDialog(simCanvas, \"%s\");", SimTagDictionary::getString( manager, IDDLG_IRC_SERVER_EDIT ) );
            Console->evaluatef( bufC );
         }
         break;
      }
      case IDOPT_CHT_BTN_ADD_SERVER:
         if( ( (SimGui::GuiIRCServerFancyList *) root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS ) )->getEntryCount() < 11 )
         {
            Console->setVariable( "$IRCMsg::EditServer", "" );
            Console->setVariable( "$IRCMsg::EditPort", "6667" );
            Console->setBoolVariable( "$IRCMsg::Editing", false );
            sprintf( bufD, "guiPushDialog(simCanvas, \"%s\");", SimTagDictionary::getString( manager, IDDLG_IRC_SERVER_EDIT ) );
            Console->evaluatef( bufD );
         }
         else
         {
            Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( manager, IDSTR_SERVER_LIST_FULL ) );
            root->onMessage( this, IDDLG_ERROR );
         }
         break;
      case IDOPT_CHT_BTN_DELETE_SERVER:
      {
         SimGui::GuiIRCServerFancyList *list = (SimGui::GuiIRCServerFancyList *)
            root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS );
         Int32 idx = list->getSelectedIndex();
         list->removeSelectedEntry();
         list->setSelectedIndex( idx );
         if( list->getSelectedIndex() == -1 )
            list->setSelectedIndex( idx - 1 );
         break;
      }
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x0053b58c OptionsDelegate::onNewContentControl
// onNewContentControl.  Only for the options
// root, tag 0x1fc6b, the nine calls in order, each on this.  None of the nine
// evaluates a console line (no eval row between optnew and the flush),
// so only the 0x23155 message reaches the trace.
void OptionsDelegate::onNewContentControl( Control *, Control *newGui )
{
   if( newGui && newGui->getTag() == IDSTR_OPTIONS )
   {
      populateDisplayModeLists();
      populateDeviceLists();
      populateSoundSystemList();
      populate3DHardwareList();
      loadGameplayOptionCheckboxes();
      loadPacketRateSetting();
      populateKeyMapList();
      focusControlByTagIfEnabled( IDOPT_TAB_GENERAL );
      loadDisplayOptions();
   }
}

// loadGameplayOptionCheckboxes, unrolled: eleven GuiYNButtons (ESyn), each
// `button->m_state = getBool(pref, default)` (inverted for $IRC::OnInSim) followed by setBool(pref, the
// same) -- which normalises the pref.  The control is not checked.  0x2316c and 0x2316e
// appear twice, the second time with default false.
//@WRITTEN 0x0053b5e8 OptionsDelegate::loadGameplayOptionCheckboxes
void OptionsDelegate::loadGameplayOptionCheckboxes()
{
   SimGui::GuiYNButton *button;
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_INVERT_REVERSE_TURN );
   button->m_state = Console->getBoolVariable( "$pref::backturnReversed", false );
   Console->setBoolVariable( "$pref::backturnReversed", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_CHAT_CENSOR );
   button->m_state = Console->getBoolVariable( "$pref::chatCensor", false );
   Console->setBoolVariable( "$pref::chatCensor", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_YES_AUTORECONNECT );
   button->m_state = Console->getBoolVariable( "$IRC::AutoReconnect", true );
   Console->setBoolVariable( "$IRC::AutoReconnect", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_YES_DISCONNECT );
   button->m_state = !Console->getBoolVariable( "$IRC::OnInSim", true );
   Console->setBoolVariable( "$IRC::OnInSim", !button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_SOFTWARE_TRANSLUCENCY );
   button->m_state = Console->getBoolVariable( "$pref::softwareTranslucency", false );
   Console->setBoolVariable( "$pref::softwareTranslucency", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_CD_AUDIO_ON );
   button->m_state = Console->getBoolVariable( "$pref::CDAudioOn", true );
   Console->setBoolVariable( "$pref::CDAudioOn", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_SHELL_MUSIC_ON );
   button->m_state = Console->getBoolVariable( "$pref::playShellMusic", true );
   Console->setBoolVariable( "$pref::playShellMusic", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_MENU_RECORDINGS );
   button->m_state = Console->getBoolVariable( "$pref::PromptToRecord", false );
   Console->setBoolVariable( "$pref::PromptToRecord", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDSTR_USE_VSYNC );
   button->m_state = Console->getBoolVariable( "$pref::waitForVSync", false );
   Console->setBoolVariable( "$pref::waitForVSync", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_YES_AUTORECONNECT );
   button->m_state = Console->getBoolVariable( "$IRC::AutoReconnect", false );
   Console->setBoolVariable( "$IRC::AutoReconnect", button->m_state );
   button = (SimGui::GuiYNButton *) root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_YES_DISCONNECT );
   button->m_state = !Console->getBoolVariable( "$IRC::OnInSim", false );
   Console->setBoolVariable( "$IRC::OnInSim", !button->m_state );
}

// populateKeyMapList: every KeyMaps\*.cs not starting with '_', no
// clear first; selection = $Gui::ModifyInputConfig, else $client::InputConfig, else tag 0x2dc6c1;
// not found -> 0.
//@WRITTEN 0x0053b8bc OptionsDelegate::populateKeyMapList
void OptionsDelegate::populateKeyMapList()
{
   GuiComboBox *combo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDOPT_CBX_INPUT_CONFIG );
   GuiTextList *list = combo->getContentTextList();
   WIN32_FIND_DATA fd;
   HANDLE h = FindFirstFile( "KeyMaps\\*.cs", &fd );
   if( h != INVALID_HANDLE_VALUE )
   {
      do
      {
         if( fd.cFileName[ 0 ] != '_' )
            list->addEntryBack( fd.cFileName );
      } while( FindNextFile( h, &fd ) );
   }                                                   // original: no FindClose
   const char *t = Console->getVariable( "$Gui::ModifyInputConfig" );
   if( !t || !*t )
      t = Console->getVariable( "$client::InputConfig" );
   Int32 e = list->findEntry( ( t && *t ) ? t : SimTagDictionary::getString( IDADN_DEFAULT_KEY_MAP ) );
   if( e < 0 )
      e = 0;
   list->setSelectedIndex( e );
   combo->updateTextFromListSelection();
}

// loadPacketRateSetting: the four text edits (each set to its own tag;
// packet rate clamped 4..15 from default 10; record timeout >= 0, 0 shown as ""), then, unless
// $Gui::NoAutoCreate, the irc server list 0x2316a: clear, the default server (tags 0x20017 name,
// 0x20018 port), $IRC::Server1..9 / $IRC::Port1..9, $IRC::Server defaulted to tag 0x20017 and
// selected, and with the default server selected the two edit buttons 0x23170 / 0x23171 greyed
// (disabled, setUpdate).  The lookups are unchecked.
//@WRITTEN 0x0053b984 OptionsDelegate::loadPacketRateSetting
void OptionsDelegate::loadPacketRateSetting()
{
   char buf[ 256 ];
   SimGui::GuiTextEdit *edit = static_cast<SimGui::GuiTextEdit *>( root->getContentControl()->findControlWithTag( IDSTR_PACKET_RATE ) );
   edit->m_focusLostMessage = IDSTR_PACKET_RATE;
   Int32 v = Console->getIntVariable( "$pref::packetRate", 10 );
   if( v < 4 )   v = 4;
   if( v > 0xf ) v = 0xf;
   sprintf( buf, "%d", v );
   edit->setText( buf );
   edit = static_cast<SimGui::GuiTextEdit *>( root->getContentControl()->findControlWithTag( IDOPT_EDT_RECORD_TIME_LIMIT ) );
   edit->m_focusLostMessage = IDOPT_EDT_RECORD_TIME_LIMIT;
   v = Console->getIntVariable( "$pref::RecordTimeOut", 0 );
   if( v < 0 )
      v = 0;
   if( v )
   {
      sprintf( buf, "%d", v );
      edit->setText( buf );
   }
   else
      edit->setText( "" );
   edit = static_cast<SimGui::GuiTextEdit *>( root->getContentControl()->findControlWithTag( IDOPT_CHT_EDT_NICKNAME ) );
   edit->setText( Console->getVariable( "$IRC::NickName" ) );
   edit->m_focusLostMessage = IDOPT_CHT_EDT_NICKNAME;
   edit = static_cast<SimGui::GuiTextEdit *>( root->getContentControl()->findControlWithTag( IDOPT_CHT_EDT_REALNAME ) );
   edit->setText( Console->getVariable( "$IRC::RealName" ) );
   edit->m_focusLostMessage = IDOPT_CHT_EDT_REALNAME;
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      SimGui::GuiIRCServerFancyList *list =
         static_cast<SimGui::GuiIRCServerFancyList *>( root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS ) );
      list->clearEntries();
      list->addEntry( SimTagDictionary::getString( manager, IDSTR_DEFAULT_IRC_SERVER ),
                      SimTagDictionary::getString( manager, IDSTR_DEFAULT_IRC_PORT ) );
      const char *srv, *port;
      for( Int32 i = 1; i < 10; i++ )
      {
         sprintf( buf, "$IRC::Server%d", i );
         srv = Console->getVariable( buf );
         sprintf( buf, "$IRC::Port%d", i );
         port = Console->getVariable( buf );
         if( srv && *srv )
            list->addEntry( srv, port );
      }
      if( !strlen( Console->getVariable( "$IRC::Server" ) ) )
         Console->setVariable( "$IRC::Server", SimTagDictionary::getString( IDSTR_DEFAULT_IRC_SERVER ) );
      list->selectByName( Console->getVariable( "$IRC::Server" ) );
      if( !stricmp( Console->getVariable( "$IRC::Server" ), SimTagDictionary::getString( manager, IDSTR_DEFAULT_IRC_SERVER ) ) )
      {
         SimGui::ActiveCtrl *button = static_cast<SimGui::ActiveCtrl *>( root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_EDIT_SERVER ) );
         button->active = false;                         // = 0
         button->setUpdate();
         button = static_cast<SimGui::ActiveCtrl *>( root->getContentControl()->findControlWithTag( IDOPT_CHT_BTN_DELETE_SERVER ) );
         button->active = false;
         button->setUpdate();
      }
   }
}

// applyOptionsSettings.  The two
// text-edit checks, the IRC name fields, the IRC client lookup (manager->findObject
// (0x2e), this tree's IRCClientObjectId), then -- unless $Gui::NoAutoCreate -- the irc server list
// 0x2316a (created by the Sssl onWake, SimGui::GuiIRCServerFancyList): no selected entry sets
// Dlg::Error = tag 0x1feb7, posts 0x1adb4 to the canvas and refuses (0); a selection different from
// $IRC::Server / $IRC::ServerPort disconnects the IRC client (unchecked) and stores it;
// entries 0..8 become $IRC::Server1..9 / $IRC::Port1..9; then 1.  The
// 0x2316a lookup is unchecked (a missing list would fault), as here.
//@WRITTEN 0x0053bc48 OptionsDelegate::applyOptionsSettings
bool OptionsDelegate::applyOptionsSettings()
{
   char text[ 256 ];
   ( (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDSTR_PACKET_RATE ) )->getText( text );
   long v = atol( text );
   if( v < 4 || v > 15 )
   {
      Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_ERR_PACKET_RATE ) );
      root->onMessage( this, IDDLG_ERROR );
      return false;
   }
   Console->setIntVariable( "$pref::packetRate", v );
   ( (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDOPT_EDT_RECORD_TIME_LIMIT ) )->getText( text );
   v = atol( text );
   if( v < 0 )
   {
      Console->setVariable( "Dlg::Error", SimTagDictionary::getString( IDSTR_ERR_RECORD_TIME_OUT ) );
      root->onMessage( this, IDDLG_ERROR );
      return false;
   }
   Console->setIntVariable( "$pref::RecordTimeOut", v );
   ( (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDOPT_CHT_EDT_NICKNAME ) )->getText( text );
   if( strlen( text ) )
      Console->setVariable( "$IRC::NickName", text );
   ( (SimGui::TextEdit *) root->getContentControl()->findControlWithTag( IDOPT_CHT_EDT_REALNAME ) )->getText( text );
   if( strlen( text ) )
      Console->setVariable( "$IRC::RealName", text );
   IRCClient *irc = IRCClient::find( getManager() );
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      SimGui::GuiIRCServerFancyList *list =
         (SimGui::GuiIRCServerFancyList *) root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS );
      SimGui::GuiIRCServerFancyList::IRCServer *sel;
      if( ( sel = list->getSelected() ) != 0 )
      {
         // atoi is Borland's inline wrapper over atol: its parameter copy takes the register, so the compared value is pushed.
         if( stricmp( Console->getVariable( "$IRC::Server" ), sel->name ) != 0
             || Console->getIntVariable( "$IRC::ServerPort", 0 ) != atoi( sel->port ) )
         {
            irc->disconnect();
            Console->setVariable( "$IRC::Server", sel->name );
            Console->setIntVariable( "$IRC::ServerPort", atoi( sel->port ) );
         }
         for( int i = 1; i < 10; i++ )
         {
            SimGui::GuiIRCServerFancyList::IRCServer *e;
            if( ( e = list->getEntryAt( i - 1 ) ) != 0 )
            {
               sprintf( text, "$IRC::Server%d", i );
               Console->setVariable( text, e->name );
               sprintf( text, "$IRC::Port%d", i );
               Console->setVariable( text, e->port );
            }
         }
      }
      else
      {
         Console->setVariable( "Dlg::Error", SimTagDictionary::getString( getManager(), IDSTR_ERR_ENTER_SERVER ) );
         root->onMessage( this, IDDLG_ERROR );
         return false;
      }
   }
   return true;
}

// rendererNameToDisplayText: the device name "Software" / "Glide" /
// "OpenGL" becomes the localized tag string; any other name is
// returned as it came.  `this` is not used.
//@WRITTEN 0x0053befc OptionsDelegate::rendererNameToDisplayText
const char *OptionsDelegate::rendererNameToDisplayText( const char *name )
{
   if( !stricmp( name, "Software" ) )
      return SimTagDictionary::getString( IDADN_RENDER_SOFTWARE );
   if( !stricmp( name, "Glide" ) )
      return SimTagDictionary::getString( IDADN_RENDER_GLIDE );
   if( !stricmp( name, "OpenGL" ) )
      return SimTagDictionary::getString( IDADN_RENDER_OPENGL );
   return name;
}

// rendererNameToIndex: the reverse, localized text back to the device name
// that $pref::GWC::SIM_*_DEVICE holds ("Software", "Glide", "OpenGL").
//@WRITTEN 0x0053bf60 OptionsDelegate::rendererNameToIndex
const char *OptionsDelegate::rendererNameToIndex( const char *name )
{
   if( !stricmp( name, SimTagDictionary::getString( IDADN_RENDER_SOFTWARE ) ) )
      return "Software";
   if( !stricmp( name, SimTagDictionary::getString( IDADN_RENDER_GLIDE ) ) )
      return "Glide";
   if( !stricmp( name, SimTagDictionary::getString( IDADN_RENDER_OPENGL ) ) )
      return "OpenGL";
   return name;
}

// populateDisplayModeLists.  Enumerates the GFX devices
// (the device manager): a device with the runsFullscreen bit (1) adds its display text to the
// Full screen mode list and one with runsWindowed (2) to windowed MODE, each selecting the entry whose
// deviceId is the canvas' current fullscreen / windowed device.  Accepted drivers: Software (0),
// Glide (1) and OpenGL (5) unless its renderer string starts "3dfx" (the Mini-GL wrapper).  The
// fullscreen selection is then the canvas' fullscreen device name (when the canvas is fullscreen)
// or $pref::GWC::SIM_FS_DEVICE, the windowed one $pref::GWC::SIM_WINDOWED_DEVICE; the preference
// is rewritten from the selection.  Tribes' initScreenTypeComboBoxes reads the two devices the same way
// (winDev / fsDev, then the ids); the list work sits inside the accepted drivers' case arm, so the
// allocator weighs the i * 6 index temporary half and canvas and this outrank it.
//@WRITTEN 0x0053bfc4 OptionsDelegate::populateDisplayModeLists
void OptionsDelegate::populateDisplayModeLists()
{
   GuiComboBox *windowedCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_WINDOWED_MODE );
   GuiTextList *windowedList = windowedCombo->getContentTextList();
   GuiComboBox *fullscreenCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_MODE );
   GuiTextList *fullscreenList = fullscreenCombo->getContentTextList();
   GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
   GFXDevice *winDev = canvas->getWindowedDevice();
   GFXDevice *fsDev = canvas->getFullScreenDevice();
   Int32 windowedId = winDev ? winDev->getDeviceId() : 0;
   Int32 fullscreenId = fsDev ? fsDev->getDeviceId() : 0;
   GFXDeviceDescriptor *devices;
   int deviceCount;
   deviceManager.enumerateDevices( deviceCount, devices );
   for( int i = 0; i < deviceCount; i++ )
   {
      switch( devices[ i ].deviceId )
      {
         case GFX_OPENGL_DEVICE:
            if( devices[ i ].pRendererName && !strnicmp( devices[ i ].pRendererName, "3dfx", 4 ) )
               continue;
         case GFX_SOFTWARE_DEVICE:
         case GFX_GLIDE_DEVICE:
            if( devices[ i ].flags & GFXDeviceDescriptor::runsFullscreen )
            {
               fullscreenList->addEntryBack( rendererNameToDisplayText( devices[ i ].name ) );
               if( devices[ i ].deviceId == fullscreenId )
               {
                  fullscreenList->setSelectedIndex( fullscreenList->getNumEntries() - 1 );
                  fullscreenCombo->updateTextFromListSelection();
               }
            }
            if( devices[ i ].flags & GFXDeviceDescriptor::runsWindowed )
            {
               windowedList->addEntryBack( rendererNameToDisplayText( devices[ i ].name ) );
               if( devices[ i ].deviceId == windowedId )
               {
                  windowedList->setSelectedIndex( windowedList->getNumEntries() - 1 );
                  windowedCombo->updateTextFromListSelection();
               }
            }
            break;
      }
   }
   const char *fsText = rendererNameToDisplayText( canvas->isFullScreen() ? canvas->getDeviceName( fullscreenId ) : Console->getVariable( "$pref::GWC::SIM_FS_DEVICE" ) );
   Int32 e = 0;
   if( fsText && *fsText )
      e = fullscreenList->findEntry( fsText );
   if( e < -1 )
      e = 0;
   fullscreenList->setSelectedIndex( e );
   fullscreenCombo->updateTextFromListSelection();
   Console->setVariable( "$pref::GWC::SIM_FS_DEVICE", rendererNameToIndex( fullscreenList->getSelectedText() ) );
   applySelectedDevice();
   const char *windowedName = Console->getVariable( "$pref::GWC::SIM_WINDOWED_DEVICE" );
   e = 0;
   if( windowedName && *windowedName )
      e = windowedList->findEntry( rendererNameToDisplayText( windowedName ) );
   if( e < -1 )
      e = 0;
   windowedList->setSelectedIndex( e );
   windowedCombo->updateTextFromListSelection();
   applyWindowedModeSelection();
}

//----------------------------------------------------------------------------------------------
//
// The combo lists.  Six Options.gui controls are Starsiege GuiComboBox ('EScx'):
// 0x1fc7d windowed mode, 0x1fc7e fullscreen mode, 0x1fc80 resolution, 0x1fd8c sound
// system, 0x1ff52 3D hardware, 0x2315d key map.  Every populate* reaches the popup's GuiTextList
// through GuiComboBox::getContentTextList and ends with updateTextFromListSelection
// (combo text = the list's selected row).
//----------------------------------------------------------------------------------------------

// populateSoundSystemList.  Entry 0 is tag 0x1fc21; the Sfx manager (id
// 0x15 = this tree's SimSoundFXObjectId) is opened if DirectSound is not (Sfx::Base::pDirectSound:
// Manager::open clears it), queried for the four systems (ids 1..4, names tags 0x1fd8d..0x1fd90), and
// closed again if it
// was opened here.  Selection: $pref::soundSystem; when that is empty, tag 0x1fd8d if DirectSound
// was already open, else entry 0.  Then $pref::soundSystem = the selected text.
class SSOptSfxProbe : public Sfx::Base
{
public:
   static bool directSoundOpen() { return pDirectSound != NULL; }
};

//@WRITTEN 0x0053c2a4 OptionsDelegate::populateSoundSystemList
void OptionsDelegate::populateSoundSystemList()
{
   static const int   queries[ 4 ] = { 1, 2, 3, 4 };
   static const DWORD names[ 4 ]   = { IDSTR_DIRECT_SOUND, IDSTR_DIRECT_SOUND3D, IDSTR_DIRECT_AUREAL3D, IDSTR_DIRECT_CREATIVE_LIVE3D };
   GuiComboBox *combo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM );
   GuiTextList *list = combo->getContentTextList();
   list->addEntryBack( SimTagDictionary::getString( manager, IDSTR_NONE ) );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   bool wasOpen = false;
   if( sfx )
   {
      wasOpen = SSOptSfxProbe::directSoundOpen();
      if( !wasOpen )
         sfx->open();
      for( int i = 0; i < 4; i++ )
         if( sfx->query( queries[ i ] ) )
            list->addEntryBack( SimTagDictionary::getString( manager, names[ i ] ) );
      if( !wasOpen )
         sfx->close();
   }
   const char *pref = Console->getVariable( "$pref::soundSystem" );
   Int32 entry = 0;
   if( pref && *pref )
      entry = list->findEntry( pref );
   else if( wasOpen )
      entry = list->findEntry( SimTagDictionary::getString( manager, IDSTR_DIRECT_SOUND ) );
   if( entry <= -1 )
      entry = 0;
   list->setSelectedIndex( entry );
   combo->updateTextFromListSelection();
   Console->setVariable( "$pref::soundSystem", list->getSelectedText() );
}

// applySoundSystemSelection: with the Sfx manager (id 0x15) present, close
// it and stop the menu music, clear the four $pref::use* flags, then the system
// whose name (tags 0x1fd8d..) equals the selected text sets its flag and reopens the
// manager.  $pref::SoundSystem = the selected text ("" when none).
//@WRITTEN 0x0053c3f8 OptionsDelegate::applySoundSystemSelection
void OptionsDelegate::applySoundSystemSelection()
{
   static const DWORD names[ 4 ] = { IDSTR_DIRECT_SOUND, IDSTR_DIRECT_SOUND3D, IDSTR_DIRECT_AUREAL3D, IDSTR_DIRECT_CREATIVE_LIVE3D };
   static const char *const flags[ 4 ] = { "$pref::useDSound", "$pref::useDSound3D", "$pref::useAureal3D", "$pref::useLive3D" };
   GuiTextList *list = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM ) )->getContentTextList();
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
   {
      sfx->close();
      stopCurrentSfx();
      int i;
      for( i = 0; i < 4; i++ )
         Console->setBoolVariable( flags[ i ], false );
      const char *sel = list->getSelectedText();
      if( sel )
      {
         for( i = 0; i < 4; i++ )
         {
            if( !stricmp( sel, SimTagDictionary::getString( manager, names[ i ] ) ) )
            {
               Console->setBoolVariable( flags[ i ], true );
               sfx->open();
               break;
            }
         }
      }
      Console->setVariable( "$pref::SoundSystem", sel ? sel : "" );
   }
}

// populateDeviceLists: the resolution list is rebuilt from the devices whose
// name equals the full screen mode selection ("%dx%d" per ResSpecifier), then selects
// $pref::GWC::SIM_FS_WIDTH x SIM_FS_HEIGHT (default 640x480), else "640x480", and shows it.
//@WRITTEN 0x0053c4e4 OptionsDelegate::populateDeviceLists
void OptionsDelegate::populateDeviceLists()
{
   GuiTextList *fullscreenList = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_MODE ) )->getContentTextList();
   GuiComboBox *resolutionCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_RES );
   GuiTextList *resolutionList = resolutionCombo->getContentTextList();
   char text[ 256 ];
   resolutionList->clearEntries();
   if( fullscreenList->getSelectedText() )
   {
      GFXDeviceDescriptor *devices;
      int deviceCount;
      deviceManager.enumerateDevices( deviceCount, devices );
      for( int i = 0; i < deviceCount; i++ )
      {
         if( !strcmp( devices[ i ].name, fullscreenList->getSelectedText() ) )
         {
            for( int j = 0; j < devices[ i ].resolutionCount; j++ )
            {
               sprintf( text, "%dx%d", devices[ i ].resolutionList[ j ].res.x, devices[ i ].resolutionList[ j ].res.y );
               resolutionList->addEntryBack( text );
            }
         }
      }
   }
   Point2I size;
   size.x = Console->getIntVariable( "$pref::GWC::SIM_FS_WIDTH", 640 );
   size.y = Console->getIntVariable( "$pref::GWC::SIM_FS_HEIGHT", 480 );
   sprintf( text, "%dx%d", size.x, size.y );
   Int32 e = resolutionList->findEntry( text );
   if( e == -1 )
      e = resolutionList->findEntry( "640x480" );
   resolutionList->setSelectedIndex( e );
   resolutionCombo->updateTextFromListSelection();
}

// populate3DHardwareList: clear; one entry per $Hardware::3D::Type<n>
// (n = 1.., until empty), remembering the one equal (stricmp) to $pref::3DCardType; then tag
// 0x1ff53 last; no match selects that last entry.
//@WRITTEN 0x0053c684 OptionsDelegate::populate3DHardwareList
void OptionsDelegate::populate3DHardwareList()
{
   GuiComboBox *combo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_3D_HARDWARE_TYPE );
   GuiTextList *list = combo->getContentTextList();
   list->clearEntries();
   char buf[ 256 ];
   Int32 n = 1;
   sprintf( buf, "$Hardware::3D::Type%d", n );
   const char *v    = Console->getVariable( buf );
   const char *card = Console->getVariable( "$pref::3DCardType" );
   Int32 sel = -1;
   while( v && *v )
   {
      list->addEntryBack( v );
      if( !stricmp( v, card ) )
         sel = n - 1;
      sprintf( buf, "$Hardware::3D::Type%d", ++n );
      v = Console->getVariable( buf );
   }
   list->addEntryBack( SimTagDictionary::getString( IDSTR_3D_OTHER ) );
   if( sel < 0 )
      sel = list->getNumEntries() - 1;
   list->setSelectedIndex( sel );
   combo->updateTextFromListSelection();
}

// handle3DHardwareSelection: a selected 3D hardware type goes to
// select3DHardwareByName (ssIntroDelegates.cpp).
//@WRITTEN 0x0053c780 OptionsDelegate::handle3DHardwareSelection
void OptionsDelegate::handle3DHardwareSelection()
{
   const char *selected = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_3D_HARDWARE_TYPE ) )->getContentTextList()->getSelectedText();
   if( selected )
      splashSelect3DHardware( selected );
}

// applySelectedDevice: with a selection and a canvas fullscreen device,
// $pref::GWC::SIM_FS_DEVICE = the device name of the selected full screen mode text.
//@WRITTEN 0x0053c7ac OptionsDelegate::applySelectedDevice
void OptionsDelegate::applySelectedDevice()
{
   const char *selected = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_MODE ) )->getContentTextList()->getSelectedText();
   if( !selected )
      return;
   GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
   GFXDevice *device = canvas->getFullScreenDevice();
   if( !device )
      return;
   Console->setVariable( "$pref::GWC::SIM_FS_DEVICE", rendererNameToIndex( selected ) );
}

// applySelectedResolution: "%dx%d" of the selected resolution, both
// positive, becomes $pref::GWC::SIM_FS_WIDTH / SIM_FS_HEIGHT.
//@WRITTEN 0x0053c82c OptionsDelegate::applySelectedResolution
void OptionsDelegate::applySelectedResolution()
{
   GuiTextList *list = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_RES ) )->getContentTextList();
   const char *selected = list->getSelectedText();
   Int32 width = -1;
   Int32 height = -1;
   if( !( selected && sscanf( selected, "%dx%d", &width, &height ) == 2 && width > 0 && height > 0 ) )
      return;
   Console->setIntVariable( "$pref::GWC::SIM_FS_WIDTH", width );
   Console->setIntVariable( "$pref::GWC::SIM_FS_HEIGHT", height );
}

// applyWindowedModeSelection: as applySelectedDevice for the windowed MODE
// selection and the canvas' windowed device -> $pref::GWC::SIM_WINDOWED_DEVICE.
//@WRITTEN 0x0053c8b8 OptionsDelegate::applyWindowedModeSelection
void OptionsDelegate::applyWindowedModeSelection()
{
   const char *selected = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_WINDOWED_MODE ) )->getContentTextList()->getSelectedText();
   if( !selected )
      return;
   GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
   GFXDevice *device = canvas->getWindowedDevice();
   if( !device )
      return;
   Console->setVariable( "$pref::GWC::SIM_WINDOWED_DEVICE", rendererNameToIndex( selected ) );
}

//@WRITTEN 0x0053c938 OptionsDelegate::onAdd
// onAdd: SimObject::onAdd; the canvas pointer = findObject("simCanvas");
// evaluate("loadPlayerPref();", false); return 1.
bool OptionsDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   root = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   Console->evaluate( "loadPlayerPref();", false );
   return true;
}

// createActionMaps.  For each record of the action-record
// vector: sprintf(buf, "newActionMap( %s", the record's sae); buf[strlen-4] = 0; strcat(buf, " );");
// evaluate(buf, false).  The record is read as an array of
// string pointers here, its sae as the second.
//@WRITTEN 0x0053c988 createActionMaps
void createActionMaps()
{
   for( int i = 0; i < gSSIcActions.size(); i++ )
   {
      char buf[ 256 ];
      sprintf( buf, "newActionMap( %s", gSSIcActions[ i ]->sae );
      buf[ strlen( buf ) - 4 ] = 0;
      strcat( buf, " );" );
      Console->evaluate( buf, false );
   }
}

// onDialogPop: the irc server edit dialog (IDDLG_IRC_SERVER_EDIT
// 0x1add0) closed with OK.  A server name with a character outside letters, digits and ".-_" is
// refused (0, nothing stored).  Otherwise the edited server is replaced in the list on the options
// page: while $IRCMsg::Editing the selected entry is removed first, the {$IRCMsg::EditServer,
// $IRCMsg::EditPort} entry is added, selected, and the list's onAction (slot 54) runs.  Returns 0.
//@WRITTEN 0x0053c9f8 OptionsDelegate::onDialogPop
Int32 OptionsDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   switch( dialogGui->getTag() )
   {
      case IDDLG_IRC_SERVER_EDIT:
         if( message == IDDLG_OK )
         {
            const char *name = Console->getVariable( "$IRCMsg::EditServer" );
            for( ; *name; name++ )
            {
               if( !isalnum( *name ) && *name != '.' && *name != '-' && *name != '_' )
                  return 0;
            }
            SimGui::GuiIRCServerFancyList *list = (SimGui::GuiIRCServerFancyList *)
               root->getContentControl()->findControlWithTag( IDOPT_CHT_LST_SERVERS );
            if( Console->getBoolVariable( "$IRCMsg::Editing", false ) == true )
               list->removeSelectedEntry();
            list->addEntry( Console->getVariable( "$IRCMsg::EditServer" ), Console->getVariable( "$IRCMsg::EditPort" ) );
            list->selectByName( Console->getVariable( "$IRCMsg::EditServer" ) );
            list->onAction();
         }
         break;
   }
   return 0;
}

// saveDisplayOptions: the four combos' selected texts become
// $Gui::Opt::WindowMode / FullscreenMode / FullscreenRes / SoundMode, which loadDisplayOptions
// re-selects on the next load (the key-map arms call it before leaving the screen).
//@WRITTEN 0x0053cad8 OptionsDelegate::saveDisplayOptions
void OptionsDelegate::saveDisplayOptions()
{
   GuiTextList *windowedList = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_WINDOWED_MODE ) )->getContentTextList();
   GuiTextList *fullscreenList = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_MODE ) )->getContentTextList();
   GuiTextList *resolutionList = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_RES ) )->getContentTextList();
   GuiTextList *soundList = ( (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM ) )->getContentTextList();
   Console->setVariable( "$Gui::Opt::WindowMode", windowedList->getSelectedText() );
   Console->setVariable( "$Gui::Opt::FullscreenMode", fullscreenList->getSelectedText() );
   Console->setVariable( "$Gui::Opt::FullscreenRes", resolutionList->getSelectedText() );
   Console->setVariable( "$Gui::Opt::SoundMode", soundList->getSelectedText() );
}

// loadDisplayOptions: re-select the four combos from $Gui::Opt::* (a
// miss leaves the selection); populateDeviceLists + applySelectedDevice sit between the second and
// third, applySelectedResolution after the third.
//@WRITTEN 0x0053cba8 OptionsDelegate::loadDisplayOptions
void OptionsDelegate::loadDisplayOptions()
{
   GuiComboBox *windowedCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_WINDOWED_MODE );
   GuiTextList *windowedList = windowedCombo->getContentTextList();
   GuiComboBox *fullscreenCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_MODE );
   GuiTextList *fullscreenList = fullscreenCombo->getContentTextList();
   GuiComboBox *resolutionCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_FULLSCREEN_RES );
   GuiTextList *resolutionList = resolutionCombo->getContentTextList();
   GuiComboBox *soundCombo = (GuiComboBox *) root->getContentControl()->findControlWithTag( IDSTR_SOUND_SYSTEM );
   GuiTextList *soundList = soundCombo->getContentTextList();
   Int32 e = windowedList->findEntry( Console->getVariable( "$Gui::Opt::WindowMode" ) );
   if( e >= 0 )
   {
      windowedList->setSelectedIndex( e );
      windowedCombo->updateTextFromListSelection();
   }
   e = fullscreenList->findEntry( Console->getVariable( "$Gui::Opt::FullscreenMode" ) );
   if( e >= 0 )
   {
      fullscreenList->setSelectedIndex( e );
      fullscreenCombo->updateTextFromListSelection();
   }
   populateDeviceLists();
   applySelectedDevice();
   e = resolutionList->findEntry( Console->getVariable( "$Gui::Opt::FullscreenRes" ) );
   if( e >= 0 )
   {
      resolutionList->setSelectedIndex( e );
      resolutionCombo->updateTextFromListSelection();
   }
   applySelectedResolution();
   e = soundList->findEntry( Console->getVariable( "$Gui::Opt::SoundMode" ) );
   if( e >= 0 )
   {
      soundList->setSelectedIndex( e );
      soundCombo->updateTextFromListSelection();
   }
}

// resetOptionsGuiVars: four setVariable(.., "").
//@WRITTEN 0x0053cd10 OptionsDelegate::resetOptionsGuiVars
void OptionsDelegate::resetOptionsGuiVars()
{
   Console->setVariable( "$Gui::Opt::WindowMode", "" );
   Console->setVariable( "$Gui::Opt::FullscreenMode", "" );
   Console->setVariable( "$Gui::Opt::FullscreenRes", "" );
   Console->setVariable( "$Gui::Opt::SoundMode", "" );
}

}  // namespace SimGui

//@WRITTEN 0x0053cd64 splashSelect3DHardware
// select3DHardwareByName.
void splashSelect3DHardware( const char *name )     // extern: dlgOptions.cpp OK/cancel arms
{
   if( !name )
      return;
   char buf[ 256 ];
   int i = 1;
   sprintf( buf, "$Hardware::3D::Type%d", i );
   const char *type = Console->getVariable( buf );
   while( type && *type )
   {
      if( stricmp( name, type ) == 0 )
      {
         sprintf( buf, "$Hardware::3D::Callback%d", i );
         const char *callback = Console->getVariable( buf );
         Console->evaluate( callback, true );
         break;
      }
      i++;
      sprintf( buf, "$Hardware::3D::Type%d", i );
      type = Console->getVariable( buf );
   }
   if( type && *type )
      Console->setVariable( "$pref::3DCardType", type );
   else
   {
      Console->setVariable( "$pref::3DCardType", SimTagDictionary::getString( IDSTR_3D_OTHER ) );
      Console->evaluate( "OptionsVideo::setupGenericOpenGL();", true );
   }
}
