//
// ssDedicatedDelegate.cpp -- SimGui::DedicatedDelegate, the delegate of Dedicated.gui (the dedicated-server screen).
// RTTI, base Delegate, persistent tag 'DGde' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas is found in onAdd.  The constructor and destructor are the compiler's.
//
// The delete button asks for confirmation: its text is published in $Dlg::Confirm and the canvas opens the confirm dialog.  When that
// dialog closes with YES the server is deleted and the canvas returns to the main menu.
//
#include "dedicatedDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "simTagDictionary.h"
#include "console.h"
#include <windows.h>

#define DEDICATED_CONFIRM_VARIABLE "Dlg::Confirm"
#define DEDICATED_CANVAS_NAME "simCanvas"
#define DEDICATED_DELETE_SERVER_SCRIPT "deleteServer();"
#define DEDICATED_LEAVE_SCRIPT "GuiLoadContentCtrl(simCanvas,\"MainMenu.gui\");"

namespace SimGui
{

//@WRITTEN 0x0053e084 SimGui::DedicatedDelegate::onMessage
DWORD DedicatedDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgDeleteServer:
         Console->setVariable( DEDICATED_CONFIRM_VARIABLE, SimTagDictionary::getString( manager, TagConfirmText ) );
         m_canvas->onMessage( 0, MsgOpenConfirm );
         break;
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x0053e0d8 SimGui::DedicatedDelegate::onAdd
bool DedicatedDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( DEDICATED_CANVAS_NAME ) );
   return true;
}

//@WRITTEN 0x0053e114 SimGui::DedicatedDelegate::onDialogPop
Int32 DedicatedDelegate::onDialogPop( Control *dialogGui, Int32 message )
{
   if( dialogGui->getTag() == MsgOpenConfirm && message == MsgConfirmYes )
   {
      Console->evaluate( DEDICATED_DELETE_SERVER_SCRIPT, false, 0, 0 );
      Console->evaluate( DEDICATED_LEAVE_SCRIPT, true, 0, 0 );
   }
   return 0;
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

