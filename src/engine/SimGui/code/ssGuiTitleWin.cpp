#include <g_bitmap.h>
#include <g_barray.h>
#include <g_font.h>
#include <g_surfac.h>
#include "guiTitleWin.h"
#include "simGuiTextWrap.h"
#include "ssShellControls.h"
#include "ssTags.h"

namespace SimGui
{

// GuiTitleWin::GuiTitleWin.  PK0216's row, written here with the members it sets:
// SimpleText's constructor, the vtables, the Resource cleared, then six stores.
//@WRITTEN 0x004e1bf8 GuiTitleWin::GuiTitleWin
GuiTitleWin::GuiTitleWin()
{
   m_fillColor      = 0xf7;
   m_edgeInset          = 0x1e;
   m_edging          = true;
   m_mode          = TitleWinLightTitle;                              // Light Title Window
   m_bitmapArrayTag = IDPBA_TITLE_WIN;                        // IDPBA_TITLE_WIN titleWin.pba
   m_headerHeight          = 0;
}

// GuiTitleWin::onRender.  The window styles (0..3, unsigned compare) draw the framed title bar with its
// caption, the panel styles (4..7) the rounded or plain panel frame; the child controls follow either way.
//@WRITTEN 0x004e1c54 GuiTitleWin::onRender
void GuiTitleWin::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   switch (m_mode)
   {
      case TitleWinLight:
      case TitleWinDark:
      case TitleWinLightTitle:
      case TitleWinDarkTitle:
         drawBitmapAndText(sfc, offset);
         break;
      default:
         drawFramedBitmapForState(sfc, offset);
         break;
   }
   renderChildControls(sfc, offset, updateRect);
}

// GuiTitleWin::drawFramedBitmapForState, onRender's arm for modes 4..7.  The
// control rect less two, outlined in 0xfb; for the rounded panels (4, 5) the corner bitmap (frame
// 5 light, 6 dark) at all four corners, flipped to face each one.
//@WRITTEN 0x004e1cc4 GuiTitleWin::drawFramedBitmapForState
void GuiTitleWin::drawFramedBitmapForState(GFXSurface *sfc, Point2I offset)
{
   RectI r(offset.x, offset.y, offset.x + extent.x - 2, offset.y + extent.y - 2);
   sfc->drawRect2d(&r, 0xfb);
   if (m_mode == TitleWinLightRoundedPanel || m_mode == TitleWinDarkRoundedPanel)
   {
      GFXBitmap *corner = m_hBitmapArray->getBitmap(m_mode == TitleWinLightRoundedPanel ? 5 : 6);
      sfc->drawBitmap2d(corner, &offset, GFX_FLIP_NONE);
      Point2I at(offset.x + extent.x - 1 - corner->width, offset.y);
      sfc->drawBitmap2d(corner, &at, GFX_FLIP_X);
      at.set(offset.x, offset.y + extent.y - 1 - corner->height);
      sfc->drawBitmap2d(corner, &at, GFX_FLIP_Y);
      at.x = offset.x + extent.x - 1 - corner->width;
      sfc->drawBitmap2d(corner, &at, GFX_FLIP_XY);
   }
}

// GuiTitleWin::drawBitmapAndText, onRender's arm for the window styles.  A 9-slice frame with a centred caption: the
// outline, the fill, a rule down each side, the four corner bitmaps (frame 0, held in one bitmap local that the tile reuses), and -- when m_edging is set -- the title bar's top edge,
// tiled between two end caps (frames 1 and 2 for the light fill 0xf7, 3 and 4 for the others); then the text, centred.  The header
// height is added to y and taken off the height, so the box ends where the control does.  The caption is drawn only inside
// the m_edging block, as in the original.
//@WRITTEN 0x004e1e08 GuiTitleWin::drawBitmapAndText
void GuiTitleWin::drawBitmapAndText(GFXSurface *sfc, Point2I offset)
{
   Point2I pos(offset.x, offset.y + m_headerHeight);
   Point2I size(extent.x, extent.y - m_headerHeight);

   RectI r(pos.x + 2, pos.y + 7, pos.x + size.x - 4, pos.y + size.y - 9);
   sfc->drawRect2d(&r, 0xfb);                                       // the outline
   r.left()++;
   r.top()++;
   r.right()--;
   r.bottom()--;
   sfc->drawRect2d_f(&r, m_fillColor);                              // the fill

   r.left() -= 2;
   r.top() += 5;
   r.right() = r.left();
   r.bottom() -= 5;
   sfc->drawLine2d(&r.upperL, &r.lowerR, 0xfb);                     // the rule down the left

   r.left() = pos.x + size.x - 3;
   r.top() += 5;
   r.right() = r.left();
   r.bottom() -= 5;
   sfc->drawLine2d(&r.upperL, &r.lowerR, 0xfb);                     // and down the right

   GFXBitmap *bm = m_hBitmapArray->getBitmap(0);
   sfc->drawBitmap2d(bm, &pos, GFX_FLIP_NONE);

   Point2I at(pos.x + size.x - 1 - bm->width, pos.y);
   sfc->drawBitmap2d(bm, &at, GFX_FLIP_X);

   at.set(pos.x, pos.y + size.y - 1 - bm->height);
   sfc->drawBitmap2d(bm, &at, GFX_FLIP_Y);

   at.x = pos.x + size.x - 1 - bm->width;
   sfc->drawBitmap2d(bm, &at, GFX_FLIP_XY);

   if (m_edging)
   {
      GFXBitmap *cap = m_hBitmapArray->getBitmap(m_fillColor == 0xf7 ? 1 : 3);
      bm = m_hBitmapArray->getBitmap(m_fillColor == 0xf7 ? 2 : 4);

      Int32 span = size.x - (cap->width + m_edgeInset) * 2 - 1;
      if (span > 0)
      {
         span /= bm->width;
         span++;
         at.set(cap->width + m_edgeInset + pos.x, pos.y);
      }
      for (Int32 i = 0; i < span; i++)
      {
         sfc->drawBitmap2d(bm, &at, GFX_FLIP_NONE);
         at.x += bm->width;
      }

      at.set(pos.x + m_edgeInset, pos.y);
      sfc->drawBitmap2d(cap, &at, GFX_FLIP_NONE);

      at.set(pos.x + size.x - 1 - m_edgeInset - cap->width, pos.y);
      sfc->drawBitmap2d(cap, &at, GFX_FLIP_X);

      if ((bool)hFont)
      {
         Int32 textWidth = hFont->getStrWidth(text);
         Point2I textAt(((size.x - textWidth) >> 1) + pos.x, pos.y + textVPosDelta);
         sfc->drawText_p(hFont, &textAt, text);
      }
   }

}

// GuiTitleWin::setModeAndAppearance.  Light styles fill 0xf7, dark ones 0xf9; the
// two title-window styles take font 0x24e02 IDFNT_FONTIS_10_3, text raised 4 and a flag member set.
//@WRITTEN 0x004e2264 GuiTitleWin::setModeAndAppearance
void GuiTitleWin::setModeAndAppearance(Int32 mode)
{
   Int32 selected = mode;
   m_mode = selected;
   switch (selected)
   {
      case TitleWinLight:
      case TitleWinLightTitle:
      case TitleWinLightRoundedPanel:
      case TitleWinLightPlainPanel:
         m_fillColor = 0xf7;
         break;
      default:
         m_fillColor = 0xf9;
         break;
   }
   switch (m_mode)
   {
      case TitleWinLightTitle:
      case TitleWinDarkTitle:
         setFont(IDFNT_FONTIS_10_3);
         textVPosDelta = -4;
         m_edging = true;
         break;
      default:
         m_edging = false;
         break;
   }
}

// GuiTitleWin::loadBitmapArray.  The array named by the tag, through the manager's
// resource manager, and the transparent attribute on its first seven bitmaps.  Neither the load
// nor the bitmaps are null-tested in the original.
//@WRITTEN 0x004e22d4 GuiTitleWin::loadBitmapArray
void GuiTitleWin::loadBitmapArray(Int32 tag)
{
   if (!manager)
      return;
   ResourceManager *rm = SimResource::get(manager);
   if (!rm)
      return;
   const char *name = SimTagDictionary::getString(manager, tag);
   m_hBitmapArray = rm->load(name, true);
   for (int i = 0; i < 7; i++)
      m_hBitmapArray->getBitmap(i)->attribute |= BMA_TRANSPARENT;
}

// GuiTitleWin::onAdd.
//@WRITTEN 0x004e2394 GuiTitleWin::onAdd
bool GuiTitleWin::onAdd()
{
   if (!SimpleText::onAdd())
      return false;
   loadBitmapArray(m_bitmapArrayTag);
   setModeAndAppearance(m_mode);
   return true;
}

// GuiTitleWin::onWake: only the priority-dialog layout below.
//@WRITTEN 0x004e23c4 GuiTitleWin::onWake
void GuiTitleWin::onWake()
{
   layoutPriorityDialog();
}

// called only from onWake.  For the title window of the priority-message dialog
// (tag 0x231b9 IDPMD_TITLE_WIN): size the message (0x231ba IDPMD_TEXT_WRAP, a TextWrap) to its
// wrapped lines, then the window to the message plus the OK button (0x231bb IDPMD_OK_BTN, a
// GuiPriorityDlgCtrl) and 40, at least 170; the message 20 down (centred when the window is at
// its minimum), the button 10 off the bottom, the window centred vertically in its parent.  Both
// halvings are plain arithmetic shifts in the original.
//@WRITTEN 0x004e23cc GuiTitleWin::layoutPriorityDialog
void GuiTitleWin::layoutPriorityDialog()
{
   if (tag != IDPMD_TITLE_WIN)
      return;
   TextWrap *msg = dynamic_cast<TextWrap *>(findControlWithTag(IDPMD_TEXT_WRAP));
   GuiPriorityDlgCtrl *btn = dynamic_cast<GuiPriorityDlgCtrl *>(findControlWithTag(IDPMD_OK_BTN));
   if (!msg || !btn)
      return;
   Int32 messageHeight = msg->getMinYExtent();
   msg->extent.y = messageHeight;
   Int32 height = btn->extent.y + messageHeight + 40;
   if (height > 170)
   {
      extent.y = height;
      msg->position.y = 20;
   }
   else
   {
      extent.y = 170;
      msg->position.y = ((170 - btn->extent.y - 40 - messageHeight) >> 1) + 20;
   }
   btn->position.y = extent.y - btn->extent.y - 10;
   position.y = (parent->extent.y - extent.y) >> 1;
}

// GuiTitleWin::pointInControl.  The panel styles (4..7) are not hit
// outside the GUI editor (the root's editControl).
//@WRITTEN 0x004e2544 GuiTitleWin::pointInControl
bool GuiTitleWin::pointInControl(Point2I &parentCoordPoint)
{
   switch (m_mode)
   {
      case TitleWinLightRoundedPanel:
      case TitleWinDarkRoundedPanel:
      case TitleWinLightPlainPanel:
      case TitleWinDarkPlainPanel:
         if (!root->inEditMode())
            return false;
         break;
   }
   return SimpleText::pointInControl(parentCoordPoint);
}

// GuiTitleWin::write (slot 1): three zeros, two members, the mode, then
// SimpleText's.
//@WRITTEN 0x004e2570 GuiTitleWin::write
Persistent::Base::Error GuiTitleWin::write(StreamIO &sio, int version, int user)
{
   Int32 zero = 0;
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(m_headerHeight);
   sio.write(m_edgeInset);
   sio.write(m_mode);
   return SimpleText::write(sio, version, user);
}

// GuiTitleWin::read (slot 0): three values into one discarded local, m_headerHeight,
// m_edgeInset, the mode through a temporary, then SimpleText's.
//@WRITTEN 0x004e2628 GuiTitleWin::read
Persistent::Base::Error GuiTitleWin::read(StreamIO &sio, int version, int user)
{
   Int32 discard;
   Int32 mode;
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&m_headerHeight);
   sio.read(&m_edgeInset);
   sio.read(&mode);
   m_mode = mode;
   return SimpleText::read(sio, version, user);
}

// GuiTitleWin::inspectRead (slot 11): SimpleText's, two members both
// under IDITG_WIN_TITLE_MARGIN 0x62251, the style list 0x62250, then the style applied.
//@WRITTEN 0x004e26c0 GuiTitleWin::inspectRead
void GuiTitleWin::inspectRead(Inspect *insp)
{
   SimpleText::inspectRead(insp);
   insp->read(IDITG_WIN_TITLE_MARGIN, m_edgeInset);
   Int32 mode;
   insp->readSimTagPairList(IDITG_WIN_STLYE, mode);
   insp->read(IDITG_WIN_TITLE_MARGIN, m_headerHeight);
   setModeAndAppearance(mode);
}

// GuiTitleWin::inspectWrite.
//@WRITTEN 0x004e27a8 GuiTitleWin::inspectWrite
void GuiTitleWin::inspectWrite(Inspect *insp)
{
   SimpleText::inspectWrite(insp);
   insp->write(IDITG_WIN_TITLE_MARGIN, m_edgeInset);
   Int32 shownMode = m_mode;
   insp->writeSimTagPairList(IDITG_WIN_STLYE, shownMode, 8,
                             IDITG_WIN_LIGHT_WINDOW, 0, IDITG_WIN_DARK_WINDOW, 1, IDITG_WIN_LIGHT_TITLE_WIN, 2, IDITG_WIN_DARK_TITLE_WIN, 3,
                             IDITG_WIN_LIGHT_RND_PANEL, 4, IDITG_WIN_DARK_RND_PANEL, 5, IDITG_WIN_LIGHT_PANEL, 6, IDITG_WIN_DARK_PANEL, 7);
   insp->write(IDITG_WIN_TITLE_MARGIN, m_headerHeight);
}

}  // namespace SimGui
