#include "ssInputBindList.h"
#include <dinput.h>

namespace SimGui
{
// GuiCellList::GuiCellList: SimpleText's, active, no selection, along y, 200 x 200,
// cells 40 x 40, none.
//@WRITTEN 0x004e9288 GuiCellList::GuiCellList
GuiCellList::GuiCellList()
{
   active   = true;
   selected = -1;
   mode     = 0;
   extent.set(200, 200);
   cellSize.set(40, 40);
   numCells = 0;
}

// GuiCellList::setSelected: any index from -1 below the count.
//@WRITTEN 0x004e92ec GuiCellList::setSelected
void GuiCellList::setSelected(Int32 idx)
{
   if (idx >= -1 && idx < numCells)
   {
      setUpdate();
      selected = idx;
   }
}

// GuiCellList::onMouseDown: ActiveCtrl's, then the cell under the mouse
// selected.
//@WRITTEN 0x004e9310 GuiCellList::onMouseDown
void GuiCellList::onMouseDown(const Event &event)
{
   Parent::onMouseDown(event);
   Point2I pt = globalToLocalCoord(event.ptMouse);
   Int32 idx = cellAt(pt);
   if (idx > -1)
      setSelected(idx);
}

// GuiCellList::onKeyRepeat: a repeat while this has the focus is a key.
//@WRITTEN 0x004e9350 GuiCellList::onKeyRepeat
void GuiCellList::onKeyRepeat(const Event &event)
{
   if (root->getFirstResponder() == (Responder *)this)
      onKeyDown(event);
}

// GuiCellList::onKeyDown: with cells, Left/Right move the selection along
// a row and Up/Down along a column; anything else is ActiveCtrl's.  Each switch lists the
// second-tested key first: the original body tests 0xcb (0xc8) first and falls through into the
// 0xcd (0xd0) arm on a not-equal branch to default, which is the layout bcc32 gives these case orders (OP
// 2026-10-07: the source-ordered cases put the arms the other way round, P09187 differs const).
//@WRITTEN 0x004e9370 GuiCellList::onKeyDown
void GuiCellList::onKeyDown(const Event &event)
{
   if (numCells)
   {
      if (mode == 1)
      {
         switch (event.diKeyCode)
         {
            case DIK_RIGHT:
               moveSelection(CellMoveRight);
               return;
            case DIK_LEFT:
               moveSelection(CellMoveLeft);
               return;
         }
      }
      if (mode == 0)
      {
         switch (event.diKeyCode)
         {
            case DIK_DOWN:
               moveSelection(CellMoveDown);
               return;
            case DIK_UP:
               moveSelection(CellMoveUp);
               return;
         }
      }
   }
   Parent::onKeyDown(event);
}

// step the selection (0 left, 1 right, 2 up, 3 down) within the cells, select it
// (slot 68), and when the selected cell has left the parent's extent on that axis shift the list
// back over it and resize (slot 32).  The parent's bottom edge is its height, not height - 1.
//@WRITTEN 0x004e93d8 GuiCellList::moveSelection
void GuiCellList::moveSelection(Int32 dir)
{
   setUpdate();
   if (!numCells)
      return;
   switch (dir)
   {
      case CellMoveLeft:
      case CellMoveUp:
         selected--;
         if (selected < 0)
            selected = 0;
         break;
      case CellMoveRight:
      case CellMoveDown:
         selected++;
         if (numCells <= selected)
            selected = numCells - 1;
         break;
   }
   setSelected(selected);
   RectI bounds(0, 0, parent->extent.x - 1, parent->extent.y);
   RectI cell;
   cell.upperL.set(cellSize.x * selected + position.x,
                   cellSize.y * selected + position.y);
   cell.lowerR.x = cellSize.x;
   cell.lowerR.y = cellSize.y;
   cell.lowerR.x += cell.upperL.x;
   cell.lowerR.y += cell.upperL.y;
   switch (dir)
   {
      case CellMoveUp:
      case CellMoveDown:
         if (cell.upperL.y >= bounds.upperL.y && cell.lowerR.y <= bounds.lowerR.y)
            return;
         break;
      case CellMoveLeft:
      case CellMoveRight:
         if (cell.upperL.x >= bounds.upperL.x && cell.lowerR.x <= bounds.lowerR.y)   // the bottom edge, as in the original
            return;
         break;
   }
   switch (dir)
   {
      case CellMoveUp:
         if (cell.upperL.y < bounds.upperL.y)
            position.y += bounds.upperL.y - cell.upperL.y;
         break;
      case CellMoveDown:
         if (cell.lowerR.y > bounds.lowerR.y)
            position.y += bounds.lowerR.y - cell.lowerR.y;
         break;
      case CellMoveLeft:
         if (cell.upperL.x < bounds.upperL.x)
            position.x += bounds.upperL.x - cell.upperL.x;
         break;
      case CellMoveRight:
         if (cell.lowerR.x > bounds.lowerR.x)
            position.x += bounds.lowerR.x - cell.lowerR.x;
         break;
   }
   resize(position, extent);
}

// with cells, when the selected cell is outside the parent's extent along the list's
// axis, shift the list so it is inside (leading edge, then trailing) and resize (slot 32).  The
// vehicle lab's slot-icon builder calls it.
//@WRITTEN 0x004e9588 GuiCellList::scrollSelectedIntoView
void GuiCellList::scrollSelectedIntoView()
{
   setUpdate();
   if (!numCells)
      return;
   RectI bounds(0, 0, parent->extent.x - 1, parent->extent.y);
   RectI cell;
   cell.upperL.set(cellSize.x * selected + position.x,
                   cellSize.y * selected + position.y);
   cell.lowerR.x = cellSize.x;
   cell.lowerR.y = cellSize.y;
   cell.lowerR.x += cell.upperL.x;
   cell.lowerR.y += cell.upperL.y;
   if (mode == 0)
   {
      if (cell.upperL.y >= bounds.upperL.y && cell.lowerR.y <= bounds.lowerR.y)
         return;
   }
   else
   {
      if (cell.upperL.x >= bounds.upperL.x && cell.lowerR.x <= bounds.lowerR.x)
         return;
   }
   if (mode == 0)
   {
      if (cell.upperL.y < bounds.upperL.y)
         position.y += bounds.upperL.y - cell.upperL.y;
      if (cell.lowerR.y > bounds.lowerR.y)
         position.y += bounds.lowerR.y - cell.lowerR.y;
   }
   else
   {
      if (cell.upperL.x < bounds.upperL.x)
         position.x += bounds.upperL.x - cell.upperL.x;
      if (cell.lowerR.x > bounds.lowerR.x)
         position.x += bounds.lowerR.x - cell.lowerR.x;
   }
   resize(position, extent);
}

// the cell under a local point along the list's axis, or -1.
//@WRITTEN 0x004e96d0 GuiCellList::cellAt
Int32 GuiCellList::cellAt(const Point2I &pt)
{
   Int32 idx;
   if (mode == 1)
      idx = pt.x / cellSize.x;
   else
      idx = pt.y / cellSize.y;
   if (idx < 0 || idx >= numCells)
      return -1;
   return idx;
}

// GuiCellList::onRender: the cells the update rectangle crosses, each
// through drawCell (slot 69).  SimpleText's render and the children are not drawn.
//@WRITTEN 0x004e9708 GuiCellList::onRender
void GuiCellList::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   if (!numCells)
      return;
   Int32 first, last;
   if (mode == 1)
   {
      first = (updateRect.fMin.x - offset.x) / cellSize.x;
      last  = (updateRect.fMax.x - offset.x) / cellSize.x + 1;
   }
   else
   {
      first = (updateRect.fMin.y - offset.y) / cellSize.y;
      last  = (updateRect.fMax.y - offset.y) / cellSize.y + 1;
   }
   if (first < 0)
      first = 0;
   if (numCells <= last)
      last = numCells - 1;
   if (first > last)
      return;
   for (Int32 i = first; i <= last; i++)
   {
      Point2I pos = offset;
      if (mode == 1)
         pos.x += cellSize.x * i;
      else
         pos.y += cellSize.y * i;
      drawCell(sfc, i, pos);
   }
}

// GuiCellList::drawCell: the cell filled, 0xfe when selected, else 0xfd.
//@WRITTEN 0x004e97f4 GuiCellList::drawCell
void GuiCellList::drawCell(GFXSurface *sfc, Int32 idx, Point2I pos)
{
   RectI r(pos.x, pos.y, pos.x + cellSize.x, pos.y + cellSize.y);
   if (idx == selected)
      sfc->drawRect2d_f(&r, 0xfe);
   else
      sfc->drawRect2d_f(&r, 0xfd);
}

// GuiCellList::write: the mode, then SimpleText's.
//@WRITTEN 0x004e986c GuiCellList::write
Persistent::Base::Error GuiCellList::write(StreamIO &sio, int version, int user)
{
   sio.write(mode);
   return Parent::write(sio, version, user);
}

// GuiCellList::read: the mode through a temporary, then SimpleText's read.
//@WRITTEN 0x004e98b0 GuiCellList::read
Persistent::Base::Error GuiCellList::read(StreamIO &sio, int version, int user)
{
   Int32 value;
   sio.read(&value);
   mode = value;
   return Parent::read(sio, version, user);
}

// GuiCellList::inspectWrite: SimpleText's, then the mode and the count,
// both under tag 0x10c8fd.
//@WRITTEN 0x004e98f4 GuiCellList::inspectWrite
void GuiCellList::inspectWrite(Inspect *insp)
{
   Parent::inspectWrite(insp);
   insp->write(IDITG_ENUMERATE_LIST, mode);
   insp->write(IDITG_ENUMERATE_LIST, numCells);
}

// GuiCellList::inspectRead: SimpleText's, the mode and the count under tag
// 0x10c8fd, then the count applied.
//@WRITTEN 0x004e995c GuiCellList::inspectRead
void GuiCellList::inspectRead(Inspect *insp)
{
   Parent::inspectRead(insp);
   insp->read(IDITG_ENUMERATE_LIST, mode);
   insp->read(IDITG_ENUMERATE_LIST, numCells);
   setCellCount(numCells);
}
}
