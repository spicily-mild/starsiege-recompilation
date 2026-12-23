#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hudForceExitButton.h>
#include <ssMissionVolumes.h>
#include <soundFX.h>
#include <g_surfac.h>
#include <ssTags.h>

// Shared with HudMtrWeapDisplay; original helper.
void drawHudPanelBackground(GFXSurface *surface, Int32 color, RectI rect);

namespace SimGui {

enum {
   HudButtonBorder = 0xf4,
   HudButtonHighlight = 0xf6,
   HudButtonPressedFill = 0xf1,
   HudButtonBackgroundInspectTag = IDITG_SOLID_BACKGROUND
};

enum { HudForceExitInspectTag = IDITG_SOLID_BACKGROUND };

//@WRITTEN 0x0050c840 SimGui::HudButton::HudButton
HudButton::HudButton()
{
   active = true;
   drawBackground = false;
   onSelectedCursorTag = IDCUR_HAND;
}

//@WRITTEN 0x0050c874 SimGui::HudButton::onMouseEnter
void HudButton::onMouseEnter(const Event &event)
{
   if (active)
      Sfx::Manager::Play(manager, IDSFX_ROLLOVER);
   Responder::onMouseEnter(event);
}

//@WRITTEN 0x0050c8ac SimGui::HudButton::onRender
void HudButton::onRender(GFXSurface *surface, Point2I offset, const Box2I &)
{
   GFXFont *font = stateDepressed || !active ? hFontHL : hFont;
   if (!font) return;

   Int32 horizontalColor = HudButtonBorder;
   Int32 sideColor = HudButtonBorder;
   Int32 i;
   if (!stateDepressed) {
      if (root->getFirstResponder() == static_cast<Responder *>(this))
         horizontalColor = HudButtonHighlight;
      if (stateOver)
         sideColor = HudButtonHighlight;
   }

   if (drawBackground) {
      RectI background(offset.x + 3, offset.y + 1,
                       offset.x + extent.x - 4, offset.y + extent.y - 2);
      surface->drawRect2d_f(&background, HudButtonHighlight);
   }

   RectI edge(offset.x, offset.y + 3, offset.x + 3, offset.y + extent.y - 4);
   surface->drawRect2d_f(&edge, sideColor);
   --edge.upperL.y;
   edge.lowerR.x = edge.upperL.x;
   ++edge.lowerR.y;
   for (i = 0; i < 3; ++i) {
      ++edge.upperL.x; ++edge.lowerR.x;
      surface->drawPoint2d(&edge.upperL, sideColor);
      surface->drawPoint2d(&edge.lowerR, sideColor);
   }
   --edge.upperL.y; ++edge.lowerR.y;
   for (i = 0; i < 2; ++i) {
      surface->drawPoint2d(&edge.upperL, sideColor);
      surface->drawPoint2d(&edge.lowerR, sideColor);
      --edge.upperL.x; --edge.lowerR.x;
   }

   edge.upperL.set(offset.x + extent.x - 4, offset.y + 2);
   edge.lowerR.set(edge.upperL.x + 3, offset.y + extent.y - 3);
   surface->drawRect2d_f(&edge, sideColor);
   --edge.upperL.y;
   edge.upperL.x = edge.lowerR.x;
   ++edge.lowerR.y;
   for (i = 0; i < 3; ++i) {
      --edge.upperL.x; --edge.lowerR.x;
      surface->drawPoint2d(&edge.upperL, sideColor);
      surface->drawPoint2d(&edge.lowerR, sideColor);
   }
   --edge.upperL.y; ++edge.lowerR.y;
   for (i = 0; i < 2; ++i) {
      surface->drawPoint2d(&edge.upperL, sideColor);
      surface->drawPoint2d(&edge.lowerR, sideColor);
      ++edge.upperL.x; ++edge.lowerR.x;
   }

   Point2I start, end;
   start.set(offset.x + 3, offset.y);
   end.set(offset.x + extent.x - 4, offset.y);
   surface->drawLine2d(&start, &end, horizontalColor);
   ++start.y; ++end.y;
   surface->drawLine2d(&start, &end, horizontalColor);
   start.y = offset.y + extent.y - 1;
   end.y = start.y;
   surface->drawLine2d(&start, &end, horizontalColor);
   --start.y; --end.y;
   surface->drawLine2d(&start, &end, horizontalColor);

   if (stateDepressed) {
      RectI pressed(offset.x + 6, offset.y + 4,
                    offset.x + extent.x - 7, offset.y + extent.y - 5);
      drawHudPanelBackground(surface, HudButtonPressedFill, pressed);
   }
   Point2I textPosition;
   textPosition.x = offset.x + (extent.x - font->getStrWidth(text)) / 2;
   textPosition.y = offset.y + (extent.y - font->getHeight()) / 2 + textVPosDelta;
   surface->drawText_p(font, &textPosition, text);
}

//@WRITTEN 0x0050cdac SimGui::HudButton::write
Persistent::Base::Error HudButton::write(StreamIO &stream, int version, int user)
{
   stream.write(drawBackground);
   return Parent::write(stream, version, user);
}

//@WRITTEN 0x0050cdf0 SimGui::HudButton::read
Persistent::Base::Error HudButton::read(StreamIO &stream, int version, int user)
{
   stream.read(&drawBackground);
   return Parent::read(stream, version, user);
}

//@WRITTEN 0x0050ce50 SimGui::HudButton::inspectRead
void HudButton::inspectRead(Inspect *inspector)
{
   Parent::inspectRead(inspector);
   inspector->read(HudButtonBackgroundInspectTag, drawBackground);
}

//@WRITTEN 0x0050ce7c SimGui::HudButton::inspectWrite
void HudButton::inspectWrite(Inspect *inspector)
{
   Parent::inspectWrite(inspector);
   inspector->write(HudButtonBackgroundInspectTag, drawBackground);
}

//@WRITTEN 0x0050ceb4 SimGui::HudForceExitButton::HudForceExitButton
HudForceExitButton::HudForceExitButton()
{
   abortCampaign = false;
}

//@WRITTEN 0x0050ced8 SimGui::HudForceExitButton::onAction
void HudForceExitButton::onAction()
{
   getSimCanvas(abortCampaign);
}

//@WRITTEN 0x0050cee4 SimGui::HudForceExitButton::inspectRead
void HudForceExitButton::inspectRead(Inspect *inspector)
{
   Parent::inspectRead(inspector);
   inspector->read(HudForceExitInspectTag, abortCampaign);
}

//@WRITTEN 0x0050cf10 SimGui::HudForceExitButton::inspectWrite
void HudForceExitButton::inspectWrite(Inspect *inspector)
{
   Parent::inspectWrite(inspector);
   inspector->write(HudForceExitInspectTag, abortCampaign);
}

//@WRITTEN 0x0050cf48 SimGui::HudForceExitButton::write
Persistent::Base::Error HudForceExitButton::write(StreamIO &stream, int version, int user)
{
   stream.write(abortCampaign);
   return Parent::write(stream, version, user);
}

//@WRITTEN 0x0050cf8c SimGui::HudForceExitButton::read
Persistent::Base::Error HudForceExitButton::read(StreamIO &stream, int version, int user)
{
   stream.read(&abortCampaign);
   return Parent::read(stream, version, user);
}

}
