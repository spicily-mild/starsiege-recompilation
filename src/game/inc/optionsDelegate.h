//
// optionsDelegate.h -- SimGui::OptionsDelegate, the options screen's delegate (dlgOptions.cpp).
//
#ifndef _OPTIONSDELEGATE_H_
#define _OPTIONSDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class OptionsDelegate : public Delegate
{

private:
   typedef Delegate Parent;
   SimGui::Canvas *root;                 // set in onAdd

   // The non-virtual helpers, all taking `this` in a register in the original code.
   DWORD firstVisibleControlMessage();
   void selectOptionsTab( DWORD tab );
   void refreshOptionControlsFromTagTable();
   void focusControlByTagIfEnabled( DWORD tag );
   const char *getSelectedOptionScriptValue();
   void syncSoundSystemSelection();
   void selectDirectSoundEntry();
   void resetOptionsGuiVars();
   bool applyOptionsSettings();
   void loadGameplayOptionCheckboxes();
   void loadPacketRateSetting();
   void populateKeyMapList();
   void populateDisplayModeLists();
   void populateSoundSystemList();
   void applySoundSystemSelection();
   void populateDeviceLists();
   void populate3DHardwareList();
   void handle3DHardwareSelection();
   void applySelectedDevice();
   void applySelectedResolution();
   void applyWindowedModeSelection();
   void saveDisplayOptions();
   void loadDisplayOptions();
   const char *rendererNameToDisplayText( const char *name );
   const char *rendererNameToIndex( const char *name );

public:
   OptionsDelegate();                                    // out of line; the original one leaves `root` to onAdd
   // The original overrides exactly onAdd,
   // onDialogPop (IRC server edit), onNewContentControl and
   // onMessage.  processEvent and processQuery are SimObject's
   // in BOTH the original OptionsDelegate and Delegate tables.
   bool onAdd();
   Int32 onDialogPop( Control *dialogGui, Int32 message);
   void onNewContentControl(Control *oldGui, Control *newGui);
   DWORD onMessage(SimObject *sender, DWORD msg);

   DECLARE_PERSISTENT(OptionsDelegate);
};

}  // namespace SimGui

#endif
