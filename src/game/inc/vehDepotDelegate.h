#ifndef _SS_VEHDEPOT_DELEGATE_H_
#define _SS_VEHDEPOT_DELEGATE_H_

// SimGui::VehDepotDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class VehDepotDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   Canvas *m_canvas;

   VehDepotDelegate();
   DECLARE_PERSISTENT( VehDepotDelegate );
   bool onAdd();
   void preRender();
   Int32 onDialogPop( Control *dialog, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
