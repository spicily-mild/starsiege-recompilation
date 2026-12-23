#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssShellControls.h>
#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <simGuiBitmapCtrl.h>
#include <ssCampaignSquadState.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui
{

//@WRITTEN 0x004dc6f8 GuiPlayerSummaryCtrl::GuiPlayerSummaryCtrl
GuiPlayerSummaryCtrl::GuiPlayerSummaryCtrl()
{
}

//@WRITTEN 0x004dc714 GuiPlayerSummaryCtrl::~GuiPlayerSummaryCtrl
GuiPlayerSummaryCtrl::~GuiPlayerSummaryCtrl()
{
}

//@WRITTEN 0x004dc748 GuiPlayerSummaryCtrl::onWake
void GuiPlayerSummaryCtrl::onWake()
{
   BitmapCtrl *portrait = (BitmapCtrl *) findControlWithTag( IDPLS_CTRL_BMP_HEAD );
   SimpleText *name = (SimpleText *) findControlWithTag( IDPLS_CTRL_TXT_NAME );
   SimpleText *rank = (SimpleText *) findControlWithTag( IDPLS_CTRL_TXT_REP );
   SimpleText *missions = (SimpleText *) findControlWithTag( IDPLS_CTRL_TXT_MISSIONS );
   SimpleText *kills = (SimpleText *) findControlWithTag( IDPLS_CTRL_TXT_KILLS );
   char text[ 50 ];
   CampaignState *pilot = &gCampaignRoster.player;

   portrait->setBitmap( pilot->headMedia );
   name->setText( pilot->name );
   bool otherRace = stricmp( gCampaignRoster.player.race, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) ) != 0;
   rank->position.x = otherRace ? 0x92 : 0x92 - 0x1a;
   rank->extent.set( 0x12c, 0x10 );
   rank->resize( rank->position, rank->extent );
   rank->setText( pilot->pilotRankLabel() );
   sprintf( text, "%d", pilot->combatDrops );
   missions->setText( text );
   sprintf( text, "%d", pilot->kills );
   kills->setText( text );
}

}  // namespace SimGui
