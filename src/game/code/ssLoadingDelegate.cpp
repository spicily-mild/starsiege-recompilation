//
// ssLoadingDelegate.cpp -- SimGui::LoadingDelegate, the delegate of Loading.gui (the "LOADING..." screen).
// RTTI, base Delegate, persistent tag 'DGld' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas is found in onAdd.  The constructor and destructor are the compiler's.
//
// Every guiLoad("Loading.gui") (a mission start from the campaign, the training or the host screen, a join) finds this delegate by the
// gui's name; without it the canvas keeps the previous screen's delegate and hands it this gui as its new content.
//
// The screen shows the cancel button only while a server is being joined ($Gui::LoadingFromJoin), the two backdrop pictures for a
// plain mission load, and the progress bar for a join or the loading of a recording.
//
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "loadingDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "ssCampaignSquadState.h"
#include "ESCSDelegate.h"
#include "console.h"
#include <windows.h>

#define LOADING_FROM_JOIN_VARIABLE "Gui::LoadingFromJoin"
#define LOADING_RECORDING_VARIABLE "$Gui::RecLoading"
#define LOADING_CLIENT_DELEGATE_NAME "cDel"
#define LOADING_CANVAS_NAME "simCanvas"

namespace SimGui
{

// CANCEL: the client's connection in flight is dropped and the canvas leaves the screen.  Everything else goes to the base class.
//@WRITTEN 0x00543330 SimGui::LoadingDelegate::onMessage
DWORD LoadingDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgCancel:
      {
         ESCSDelegate *client = static_cast<ESCSDelegate *>( manager->findObject( LOADING_CLIENT_DELEGATE_NAME ) );
         if( client )
            client->simDisconnect();
         m_canvas->onMessage( 0, MsgLeaveLoading );
         break;
      }
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x00543380 SimGui::LoadingDelegate::onAdd
bool LoadingDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( LOADING_CANVAS_NAME ) );
   return true;
}

// The screen is repainted whole on every frame.
//@WRITTEN 0x005433bc SimGui::LoadingDelegate::preRender
void LoadingDelegate::preRender()
{
   m_canvas->resetUpdateRegions();
}

// Which controls the screen shows depends on how it was reached: from a join the cancel button and the progress bar are shown, a plain
// mission load (a campaign loaded, or a recording loading) shows the backdrop pictures instead.
//@WRITTEN 0x005433c8 SimGui::LoadingDelegate::onNewContentControl
void LoadingDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   bool fromJoin = Console->getBoolVariable( LOADING_FROM_JOIN_VARIABLE, false );
   Control *content = m_canvas->getContentControl();
   Control *cancel = content->findControlWithTag( TagCancelButton );
   if( cancel )
      cancel->setVisible( fromJoin );
   Control *ctrl = content->findControlWithTag( TagBackdrop );
   bool joining = !gCampaignRoster.saveGameLoaded;
   if( joining )
   {
      if( Console->getBoolVariable( LOADING_RECORDING_VARIABLE, false ) )
         joining = false;
   }
   ctrl->setVisible( !joining );
   ctrl = content->findControlWithTag( TagBackdropFrame );
   ctrl->setVisible( !joining );
   ctrl = content->findControlWithTag( TagProgress );
   ctrl->setVisible( joining );
   ctrl = content->findControlWithTag( TagProgress );
   ctrl->setVisible( joining );
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

