#include "ssInputBindList.h"

#include "ssGuiActiveList.h"
#include <dinput.h>

namespace SimGui
{
// GuiActiveList::GuiActiveList: Control's, the two vectors (block 5), vertical.
//@WRITTEN 0x004f9094 GuiActiveList::GuiActiveList
GuiActiveList::GuiActiveList()
   : childStart(5), childEnd(5)
{
   orientation = 1;
}

// GuiActiveList::addObject: Control's, then the child placed.
//@WRITTEN 0x004f90d8 GuiActiveList::addObject
SimObject *GuiActiveList::addObject(SimObject *obj)
{
   SimObject *ret = Parent::addObject(obj);
   placeChild((Control *)obj);
   return ret;
}

// put a child after the last one (at 0 for the first), along the list's axis; record
// its two edges, grow the list to its trailing edge and resize (slot 32).
//@WRITTEN 0x004f90fc GuiActiveList::placeChild
void GuiActiveList::placeChild(Control *ctrl)
{
   Int32 start = childEnd.size() ? childEnd.last() + 1 : 0;
   Int32 end;
   if (orientation == 1)
   {
      ctrl->position.y = start;
      end = ctrl->extent.y + start;
   }
   else
   {
      ctrl->position.x = start;
      end = ctrl->extent.x + start;
   }
   childStart.push_back(start);
   childEnd.push_back(end);
   if (orientation == 1)
      extent.y = end;
   else
      extent.x = end;
   resize(position, extent);
}

// both edge lists emptied and every child placed again in order.
//@WRITTEN 0x004f91c8 GuiActiveList::relayout
void GuiActiveList::relayout()
{
   childStart.clear();
   childEnd.clear();
   for (iterator i = begin(); i < end(); i++)
      placeChild((Control *)*i);
}

// GuiActiveList::onKeyDown.  Tab, and the arrows across the list's axis,
// hand the focus out of the list: back (Shift-Tab, and Up/Left across it) through the first child
// that takes it and Canvas::tabPrev, on (Tab, Right/Down across it) through the last that takes it
// and Canvas::tabNext.  Other keys go to Responder's first.  Then the arrows along the axis move
// from the focused child to the next visible one that takes the focus, firing its onAction and
// scrolling it into view; past either end the search stops there and the focus goes back to the
// control that had it (the onAction then is the last candidate's, as in the original).
//@WRITTEN 0x004f9204 GuiActiveList::onKeyDown
void GuiActiveList::onKeyDown(const Event &event)
{
   bool tabOut  = false;
   bool tabOver = false;
   iterator i;
   switch (event.diKeyCode)
   {
      case DIK_DOWN:                                                        // DIK_DOWN
         tabOver = orientation == 0;
         break;
      case DIK_UP:                                                        // DIK_UP
         tabOut = orientation == 0;
         break;
      case DIK_LEFT:                                                        // DIK_LEFT
         tabOut = orientation == 1;
         break;
      case DIK_RIGHT:                                                        // DIK_RIGHT
         tabOver = orientation == 1;
         break;
      case DIK_TAB:                                                        // DIK_TAB
         tabOut  = (event.modifier & 3) != 0;
         tabOver = !tabOut;
         break;
      default:
         Parent::onKeyDown(event);
   }

   if (tabOut)
   {
      for (i = begin(); i < end(); i++)
      {
         Control *child = (Control *)*i;
         root->makeFirstResponder(child);
         if (root->getFirstResponder() == (Responder *)child)
            break;
      }
      root->tabPrev();
      return;
   }
   if (tabOver)
   {
      for (i = end() - 1; i >= begin(); i--)
      {
         Control *child = (Control *)*i;
         root->makeFirstResponder(child);
         if (root->getFirstResponder() == (Responder *)child)
            break;
      }
      root->tabNext();
      return;
   }

   for (i = begin(); i < end(); i++)
      if ((Responder *)(Control *)*i == root->getFirstResponder())
         break;
   Control *original = (Control *)root->getFirstResponder();
   bool     wrapped = false;
   Control *ctrl;
   for (;;)
   {
      switch (event.diKeyCode)
      {
         case DIK_RIGHT:                                                     // DIK_RIGHT
         case DIK_DOWN:                                                     // DIK_DOWN
            i++;
            break;
         case DIK_UP:                                                     // DIK_UP
         case DIK_LEFT:                                                     // DIK_LEFT
            i--;
            break;
         default:
            return;
      }
      if (i < begin())
      {
         wrapped = true;
         i = begin();
      }
      if (i >= end())
      {
         i = end() - 1;
         wrapped = true;
      }
      ctrl = dynamic_cast<Control *>(*i);
      if (ctrl && ctrl->isVisible())
      {
         root->makeFirstResponder(ctrl);
         if (root->getFirstResponder() == (Responder *)ctrl)
         {
            ActiveCtrl *active = dynamic_cast<ActiveCtrl *>(ctrl);
            if (active)
               active->onAction();
            scrollToChild(ctrl);
            return;
         }
      }
      if (wrapped)
      {
         root->makeFirstResponder(original);
         if (root->getFirstResponder() != (Responder *)original)
            return;
         ActiveCtrl *active = dynamic_cast<ActiveCtrl *>(ctrl);
         if (active)
            active->onAction();
         scrollToChild(original);
         return;
      }
   }
}

// with children, shift the list along its axis so that the child lies inside the
// parent's extent (leading edge first, then trailing), and resize (slot 32).  A child that is not
// in the list indexes one past the last edge, as in the original.
//@WRITTEN 0x004f9548 GuiActiveList::scrollToChild
void GuiActiveList::scrollToChild(SimObject *child)
{
   if (!size())
      return;
   int idx = 0;
   for (iterator i = begin(); i < end(); i++, idx++)
      if (child == *i)
         break;
   RectI bounds(0, 0, parent->extent.x - 1, parent->extent.y - 1);
   if (orientation == 1)
   {
      Int32 lo = childStart[idx] + position.y;
      Int32 hi = childEnd[idx] + position.y;
      if (lo < bounds.upperL.y)
         position.y += bounds.upperL.y - lo;
      if (hi > bounds.lowerR.y)
         position.y += bounds.lowerR.y - hi;
   }
   else
   {
      Int32 lo = childStart[idx] + position.x;
      Int32 hi = childEnd[idx] + position.x;
      if (lo < bounds.upperL.x)
         position.x += bounds.upperL.x - lo;
      if (hi > bounds.lowerR.x)
         position.x += bounds.lowerR.x - hi;
   }
   resize(position, extent);
}

// GuiActiveList::write: twelve zeros, m_enumerateList, the orientation,
// then Control's.
//@WRITTEN 0x004f9640 GuiActiveList::write
Persistent::Base::Error GuiActiveList::write(StreamIO &sio, int version, int user)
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
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(zero);
   sio.write(m_enumerateList);
   sio.write(orientation);
   return Parent::write(sio, version, user);
}

// GuiActiveList::read: twelve values into one discarded local, the field at
// The orientation through a temporary, then Control's.
//@WRITTEN 0x004f977c GuiActiveList::read
Persistent::Base::Error GuiActiveList::read(StreamIO &sio, int version, int user)
{
   Int32 value;
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&value);
   sio.read(&m_enumerateList);
   sio.read(&value);
   orientation = value;
   return Parent::read(sio, version, user);
}

// GuiActiveList::inspectWrite: Control's, then "vertical" and the m_enumerateList
// field under tag 0x10c8fd.
//@WRITTEN 0x004f9888 GuiActiveList::inspectWrite
void GuiActiveList::inspectWrite(Inspect *insp)
{
   Parent::inspectWrite(insp);
   insp->write(IDITG_ENUMERATE_LIST, (Bool)(orientation == 1));
   insp->write(IDITG_ENUMERATE_LIST, m_enumerateList);
}

// GuiActiveList::inspectRead: Control's, then "vertical" and the m_enumerateList
// field, both under tag 0x10c8fd (the original value; the tree's editor.strings.h names 1100029
// IDITG_ENUMERATE_LIST), and the children placed again.
//@WRITTEN 0x004f98f0 GuiActiveList::inspectRead
void GuiActiveList::inspectRead(Inspect *insp)
{
   Parent::inspectRead(insp);
   Bool vertical;
   insp->read(IDITG_ENUMERATE_LIST, vertical);
   insp->read(IDITG_ENUMERATE_LIST, m_enumerateList);
   orientation = vertical ? 1 : 0;
   relayout();
}
}
