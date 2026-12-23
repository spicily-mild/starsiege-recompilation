
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "smkCinDelegate.h"
#include "fearGuiSmacker.h"
#include "ssIntroDelegates.h"
#include "ssCampaignSquadState.h"
#include "ssDynamicDataCollections.h"
#include "ssMissionBriefState.h"
#include "console.h"
#include <grdFile.h>

#define SMKCIN_MOVIE_POSITION_Y 0x30
#define SMKCIN_MOVIE_WIDTH 0x280
#define SMKCIN_MOVIE_HEIGHT 0x17f

extern void stopCurrentSfx();

namespace SimGui
{


//@WRITTEN 0x0054975c SimGui::SmkCinDelegate::onMessage
DWORD SmkCinDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_OKAY:
         returnToCampaignOrMainMenu();
         return 1;
      case IDSTR_CINEMATICS:
         playCreditsAfterEnding();
         return 1;
   }
   return Responder::onMessage( sender, msg );
}

// The original game's own end of a cinematic: with a mission under way (and a game loaded) the screen of the mission is entered; otherwise
// the campaign's data is flushed and the main menu entered.
//@WRITTEN 0x00549794 SimGui::SmkCinDelegate::returnToCampaignOrMainMenu
void SmkCinDelegate::returnToCampaignOrMainMenu()
{
   if( gCampaignRoster.saveGameLoaded && gCampaignRoster.campaign->curMission && *gCampaignRoster.campaign->curMission )
   {
      m_canvas->onMessage( NULL, gCampaignRoster.campaign->scrambleNextMission ? IDGUI_SCRAMBLE : IDGUI_SP_MAIN );
      return;
   }
   flushEncyclopedia();
   flushScanX();
   flushMissionBrief();
   gCampaignRoster.clear();
   m_canvas->onMessage( NULL, IDGUI_MAIN_MENU );
}

// The ending movie is over: the same control plays the credits, unstretched, and its done message leaves the screen.  The control is
// written through the cast unchecked, as in the original.
//@WRITTEN 0x0054980c SimGui::SmkCinDelegate::playCreditsAfterEnding
void SmkCinDelegate::playCreditsAfterEnding()
{
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return;
   Control *content = m_canvas->getContentControl();
   SimGui::SmackerCtrl *smk = dynamic_cast<SimGui::SmackerCtrl *>( content->findControlWithTag( IDSCM_MOVIE_VIEW ) );
   smk->setStretch( false );
   smk->setMovieDoneTag( IDSTR_OKAY );
   smk->open( IDSMK_CREDITS );
}

//@WRITTEN 0x0054987c SimGui::SmkCinDelegate::onKeyDown
void SmkCinDelegate::onKeyDown( const Event &event )
{
   if( event.ascii == SS_SPLASH_KEY_SKIP )
      returnToCampaignOrMainMenu();
   Responder::onKeyDown( event );
}
//@WRITTEN 0x0054989c SimGui::SmkCinDelegate::preRender
void SmkCinDelegate::preRender()
{
   if( m_needFocus )
   {
      m_canvas->resetMouse();
      m_canvas->tabNext();
      m_needFocus = false;
   }
}

//@WRITTEN 0x005498bc SimGui::SmkCinDelegate::onAdd
bool SmkCinDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

// Entering the screen: the cursor is cleared on the root and its direct children, the movie control is laid out and the campaign's
// cinematic is opened in it.  With a mission under way the movie is stretched and has no done tag (a key leaves); an ending movie is not
// stretched and its done tag starts the credits.
//@WRITTEN 0x005498f8 SimGui::SmkCinDelegate::onNewContentControl
void SmkCinDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   if( !newGui )
      return;
   stopCurrentSfx();
   ActiveCtrl *ac = dynamic_cast<ActiveCtrl *>( newGui );
   if( ac )
      ac->setSelectedCursorTag( IDCUR_CLEAR );
   for( Control::iterator i = newGui->begin(); i < newGui->end(); i++ )
   {
      ac = dynamic_cast<ActiveCtrl *>( *i );
      if( ac )
         ac->setSelectedCursorTag( IDCUR_CLEAR );
   }
   m_needFocus = true;
   SimGui::SmackerCtrl *smk = dynamic_cast<SimGui::SmackerCtrl *>( newGui->findControlWithTag( IDSCM_MOVIE_VIEW ) );
   smk->position.set( 0, SMKCIN_MOVIE_POSITION_Y );
   smk->extent.set( SMKCIN_MOVIE_WIDTH, SMKCIN_MOVIE_HEIGHT );
   smk->setStretch( true );
   if( !( gCampaignRoster.campaign->curMission && *gCampaignRoster.campaign->curMission ) )
   {
      smk->setStretch( false );
      smk->setMovieDoneTag( IDSTR_CINEMATICS );
   }
   smk->open( gCampaignRoster.campaign->cinematicSmk );
}


}; // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

