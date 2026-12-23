//
// ssVehLabDelegate.cpp -- SimGui::VehLabDelegate, the delegate of VehLab.gui (the vehicle laboratory).
// RTTI, base Delegate, persistent tag 'DGvl' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas is found in onAdd.  The constructor is out of line, the destructor is the
// compiler's.
//
// The screen edits the player's own vehicle in the depot's vehicle list (GuiVehCustController, tag 0x2259c).  Entering it selects the vehicle
// named by $client::Vehicle.  EXIT saves the vehicle's name to playerPrefs.cs and leaves the screen; when the list holds a vehicle not yet
// saved it first asks for confirmation, and YES to that question saves.  YES to the "delete this vehicle?" question deletes the vehicle.
//
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "vehLabDelegate.h"
#include <grdFile.h>
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "simGuiTextWrap.h"
#include "ssShellControls.h"
#include "console.h"
#include "simTagDictionary.h"
#include <string.h>

#define VEHLAB_CONFIRM_VARIABLE "$Dlg::Confirm"
#define VEHLAB_CONFIRM_EXIT_VARIABLE "$Gui::ConfirmExit"
#define VEHLAB_VEHICLE_VARIABLE "$client::Vehicle"
#define VEHLAB_LOAD_PREFS_SCRIPT "loadPlayerPref();"
#define VEHLAB_EXPORT_PREFS_SCRIPT "export(\"$client::*\",\"playerPrefs.cs\");"
#define VEHLAB_CANVAS_NAME "simCanvas"

namespace SimGui
{

const char *getOrCreateVehicleFileName( Vehicle *vehicle );

//@WRITTEN 0x005435a4 SimGui::VehLabDelegate::VehLabDelegate
VehLabDelegate::VehLabDelegate()
{
}

// EXIT: leave at once, unless the list holds a vehicle that is not saved: then the confirm dialog asks first.
//@WRITTEN 0x005435d4 SimGui::VehLabDelegate::onMessage
DWORD VehLabDelegate::onMessage( SimObject *sender, DWORD msg )
{
   if( msg == MsgExit )
   {
      GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( TagVehicleList ) );
      bool saved = list->m_selectedSlotVehicle ? list->m_vehicleSaved : true;
      if( !saved )
      {
         Console->setVariable( VEHLAB_CONFIRM_VARIABLE, SimTagDictionary::getString( StringSavePrompt ) );
         Console->setBoolVariable( VEHLAB_CONFIRM_EXIT_VARIABLE, true );
         m_canvas->onMessage( 0, MsgOpenConfirm );
         return msg;
      }
      saveSelectedVehicleName();
      return msg;
   }
   return Parent::onMessage( sender, msg );
}

// The destructor is the compiler's own, emitted in ssDelegateRegistrations.cpp.

// Publishes the listed vehicle's name in $client::Vehicle (when there is one), writes the client preferences and leaves the screen.
//@WRITTEN 0x00543668 SimGui::VehLabDelegate::saveSelectedVehicleName
void VehLabDelegate::saveSelectedVehicleName()
{
   GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( TagVehicleList ) );
   if( list->m_selectedSlotVehicle ? getOrCreateVehicleFileName( list->m_selectedSlotVehicle ) : 0 )
      Console->setVariable( VEHLAB_VEHICLE_VARIABLE, list->m_selectedSlotVehicle ? getOrCreateVehicleFileName( list->m_selectedSlotVehicle ) : 0 );
   Console->evaluate( VEHLAB_EXPORT_PREFS_SCRIPT, false, 0, 0 );
   Parent::onMessage( this, MsgLeaveVehLab );
}

//@WRITTEN 0x005436f0 SimGui::VehLabDelegate::onAdd
bool VehLabDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( VEHLAB_CANVAS_NAME ) );
   return true;
}

// The lab opens on the vehicle the player last saved ($client::Vehicle, read back from playerPrefs.cs); with none the list's own selection
// is refreshed.
//@WRITTEN 0x0054372c SimGui::VehLabDelegate::onNewContentControl
void VehLabDelegate::onNewContentControl( Control *, Control * )
{
   Control *content = m_canvas->getContentControl();
   GuiVehCustController *list = static_cast<GuiVehCustController *>( content->findControlWithTag( TagVehicleList ) );
   Console->evaluate( VEHLAB_LOAD_PREFS_SCRIPT, true, 0, 0 );
   const char *name = Console->getVariable( VEHLAB_VEHICLE_VARIABLE );
   if( name && *name )
      list->setDepotVehicle( name );
   if( !list->m_selectedSlotVehicle )
      list->refreshVehicleListAndNotify();
}

// The confirm dialog closed.  Its text tells which question it asked: YES to the delete question deletes the listed vehicle; the save
// question clears $Gui::ConfirmExit, and with YES (and the exit flag still set) saves and leaves.
//@WRITTEN 0x0054378c SimGui::VehLabDelegate::onDialogPop
Int32 VehLabDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   switch( dialogGui->getTag() )
   {
      case MsgOpenConfirm:
      {
         TextWrap *prompt = dynamic_cast<TextWrap *>( dialogGui->findControlWithTag( TagPromptText ) );
         if( prompt && !strcmp( prompt->getText(), SimTagDictionary::getString( StringDeletePrompt ) ) )
         {
            if( message == MsgConfirmYes )
            {
               GuiVehCustController *list = static_cast<GuiVehCustController *>( m_canvas->getContentControl()->findControlWithTag( TagVehicleList ) );
               if( list )
                  list->deleteSelectedVehicle();
            }
         }
         if( !prompt )
            break;
         if( strcmp( prompt->getText(), SimTagDictionary::getString( StringSavePrompt ) ) )
            break;
         if( message == MsgConfirmYes && Console->getBoolVariable( VEHLAB_CONFIRM_EXIT_VARIABLE, false ) )
            saveSelectedVehicleName();
         Console->setBoolVariable( VEHLAB_CONFIRM_EXIT_VARIABLE, false );
      }
   }
   return 0;
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

