#ifndef _SS_SMKCIN_DELEGATE_H_
#define _SS_SMKCIN_DELEGATE_H_

// SimGui::SmkCinDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class SmkCinDelegate : public Delegate
{
   typedef Delegate Parent;

   Canvas *m_canvas;
   bool m_needFocus;                              // set by onNewContentControl

   void returnToCampaignOrMainMenu();
   void playCreditsAfterEnding();

public:
   SmkCinDelegate() : m_needFocus( false ) {}
   DECLARE_PERSISTENT( SmkCinDelegate );
   bool onAdd();
   void preRender();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
   void onKeyDown( const Event &event );
};


} // namespace SimGui

#endif
