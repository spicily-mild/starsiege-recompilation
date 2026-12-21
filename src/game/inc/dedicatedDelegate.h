#ifndef _SS_DEDICATED_DELEGATE_H_
#define _SS_DEDICATED_DELEGATE_H_

// SimGui::DedicatedDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of Dedicated.gui, the dedicated-server screen.  sizeof 0x5c, base Delegate,
// persistent tag 'DGde'.  The constructor is the compiler's, inline in the creation function; the destructor is the
// compiler's too.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    onDialogPop          handleDeleteServerConfirm
//    onMessage            publishConfirmPrompt
class DedicatedDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Messages and tags of Dedicated.gui.
   enum
   {
      MsgDeleteServer = IDSTR_SHUT_DOWN_SERVER,                  // the delete button: asks for confirmation
      TagConfirmText = IDSTR_EXIT_DEDICATED,                   // the tag whose text is the question
      MsgOpenConfirm = IDDLG_CONFIRM,                   // the canvas shows the confirm dialog
      MsgConfirmYes = IDDLG_OK                     // the dialog was answered YES
   };

   Canvas *m_canvas;

   DECLARE_PERSISTENT( DedicatedDelegate );
   bool onAdd();
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
