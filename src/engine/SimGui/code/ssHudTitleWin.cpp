#include <ssHudTitleWin.h>
#include <simGuiTextWrap.h>
#include <simGuiCanvas.h>
#include <g_surfac.h>
#include <ssTags.h>

namespace SimGui {

#define HUD_TITLE_PRIORITY_HEIGHT 148
#define HUD_TITLE_PRIORITY_Y 22
#define HUD_TITLE_FRAME_COLOR 0xf1
#define HUD_TITLE_BACKGROUND_COLOR 0xf7

//@WRITTEN 0x0050d08c SimGui::HudTitleWin::HudTitleWin
HudTitleWin::HudTitleWin()
{
   titlePadding[0] = 2;
   titlePadding[1] = 3;
   m_useHudManager = false;
}

//@WRITTEN 0x0050d0c4 SimGui::HudTitleWin::onWake
void HudTitleWin::onWake()
{
   Control::onWake();
   m_useHudManager = false;
   setPositionFraction(m_positionFraction);
}

//@WRITTEN 0x0050d0f8 SimGui::HudTitleWin::setCanvasMeetsMinimumResolution
void HudTitleWin::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   Parent::setCanvasMeetsMinimumResolution(resolution);
   if (tag == IDPMD_TITLE_WIN) {
      TextWrap *text = dynamic_cast<TextWrap *>(findControlWithTag(IDPMD_TEXT_WRAP));
      if (text) {
         Int32 height = text->getMinYExtent();
         text->extent.y = height > HUD_TITLE_PRIORITY_HEIGHT ? HUD_TITLE_PRIORITY_HEIGHT : height;
         text->position.y = ((HUD_TITLE_PRIORITY_HEIGHT - text->extent.y) >> 1) + HUD_TITLE_PRIORITY_Y;
      }
   }
}

//@WRITTEN 0x0050d1dc SimGui::HudTitleWin::containsPoint
bool HudTitleWin::containsPoint(Point2I point)
{
   GFXFont *font = m_resourceSets[m_canvasMeetsMinimumResolution].font;
   if (!font) return false;
   if (HudBaseCtrl::containsPoint(point)) {
      if (point.y < font->getHeight() + titlePadding[m_canvasMeetsMinimumResolution] * 2)
         return true;
   }
   return false;
}

//@WRITTEN 0x0050d25c SimGui::HudTitleWin::onRender
void HudTitleWin::onRender(GFXSurface *surface, Point2I offset, const Box2I &updateRect)
{
   GFXFont *font = m_resourceSets[m_canvasMeetsMinimumResolution].font;
   if (!font) return;
   surface->setHazeSource(GFX_HAZE_NONE);
   surface->setShadeSource(GFX_SHADE_NONE);
   surface->setFillMode(GFX_FILL_CONSTANT);
   if (root->getNumDialogs() > 1 && containsControlRecursive(root->getTopDialog(), this))
      surface->setAlphaSource(GFX_ALPHA_NONE);
   else {
      surface->setAlphaSource(GFX_ALPHA_CONSTANT);
      surface->setConstantAlpha(SS_HUD_OVERLAY_OPACITY);
   }
   RectI bounds(offset.x, offset.y, offset.x + extent.x - 1, offset.y + extent.y - 1);
   surface->drawRect2d_f(&bounds, HUD_TITLE_BACKGROUND_COLOR);
   surface->setAlphaSource(GFX_ALPHA_NONE);
   surface->drawRect2d(&bounds, HUD_TITLE_FRAME_COLOR);
   Point2I lineStart(0, titleHeight(m_canvasMeetsMinimumResolution));
   Point2I lineEnd(extent.x - 1, lineStart.y);
   lineStart += offset;
   lineEnd += offset;
   surface->drawLine2d(&lineStart, &lineEnd, HUD_TITLE_FRAME_COLOR);
   const char *label = m_text;
   Point2I textPosition((extent.x - font->getStrWidth(label)) >> 1,
      titlePadding[m_canvasMeetsMinimumResolution] +
      m_resourceSets[m_canvasMeetsMinimumResolution].textVerticalOffset);
   textPosition += offset;
   if (label)
      surface->drawText_p(font, &textPosition, label);
   renderChildControls(surface, offset, updateRect);
}

//@WRITTEN 0x0050d44c SimGui::HudTitleWin::containsControlRecursive
bool HudTitleWin::containsControlRecursive(Control *container, Control *target)
{
   for (SimSet::iterator it = container->begin(); it != container->end(); ++it) {
      Control *child = dynamic_cast<Control *>(*it);
      if (child == target) return true;
      if (containsControlRecursive(child, target)) return true;
   }
   return false;
}

//@WRITTEN 0x0050d4bc SimGui::HudTitleWin::getMouseCursorTag
Int32 HudTitleWin::getMouseCursorTag()
{
   Point2I cursor = root->getCursorPos();
   if (m_isDragging) return IDCUR_GRAB;
   if (containsPoint(globalToLocalCoord(cursor))) return IDCUR_OPEN_HAND;
   return 0;
}

//@WRITTEN 0x0050d528 SimGui::HudTitleWin::titleHeight
Int32 HudTitleWin::titleHeight(Int32 resolution)
{
   GFXFont *font = m_resourceSets[resolution].font;
   if (!font) return 0;
   return font->getHeight() + titlePadding[resolution] * 2;
}

//@WRITTEN 0x0050d56c SimGui::HudTitleWin::write
Persistent::Base::Error HudTitleWin::write(StreamIO &stream, int version, int user)
{
   return Parent::write(stream, version, user);
}

//@WRITTEN 0x0050d590 SimGui::HudTitleWin::read
Persistent::Base::Error HudTitleWin::read(StreamIO &stream, int version, int user)
{
   return Parent::read(stream, version, user);
}

//@WRITTEN 0x0050d5b4 SimGui::HudTitleWin::inspectRead
void HudTitleWin::inspectRead(Inspect *inspector)
{
   Parent::inspectRead(inspector);
}

//@WRITTEN 0x0050d5bc SimGui::HudTitleWin::inspectWrite
void HudTitleWin::inspectWrite(Inspect *inspector)
{
   Parent::inspectWrite(inspector);
}

}
