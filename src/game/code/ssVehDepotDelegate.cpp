#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "vehDepotDelegate.h"
#include "simGuiTextWrap.h"
#include "ssShellControls.h"
#include "ssCampaignSquadState.h"
#include "console.h"
#include <grdFile.h>

#define SQUAD_MEMBER_SLOT_MAX           3          // squad members 0..3

namespace SimGui
{


//@WRITTEN 0x0054399c SimGui::VehDepotDelegate::VehDepotDelegate
VehDepotDelegate::VehDepotDelegate()
{
}

// ACCEPT: store the listed vehicle as the squad member's snapshot (or report why it is refused) and leave the screen.
//@WRITTEN 0x005439cc SimGui::VehDepotDelegate::onMessage
DWORD VehDepotDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_ACCEPT:
      {
         GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( IDVCZ_CONTROLLER ) );
         Int32 member = Console->getIntVariable( "$Gui::SquadMember", 0 );
         if( list->hasSelectedVehicle() )
         {
            const char *complaint = list->buildVehicleStatText();
            if( complaint )
            {
               Console->setVariable( "Dlg::Error", complaint );
               m_canvas->onMessage( 0, IDDLG_ERROR );
               return 0;
            }
            freeCampaignVehicleSnapshot( &gCampaignRoster.dirty, member );
            list->serializeSelectedVehicle( &gCampaignRoster.vehicles[ member ].data, &gCampaignRoster.vehicles[ member ].length );
            gCampaignRoster.dirty = 1;
         }
         m_canvas->onMessage( this, IDGUI_SP_MAIN );
         return 0;
      }
   }
   return Parent::onMessage( sender, msg );
}

// The accept and cancel buttons are live only while the depot shows the engine page.
//@WRITTEN 0x00543a9c SimGui::VehDepotDelegate::preRender
void VehDepotDelegate::preRender()
{
   GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( IDVCZ_CONTROLLER ) );
   ActiveCtrl *button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_ACCEPT ) );
   if( !list->controlIsNotEngineSlot() != button->active )
   {
      button->active = !list->controlIsNotEngineSlot();
      button->setUpdate();
   }
   button = static_cast<ActiveCtrl *>( m_canvas->getContentControl()->findControlWithTag( IDSTR_CANCEL ) );
   if( !list->controlIsNotEngineSlot() != button->active )
   {
      button->active = !list->controlIsNotEngineSlot();
      button->setUpdate();
   }
}

// The destructor is the compiler's own, emitted in ssDelegateRegistrations.cpp.

//@WRITTEN 0x00543b54 SimGui::VehDepotDelegate::onAdd
bool VehDepotDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

// The depot opens on the squad member in $Gui::SquadMember: show that member's stored vehicle, or the list's selection when there is none.
//@WRITTEN 0x00543b90 SimGui::VehDepotDelegate::onNewContentControl
void VehDepotDelegate::onNewContentControl( Control *, Control * )
{
   Control *content = m_canvas->getContentControl();
   GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( IDVCZ_CONTROLLER ) );
   Int32 member = Console->getIntVariable( "$Gui::SquadMember", 0 );
   if( member < 0 || member > SQUAD_MEMBER_SLOT_MAX )
      member = 0;
   Int32 size = gCampaignRoster.vehicles[ member ].length;
   if( size && gCampaignRoster.vehicles[ member ].data )
      list->replaceSlotVehicleObject( size, gCampaignRoster.vehicles[ member ].data, true );
   else
      list->refreshVehicleListAndNotify();
}

// The "delete this vehicle?" confirm dialog: yes deletes the list's selected vehicle.
//@WRITTEN 0x00543bf4 SimGui::VehDepotDelegate::onDialogPop
Int32 VehDepotDelegate::onDialogPop( Control *dialog, Int32 message )
{
   switch( dialog->getTag() )
   {
      case IDDLG_CONFIRM:
         if( message == IDDLG_OK )
         {
            TextWrap *prompt = dynamic_cast<TextWrap *>( dialog->findControlWithTag( IDERD_TXT ) );
            if( prompt && !strcmp( prompt->getText(), SimTagDictionary::getString( IDSTR_CONFIRM_DELETE_VEH ) ) )
            {
               GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( IDVCZ_CONTROLLER ) );
               if( list )
                  list->deleteSelectedVehicle();
            }
         }
         break;
   }
   return 0;
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

