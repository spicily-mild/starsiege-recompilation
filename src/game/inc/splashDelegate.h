//
// splashDelegate.h -- SimGui::SplashDelegate, the splash screen's delegate (ssIntroDelegates.cpp).
//
#ifndef _SPLASHDELEGATE_H_
#define _SPLASHDELEGATE_H_

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class SplashDelegate : public Delegate
{
   typedef Delegate Parent;
   Canvas *m_canvas;
   void initSoundSystemFromPref();
   void enterIntro();
   bool ensureDefaultPrefsExist( float *outMeasuredMhz, int *outCpuClass,
                                 int *outPreferenceScriptMhz, bool *outMeasurementSucceeded );
public:
   SplashDelegate() {}                               // the canvas is left to onAdd
   bool  onAdd();
   void  onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void  onKeyDown( const Event &event );
   DECLARE_PERSISTENT( SplashDelegate );
};

}  // namespace SimGui

#endif
