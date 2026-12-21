#include "soundFX.h"
#include "ssShellControls.h"
#include "guiTextWrap.h"
#include "ssGuiButton.h"
#include "cdAudio.h"
#include "ssCdRomInfo.h"
#include <simTerrain.h>
extern CDAudio *getRedbookDevice();
extern void loadModule( const char *name );          // ssCmdLineJoin.cpp, (setResourceSearchPath)

#define GUI_BUTTON_FRAME_RESTING   0
#define GUI_BUTTON_FRAME_PRESSED   1
#define GUI_BUTTON_FRAME_FOCUSED   2
#define GUI_BUTTON_FRAME_DISABLED  3
#define GUI_BUTTON_DISABLED_FRAME_COUNT 4

#define GUI_BUTTON_UNCHECKED_BITMAP_INDEX 0x1a
#define GUI_BUTTON_FOCUSED_UNCHECKED_BITMAP_INDEX 0x1b
#define GUI_BUTTON_CHECKED_BITMAP_INDEX 0x1c
#define GUI_BUTTON_FOCUSED_CHECKED_BITMAP_INDEX 0x1d

namespace SimGui
{
// GuiButton::GuiButton (PK0215).  SimpleText's constructor, the Resources cleared,
// then the stores in the image's order; it ends by releasing m_controlBitmap once more.
//@WRITTEN 0x004d9028 GuiButton::GuiButton
GuiButton::GuiButton()
{
   m_controlBitmapTag = IDBMP_BLACK;
   onSelectedCursorTag = IDCUR_HAND;
   m_unidentifiedFlagB = false;
   active = true;
   m_displayMode = GUI_BUTTON_MODE_PANEL_MEDIUM;
   m_primaryTextXOffset = 0x13;
   m_secondaryTextXOffset = 0x32;
   m_chatEntryClientId = 0;
   m_unidentifiedWordB = 0;
   m_secondaryFontTag = IDFNT_FONT_DEFAULT;
   m_secondaryFontHighlightTag = IDFNT_FONT_DEFAULT;
   m_secondaryFontDisabledTag = IDFNT_FONT_DEFAULT;
   m_text2Tag = 0;
   m_secondaryTextVPosDelta = 0;
   m_text2[0] = '\0';
   // The normal/disabled font tag roles are known from inspectRead; the asset name is unresolved.
   m_fontNameTag = IDFNT_FONT_DEFAULT;
   m_disabledFontNameTag = IDFNT_FONT_DEFAULT;
   m_mountSizeTag = 0;
   m_inspectorTextVerticalOffset = 0;
   m_mountSize[0] = '\0';
   m_checked = 0;
   m_frameBitmapArrayTag = 0;
   m_controlBitmapSize.set();
   m_frameUpperLeftInset.set();
   m_frameLowerRightInset.set();
   m_unidentifiedFlagC = false;
   m_controlBitmap = (ResourceObject *)NULL;
}

// A press toggles the check; a check box of a radio group stays checked and clears
// its siblings.
//@ 0x004d91c4
void GuiButton::onAction()
{
   m_checked = !m_checked;
   if (m_unidentifiedFlagC)
   {
      if (m_displayMode == GUI_BUTTON_MODE_CHECK_BOX || m_displayMode == GUI_BUTTON_MODE_CHECK_BOX_ALT)
      {
         m_checked = true;
         messageSiblings(GUI_BUTTON_MSG_UNCHECK);
      }
   }
   ActiveCtrl::onAction();
}

// A sibling's check clears this check box's.
//@ 0x004d9214
DWORD GuiButton::onMessage(SimObject *sender, DWORD msg)
{
   if (msg == GUI_BUTTON_MSG_UNCHECK)
   {
      if (m_displayMode == GUI_BUTTON_MODE_CHECK_BOX || m_displayMode == GUI_BUTTON_MODE_CHECK_BOX_ALT)
      {
         setUpdate();
         m_checked = false;
         return 0;
      }
   }
   return Responder::onMessage(sender, msg);
}

}

namespace SimGui
{
// The preview button's picture, loaded by file name; with both dimensions positive the button takes that size plus the 3-pixel border.
//@WRITTEN 0x004d9248 SimGui::GuiButton::setControlBitmapByName
void GuiButton::setControlBitmapByName( const char *name, Int32 width, Int32 height )
{
   m_controlBitmap = SimResource::loadByName( manager, name, true );
   if( (bool)m_controlBitmap && width > 0 && height > 0 )
   {
      extent.x = width + 3;
      extent.y = height + 3;
      m_controlBitmapSize.set( width, height );
   }
   setUpdate();
}

}

namespace SimGui
{
// The picture of a button that is stretched over its frame, loaded by file name, with the insets the frame keeps.
//@WRITTEN 0x004d92e0 SimGui::GuiButton::setControlBitmapAndRect
void GuiButton::setControlBitmapAndRect( const char *name, Point2I upperLeftInset, Point2I lowerRightInset )
{
   m_frameBitmap = SimResource::loadByName( manager, name, true );
   m_frameUpperLeftInset = upperLeftInset;
   m_frameLowerRightInset = lowerRightInset;
   setUpdate();
}

// GuiButton::setControlBitmapByTag (PK0215).  The bitmap by tag into m_controlBitmap; with
// it loaded and both dimensions positive, the control becomes that size plus 3 and m_controlBitmapSize gets the
// size itself.  Repaints either way.
//@WRITTEN 0x004d9340 GuiButton::setControlBitmapByTag
void GuiButton::setControlBitmapByTag(Int32 tag, Int32 width, Int32 height)
{
   m_controlBitmapTag = tag;
   m_controlBitmap = SimResource::loadByTag(manager, tag, true);
   if ((bool)m_controlBitmap && width > 0 && height > 0)
   {
      extent.x = width + 3;
      extent.y = height + 3;
      m_controlBitmapSize.set(width, height);
   }
   setUpdate();
}

}

namespace SimGui
{
// The loaded picture's file name; NULL when none is loaded.
//@WRITTEN 0x004d93e0 SimGui::GuiButton::getControlBitmapName
const char *GuiButton::getControlBitmapName()
{
   if( (bool)m_controlBitmap )
      return m_controlBitmap.getFileName();
   return NULL;
}

// GuiButton::setText2Font (PK0215): the tag into its member, the font into another.
//@WRITTEN 0x004d941c GuiButton::setText2Font
void GuiButton::setText2Font(Int32 tag)
{
   m_secondaryFontTag = tag;
   m_text2Font = SimResource::loadByTag(manager, m_secondaryFontTag, true);
}

// GuiButton::setText2FontHL (PK0215): the highlight tag and font members.
//@WRITTEN 0x004d9450 GuiButton::setText2FontHL
void GuiButton::setText2FontHL(Int32 tag)
{
   m_secondaryFontHighlightTag = tag;
   m_text2FontHL = SimResource::loadByTag(manager, m_secondaryFontHighlightTag, true);
}

// GuiButton::setText2FontDisabled (PK0215): the disabled tag and font members.
//@WRITTEN 0x004d9484 GuiButton::setText2FontDisabled
void GuiButton::setText2FontDisabled(Int32 tag)
{
   m_secondaryFontDisabledTag = tag;
   m_text2FontDisabled = SimResource::loadByTag(manager, m_secondaryFontDisabledTag, true);
}

void __fastcall setGuiButtonSecondaryText(SimpleText *button, const char *source);
void __fastcall setGuiButtonSizeDisplayName(Control *control, const char *source);

// Store the secondary text's tag and resolve the text from it.  Nothing in the image calls it.
//@ 0x004d94b8
void GuiButton::setText2Tag(SimTag tag)
{
   m_text2Tag = tag;
   setGuiButtonSecondaryText(this, NULL);
}

// Original member/free identity unresolved.
//@WRITTEN 0x004d94c8 setGuiButtonSecondaryText
void __fastcall setGuiButtonSecondaryText(SimpleText *button, const char *source)
{
   GuiButton *guiButton = static_cast<GuiButton *>(button);
   if (source)
   {
      strncpy(guiButton->m_text2, source, Inspect::MAX_STRING_LEN - 1);
      guiButton->m_text2Tag = 0;
   }
   else if (guiButton->m_text2Tag)
   {
      const char *resolved = SimTagDictionary::getString(guiButton->getManager(), guiButton->m_text2Tag);
      if (!resolved)
         strncpy(guiButton->m_text2, "bad tag", Inspect::MAX_STRING_LEN - 1);
      else
         strncpy(guiButton->m_text2, resolved, Inspect::MAX_STRING_LEN - 1);
   }
   guiButton->m_text2[Inspect::MAX_STRING_LEN - 1] = '\0';
}

// GuiButton helper: retain the font-name tag and replace its Resource<GFXFont> handle.
// Resource assignment unlocks the previous handle before storing the new one.
//@WRITTEN 0x004d9538 GuiButton::setFontResourceByTag
void GuiButton::setFontResourceByTag(Int32 tag)
{
   m_fontNameTag = tag;
   m_fontNameResource = SimResource::loadByTag(manager, m_fontNameTag, true);
}

// GuiButton helper: retain the disabled-font tag and replace its font resource.
//@WRITTEN 0x004d956c GuiButton::setDisabledFontResourceByTag
void GuiButton::setDisabledFontResourceByTag(Int32 tag)
{
   m_disabledFontNameTag = tag;
   m_disabledFontNameResource = SimResource::loadByTag(manager, m_disabledFontNameTag, true);
}

// The mount-size label's tag, then the label resolved from it.  Nothing in the image calls it.
//@ 0x004d95a0
void GuiButton::setMountSizeTag(SimTag tag)
{
   m_mountSizeTag = tag;
   setGuiButtonSizeDisplayName(this, NULL);
}

// Original member/free identity unresolved.
//@WRITTEN 0x004d95b0 setGuiButtonSizeDisplayName
void __fastcall setGuiButtonSizeDisplayName(Control *control, const char *source)
{
   GuiButton *guiButton = static_cast<GuiButton *>(control);
   if (source)
   {
      strncpy(guiButton->m_mountSize, source, Inspect::MAX_STRING_LEN - 1);
      guiButton->m_mountSizeTag = 0;
   }
   else if (guiButton->m_mountSizeTag)
   {
      const char *resolved = SimTagDictionary::getString(guiButton->getManager(), guiButton->m_mountSizeTag);
      if (!resolved)
         strncpy(guiButton->m_mountSize, "bad tag", Inspect::MAX_STRING_LEN - 1);
      else
         strncpy(guiButton->m_mountSize, resolved, Inspect::MAX_STRING_LEN - 1);
   }
   guiButton->m_mountSize[Inspect::MAX_STRING_LEN - 1] = '\0';
}

// The pointer entering an active button clicks.
//@ 0x004d9620
void GuiButton::onMouseEnter(const Event &event)
{
   if (active)
      Sfx::Manager::Play(manager, IDSFX_ROLLOVER);
   Responder::onMouseEnter(event);
}

//@ 0x004d9658
void GuiButton::onMouseLeave(const Event &event)
{
   ActiveCtrl::onMouseLeave(event);
}

// A change of the active state repaints.
//@ 0x004d9660
void GuiButton::onPreRender()
{
   if (active != m_unidentifiedFlagB)
   {
      m_unidentifiedFlagB = active;
      setUpdate();
   }
}

//@WRITTEN 0x004d967c GuiButton::onRender
void GuiButton::onRender(GFXSurface *sfc, Point2I offset, const Box2I &)
{
   switch (m_displayMode)
   {
      case GUI_BUTTON_MODE_PANEL_SMALL:
      case GUI_BUTTON_MODE_PANEL_MEDIUM:
      case GUI_BUTTON_MODE_PANEL_LARGE:
         drawMultiBitmapPanel(sfc, offset);
         break;
      case GUI_BUTTON_MODE_CHECK_BOX:
      case GUI_BUTTON_MODE_CHECK_BOX_ALT:
         drawCheckBoxBitmap(sfc, offset);
         break;
      case GUI_BUTTON_MODE_FOCUSABLE:
         drawFocusableBitmap(sfc, offset);
         break;
      case GUI_BUTTON_MODE_BITMAP_FRAME:
         drawBitmapFrame(sfc, offset);
         break;
      case GUI_BUTTON_MODE_WRAPPED_TEXT:
         drawWrappedText(sfc, offset);
         break;
      case GUI_BUTTON_MODE_MOUNT_SIZE:
      default:
         drawMountSizeButton(sfc, offset);
         break;
   }
}

//@WRITTEN 0x004d9748 GuiButton::drawBitmapFrame
void GuiButton::drawBitmapFrame(GFXSurface *sfc, Point2I offset)
{
   if (!(bool)m_frameBitmapArray)
      return;

   GFXBitmap *bitmap;
   if (active)
   {
      if (stateDepressed)
         bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_PRESSED);
      else
      {
         GFXBitmapArray &frames = *m_frameBitmapArray;
         bitmap = frames.getBitmap(this == root->getFirstResponder()
            ? GUI_BUTTON_FRAME_FOCUSED : GUI_BUTTON_FRAME_RESTING);
      }
   }
   else
   {
      if (m_frameBitmapArray->getCount() == GUI_BUTTON_DISABLED_FRAME_COUNT)
         bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_DISABLED);
      else
         bitmap = m_frameBitmapArray->getBitmap(GUI_BUTTON_FRAME_RESTING);
   }

   sfc->drawBitmap2d(bitmap, &offset, GFX_FLIP_NONE);

   if ((bool)m_frameBitmap)
   {
      Point2I size(extent.x - m_frameUpperLeftInset.x - m_frameLowerRightInset.x,
                   extent.y - m_frameUpperLeftInset.y - m_frameLowerRightInset.y);
      Point2I drawAt(offset.x + m_frameUpperLeftInset.x,
                 offset.y + m_frameUpperLeftInset.y);
      sfc->drawBitmap2d(m_frameBitmap, &drawAt, &size, GFX_FLIP_NONE);
   }
}

// GuiButton::drawWrappedText. Mode 7 draws a tagged label over its optional
// control bitmap, then frames the control with a focused or normal corner bitmap.
//@WRITTEN 0x004d9940 GuiButton::drawWrappedText
void GuiButton::drawWrappedText(GFXSurface *sfc, Point2I offset)
{
   Int32 borderColor;
   Point2I drawAt;
   if (!(bool)m_frameBitmapArray)
      return;

   if ((bool)m_controlBitmap)
   {
      drawAt.set(offset.x + 2, offset.y + 1);
      if (m_controlBitmapSize.x && m_controlBitmapSize.y)
         sfc->drawBitmap2d(m_controlBitmap, &drawAt, &m_controlBitmapSize, GFX_FLIP_NONE);
      else
         sfc->drawBitmap2d(m_controlBitmap, &drawAt, GFX_FLIP_NONE);
   }
   else if (helpTag && (bool)m_wrappedTextFont)
   {
      char line[GUI_BUTTON_WRAPPED_TEXT_LINE_BUFFER_SIZE];
      Vector<Int32> lineStarts(5);
      Vector<Int32> lineLengths(5);
      Int32 lineHeight;
      Point2I textAt;
      const char *label = SimTagDictionary::getString(helpTag);
      wrapText(m_wrappedTextFont, label, extent.x - GUI_BUTTON_WRAPPED_TEXT_WIDTH_INSET,
               lineStarts, lineLengths);

      lineHeight = m_wrappedTextFont->getHeight();
      textAt.x = offset.x;
      textAt.y = offset.y + (extent.y - lineHeight * lineStarts.size()) / 2;
      textAt.y -= GUI_BUTTON_WRAPPED_TEXT_TOP_INSET;
      for (Int32 i = 0; i < lineStarts.size(); i++)
      {
         textAt.x = offset.x;
         strncpy(line, label + lineStarts[i], lineLengths[i]);
         line[lineLengths[i]] = '\0';
         Int32 width = m_wrappedTextFont->getStrWidth(line);
         textAt.x += (extent.x - width) >> 1;
         sfc->drawText_p(m_wrappedTextFont, &textAt, line);
         textAt.y += lineHeight;
      }
   }

   GFXBitmap *corner;
   if (this == root->getFirstResponder())
   {
      borderColor = GUI_BUTTON_WRAPPED_BORDER_FOCUSED_COLOR;
      corner = m_frameBitmapArray->getBitmap(GUI_BUTTON_WRAPPED_CORNER_FOCUSED_FRAME);
   }
   else
   {
      borderColor = GUI_BUTTON_WRAPPED_BORDER_NORMAL_COLOR;
      corner = m_frameBitmapArray->getBitmap(GUI_BUTTON_WRAPPED_CORNER_NORMAL_FRAME);
   }
   RectI topBorder(offset.x + 1, offset.y,
                   offset.x + extent.x - 3, offset.y + extent.y - 2);
   sfc->drawRect2d(&topBorder, borderColor);

   Point2I leftTop(offset.x, offset.y + 3);
   Point2I leftBottom(offset.x, offset.y + extent.y - 4);
   sfc->drawLine2d(&leftTop, &leftBottom, borderColor);
   Point2I rightTop(offset.x + extent.x - 2, offset.y + 4);
   sfc->drawLine2d(&rightTop, &Point2I(offset.x + extent.x - 2, offset.y + extent.y - 4), borderColor);

   sfc->drawBitmap2d(corner, &Point2I(offset.x, offset.y), GFX_FLIP_NONE);
   sfc->drawBitmap2d(corner, &Point2I(offset.x + extent.x - 1 - corner->width, offset.y), GFX_FLIP_X);
   sfc->drawBitmap2d(corner, &Point2I(offset.x, offset.y + extent.y - 1 - corner->height), GFX_FLIP_Y);
   sfc->drawBitmap2d(corner, &Point2I(offset.x + extent.x - 1 - corner->width, offset.y + extent.y - 1 - corner->height), GFX_FLIP_XY);
}

// GuiButton::drawMountSizeButton, onRender's arm
// for mode 3 and anything above 8.  "mount_size.pba" on first use (all its frames transparent);
// a left cap (12 inactive, 13 idle, 14 focused) and right cap (15 / 16 / 17) joined by two rules
// (0xf2 inactive, 0xec focused, 0xef idle); with a size letter in m_mountSize, its frame (S 0, M 1,
// L 2, X 3, either case) beside the left cap and a divider at x + 19 - 4 (0xed unless inactive);
// the label at m_primaryTextXOffset (twice the cap width without a letter) and m_secondaryTextXOffset
// plus three cap widths, each centred on the cap's height.  Halvings are plain shifts.
//@WRITTEN 0x004d9ebc GuiButton::drawMountSizeButton
void GuiButton::drawMountSizeButton(GFXSurface *sfc, Point2I offset)
{
   if (!(bool)m_mountSizeBitmapArray)
   {
      m_mountSizeBitmapArray = SimResource::loadByName(manager, "mount_size.pba", true);
      for (int i = 0; i < m_mountSizeBitmapArray->getCount(); i++)
         m_mountSizeBitmapArray->getBitmap(i)->attribute |= BMA_TRANSPARENT;
   }

   GFXBitmap *right, *left;
   DWORD colour;
   bool focused;
   focused = this == root->getFirstResponder();
   if (active)
   {
      colour = focused ? 0xec : 0xef;
      left  = m_buttonBitmapArray->getBitmap(focused ? 0xe : 0xd);
      right = m_buttonBitmapArray->getBitmap(focused ? 0x11 : 0x10);
   }
   else
   {
      colour = 0xf2;
      left  = m_buttonBitmapArray->getBitmap(0xc);
      right = m_buttonBitmapArray->getBitmap(0xf);
   }
   sfc->drawBitmap2d(left, &offset, GFX_FLIP_NONE);
   Point2I start( offset.x + left->width, offset.y );
   Point2I end( offset.x + extent.x - right->width - 1, offset.y );
   sfc->drawLine2d(&start, &end, colour);
   start.y += extent.y - 1;
   end.y   += extent.y - 1;
   sfc->drawLine2d(&start, &end, colour);
   end.y = offset.y;
   sfc->drawBitmap2d(right, &end, GFX_FLIP_NONE);

   if (m_mountSize[0])
   {
      Int32 frame = 0;
      switch (m_mountSize[0])
      {
         case 'M':
         case 'm':
            frame = 1;
            break;
         case 'L':
         case 'l':
            frame = 2;
            break;
         case 'X':
         case 'x':
            frame = 3;
            break;
      }
      GFXBitmap *size = m_mountSizeBitmapArray->getBitmap(frame);
      Point2I drawAt(offset.x + left->width + 2,
                 ((left->height - size->height) >> 1) + offset.y);
      sfc->drawBitmap2d(size, &drawAt, GFX_FLIP_NONE);
      m_primaryTextXOffset = 0x13;
      start.set( offset.x + m_primaryTextXOffset - 4, offset.y + 1 );
      end.set( offset.x + m_primaryTextXOffset - 4, offset.y + extent.y - 2 );
      if (colour != 0xf2)
         colour = 0xed;
      sfc->drawLine2d(&start, &end, colour);
   }

   Resource<GFXFont> *fontResource;
   if (active)
      fontResource = stateDepressed ? &hFontHL : &hFont;
   else
      fontResource = &hFontDisabled;
   GFXFont *font = *fontResource;
   if (font)
   {
      if (!m_mountSize[0])
         m_primaryTextXOffset = 2 * left->width;
      Point2I drawAt(offset.x + m_primaryTextXOffset,
                 ((left->height - font->getHeight()) >> 1) + offset.y + textVPosDelta);
      sfc->drawText_p(font, &drawAt, text);
   }

   Resource<GFXFont> *font2Resource;
   if (active)
      font2Resource = stateDepressed ? &m_text2FontHL : &m_text2Font;
   else
      font2Resource = &m_text2FontDisabled;
   font = *font2Resource;
   if (font && m_text2[0])
   {
      Point2I drawAt(offset.x + m_secondaryTextXOffset + 2 * left->width + left->width,
                 ((left->height - font->getHeight()) >> 1) + offset.y + m_secondaryTextVPosDelta);
      sfc->drawText_p(font, &drawAt, m_text2);
   }
}

// GuiButton::drawMultiBitmapPanel, onRender's arm for modes 0..2.  The cap frame
// by mode and state (mode 0: 4 inactive, 5 idle, 6 focused, 7 focused and pressed; mode 2: 0..3;
// others 8..11), a rect between the caps outlined (0xf3 inactive, 0xec focused, 0xef idle) and
// filled 0xf4 one in, the cap at both ends (mirrored on the right), then the label centred in the
// font for the state.  Both halvings are plain shifts.
// The outline colour is a ?: in the drawRect2d call (no `colour` local): with a local the table has one candidate more and
// the first arm's getBitmap array pointer falls below the 31-entry cut; the font is converted from its Resource in each
// branch of the if/else.
//@WRITTEN 0x004da480 GuiButton::drawMultiBitmapPanel
void GuiButton::drawMultiBitmapPanel(GFXSurface *sfc, Point2I offset)
{
   enum {
      SmallDisabledCap = 0, SmallIdleCap = 1,
      SmallFocusedCap = 2, SmallPressedCap = 3,
      MediumDisabledCap = 4, MediumIdleCap = 5,
      MediumFocusedCap = 6, MediumPressedCap = 7,
      LargeDisabledCap = 8, LargeIdleCap = 9,
      LargeFocusedCap = 10, LargePressedCap = 11,
      FocusedBorderColor = 0xec, IdleBorderColor = 0xef,
      DisabledBorderColor = 0xf3, InteriorColor = 0xf4
   };
   GFXBitmap *cap;
   switch (m_displayMode)
   {
      case GUI_BUTTON_MODE_PANEL_SMALL:
         if (!active)
            cap = m_buttonBitmapArray->getBitmap(SmallDisabledCap);
         else
            cap = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
                     ? (stateDepressed ? SmallPressedCap : SmallFocusedCap) : SmallIdleCap);
         break;
      case GUI_BUTTON_MODE_PANEL_MEDIUM:
         if (!active)
            cap = m_buttonBitmapArray->getBitmap(MediumDisabledCap);
         else
            cap = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
                     ? (stateDepressed ? MediumPressedCap : MediumFocusedCap) : MediumIdleCap);
         break;
      default:
         if (!active)
            cap = m_buttonBitmapArray->getBitmap(LargeDisabledCap);
         else
            cap = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
                     ? (stateDepressed ? LargePressedCap : LargeFocusedCap) : LargeIdleCap);
         break;
   }

   RectI r(cap->width + offset.x - 1, offset.y,
           offset.x + extent.x - cap->width + 1, offset.y + extent.y - 1);
   sfc->drawRect2d(&r, active ? ((root->getFirstResponder() == this) ? FocusedBorderColor : IdleBorderColor) : DisabledBorderColor);
   r.upperL.x++;
   r.upperL.y++;
   r.lowerR.x--;
   r.lowerR.y--;
   sfc->drawRect2d_f(&r, InteriorColor);
   sfc->drawBitmap2d(cap, &offset, GFX_FLIP_NONE);
   Point2I drawAt(offset.x + extent.x - 1 - cap->width, offset.y);
   sfc->drawBitmap2d(cap, &drawAt, GFX_FLIP_X);

   GFXFont *font;
   if (!active)
      font = hFontDisabled;
   else
      font = stateDepressed ? hFontHL : hFont;
   if (font)
   {
      drawAt.x = ((extent.x - font->getStrWidth(text)) >> 1) + offset.x;
      drawAt.y = ((extent.y - font->getHeight()) >> 1) + offset.y + textVPosDelta;
      sfc->drawText_p(font, &drawAt, text);
   }
}

// GuiButton::getCheckBoxWidth (caller createPageButtons).
// For the check-box modes 4 and 8, the label's
// width plus the box (frame 0x13) plus 15, when the box, the font and the text exist; otherwise
// the control's width.
//@WRITTEN 0x004da840 GuiButton::getCheckBoxWidth
Int32 GuiButton::getCheckBoxWidth()
{
   switch (m_displayMode)
   {
      case GUI_BUTTON_MODE_CHECK_BOX:
      case GUI_BUTTON_MODE_CHECK_BOX_ALT:
      {
         GFXBitmap *box = m_buttonBitmapArray->getBitmap(GUI_BUTTON_CHECKBOX_DISABLED_CHECKED_FRAME);
         if (box && (bool)hFont && text)
            return hFont->getStrWidth(text) + box->width + 15;
      }
   }
   return extent.x;
}

// GuiButton::applyControlStateAppearance, a 9-entry switch on the mode (stored
// first), from onAdd: the height (and for 5 and 6 the width) from the mode's frame, the text raise
// and the font triple; mode 3 also the second label's fonts and raise; 6 and 7 their own arrays.
//@WRITTEN 0x004da8e8 GuiButton::applyControlStateAppearance
void GuiButton::applyControlStateAppearance(UInt32 state)
{
   UInt32 mode = state;
   m_displayMode = mode;
   switch (mode)
   {
      case GUI_BUTTON_MODE_CHECK_BOX_ALT:
         textVPosDelta = -5;
         extent.y = m_buttonBitmapArray->getBitmap(GUI_BUTTON_CHECKBOX_IDLE_UNCHECKED_FRAME)->height + 2;
         setFont(IDFNT_LUCIDA_9_2);
         setFontHL(IDFNT_LUCIDA_9_2);
         setFontDisabled(IDFNT_LUCIDA_9_5);
         break;
      case GUI_BUTTON_MODE_CHECK_BOX:
         extent.y = m_buttonBitmapArray->getBitmap(GUI_BUTTON_CHECKBOX_IDLE_UNCHECKED_FRAME)->height;
         setFont(IDFNT_FONTIS_12_2);
         setFontHL(IDFNT_FONTIS_12_2);
         setFontDisabled(IDFNT_FONTIS_12_5);
         break;
      case GUI_BUTTON_MODE_MOUNT_SIZE:
         extent.y = m_buttonBitmapArray->getBitmap(0xc)->height;
         textVPosDelta = -3;
         setFont(IDFNT_FONTIS_12_2);
         setFontHL(IDFNT_FONTIS_12_1);
         setFontDisabled(IDFNT_FONTIS_12_5);
         m_secondaryTextVPosDelta = -5;
         setText2Font(IDFNT_LUCIDA_9_2);
         setText2FontHL(IDFNT_LUCIDA_9_1);
         setText2FontDisabled(IDFNT_LUCIDA_9_5);
         break;
      case GUI_BUTTON_MODE_PANEL_SMALL:
         extent.y = m_buttonBitmapArray->getBitmap(0)->height;
         textVPosDelta = -3;
         setFont(IDFNT_FONTIS_10_2);
         setFontHL(IDFNT_FONTIS_10_1);
         setFontDisabled(IDFNT_FONTIS_10_5);
         break;
      case GUI_BUTTON_MODE_PANEL_MEDIUM:
         extent.y = m_buttonBitmapArray->getBitmap(4)->height;
         textVPosDelta = -3;
         setFont(IDFNT_FONTIS_13_2);
         setFontHL(IDFNT_FONTIS_13_1);
         setFontDisabled(IDFNT_FONTIS_13_5);
         break;
      case GUI_BUTTON_MODE_FOCUSABLE:
         extent.x = m_buttonBitmapArray->getBitmap(0x1d)->width;
         extent.y = m_buttonBitmapArray->getBitmap(0x1d)->height;
         break;
      case GUI_BUTTON_MODE_BITMAP_FRAME:
         setBitmapArrayFromTag(m_frameBitmapArrayTag);
         if ((bool)m_frameBitmapArray)
         {
            extent.x = m_frameBitmapArray->getBitmap(1)->width;
            extent.y = m_frameBitmapArray->getBitmap(1)->height;
         }
         break;
      case GUI_BUTTON_MODE_WRAPPED_TEXT:
      {
         setControlBitmapByTag(m_controlBitmapTag, 0, 0);
         setBitmapArrayFromTag(IDPBA_COMP_LIST_PANE);
         for (int i = 0; i < m_frameBitmapArray->getCount(); i++)
            m_frameBitmapArray->getBitmap(i)->attribute |= BMA_TRANSPARENT;
         if ((bool)m_controlBitmap)
         {
            m_controlBitmapSize.set( extent.x - 3, extent.y - 3 );
         }
         break;
      }
      default:                                                          // 1, and anything above 8
         extent.y = m_buttonBitmapArray->getBitmap(8)->height;
         textVPosDelta = -3;
         setFont(IDFNT_FONTIS_16_2);
         setFontHL(IDFNT_FONTIS_16_1);
         setFontDisabled(IDFNT_FONTIS_16_5);
         break;
   }
}

// GuiButton::drawFocusableBitmap, onRender's arm for mode 5: frame 0x1a idle / 0x1b
// focused, or 0x1c / 0x1d with the second-state flag set, at the control's origin.
//@WRITTEN 0x004dae20 GuiButton::drawFocusableBitmap
void GuiButton::drawFocusableBitmap(GFXSurface *sfc, Point2I offset)
{
   GFXBitmap *bmp;
   if (m_checked)
      bmp = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
         ? GUI_BUTTON_FOCUSED_CHECKED_BITMAP_INDEX : GUI_BUTTON_CHECKED_BITMAP_INDEX);
   else
      bmp = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
         ? GUI_BUTTON_FOCUSED_UNCHECKED_BITMAP_INDEX : GUI_BUTTON_UNCHECKED_BITMAP_INDEX);
   sfc->drawBitmap2d(bmp, &offset, GFX_FLIP_NONE);
}

}

namespace SimGui
{
// onRender calls this for display modes 4 and 8.
//@WRITTEN 0x004daef0 GuiButton::drawCheckBoxBitmap
void GuiButton::drawCheckBoxBitmap(GFXSurface *sfc, Point2I offset)
{
   GFXBitmap *box;
   if (!active)
   {
      box = m_buttonBitmapArray->getBitmap(m_checked ? GUI_BUTTON_CHECKBOX_DISABLED_CHECKED_FRAME
                                                     : GUI_BUTTON_CHECKBOX_DISABLED_UNCHECKED_FRAME);
   }
   else if (m_checked)
   {
      box = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
                                ? (stateDepressed ? GUI_BUTTON_CHECKBOX_FOCUSED_PRESSED_CHECKED_FRAME
                                                  : GUI_BUTTON_CHECKBOX_FOCUSED_CHECKED_FRAME)
                                : GUI_BUTTON_CHECKBOX_IDLE_CHECKED_FRAME);
   }
   else
   {
      box = m_buttonBitmapArray->getBitmap(this == root->getFirstResponder()
                                ? (stateDepressed ? GUI_BUTTON_CHECKBOX_FOCUSED_PRESSED_UNCHECKED_FRAME
                                                  : GUI_BUTTON_CHECKBOX_FOCUSED_UNCHECKED_FRAME)
                                : GUI_BUTTON_CHECKBOX_IDLE_UNCHECKED_FRAME);
   }

   sfc->drawBitmap2d(box, &offset, GFX_FLIP_NONE);

   GFXFont *font;
   if (!active)
      font = hFontDisabled;
   else
   {
      Resource<GFXFont> *fontResource = stateDepressed ? &hFontHL : &hFont;
      font = *fontResource;
   }
   if (font)
   {
      Point2I at;
      at.x = offset.x + box->width + GUI_BUTTON_CHECKBOX_TEXT_GAP;
      at.y = ((extent.y - font->getHeight()) >> 1) + offset.y + textVPosDelta;
      sfc->drawText_p(font, &at, text);
   }
}

// The base panel frames are a filename tag. Original 0x4db0d8 resolves the name through the
// shared tag dictionary, loads through SimResource's manager, then marks every frame transparent.
//@WRITTEN 0x004db0d8 GuiButton::loadBaseBitmapArrayFromTagName
void GuiButton::loadBaseBitmapArrayFromTagName(Int32 tag)
{
   if (manager)
   {
      ResourceManager *resourceManager = SimResource::get(manager);
      if (resourceManager)
      {
         const char *fileName = SimTagDictionary::getString(tag);
         m_buttonBitmapArray = resourceManager->load(fileName, true);
         if ((bool)m_buttonBitmapArray)
            for (Int32 frame = 0; frame < m_buttonBitmapArray->getCount(); ++frame)
               m_buttonBitmapArray->getBitmap(frame)->attribute |= BMA_TRANSPARENT;
      }
   }
}

// GuiButton::setBitmapArrayFromTag (PK0183): with a manager, the tag into the array-tag member
// and, when non-zero, its name into setBitmapArrayByName.
//@WRITTEN 0x004db1bc GuiButton::setBitmapArrayFromTag
void GuiButton::setBitmapArrayFromTag(Int32 tag)
{
   if (!manager)
      return;
   m_frameBitmapArrayTag = tag;
   if (tag)
      setBitmapArrayByName(SimTagDictionary::getString(tag));
}

// GuiButton::setBitmapArrayByName (PK0183): with a manager, m_frameBitmapArray by name.
//@WRITTEN 0x004db1e8 GuiButton::setBitmapArrayByName
void GuiButton::setBitmapArrayByName(const char *name)
{
   if (!manager)
      return;
   m_frameBitmapArray = SimResource::loadByName(manager, name, true);
}

// Original 0x4db218 installs the base frames before selecting a display mode; its font resource
// is loaded last. The old inline onAdd skipped the mode's extent and modes 3..8 entirely.
//@WRITTEN 0x004db218 GuiButton::onAdd
bool GuiButton::onAdd()
{
   if (!SimpleText::onAdd())
      return false;
   loadBaseBitmapArrayFromTagName(IDPBA_BTN_CRNR);
   applyControlStateAppearance(m_displayMode);
   m_wrappedTextFont = SimResource::loadByTag(manager, IDFNT_LUCIDA_10_5, true);
   return true;
}

// read's fields in its order; the second font tag's slot carries the mode 6 and 7
// tags.
//@ 0x004db274
Persistent::Base::Error GuiButton::write(StreamIO &sio, int version, int user)
{
   sio.write(m_secondaryTextXOffset);
   if (m_displayMode == GUI_BUTTON_MODE_BITMAP_FRAME)
      sio.write(m_frameBitmapArrayTag);
   else if (m_displayMode == GUI_BUTTON_MODE_WRAPPED_TEXT)
      sio.write(m_controlBitmapTag);
   else
      sio.write(m_secondaryFontTag);
   sio.write(m_secondaryFontHighlightTag);
   sio.write(m_secondaryTextVPosDelta);
   sio.write(m_displayMode);
   return SimpleText::write(sio, version, user);
}

//@WRITTEN 0x004db360 GuiButton::read
Persistent::Base::Error GuiButton::read(StreamIO &sio, int version, int user)
{
   sio.read(&m_secondaryTextXOffset);
   sio.read(&m_secondaryFontTag);
   sio.read(&m_secondaryFontHighlightTag);
   sio.read(&m_secondaryTextVPosDelta);
   UInt32 displayMode;
   sio.read(&displayMode);
   m_displayMode = displayMode;
   if( m_displayMode == GUI_BUTTON_MODE_BITMAP_FRAME )
   {
      m_frameBitmapArrayTag = m_secondaryFontTag;
      m_secondaryFontTag = 0;
   }
   else if( m_displayMode == GUI_BUTTON_MODE_WRAPPED_TEXT )
   {
      m_controlBitmapTag = m_secondaryFontTag;
      m_secondaryFontTag = 0;
   }
   return SimpleText::read(sio, version, user);
}

// GuiButton::inspectRead, virtual slot 11. The pair list precedes the
// per-button inspector fields; resource and display-text appliers run after all fields are read.
//@WRITTEN 0x004db42c GuiButton::inspectRead
void GuiButton::inspectRead(Inspect *insp)
{
   SimpleText::inspectRead(insp);

   Int32 displayMode;
   insp->readSimTagPairList(IDITG_BTN_STYLE, displayMode);
   m_displayMode = displayMode;
   insp->read(IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_secondaryFontTag);
   insp->read(IDITG_HL_FONTNAME_TAT, NULL, NULL, NULL, m_secondaryFontHighlightTag);
   insp->read(IDITG_DISABLED_FONTNAME_TAG, NULL, NULL, NULL, m_secondaryFontDisabledTag);
   insp->read(IDITG_TEXT_TAG, NULL, NULL, NULL, m_text2Tag);
   insp->read(IDITG_TEXT, m_text2);
   insp->read(IDITG_TEXT_V_POS_DELTA, m_secondaryTextVPosDelta);
   insp->read(IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_fontNameTag);
   insp->read(IDITG_DISABLED_FONTNAME_TAG, NULL, NULL, NULL, m_disabledFontNameTag);
   insp->read(IDITG_TEXT, m_mountSize);
   insp->read(IDITG_TEXT_V_POS_DELTA, m_inspectorTextVerticalOffset);
   insp->read(IDITG_FONTNAME_TAG, m_primaryTextXOffset);
   insp->read(IDITG_FONTNAME_TAG, m_secondaryTextXOffset);
   insp->read(IDITG_BMA_TAG, NULL, NULL, NULL, m_frameBitmapArrayTag);
   insp->read(IDITG_BMP_TAG, NULL, NULL, NULL, m_controlBitmapTag);

   setGuiButtonSecondaryText(this, NULL);
   setText2Font(m_secondaryFontTag);
   setText2FontHL(m_secondaryFontHighlightTag);
   setText2FontDisabled(m_secondaryFontDisabledTag);
   setGuiButtonSizeDisplayName(this, NULL);
   setFontResourceByTag(m_fontNameTag);
   setDisabledFontResourceByTag(m_disabledFontNameTag);
   applyControlStateAppearance(m_displayMode);
}

// GuiButton::inspectWrite, virtual slot 12: inspectRead's fields in the same order, the style as a pair list (the eight
// button styles) and each tag as a range of its kind.
//@ 0x004db728
void GuiButton::inspectWrite(Inspect *insp)
{
   SimpleText::inspectWrite(insp);
   Int32 displayMode = m_displayMode;
   insp->writeSimTagPairList(IDITG_BTN_STYLE, displayMode, 8,
                             IDITG_BTN_MAIN_SMALL, 2, IDITG_BTN_MAIN_MEDIUM, 0, IDITG_BTN_MAIN_LARGE, 1,
                             IDITG_BTN_KNOB_LARGE, 3, IDITG_BTN_CHECK_BOX, 4, IDITG_BTN_FIRE_CHAIN, 5,
                             IDITG_BTN_BMP, 6, IDITG_BTN_CELL, 7);
   insp->write(IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32)m_secondaryFontTag);
   insp->write(IDITG_HL_FONTNAME_TAT, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32)m_secondaryFontHighlightTag);
   insp->write(IDITG_DISABLED_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32)m_secondaryFontDisabledTag);
   insp->write(IDITG_TEXT_TAG, false, IDDAT_BEG_GUI_STR, IDDAT_END_GUI_STR, (Int32)m_text2Tag);
   insp->write(IDITG_TEXT, m_text2);
   insp->write(IDITG_TEXT_V_POS_DELTA, (Int32)m_secondaryTextVPosDelta);
   insp->write(IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32)m_fontNameTag);
   insp->write(IDITG_DISABLED_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32)m_disabledFontNameTag);
   insp->write(IDITG_TEXT, m_mountSize);
   insp->write(IDITG_TEXT_V_POS_DELTA, (Int32)m_inspectorTextVerticalOffset);
   insp->write(IDITG_FONTNAME_TAG, (Int32)m_primaryTextXOffset);
   insp->write(IDITG_FONTNAME_TAG, (Int32)m_secondaryTextXOffset);
   insp->write(IDITG_BMA_TAG, true, IDRES_BEG_GUI_PBA, IDRES_END_GUI_PBA, (Int32)m_frameBitmapArrayTag);
   insp->write(IDITG_BMP_TAG, true, IDRES_BEG_GUI_BMP, IDRES_END_GUI_BMP, (Int32)m_controlBitmapTag);
}

// rescan the drives.  The OK button insists that the wanted disc is now in (mode & found); any other
// button forgets which disc was wanted.  Then the audio device is reopened on the canvas, the prompt latch is
// cleared, the resource search path is refreshed and the dialog answers cancel (closes).
//@WRITTEN 0x004dbacc SimGui::Gui2ndCDButton::onAction
void Gui2ndCDButton::onAction()
{
   g_ssCdRom.read( manager );
   if( message == IDDLG_OK )
   {
      if( ( g_ssCdRom.mode & g_ssCdRom.foundMask ) == 0 )
         return;
   }
   else
      g_ssCdRom.mode = 0;

   CDAudio *device = getRedbookDevice();
   if( device )
      device->open( root );
   g_ssCdRom.promptLatched = false;
   loadModule( Console->getVariable( "$consoleWorld::appendedSearchPath" ) );
   onMessage( 0, IDDLG_CANCEL );
}
}
