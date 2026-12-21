//
// inputConfigDelegate.h -- SimGui::InputConfigDelegate, the input configuration screen's delegate (ssInputConfigDelegate.cpp).
//
#ifndef _INPUTCONFIGDELEGATE_H_
#define _INPUTCONFIGDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simInput.h"
#include "simAction.h"
#include "tVector.h"
#include "ssInputConfig.h"

namespace SimGui
{

// The captured binding is the engine's action-map node: the flags, the action event it is being bound to, the
// input event that was captured, and the two data words (0x74 bytes, the stride of getSelectedBindingRecord).
// extraDataA of a row of the binding list points at its make/break partner (the axis parameters are the partner's).
typedef SimActionMap::Node InputBinding;

class InputConfigDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   Canvas                *m_canvas;
   short                  m_action;
   WORD                   alignPadD;
   InputBinding           m_binding;              // its action is the selected key
   SimInputEvent          m_second;
   SSIcActionMapType     *m_mapType;              // zeroed by the ctor; rebuildInputConfigList looks it up
   Vector<SimInputEvent>  m_axisEvents;
   bool                   m_newBinding;              // set by the ctor
   BYTE                   alignPad[3];
   InputBinding          *m_selected;             // the list row the dialog was opened on
   bool                   m_hasAxis;
   BYTE                   alignPadB[3];
   float                  m_axisScale;
   bool                   m_bindingsChanged;
   bool                   m_exitConfirmPending;
   WORD                   alignPadC;

   InputConfigDelegate();
   DECLARE_PERSISTENT( InputConfigDelegate );
   bool processQuery( SimQuery *query );
   bool onSimInputPriorityQuery( SimInputPriorityQuery *query ) { query->priority = 5000; return true; }
   bool processEvent( const SimEvent *event );
   bool handleInputConfigDialogAction( short action );
   void rebuildInputConfigList( WORD mode );
   bool onSimInputEvent( const SimInputEvent *event );
   bool onAdd();
   void preRender();
   void onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message );
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void readDialogTextInput();
   void returnFromInputConfig();
   void populateInputConfigList();
   void refreshInputConfigButtons();
   void applyListSelectionToScriptField();
   bool validateNumericFieldOrError( const char *text, Int32 tag, float *value );
   void readInputModifierFlagsFromDialog( Int32 row );
   void buildInputConflictMessage( SimInputEvent *input );
   void createPageButtons( Control *dialog, Int32 count );
   void refreshInputBindingRows( SSIcActionMapType *record );
};

}  // namespace SimGui

#endif
