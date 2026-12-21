#ifndef _SS_LOADING_DELEGATE_H_
#define _SS_LOADING_DELEGATE_H_

// SimGui::LoadingDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "ssTags.h"

namespace SimGui
{

// The delegate of Loading.gui, the "LOADING..." screen shown while a mission loads or a server is joined.
// sizeof 0x5c, base Delegate, persistent tag 'DGld'.  The constructor is the
// compiler's, inline in the creation function; the destructor is the compiler's too.
//
// Virtuals this class overrides (slot / offset):
//    onAdd
//    preRender            refreshDepotPreview
//    onNewContentControl  updateLoadingScreenProgress
//    onMessage            handleAddrBookCancel
class LoadingDelegate : public Delegate
{
   typedef Delegate Parent;

public:
   // Control tags of Loading.gui.
   enum
   {
      TagCancelButton = IDSTR_CANCEL,                  // Cancel, shown only while joining a server
      TagBackdrop = IDPBA_LOADING_LEFT,                      // the two pictures shown for a plain mission load
      TagBackdropFrame = IDPBA_LOADING_RIGHT,
      TagProgress = IDPBA_CONNECTING_LEFT                       // the animated bar, shown while joining or loading a recording
   };
   // The message cancel sends is its own tag; the canvas is told to leave the screen with MsgLeaveLoading.
   enum
   {
      MsgCancel = TagCancelButton,
      MsgLeaveLoading = IDGUI_JOIN
   };

   Canvas *m_canvas;

   DECLARE_PERSISTENT( LoadingDelegate );
   bool onAdd();
   void preRender();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
