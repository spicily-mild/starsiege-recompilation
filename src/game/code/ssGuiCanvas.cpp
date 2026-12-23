//----------------------------------------------------------------------------------------------
// ssGuiCanvas.cpp -- SimGui::GuiCanvas, the original canvas class (see inc/ssGuiCanvas.h).
//
// The original unit also holds the implicit destructor and type descriptor of SimGui::IntroDelegate:
// onDeviceChange casts the canvas's delegate to it.
//----------------------------------------------------------------------------------------------
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "guiCanvas.h"
#include "introDelegate.h"
#include "ssVehicleClass.h"
#include "FearPlayerPSC.h"
#include "ssCdRomInfo.h"
#include "cdAudio.h"
#include <dbt.h>
#include <ssTags.h>
#include <grdFile.h>

extern CDAudio *getRedbookDevice();
#include <ssCpuPreferences.h>

namespace SimGui
{

extern bool g_canvasMouseReleased;

//@WRITTEN 0x004c0980 SimGui::GuiCanvas::GuiCanvas
GuiCanvas::GuiCanvas()
{
}

//@WRITTEN 0x004c09a8 SimGui::GuiCanvas::~GuiCanvas
GuiCanvas::~GuiCanvas()
{
}

// Slot 140: the original override only forwards to Canvas::render.
//@WRITTEN 0x004c09e8 SimGui::GuiCanvas::render
void GuiCanvas::render()
{
   Parent::render();
}

// A medium change (WM_DEVICECHANGE).  The CD-ROM state record (ssCdRomInfo.h) is rescanned on a disc arrival (the audio
// device is reopened on the new disc and the resource search path refreshed) and, on a removal that is not announced to
// the intro screen, on a volume media change: a missing game disc fullscreen drops to the desktop, stops the music and
// loops on a MessageBox (OK retries, anything else exits) until a disc the mode accepts is back.
// Every path ends in the base handler except a disc already acceptable after the rescan.
//@WRITTEN 0x004c09f0 SimGui::GuiCanvas::onDeviceChange
void GuiCanvas::onDeviceChange( WPARAM wParam, LPARAM lParam )
{
   Redbook *redbook;
   bool wasFullScreen;
   const char *text;
   if( !Console->getBoolVariable( "$IsDedicatedServer", false ) )
   {
      if( wParam == DBT_DEVICEARRIVAL )                                        // 0x8000
      {
         if( g_ssCdRom.mode == 0 || ( g_ssCdRom.mode & g_ssCdRom.foundMask ) )
         {
            g_ssCdRom.read( manager );
            Redbook *redbook = getRedbookDevice();
            if( redbook )
               redbook->open( this );
            loadModule( Console->getVariable( "$consoleWorld::appendedSearchPath" ) );
         }
      }
      else if( wParam == DBT_DEVICEREMOVECOMPLETE )                            // 0x8004
      {
         if( getDelegate() && dynamic_cast<IntroDelegate *>( getDelegate() ) )
         {
            if( isFullScreen() )
               setFullScreen( false );
            Parent::onDeviceChange( wParam, lParam );
            return;
         }
         DEV_BROADCAST_HDR *header = (DEV_BROADCAST_HDR *) lParam;
         DEV_BROADCAST_VOLUME *volume = (DEV_BROADCAST_VOLUME *) lParam;
         if( header->dbch_devicetype == DBT_DEVTYP_VOLUME )
         {
            if( ( volume->dbcv_flags & DBTF_MEDIA ) && !g_ssCdRom.promptLatched )
            {
               g_ssCdRom.read( manager );
               if( g_ssCdRom.mode == 0 || ( g_ssCdRom.mode & g_ssCdRom.foundMask ) )
                  return;

               g_ssCdRom.promptLatched = true;
               g_canvasMouseReleased = true;
               redbook = getRedbookDevice();
               if( redbook )
                  redbook->close();
               wasFullScreen = false;
               if( isFullScreen() )
               {
                  wasFullScreen = true;
                  setFullScreen( false );
               }
               while( ( g_ssCdRom.mode & g_ssCdRom.foundMask ) == 0 )
               {
                  switch( g_ssCdRom.mode )
                  {
                     case CdDiscFirst:  text = SimTagDictionary::getString( manager, IDSTR_CD_INSERT_1 );  break;
                     case CdDiscSecond:  text = SimTagDictionary::getString( manager, IDSTR_CD_INSERT_2 );  break;
                     case CdDiscEither:
                     default: text = SimTagDictionary::getString( manager, IDSTR_CD_INSERT_ANY );
                  }
                  if( MessageBox( getHandle(), text, SimTagDictionary::getString( manager, IDSTR_CD_REMOVED ), MB_OKCANCEL | MB_ICONHAND ) != IDOK )
                     exit( 1 );
                  g_ssCdRom.read( manager );
               }
               if( redbook )
                  redbook->open( this );
               loadModule( Console->getVariable( "$consoleWorld::appendedSearchPath" ) );
               g_ssCdRom.promptLatched = false;
               g_canvasMouseReleased = false;
               if( wasFullScreen )
                  setFullScreen( true );
            }
         }
      }
   }
   Parent::onDeviceChange( wParam, lParam );
}

//@WRITTEN 0x004c0ca4 SimGui::GuiCanvas::onActivate
void GuiCanvas::onActivate( UINT state, HWND hwndActDeact, BOOL fMinimized )
{
   Parent::onActivate( state, hwndActDeact, fMinimized );
}

//@WRITTEN 0x004c0cb8 SimGui::GuiCanvas::onActivateApp
void GuiCanvas::onActivateApp( BOOL fActivate, DWORD dwThreadId )
{
   if( fActivate == FALSE )
   {
      PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
      if( psc )
      {
         SimObject *controlObject = psc->ssGetControlObject();
         if( controlObject )
         {
            SimActionEvent ev;
            ev.fValue = 1.0f;
            ev.action = IDACTION_STOP;
            controlObject->processEvent( &ev );
         }
      }
   }
   Parent::onActivateApp( fActivate, dwThreadId );
}

}  // namespace SimGui
