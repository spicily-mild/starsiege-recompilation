#include <simTerrain.h>           // the terrain resource types: their ".dtb" and ".dtf" lead the string pool
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>

#include <simGame.h>
#include <soundFX.h>
#include <netCSDelegate.h>
#include <FearPlayerPSC.h>
#include <ssChatFlood.h>
#include <joinEvents.h>
#include <simCameraOrbit.h>
#include <simCameraEasy.h>
#include <ssActionCoordinator.h>
#include <playDelegate.h>
#include <hudTimerEvent.h>
#include <dropPod.h>
#include <cameraEvents.h>
#include <ssHudManager.h>
#include <hudMtrChatRecieve.h>
#include <ssVehicleClass.h>
#include <editCamera.h>
#include <simCameraSpline.h>
#include <simCameraFly.h>
#if STARSIEGE_VERSION >= 1004
#include <chatScheduler.h>
#endif


class Vehicle;


// The lag-indicator visibility test, in seconds.
#define SS_AC_LAG_INDICATOR_SILENCE_THRESHOLD 0.75f

enum
{

   SS_AC_IDGUI_PLAY                    = IDGUI_PLAY,   // 100003 'Play.gui'
   SS_AC_IDGUI_WAIT_ROOM               = IDGUI_WAIT_ROOM,   // 100019 'WaitRoom.gui'
   SS_AC_IDGUI_MAP_VIEW                = IDGUI_MAP_VIEW,   // 100031 'MapView.gui'
   SS_AC_IDGUI_INPUT_CONFIG            = IDGUI_INPUT_CONFIG,   // 100032 'InputConfig.gui'
   SS_AC_IDBMP_LOADING                 = IDBMP_LOADING,   // 160044 'loadConnect.bmp'
   SS_AC_IDDLG_CANCEL                  = IDDLG_CANCEL,   // 110002
   SS_AC_IDDLG_SCORE_BOARD             = IDDLG_SCORE_BOARD,   // 110010 'ScoreBoard.dlg'
   SS_AC_IDDLG_CHAT                    = IDDLG_CHAT,   // 110011 'Chat.dlg'
   SS_AC_IDDLG_HUD_OBJECTIVES          = IDDLG_HUD_OBJECTIVES,   // 110017 'HudObjectives.dlg'
   SS_AC_IDHUD_SIM_PREF                = IDHUD_SIM_PREF,   // 140209 'sim preferences'
   SS_AC_IDSTR_TELL_TARGET             = IDSTR_TELL_TARGET,   // 130170
   SS_AC_IDSTR_TELL_TEAM               = IDSTR_TELL_TEAM,   // 130171
   SS_AC_IDSTR_TELL_ALL                = IDSTR_TELL_ALL,   // 130172
   SS_AC_IDSTR_MUTE_CHAT_FLOODING      = IDSTR_MUTE_CHAT_FLOODING,   // 130866
   SS_AC_IDSFX_NO_TARGET               = IDSFX_NO_TARGET    // 460513
};

enum
{
   SS_AC_HUD_TIMER_EVENT     = 0x46a,
   SS_AC_DROP_POD_PARAM      = 0x470,
   SS_AC_CAMERA_LOCK_FOCUS   = 0x475
};

static inline bool acPlayerLive( Vehicle *v )
{
   return v->destructionState == 0 && v->previewMode == 0;
}

bool ActionCoordinator::consoleEnabled;

#if STARSIEGE_VERSION >= 1004
inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}
#endif

//@WRITTEN 0x0045a50c findHudObject
ActionCoordinator *findHudObject( SimManager *manager )
{
   return (ActionCoordinator *) manager->findObject( ActionCoordinatorId );
}


// Members first (the fade's startTime, the Vector with block size 5, the Resource), then the
// body's stores in order.  1.004 leaves the fade's mode and duration unwritten.
//@WRITTEN 0x0045a518 ActionCoordinator::ActionCoordinator
ActionCoordinator::ActionCoordinator()
{
   id               = ActionCoordinatorId;
   respawnArmed     = 0;
   active           = 0;
   consoleEnabled   = false;
   fadeKey          = 0;
   lagSource        = 0;
   fade.color       = ColorF( 0.0f, 0.0f, 0.0f );
   chatPenaltyStart = 0;
   // stable build: refreshCanvasGeometry reads the fade at every camera query, also before the first play screen writes
   // it; a left-over value but 0 and 1 blackened the screen and held it.
   fade.mode        = 0;            // no fade
   fade.duration    = 0.0f;
   orbitActionMapActive = 0;       // the orbit camera's label reads it, which in a recording can be before any action map is loaded
#line 99
}

//@WRITTEN 0x0045a5a0 ActionCoordinator::onAdd
bool ActionCoordinator::onAdd()
{
   return Parent::onAdd();
}

//---------------------------------------------------------------------------------------------
// Static: the flag, then one of two scripts (echo on).  One caller, a GUI onAction
//@WRITTEN 0x0045a5a8 ActionCoordinator::setConsoleEnabled
void ActionCoordinator::setConsoleEnabled( bool enable )
{
   consoleEnabled = enable;
   if( consoleEnabled )
      Console->evaluate( "Console::enable(true);", true, 0, 0 );
   else
      Console->evaluate( "Console::enable(false);", true, 0, 0 );
}

//---------------------------------------------------------------------------------------------
// The parent is not called.
//@WRITTEN 0x0045a5e0 ActionCoordinator::onDeleteNotify
void ActionCoordinator::onDeleteNotify( SimObject *object )
{
   if( object == lagSource )
      lagSource = 0;
}

//---------------------------------------------------------------------------------------------
// No caller by xref.
//@WRITTEN 0x0045a5f4 ActionCoordinator::clearRespawnArmed
void ActionCoordinator::clearRespawnArmed()
{
   respawnArmed = 0;
}

//---------------------------------------------------------------------------------------------
// Connection accepted / demo started: active; the HUD layout
// object 0x27b loaded from hudLayout.prf (or defaulted) when missing; and, unless this is demo
// playback or the connection is the local loopback, the lag timer started on the CSDelegate.
//@WRITTEN 0x0045a5fc ActionCoordinator::activate
void ActionCoordinator::activate()
{
   active = 1;

   Hud::HudLayout *layout =
      static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutId ) );
   if( !layout )
   {
      FileRStream stream;
      if( stream.open( "hudLayout.prf" ) )
      {
         layout = new Hud::HudLayout;
         layout->read( stream, 0, 0 );
         stream.close();
         manager->addObject( layout );
      }
      else
         layout = Hud::getOrCreateHudLayoutDefaults( manager );
      manager->assignId( layout, HudLayoutId );
   }

   if( ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssIsPlaybackView() )
      return;

   Net::CSDelegate *csd = (Net::CSDelegate *) manager->findObject( SimCSDelegateId );
   if( strcmp( csd->getConnectionString( ServerManagerId ), "LOOPBACK" ) != 0 )
   {
      lagSource = csd;
      deleteNotify( csd );
      SimMessageEvent::post( this, manager->getCurrentTime() + 0.375f, MessageLagCheck );
   }
}

//---------------------------------------------------------------------------------------------
// Disconnect: inactive, gameActions popped, the HUD manager
// told, the HUD layout written back to hudLayout.prf, the lag timer's source dropped.
//@WRITTEN 0x0045a7b8 ActionCoordinator::deactivate
void ActionCoordinator::deactivate()
{
   active = 0;
   popActionMap();

   SimGui::HudManager *hud =
      dynamic_cast<SimGui::HudManager *>( manager->findObject( HudManagerId ) );
   if( hud )
      hud->eventSetNotifiedRefs( 0 );

   Hud::HudLayout *layout =
      static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutId ) );
   if( layout )
   {
      FileWStream stream( true );
      stream.open( "hudLayout.prf" );
      layout->write( stream, 0, 0 );
      stream.close();
   }

   lagSource = 0;
}

//---------------------------------------------------------------------------------------------
// THE PLAY.GUI
// Entry.  From the waiting room or the loading screen: Play.gui, sim resolution, the HUD's action map
// and cameras; then the PlayerManager's message 7, the mission editor when enabled on a host, and a
// fade in from black starting 2 s from now (1.2 s long, 3 s with a saved game).
//@WRITTEN 0x0045a860 ActionCoordinator::enterPlayScreen
void ActionCoordinator::enterPlayScreen()
{
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   if( canvas->getContentControl()->getTag() == SS_AC_IDGUI_WAIT_ROOM
    || canvas->getContentControl()->getTag() == SS_AC_IDBMP_LOADING )
   {
   canvas->onMessage( 0, SS_AC_IDGUI_PLAY );
   Console->evaluate( "GoToSimRes();", false, 0, 0 );
   Console->evaluate( "flushTextureCache(simCanvas);", false, 0, 0 );
   Console->evaluate( "clientCursorOff();", true, 0, 0 );

   if( manager->findObject( HudManagerId ) )
   {
      pushActionMap();
      coordinatorDeleteCameras();
      coordinatorCreateCameras();
   }

   // The lookup and the cast are made twice, as in the original.
   if( PlayerManager::get( manager ) )
      SimMessageEvent::post( PlayerManager::get( manager ), 7 );

   if( !gCampaignRoster.saveGameLoaded
    && SimGame::get()->getWorld( SimGame::SERVER )
    && Console->getBoolVariable( "$ME::EnableMissionEditor", false ) )
      Console->evaluate( "exec(\"editor.cs\");", true, 0, 0 );
   }

   fade.mode      = 1;
   fade.color     = ColorF( 0.0f, 0.0f, 0.0f );
   fade.startTime = manager->getCurrentTime() + 2.0f;
   if( !gCampaignRoster.saveGameLoaded )
      fade.duration = 1.2f;
   else
      fade.duration = 3.0f;
}

//---------------------------------------------------------------------------------------------
// Back to the play screen from the waiting room, the loading
// screen, MapView.gui or InputConfig.gui; the camera on the player while the herc lives, else the orbit
// camera; a fade from black (none when $Gui::ResumeNoFade, which is then cleared).
//@WRITTEN 0x0045aa98 ActionCoordinator::returnToPlayScreen
void ActionCoordinator::returnToPlayScreen()
{
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   if( canvas->getContentControl()->getTag() == SS_AC_IDGUI_WAIT_ROOM
    || canvas->getContentControl()->getTag() == SS_AC_IDBMP_LOADING
    || canvas->getContentControl()->getTag() == SS_AC_IDGUI_MAP_VIEW
    || canvas->getContentControl()->getTag() == SS_AC_IDGUI_INPUT_CONFIG )
   {
      canvas->onMessage( 0, SS_AC_IDGUI_PLAY );
      Console->evaluate( "GoToSimRes();", false, 0, 0 );
      Console->evaluate( "flushTextureCache(simCanvas);", false, 0, 0 );
      Console->evaluate( "clientCursorOff();", true, 0, 0 );
   }

   Vehicle *player = findLocalPlayerVehicle( manager );
   if( player && acPlayerLive( player ) )
      Console->evaluate( "focusCamera(\"player\");", true, 0, 0 );
   else
      Console->evaluate( "focusCamera(\"orbitCamera\");", true, 0, 0 );

   if( Console->getBoolVariable( "$Gui::ResumeNoFade", false ) )
   {
      fade.color     = ColorF( 0.0f, 0.0f, 0.0f );
      fade.mode      = 1;
      fade.duration  = 0.0f;
      fade.startTime = 0.0f;
   }
   else
   {
      fade.color     = ColorF( 0.0f, 0.0f, 0.0f );
      fade.mode      = 1;
      fade.duration  = 3.0f;
      fade.startTime = 0.0f;
   }
   Console->setBoolVariable( "$Gui::ResumeNoFade", false );
}

// The local herc died: gameActions are pushed unless demo playback, and the respawn is armed.  The
// playback predicate is written into the `if` in the original branch order (server byte set: push
// at once; else stream mode == playback: skip), so no bool is materialised.  The vehicle both
// callers pass is the parameter and is unread.
//@WRITTEN 0x0045ac54 ActionCoordinator::onPlayerDestroyed
void ActionCoordinator::onPlayerDestroyed( SimObject * )
{
   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( psc->ssIsServer()
    || psc->getOwner()->getStreamMode() != Net::PacketStream::PlaybackMode )
      pushActionMap();
   respawnArmed = 1;
}

//---------------------------------------------------------------------------------------------
// Nothing while inactive; the parent answers only types outside the switch.
// The lag arm stores its flag through the setter: the bool argument is computed in al (a direct
// `m_drawEnabled = silence > threshold` uses cl).
//@WRITTEN 0x0045ac88 ActionCoordinator::processEvent
bool ActionCoordinator::processEvent( const SimEvent *event )
{
   if( !active )
      return false;

   switch( event->type )
   {
      case SimActionEventType:
         return dispatchGameUiCommand( event );

      case FadeEventType:
      {
         const FadeEvent *fadeEvent = (const FadeEvent *) event;
         if( fadeEvent->key == fadeKey )
            fade = fadeEvent->fade;
         break;
      }

      case SimGainFocusEventType:
         pushActionMap();
         break;

      case SimLoseFocusEventType:
         popActionMap();
         break;

      case SimMessageEventType:
         switch( ( (const SimMessageEvent *) event )->message )
         {
            case MessageEnterPlayScreen:
               enterPlayScreen();
               break;

            case MessageLagCheck:
               if( lagSource )
               {
                  const float silence = (float) ( ( GetTickCount()
                       - ( (Net::CSDelegate *) lagSource )->getLastReceivedTick() )
                       * 0.001L );
                  SimGui::HudBitmapCtrl *lagIndicator = static_cast<SimGui::HudBitmapCtrl *>(
                     manager->findObject( LagIndicatorId ) );
                  if( lagIndicator )
                     lagIndicator->setDrawEnabled( silence > SS_AC_LAG_INDICATOR_SILENCE_THRESHOLD );
                  SimMessageEvent::post( this, manager->getCurrentTime() + 0.375f, MessageLagCheck );
               }
               break;
         }
         break;

      case SS_AC_HUD_TIMER_EVENT:
      {
         // Three timers by bit; the first that hudTimerSetState accepts ends the loop.  Both exits
         // answer true.  The event's text, time and direction go to the HUD timer table
         const HudTimerEvent *timer = (const HudTimerEvent *) event;
         Int32 i = 0;
         const Int32 mask = timer->timerMask;
         for( Int32 bit = 1; bit != 8; i++, bit += bit )
         {
            if( mask & bit )
            {
               if( SimGui::hudTimerSetState( manager, i, timer->text,
                                       timer->time, timer->direction ) )
                  break;
            }
         }
         break;
      }

      case SS_AC_DROP_POD_PARAM:
      {
         const DropPodParamEvent *pod = (const DropPodParamEvent *) event;
         gDropPodDefaultDirection = pod->direction;
         gSSDropPodStartDistance      = pod->startDistance;
         gSSDropPodSpeed      = pod->speed;
         gSSDropPodNearRadius      = pod->nearRadius;
         break;
      }

      case SS_AC_CAMERA_LOCK_FOCUS:
      {
         const CameraLockFocusEvent *focus = (const CameraLockFocusEvent *) event;
         Console->setBoolVariable( "$camera::lockFocus", focus->lock );
         break;
      }

      default:
         return Parent::processEvent( event );
   }
   return true;
}
#undef SS_AC_LAG_INDICATOR_SILENCE_THRESHOLD

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0045aee0 ActionCoordinator::endDemoPlayback
void ActionCoordinator::endDemoPlayback()
{
   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( psc && psc->ssIsPlaybackView() )
   {
      Net::PacketStream *ps = (Net::PacketStream *) manager->findObject( ServerManagerId );
      if( ps )
         ps->endPlayback();
   }
}

//---------------------------------------------------------------------------------------------
// The action ids.  Answers false only for an id it does not know.
//@WRITTEN 0x0045af30 ActionCoordinator::dispatchGameUiCommand
bool ActionCoordinator::dispatchGameUiCommand( const SimEvent *event )
{
   const bool playback = ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssIsPlaybackView();

   switch( ( (const SimActionEvent *) event )->action )
   {
      //------------------------------------------------------------------ pause 500131
      case IDACTION_PAUSE:
         if( gCampaignRoster.saveGameLoaded && !playback )
            Console->evaluate( "guiPushDialog(simCanvas, \"Pause.dlg\");", false, 0, 0 );
         break;

      //------------------------------------------------------------------ respawn 500200
      case IDACTION_RESPAWN:
         if( playback )
         {
            endDemoPlayback();
            break;
         }
         if( respawnArmed )
         {
            manager->postCurrentEvent( new VehicleCreateRequestEvent( manager->getId() ) );
            respawnArmed = 0;
         }
         break;

      //------------------------------------------------------------------ PILOT_CAMERA 500204
      case IDACTION_PILOT_CAMERA:
         if( playback && gCampaignRoster.saveGameLoaded && !gCampaignRoster.campaign->isTraining )
         {
            break;
         }
         Console->evaluate( "playerFocusCamera(\"player\");", false, 0, 0 );
         break;

      //------------------------------------------------------------------ EASY_CAMERA 500201
      case IDACTION_EASY_CAMERA:
      {
         if( playback && gCampaignRoster.saveGameLoaded && !gCampaignRoster.campaign->isTraining )
         {
            break;
         }
         PlayerPacketStreamClient *p = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
         const bool pb = p && p->ssIsPlaybackView();
         if( !consoleEnabled )
            break;
         if( !gCampaignRoster.saveGameLoaded && !pb )
            break;
         SimCameraEasy *easy = (SimCameraEasy *) manager->findObject( "easyCamera" );
         if( easy && easy->active )
         {
            easy->release();
            easy->loadActionMap();
         }
         Console->evaluate( "playerFocusCamera(\"easyCamera\");", false, 0, 0 );
         break;
      }

      //------------------------------------------------------------------ FLY_CAMERA 500202
      case IDACTION_FLY_CAMERA:
         if( playback && gCampaignRoster.saveGameLoaded && !gCampaignRoster.campaign->isTraining )
         {
            break;
         }
         if( consoleEnabled )
            Console->evaluate( "playerFocusCamera(\"flyCamera\");", false, 0, 0 );
         break;

      //------------------------------------------------------------------ ORBIT_CAMERA 500203
      case IDACTION_ORBIT_CAMERA:
      {
         if( playback && gCampaignRoster.saveGameLoaded && !gCampaignRoster.campaign->isTraining )
         {
            break;
         }
         SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
         if( !orbit )
            break;
         if( orbit->mounted )
         {
            PlayerPacketStreamClient *p = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
            Vehicle *vehicle = p->ssGetControlObject();
            if( !vehicle || vehicle->destructionState || vehicle->previewMode || !orbitActionMapActive )
               orbit->loadActionMap();
            else
               vehicle->loadControlActionMap();
         }
         else
            Console->evaluate( "playerFocusCamera(\"orbitCamera\");", false, 0, 0 );
         break;
      }

      //------------------------------------------------------------------ COLLISION_DETAIL 500218
      // stable build: the key works without the console enabled.  1.003 tests consoleEnabled, which is false
      // unless the console GUI turned it on, so the binding did nothing.  memstar (ExeFixes.cpp:539-545) sets
      // the flag itself to 1 (data byte 1.003 0x736df0 and the constructor's store, 1.004 0x45ba27); only this
      // key is released here, the fly/easy/orbit camera keys keep their console test.
#line 506
      case IDACTION_COLLISION_DETAIL:
         Console->evaluate( "collisionDetail();", false, 0, 0 );
#line 509
         break;

      //------------------------------------------------------------------ DROP_IN_GAME 500219
      case IDACTION_DROP_IN_GAME:
         if( !playback )
            Console->evaluate( "drop();", false, 0, 0 );
         break;

      //------------------------------------------------------------------ outline 500215
      case IDACTION_OUTLINE:
         if( consoleEnabled )
            Console->evaluate( "messageCanvasDevice(simCanvas, outline);", false, 0, 0 );
         break;

      //------------------------------------------------------------------ EXIT_SIM 500221
      case IDACTION_EXIT_SIM:
         if( playback )
         {
            endDemoPlayback();
            break;
         }
         {
            SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
            SimGui::PlayDelegate *delegate = dynamic_cast<SimGui::PlayDelegate *>( canvas->getDelegate() );
            if( delegate )
               delegate->updateCursorAndMissionDialogs();
         }
         break;

      //------------------------------------------------------------------ TOGGLE_HUD_CONFIG 500091
      case IDACTION_TOGGLE_HUD_CONFIG:
      {
         SimObject *hud = manager->findObject( HudManagerId );
         if( hud )
            hud->processEvent( event );
         break;
      }

      //------------------------------------------------------------------ TOGGLE_PREF_CONFIG 500092
      case IDACTION_TOGGLE_PREF_CONFIG:
      {
         SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
         SimGui::Control *top = canvas->getTopDialog();
         if( !top )
            Console->evaluate( "GuiPushDialog(simCanvas,\"Prefs.dlg\");", false, 0, 0 );
         else if( top->getTag() == SS_AC_IDHUD_SIM_PREF )
            canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         break;
      }

      //------------------------------------------------------------------ TELL_TARGET 500081
      case IDACTION_TELL_TARGET:
      {
         if( gCampaignRoster.saveGameLoaded || playback )
            break;
         SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
         SimGui::Control *top = canvas->getTopDialog();
         if( !top )
         {
            SimGui::HudManager *hudObj =
               (SimGui::HudManager *) manager->findObject( HudManagerId );
            if( hudObj )
            {
               Vehicle *veh = hudObj->m_watchedVehicle;
               if( veh )
               {
                  Vehicle *target;
                  SimObject *tracked = veh->trackedTarget;
                  target = dynamic_cast<Vehicle *>( tracked );
                  if( target && veh->targetDisplayName )
                  {
                     Console->setIntVariable( "$Tell::Target", target->ownerClientId );
                     Console->setIntVariable( "$Tell::Type", SS_AC_IDSTR_TELL_TARGET );
                     Console->evaluate( "GuiPushDialog(simCanvas,\"Chat.dlg\");", false, 0, 0 );
                     break;
                  }
               }
            }
            Sfx::Manager::Play( manager, SS_AC_IDSFX_NO_TARGET );
         }
         else if( top->getTag() == SS_AC_IDDLG_CHAT
               && Console->getIntVariable( "$Tell::Type", 0 ) == SS_AC_IDSTR_TELL_TARGET )
            canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         break;
      }

      //------------------------------------------------------------------ TELL_TEAM 500082
      case IDACTION_TELL_TEAM:
      {
         if( gCampaignRoster.saveGameLoaded || playback )
            break;
         SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
         SimGui::Control *top = canvas->getTopDialog();
         if( !top )
         {
            Console->setIntVariable( "$Tell::Type", SS_AC_IDSTR_TELL_TEAM );
            Console->evaluate( "GuiPushDialog(simCanvas,\"Chat.dlg\");", false, 0, 0 );
         }
         else if( top->getTag() == SS_AC_IDDLG_CHAT
               && Console->getIntVariable( "$Tell::Type", 0 ) == SS_AC_IDSTR_TELL_TEAM )
            canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         break;
      }

      //------------------------------------------------------------------ TELL_ALL 500083
      case IDACTION_TELL_ALL:
      {
         if( gCampaignRoster.saveGameLoaded || playback )
            break;
         SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
         SimGui::Control *top = canvas->getTopDialog();
         if( !top )
         {
            Console->setIntVariable( "$Tell::Type", SS_AC_IDSTR_TELL_ALL );
            Console->evaluate( "GuiPushDialog(simCanvas,\"Chat.dlg\");", false, 0, 0 );
         }
         else if( top->getTag() == SS_AC_IDDLG_CHAT
               && Console->getIntVariable( "$Tell::Type", 0 ) == SS_AC_IDSTR_TELL_ALL )
            canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         break;
      }

      //------------------------------------------------------------------ TOGGLE_SCOREBOARD 500090
      case IDACTION_TOGGLE_SCOREBOARD:
      {
         if( playback )
            break;
         SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
         SimGui::Control *top = canvas->getTopDialog();
         if( !gCampaignRoster.saveGameLoaded )
         {
            if( !top )
               Console->evaluate( "GuiPushDialog(simCanvas,\"ScoreBoard.dlg\");", false, 0, 0 );
            else if( top->getTag() == SS_AC_IDDLG_SCORE_BOARD )
               canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         }
         else
         {
            if( !top )
               Console->evaluate( "GuiPushDialog(simCanvas,\"HudObjectives.dlg\");", false, 0, 0 );
            else if( top->getTag() == SS_AC_IDDLG_HUD_OBJECTIVES )
               canvas->onMessage( 0, SS_AC_IDDLG_CANCEL );
         }
         break;
      }

      //------------------------------------------------------------------ TOGGLE_CHAT_DISPLAY 500084
      case IDACTION_TOGGLE_CHAT_DISPLAY:
         {
            SimGui::HudMtrChatRecieve *chat =
               dynamic_cast<SimGui::HudMtrChatRecieve *>( manager->findObject( ChatDisplayId ) );
            if( chat )
               SimMessageEvent::post( chat, IDACTION_TOGGLE_CHAT_DISPLAY );
         }
         break;

      //------------------------------------------------------------------ quickchat 500086
      case IDACTION_QUICKCHAT:
         if( checkChatFloodLimit() )
            break;
         if( gCampaignRoster.saveGameLoaded || playback )
            break;
         Console->evaluatef( "QuickChat%i();", (int) ( (const SimActionEvent *) event )->fValue );
         break;

#if STARSIEGE_VERSION >= 1004
      //------------------------------------------------------------------ FLUSH_CHAT 500223
      case IDACTION_FLUSH_CHAT:
      {
         ChatScheduler *chat = ChatScheduler::find( manager );
         if( chat )
            chat->stopChannelSounds();
         break;
      }
#endif

      default:
         return false;
   }
   return true;
}

// Three keyboard makes bound into gameActions.sae: Esc to IDACTION_EXIT_SIM, and Ctrl-E / Ctrl-F
// to the easy / fly cameras.  Stable build: the second and third only with the console enabled.  The
// original tests the address of isConsoleEnabled (the call parentheses are missing), never zero, so it
// replaced whatever the player's key map had put on Ctrl-E / Ctrl-F in this map, while the two camera
// actions themselves do nothing without the console (onAction).
#line 695
//@WRITTEN 0x0045b930 ActionCoordinator::mapDefaultBindings
void ActionCoordinator::mapDefaultBindings()
{
   if( !actionMap.operator bool() )
      return;

   SimInputEvent input;
   input.deviceInst = 0;
   input.deviceType = SI_KEYBOARD;
   input.objType    = SI_KEY;
   input.objInst    = 0x01;
   input.action     = SI_MAKE;
   input.modifier   = 0;

   SimActionEvent act;
   act.action   = IDACTION_EXIT_SIM;
   act.fValue   = 1.0f;
   act.deadZone = 0.0f;
   act.scale    = 0.0f;
   actionMap->mapEvent( &input, &act, BitSet32( SimActionFlagNone ) );

   if( isConsoleEnabled() )
   {
      input.modifier = SI_CTRL;
      input.objInst  = 0x12;
      act.action     = IDACTION_EASY_CAMERA;
      actionMap->mapEvent( &input, &act, BitSet32( SimActionFlagNone ) );

      input.objInst  = 0x21;
      act.action     = IDACTION_FLY_CAMERA;
      actionMap->mapEvent( &input, &act, BitSet32( SimActionFlagNone ) );
   }
}

//---------------------------------------------------------------------------------------------
// The Esc make and break both unmapped.  One
// caller, the key-binding screen.
//@WRITTEN 0x0045ba70 ActionCoordinator::unmapExitBinding
void ActionCoordinator::unmapExitBinding()
{
   if( !actionMap.operator bool() )
      return;

   SimInputEvent input;
   input.deviceInst = 0;
   input.deviceType = SI_KEYBOARD;
   input.objType    = SI_KEY;
   input.objInst    = 0x01;
   input.action     = SI_MAKE;
   input.modifier   = 0;
   actionMap->unmapEvent( &input );
   input.action     = SI_BREAK;
   actionMap->unmapEvent( &input );
}

//---------------------------------------------------------------------------------------------
// gameActions.sae loaded once (the old handle
// unlocked by the assignment), the default bindings added, the map pushed for this object.
//@WRITTEN 0x0045bb18 ActionCoordinator::pushActionMap
void ActionCoordinator::pushActionMap()
{
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "gameActions.sae", true );
   if( actionMap.operator bool() )
   {
      mapDefaultBindings();
      SimActionHandler::find( manager )->push( this, actionMap );
   }
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0045bbdc ActionCoordinator::popActionMap
void ActionCoordinator::popActionMap()
{
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->pop( this, actionMap );
}

// Each camera missing by name is constructed, added to the manager and named, in the order orbit,
// spline, fly, edit, easy; then the HUD control, when it is a TSControl and an easy camera exists,
// takes the easy camera as its object.
//@WRITTEN 0x0045bc30 ActionCoordinator::coordinatorCreateCameras
void ActionCoordinator::coordinatorCreateCameras()
{
   if( !manager->findObject( "orbitCamera" ) )
      manager->addObject( new SimCameraOrbit, "orbitCamera" );
   if( !manager->findObject( "splineCamera" ) )
      manager->addObject( new SimCameraSpline, "splineCamera" );
   if( !manager->findObject( "flyCamera" ) )
      manager->addObject( new SimCameraFly, "flyCamera" );
   if( !manager->findObject( "editCamera" ) )
      manager->addObject( new SimCameraEdit, "editCamera" );

   SimObject *easy = manager->findObject( "easyCamera" );
   if( !easy )
      easy = manager->addObject( new SimCameraEasy, "easyCamera" );

   SimGui::TSControl *tsc =
      dynamic_cast<SimGui::TSControl *>( manager->findObject( HudManagerId ) );
   if( tsc && easy )
      tsc->setObject( easy, 0 );
}


// Each of the five cameras that exists by name is deleted.
//@WRITTEN 0x0045bdf0 ActionCoordinator::coordinatorDeleteCameras
void ActionCoordinator::coordinatorDeleteCameras()
{
   SimObject *flyCamera = getManager()->findObject( "flyCamera" );
   if( flyCamera )
      flyCamera->deleteObject();
   SimObject *editCamera = getManager()->findObject( "editCamera" );
   if( editCamera )
      editCamera->deleteObject();
   SimObject *orbitCamera = getManager()->findObject( "orbitCamera" );
   if( orbitCamera )
      orbitCamera->deleteObject();
   SimObject *easyCamera = getManager()->findObject( "easyCamera" );
   if( easyCamera )
      easyCamera->deleteObject();
   SimObject *splineCamera = getManager()->findObject( "splineCamera" );
   if( splineCamera )
      splineCamera->deleteObject();
}

//---------------------------------------------------------------------------------------------
// Every camera query on the client
// hands its SimCameraInfo here (eight callers).  With a fade running: the canvas's update regions
// reset; t = (now - start) / duration clamped to [0,1]; mode 1 fades IN (alpha 1 - t) and ends itself
// when the time is up, any other mode fades out as t^3 and holds.
//@WRITTEN 0x0045be64 ActionCoordinator::refreshCanvasGeometry
void ActionCoordinator::refreshCanvasGeometry( SimCameraInfo *info )
{
   if( fade.mode == 0 )
      return;

   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   canvas->resetUpdateRegions();

   if( fade.startTime == 0.0f )
      fade.startTime = manager->getCurrentTime();
   if( !( fade.duration > 0.0f ) )
      fade.duration = 0.01f;

   float alpha = ( manager->getCurrentTime() - fade.startTime ) / fade.duration;
   alpha = ( ( ( 1.0f < alpha ) ? 1.0f : alpha ) < 0.0f ) ? 0.0f
         : ( ( 1.0f < alpha ) ? 1.0f : alpha );

   if( fade.mode == 1 )
      alpha = 1.0f - alpha;
   else
      alpha = alpha * alpha * alpha;

   info->alphaBlend = alpha;
   info->alphaColor = fade.color;

   if( fade.mode == 1
    && !( fade.startTime + fade.duration > manager->getCurrentTime() ) )
      fade.mode = 0;
}

// An empty four-argument winapi callback in the shape of a timerproc; nothing refers to it.
//@WRITTEN 0x0045bf88 actionTimerProc
void CALLBACK actionTimerProc( HWND, UINT, UINT, DWORD )
{
}

// Outgoing chat rate limit on this client (QUICKCHAT's first test).  True suppresses.
//@WRITTEN 0x0045bf90 ActionCoordinator::checkChatFloodLimit
bool ActionCoordinator::checkChatFloodLimit()
{
   const Int32 allowed   = Console->getIntVariable( "$chat::numConsecutiveAllowed", 5 );
   const Int32 threshold = Console->getIntVariable( "$chat::consecutiveThreshold", 5 );
   Int32       penalty   = Console->getIntVariable( "$chat::mutePenalty", 15 );
   const float now       = manager->getCurrentTime();

   if( allowed <= chatTimes.size() )
   {
      bool muted = false;
      if( now - chatPenaltyStart < (float) penalty )
         muted = true;
      if( !muted && now - chatTimes[ 0 ] < (float) threshold )
      {
         chatPenaltyStart = now;
         muted = true;
      }

      if( muted )
      {
         char buf[ 1024 ];
         penalty -= (Int32) ( now - chatPenaltyStart );
         sprintf( buf, SimTagDictionary::getString( SS_AC_IDSTR_MUTE_CHAT_FLOODING ), penalty );
         ssPostChatMessage( manager, manager->getId(), 0, buf, 0, 0.0f );
         return true;
      }

      chatTimes.pop_front();
   }
   chatTimes.push_back( now );
   return false;
}


IMPLEMENT_PERSISTENT_TAG( FadeEvent, FadeEventType );

//@WRITTEN 0x0045c0e0 FadeEvent::pack
void FadeEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->writeInt( fade.mode, 2 );
   bstream->write( fade.color.red );
   bstream->write( fade.color.green );
   bstream->write( fade.color.blue );
   bstream->write( fade.duration );
}

// the key comes from the receiver's own ActionCoordinator ([findHudObject( manager ) + 0x4c], no null
// test), then readInt( 2 ) and the four raw reads in the pack's order; the address is SET to 0x275, not read.
//@WRITTEN 0x0045c15c FadeEvent::unpack
void FadeEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only the client world has the ActionCoordinator; a FadeEvent arriving at the server is an
   // invalid packet, and a client without one keeps key 0 (the fields are read either way).
   if( !verifyNotServer( manager ) )
      return;
   ActionCoordinator *hud = findHudObject( manager );
   key = hud ? hud->getFadeKey() : 0;
#line 916
   fade.mode = bstream->readInt( 2 );
   bstream->read( &fade.color.red );
   bstream->read( &fade.color.green );
   bstream->read( &fade.color.blue );
   bstream->read( &fade.duration );
   address.set( 0x275 );
}

//=============================================================================================
// CameraLockFocusEvent. The pair is written together: one flag each way, no SimEvent base.
//=============================================================================================

IMPLEMENT_PERSISTENT_TAG( CameraLockFocusEvent, CameraLockFocusEventType );

//@WRITTEN 0x0045c1f4 CameraLockFocusEvent::pack
void CameraLockFocusEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->writeFlag( lock );
}

// ActionCoordinator, { 0, 0x275, 0 } -- not read.
//@WRITTEN 0x0045c208 CameraLockFocusEvent::unpack
void CameraLockFocusEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only a server sends CameraLockFocusEvent (the lock-focus console command, to each rep); a stock client's copy of the
   // command addresses ids it holds no stream to.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 940
   lock = bstream->readFlag();
   address.set( 0x275 );
}


// isConsoleEnabled and onRemove are inline in the class body.

//---------------------------------------------------------------------------------------------
// The Resource and the Vector, then ~SimObject.
//---------------------------------------------------------------------------------------------
