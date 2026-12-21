#ifndef _SS_MAP_VIEW_DELEGATE_H_
#define _SS_MAP_VIEW_DELEGATE_H_
#include <simGuiDelegate.h>
#include <m_point.h>
#include <ssTags.h>
namespace SimGui {
class Canvas; class Control; class GuiSPHelpCtrl;
#define SS_MAP_VIEW_DELEGATE_TAG FOURCC('D','G','m','v')
#define SS_MAP_VIEW_CLOSE_MESSAGE IDMVI_BTN_EXIT
// RTTI: Delegate base and its Responder subobject are inherited.
class MapViewDelegate : public Delegate {
   typedef Delegate Parent;
public:
   DECLARE_PERSISTENT( MapViewDelegate );
   Canvas *m_canvas;
   Int32 m_canvasMeetsMinimumResolution;
   Point2I m_previousContentExtent;
   GuiSPHelpCtrl *m_helpControl;
   MapViewDelegate();
   bool onAdd();
   void preRender();
   void onLoseDelegation();
   void onGainDelegation();
   void onNewContentControl( Control *, Control * );
   DWORD onMessage( SimObject *, DWORD );
   void onKeyRepeat( const Event & );
   void onKeyDown( const Event & );
   void loadHudButtonBitmaps();
};
}
#endif
