//
// ssGuiSquadController.cpp -- SimGui::GuiSquadController ('GCsm'), the controller of the single-player squad screen (SPMain.gui).  Its own
//
#include <simAction.h>
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "guiVehIcon.h"
#include "guiSquadController.h"
#include "guiHeadAnimate.h"
#include "guiButton.h"
#include "guiTextWrap.h"
#include "ssCampaignSquadState.h"
#include "ssMissionBriefState.h"

namespace SimGui
{


static const DWORD squadMateHeadTags[ 3 ] = { IDSMC_SQUAD_MATE_1_HEAD, IDSMC_SQUAD_MATE_2_HEAD, IDSMC_SQUAD_MATE_3_HEAD };
static const DWORD squadMateVehicleTags[ 3 ] = { IDSMC_SQUAD_MATE_1_VEH, IDSMC_SQUAD_MATE_2_VEH, IDSMC_SQUAD_MATE_3_VEH };
static const DWORD detailPanelTags[ SQUAD_DETAIL_PANEL_COUNT ] = { IDSMC_PLAYER_CONTROL, IDSMC_SQUAD_MATE_CONTROL, IDSMC_VEH_CONTROL, IDSMC_SQUAD_CONTROL };
static const DWORD vehiclePanelTags[ SQUAD_VEHICLE_PANEL_COUNT ] = {
   IDSMC_PLAYER_SUMMARY_MFD, IDSMC_SQUAD_MATE_SUMMARY_MFD, IDSMC_VEH_SUMMARY_MFD, IDSMC_SQUAD_STATISTICS_MFD, IDSMC_SQUAD_MIS_HISTORY_MFD,
   IDSMC_PILOT_VACANT_MFD, IDSMC_VEH_VACANT_MFD };
static const DWORD headTags[ SQUAD_ICON_COUNT ] = { IDSMC_PLAYER_HEAD, IDSMC_SQUAD_MATE_1_HEAD, IDSMC_SQUAD_MATE_2_HEAD, IDSMC_SQUAD_MATE_3_HEAD };
static const DWORD vehicleIconTags[ SQUAD_ICON_COUNT ] = { IDSMC_PLAYER_VEH, IDSMC_SQUAD_MATE_1_VEH, IDSMC_SQUAD_MATE_2_VEH, IDSMC_SQUAD_MATE_3_VEH };
static const DWORD slotControlTags[ SQUAD_SHOW_PANEL_COUNT ] = {
   IDSMC_PLAYER_HEAD, IDSMC_SQUAD_MATE_1_HEAD, IDSMC_SQUAD_MATE_2_HEAD, IDSMC_SQUAD_MATE_3_HEAD,
   IDSMC_PLAYER_VEH, IDSMC_SQUAD_MATE_1_VEH, IDSMC_SQUAD_MATE_2_VEH, IDSMC_SQUAD_MATE_3_VEH };

#define SQUAD_NO_AUTO_CREATE_VARIABLE   "$Gui::NoAutoCreate"
#define SQUAD_MEMBER_VARIABLE           "$Gui::SquadMember"

// The squad mates (slots 1..3) the roster holds as active pilots.
static inline Int32 countActiveSquadMates()
{
   Int32 count = 0;
   if( gCampaignRoster.pilots[ 1 ] && gCampaignRoster.pilots[ 1 ]->active )
      count++;
   if( gCampaignRoster.pilots[ 2 ] && gCampaignRoster.pilots[ 2 ]->active )
      count++;
   if( gCampaignRoster.pilots[ 3 ] && gCampaignRoster.pilots[ 3 ]->active )
      count++;
   return count;
}

//@WRITTEN 0x00505a3c SimGui::GuiSquadController::GuiSquadController
GuiSquadController::GuiSquadController()
{
   m_selectedSlot = 0;
   m_vehicleStock = 0;
   m_pilotCount = 0;
}

// The implicit destructor: Control's.
//@WRITTEN 0x004cef44 SimGui::GuiSquadController::~GuiSquadController
// (no body: the compiler-generated destructor calls ~Control, then operator delete when asked to)

//@WRITTEN 0x00505a70 SimGui::GuiSquadController::onAdd
bool GuiSquadController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   return true;
}

//@WRITTEN 0x00505a88 SimGui::GuiSquadController::onRemove
void GuiSquadController::onRemove()
{
   Parent::onRemove();
}

// The heads and vehicle icons are bound, the counts taken, and only as many squad mates as the depot and the roster allow are active.
//@WRITTEN 0x00505a90 SimGui::GuiSquadController::onWake
void GuiSquadController::onWake()
{
   bindSquadSlotHelpTags();
   cacheControlsByTag();
   m_vehicleStock--;
   if( countActiveSquadMates() > m_pilotCount )
      m_pilotCount = countActiveSquadMates();
   Int32 active = m_vehicleStock > m_pilotCount ? m_pilotCount : m_vehicleStock;
   if( active > SQUAD_SLOT_COUNT_VISIBLE )
      active = SQUAD_SLOT_COUNT_VISIBLE;
   if( !gCampaignRoster.campaign->usePlanetInv )
      active = SQUAD_SLOT_COUNT_VISIBLE;
   for( Int32 i = 0; i < 3; i++ )
   {
      ActiveCtrl *head = dynamic_cast<ActiveCtrl *>( findControlWithTag( squadMateHeadTags[ i ] ) );
      ActiveCtrl *icon = dynamic_cast<ActiveCtrl *>( findControlWithTag( squadMateVehicleTags[ i ] ) );
      if( i < active )
      {
         head->active = true;
         icon->active = true;
      }
      else
      {
         head->active = false;
         icon->active = false;
      }
   }
   setUpdate();
   m_selectedSlot = 0;
   showOnlySelectedDetailPanel( IDSMC_PLAYER_CONTROL );
}

// The depot's vehicles: every chassis of the mission's planet and of the stash that has any, less the vehicles the squad already holds.
//@WRITTEN 0x00505c44 SimGui::GuiSquadController::resolveCachedVehicleDef
void GuiSquadController::resolveCachedVehicleDef()
{
   if( !Console->getBoolVariable( SQUAD_NO_AUTO_CREATE_VARIABLE, false ) && gCampaignRoster.campaign->usePlanetInv )
   {
      m_vehiclesToChoose = 0;
      // Stable build (memstar ExeFixes.cpp "Null pointer catchers for undefined campaign maps", 1.004 0x50810d patches after the
      // count is cleared): no mission brief (an undefined campaign map) leaves gSsCurrentMissionBrief 0; its planet is read below.
      if( !gSsCurrentMissionBrief )
         return;
#line 117
      SaveGame::Inventory *planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
      for( Int32 i = 0; i < 0x40; i++ )
      {
         if( planet->m_chassisQuota[ i ] > 0 )
            m_vehiclesToChoose += planet->m_chassisQuota[ i ];
         if( gCampaignRoster.stashVehicleQuota.m_chassisQuota[ i ] > 0 )
            m_vehiclesToChoose += gCampaignRoster.stashVehicleQuota.m_chassisQuota[ i ];
      }
      m_vehicleStock = m_vehiclesToChoose;
      for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
         if( gCampaignRoster.vehicles[ slot ].data )
            m_vehiclesToChoose--;
   }
   else
      m_vehiclesToChoose = 0x40;
}

// Counts the pilots the roster could still recruit: all those eligible on this planet, and those not already in the squad.
//@WRITTEN 0x00505cf0 SimGui::GuiSquadController::resolveListVehicleDef
void GuiSquadController::resolveListVehicleDef()
{
   m_pilotsToChoose = 0;
   m_pilotCount = 0;
   SaveGame::Inventory *planet;
   CampaignState **it;
   bool noAutoCreate = Console->getBoolVariable( SQUAD_NO_AUTO_CREATE_VARIABLE, false );
   if( !noAutoCreate )
   {
      // Stable build (memstar ExeFixes.cpp, 1.004 0x5081c3): no mission brief, nothing to count.
      if( !gSsCurrentMissionBrief )
         return;
#line 144
      planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
   }
#line 145
   gCampaignRoster.refillGenericPilots();
   for( it = gCampaignRoster.records.begin(); it < gCampaignRoster.records.end(); it++ )
   {
      Int32 recordId = ( *it )->recordId;
      UInt8 eligible = ( *it )->active;
      if( !noAutoCreate && gCampaignRoster.campaign->usePlanetInv && !planet->m_quotaFlags[ recordId ] )
         eligible = 0;
      if( eligible )
         m_pilotCount++;
      for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
      {
         if( gCampaignRoster.pilots[ slot ] && gCampaignRoster.pilots[ slot ]->recordId == recordId )
         {
            eligible = 0;
            break;
         }
      }
      if( eligible )
         m_pilotsToChoose++;
   }
}

// Shows the one detail page the tag names and hides the rest; the squad mate page also refreshes its buttons.
//@WRITTEN 0x00505df0 SimGui::GuiSquadController::showOnlySelectedDetailPanel
void GuiSquadController::showOnlySelectedDetailPanel( DWORD tag )
{
   for( Int32 i = 0; i < SQUAD_DETAIL_PANEL_COUNT; i++ )
   {
      Control *panel = findControlWithTag( detailPanelTags[ i ] );
      if( panel )
         panel->setVisible( tag == detailPanelTags[ i ] );
   }
   if( tag == IDSMC_SQUAD_MATE_CONTROL )
      populateVehicleDetailPanel();
}

// The same for the pages inside them.
//@WRITTEN 0x00505e44 SimGui::GuiSquadController::showOnlySelectedVehiclePanel
void GuiSquadController::showOnlySelectedVehiclePanel( DWORD tag )
{
   for( Int32 i = 0; i < SQUAD_VEHICLE_PANEL_COUNT; i++ )
   {
      Control *panel = findControlWithTag( vehiclePanelTags[ i ] );
      if( panel )
         panel->setVisible( tag == vehiclePanelTags[ i ] );
   }
}

// The exchange and dismiss buttons of the squad mate page: Exchange pilot and dismiss for a held slot, recruit pilot for an empty one.
//@WRITTEN 0x00505e84 SimGui::GuiSquadController::populateVehicleDetailPanel
void GuiSquadController::populateVehicleDetailPanel()
{
   resolveListVehicleDef();
   if( m_selectedSlot < 1 )
      return;
   GuiButton *exchange = dynamic_cast<GuiButton *>( findControlWithTag( IDSMC_BTN_SQM_EXCHANGE ) );
   GuiButton *dismiss = dynamic_cast<GuiButton *>( findControlWithTag( IDSMC_BTN_SQM_DISMISS ) );
   GuiTextWrap *status = dynamic_cast<GuiTextWrap *>( findControlWithTag( IDSMC_WRP_PILOTSLOT_STATUS ) );
   if( gCampaignRoster.pilots[ m_selectedSlot ] )
   {
      exchange->setText( SimTagDictionary::getString( manager, IDSTR_EXCHANGE_PILOT ) );
      exchange->active = m_pilotsToChoose > 0;
      dismiss->setVisible( true );
   }
   else
   {
      exchange->setText( SimTagDictionary::getString( manager, IDSTR_RECRUIT_PILOT ) );
      dismiss->setVisible( false );
      if( m_pilotsToChoose > 0 )
      {
         exchange->active = true;
         status->setText( SimTagDictionary::getString( manager, IDSTR_VACANT_PILOT ) );
      }
      else
      {
         exchange->active = false;
         status->setText( SimTagDictionary::getString( manager, IDSTR_NO_PILOT_AVAILABLE ) );
      }
   }
   exchange->setUpdate();
   dismiss->setUpdate();
}

// The selected squad mate leaves the squad: the vacant pages show and the roster is marked changed.
//@WRITTEN 0x00505ffc SimGui::GuiSquadController::dismissSelectedSquadMate
void GuiSquadController::dismissSelectedSquadMate()
{
   showOnlySelectedDetailPanel( IDSMC_SQUAD_MATE_CONTROL );
   showOnlySelectedVehiclePanel( IDSMC_PILOT_VACANT_MFD );
   gCampaignRoster.pilots[ m_selectedSlot ] = 0;
   bindSquadSlotHelpTags();
   gCampaignRoster.dirty = true;
}

// Each head plays its pilot's movie and says so in its help, or shows empty; then the squad mate page is refreshed.
//@WRITTEN 0x00506038 SimGui::GuiSquadController::bindSquadSlotHelpTags
void GuiSquadController::bindSquadSlotHelpTags()
{
   for( Int32 i = 0; i < SQUAD_ICON_COUNT; i++ )
   {
      GuiHeadAnimate *head = dynamic_cast<GuiHeadAnimate *>( findControlWithTag( headTags[ i ] ) );
      if( head )
      {
         if( gCampaignRoster.pilots[ i ] )
         {
            head->loadSmackerMovie( gCampaignRoster.pilots[ i ]->headMedia );
            head->setHelpTag( IDHELP_SP_SQUADMATE_SUMMARY );
         }
         else
         {
            head->loadSmackerMovie( 0 );
            head->setHelpTag( IDHELP_SP_PLAYER_EMPTY );
         }
      }
   }
   populateVehicleDetailPanel();
}

// Each vehicle icon previews the squad's stored vehicle, or shows empty; then the depot count and the discard button are refreshed.
//@WRITTEN 0x005060cc SimGui::GuiSquadController::cacheControlsByTag
void GuiSquadController::cacheControlsByTag()
{
   for( Int32 i = 0; i < SQUAD_ICON_COUNT; i++ )
   {
      GuiVehIcon *icon = dynamic_cast<GuiVehIcon *>( findControlWithTag( vehicleIconTags[ i ] ) );
      if( icon )
      {
         if( gCampaignRoster.vehicles[ i ].length )
         {
            icon->setPreviewFromPersistentData( gCampaignRoster.vehicles[ i ].length, gCampaignRoster.vehicles[ i ].data );
            icon->setHelpTag( IDHELP_SP_VEHICLE_SUMMARY );
         }
         else
         {
            icon->setPreviewObject( 0 );
            icon->setHelpTag( IDHELP_SP_VEHICLE_EMPTY );
         }
      }
   }
   resolveCachedVehicleDef();
   updateDiscardVehicleButton();
}

// The discard button and the depot button of the vehicle page follow whether the selected slot holds a vehicle.
//@WRITTEN 0x0050616c SimGui::GuiSquadController::updateDiscardVehicleButton
void GuiSquadController::updateDiscardVehicleButton()
{
   Control *control;
   Control *status;
   if( gCampaignRoster.vehicles[ m_selectedSlot ].data )
   {
      control = findControlWithTag( IDSMC_BTN_VEH_DISCARD );
      if( control )
         control->setVisible( true );
      control = findControlWithTag( IDSMC_BTN_VEH_EXCHANGE );
      if( control )
      {
         static_cast<ActiveCtrl *>( control )->active = true;
         control->setHelpTag( IDHELP_SP_VEHICLE_DEPOT );
      }
   }
   else
   {
      control = findControlWithTag( IDSMC_BTN_VEH_DISCARD );
      control->setVisible( false );
      showOnlySelectedVehiclePanel( IDSMC_VEH_VACANT_MFD );
      control = findControlWithTag( IDSMC_BTN_VEH_EXCHANGE );
      status = findControlWithTag( IDSMC_WRP_VEHICLESLOT_STATUS );
      if( m_vehiclesToChoose > 0 )
      {
         static_cast<ActiveCtrl *>( control )->active = true;
         control->setHelpTag( IDHELP_SP_VEHICLE_DEPOT );
         static_cast<GuiTextWrap *>( status )->setText( SimTagDictionary::getString( manager, IDSTR_VACANT_VEHICLE ) );
      }
      else
      {
         static_cast<ActiveCtrl *>( control )->active = false;
         control->setHelpTag( 0 );
         static_cast<GuiTextWrap *>( status )->setText( SimTagDictionary::getString( manager, IDSTR_NO_VEHICLE_AVAILABLE ) );
      }
   }
}

// The messages of the heads, icons and buttons: choosing a slot puts its pages up; the buttons recruit, send the player to the depot,
// dismiss, or discard; every other message (and each of these but the two that leave the screen) is Responder's.
//@WRITTEN 0x00506270 SimGui::GuiSquadController::onMessage
DWORD GuiSquadController::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSMC_PLAYER_HEAD:
         m_selectedSlot = 0;
         showOnlySelectedDetailPanel( IDSMC_PLAYER_CONTROL );
         showOnlySelectedVehiclePanel( IDSMC_PLAYER_SUMMARY_MFD );
         break;
      case IDSMC_SQUAD_MATE_1_HEAD:
      case IDSMC_SQUAD_MATE_2_HEAD:
      case IDSMC_SQUAD_MATE_3_HEAD:
         m_selectedSlot = msg - IDSMC_PLAYER_HEAD;
         showOnlySelectedDetailPanel( IDSMC_SQUAD_MATE_CONTROL );
         if( gCampaignRoster.pilots[ m_selectedSlot ] )
         {
            showOnlySelectedVehiclePanel( IDSMC_SQUAD_MATE_SUMMARY_MFD );
            GuiPilotSummaryCtrl *summary = dynamic_cast<GuiPilotSummaryCtrl *>( findControlWithTag( IDSPC_PILOT_SUMMARY ) );
            summary->load( gCampaignRoster.pilots[ m_selectedSlot ]->name );
         }
         else
            showOnlySelectedVehiclePanel( IDSMC_PILOT_VACANT_MFD );
         break;
      case IDSMC_BTN_SQM_EXCHANGE:
         if( m_selectedSlot == 0 )
            return 0;
         resolveListVehicleDef();
         if( m_pilotsToChoose > 0 )
         {
            Console->setIntVariable( SQUAD_MEMBER_VARIABLE, m_selectedSlot );
            root->onMessage( this, IDGUI_RECRUIT );
         }
         return 0;
      case IDSMC_BTN_SQM_DISMISS:
         dismissSelectedSquadMate();
         break;
      case IDSMC_BTN_SQ_STATISTICS:
         showOnlySelectedDetailPanel( IDSMC_SQUAD_CONTROL );
         showOnlySelectedVehiclePanel( IDSMC_SQUAD_STATISTICS_MFD );
         break;
      case IDSMC_BTN_SQ_MISSION_HISTORY:
         showOnlySelectedDetailPanel( IDSMC_SQUAD_CONTROL );
         showOnlySelectedVehiclePanel( IDSMC_SQUAD_MIS_HISTORY_MFD );
         break;
      case IDSMC_PLAYER_VEH:
      case IDSMC_SQUAD_MATE_1_VEH:
      case IDSMC_SQUAD_MATE_2_VEH:
      case IDSMC_SQUAD_MATE_3_VEH:
         m_selectedSlot = msg - IDSMC_PLAYER_VEH;
         showOnlySelectedDetailPanel( IDSMC_VEH_CONTROL );
         if( gCampaignRoster.vehicles[ m_selectedSlot ].data )
         {
            GuiVehicleSummaryCtrl *summary = static_cast<GuiVehicleSummaryCtrl *>( findControlWithTag( IDSPC_VEHICLE_SUMMARY ) );
            summary->updateVehicleInfoText( m_selectedSlot );
            showOnlySelectedVehiclePanel( IDSMC_VEH_SUMMARY_MFD );
            findControlWithTag( IDSMC_BTN_VEH_DISCARD );
         }
         updateDiscardVehicleButton();
         break;
      case IDSMC_BTN_VEH_EXCHANGE:
         Console->setIntVariable( SQUAD_MEMBER_VARIABLE, m_selectedSlot );
         root->onMessage( this, IDGUI_VEH_DEPOT );
         return 0;
      case IDSMC_BTN_VEH_DISCARD:
         gCampaignRoster.vehicles[ m_selectedSlot ].data = 0;
         gCampaignRoster.vehicles[ m_selectedSlot ].length = 0;
         cacheControlsByTag();
         gCampaignRoster.dirty = true;
         break;
   }
   return Parent::onMessage( sender, msg );
}

// The heads and icons follow the screen's visibility.
//@WRITTEN 0x00506500 SimGui::GuiSquadController::setVisible
void GuiSquadController::setVisible( bool visState )
{
   for( Int32 i = 0; i < SQUAD_SHOW_PANEL_COUNT; i++ )
   {
      Control *slotControl = findControlWithTag( slotControlTags[ i ] );
      if( slotControl )
         slotControl->setVisible( visState );
   }
   Parent::setVisible( visState );
}

//@WRITTEN 0x00506540 SimGui::GuiSquadController::onPreRender
void GuiSquadController::onPreRender()
{
}

//@WRITTEN 0x00506544 SimGui::GuiSquadController::inspectRead
void GuiSquadController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
}

//@WRITTEN 0x0050654c SimGui::GuiSquadController::inspectWrite
void GuiSquadController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
}

}  // namespace SimGui

//@WRITTEN 0x004c7ad4 SimGui::GuiSquadController::getClass

