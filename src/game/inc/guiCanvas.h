#ifndef _SSGUICANVAS_H_
#define _SSGUICANVAS_H_

//
// guiCanvas.h -- SimGui::GuiCanvas, the canvas every original script creates by name:
//
//    newObject( simCanvas, SimGui::GuiCanvas, "Starsiege", 640, 480, true, 1 );
//
// RTTI, sizeof 0x340 (the same as SimGui::Canvas: it adds no member), base SimGui::Canvas @+0, primary
// vtable (153 slots), a SimObject subobject, then a Responder.
// Of the 153 slots it overrides six: 0 the destructor, 50 onActivate, 51 onActivateApp
// 130 onDeviceChange, 140 render, and 152 getClass (the persistent tag,
// IMPLEMENT_PERSISTENT in simGuiPersTags.cpp).  Defined in ssGuiCanvas.cpp.
//

#include "simGuiCanvas.h"

namespace SimGui
{

class GuiCanvas : public Canvas
{
   typedef Canvas Parent;
public:
   GuiCanvas();
   ~GuiCanvas();
   void render();
   void onDeviceChange( WPARAM wParam, LPARAM lParam );
   void onActivate( UINT state, HWND hwndActDeact, BOOL fMinimized );
   void onActivateApp( BOOL fActivate, DWORD dwThreadId );
   DECLARE_PERSISTENT( GuiCanvas );
};

}  // namespace SimGui

#endif
