#ifndef _SS_VEHLAB_DELEGATE_H_
#define _SS_VEHLAB_DELEGATE_H_

// SimGui::VehLabDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of VehLab.gui, the vehicle laboratory: the same GuiVehCustController list as the campaign's depot, used to build and save
// the player's own vehicle.  sizeof 0x5c, base Delegate, persistent
// tag 'DGvl'.  The constructor is out of line; the destructor is the compiler's.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    onDialogPop          handleConfirmDialogAction
//    onNewContentControl  loadPlayerVehiclePreference
//    onMessage
class VehLabDelegate : public Delegate
{
   typedef Delegate Parent;

   void saveSelectedVehicleName();

public:
   // Control tags and messages of VehLab.gui.
   enum
   {
      TagVehicleList = IDVCZ_CONTROLLER,                   // GuiVehCustController
      TagPromptText = IDERD_TXT,                    // the text of the confirm dialog
      MsgExit = IDSTR_EXIT,                          // the EXIT button
      MsgLeaveVehLab = IDGUI_MAIN_MENU,                   // sent on to the base: the screen is left
      MsgOpenConfirm = IDDLG_CONFIRM,                   // the canvas shows the confirm dialog
      MsgConfirmYes = IDDLG_OK,                    // the dialog was answered YES
      StringDeletePrompt = IDSTR_CONFIRM_DELETE_VEH,               // the dialog text asking whether to delete the vehicle
      StringSavePrompt = IDSTR_WARN_VEH_UNSAVED                  // the dialog text asking whether to save before leaving
   };

   Canvas *m_canvas;

   VehLabDelegate();
   DECLARE_PERSISTENT( VehLabDelegate );
   bool onAdd();
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
