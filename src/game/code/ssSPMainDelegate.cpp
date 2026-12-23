#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "ssSPMainDelegate.h"
#include <grdFile.h>
#include "ssCampaignSquadState.h"
#include "ssMissionBriefState.h"
#include "ssDynamicDataCollections.h"
#include "simGame.h"
#include "simGuiBitmapCtrl.h"
#include "guiTextWrap.h"
#include "guiButton.h"
#include "ssShellControls.h"
#include "ESCSDelegate.h"
#include "ssTeamRelation.h"
#include "ssVehicleClass.h"
#include "weaponArray.h"
#include "ssConnectRequest.h"
#include "dustManager.h"
#include "simGuiPaletteCtrl.h"
#include <ssHudManager.h>

extern void forceRenderSingleFrame();
extern void setShellMusicMode( bool playing );

extern void startShellMusic();


#define SPMAIN_TAB_COUNT 2
#define SPMAIN_SLIDE_STEP 0x10                     // pixels per preRender step
#define SPMAIN_SLIDE_INTERVAL 0.033f               // seconds between steps
#define SPMAIN_TAB_HIDDEN_X -0xa0
#define SPMAIN_SLIDE_IN 1
#define SPMAIN_SLIDE_OUT 2

#define SPMAIN_MSG_SIBLINGS_RELEASED 3

//@WRITTEN 0x00541b28 SimGui::SPMainDelegate::SPMainDelegate
SimGui::SPMainDelegate::SPMainDelegate()
{
   m_canvas = 0;
   m_selectedTag = 0;
   m_slideState = 0;
   m_scramble = false;
}

// The campaign start, run when start new game has loaded the campaign data (and elsewhere when a mission ends).  It points the resource search path at the
// campaign's directory and then picks what the player sees first:
//   no current mission, an ending movie named   -> the ending movie becomes the cinematic and the canvas is told;
//   no current mission, no ending movie         -> the canvas is told;
//   a current mission with a recorded cinematic -> the HUD flags are set, the movie's full path goes to $temp and playDemo($temp) runs;
//   a current mission, no cinematic             -> the canvas is told.
// The message numbers are the original ones; the screens they open are the next functions of the campaign start.
#define CAMPAIGN_PRE_DEBRIEF_FLAG "$Gui::playingPreDebriefCin"
#define CAMPAIGN_TEMP_VARIABLE "$temp"
#define CAMPAIGN_PLAY_DEMO_SCRIPT "playDemo($temp);"

#include <ssCpuPreferences.h>
extern void stopCurrentSfx();

namespace SimGui
{

// The two panels the screen toggles between, and the screen's two file-level words.
static Int32 gSPMainFirstEntry = 1;
static Int32 gSPMainStartVisible = 1;
static Int32 gSPMainPanelTags[ SPMAIN_TAB_COUNT ] = { SPMainDelegate::TagBriefingPanel, SPMainDelegate::TagStatisticsPanel };

// The destructor is the compiler's own: the palette resource is released, SimObject's destructor, the deleting-flag test.
// The deleting-flag test and the palette release are all the original bytes hold.

//@WRITTEN 0x00541b74 SimGui::SPMainDelegate::onAdd
bool SPMainDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   m_lastTime = manager->getCurrentTime();
   Console->setBoolVariable( "$Gui::PromptedForRecord", false );
   return true;
}

// The sliding tab: while a slide is under way, every SPMAIN_SLIDE_INTERVAL seconds it moves SPMAIN_SLIDE_STEP pixels; out
// (state 2) it stops at SPMAIN_TAB_HIDDEN_X, in (state 1) at 0, and the shown panel is then re-applied.  Not on the scramble screen.
//@WRITTEN 0x00541bcc SimGui::SPMainDelegate::preRender
void SPMainDelegate::preRender()
{
   bool scramble = m_scramble;
   if( !scramble && m_slideState )
   {
      Control *tab = m_canvas->getContentControl()->findControlWithTag( TagSlidingTab );
      if( tab && manager->getCurrentTime() - m_lastTime > SPMAIN_SLIDE_INTERVAL )
      {
         m_lastTime = manager->getCurrentTime();
         if( m_slideState == SPMAIN_SLIDE_OUT )
         {
            tab->setUpdate();
            tab->position.x -= SPMAIN_SLIDE_STEP;
            if( tab->position.x < SPMAIN_TAB_HIDDEN_X )
            {
               tab->position.x = SPMAIN_TAB_HIDDEN_X;
               m_slideState = 0;
               applyValueToTaggedControls( m_selectedTag );
               return;
            }
         }
         else
         {
            tab->position.x += SPMAIN_SLIDE_STEP;
            if( tab->position.x > 0 )
            {
               tab->position.x = 0;
               m_slideState = 0;
               applyValueToTaggedControls( m_selectedTag );
            }
            tab->setUpdate();
         }
      }
   }
}

// Shows the panel named and hides the other.  Moving between the briefing panel and the statistics panel starts the tab sliding
// (in when leaving the briefing panel, out when going to it); a panel already on show is only made visible again.
//@WRITTEN 0x00541c9c SimGui::SPMainDelegate::applyValueToTaggedControls
void SPMainDelegate::applyValueToTaggedControls( Int32 tag )
{
   Control *content = m_canvas->getContentControl();
   Int32 previous = m_selectedTag;
   for( Int32 i = 0; i < SPMAIN_TAB_COUNT; i++ )
   {
      Control *panel = content->findControlWithTag( gSPMainPanelTags[ i ] );
      if( !panel )
         continue;
      if( gSPMainPanelTags[ i ] == tag )
      {
         m_selectedTag = gSPMainPanelTags[ i ];
         if( m_selectedTag == previous )
         {
            panel->setVisible( true );
            return;
         }
         if( previous == TagBriefingPanel )
            m_slideState = SPMAIN_SLIDE_IN;
         if( m_selectedTag == TagBriefingPanel )
            m_slideState = SPMAIN_SLIDE_OUT;
         panel->setVisible( m_slideState == 0 );
      }
      else
         panel->setVisible( false );
   }
   m_lastTime = manager->getCurrentTime();
   content->setUpdate();
}

// Starts the mission the campaign is on: the default server rules, a fresh loopback server (its delegate and chat dispatcher), the mission
// named by the campaign, and the client connected to it.  The screen's own first-entry word is raised and the campaign copied for the
// debriefing.
//@WRITTEN 0x00541d5c SimGui::applyDefaultServerRules
void applyDefaultServerRules()
{
   Console->evaluate( "allowVehicle(\"all\", true);", false );
   Console->evaluate( "allowComponent(\"all\", true);", false );
   Console->evaluate( "allowWeapon(\"all\", true);", false );
   Console->setIntVariable( "$server::TechLevelLimit", 0 );
   Console->setIntVariable( "$server::FragLimit", 0 );
   Console->setIntVariable( "$server::TimeLimit", 0 );
   Console->setIntVariable( "$server::MassLimit", 0 );
   Console->setIntVariable( "$server::TeamMassLimit", 0 );
   Console->setIntVariable( "$server::CombatValueLimit", 0 );
   Console->setIntVariable( "$server::TeamCombatValueLimit", 0 );
   Console->setVariable( "$server::Password", "" );
   Console->setBoolVariable( "$server::DropInProgress", true );
   Console->setBoolVariable( "$server::AllowTeamRed", true );
   Console->setBoolVariable( "$server::AllowTeamBlue", true );
   Console->setBoolVariable( "$server::AllowTeamYellow", true );
   Console->setBoolVariable( "$server::AllowTeamPurple", true );
   Console->setBoolVariable( "$server::TeamPlay", true );
   Int32 team = tagStringToMask( gCampaignRoster.campaign->playerTeam, 0 );
   Console->setIntVariable( "$client::Team", team );
   Console->setVariable( "$client::Name", gCampaignRoster.player.name ? gCampaignRoster.player.name : "" );
   Console->setVariable( "$client::SquadName", gCampaignRoster.squadName ? gCampaignRoster.squadName : "" );
   Console->getBoolVariable( "$client::autoDrop", true );
   Console->setVariable( "$client::Vehicle", "" );
   Console->evaluate( "guiLoad(\"Loading.gui\");" );
   forceRenderSingleFrame();
   SimGui::HudManager::setViewportFlags( false, false );
   gSPMainFirstEntry = 1;
   gCampaignScreenRoster.copyFrom( &gCampaignRoster );
   Console->setVariable( "$Gui::OnSimExit", "deleteServer();" );
   Console->evaluate( "newServer();", false );
   Console->evaluate( "focusServer();", false );
   Console->evaluate( "initializeServer();", false );
   SimManager *server = SimGame::get()->getManager( SimGame::SERVER );
   Console->evaluate( "newObject( serverDelegate, ESCSDelegate, true, \"LOOPBACK\", 0);", false );
   ESCSDelegate *serverCSDelegate = dynamic_cast<ESCSDelegate *>( server->findObject( "serverDelegate" ) );
   Console->evaluate( "newObject( \"\", ChatDispatcher);", false );
   Console->evaluatef( "loadMission(%s);", gCampaignRoster.campaign->curMission );
   Console->evaluate( "focusClient();", false );
   Console->evaluate( "connect(LOOPBACK);" );
}

// The screen's buttons.  Briefing shows the briefing panel; the pilot portrait and the squad logo show squad statistics; start checks that
// the squad's members and vehicles agree, then asks to record the game (or starts the mission at once); the back button leaves for the
// main menu, or, with a campaign under way, asks to confirm.  Everything else goes to the base class.
//@WRITTEN 0x00542064 SimGui::SPMainDelegate::onMessage
DWORD SPMainDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgLoadGameCancelled:
         Console->setBoolVariable( "$Gui::LoadGame", false );
         setShellMusicMode( false );
         m_canvas->onMessage( 0, IDGUI_SAVELOAD );
         break;
      case MsgPilot:
      {
         applyValueToTaggedControls( TagStatisticsPanel );
         ActiveCtrl *action = dynamic_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagStatisticsAction ) );
         if( action )
            action->onAction();
         break;
      }
      case MsgSquad:
      {
         Control *ctrl;
         applyValueToTaggedControls( TagStatisticsPanel );
         ctrl = m_canvas->getContentControl()->findControlWithTag( TagStatisticsPanel );
         if( ctrl )
            ctrl->onMessage( this, IDSMC_BTN_SQ_STATISTICS );
         ctrl = m_canvas->getContentControl()->findControlWithTag( TagStatisticsAction );
         ctrl->messageSiblings( SPMAIN_MSG_SIBLINGS_RELEASED );
         ctrl->onMessage( 0, SPMAIN_MSG_SIBLINGS_RELEASED );
         setShellMusicMode( false );
         ctrl = m_canvas->getContentControl()->findControlWithTag( TagBriefingLabel );
         if( ctrl )
            ctrl->setVisible( false );
         break;
      }
      case MsgBriefing:
      {
         applyValueToTaggedControls( TagBriefingPanel );
         Control *start = m_canvas->getContentControl()->findControlWithTag( TagStartLabel );
         gSPMainStartVisible = 0;
         if( start )
            start->setVisible( true );
         Control *briefing = m_canvas->getContentControl()->findControlWithTag( TagBriefingLabel );
         if( briefing )
            briefing->setVisible( true );
         break;
      }
      case MsgStart:
      {
         for( Int32 i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
         {
            if( gCampaignRoster.pilots[ i ] && !gCampaignRoster.vehicles[ i ].length )
            {
               Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( manager, IDSTR_SP_ERROR_VEH ) );
               m_canvas->onMessage( this, IDDLG_SP_ERROR );
               return 0;
            }
            if( gCampaignRoster.vehicles[ i ].length && !gCampaignRoster.pilots[ i ] )
            {
               Console->setVariable( "$Dlg::Error", SimTagDictionary::getString( manager, IDSTR_SP_ERROR_PILOT ) );
               m_canvas->onMessage( this, IDDLG_SP_ERROR );
               return 0;
            }
         }
         if( Console->getBoolVariable( "$Pref::PromptToRecord", false ) )
            Console->evaluate( "GuiPushDialog(simCanvas, \"SPRecord.dlg\");", false );
         else
         {
            setShellMusicMode( true );
            applyDefaultServerRules();
         }
         return 0;
      }
      case MsgBackToShell:
         SimGui::HudManager::setViewportFlags( false, false );
         if( gCampaignRoster.dirty )
         {
            Console->setBoolVariable( "$Gui::ExitDlgSet", true );
            m_canvas->onMessage( this, IDDLG_SP_EXIT );
         }
         else
         {
            setShellMusicMode( false );
            loadMainMenu();
         }
         return 0;
      case MsgShellMusicOff:
         setShellMusicMode( false );
         break;
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x00542378 playPreDebriefCinematic
void playPreDebriefCinematic( SimManager *manager, SimGui::Canvas *canvas )
{
   char path[ 256 ];
   loadModule( gCampaignRoster.campaign->campaignDirectory );
   if( !( gCampaignRoster.campaign->curMission && *gCampaignRoster.campaign->curMission ) )
   {
      if( gCampaignRoster.campaign->campaignEndSmk && *gCampaignRoster.campaign->campaignEndSmk )
      {
         stopCurrentSfx();
         gCampaignRoster.campaign->cinematicSmk = gCampaignRoster.campaign->campaignEndSmk;
         canvas->onMessage( 0, IDGUI_SMKCIN );
      }
      else
         canvas->onMessage( 0, IDGUI_MAIN_MENU );
   }
   else if( gCampaignRoster.campaign->cinematicRec && *gCampaignRoster.campaign->cinematicRec )
   {
      SimGui::HudManager::setViewportFlags( true, false );
      SimResource::get( manager )->getFullPath( gCampaignRoster.campaign->cinematicRec, path );
      stopCurrentSfx();
      Console->setBoolVariable( CAMPAIGN_PRE_DEBRIEF_FLAG, false );
      Console->setVariable( CAMPAIGN_TEMP_VARIABLE, path );
      Console->evaluate( CAMPAIGN_PLAY_DEMO_SCRIPT, true, NULL, 0 );
   }
   else
   {
      canvas->onMessage( 0, gCampaignRoster.campaign->scrambleNextMission ? IDGUI_SCRAMBLE : IDGUI_SP_MAIN );
   }
}


// Loading the mission on entry (a campaign is loaded, the screen is not auto-created): the mission variables published, the mission script
// executed, the briefing read, the squad's vehicles found, the scanX and encyclopedia files of the campaign loaded.
//@WRITTEN 0x005424a4 SimGui::SPMainDelegate::onGainDelegation
void SPMainDelegate::onGainDelegation()
{
   char path[ 256 ];
   Console->evaluate( "clientCursorOn();", false );
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return;
   if( !gCampaignRoster.saveGameLoaded )
      return;
   gCampaignRoster.publishMissionVariables();
   Console->printf( "loading mission: %s", gCampaignRoster.campaign->curMission );
   Console->setVariable( "$temp", gCampaignRoster.campaign->curMission );
   Console->evaluate( "exec($temp);" );
   loadMissionBrief();
   if( gCampaignRoster.unidentifiedRosterFlag && !gCampaignRoster.vehicles[ 0 ].data )
   {
      gCampaignRoster.findVehicleResources( manager, 0 );
      gCampaignRoster.unidentifiedRosterFlag = 0;
   }
   if( gSsCampaignNewsStale )              // stable build: the last campaign's news may still be loaded
   {
      flushScanX();
      flushEncyclopedia();
      gSsCampaignNewsStale = false;
   }
#line 352
   Console->printf( "loading scanX: %s", gCampaignRoster.campaign->scanX );
   SimResource::get( manager )->getFullPath( gCampaignRoster.campaign->scanX, path );
   loadScanXFile( path );
   SimResource::get( manager )->getFullPath( gCampaignRoster.campaign->encyclopedia, path );
   Console->printf( "loading encyclopedia: %s", gCampaignRoster.campaign->encyclopedia );
   loadEncyclopediaFile( path );
   resetLoadingScreenState();
   reloadVehicleDefIfChanged();
}

//@WRITTEN 0x00542624 SimGui::SPMainDelegate::onLoseDelegation
void SPMainDelegate::onLoseDelegation()
{
   m_canvas->setHelpCtrl( 0 );
}

// The last line on the loading screen's list; NULL when it is empty.
static inline const char *lastLoadingScreenLine()
{
   return gCampaignRoster.stringEntries.size() ? gCampaignRoster.stringEntries[ gCampaignRoster.stringEntries.size() - 1 ] : 0;
}

// The mission's name goes on the loading screen's list of lines once: when it is not the last line already.
//@WRITTEN 0x00542630 SimGui::SPMainDelegate::resetLoadingScreenState
void SPMainDelegate::resetLoadingScreenState()
{
   // Stable build (memstar ExeFixes.cpp "Null pointer catchers for undefined campaign maps", 1.004 0x544b9e): a campaign
   // mission that names no mission brief leaves gSsCurrentMissionBrief 0; the brief's title was read through it.
   if( !gSsCurrentMissionBrief )
      return;
#line 378
   if( lastLoadingScreenLine() )
   {
      if( strcmp( lastLoadingScreenLine(), gSsCurrentMissionBrief->title ) )
         gCampaignRoster.appendLoadingScreenLine( gSsCurrentMissionBrief );
   }
   else
      gCampaignRoster.appendLoadingScreenLine( gSsCurrentMissionBrief );
}

// A different planet than the one the campaign last loaded: its vehicle definitions and inventory are loaded.
//@WRITTEN 0x005426b8 SimGui::SPMainDelegate::reloadVehicleDefIfChanged
void SPMainDelegate::reloadVehicleDefIfChanged()
{
   // Stable build (memstar ExeFixes.cpp, 1.004 0x544bf8): the brief's planet was read through a 0 gSsCurrentMissionBrief.
   if( !gSsCurrentMissionBrief )
      return;
#line 391
   const char *loaded = gCampaignRoster.campaign->loadedPlanet;
   if( loaded )
   {
      if( loaded != gSsCurrentMissionBrief->planet )
         loadVehicleDefWithInventory( loaded, gSsCurrentMissionBrief->planet );
   }
   gCampaignRoster.campaign->loadedPlanet = gSsCurrentMissionBrief->planet;
}

// A different planet than the one the campaign last loaded: the squad's records are marked on the new planet's quota record, and the
// inventory of every vehicle the squad flies (the chassis, its components and its weapons, counted from the stored vehicle files)
// is raised into the campaign's stash record, and into the planet's chassis quota for the vehicles beyond what the stash held.
//@WRITTEN 0x005426f0 SimGui::SPMainDelegate::loadVehicleDefWithInventory
void SPMainDelegate::loadVehicleDefWithInventory( const char *oldPlanet, const char *newPlanet )
{
   oldPlanet;
   SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( newPlanet );
   SaveGame::Inventory *stash = &gCampaignRoster.stashVehicleQuota;
   SaveGame::Inventory counted;
   counted.clearQuotas();

   for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
   {
      if( slot == SS_CAMPAIGN_PLAYER_SLOT )
         continue;
      else if( gCampaignRoster.pilots[ slot ] )
      {
         Int32 id = gCampaignRoster.findRecordIdByName( gCampaignRoster.pilots[ slot ]->name );
         planet->m_quotaFlags[ id ] = 1;
      }
   }

   for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
   {
      SSCampaignVehicleSnapshot &snapshot = gCampaignRoster.vehicles[ slot ];
      if( snapshot.length <= 0 || !snapshot.data )
         continue;
      Vehicle *vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( snapshot.length, snapshot.data ) );
      counted.m_chassisQuota[ vehicle->definitionId ]++;
      VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
      Int32 mountCount = definition->mountPointDefinitions.size();
      for( Int32 mount = 0; mount < mountCount; mount++ )
      {
         SSComponent *component = findRegistryEntryByKey( vehicle->mountState.mountCodes[ mount ] );
         if( component )
            counted.m_componentQuota[ component->key ]++;
      }
      SSMountTypeList weapons = vehicle->weaponArray->typeList;
      for( Int32 i = 0; i < weapons.bytes[ 0 ]; i++ )
      {
         int type = weapons.bytes[ 1 + i ];
         if( type )
            counted.m_weaponQuota[ type ]++;
      }
      delete vehicle;
   }

   for( Int32 i = 0; i < 0x400; i++ )
      if( counted.m_componentQuota[ i ] > stash->m_componentQuota[ i ] )
         stash->m_componentQuota[ i ] = counted.m_componentQuota[ i ];
   Int32 have;
   for( Int32 i = 0; i < 0x100; i++ )
      if( ( have = counted.m_weaponQuota[ i ] ) > stash->m_weaponQuota[ i ] )
         stash->m_weaponQuota[ i ] = have;
   for( Int32 i = 0; i < 0x40; i++ )
   {
      counted.m_chassisQuota[ i ] -= stash->m_chassisQuota[ i ];
      if( planet->m_chassisQuota[ i ] < counted.m_chassisQuota[ i ] )
         planet->m_chassisQuota[ i ] = counted.m_chassisQuota[ i ];
   }
}

// The screen's controls are filled in when its content arrives.  The scramble screen only picks the picture, palette and button frames
// of the player's race.  SPMain builds the help control over the text format, shows the statistics panel (and the start button after
// the first visit), sets the mission's one-line description, focuses the squad logo and presses it, then fills the portrait, squad
// logo and name, pilot name and rank and the campaign's tech level.
// `root` and `hc` in the scramble block are never used: the original's frame has an 8-byte home there (between
// oldGui's and human's) that no instruction touches, and only declarations nothing mentions give it.  Tribes'
// delegates carry such leftovers (`SimGui::Canvas *root;`); their names here are a guess (maintainer's ruling, 2026-12-09).
//@WRITTEN 0x005428dc SimGui::SPMainDelegate::onNewContentControl
void SPMainDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   startShellMusic();
   if( !newGui )
      return;
   DustManager *effects = resolveEffectSubsystem( manager );
   if( effects )
      effects->releaseAllPooledEffects();
   GuiButton *button;
   if( m_scramble )
   {
      setShellMusicMode( true );
      Canvas *root;
      HelpCtrl *hc;
      bool human = !strcmp( gCampaignRoster.campaign->playerRace, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) );
      if( newGui->getTag() == IDGUI_SCRAMBLE )
      {
         BitmapCtrl *picture = dynamic_cast<BitmapCtrl *>( newGui );
         if( picture )
            picture->setBitmap( SimTagDictionary::getString( human ? IDBMP_CYBRID_SCRAMBLE : IDBMP_HUMAN_SCRAMBLE ) );
      }
      m_palette = SimResource::loadByTag( manager, human ? IDPAL_CYBRID_SCRAMBLE : IDPAL_HUMAN_SCRAMBLE, true );
      GuiPaletteCtrl::applyPalette( m_canvas, m_palette );
      button = dynamic_cast<GuiButton *>( newGui->findControlWithTag( TagStartLabel ) );
      if( button )
         button->setBitmapArrayFromTag( human ? IDPBA_CS_BTN_START : IDPBA_HS_BTN_START );
      button = dynamic_cast<GuiButton *>( newGui->findControlWithTag( IDSCB_EXIT ) );
      if( button )
         button->setBitmapArrayFromTag( human ? IDPBA_CS_BTN_EXIT : IDPBA_HS_BTN_EXIT );
      return;
   }
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      GuiTextFormat *format = dynamic_cast<GuiTextFormat *>( newGui->findControlWithTag( TagHelpText ) );
      if( format )
      {
         GuiSPHelpCtrl *help = new GuiSPHelpCtrl;
         help->setTextControl( format );
         m_canvas->setHelpCtrl( help );
      }
   }
   applyValueToTaggedControls( TagStatisticsPanel );
   if( gSPMainFirstEntry )
   {
      gSPMainFirstEntry = 0;
      gSPMainStartVisible = 1;
   }
   newGui->findControlWithTag( TagStartLabel )->setVisible( gSPMainStartVisible == 0 );
   if( gSsCurrentMissionBrief )
   {
      GuiTextWrap *description = dynamic_cast<GuiTextWrap *>( newGui->findControlWithTag( TagMissionDescription ) );
      description->setText( gSsCurrentMissionBrief->shortDesc );
      description->setHelpTag( IDHELP_SP_MISSION_BRIEF );
   }
   m_canvas->rebuildTabList();
   Control *logo = newGui->findControlWithTag( MsgSquad );
   if( logo )
   {
      m_canvas->makeFirstResponder( logo );
      onMessage( this, MsgSquad );
   }
   BitmapCtrl *portrait = dynamic_cast<BitmapCtrl *>( newGui->findControlWithTag( MsgPilot ) );
   if( portrait )
      portrait->setBitmap( gCampaignRoster.player.headMedia );
   button = dynamic_cast<GuiButton *>( newGui->findControlWithTag( MsgSquad ) );
   if( button )
      button->setControlBitmapAndRect( gCampaignRoster.squadLogoPath, Point2I( 7, 4 ), Point2I( 6, 7 ) );
   SimpleText *squadName = dynamic_cast<SimpleText *>( newGui->findControlWithTag( TagSquadName ) );
   squadName->setText( gCampaignRoster.squadName );
   TextWrap *pilotName = dynamic_cast<TextWrap *>( newGui->findControlWithTag( TagPilotName ) );
   if( pilotName )
   {
      pilotName->position.y = 0x7a;
      pilotName->extent.y = 0x2a;
      pilotName->setText( gCampaignRoster.player.name );
      if( pilotName->getMinYExtent() < pilotName->extent.y )
         pilotName->position.y += ( pilotName->extent.y - pilotName->getMinYExtent() ) >> 1;
   }
   SimpleText *rank = static_cast<SimpleText *>( newGui->findControlWithTag( TagPilotRank ) );
   if( rank )
      rank->setText( gCampaignRoster.player.pilotRankLabel() );
   SimpleText *techLevel = static_cast<SimpleText *>( newGui->findControlWithTag( TagTechLevel ) );
   if( techLevel )
   {
      char text[ 128 ];
      sprintf( text, "%d", gCampaignRoster.campaign->techLevel );
      techLevel->setText( text );
   }
}

// Scramble screen only: the dialogs the screen pushes carry a picture of the player's race.
//@WRITTEN 0x00542e70 SimGui::SPMainDelegate::onDialogPush
void SPMainDelegate::onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message )
{
   if( !m_scramble )
      return;
   bool human = !strcmp( gCampaignRoster.campaign->playerRace, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) );
   switch( dialogGui->getTag() )
   {
      case IDDLG_SP_EXIT:
      {
         BitmapCtrl *picture = dynamic_cast<BitmapCtrl *>( dialogGui->findControlWithTag( IDSPU_BITMAP ) );
         if( picture )
         {
            picture->position.set( 0xb4, 0x97 );
            picture->extent.y += 10;
            picture->setBitmap( SimTagDictionary::getString( human ? IDBMP_CS_POPUP : IDBMP_HS_POPUP ) );
         }
         break;
      }
      case IDDLG_SP_RECORD:
      {
         BitmapCtrl *picture = dynamic_cast<BitmapCtrl *>( dialogGui->findControlWithTag( IDSPU_BITMAP ) );
         if( picture )
            picture->setBitmap( SimTagDictionary::getString( human ? IDBMP_CS_POPUP_WIDE : IDBMP_HS_POPUP_WIDE ) );
         break;
      }
   }
}

// The exit dialog: closing the record prompt starts the mission (once), answering the abort dialog with its YES leaves for the main menu.
//@WRITTEN 0x00542f94 SimGui::SPMainDelegate::onDialogPop
Int32 SPMainDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   switch( dialogGui->getTag() )
   {
      case IDDLG_SP_RECORD:
         if( !Console->getBoolVariable( "$Gui::PromptedForRecord", false ) )
         {
            Console->setBoolVariable( "$Gui::PromptedForRecord", true );
            applyDefaultServerRules();
         }
         break;
      case IDDLG_SP_EXIT:
         if( message == IDDLG_OK )
         {
            if( Console->getBoolVariable( "$Gui::ExitDlgSet", false ) )
            {
               Console->setBoolVariable( "$Gui::ExitDlgSet", false );
               setShellMusicMode( false );
               loadMainMenu();
            }
         }
         break;
   }
   return 0;
}

// Back to the main menu: the campaign's scanX, encyclopedia and briefing are flushed, the campaign record cleared.
//@WRITTEN 0x0054301c SimGui::SPMainDelegate::loadMainMenu
void SPMainDelegate::loadMainMenu()
{
   flushScanX();
   flushEncyclopedia();
   flushMissionBrief();
   gSPMainFirstEntry = 1;
   gCampaignRoster.clear();
   Console->evaluate( "guiLoad(\"MainMenu.gui\");", false );
}

} // namespace SimGui

// The persistent tags of SPMainDelegate ('DGss') and ScrambleDelegate ('DGsb') are registered in ssDelegateRegistrations.cpp, as the
// original game does.
