#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "simGame.h"
#include <grdFile.h>
//
// ssWaitRoomDelegate.cpp -- see inc/ssWaitRoomDelegate.h for why this class has to exist.
//
#include <ssPlayerJoin.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>
#include <guiButton.h>
#include <ssShellControls.h>
#include <ssVehicleSelectIo.h>

#include <guiChatRecieve.h>
#include <guiTabCtrl.h>
#include <guiTextWrap.h>
#include <guiTextEdit.h>
#include <FearPlayerPSC.h>
#include <ssPlayerRep.h>
#include <ssTeamBalance.h>
#include <datPlugin.h>
#include <ssTeamRelation.h>

// This object is first in link order, so the linker takes the Vector<> members every includer emits from here.  The
// region-table pointer vector is now named only by the files that include ssVehicleDefInline.h; instantiating it
// here keeps this object the owner of its members.
template class VectorPtr< Vector<int> * >;

extern void  stopCurrentSfx();
extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;


// The waiting room's controls, by the tags the original refreshes look up in the content control.
enum
{
   WrTagPlayerList        = IDCSD_CONTROLLER,   // GuiChatController: the remote players' buttons
   WrTagNameField         = IDPIC_CONTROLLER,   // GuiPlayerInfoController (WaitRoomDelegate::TagNameField): the local player's name / squad / team fields
   WrTagChatSources       = IDADM_CONTROLLER,   // GuiAdminController: the chat-source list
};

Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

namespace SimGui
{

// The list sort order: names compared without case, a row with no name sorts first.  qsort hands it pointers to rows; both rows are copied to
// the stack (a five-dword struct copy each).
//@WRITTEN 0x0053e250 SimGui::WaitRoomDelegate::compareRows
int __cdecl WaitRoomDelegate::compareRows( const void *a, const void *b )
{
   SSWaitRoomRow ra = *(const SSWaitRoomRow *) a;
   SSWaitRoomRow rb = *(const SSWaitRoomRow *) b;
   if( ra.name && rb.name )
      return stricmp( ra.name, rb.name );
   if( !ra.name && !rb.name )
      return 0;
   if( !ra.name )
      return -1;
   return 1;
}

//@WRITTEN 0x0053e2bc SimGui::WaitRoomDelegate::WaitRoomDelegate
WaitRoomDelegate::WaitRoomDelegate()
{
   m_flag = false;
   m_chatReceive = 0;
   m_suicidePosted = false;
   m_vehicleConfirmOpen = false;
   m_serverView = false;
   m_confirmed = false;
   for( int i = 0; i < 9; i++ )
      m_text[ i ] = 0;
}


// The wait room's buttons.  A tab button focuses its own panel; JOIN GAME is three validate-or-refuse gates and then the
// ready flag; END GAME confirms first unless it has been confirmed already or the listed vehicle is saved.
//@WRITTEN 0x0053e318 SimGui::WaitRoomDelegate::onMessage
DWORD WaitRoomDelegate::onMessage( SimObject *sender, DWORD msg )
{
   Control *content = m_canvas->getContentControl();
   const char *err;

   switch( msg )
   {
      case MsgServerView:
         m_serverView = true;
         return 0;

      case IDSTR_TAB_SCOREBOARD:
         focusFirstMatchingControl( IDSCB_CONTROLLER );
         break;

      case IDSTR_TAB_ADIM:
         focusFirstMatchingControl( IDADM_CONTROLLER );
         break;

      case IDSTR_TAB_SERVERINFO:
         focusFirstMatchingControl( IDSIC_CONTROLLER );
         break;

      case IDSTR_TAB_CHAT_ROOM:
         focusFirstMatchingControl( IDCSD_CONTROLLER );
         break;

      case IDSTR_TAB_PLAYERINFO:
         focusFirstMatchingControl( IDPIC_CONTROLLER );
         break;

      case IDSTR_TAB_GAME_INFO:
         focusFirstMatchingControl( IDGIH_CONTROLLER );
         break;

      case IDSTR_TAB_VEHICLE_LAB:
      {
         Vehicle *vehicle = findLocalPlayerVehicle( manager );
         if( !vehicle || vehicle->destructionState || vehicle->previewMode || m_suicidePosted )
            focusFirstMatchingControl( TagVehicleList );
         else
         {
            m_vehicleConfirmOpen = true;
            Console->setVariable( "Dlg::Confirm", SimTagDictionary::getString( manager, MsgVehicleConfirm ) );
            m_canvas->onMessage( 0, DlgConfirmTag );
         }
         break;
      }

      case MsgJoinGame:
      {
         setControlGroupEnabled( true );
         GuiPlayerInfoController *nameField = static_cast<GuiPlayerInfoController *>( content->findControlWithTag( TagNameField ) );
         err = nameField->nameComplaint();
         if( err )
         {
            setControlGroupEnabled( false );
            Console->setVariable( "Dlg::Error", err );
            m_canvas->onMessage( 0, DlgErrorTag );
            break;
         }
         GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
         if( list->hasSelectedVehicle() )
         {
            err = list->buildVehicleStatText();
            if( err )
            {
               setControlGroupEnabled( false );
               Console->setVariable( "Dlg::Error", err );
               m_canvas->onMessage( 0, DlgErrorTag );
               break;
            }
         }
         else
         {
            setControlGroupEnabled( false );
            Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, MsgPickAVehicle ) );
            m_canvas->onMessage( 0, DlgErrorTag );
            break;
         }
         if( list->selectedVehicleFileName() )
            Console->setVariable( "$client::Vehicle", list->selectedVehicleFileName() );
         m_flag = true;
         if( nameField->m_changePending )
         {
            nameField->m_changePending = false;
            nameField->m_changed = true;
         }
         preRender();
         Console->setBoolVariable( "$Gui::LoadedSavedVehicle", list->m_selectedSlotVehicle ? list->m_vehicleSaved : true );
         m_canvas->resetUpdateRegions();
         postEventToPeerManager( PlayerManager::get( manager ), true );
         Console->setVariable( "Gui::OnSimExit", "GuiLoadContentCtrl(simCanvas,\"WaitRoom.gui\");" );
         Console->setVariable( "Dlg::Exit", SimTagDictionary::getString( manager, MsgExitPrompt ) );
         break;
      }

      case MsgHidden:
         disableControlsAndNotifyPeer();
         break;

      case MsgEndGame:
      {
         GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
         if( !m_confirmed && !( list->m_selectedSlotVehicle ? list->m_vehicleSaved : true ) )
         {
            Console->setVariable( "$Dlg::Confirm", SimTagDictionary::getString( MsgEndGameConfirm ) );
            m_canvas->onMessage( 0, DlgConfirmTag );
            return 0;
         }
         m_confirmed = false;
         if( SimGame::get()->getWorld( SimGame::SERVER ) )
         {
            if( PlayerManager::get( manager )->getNumPlayers() > 1 )
            {
               m_canvas->onMessage( 0, DlgEndGameBlockedTag );
               return 0;
            }
         }
         focusServerView();
         return 0;
      }
   }

   return Parent::onMessage( sender, msg );
}

// The exact inverse of JOIN GAME's success path: the control group is disabled, the ready flag drops and the peer manager is told.
//@WRITTEN 0x0053e780 WaitRoomDelegate::disableControlsAndNotifyPeer
void WaitRoomDelegate::disableControlsAndNotifyPeer()
{
   setControlGroupEnabled( false );
   m_flag = false;

   PlayerManager *pm = PlayerManager::get( manager );

   postEventToPeerManager( pm, false );
}

// Leaves the wait room for the game: the canvas input is turned back on, the mission scripts are told, the listed vehicle is
// published again and the player preferences are exported unless this is a demo playback.
//@WRITTEN 0x0053e7d0 SimGui::WaitRoomDelegate::focusServerView
void WaitRoomDelegate::focusServerView()
{
   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   m_canvas->setPlaybackInputOff( false );
   if( SimGame::get()->getWorld( SimGame::SERVER ) )
   {
      Console->executef( 1, "focusServer" );
      Console->executef( 1, "onMissionEnd" );
      Console->executef( 1, "focusClient" );
   }
   GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( TagVehicleList ) );
   if( list->selectedVehicleFileName() )
      Console->setVariable( "$client::Vehicle", list->selectedVehicleFileName() );
   // Stable build (memstar waitroomDisconnectFix, ExeFixes.cpp:1895, 1.004 0x540dcd in fn 0x540d00 = this function): the player
   // packet stream client is gone when the wait room is left after the connection dropped; the retail code read its playback
   // flag unchecked. With psc NULL the $client::* preferences are still exported ($client::* are console variables, they do not
   // depend on the stream client); only a playback view skips the export.
   if( !psc || !psc->ssIsPlaybackView() )
#line 238
      Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false );
   const char *onExit = Console->getVariable( "Gui::OnGameExit" );
   Int32 exitTag = Console->getIntVariable( "Gui::OnExitWaitRoom", IDGUI_MAIN_MENU );
   Console->evaluate( onExit, false );
   m_canvas->onMessage( this, exitTag );
}

// The wait room's screen refresh: the JOIN GAME button and its hidden twin are shown, enabled and
// placed from the ghosted flag (the inverse of $Gui::AllStaticsGhosted, not written back), the drop-in
// setting, whether the mission has started and the vehicle list's selected slot; the loading display
// is told the flag. A control whose visibility or enabled state changed resets the mouse.
//@WRITTEN 0x0053e914 WaitRoomDelegate::toggleStaticsGhosted
void WaitRoomDelegate::toggleStaticsGhosted()
{
   Control *root = m_canvas->getContentControl();
   bool ghosted = !Console->getBoolVariable( "Gui::AllStaticsGhosted", false );
   if( ghosted && m_flag )
      disableControlsAndNotifyPeer();
   UInt8 dropIn = gServerSettings.dropInAllowed;
   GuiLoadDisplay *display = dynamic_cast<GuiLoadDisplay *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_LOADING ) );
   GuiButton *join = dynamic_cast<GuiButton *>( root->findControlWithTag( IDSTR_READY ) );
   GuiButton *hidden = dynamic_cast<GuiButton *>( root->findControlWithTag( IDSTR_NOT_READY ) );
   GuiVehCustController *vehicles = (GuiVehCustController *) root->findControlWithTag( WaitRoomDelegate::TagVehicleList );
   UInt8 started = 0;
   PlayerManager *pm = PlayerManager::get( manager );
   if( pm )
      started = pm->missionStarted;

   if( display )
      display->show( ghosted );

   bool wasVisible = join->isVisible();
   bool wasActive = join->active;
   join->setVisible( !ghosted );
   join->active = !ghosted && !m_flag && !vehicles->controlIsNotEngineSlot();
   if( join->isVisible() != wasVisible || wasActive != join->active )
      m_canvas->resetMouse();
   if( !dropIn && !started )
   {
      join->position.x = 0x1e4;
      join->extent.x = 0x5b;
      join->setText( SimTagDictionary::getString( manager, IDSTR_READY ) );
   }
   else
   {
      join->position.x = 0x148;
      join->extent.x = 0x8d;
      join->setText( SimTagDictionary::getString( manager, IDSTR_ENTER_GAME ) );
   }

   wasVisible = hidden->isVisible();
   wasActive = hidden->active;
   hidden->setVisible( !ghosted && !dropIn && !started );
   hidden->active = !ghosted && m_flag;
   if( hidden->isVisible() != wasVisible || hidden->active != wasActive )
      m_canvas->resetMouse();
}

// The seven controls the wait room's tabs switch between, tested in order; the answer is the control's focus tag of the first
// that is visible, else the first tag.
//@WRITTEN 0x0053ec10 SimGui::WaitRoomDelegate::findFirstVisibleControlTag
Int32 WaitRoomDelegate::findFirstVisibleControlTag()
{
   static const Int32 controlTags[ 7 ] =
      { IDVCZ_CONTROLLER, IDPIC_CONTROLLER, IDCSD_CONTROLLER, IDSIC_CONTROLLER, IDADM_CONTROLLER, IDSCB_CONTROLLER, IDGIH_CONTROLLER };
   static const Int32 focusTags[ 7 ] =
      { IDSTR_TAB_VEHICLE_LAB, IDSTR_TAB_PLAYERINFO, IDSTR_TAB_CHAT_ROOM, IDSTR_TAB_SERVERINFO, IDSTR_TAB_ADIM, IDSTR_TAB_SCOREBOARD, IDSTR_TAB_GAME_INFO };

   Control *content = m_canvas->getContentControl();
   for( int i = 0; i < 7; i++ )
   {
      Control *c = content->findControlWithTag( controlTags[ i ] );
      if( c && c->isVisible() )
         return focusTags[ i ];
   }
   return focusTags[ 0 ];
}

// The seven controls are told whether they are the one named by tag; the panels are sized for the chat or the vehicle
// screen; the game-info tab clears its panel flag and the PlayerManager's shell latch; the chat window follows its holder's size.
//@WRITTEN 0x0053ec6c SimGui::WaitRoomDelegate::focusFirstMatchingControl
void WaitRoomDelegate::focusFirstMatchingControl( Int32 tag )
{
   static const Int32 controlTags[ 7 ] =
      { IDVCZ_CONTROLLER, IDPIC_CONTROLLER, IDCSD_CONTROLLER, IDSIC_CONTROLLER, IDADM_CONTROLLER, IDSCB_CONTROLLER, IDGIH_CONTROLLER };

   Control *content = m_canvas->getContentControl();
   for( int i = 0; i < 7; i++ )
   {
      Control *c = content->findControlWithTag( controlTags[ i ] );
      if( c )
         c->setVisible( tag == controlTags[ i ] );
   }

   Control *panel  = content->findControlWithTag( TagResizedPanel );
   Control *holder = content->findControlWithTag( TagChatWindow );
   if( tag == IDCSD_CONTROLLER )
   {
      panel->extent.y = 0xd6;
      holder->position.y = 0xdf;
      holder->extent.y = 0xd7;
      Control *edit = content->findControlWithTag( TagNameButton );
      m_canvas->makeFirstResponder( edit );
   }
   else
   {
      panel->extent.y = 0x152;
      holder->position.y = 0x15b;
      holder->extent.y = 0x5b;
   }

   if( tag == IDGIH_CONTROLLER )
   {
      GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( content->findControlWithTag( TagGameInfoTab ) );
      tab->setPanelFlagAndStamp( false );
      PlayerManager::get( manager )->shellLatch = false;
   }

   if( m_chatReceive )
   {
      Point2I *size = &m_chatReceive->extent;
      size->set( holder->extent.x - 16, holder->extent.y - 24 );
      m_chatReceive->resize( m_chatReceive->position, m_chatReceive->extent );
   }

   content->setUpdate();
}

// Called when the content control is about to be rendered.  Once the game is ended the END GAME
// message is sent again; once the server view is wanted the wait room is left; otherwise the
// screen is refreshed and what the player changed since the last frame is sent: a vehicle picked
// in the depot list, the name, the squad or the team.
//@WRITTEN 0x0053ee08 SimGui::WaitRoomDelegate::preRender
void WaitRoomDelegate::preRender()
{
   if( m_confirmed )
   {
      onMessage( 0, MsgEndGame );
   }
   else if( m_serverView )
      focusServerView();
   else
   {
      toggleStaticsGhosted();
      Control *content = m_canvas->getContentControl();
      GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
      if( list )
      {
         bool changed = list->m_changed;
         list->m_changed = false;
         if( changed )
         {
            UInt8 *data;
            Int32 length;
            list->serializeSelectedVehicle( &data, &length );
            if( length )
            {
               PlayerManager::get( manager )->postPlayerSelectVehicleEventFromDepot( data, length );
               delete [] data;
            }
         }
      }

      GuiPlayerInfoController *nameField = static_cast<GuiPlayerInfoController *>( content->findControlWithTag( TagNameField ) );
      if( nameField )
      {
         if( nameField->takeChanged() )
         {
            GuiPlayerInfoController::Identity identity;
            nameField->fillIdentity( &identity );
            PlayerManager::get( manager )->sendPlayerInfo( identity.name, identity.squad, identity.team );
         }
      }
   }
}

//@WRITTEN 0x0053ef44 SimGui::WaitRoomDelegate::onAdd
bool WaitRoomDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = (Canvas *) manager->findObject( "simCanvas" );
   stopCurrentSfx();
   Console->evaluate( "clientCursorOn();" );
   GuiLoadDisplay *loading = dynamic_cast<GuiLoadDisplay *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_LOADING ) );
   if( loading )
      loading->show( false );
   return true;
}

// The original screen setup, called by handleGUIMessage after setContentControl. No Parent call.
//@WRITTEN 0x0053efd8 SimGui::WaitRoomDelegate::onNewContentControl
void WaitRoomDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( psc->ssIsPlaybackView() )
   {
      m_canvas->setPlaybackInputOff( true );
      Console->evaluate( "clientCursorOff();" );
   }

   if( !Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
   {
      m_chatReceive = new GuiChatRecieve;
      m_chatReceive->position.set( 8, 0xc );
      manager->addObject( m_chatReceive );
      Control *group = newGui->findControlWithTag( IDCRV_WINDOW );
      group->addObject( m_chatReceive );
      m_chatReceive->onWake();
   }

   Console->evaluate( "flushTextureCache();" );

   // Stable build (memstar ExeFixes.cpp "Loading from WaitroomGUI to WaitroomGUI crash fix"): the canvas keeps this delegate
   // when the wait room is loaded again (setContentControl: newDlgt == oldDlgt), but the old screen and its nine text panels
   // are deleted.  load() builds the panels only while m_text[ 0 ] is 0, so the stale pointers stayed and
   // layoutLabelAndFieldColumns() called getHeight() on a deleted panel (0x540ba3 call [edx+0x100]).  The panels are
   // forgotten here unless they are children of the new screen's holder.
   Control *newHolder = newGui->findControlWithTag( IDGIH_SCROLL_CONTENT );
   if( m_text[ 0 ] && ( !newHolder || newHolder->find( newHolder->begin(), newHolder->end(), m_text[ 0 ] ) == newHolder->end() ) )
      for( int t = 0; t < 9; t++ )
         m_text[ t ] = 0;
#line 450

   Control *content = m_canvas->getContentControl();
   GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
   PlayerManager *pm = PlayerManager::get( manager );
   PlayerRep *entry = pm->findEntryById( manager->getId() );

   list->setServerLimits( gServerSettings.maxTechLevel, gServerSettings.maxMass, gServerSettings.maxCombatValue, gServerSettings.teamMassCap, gServerSettings.teamCombatCap );
   list->m_serverLimitsActive = true;
   list->updateVehicleStatsDisplay();

   if( entry && entry->vehicleBlobSize && entry->vehicleBlob )
   {
      list->replaceSlotVehicleObject( entry->vehicleBlobSize, entry->vehicleBlob, true );
      bool loaded = Console->getBoolVariable( "$Gui::LoadedSavedVehicle", true );
      list->m_vehicleSaved = loaded;
   }
   else
   {
      const char *vehicle = Console->getVariable( "$client::Vehicle" );
      Console->setBoolVariable( "$Gui::LoadedSavedVehicle", true );
      if( vehicle && *vehicle )
         list->setDepotVehicle( vehicle );
   }

   if( !list->m_selectedSlotVehicle )
   {
      list->refreshVehicleListAndNotify();
      Console->setBoolVariable( "$Gui::LoadedSavedVehicle", true );
   }

   focusControlByTag( IDSTR_TAB_PLAYERINFO );
   list->refreshVehicleStatBars( gServerSettings.teamsEnabled );

   GuiButton *cancel = dynamic_cast<GuiButton *>( content->findControlWithTag( IDSTR_CANCEL ) );
   Int32 cancelText = Console->getIntVariable( "Gui::WaitRoomCancelText", 0 );
   if( cancelText )
   {
      cancel->setText( SimTagDictionary::getString( manager, cancelText ) );
      if( cancelText == IDSTR_DISCONNECT )
      {
         cancel->position.set( 0xb2, 0x1b6 );
         cancel->extent.x = 0x86;
      }
      else
      {
         cancel->position.set( 0xbf, 0x1b6 );
         cancel->extent.x = 0x79;
      }
      m_canvas->getContentControl()->findControlWithTag( IDSTR_TAB_ADIM )->setVisible( cancelText != IDSTR_DISCONNECT );
   }

   GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( content->findControlWithTag( IDSTR_TAB_GAME_INFO ) );
   tab->setPanelFlagAndStamp( PlayerManager::get( manager )->shellLatch );

   char name[ 256 ];
   for( int i = 0; ; i++ )
   {
      sprintf( name, "$Gui::TransportActivateErr%d", i );
      const char *err = Console->getVariable( name );
      if( !err || !*err )
         break;
      Console->setVariable( "Dlg::Error", err );
      m_canvas->onMessage( 0, IDDLG_ERROR );
   }
   Console->evaluate( "deleteVariables(\"$Gui::TransportActivateErr*\");" );

   load();
   load( pm->gameInfo );
}

// Builds the nine text panels once per screen: a GuiTextFormat each, under the holder, then the
// vehicle chassis (panel 0), the weapons (panel 1) and the components (panels 2..8, split by the
// component's type) as rows, each list sorted and rendered through appendEnumTagText and
// appendFormattedTextTags.
//@WRITTEN 0x0053f410 SimGui::WaitRoomDelegate::load___qqrv
void WaitRoomDelegate::load()
{
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) || m_text[ 0 ] )
      return;

   Control *content = m_canvas->getContentControl();
   Control *holder = content->findControlWithTag( IDGIH_SCROLL_CONTENT );
   GuiTextFormat *source = dynamic_cast<GuiTextFormat *>( content->findControlWithTag( IDGIH_RICH_TEXT ) );
   int j;
   for( j = 0; j < 9; j++ )
   {
      m_text[ j ] = new GuiTextFormat;
      m_text[ j ]->extent.x = source->extent.x;
      manager->addObject( m_text[ j ] );
      holder->addObject( m_text[ j ] );
      m_text[ j ]->setFont( 0, IDFNT_LUCIDA_9_3 );
      m_text[ j ]->setFont( 1, IDFNT_LUCIDA_9_5 );
      m_text[ j ]->setFont( 2, IDFNT_FONTIS_12_2 );
      m_text[ j ]->setFont( 3, IDFNT_LUCIDA_7_2 );
   }

   int i;
   Vector<char> buf;
   buf.setSize( 0x800 );
   buf.clear();
   Vector<SSWaitRoomRow> rows( 5 );

   // Panel 0: the chassis.  Flyers (family 2), restricted and non-pilotable definitions are not listed.
   VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
   for( i = 0; i < defs->size(); i++ )
   {
      if( (*defs)[ i ]->family != 2 && (*defs)[ i ]->pilotable0D && !(*defs)[ i ]->restricted )
      {
         SSWaitRoomRow row;
         row.key = (*defs)[ i ]->definitionId;
         row.name = SimTagDictionary::getString( (*defs)[ i ]->displayNameTag );
         row.allowed = (*defs)[ i ]->allowed;
         if( row.allowed && gServerSettings.maxTechLevel )
            row.allowed = (*defs)[ i ]->techLevel <= gServerSettings.maxTechLevel;
         row.techLevel = (*defs)[ i ]->techLevel;
         row.techMask = (*defs)[ i ]->techMask;
         rows.push_back( row );
      }
   }
   m_qsort( rows.address(), rows.size(), sizeof( SSWaitRoomRow ), compareRows );
   appendEnumTagText( WaitRoomPanelVehicle, buf );
   for( i = 0; i < rows.size(); i++ )
      appendFormattedTextTags( buf, rows[ i ] );
   rows.clear();
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 0 ]->formatControlString( buf.address(), m_text[ 0 ]->extent.x );
   buf.clear();

   // Panel 1: the weapons (ids from 100 up).
   VectorPtr<SSWeaponTypeDefinition *> *weapons = &gSsWeaponTypes;
   for( i = 0; i < weapons->size(); i++ )
   {
      if( (*weapons)[ i ]->weaponId >= 100 )
      {
         SSWaitRoomRow row;
         row.key = (*weapons)[ i ]->weaponId;
         row.name = SimTagDictionary::getString( (*weapons)[ i ]->longNameTag );
         row.allowed = (*weapons)[ i ]->allowed;
         if( row.allowed && gServerSettings.maxTechLevel )
            row.allowed = (*weapons)[ i ]->techLevel <= gServerSettings.maxTechLevel;
         row.techLevel = (*weapons)[ i ]->techLevel;
         row.techMask = (*weapons)[ i ]->classMask;
         rows.push_back( row );
      }
   }
   m_qsort( rows.address(), rows.size(), sizeof( SSWaitRoomRow ), compareRows );
   appendEnumTagText( WaitRoomPanelWeapon, buf );
   for( i = 0; i < rows.size(); i++ )
      appendFormattedTextTags( buf, rows[ i ] );
   rows.clear();
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 1 ]->formatControlString( buf.address(), m_text[ 1 ]->extent.x );
   buf.clear();

   // Panels 2..8: the components, one list per type bit (reactor 0x10, engine 0x04, computer 0x20, armor 0x01, shield 0x08, sensors 0x200, then the rest).
   VectorPtr<SSComponent *> *components = &g_ssComponentEntries;
   Vector<SSWaitRoomRow> reactorRows;
   Vector<SSWaitRoomRow> engineRows;
   Vector<SSWaitRoomRow> computerRows;
   Vector<SSWaitRoomRow> armorRows;
   Vector<SSWaitRoomRow> shieldRows;
   Vector<SSWaitRoomRow> listOther;
   Vector<SSWaitRoomRow> sensorRows;
   for( i = 0; i < components->size(); i++ )
   {
      SSWaitRoomRow row;
      row.key = (*components)[ i ]->key;
      row.name = SimTagDictionary::getString( (*components)[ i ]->secondLabelTag );
      row.allowed = (*components)[ i ]->allowed;
      if( row.allowed && gServerSettings.maxTechLevel )
         row.allowed = (*components)[ i ]->maxAgg <= gServerSettings.maxTechLevel;
      row.techLevel = (*components)[ i ]->maxAgg;
      row.techMask = (*components)[ i ]->techMask;
      UInt32 typeBit = (*components)[ i ]->typeBit;
      if( typeBit & 0x10 )
         reactorRows.push_back( row );
      else if( typeBit & 0x04 )
         engineRows.push_back( row );
      else if( typeBit & 0x20 )
         computerRows.push_back( row );
      else if( typeBit & 0x01 )
         armorRows.push_back( row );
      else if( typeBit & 0x08 )
         shieldRows.push_back( row );
      else if( typeBit & 0x200 )
         sensorRows.push_back( row );
      else
         listOther.push_back( row );
   }
   m_qsort( reactorRows.address(), reactorRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( engineRows.address(), engineRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( computerRows.address(), computerRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( armorRows.address(), armorRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( shieldRows.address(), shieldRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( listOther.address(), listOther.size(), sizeof( SSWaitRoomRow ), compareRows );
   m_qsort( sensorRows.address(), sensorRows.size(), sizeof( SSWaitRoomRow ), compareRows );
   appendEnumTagText( WaitRoomPanelReactor, buf );
   for( i = 0; i < reactorRows.size(); i++ )
      appendFormattedTextTags( buf, reactorRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 2 ]->formatControlString( buf.address(), m_text[ 2 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelEngine, buf );
   for( i = 0; i < engineRows.size(); i++ )
      appendFormattedTextTags( buf, engineRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 3 ]->formatControlString( buf.address(), m_text[ 3 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelComputer, buf );
   for( i = 0; i < computerRows.size(); i++ )
      appendFormattedTextTags( buf, computerRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 4 ]->formatControlString( buf.address(), m_text[ 4 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelArmor, buf );
   for( i = 0; i < armorRows.size(); i++ )
      appendFormattedTextTags( buf, armorRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 5 ]->formatControlString( buf.address(), m_text[ 5 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelShield, buf );
   for( i = 0; i < shieldRows.size(); i++ )
      appendFormattedTextTags( buf, shieldRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 6 ]->formatControlString( buf.address(), m_text[ 6 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelSensor, buf );
   for( i = 0; i < sensorRows.size(); i++ )
      appendFormattedTextTags( buf, sensorRows[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 7 ]->formatControlString( buf.address(), m_text[ 7 ]->extent.x );
   buf.clear();
   appendEnumTagText( WaitRoomPanelSpecial, buf );
   for( i = 0; i < listOther.size(); i++ )
      appendFormattedTextTags( buf, listOther[ i ] );
   {
      char nul = 0;
      buf.push_back( nul );
   }
   m_text[ 8 ]->formatControlString( buf.address(), m_text[ 8 ]->extent.x );
   buf.clear();
}


// Appends the characters of a NUL-terminated string to a char vector (no terminator).
//@WRITTEN 0x005402d8 SimGui::appendStringToCharVector
void appendStringToCharVector( Vector<char> &buf, const char *s )
{
   if( s )
      for( ; *s; s++ )
         buf.push_back( *s );
}

// Appends the heading of component panel 0..8.
//@WRITTEN 0x00540310 SimGui::WaitRoomDelegate::appendEnumTagText
void WaitRoomDelegate::appendEnumTagText( Int32 panel, Vector<char> &buf )
{
   switch( panel )
   {
      case WaitRoomPanelVehicle: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_VEHI_TABLE_HEADING ) ); break;
      case WaitRoomPanelWeapon: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_WEAP_TABLE_HEADING ) ); break;
      case WaitRoomPanelReactor: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_REAC_TABLE_HEADING ) ); break;
      case WaitRoomPanelEngine: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_ENGI_TABLE_HEADING ) ); break;
      case WaitRoomPanelComputer: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_COMP_TABLE_HEADING ) ); break;
      case WaitRoomPanelArmor: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_ARMO_TABLE_HEADING ) ); break;
      case WaitRoomPanelShield: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_SHIE_TABLE_HEADING ) ); break;
      case WaitRoomPanelSpecial: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_SPEC_TABLE_HEADING ) ); break;
      case WaitRoomPanelSensor: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_SENS_TABLE_HEADING ) ); break;
   }
}

// One list line: the allowed flag picks the colour tag (<f0> / <f1>), then the name, a <L45> column mark, the tech-mask label
// (1, 2, 4 or other), the tech level in a <L71> column, and the allowed / not-allowed label in a <L90> column.  The row is five dwords on the stack.
//@WRITTEN 0x00540404 SimGui::WaitRoomDelegate::appendFormattedTextTags
void WaitRoomDelegate::appendFormattedTextTags( Vector<char> &buf, SSWaitRoomRow row )
{
   char level[ 60 ];
   if( row.allowed )
      appendStringToCharVector( buf, "<f0>" );
   else
      appendStringToCharVector( buf, "<f1>" );
   if( row.name )
      appendStringToCharVector( buf, row.name );
   appendStringToCharVector( buf, "<L45>" );
   switch( row.techMask )
   {
      case TechHuman: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_HUMAN ) ); break;
      case TechCybrid: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_CYBRID ) ); break;
      case TechAdvanced: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_ALIEN ) ); break;
      default: appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_COMMON ) ); break;
   }
   sprintf( level, "%d", row.techLevel );
   level[ sizeof( level ) - 1 ] = 0;
   appendStringToCharVector( buf, "<L71>" );
   appendStringToCharVector( buf, level );
   appendStringToCharVector( buf, "<L90>" );
   if( row.allowed )
      appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_YES ) );
   else
      appendStringToCharVector( buf, SimTagDictionary::getString( IDSTR_LWR_NO ) );
   appendStringToCharVector( buf, "<L0>\n" );
}

// The control with the tag, cast to GuiTabCtrl; an active tab is told onAction, and either way it
// becomes the first responder.
//@WRITTEN 0x0054052c WaitRoomDelegate::focusControlByTag
void WaitRoomDelegate::focusControlByTag( Int32 tag )
{
   Control *root = m_canvas->getContentControl();
   GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>( root->findControlWithTag( tag ) );
   if( tab )
   {
      if( tab->active )
         tab->onAction();
      m_canvas->makeFirstResponder( tab );
   }
}

static inline void setTabDisabled( GuiTabCtrl *tab, bool v )
{
   tab->m_disabled = v;
   tab->setUpdate();
}

// The parameter is passed straight through as "disabled": the two tabs take it as their disabled byte,
// the name field hands it to setDependentControlsEnabled and the vehicle list to advanceVehicleDepotPage.
// The three gates share this exactly.
//@WRITTEN 0x00540594 SimGui::WaitRoomDelegate::setControlGroupEnabled
void WaitRoomDelegate::setControlGroupEnabled( bool on )
{
   Control *content = m_canvas->getContentControl();
   GuiTabCtrl *tab = (GuiTabCtrl *) content->findControlWithTag( IDSTR_TAB_PLAYERINFO );
   setTabDisabled( tab, on );
   ( (GuiPlayerInfoController *) content->findControlWithTag( TagNameField ) )->setDependentControlsEnabled( on );
   tab = (GuiTabCtrl *) content->findControlWithTag( IDSTR_TAB_VEHICLE_LAB );
   setTabDisabled( tab, on );
   ( (GuiVehCustController *) content->findControlWithTag( TagVehicleList ) )->advanceVehicleDepotPage( on );
}

// A player's record was refreshed (forceReturnToShell, code 1..4 = the server's refusal): the player panel row is refreshed; for
// the local player's record (the manager's own id) whose ready byte is clear while the room is open, the control group is disabled, the refusal text
// is put in $Dlg::Error and the error dialog is shown, and the room is closed; the JOIN / END GAME refresh follows either way.
//@WRITTEN 0x00540604 SimGui::WaitRoomDelegate::updatePlayerListEntry
void WaitRoomDelegate::updatePlayerListEntry( SimObjectId clientId, Int32 code )
{
   Control *c = m_canvas->getContentControl()->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( c )
      static_cast<SimGui::GuiServerInfoController *>( c )->refreshEmbeddedPlayerList( clientId );
   if( clientId == manager->getId() )
   {
      PlayerManager *pm = PlayerManager::get( manager );
      if( pm )
      {
         PlayerRep *rep = pm->findEntryById( clientId );
         if( rep )
         {
            if( m_flag && !rep->ready )
            {
               setControlGroupEnabled( false );
               switch( code )
               {
                  case WaitRoomRefusalTeamValue:
                     Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_INVALID_TEAM_VALUE ) );
                     break;
                  case WaitRoomRefusalBadVehicle:
                     Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_INVALID_BAD_VEHICLE ) );
                     break;
                  case WaitRoomRefusalSpawnLimit:
                     Console->setVariable( "Dlg::Error", SimTagDictionary::getString( manager, IDSTR_INVALID_SPAWN_LIMIT ) );
                     break;
                  case WaitRoomRefusalVehicleNotAllowed:
                     Console->setVariable( "Dlg::Error", "Your Vehicle Type is not allowed on this server" );
                     break;
               }
               m_canvas->onMessage( 0, IDDLG_ERROR );
               m_flag = false;
            }
            toggleStaticsGhosted();
         }
      }
   }
}

// A player's record changed: refresh each control that shows it.  The vehicle list is reset
// unconditionally, the other four only when present.
//@WRITTEN 0x00540750 SimGui::WaitRoomDelegate::populateShellScreenControls
void WaitRoomDelegate::populateShellScreenControls( Int32 clientId )
{
   Control *root = m_canvas->getContentControl();
   Control *c;

   c = root->findControlWithTag( WrTagPlayerList );
   if( c )
      static_cast<SimGui::GuiChatController *>( c )->refreshPanelForRemotePlayer( clientId );
   c = root->findControlWithTag( WrTagNameField );
   if( c )
      static_cast<SimGui::GuiPlayerInfoController *>( c )->populateEntryFlagsList( clientId );
   c = root->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( c )
      static_cast<SimGui::GuiServerInfoController *>( c )->refreshEmbeddedPlayerList( clientId );
   c = root->findControlWithTag( WaitRoomDelegate::TagVehicleList );
   static_cast<SimGui::GuiVehCustController *>( c )->resetPlayerListState();
   c = root->findControlWithTag( WrTagChatSources );
   if( c )
      static_cast<SimGui::GuiAdminController *>( c )->updateListForNonLocalPlayer( clientId );
}

// A player was added: the entry button, the flags list, the player panel and the chat source.
//@WRITTEN 0x005407d0 SimGui::WaitRoomDelegate::populateWaitRoomEntry
void WaitRoomDelegate::populateWaitRoomEntry( Int32 clientId )
{
   Control *root = m_canvas->getContentControl();
   Control *c;

   c = root->findControlWithTag( WrTagPlayerList );
   if( c )
      static_cast<SimGui::GuiChatController *>( c )->createEntryButton( clientId );
   c = root->findControlWithTag( WrTagNameField );
   if( c )
      static_cast<SimGui::GuiPlayerInfoController *>( c )->populateEntryFlagsList( clientId );
   c = root->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( c )
      static_cast<SimGui::GuiServerInfoController *>( c )->refreshPlayerPanelOnAdd( clientId );
   c = root->findControlWithTag( WrTagChatSources );
   if( c )
      static_cast<SimGui::GuiAdminController *>( c )->addChatSourceUnlessLocalPlayer( clientId );
}

// A player was removed: mark its entry, refresh the panel, drop the chat source.
//@WRITTEN 0x00540840 SimGui::WaitRoomDelegate::removeWaitRoomEntry
void WaitRoomDelegate::removeWaitRoomEntry( Int32 clientId )
{
   Control *root = m_canvas->getContentControl();
   Control *c;

   c = root->findControlWithTag( WrTagPlayerList );
   if( c )
      static_cast<SimGui::GuiChatController *>( c )->markWaitRoomEntryForDelete( clientId );
   c = root->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( c )
      static_cast<SimGui::GuiServerInfoController *>( c )->refreshPlayerPanelOnRemove( clientId );
   c = root->findControlWithTag( WrTagChatSources );
   if( c )
      static_cast<SimGui::GuiAdminController *>( c )->removeChatSourceUnlessLocalPlayer( clientId );
}

// The vehicle list is looked up without a null test before it is reset and restored.
//@WRITTEN 0x00540898 SimGui::WaitRoomDelegate::waitRoomShowVehicleForClient
void WaitRoomDelegate::waitRoomShowVehicleForClient( Int32 clientId )
{
   Control *root = m_canvas->getContentControl();
   Control *panel = root->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( panel )
      static_cast<GuiServerInfoController *>( panel )->loadVehicleDefIntoPanelIfPresent( clientId );

   Control *vehicleList = root->findControlWithTag( WaitRoomDelegate::TagVehicleList );
   GuiVehCustController *vehicles = static_cast<GuiVehCustController *>( vehicleList );
   vehicles->resetPlayerListState();
   vehicles->restoreSlotVehicleFromEntry( clientId );
}

// The server info text of the player panel is cleared.
//@WRITTEN 0x005408e0 SimGui::WaitRoomDelegate::clearWaitRoomServerInfo
void WaitRoomDelegate::clearWaitRoomServerInfo()
{
   Control *root = m_canvas->getContentControl();
   Control *c = root->findControlWithTag( WaitRoomDelegate::TagPlayerPanel );
   if( c )
      static_cast<SimGui::GuiServerInfoController *>( c )->clearServerInfoText();
}

// Expands a game-info string into the text panel: "<t" + name + ">" is replaced by the tag
// dictionary string of that name, any other character is copied, and the result is formatted into
// the panel at its own width.
//@WRITTEN 0x005408fc SimGui::WaitRoomDelegate::load___qqrpxc
void WaitRoomDelegate::load( const char *text )
{
   Control *content = m_canvas->getContentControl();
   GuiTextFormat *panel = dynamic_cast<GuiTextFormat *>( content->findControlWithTag( IDGIH_RICH_TEXT ) );
   Vector<char> buf;
   buf.setSize( 0x800 );
   buf.clear();
   if( text )
   {
      const char *p = text;
      for( ; *p; )
      {
         if( !strnicmp( p, "<t", 2 ) )
         {
            p += 2;
            char name[ 256 ];
            int n = 0;
            while( n < 0xff && *p && *p != '>' )
            {
               name[ n ] = *p++;
               n++;
            }
            if( *p )
               p++;
            name[ n ] = 0;
            const char *s = 0;
            if( name[ 0 ] )
               s = SimTagDictionary::getString( SimTagDictionary::getDefine( name ) );
            // The copy sits under `if( s )`, not behind `if( !s ) continue;`: the continue form gives `s` and
            // `this` the opposite registers.
            if( s )
               for( ; *s; s++ )
                  buf.push_back( *s );
         }
         else
         {
            buf.push_back( *p );
            p++;
         }
      }
   }
   char nul = 0;
   buf.push_back( nul );
   panel->formatControlString( buf.address(), panel->extent.x );
   layoutLabelAndFieldColumns();
}

// Lays the nine heading / list panels out under the holder: the source panel is set to its own formatted
// height, the holder is made that tall plus its position, and the nine panels are stacked below it, five pixels apart, sharing its left edge and width.
//@WRITTEN 0x00540acc SimGui::WaitRoomDelegate::layoutLabelAndFieldColumns
void WaitRoomDelegate::layoutLabelAndFieldColumns()
{
   Control *content = m_canvas->getContentControl();
   Control *holder = content->findControlWithTag( IDGIH_SCROLL_CONTENT );
   GuiTextFormat *source = dynamic_cast<GuiTextFormat *>( content->findControlWithTag( IDGIH_RICH_TEXT ) );
   source->extent.y = source->getHeight();
   holder->extent.y = source->position.y + source->extent.y + 15;
   if( m_text[ 0 ] )
   {
      Int32 y = source->position.y + source->extent.y + 5;
      for( int i = 0; i < 9; i++ )
      {
         m_text[ i ]->position.set( source->position.x, y );
         m_text[ i ]->extent.x = source->extent.x;
         m_text[ i ]->extent.y = m_text[ i ]->getHeight();
         y += m_text[ i ]->extent.y + 5;
      }
      holder->extent.y = m_text[ 8 ]->position.y + m_text[ 8 ]->extent.y + 15;
   }
   holder->resize( holder->position, holder->extent );
}

// The kick / ban reason dialog is worded for $Gui::Kick (default true): its prompt names the
// player in $Gui::PlayerNameToKickBan, and the confirm button is labelled to match.
//@WRITTEN 0x00540c0c SimGui::WaitRoomDelegate::onDialogPush
void WaitRoomDelegate::onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message )
{
   char buf[ 259 ];
   if( dialogGui->getTag() == DlgKickBanReasonTag )
   {
      GuiTextWrap *prompt = dynamic_cast<GuiTextWrap *>( dialogGui->findControlWithTag( TagKickPromptText ) );
      bool kick = Console->getBoolVariable( "$Gui::Kick", true );
      const char *format = SimTagDictionary::getString( kick ? TagKickPromptText : TagBanPromptText );
      const char *name = Console->getVariable( "$Gui::PlayerNameToKickBan" );
      sprintf( buf, format, name, name );
      prompt->setText( buf );
      GuiButton *accept = dynamic_cast<GuiButton *>( dialogGui->findControlWithTag( TagKickBanAcceptButton ) );
      accept->setText( SimTagDictionary::getString( kick ? TagKickButtonText : TagBanButtonText ) );
   }
}

// The wait room's dialogs close here.  The confirmation dialog is told apart by its prompt text:
// the delete-vehicle prompt deletes the listed vehicle, the unsaved-vehicle prompt latches the END
// GAME confirmation, any other prompt is the suicide one.  The kick / ban reason dialog runs kick
// or ban for the player id the console holds.
//@WRITTEN 0x00540d0c SimGui::WaitRoomDelegate::onDialogPop
Int32 WaitRoomDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   GuiPlayerInfoController *nameField =
      static_cast<GuiPlayerInfoController *>( m_canvas->getContentControl()->findControlWithTag( TagNameField ) );

   switch( dialogGui->getTag() )
   {
      case IDDLG_CONFIRM:
      {
         TextWrap *prompt = dynamic_cast<TextWrap *>( dialogGui->findControlWithTag( TagConfirmPromptText ) );
         if( strcmp( prompt->getText(), SimTagDictionary::getString( TagDeleteVehicleText ) ) == 0 )
         {
            if( message == IDDLG_OK )
            {
               GuiVehCustController *list =
                  static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( TagVehicleList ) );
               if( list )
                  list->deleteSelectedVehicle();
            }
            return 0;
         }
         if( strcmp( prompt->getText(), SimTagDictionary::getString( TagUnsavedVehicleText ) ) == 0 )
         {
            if( message == IDDLG_OK )
               m_confirmed = true;
            return 0;
         }

         if( message == IDDLG_OK )
         {
            m_suicidePosted = true;
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
               pm->postSuicideEvent();
            if( m_vehicleConfirmOpen )
               focusFirstMatchingControl( TagVehicleList );
            else if( nameField )
               nameField->refreshOrDefer( true );
         }
         else
         {
            if( m_vehicleConfirmOpen )
               focusControlByTag( findFirstVisibleControlTag() );
            else if( nameField )
               nameField->refreshOrDefer( false );
         }
         m_vehicleConfirmOpen = false;
         break;
      }

      case DlgKickBanReasonTag:
         if( message != IDDLG_CANCEL )
         {
            GuiTextEdit *edit = dynamic_cast<GuiTextEdit *>( dialogGui->findControlWithTag( TagKickBanReasonEdit ) );
            char reason[ 256 ];
            edit->getText( reason );
            int playerId = Console->getIntVariable( "$Gui::PlayerIdToKickBan" );
            if( playerId )
            {
               if( Console->getBoolVariable( "$Gui::Kick", true ) )
                  Console->evaluatef( "kick(%d,\"%s\");", playerId, reason );
               else
                  Console->evaluatef( "ban(%d, 20, \"%s\");", playerId, reason );
            }
         }
         break;
   }
   return 0;
}

}  // namespace SimGui

// Registered with the namespace in the name, and from outside the namespace block.
//
// The macro stringifies its argument, so IMPLEMENT_PERSISTENT(WaitRoomDelegate) written inside
// `namespace SimGui` registers the bare name "WaitRoomDelegate" -- and Canvas::handleGUIMessage
// asks create() for "SimGui::WaitroomDelegate", which then does not match.  The first version of
// this file did exactly that and the delegate was silently never constructed.
//
// simGuiPersTags.cpp already shows the right form:  IMPLEMENT_PERSISTENT_TAG( SimGui::ESPalette, ... )
// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.
