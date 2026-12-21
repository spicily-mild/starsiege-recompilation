#ifndef _SSINTRODELEGATE_H_
#define _SSINTRODELEGATE_H_

//
// introDelegate.h -- SimGui::IntroDelegate (sizeof 0x60, base Delegate @+0), the Intro.gui delegate.
// Its members are defined in ssIntroDelegates.cpp.  The declaration lives in a header because the original GuiCanvas
// unit casts to it in GuiCanvas::onDeviceChange: that unit is where the original image keeps the class's
// type descriptor and its implicit destructor.
//

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class IntroDelegate : public Delegate
{
   typedef Delegate Parent;
   Canvas *m_canvas;
   bool    m_needFocus;                              // set by onNewContentControl
   void gotoMainMenu();
   void onMovieDone();
public:
   IntroDelegate() : m_needFocus( false ) {}         // the canvas is left to onAdd
   bool  onAdd();
   void  preRender();
   void  onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void  onKeyDown( const Event &event );
   DECLARE_PERSISTENT( IntroDelegate );
};

}  // namespace SimGui

#endif
