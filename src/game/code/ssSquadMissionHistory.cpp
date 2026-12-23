#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <guiTextWrap.h>
#include <ssCampaignSquadState.h>
#include <guiButton.h>
#include <grdFile.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui
{

//@WRITTEN 0x004dd178 GuiSquadMissionHistoryCtrl::GuiSquadMissionHistoryCtrl
GuiSquadMissionHistoryCtrl::GuiSquadMissionHistoryCtrl()
{
}

//@WRITTEN 0x004dd194 GuiSquadMissionHistoryCtrl::~GuiSquadMissionHistoryCtrl
GuiSquadMissionHistoryCtrl::~GuiSquadMissionHistoryCtrl()
{
}

//@WRITTEN 0x004dd1c8 GuiSquadMissionHistoryCtrl::onWake
void GuiSquadMissionHistoryCtrl::onWake()
{
   Control *content = root->getContentControl();
   GuiButton *logo = dynamic_cast<GuiButton *>( content->findControlWithTag( IDSMH_BTN_SQUAD_LOGO ) );
   if( logo )
      logo->setControlBitmapByName( gCampaignRoster.squadLogoPath, 0, 0 );
   SimpleText *name = dynamic_cast<SimpleText *>( content->findControlWithTag( IDSMH_TXT_SQUAD_NAME ) );
   if( name )
      name->setText( gCampaignRoster.squadName );
   GuiTextWrap *history = dynamic_cast<GuiTextWrap *>( content->findControlWithTag( IDSMH_WRP_SQUAD_HIST ) );
   if( history )
   {
      RectI unreferencedRect;   // original frame: 16 unreferenced bytes below the text buffer
      char text[ 1028 ];       // and 4 more above it (frame 0x418); the buffer is never indexed past 1023
      text[ 0 ] = '\0';
      Int32 i = 0;
      Int32 length = 0;
      for( ; i < gCampaignRoster.stringEntries.size() - 1; i++ )
         length += sprintf( text + length, "%s\n", gCampaignRoster.stringEntries[ i ] );
      if( !strlen( text ) )
         strcpy( text, SimTagDictionary::getString( IDSTR_ADN_NONE_MIXED_CASE ) );
      history->setText( text );
      history->extent.y = history->getMinYExtent();
      history->resize( history->position, history->extent );
      extent.y = history->position.y + history->extent.y + 5;
      resize( position, extent );
   }
}

}  // namespace SimGui
