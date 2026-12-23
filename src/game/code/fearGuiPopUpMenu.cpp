#include <fearguipopupmenu.h>
#include <g_surfac.h>
#include <simguisimpletext.h>
#include <g_font.h>
#include <g_bitmap.h>
#include <simresource.h>
#include <darkstar.strings.h>
#include <simguidelegate.h>
#include <ssTags.h>
#include <fearguishellpal.h>

namespace SimGui
{
//@WRITTEN 0x004d77e0 GuiPopUpMenu::GuiPopUpMenu
GuiPopUpMenu::GuiPopUpMenu()
{
   pos.set(0, 0);
   ext.set(0, 0);
}

//------------------------------------------------------------------------------------------------
// PK0092: this class is the original SimGui::GuiPopUpMenu (sizeof 0x1e4,
// tag SGpm).  The layout is the same member for member: the six Resources at
// pos, ext, menuItems, MenuEntry 0x20 bytes
// (flags, tag, targeted, text, offset, extent).  The responder overrides are appended
// to the primary vtable in this class's declaration order: 53 onMouseMove, 54
// onMouseDragged, 55 onRightMouseDragged, 56 onMouseUp, 57 onRightMouseUp.
//------------------------------------------------------------------------------------------------

// GuiPopUpMenu::~GuiPopUpMenu: every entry deleted (its text with it), the vector
// emptied and destroyed, the six Resources released in reverse order, then Control's.
//@WRITTEN 0x004d786c GuiPopUpMenu::~GuiPopUpMenu
GuiPopUpMenu::~GuiPopUpMenu()
{
   for (int i = 0; i < menuItems.size(); i ++)
   {
      delete menuItems[i];
   }
   menuItems.clear();
}

// GuiPopUpMenu::appendMenu.  A string entry is the text's width plus 15 by the
// font's baseline plus 4, 20 in from the menu's left; a separator is the menu width less 7, 5 in.
// Either sits at the current bottom.  The menu is at least 150 wide and grows by each entry's
// height less 2.
//@WRITTEN 0x004d7988 GuiPopUpMenu::appendMenu
void GuiPopUpMenu::appendMenu(DWORD dwFlags, DWORD dwTag, LPCTSTR lpszText)
{
   MenuEntry *menuEntry = new MenuEntry;

   // Debug check - cannot specify MENU_STRING items with no string
   AssertFatal(!(dwFlags & MENU_STRING) || lpszText, 
      "GuiPopUpMenu: check appendMenu parameters");

   if ((dwFlags & MENU_STRING) && lpszText)
   {
      // Set the text
      menuEntry->lpszText = strnew(lpszText);

      // Set the size
      menuEntry->extent.x = rsFont->getStrWidth(lpszText) + 15;
      menuEntry->extent.y = rsFont->fi.baseline + 4;
      menuEntry->offset.x = pos.x + 20;
      menuEntry->offset.y = pos.y + ext.y;
   }
   else if (dwFlags & MENU_SEPARATOR)
   {
      // Set the size
      menuEntry->extent.x = ext.x - 7;
      menuEntry->extent.y = rsFont->fi.baseline + 4;
      menuEntry->offset.x = pos.x + 5;
      menuEntry->offset.y = pos.y + ext.y;
   }

   // Common stuff
   menuEntry->fTargeted = false;
   menuEntry->dwTag     = dwTag;
   menuEntry->dwFlags   = dwFlags;

   // Minimum size should be the size of this entry, but should
   // be at least 150 pels (just to look nice)
   ext.x  = max(ext.x, max(menuEntry->extent.x + 20, 150L));
   ext.y += menuEntry->extent.y - 2;

   menuItems.push_back(menuEntry);
}

//@WRITTEN 0x004d7b24 GuiPopUpMenu::setPos
void GuiPopUpMenu::setPos(const Point2I &pos)
{
   this->pos = pos;
   setUpdate();
}

// GuiPopUpMenu::onWake (slot 44).  Starsiege's own tags (Scripts/scripts.vol), not
// Tribes' fear.strings.h values for the same names (160920.., 150114..): the check circles
// IDBMP_MENU_CIRC_NORMAL 160210, _SELECTED 160212, _DISABLED 160211 and the Lucida 9 fonts
// IDFNT_LUCIDA_9_2 152031, _9_1 152030, _9_5 152034.  The image tests none of the loads.
//@WRITTEN 0x004d7b3c GuiPopUpMenu::onWake
void GuiPopUpMenu::onWake()
{
   rsCheck   = SimResource::loadByTag(manager, IDBMP_MENU_CIRC_NORMAL, true);
   rsCheckHL = SimResource::loadByTag(manager, IDBMP_MENU_CIRC_SELECTED, true);
   rsCheckDS = SimResource::loadByTag(manager, IDBMP_MENU_CIRC_DISABLED, true);

   rsFont    = SimResource::loadByTag(manager, IDFNT_LUCIDA_9_2, true);
   rsFontHL  = SimResource::loadByTag(manager, IDFNT_LUCIDA_9_1, true);
   rsFontDS  = SimResource::loadByTag(manager, IDFNT_LUCIDA_9_5, true);
}

bool GuiPopUpMenu::inHitArea(const Point2I &point)
{
   return (point.x >= pos.x         && point.y >= pos.y &&
           point.x <= pos.x + ext.x && point.y <= pos.y + ext.y);
}

void GuiPopUpMenu::onRightMouseUp(const Event &event)
{
   onMouseUp(event);
}

// GuiPopUpMenu::onMouseUp (slot 56).
// Only as the top dialog: a click on a targeted entry pops the dialog, then sends
// the entry's tag up the responder chain; a click outside pops it; a click inside on no
// targeted entry does nothing.
//@WRITTEN 0x004d7c9c GuiPopUpMenu::onMouseUp
void GuiPopUpMenu::onMouseUp(const Event &event)
{
   if (this == root->getTopDialog())
   {
      // See if the click was within the pop-up
      if (inHitArea(event.ptMouse))
      {
         // Find the control clicked and perform its action
         for (int i = 0; i < menuItems.size(); i ++)
         {
            if (menuItems[i]->fTargeted)
            {
               root->popDialogControl();
               onMessage(this, menuItems[i]->dwTag);
               return;
            }
         }
      }
      else
      {
         root->popDialogControl();
      }
   }
}

void GuiPopUpMenu::onRightMouseDragged(const Event &event)
{
   onMouseMove(event);
}

void GuiPopUpMenu::onMouseDragged(const Event &event)
{
   onMouseMove(event);
}

void GuiPopUpMenu::onMouseMove(const Event &event)
{
   if (this == root->getTopDialog())
   {
      // First deactivate all of them (to prevent borderline clashes)
      for (int i = 0; i < menuItems.size(); i ++)
      {
         menuItems[i]->fTargeted = false;
      }

      if (inHitArea(event.ptMouse))
      {
         // Find the control we are hovering over
         for (int i = 0; i < menuItems.size(); i ++)
         {
            Point2I &cpos = menuItems[i]->offset;
            Point2I &cext = menuItems[i]->extent;

            // If this is the control, send its message to the delegate
            if (event.ptMouse.x >= pos.x         && event.ptMouse.y >= cpos.y &&
                event.ptMouse.x <= pos.x + ext.x && event.ptMouse.y <= cpos.y + cext.y)
            {
               // Can't select separator bars
               if (!(menuItems[i]->dwFlags & MENU_SEPARATOR) && 
                   !(menuItems[i]->dwFlags & MENU_DISABLED))
               {
                  menuItems[i]->fTargeted = true;
               }
               break;
            }
         }
      }
   }
}

// GuiPopUpMenu::onRender (slot 30).  Starsiege's palette indices, not this tree's
// FearGuiShellPal names: fill 0xf7 (GREEN_40 here too), outline and separators 0xfb (not
// GREEN_78 0xf1), the targeted entry 0xee (not GREEN_132 0xf8); the check circle sits 7 below
// the entry's top (not 5).  The menu is first pulled back inside the control, and every entry's
// offset with it.
//@WRITTEN 0x004d7dfc GuiPopUpMenu::onRender
void GuiPopUpMenu::onRender(GFXSurface *sfc, Point2I, const Box2I &)
{
   Point2I diff(0, 0);
   Resource<GFXFont>   rsUseFont;
   Resource<GFXBitmap> rsBmp;

   // Figure out, based upon our actual extent, where to draw
   // the menu
   if ((pos.x + ext.x) >= (extent.x - 1))
   {
      diff.x = pos.x + ext.x - extent.x + 1;
   }
   if ((pos.y + ext.y + 6) >= (extent.y - 1))
   {
      diff.y = pos.y + ext.y + 6 - extent.y + 1;
   }

   pos -= diff;

   sfc->drawRect2d_f(&RectI(pos.x,
      pos.y, pos.x + ext.x, pos.y + ext.y + 6), 0xf7);                  // fill
   sfc->drawRect2d  (&RectI(pos.x,
      pos.y, pos.x + ext.x, pos.y + ext.y + 6), 0xfb);                  // outline

   for (int i = 0; i < menuItems.size(); i ++)
   {
      rsBmp     = rsCheck;
      rsUseFont = rsFont;

      menuItems[i]->offset -= diff;

      if (menuItems[i]->dwFlags & MENU_DISABLED)
      {
         rsBmp     = rsCheckDS;
         rsUseFont = rsFontDS;
      }
      else if (menuItems[i]->fTargeted)
      {
         Point2I cpos = menuItems[i]->offset;
         Point2I cext = menuItems[i]->extent;

         sfc->drawRect2d_f(&RectI(
            pos.x + 2, cpos.y + 4, pos.x + ext.x - 3, cpos.y + cext.y), 0xee);

         rsBmp     = rsCheckHL;
         rsUseFont = rsFontHL;
      }

      // Draw the item
      if (menuItems[i]->dwFlags & MENU_STRING)
      {
         if (menuItems[i]->dwFlags & MENU_CHECKED)
         {
            sfc->drawBitmap2d(rsBmp,
               &Point2I(pos.x + 6, menuItems[i]->offset.y + 7));
         }

         sfc->drawText_p(rsUseFont,
            &menuItems[i]->offset, menuItems[i]->lpszText);
      }
      else if (menuItems[i]->dwFlags & MENU_SEPARATOR)
      {
         sfc->drawLine2d(
            &Point2I(pos.x + 5,
               menuItems[i]->offset.y + 4 + menuItems[i]->extent.y / 2),
            &Point2I(pos.x + 5 + ext.x - 11,
               menuItems[i]->offset.y + 4 + menuItems[i]->extent.y / 2),
            0xfb);
      }
   }
}

//@WRITTEN 0x004d82f8 GuiPopUpMenu::MenuEntry::MenuEntry
GuiPopUpMenu::MenuEntry::MenuEntry()
{
   dwFlags   = 0;
   fTargeted = false;
   lpszText  = NULL;
}

//@WRITTEN 0x004d8308 GuiPopUpMenu::MenuEntry::~MenuEntry
GuiPopUpMenu::MenuEntry::~MenuEntry()
{
   if (lpszText)
   {
      delete [] (char*)lpszText;
      lpszText = NULL;
   }
}

// The original class registers as SGpm (static initialiser); FGpm was Tribes'.  No .gui
// in shell.vol carries either tag: the menu is built at run time.
};
