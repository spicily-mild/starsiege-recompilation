#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssShellControls.h>
#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <guiButton.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui
{

//@WRITTEN 0x004dce2c GuiSquadSummaryCtrl::GuiSquadSummaryCtrl
GuiSquadSummaryCtrl::GuiSquadSummaryCtrl()
{
}

//@WRITTEN 0x004dce48 GuiSquadSummaryCtrl::~GuiSquadSummaryCtrl
GuiSquadSummaryCtrl::~GuiSquadSummaryCtrl()
{
}

//@WRITTEN 0x004dce7c GuiSquadSummaryCtrl::onWake
void GuiSquadSummaryCtrl::onWake()
{
   char text[ 256 ];
   SimpleText *names[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];
   SimpleText *killCounts[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];

   squadLogo = dynamic_cast<GuiButton *>( root->getContentControl()->findControlWithTag( IDSQS_BTN_SQUAD_LOGO ) );
   if( squadLogo )
      squadLogo->setControlBitmapByName( gCampaignRoster.squadLogoPath, 0, 0 );
   squadName = dynamic_cast<SimpleText *>( root->getContentControl()->findControlWithTag( IDSQS_TXT_SQUAD_NAME ) );
   if( squadName )
      squadName->setText( gCampaignRoster.squadName );
   for( Int32 i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
   {
      names[ i ] = dynamic_cast<SimpleText *>( root->getContentControl()->findControlWithTag( IDSQS_TXT_SQUAD_NAME1 + i ) );
      if( names[ i ] )
         names[ i ]->setText( "" );
      killCounts[ i ] = dynamic_cast<SimpleText *>( root->getContentControl()->findControlWithTag( IDSQS_TXT_SQUAD_KILLS1 + i ) );
      if( killCounts[ i ] )
         killCounts[ i ]->setText( "" );
   }
   // The filled slots are listed from the top: a slot with no pilot takes no row.
   Int32 row = 0;
   Int32 j = 0;
   for( ; SS_CAMPAIGN_SQUAD_SLOT_COUNT > j; j++ )
   {
      if( gCampaignRoster.pilots[ j ] && names[ row ] && killCounts[ row ] )
      {
         sprintf( text, "%d", gCampaignRoster.pilots[ j ]->kills );
         names[ row ]->setText( gCampaignRoster.pilots[ j ]->name );
         killCounts[ row ]->setText( text );
         row++;
      }
   }
}

}  // namespace SimGui
