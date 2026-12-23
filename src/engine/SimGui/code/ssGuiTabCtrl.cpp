#include <g_bitmap.h>
#include "darkstar.strings.h"
#include <g_surfac.h>
#include "r_clip.h"

#include "ssGuiTabList.h"

#define TAB_MODE_ONE_LINE         0          // setPanelDisplayMode: the label alone, centred
#define TAB_MODE_TWO_LINES        1          // the label and the name under it (the constructor's mode)
#define TAB_ONE_LINE_TEXT_DELTA   (-2)
#define TAB_TWO_LINES_TEXT_DELTA  2
#define TAB_NAME_LINE_GAP         (-4)       // m_nameLineGap: the second line's offset from the first line's height
#define TAB_NAME_MAX_LENGTH       0x4f
#define TAB_BLINK_INTERVAL        0.25f      // seconds between the panel flag's toggles
#define TAB_SELECTED_SHIFT        4          // a frame index drops by this when the tab is not selected
#define TAB_BODY_TRIM             8          // the unselected two-line tab clips this many rows off its bottom

namespace SimGui
{
// SimpleText's constructor, the two Resources cleared, then the stores in the image's order.  Two members are not stored.
//@WRITTEN 0x004f50cc GuiTabCtrl::GuiTabCtrl
GuiTabCtrl::GuiTabCtrl()
{
   setSelectedCursorTag( IDCUR_HAND );
   m_wasActive = false;
   active = true;
   m_bitmapTag = 0;
   m_reservedAfterActive = 0;
   m_selected = false;
   m_displayMode = TAB_MODE_TWO_LINES;
   m_nameTag = IDSTR_STRING_DEFAULT;
   m_name[0] = '\0';
   m_nameLineGap = TAB_NAME_LINE_GAP;
   m_disabled = false;
   m_panelFlag = false;
   m_panelFlagShown = false;
}

// The tab's panel flag: m_panelFlag = flag, m_panelFlagShown = 1, m_panelFlagTime = the manager's current time, then a repaint.  Appended here, past the
// last `#line` pin, so no earlier line moves.
//@WRITTEN 0x004f5164 GuiTabCtrl::setPanelFlagAndStamp
void GuiTabCtrl::setPanelFlagAndStamp( bool flag )
{
   m_panelFlag = flag;
   m_panelFlagShown = true;
   m_panelFlagTime = manager->getCurrentTime();
   setUpdate();
}

// The name text: a string copies in and drops the tag; no string resolves the tag ("bad tag" when it misses) into the 0x4f-byte name.
//@WRITTEN 0x004f5188 GuiTabCtrl::setDisplayNameFromTag
void GuiTabCtrl::setDisplayNameFromTag(const char *name)
{
   if (name)
   {
      strncpy(m_name, name, TAB_NAME_MAX_LENGTH);
      textTag = 0;                                           // SimpleText's tag, not m_nameTag
   }
   else if (m_nameTag)
   {
      const char *resolved = SimTagDictionary::getString(manager, m_nameTag);
      if (!resolved)
         strncpy(m_name, "bad tag", TAB_NAME_MAX_LENGTH);
      else
         strncpy(m_name, resolved, TAB_NAME_MAX_LENGTH);
   }
   m_name[TAB_NAME_MAX_LENGTH] = '\0';
   setUpdate();
}

// Outside edit mode a point hits only where the tab's left cap, mirrored right cap or body column has a non-zero pixel.
//@WRITTEN 0x004f5200 GuiTabCtrl::pointInControl
bool GuiTabCtrl::pointInControl(Point2I &pt)
{
   if (root->inEditMode())
      return Control::pointInControl(pt);
   if (!Control::pointInControl(pt))
      return false;
   Int32 x = pt.x - position.x;
   Int32 y = pt.y - position.y;
   if (!(bool)m_tabFrames)
      return false;
   GFXBitmap *cap = m_tabFrames->getBitmap(m_selected ? 7 : 7 - TAB_SELECTED_SHIFT);
   GFXBitmap *body = m_tabFrames->getBitmap(m_selected ? 15 : 15 - TAB_SELECTED_SHIFT);
   BYTE pixel;
   if (x < cap->width)
      pixel = cap->pBits[y * cap->stride + x];
   else if (x > extent.x - cap->width)
      pixel = cap->pBits[y * cap->stride + extent.x - x];
   else
      pixel = body->pBits[body->stride * y];
   if (pixel)
      return true;
   return false;
}

// The display mode picks the tab body bitmaps, the three fonts and the text delta.
//@WRITTEN 0x004f5380 GuiTabCtrl::setPanelDisplayMode
void GuiTabCtrl::setPanelDisplayMode(Int32 mode)
{
   m_displayMode = mode;
   switch (m_displayMode)
   {
      case TAB_MODE_ONE_LINE:
         reloadTabFramesFromTag(IDPBA_TABS_SMALL);
         setFont(IDFNT_FONTIS_10_2);
         setFontHL(IDFNT_FONTIS_10_1);
         setFontDisabled(IDFNT_FONTIS_10_5);
         textVPosDelta = TAB_ONE_LINE_TEXT_DELTA;
         break;
      case TAB_MODE_TWO_LINES:
         reloadTabFramesFromTag(IDPBA_TABS_LARGE);
         setFont(IDFNT_FONTIS_10_2);
         setFontHL(IDFNT_FONTIS_10_1);
         setFontDisabled(IDFNT_FONTIS_10_5);
         textVPosDelta = TAB_TWO_LINES_TEXT_DELTA;
         break;
   }
}

// GuiTabCtrl::onMessage (responder thunk): 0x22665 deselects;
// Every message is swallowed (returns msg, never forwards).  So the sibling broadcast above
// stops at the other tabs.
//@ 0x004f5420
DWORD GuiTabCtrl::onMessage(SimObject *, DWORD msg)
{
   if (msg == IDTAB_SIBLING_SEND_BACKGROUND)
      m_selected = false;
   return msg;
}

// The panel flag toggles every quarter second; a change of the active state repaints.
//@WRITTEN 0x004f5434 GuiTabCtrl::onPreRender
void GuiTabCtrl::onPreRender()
{
   if (m_panelFlag)
   {
      if (manager->getCurrentTime() - m_panelFlagTime > TAB_BLINK_INTERVAL)
      {
         m_panelFlagShown = !m_panelFlagShown;
         m_panelFlagTime = manager->getCurrentTime();
         setUpdate();
      }
   }
   if (active != m_wasActive)
   {
      m_wasActive = active;
      setUpdate();
   }
}
}

// GuiTabCtrl::onAction -- vtable slot 54: tell the sibling tabs, tell the parent, mark this tab selected, then
// ActiveCtrl::onAction, whose message (the tab's tag) walks the responder chain to the delegate.
//@WRITTEN 0x004f54a8 SimGui::GuiTabCtrl::onAction
void SimGui::GuiTabCtrl::onAction()
{
   messageSiblings( IDTAB_SIBLING_SEND_BACKGROUND );
   parent->onMessage( this, IDTAB_SIBLING_SEND_BACKGROUND );
   m_selected = true;
   ActiveCtrl::onAction();
}

namespace SimGui
{
// The tab body: a left cap, a run of the fill frame, a right cap (the left one flipped); an unselected two-line tab then clips its bottom
// rows away; then the label bitmap, or the label text (and in two-line mode the name below it).  A frame index drops by TAB_SELECTED_SHIFT when the tab is not
// selected; the frame itself follows the active, group and focus state.
//@WRITTEN 0x004f54dc GuiTabCtrl::onRender
void GuiTabCtrl::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   if (!(bool)m_tabFrames)
      return;

   GFXBitmap *cap;
   GFXBitmap *fill;
   if (!active || m_disabled)
      cap = m_tabFrames->getBitmap(m_selected ? 4 : 4 - TAB_SELECTED_SHIFT);
   else if (this == root->getFirstResponder() || (m_panelFlag && m_panelFlagShown))
      cap = m_tabFrames->getBitmap(m_selected ? 6 : 6 - TAB_SELECTED_SHIFT);
   else
      cap = m_tabFrames->getBitmap(m_selected ? 5 : 5 - TAB_SELECTED_SHIFT);

   if (!active || m_disabled)
      fill = m_tabFrames->getBitmap(m_selected ? 12 : 12 - TAB_SELECTED_SHIFT);
   else if (this == root->getFirstResponder() || (m_panelFlag && m_panelFlagShown))
      fill = m_tabFrames->getBitmap(m_selected ? 14 : 14 - TAB_SELECTED_SHIFT);
   else
      fill = m_tabFrames->getBitmap(m_selected ? 13 : 13 - TAB_SELECTED_SHIFT);

   Int32 x = offset.x + cap->width;
   Int32 rightCapX = offset.x + extent.x - cap->width;
   Point2I drawAt;
   while (x < rightCapX)
   {
      drawAt.set(x, offset.y);
      sfc->drawBitmap2d(fill, &drawAt, GFX_FLIP_NONE);
      x += fill->width;
   }
   sfc->drawBitmap2d(cap, &offset, GFX_FLIP_NONE);
   drawAt.set(rightCapX, offset.y);
   sfc->drawBitmap2d(cap, &drawAt, GFX_FLIP_X);

   if (!m_selected && m_displayMode == TAB_MODE_TWO_LINES)
   {
      RectI r(offset.x, offset.y, offset.x + extent.x, offset.y + extent.y - TAB_BODY_TRIM);
      if (!rectClip(&r, &RectI(updateRect.fMin, updateRect.fMax)))
         return;
      r.lowerR.x--;
      r.lowerR.y--;
      sfc->setClipRect(&r);
   }

   if ((bool)m_iconFrames)
   {
      GFXBitmap *icon;
      if (!active || m_disabled)
         icon = m_iconFrames->getBitmap(0);
      else
         icon = m_iconFrames->getBitmap((stateDepressed || (m_panelFlag && m_panelFlagShown)) ? 2 : 1);
      drawAt.x = offset.x + ((extent.x - icon->width) >> 1);
      drawAt.y = offset.y + ((extent.y - icon->height) >> 1) + textVPosDelta;
      sfc->drawBitmap2d(icon, &drawAt, GFX_FLIP_NONE);
      return;
   }

   GFXFont *font;
   if (!active)
      font = hFontDisabled;
   else
      font = m_selected ? hFontHL : hFont;
   if (!font)
      return;

   if (m_displayMode == TAB_MODE_ONE_LINE)
   {
      drawAt.x = offset.x + ((extent.x - font->getStrWidth(text)) >> 1);
      drawAt.y = offset.y + ((extent.y - font->getHeight()) >> 1) + textVPosDelta;
      sfc->drawText_p(font, &drawAt, text);
   }
   else
   {
      drawAt.x = offset.x + ((extent.x - font->getStrWidth(text)) >> 1);
      drawAt.y = offset.y + textVPosDelta;
      sfc->drawText_p(font, &drawAt, text);
      drawAt.x = offset.x + ((extent.x - font->getStrWidth(m_name)) >> 1);
      drawAt.y += font->getHeight() + m_nameLineGap;
      sfc->drawText_p(font, &drawAt, m_name);
   }
}

// The tab body array by tag (every frame transparent) and the control's height from frame 13.
//@WRITTEN 0x004f5b94 GuiTabCtrl::reloadTabFramesFromTag
void GuiTabCtrl::reloadTabFramesFromTag(Int32 tag)
{
   if (!manager)
      return;
   ResourceManager *resourceManager = SimResource::get(manager);
   if (!resourceManager)
      return;
   const char *name = SimTagDictionary::getString(manager, tag);
   m_tabFrames = resourceManager->load(name, true);
   if ((bool)m_tabFrames)
   {
      for (Int32 i = 0; i < m_tabFrames->getCount(); i++)
         m_tabFrames->getBitmap(i)->attribute |= BMA_TRANSPARENT;
      extent.y = m_tabFrames->getBitmap(13)->height;
   }
}

// The label bitmap array by tag, every frame transparent.
//@WRITTEN 0x004f5cbc GuiTabCtrl::reloadIconFramesFromTag
void GuiTabCtrl::reloadIconFramesFromTag(Int32 tag)
{
   if (manager)
   {
      ResourceManager *resourceManager = SimResource::get(manager);
      if (resourceManager)
      {
         const char *name = SimTagDictionary::getString(manager, tag);
         m_iconFrames = resourceManager->load(name, true);
         if ((bool)m_iconFrames)
         {
            for (Int32 i = 0; i < m_iconFrames->getCount(); i++)
               m_iconFrames->getBitmap(i)->attribute |= BMA_TRANSPARENT;
         }
      }
   }
}


//@WRITTEN 0x004f5da4 GuiTabCtrl::onAdd
bool GuiTabCtrl::onAdd()
{
   if (!SimpleText::onAdd())
      return false;
   setPanelDisplayMode(m_displayMode);
   reloadIconFramesFromTag(m_bitmapTag);
   setDisplayNameFromTag(NULL);
   return true;
}

// GuiTabCtrl::write (slot 1): eight zero dwords, the label tag
// m_nameTag, m_displayMode, a zero, m_bitmapTag, then SimpleText's.
//@WRITTEN 0x004f5de0 GuiTabCtrl::write
Persistent::Base::Error GuiTabCtrl::write(StreamIO &sio, int version, int user)
{
   Int32 zero = 0;
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(m_nameTag);
   sio.write(m_displayMode);
   sio.write(zero);
   sio.write(m_bitmapTag);
   return SimpleText::write(sio, version, user);
}

// GuiTabCtrl::read: eight values read into one discarded local, the label
// tag into m_nameTag, the display mode through a temporary into m_displayMode, one more discarded value,
// the bitmap-array tag into m_bitmapTag, then SimpleText::read.  Twelve dwords.
//@WRITTEN 0x004f5f00 GuiTabCtrl::read
Persistent::Base::Error GuiTabCtrl::read(StreamIO &sio, int version, int user)
{
   Int32 discard;
   Int32 mode;
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&discard);
   sio.read(&m_nameTag);
   sio.read(&mode);
   m_displayMode = mode;
   sio.read(&discard);
   sio.read(&m_bitmapTag);
   return SimpleText::read(sio, version, user);
}

// GuiTabCtrl::inspectRead: SimpleText's, the display-mode pair list
// (0x6225a), the bitmap-array tag (Type_Tag 0x10c8fb) into m_bitmapTag, the label tag (Type_TagRange
// 0x10c8f4) into m_nameTag, then the three appliers.
//@WRITTEN 0x004f5ff0 GuiTabCtrl::inspectRead
void GuiTabCtrl::inspectRead(Inspect *insp)
{
   SimpleText::inspectRead(insp);
   Int32 mode;
   insp->readSimTagPairList(IDITG_BTN_STYLE, mode);
   insp->read(IDITG_PBA_TAG, NULL, NULL, m_bitmapTag);
   insp->read(IDITG_TEXT_TAG, NULL, NULL, NULL, m_nameTag);
   setPanelDisplayMode(mode);
   reloadIconFramesFromTag(m_bitmapTag);
   setDisplayNameFromTag(NULL);
}

// GuiTabCtrl::inspectWrite: SimpleText's, the display mode as a two-pair
// list (0x6225b = 0, 0x6225d = 1), the bitmap-array tag with filter "IDPBA_TAB*", and
// the label tag as a range 0x1fbd0..0x222df.
//@WRITTEN 0x004f60ec GuiTabCtrl::inspectWrite
void GuiTabCtrl::inspectWrite(Inspect *insp)
{
   SimpleText::inspectWrite(insp);
   insp->writeSimTagPairList(IDITG_BTN_STYLE, m_displayMode, 2, IDITG_BTN_MAIN_SMALL, 0, IDITG_BTN_MAIN_LARGE, 1);
   insp->write(IDITG_PBA_TAG, true, "IDPBA_TAB*", m_bitmapTag);
   insp->write(IDITG_TEXT_TAG, false, IDDAT_BEG_GUI_STR, IDDAT_END_GUI_STR, m_nameTag);
}

// GuiTabList::findHitControl.  Three passes, first hit wins: the selected
// tab (forward); then, walking backward, unselected tabs with ActiveCtrl::active set;
// then, backward again, unselected tabs with it clear.  Each pass requires the Visible bit
// (bit 1 of the flag word) and pointInControl (a virtual); a hit recurses into the tab (another virtual) with the point
// made tab-local.  No hit returns this.
//@WRITTEN 0x004f61ac GuiTabList::findHitControl
Control *GuiTabList::findHitControl(const Point2I &pt)
{
   Point2I p = pt;
   GuiTabCtrl *tab;
   iterator i;
   for (i = begin(); i != end(); i++)
   {
      tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (tab->m_selected && tab->flags.test(Visible) && tab->pointInControl(p))
      {
         p.x -= tab->getPosition().x;
         p.y -= tab->getPosition().y;
         return tab->findHitControl(p);
      }
   }
   for (i = end(); ; )
   {
      if (i == begin()) break;
      i--;
      tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (!tab->m_selected && tab->active && tab->flags.test(Visible) && tab->pointInControl(p))
      {
         p.x -= tab->getPosition().x;
         p.y -= tab->getPosition().y;
         return tab->findHitControl(p);
      }
   }
   for (i = end(); ; )
   {
      if (i == begin()) break;
      i--;
      tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (!tab->m_selected && !tab->active && tab->flags.test(Visible) && tab->pointInControl(p))
      {
         p.x -= tab->getPosition().x;
         p.y -= tab->getPosition().y;
         return tab->findHitControl(p);
      }
   }
   return this;
}

// GuiTabList::onRender.  Draws the children in three forward passes so the
// selected tab is painted last: unselected and inactive, unselected and active, then selected.
// It does not call the base onRender.
//@WRITTEN 0x004f638c GuiTabList::onRender
void GuiTabList::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   iterator i;
   for (i = begin(); i != end(); i++)
   {
      GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (!tab->m_selected && !tab->active)
         renderChild(tab, sfc, offset, updateRect);
   }
   for (i = begin(); i != end(); i++)
   {
      GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (!tab->m_selected && tab->active)
         renderChild(tab, sfc, offset, updateRect);
   }
   for (i = begin(); i != end(); i++)
   {
      GuiTabCtrl *tab = dynamic_cast<GuiTabCtrl *>(*i);
      if (tab->m_selected)
         renderChild(tab, sfc, offset, updateRect);
   }
}

// One child of Control::renderChildControls' loop as a GuiTabList member (`this` is
// passed and unused): the clip is the update rect inset by one; a Visible child gets its box
// (offset + position, + extent), the box inset by one is clipped against that and becomes the
// surface clip, and the box intersected with the update rect is what the child renders into.
//@WRITTEN 0x004f64f0 GuiTabList::renderChild
void GuiTabList::renderChild(Control *ctrl, GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   RectI clipRect(updateRect.fMin, updateRect.fMax);
   clipRect.lowerR -= 1;
   if (ctrl->flags.test(Visible))
   {
      Point2I newOffset = offset;
      Point2I xt = ctrl->getExtent();
      newOffset += ctrl->getPosition();
      xt += newOffset;
      Box2I bbox(newOffset, xt);

      RectI childClip(bbox.fMin.x, bbox.fMin.y, bbox.fMax.x - 1, bbox.fMax.y - 1);
      if (rectClip(&childClip, &clipRect))
      {
         sfc->setClipRect(&childClip);
         bbox.intersect(updateRect);
         ctrl->onRender(sfc, newOffset, bbox);
      }
   }
}

// GuiTabList::onMessage (Responder slot 14, through its thunk).  The tab strip
// consumes its tabs' 0x22665 (repaint, return) and forwards everything else to the plain
// Responder::onMessage: that is why the original's delegate sees 0x23155 from the
// General tab and never 0x22665.
//@ 0x004f6670
DWORD GuiTabList::onMessage(SimObject *sender, DWORD msg)
{
   if (msg == IDTAB_SIBLING_SEND_BACKGROUND)
   {
      setUpdate();
      return msg;
   }
   return Responder::onMessage(sender, msg);
}
}
