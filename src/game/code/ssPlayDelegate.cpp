
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <playDelegate.h>
#include <grdFile.h>              // the pool starts .sae .dtb .dtf

#include <ssActionCoordinator.h>
#include <ssCampaignSquadState.h>
#include <ssHudManager.h>
#include <ssMissionVolumes.h>
#include <esPalette.h>
#include <PlayerManager.h>
#include <simGame.h>
#include <ssHudControls.h>
#include <ssMissionBriefState.h>
#include <ssDynamicDataCollections.h>

bool gSSSimGuiFirstPreRender = false;
float gSSSimGuiLastCursorTime = 0.0f;

void saveMapViewPrefs();

namespace SimGui
{

//@WRITTEN 0x0053da3c SimGui::PlayDelegate::PlayDelegate
PlayDelegate::PlayDelegate()
{
}

//@WRITTEN 0x0053da74 SimGui::PlayDelegate::onMessage
DWORD PlayDelegate::onMessage( SimObject *sender, DWORD msg )
{
   return Responder::onMessage( sender, msg );
}

//@ 0x0053da80
bool PlayDelegate::onAdd()
{
   if (!Parent::onAdd())
      return false;

   // The canvas is found by name with findObject.  No null test on the manager, and the
   // base-to-Canvas step is a static cast.
   m_canvas = static_cast<Canvas *>(manager->findObject("simCanvas"));

   m_canvas->captureAllInputs(false);

   if (Console->getBoolVariable("$Gui::RebuildMap", false))
   {
      ::saveMapViewPrefs();
      Console->setBoolVariable("$Gui::RebuildMap", false);
   }

   m_actionMap = SimResource::get(manager)->load("gameActions.sae", true);

   {
      findHudObject( manager )->beginFade( ColorF( 0.0f, 0.0f, 0.0f ), 2, 0.0f );
      gSSSimGuiFirstPreRender = 1;
   }


   return true;
}

//@WRITTEN 0x0053db7c SimGui::PlayDelegate::preRender
void PlayDelegate::preRender()
{
   if (gSSSimGuiFirstPreRender) {
      ESPalette *palette = static_cast<ESPalette *>(manager->findObject(SS_WORLD_PALETTE_OBJECT_ID));
      if (palette)
         palette->applyOwnPaletteToWorld();
      HudPalModCtrl *hudPalette = static_cast<HudPalModCtrl *>(manager->findObject(SS_HUD_PALETTE_CONTROL_OBJECT_ID));
      if (hudPalette)
         hudPalette->applyPalette(hudPalette->m_paletteIndex);
      if (!SimGame::isPlayback) {
         Console->evaluate("focusServer();", false, 0, 0);
         Console->evaluate("onCinematicStart();", false, 0, 0);
         Console->evaluate("focusClient();", false, 0, 0);
      }
      gSSSimGuiFirstPreRender = 0;
   }
}

// the canvas takes all input again when the play screen goes.
//@ 0x0053dc10
void PlayDelegate::onRemove()
{
   m_canvas->captureAllInputs(true);
   Parent::onRemove();
}

// nothing of the play screen's own; the event goes to the parent's.
//@ 0x0053dc20
bool PlayDelegate::processEvent(const SimEvent *event)
{
   return Parent::processEvent(event);
}

// The cursor / mission-dialog refresh, run on a MissionEndNotifyEvent (PlayerManager::processEvent)
// and by the shell key handler.  Not while a demo plays; once per simulation time (the
// time is stored through before the HUD test, so a missing HUD still consumes the tick); with a
// dialog open the canvas gets the dialog-close message unless that dialog is the exit one; otherwise a visible HUD
// cursor is hidden, and with no cursor to hide the exit dialog is pushed (with $Dlg::Exit set from the mission
// objectives when a saved game is loaded).
//@WRITTEN 0x0053dc28 SimGui::PlayDelegate::updateCursorAndMissionDialogs
void PlayDelegate::updateCursorAndMissionDialogs()
{
   if( Console->getBoolVariable( "$Gui::PlayingDemo", false ) )
      return;

   HudManager *hud = dynamic_cast<HudManager *>( manager->findObject( HudManagerId ) );

   if( manager->getCurrentTime() == gSSSimGuiLastCursorTime )
      return;
   gSSSimGuiLastCursorTime = manager->getCurrentTime();
   if( hud == 0 )
      return;

   if( m_canvas->getTopDialog() )
   {
      if( m_canvas->getTopDialog()->getTag() == IDDLG_FORCE_EXIT )
         return;
      m_canvas->onMessage( this, IDDLG_CANCEL );
      return;
   }

   if( hud->m_cursorVisible )
   {
      hud->setClientCursorVisible( 0 );
      return;
   }

   if( gCampaignRoster.saveGameLoaded )
   {
      if( stricmp( Console->evaluate( "missionObjStatus();", true, 0, 0 ), "ALL_COMPLETED" ) == 0 )
         Console->setVariable( "$Dlg::Exit", SimTagDictionary::getString( IDSTR_EXIT_SUCCESS ) );
      else
         Console->setVariable( "$Dlg::Exit", SimTagDictionary::getString( IDSTR_EXIT_FAIL ) );
   }
   Console->evaluate( "GuiPushDialog(simCanvas,\"Exit.dlg\");", false, 0, 0 );
}

// 211 bytes.  Escape only refreshes the cursor and the mission dialogs.  Any other key
// is looked up in the action map (as a keyboard make event with the key's modifiers); the chat, scoreboard and preference
// actions are handed to the action coordinator at once, before the responder chain sees the key.
//@WRITTEN 0x0053dd78 SimGui::PlayDelegate::onKeyDown
void PlayDelegate::onKeyDown( const Event &event )
{
   if( event.diKeyCode == DIK_ESCAPE )
   {
      updateCursorAndMissionDialogs();
      return;
   }

   SimInputEvent input;
   input.deviceType = SI_KEYBOARD;
   input.deviceInst = 0;
   input.action     = SI_MAKE;
   input.objType    = SI_KEY;
   input.objInst    = event.diKeyCode;
   input.ascii      = event.ascii;
   input.modifier   = event.modifier;
   SimActionMap::Node *match = m_actionMap->findMatch( &input, false );
   if( match )
   {
      switch( match->action.action )
      {
         case IDACTION_TELL_TARGET:
         case IDACTION_TELL_TEAM:
         case IDACTION_TELL_ALL:
         case IDACTION_TOGGLE_SCOREBOARD:
         case IDACTION_TOGGLE_PREF_CONFIG:
            findHudObject( manager )->processEvent( &match->action );
      }
   }
   Parent::onKeyDown( event );
}

//@WRITTEN 0x0053de48 SimGui::PlayDelegate::onDialogPush
void PlayDelegate::onDialogPush( Control *, Control *, Int32 )
{
   HudManager *hud = dynamic_cast<HudManager *>(
      manager->findObject( (SimObjectId) HudManagerId ) );
   if( hud )
      hud->setClientCursorVisible( 0 );
   Console->evaluate( "clientCursorOn();", true, 0, 0 );
}

//@WRITTEN 0x0053dea4 SimGui::PlayDelegate::onDialogPop
Int32 PlayDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   enum
   {
      ExitMissionDialogTag = IDDLG_EXIT,
      ConfirmYesMessage    = IDDLG_OK
   };

   if( m_canvas->getNumDialogs() == 1 )
      Console->evaluate( "clientCursorOff();", false, 0, 0 );

   if( dialogGui->getTag() == ExitMissionDialogTag && message == ConfirmYesMessage )
      getSimCanvas( false );

   return 0;
}

// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

}

// The subtype-13 canvas reset.  Always: input capture on, the shell script, the
// epoch bumped, the abort flag cleared.  With a saved game loaded: the squad is read back, the loading screen goes up and,
// when asked, both campaign rosters and the mission caches are flushed.
//@WRITTEN 0x0053defc getSimCanvas
void getSimCanvas( bool flushCampaign )
{
   SimManager *manager = SimGame::get()->getManager( SimGame::CLIENT );
   SimGui::Canvas *canvas = dynamic_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   canvas->captureAllInputs( true );
   Console->evaluate( "GoToShellRes();", false );
   gSsCanvasEpoch++;
   Console->setBoolVariable( "$Gui::AbortCampaign", false );

   if( gCampaignRoster.saveGameLoaded )
   {
      pruneDeadSquadPlayers();
      Console->evaluate( "guiLoad(\"Loading.gui\");", false );
      if( flushCampaign )
      {
         Console->setBoolVariable( "$Gui::AbortCampaign", true );
         Console->setBoolVariable( "$Gui::ServerCreated", true );
         flushScanX();
         flushEncyclopedia();
         flushMissionBrief();
         resolveCurrentMissionPath( manager );
         gCampaignRoster.clear();
         gCampaignScreenRoster.clear();
      }
   }
   Console->evaluate( Console->getVariable( "$Gui::OnSimExit" ), false );
}

void stopCurrentSfx();

//@ 0x0053e00c
void SimGui::PlayDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   stopCurrentSfx();
   PlayerManager::get( manager )->shellLatch = false;
   ActionCoordinator *coordinator = findHudObject( manager );
   if( coordinator )
      coordinator->mapDefaultBindings();
   if( newGui == NULL )
      return;
   newGui->setUpdate();
}
