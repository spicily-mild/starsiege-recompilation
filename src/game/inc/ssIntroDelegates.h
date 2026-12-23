
#include "ssTags.h"
#ifndef _SSINTRODELEGATES_H_
#define _SSINTRODELEGATES_H_

//
// ssIntroDelegates.h -- the launch chain Splash.gui -> Intro.gui -> MainMenu.gui, ledger S1a-c/S2a.
//
//   SimGui::SplashDelegate  sizeof 0x5c  base Delegate @+0
//     onAdd (108 B)    onNewContentControl (800 B)
//     onMessage (76 B) onKeyDown (32 B)
//   SimGui::IntroDelegate  sizeof 0x60  base Delegate @+0
//     onAdd (60 B)     preRender (32 B)
//     onNewContentControl (412 B)
//     onMessage (56 B) onKeyDown (32 B)
//   (two of the slots are the Responder overrides Borland appends to the primary table; every other
//    slot is Delegate's.)
//

#define SS_SPLASH_KEY_SKIP       0x20


extern bool         g_oglDisabled;           // Dgfx/code/gOGLDev.cpp: OpenGL enumeration refused (set on an 8-bpp desktop)

#endif
