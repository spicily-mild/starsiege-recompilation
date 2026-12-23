//
// ssTutorialDelegate.cpp -- SimGui::TutorialDelegate, the delegate of Tutorial.gui, the page that plays the six tutorial movies one at a time
// (tutorial1.smk .. tutorial6.smk) in the plain Smacker control of the screen (tag 0x1fc67, not a
// GuiHeadAnimate).  sizeof 0x60,
// vtable, base Delegate, persistent tag 'DGtu', created by name from the gui stem like the other delegates.
//
// Layout: Delegate ends at 0x58; the canvas is found in onAdd, and the number of the movie being shown is
// kept for the NEXT
// message.  The destructor is the compiler's.
//
// Virtuals (slot): onAdd, onNewContentControl, onMessage (the Responder override Borland appends to the primary
// table).
//
// The screen: entering it starts the first movie.  The NEXT message steps on to the following movie and past the sixth closes the movie; a click
// on one of the page buttons (tags 0x1fcad + n) plays movie n.
//

#include "tutorialDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "simGuiActiveCtrl.h"
#include "guiButton.h"
#include "fearGuiSmacker.h"
#include "ssTags.h"

#define TUTORIAL_MOVIE_COUNT 6
#define TUTORIAL_MOVIE_NONE -1                     // no movie shown

extern void stopCurrentSfx();

namespace SimGui
{


//@WRITTEN 0x0054d420 SimGui::TutorialDelegate::onMessage
DWORD TutorialDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_OKAY:
      {
         Int32 next = m_movie + 1;
         if( next < TUTORIAL_MOVIE_COUNT )
            showMoviePage( next );
         else
            showMoviePage( TUTORIAL_MOVIE_NONE );
         return 1;
      }
      case IDSTR_SELECT:
      {
         GuiButton *button = dynamic_cast<GuiButton *>( sender );
         Int32 page = button->getTag() - IDSTR_V_MOUNT_1;
         showMoviePage( page );
         return 1;
      }
   }
   return Responder::onMessage( sender, msg );
}

// Plays movie `page` in the screen's movie control; -1 closes it.  A page outside 0..5 plays the first.
//@WRITTEN 0x0054d4a4 SimGui::TutorialDelegate::showMoviePage
void TutorialDelegate::showMoviePage( Int32 page )
{
   Control *content = m_canvas->getContentControl();
   SimGui::SmackerCtrl *smk = dynamic_cast<SimGui::SmackerCtrl *>( content->findControlWithTag( IDSTR_MODEM ) );
   if( page == TUTORIAL_MOVIE_NONE )
      smk->close();
   else
   {
      if( page >= TUTORIAL_MOVIE_COUNT || page < 0 )
         page = 0;
      smk->open( IDSMK_TUTORIAL0 + page );
   }
   m_movie = page;
}

//@WRITTEN 0x0054d510 SimGui::TutorialDelegate::onAdd
bool TutorialDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

//@WRITTEN 0x0054d54c SimGui::TutorialDelegate::onNewContentControl
void TutorialDelegate::onNewContentControl( Control *oldGui, Control *newGui )
{
   if( newGui )
   {
      stopCurrentSfx();
      m_movie = 0;
      showMoviePage( 0 );
   }
}

}; // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

