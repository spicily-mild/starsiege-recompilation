#include <g_bitmap.h>
#include "guiTextEdit.h"
#include "ssTags.h"
#include "soundFX.h"

namespace SimGui
{

//@WRITTEN 0x004e4728 GuiTextEdit::GuiTextEdit
GuiTextEdit::GuiTextEdit()
{
   m_lastKeyDown = 0;
   m_focusLostMessage = 0;
   onSelectedCursorTag = IDCUR_I_BEAM;
   m_borderColour = 0xf2;
   m_activeBorderColour = 0xee;
   m_focusBorderColour = 0xec;
   m_fillColour = 0xf4;
}

//@WRITTEN 0x004e4798 GuiTextEdit::loseFirstResponder
bool GuiTextEdit::loseFirstResponder()
{
   if (m_focusLostMessage)
      onMessage(this, m_focusLostMessage);
   return TextEdit::loseFirstResponder();
}

// Sets the four colours, in constructor order.
//@WRITTEN 0x004e47c0 GuiTextEdit::setColors
void GuiTextEdit::setColors(Int32 borderColour, Int32 activeBorderColour, Int32 focusBorderColour, Int32 fillColour)
{
   m_borderColour = borderColour;
   m_activeBorderColour = activeBorderColour;
   m_focusBorderColour = focusBorderColour;
   m_fillColour = fillColour;
}

// Plays the rollover sound when the sound manager exists, then the Responder's handler.
//@WRITTEN 0x004e47e8 GuiTextEdit::onMouseEnter
void GuiTextEdit::onMouseEnter(const Event &event)
{
   Sfx::Manager::Play(manager, IDSFX_ROLLOVER);
   Responder::onMouseEnter(event);
}

// Copies the text into the control's console variable; TextEdit's onKeyUp is not called.
//@WRITTEN 0x004e4818 GuiTextEdit::onKeyUp
void GuiTextEdit::onKeyUp(const Event &)
{
   setVariable(text);
}

// Remembers the key and repaints; '<' and '>' are swallowed, anything else goes to TextEdit and
// then up the responder chain unless it is Escape, Tab or an arrow key.
//@WRITTEN 0x004e4824 GuiTextEdit::onKeyDown
void GuiTextEdit::onKeyDown(const Event &event)
{
   m_lastKeyDown = event.diKeyCode;
   setUpdate();
   if (event.ascii == '<' || event.ascii == '>')
      return;
   TextEdit::onKeyDown(event);
   switch (event.diKeyCode)
   {
      case DIK_ESCAPE:
      case DIK_TAB:
      case DIK_UP:
      case DIK_LEFT:
      case DIK_RIGHT:
      case DIK_DOWN:
         return;
   }
   Responder::onKeyDown(event);
}

// Draws nothing without the font.  The frame bitmap follows the state (inactive, idle, focused);
// a rect between the caps is outlined in the state's colour and filled with the fourth colour, and
// the text is clipped inside it and drawn through DrawText (TextEdit::onRender is not called).  An
// empty, unfocused edit that has a help tag draws that tag's string in the control's own font instead.
//@WRITTEN 0x004e488c GuiTextEdit::onRender
void GuiTextEdit::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   if (!(bool)hFont)
      return;
   Int32 frame = 0;
   Int32 colour = m_borderColour;
   if (active)
   {
      frame++;
      colour = m_activeBorderColour;
      if (root->getFirstResponder() == this)
      {
         frame++;
         colour = m_focusBorderColour;
      }
   }
   GFXBitmap *cap = m_bma->getBitmap(frame);
   RectI r(offset.x + cap->width - 1, offset.y,
           offset.x + extent.x - cap->width + 1, offset.y + extent.y - 1);
   sfc->drawRect2d(&r, colour);
   r.upperL.x++;
   r.upperL.y++;
   r.lowerR.x--;
   r.lowerR.y--;
   sfc->drawRect2d_f(&r, m_fillColour);
   sfc->drawBitmap2d(cap, &offset, GFX_FLIP_NONE);
   Point2I at(offset.x + extent.x - 6, offset.y);
   sfc->drawBitmap2d(cap, &at, GFX_FLIP_X);
   r.upperL.x++;
   r.upperL.y += 3;
   r.lowerR.x--;
   r.lowerR.y -= 3;
   setTextClipRect(r);
   if (!text[0] && helpTag && (bool)m_font && root->getFirstResponder() != this)
   {
      Resource<GFXFont> saved;
      saved = hFont;
      hFont = m_font;
      strcpy(text, SimTagDictionary::getString(helpTag));
      DrawText(sfc);
      text[0] = 0;
      hFont = saved;
   }
   else
      DrawText(sfc);
}

}

namespace SimGui
{
// SimpleText's onAdd; on success loads the edit bitmaps and sets the cursor and highlight colours and the font.
//@WRITTEN 0x004e4b6c GuiTextEdit::onAdd
bool GuiTextEdit::onAdd()
{
   if (!TextEdit::onAdd())
      return false;
   loadBitmapArray(IDPBA_EDIT);
   setCursorColor(0xec);
   setHighlightColor(0xee);
   m_font = SimResource::loadByTag(manager, IDFNT_LUCIDA_9_5, true);
   return true;
}

}  // namespace SimGui

namespace SimGui
{
// With a manager and its resource manager, loads the bitmap array named by the tag, makes its first
// three bitmaps transparent and sets the control's height to the first one's.
//@WRITTEN 0x004e4bd0 GuiTextEdit::loadBitmapArray
void GuiTextEdit::loadBitmapArray(Int32 tag)
{
   if (manager)
   {
      ResourceManager *rm = SimResource::get(manager);
      if (rm)
      {
         const char *name = SimTagDictionary::getString(manager, tag);
         m_bma = rm->load(name, true);
         for (int i = 0; i < 3; i++)
            m_bma->getBitmap(i)->attribute |= BMA_TRANSPARENT;
         extent.y = m_bma->getBitmap(0)->height;
      }
   }
}
}
