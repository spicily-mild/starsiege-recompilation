//
// ssOmniwebDelegate.cpp -- SimGui::OmniwebDelegate, the delegate of the Omniweb screen (the campaign's scan list and encyclopedia).
// RTTI, base Delegate, persistent tag 'DGow' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas.  The constructor is out of line, the destructor is the compiler's.
//
// The screen opens on the scan view.  Picking a scan row plays the movie its entry type names (GuiScanXList::getActionRowResourceTag);
// the encyclopedia tab shows the list of encyclopedia entries and, below it, the text of the selected one, formatted to the width of the
// text control.  The back button leaves for the screen the campaign came from.
//
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "omniwebDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "SimGuiTextFormat.h"
#include "ssShellControls.h"
#include "ssCampaignSquadState.h"
#include "ssCampaignData.h"
#include "fearGuiSmacker.h"
#include "console.h"
#include <grdFile.h>

#define OMNIWEB_CANVAS_NAME "simCanvas"

namespace SimGui
{

//@WRITTEN 0x00543d98 SimGui::OmniwebDelegate::OmniwebDelegate
OmniwebDelegate::OmniwebDelegate()
   : m_canvas( 0 )
{
}

// Nothing happens when the screen gains the delegation (original: a bare return).
//@WRITTEN 0x00543dd0 SimGui::OmniwebDelegate::onGainDelegation
void OmniwebDelegate::onGainDelegation()
{
}

// Shows the scan view's controls and the movie of the selected scan row.
//@WRITTEN 0x00543dd4 SimGui::OmniwebDelegate::onNewContentControl
void OmniwebDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   setViewControls( true );
   showScanMovie();
}

// The destructor is the compiler's own, emitted in ssDelegateRegistrations.cpp.

//@WRITTEN 0x00543dec SimGui::OmniwebDelegate::onAdd
bool OmniwebDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( OMNIWEB_CANVAS_NAME ) );
   return true;
}

//@WRITTEN 0x00543e28 SimGui::OmniwebDelegate::onRemove
void OmniwebDelegate::onRemove()
{
   Parent::onRemove();
}

// The scan view shows its tab and the movie; the encyclopedia view shows its tab and panel instead.
//@WRITTEN 0x00543e30 SimGui::OmniwebDelegate::setViewControls
void OmniwebDelegate::setViewControls( bool scanView )
{
   Control *content = m_canvas->getContentControl();
   content->findControlWithTag( TagEncyclopediaTab )->setVisible( !scanView );
   content->findControlWithTag( TagEncyclopediaPanel )->setVisible( !scanView );
   content->findControlWithTag( TagScanTab )->setVisible( scanView );
   content->findControlWithTag( TagScanMovie )->setVisible( scanView );
}

// The tabs switch the view, a pick in either list refreshes the view's detail, and the back button leaves the screen.
//@WRITTEN 0x00543eb4 SimGui::OmniwebDelegate::onMessage
DWORD OmniwebDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgEncyclopediaTab:
         setViewControls( false );
         showEncyclopediaText();
         break;
      case MsgScanTab:
         setViewControls( true );
         showScanMovie();
         break;
      case MsgScanSelected:
         showScanMovie();
         break;
      case MsgEncyclopediaSelected:
         showEncyclopediaText();
         break;
      case MsgBack:
      {
         m_canvas->onMessage( this, gCampaignRoster.campaign->scrambleNextMission ? MsgLeaveLoaded : MsgLeave );
         return 0;
      }
   }
   return Parent::onMessage( sender, msg );
}

// Plays the movie of the selected scan row, when its entry type has one.
//@WRITTEN 0x00543f4c SimGui::OmniwebDelegate::showScanMovie
void OmniwebDelegate::showScanMovie()
{
   Control *content = m_canvas->getContentControl();
   SimGui::SmackerCtrl *movie;
   GuiScanXList *scan;
   movie = dynamic_cast<SimGui::SmackerCtrl *>( content->findControlWithTag( TagScanMovie ) );
   scan = dynamic_cast<GuiScanXList *>( content->findControlWithTag( TagScanList ) );
   DWORD movieTag = scan->getActionRowResourceTag();
   if( movieTag )
      movie->open( movieTag );
}

// Formats the text of the selected encyclopedia entry to the text control's width and sizes the control to it.
//@WRITTEN 0x00543fd4 SimGui::OmniwebDelegate::showEncyclopediaText
void OmniwebDelegate::showEncyclopediaText()
{
   Control *content = m_canvas->getContentControl();
   TextFormat *text = dynamic_cast<TextFormat *>( content->findControlWithTag( TagEncyclopediaText ) );
   const char *eventText = dynamic_cast<GuiEncyList *>( content->findControlWithTag( TagEncyclopediaList ) )->selectedEntryEventText();
   text->formatControlString( eventText, text->extent.x, false, false );
   text->extent.y = text->getHeight() + TEXT_PADDING;
   text->position.set( 0, 0 );
   text->resize( text->position, text->extent );
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

