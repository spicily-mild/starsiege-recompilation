#ifndef _SS_TUTORIAL_DELEGATE_H_
#define _SS_TUTORIAL_DELEGATE_H_

// SimGui::TutorialDelegate, declared here so ssDelegateRegistrations.cpp (the original unit that registers the delegates) sees it.
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"

namespace SimGui
{

class TutorialDelegate : public Delegate
{
   typedef Delegate Parent;

   Canvas *m_canvas;
   Int32 m_movie;                                 // the movie being shown, TUTORIAL_MOVIE_NONE when closed

   void showMoviePage( Int32 page );

public:
   TutorialDelegate() {}                          // the creation function, inline
   DECLARE_PERSISTENT( TutorialDelegate );
   bool onAdd();
   void onNewContentControl( Control *oldGui, Control *newGui );
   DWORD onMessage( SimObject *sender, DWORD msg );
};


} // namespace SimGui

#endif
