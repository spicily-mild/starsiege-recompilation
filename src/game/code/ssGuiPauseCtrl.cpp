// GuiPauseCtrl: one original module (plus its statics), its own series of header statics first.
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simAction.h>        // the .sae, .dtb, .dtf triple that opens the string pool
#include <grdFile.h>
#include <console.h>
#include <ssShellControls.h>
#include <ssCampaignSquadState.h>
#include <simGame.h>
#include <simGuiCanvas.h>
#include <gwMain.h>
#include <simInput.h>
#include <ssActionCoordinator.h>

//------------------------------------------------------------------------------------------------
// SimGui::GuiPauseCtrl ('Spau', inputconfig.gui).  While a saved campaign game is loaded it
// pauses the game for as long as it is on screen: the canvas captures all input and the fixed
// simulation step is zero; removing it restores the step (unless
// $Gui::DoNotLosePause asks to keep the pause once) and releases the input.
//------------------------------------------------------------------------------------------------
extern double gSSSimStep;   // fear/code/ssSubsysSensor.cpp: 0.1
namespace SimGui
{

// tag Spau, sizeof 0x1b0 over Control's 0x1ac: slots 5
// (getClass), 7 (destructor, the implicit one), 14 onRemove, 43 onPreRender
// and 44 onWake.  Its constructor is implicit (inlined into the factory: Control's and
// the vtables; paused is not set).
//
// The canvas byte it writes, original member, is Canvas::willCaptureAllInputs: the original input
// dispatch reads it exactly where this tree's Canvas::processInputEvent tests
// willCaptureAllInputs last.  The tree's Canvas is 0x33c bytes to the original 0x340 and its field
// sits after a 4-byte member the tree lacks, so it is reached by name.
// GuiPauseCtrl::onWake: with a saved game loaded, the ActionCoordinator's
// Cleared and the pause re-armed.  Control's onWake is not called.
//@WRITTEN 0x0050912c GuiPauseCtrl::onWake
void GuiPauseCtrl::onWake()
{
   bool loaded = gCampaignRoster.saveGameLoaded;
   if (loaded)
   {
      findHudObject( manager )->fade.mode = 0;
      paused = 0;
   }
}

// GuiPauseCtrl::onRemove: Control's; then, with a saved game loaded, the
// canvas stops capturing input and the simulation step returns to 0.1 -- unless
// $Gui::DoNotLosePause is set, which is cleared instead.
//@WRITTEN 0x00509150 GuiPauseCtrl::onRemove
void GuiPauseCtrl::onRemove()
{
   Parent::onRemove();
   if (gCampaignRoster.saveGameLoaded)
   {
      root->captureAllInputs(false);
      if (Console->getBoolVariable("$Gui::DoNotLosePause", false))
         Console->setBoolVariable("$Gui::DoNotLosePause", false);
      else
         gSSSimStep = 0.1;
   }
}

// GuiPauseCtrl::onPreRender: with a saved game loaded, the first call
// pauses (canvas captures all input, simulation step 0); and while the canvas window is active,
// the application in the foreground and the step 0, the input devices are acquired again.
//@WRITTEN 0x005091b0 GuiPauseCtrl::onPreRender
void GuiPauseCtrl::onPreRender()
{
   if (gCampaignRoster.saveGameLoaded)
   {
      if (!paused)
      {
         paused = 1;
         root->captureAllInputs(true);
         gSSSimStep = 0;
      }
      if (root->isActive() && GWMain::foreground && gSSSimStep == 0.0f)
         SimGame::get()->getInputManager()->capture();
   }
}
}  // namespace SimGui
