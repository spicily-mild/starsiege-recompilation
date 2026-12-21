//----------------------------------------------------------------------------------------------
// ssIntroDelegates.cpp -- SimGui::SplashDelegate and SimGui::IntroDelegate, the two screens a
// normal launch passes through before the main menu. Ledger S1a/S1b/S1c/S2a.
//
// THE chain, original data + code:
//   console.cs:156 GuiLoadContentCtrl(simCanvas,"Splash.gui") -> Canvas builds "SimGui::SplashDelegate"
//   splash.gui = SGbm tag 160001 + ESpc + SGtm(message 100013, initial 6.0f, repeat 0)
//   6 s later the timer's 100013 reaches the delegate (content -> delegate -> canvas):
//     SplashDelegate::onMessage -> $Gui::MainMenuTab = 142001; no dialog up -> enterIntro:
//     sound system from $pref::SoundSystem, $Gui::RecorderMain = true, canvas->onMessage(100023)
//   intro.gui = SGac(message 130012) > ESsm(tag 130151, intro.smk, movieDoneTag 130522)
//     movie end 130522 -> IntroDelegate::onMovieDone: unless $Gui::NoAutoCreate, the SAME control
//       gets movieDoneTag 130012 and opens credits.smk (372020, 1006 fr, 67.1 s)
//     130012 (credits end, or a click on the root SGac) -> canvas->onMessage(100013) = MainMenu.gui
//     space (ascii 0x20) -> MainMenu.gui directly
// Without this file the canvas finds no delegate, so the splash timer's 100013 falls through to
// Canvas::onMessage and loads MainMenu.gui, skipping the intro (Starsiege-native log, 08-13).
//----------------------------------------------------------------------------------------------
#include "console.h"
#include "fearGuiSmacker.h"
#include "ssIntroDelegates.h"
#include "introDelegate.h"

extern void  stopCurrentSfx();
extern float gShellMusicVolume;
#include <ssCpuPreferences.h>


namespace SimGui
{

DWORD IntroDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDSTR_OKAY:       gotoMainMenu(); return 1;
      case IDSTR_CINEMATICS: onMovieDone();  return 1;
   }
   return Responder::onMessage( sender, msg );
}

void IntroDelegate::gotoMainMenu()
{
   m_canvas->onMessage( NULL, IDGUI_MAIN_MENU );
}

void IntroDelegate::onMovieDone()
{
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return;
   Control *content = m_canvas->getContentControl();
   SimGui::SmackerCtrl *smk = dynamic_cast<SimGui::SmackerCtrl *>( content->findControlWithTag( IDSTR_MODEM ) );
   smk->setMovieDoneTag( IDSTR_OKAY );
   smk->open( IDSMK_CREDITS );
}

//@WRITTEN 0x00543118 IntroDelegate::onKeyDown
void IntroDelegate::onKeyDown( const Event &event )
{
   if( event.ascii == SS_SPLASH_KEY_SKIP )
      gotoMainMenu();
   Responder::onKeyDown( event );
}

void IntroDelegate::preRender()
{
   if( m_needFocus )
   {
      m_canvas->resetMouse();
      m_canvas->tabNext();
      m_needFocus = false;
   }
}

//==============================================================================================
// SimGui::IntroDelegate is declared in ssIntroDelegate.h (the original GuiCanvas unit casts to it).

bool IntroDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   return true;
}

//@WRITTEN 0x00543194 SimGui::IntroDelegate::onNewContentControl
void IntroDelegate::onNewContentControl( Control *, Control *newGui )
{
   stopCurrentSfx();
   if( !newGui )
      return;
   newGui->setMouseCursorTag( IDCUR_CLEAR );
   ActiveCtrl *root = dynamic_cast<ActiveCtrl *>( newGui );
   if( root ) root->setSelectedCursorTag( IDCUR_CLEAR );
   for( Control::iterator i = newGui->begin(); i < newGui->end(); i++ )
   {
      Control *c = static_cast<Control *>( *i );
      c->setMouseCursorTag( IDCUR_CLEAR );
      ActiveCtrl *ac = dynamic_cast<ActiveCtrl *>( c );
      if( ac ) ac->setSelectedCursorTag( IDCUR_CLEAR );
   }
   m_needFocus = true;
}

// Registered in ssDelegateRegistrations.cpp, with the shell's other delegates.

}; // namespace SimGui
