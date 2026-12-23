#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simAction.h>
#include <grdFile.h>
#include "trainingDelegate.h"
#include "ssShellControls.h"
#include "guiButton.h"
#include "guiBitmapCtrl.h"
#include "ssCampaignSquadState.h"
#include "ssMissionBriefState.h"

extern void startShellMusic();
#include <ssCpuPreferences.h>

#define TRAINING_CAMPAIGN_RESOURCE_PATH "training"
#define TRAINING_LAST_MISSION_VARIABLE "$Gui::LastTrainingMission"
#define TRAINING_STATUS_SCRIPT "TRMissionObjStatus();"
#define TRAINING_ALL_COMPLETED "ALL_COMPLETED"
#define TRAINING_TEMP_VARIABLE "$temp"
#define TRAINING_EXEC_SCRIPT "exec($temp);"
#define TRAINING_MENU_TAB_VARIABLE "$Gui::MainMenuTab"
#define TRAINING_SQUAD_SLOT_COUNT 3                // the squad mates a training mission can name (the player is slot 0)

//@WRITTEN 0x0054cbf8 TrainingMission::TrainingMission
TrainingMission::TrainingMission()
   : name( 0 ), desc( 0 ), bmp( 0 ), playerVeh( 0 )
{
   for( Int32 i = 0; i < 3; ++i )
      squadMate[i] = 0;
   for( Int32 i = 0; i < 3; ++i )
      squadMateVeh[i] = 0;
}

namespace SimGui
{

extern void applyDefaultServerRules();


//@WRITTEN 0x0054cc44 SimGui::TrainingDelegate::TrainingDelegate
TrainingDelegate::TrainingDelegate()
   : m_missions( 5 )
{
   m_canvas = 0;
}

// The destructor is the compiler's own: the mission vector, SimObject's destructor, the deleting-flag test.

// Entering the screen: the shell music, the main-menu tab, the cursor on and the space/M bindings cleared, then the list.
//@WRITTEN 0x0054cc88 SimGui::TrainingDelegate::onNewContentControl
void TrainingDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   startShellMusic();
   Console->setIntVariable( TRAINING_MENU_TAB_VARIABLE, IDMMT_MAIN );
   Console->evaluate( "clientCursorOn();", true, NULL, 0 );
   Console->evaluate( "unbind(keyboard, make, space);", true, NULL, 0 );
   Console->evaluate( "unbind(keyboard, make, m);", true, NULL, 0 );
   fillMissionList();
}

//@WRITTEN 0x0054ccec SimGui::TrainingDelegate::onAdd
bool TrainingDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

// Start is on only while a mission is chosen.
//@WRITTEN 0x0054cd28 SimGui::TrainingDelegate::updateStartButtonEnabled
void TrainingDelegate::updateStartButtonEnabled()
{
   GuiButton *start = dynamic_cast<GuiButton *>( m_canvas->getContentControl()->findControlWithTag( TagStartButton ) );
   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagMissionList ) );
   Int32 selected = list->getSelectedIndex();
   if( ( selected >= 0 ) != start->active )
   {
      start->active = selected >= 0;
      start->setUpdate();
   }
}

// The picture of the chosen mission (the first when none is chosen).
//@WRITTEN 0x0054cdc8 SimGui::TrainingDelegate::updateMissionPreviewBitmap
void TrainingDelegate::updateMissionPreviewBitmap()
{
   GuiBitmapCtrl *picture = dynamic_cast<GuiBitmapCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagMissionPicture ) );
   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagMissionList ) );
   Int32 selected = list->getSelectedIndex();
   if( selected < 0 )
      selected = 0;
   if( selected >= m_missions.size() )
      selected = 0;
   if( m_missions.size() )
      picture->load( m_missions[ selected ]->bmp );
}

// START: the chosen mission becomes the campaign's current mission, its script is executed, the briefing and the squad it names are
// loaded, and the mission starts as the campaign's start starts one.
//@WRITTEN 0x0054ce64 SimGui::TrainingDelegate::startSelectedMission
void TrainingDelegate::startSelectedMission()
{
   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagMissionList ) );
   Int32 selected = list->getSelectedIndex();
   TrainingMission *mission = m_missions[ selected ];
   gCampaignRoster.campaign->curMission = mission->name;
   Console->setVariable( TRAINING_LAST_MISSION_VARIABLE, mission->desc );
   Console->printf( "loading mission: %s", gCampaignRoster.campaign->curMission );
   Console->setVariable( TRAINING_TEMP_VARIABLE, gCampaignRoster.campaign->curMission );
   Console->evaluate( TRAINING_EXEC_SCRIPT, true, NULL, 0 );
   loadMissionBrief();
   gCampaignRoster.setSquadVehicleFromFile( manager, 0, mission->playerVeh );
   for( Int32 i = 0; i < TRAINING_SQUAD_SLOT_COUNT; i++ )
   {
      if( mission->squadMate[ i ] && *mission->squadMate[ i ] && mission->squadMateVeh[ i ] && *mission->squadMateVeh[ i ] )
      {
         gCampaignRoster.selectSquadMate( i + 1, mission->squadMate[ i ] );
         gCampaignRoster.setSquadVehicleFromFile( manager, i + 1, mission->squadMateVeh[ i ] );
      }
   }
   applyDefaultServerRules();
}

//@WRITTEN 0x0054cf80 SimGui::TrainingDelegate::onMessage
DWORD TrainingDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgStart:
         startSelectedMission();
         return 0;
      case MsgMissionSelected:
         updateMissionPreviewBitmap();
         break;
      case MsgBackToShell:
         gCampaignScreenRoster.clear();
         gCampaignRoster.clear();
         gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_TRAINING_MISSION );
         flushMissionBrief();
         break;
   }
   updateStartButtonEnabled();
   return Parent::onMessage( sender, msg );
}

// Loads the training campaign (training\campaign.cs), takes its missions into the vector and the list, and selects the row after the
// mission played last (the same row when the training is not finished; the script reports ALL_COMPLETED once every mission is).
//@WRITTEN 0x0054cff8 SimGui::TrainingDelegate::fillMissionList
void TrainingDelegate::fillMissionList()
{
   const char *lastMission = Console->getVariable( TRAINING_LAST_MISSION_VARIABLE );
   bool allCompleted = gCampaignRoster.saveGameLoaded && gCampaignRoster.campaign->isTraining
      && !stricmp( Console->evaluate( TRAINING_STATUS_SCRIPT, true, NULL, 0 ), TRAINING_ALL_COMPLETED );
   flushMissionBrief();
   gCampaignDataBlocks.clearAllOwnedCategories();
   loadModule( TRAINING_CAMPAIGN_RESOURCE_PATH );
   gCampaignRoster.loadCampaignScript( "", SimTagDictionary::getString( IDSTR_TRAINEE ), "", "", "", true );

   Vector<DataBlockManager::Entry> &blocks = gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_TRAINING_MISSION ];
   Int32 i;
   for( i = 0; i < blocks.size(); i++ )
   {
      TrainingMission *mission = static_cast<TrainingMission *>( blocks[ i ].object );
      m_missions.push_back( mission );
   }

   GuiTextList *list = dynamic_cast<GuiTextList *>( m_canvas->getContentControl()->findControlWithTag( TagMissionList ) );
   for( i = 0; i < m_missions.size(); i++ )
      list->addEntryBack( m_missions[ i ]->desc );

   Int32 selected = 0;
   if( lastMission && *lastMission )
   {
      selected = list->findEntry( lastMission );
      if( allCompleted )
         selected++;
      if( selected >= list->getNumEntries() )
         selected = 0;
   }
   if( selected < 0 )
      selected = 0;
   list->setSelectedIndex( selected );
   list->actionOnSelect = true;
   updateMissionPreviewBitmap();
   updateStartButtonEnabled();
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

