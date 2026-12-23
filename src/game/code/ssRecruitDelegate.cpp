//
// ssRecruitDelegate.cpp -- SimGui::RecruitDelegate, the delegate of the squad recruiting screen.
// RTTI, base Delegate, persistent tag 'DGrc' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas and one byte per roster record id that says whether that pilot is
// free to be recruited.  The constructor is out of line and stores nothing but the vtables; the destructor
// has a source body, so it stores the vtables again at entry.
//
// Entering the screen with a loaded campaign marks which pilots may still be recruited: a pilot that is active in the roster, that the
// planet's quota record allows (when the campaign works from planet inventories) and that is not already in the squad.  The list shows
// those pilots' names (all of them when no game is loaded, as for the screen's layout); picking one shows its summary, the recruit
// button takes it into the squad slot named by $Gui::SquadMember.
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "recruitDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "simGuiActiveCtrl.h"
#include "ssShellControls.h"
#include "ssCampaignSquadState.h"
#include "ssCampaignData.h"
#include "ssMissionBriefState.h"
#include "console.h"
#include <grdFile.h>

#define RECRUIT_CANVAS_NAME "simCanvas"
#define RECRUIT_NO_AUTO_CREATE_VARIABLE "$Gui::NoAutoCreate"
#define RECRUIT_SQUAD_MEMBER_VARIABLE "$Gui::SquadMember"

namespace SimGui
{

//@WRITTEN 0x00532ff0 SimGui::RecruitDelegate::RecruitDelegate
RecruitDelegate::RecruitDelegate()
{
}

//@WRITTEN 0x00533020 SimGui::RecruitDelegate::~RecruitDelegate
RecruitDelegate::~RecruitDelegate()
{
}

// Marks, for every record of the roster, whether the pilot is free to be recruited.
//@WRITTEN 0x00533054 SimGui::RecruitDelegate::markAvailableRecruits
void RecruitDelegate::markAvailableRecruits()
{
   SaveGame::Inventory *planet;
   bool noAutoCreate = Console->getBoolVariable( RECRUIT_NO_AUTO_CREATE_VARIABLE, false );
   if( !noAutoCreate )
      planet = gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
   for( CampaignState **record = gCampaignRoster.records.begin(); record < gCampaignRoster.records.end(); record++ )
   {
      Int32 id = ( *record )->recordId;
      UInt8 available = ( *record )->active;
      if( !noAutoCreate && gCampaignRoster.campaign->usePlanetInv && !planet->m_quotaFlags[ id ] )
         available = 0;
      for( Int32 slot = 0; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
      {
         if( gCampaignRoster.pilots[ slot ] && id == gCampaignRoster.pilots[ slot ]->recordId )
         {
            available = 0;
            break;
         }
      }
      m_available[ id ] = available;
   }
}

// Lists the names of the pilots the roster holds that may be recruited (every one when no saved game is loaded).
//@WRITTEN 0x00533118 SimGui::RecruitDelegate::populateRecruitList
void RecruitDelegate::populateRecruitList()
{
   GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagPilotList ) );
   for( CampaignState **record = gCampaignRoster.records.begin(); record < gCampaignRoster.records.end(); record++ )
   {
      // with a saved game loaded only the pilots still available are listed
      if( gCampaignRoster.saveGameLoaded )
      {
         if( !m_available[ ( *record )->recordId ] )
            continue;
      }
      list->addEntryBack( ( *record )->name );
   }
}

//@WRITTEN 0x00533178 SimGui::RecruitDelegate::onAdd
bool RecruitDelegate::onAdd()
{
   if( Parent::onAdd() )
   {
      m_canvas = static_cast<Canvas *>( manager->findObject( RECRUIT_CANVAS_NAME ) );
      if( gCampaignRoster.saveGameLoaded )
         markAvailableRecruits();
      return true;
   }
   return false;
}

// Entering the screen: the list is filled; with no pilot left it gives way to the notice and the recruit button is greyed out,
// otherwise the first pilot is selected and summarised.
//@WRITTEN 0x005331c4 SimGui::RecruitDelegate::onNewContentControl
void RecruitDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   populateRecruitList();
   Control *content = m_canvas->getContentControl();
   GuiTextList *list = static_cast<GuiTextList *>( content->findControlWithTag( TagPilotList ) );
   Control *notice = content->findControlWithTag( TagEmptyNotice );
   ActiveCtrl *button = static_cast<ActiveCtrl *>( content->findControlWithTag( TagRecruitButton ) );
   button->setUpdate();
   if( list->getNumEntries() == 0 )
   {
      list->setVisible( false );
      notice->setVisible( true );
      button->active = false;
   }
   else
   {
      list->setVisible( true );
      notice->setVisible( false );
      list->setSelectedIndex( 0 );
      button->active = true;
      GuiPilotSummaryCtrl *summary = static_cast<GuiPilotSummaryCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagPilotSummary ) );
      summary->load( list->getSelectedText() );
   }
}

// Picking a row summarises that pilot.  Recruit takes the selected pilot into the squad slot $Gui::SquadMember and leaves the screen.
//@WRITTEN 0x0053328c SimGui::RecruitDelegate::onMessage
DWORD RecruitDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgSelect:
      {
         GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagPilotList ) );
         GuiPilotSummaryCtrl *summary = static_cast<GuiPilotSummaryCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagPilotSummary ) );
         summary->load( list->getSelectedText() );
         return 0;
      }
      case MsgRecruit:
      {
         Int32 slot = Console->getIntVariable( RECRUIT_SQUAD_MEMBER_VARIABLE, 0 );
         GuiTextList *list = static_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagPilotList ) );
         gCampaignRoster.selectSquadMate( slot, list->getSelectedText() );
         return Parent::onMessage( this, MsgLeave );
      }
   }
   return Parent::onMessage( sender, msg );
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

