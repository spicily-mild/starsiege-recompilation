// ssHudDlgScoreBoard.cpp -- SimGui::HudDlgScoreBoard (the original unit): the second unit of
// ssHudDlgChat.cpp's range, with a string pool of its own (".sae .dtb .dtf", "simCanvas").
#include <hudDlgScoreBoard.h>
#include <ssShellControls.h>
#include <simGame.h>
#include <simGuiCanvas.h>
#include <console.h>
#include <string.h>
#include <ssTags.h>
#include <grdFile.h>

namespace SimGui {

enum HudScoreBoardMetrics {
   HudScoreBoardLowWidth = 280,
   HudScoreBoardLowHeight = 180,
   HudScoreBoardHighWidth = 300,
   HudScoreBoardHighHeight = 620,
   HudScoreBoardCanvasMargin = 20,              // the window is the canvas minus this on each axis
   HudScoreBoardMaxWidth = 400,
   HudScoreBoardTallCanvasHeight = 450,
   HudScoreBoardTallCanvasReduction = 150,
   HudScoreBoardInset = 5,                      // the controller's left edge and its gap under the title
   HudScoreBoardControllerShrink = 10,          // the controller is this much narrower and shorter than the window body
   HudScoreBoardLowStyle = 2,                   // list style for the low resolution
   HudScoreBoardHighStyle = 1
};

// The implicit destructor releases the HudSimpleText resource sets and then ~Control.
//@WRITTEN 0x004ccc94 SimGui::HudDlgScoreBoard::~HudDlgScoreBoard
//@WRITTEN 0x0052aa24 SimGui::HudDlgScoreBoard::HudDlgScoreBoard
HudDlgScoreBoard::HudDlgScoreBoard()
{
   m_textTag = IDSTR_SCORE_BOARD;
   m_resourceSets[0].extent.set(HudScoreBoardLowWidth, HudScoreBoardLowHeight);
   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[1].extent.set(HudScoreBoardHighWidth, HudScoreBoardHighHeight);
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_controller = NULL;
}

//@WRITTEN 0x0052aa8c SimGui::HudDlgScoreBoard::onAdd
bool HudDlgScoreBoard::onAdd()
{
   m_layoutElementId = Hud::MeterNone11;
   if (!HudSimpleText::onAdd()) return false;
   m_controller = new GuiScoreBoardController;
   m_controller->setListStyle(1);
   manager->addObject(m_controller);
   addObject(m_controller);
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
   return true;
}

//@WRITTEN 0x0052ab2c SimGui::HudDlgScoreBoard::setCanvasMeetsMinimumResolution
void HudDlgScoreBoard::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   Parent::setCanvasMeetsMinimumResolution(resolution);
   Canvas *canvas = static_cast<Canvas *>(manager->findObject("simCanvas"));
   Point2I size = canvas->getClientSize();
   extent.y = size.y - HudScoreBoardCanvasMargin;
   extent.x = size.x - HudScoreBoardCanvasMargin;
   if (extent.x > HudScoreBoardMaxWidth)
      extent.x = HudScoreBoardMaxWidth;
   if (extent.y > HudScoreBoardTallCanvasHeight)
      extent.y -= HudScoreBoardTallCanvasReduction;
   if (m_controller) {
      m_controller->setListStyle(resolution == 0 ? HudScoreBoardLowStyle : HudScoreBoardHighStyle);
      m_controller->position.set(HudScoreBoardInset, titleHeight(resolution) + HudScoreBoardInset);
      m_controller->extent.x = extent.x - HudScoreBoardControllerShrink;
      m_controller->extent.y = extent.y - titleHeight(resolution) - HudScoreBoardControllerShrink;
      m_controller->applyScoreHudPrefs();
   }
}

} // namespace SimGui
