#include "r_clip.h"
#include <dinput.h>             // DIK_*
#include "ssInputBindList.h"   // SimGui::GuiActionList

namespace SimGui
{
// SimGui::GuiFancyList::GuiFancyList.  SimpleText's constructor, the two vtables, the bitmap
// handles cleared, then the stores in the image's order.  Appended at the END of the file so the `#line 681` pin keeps every earlier value.
//@WRITTEN 0x004f9968 GuiFancyList::GuiFancyList
GuiFancyList::GuiFancyList()
{
   m_numColumns   = 6;
   m_rowHeight    = 0x14;
   m_headerHeight = 0x13;
   m_fixed.set( 2, 1 );
   m_scroll.set( 0, 0 );
   fontNameTag = IDFNT_FONTIS_10_4;
   m_columns = 0;
   active = true;
   m_rows = 10;
   m_selected = -1;
   m_scroll.set( 0, 0 );
   onSelectedCursorTag = IDCUR_HAND;
   extent.set( 200, 200 );
   m_clickedColumn = -1;
   m_sortColumn = 0;
   m_sortInc = true;
   textVPosDelta = -3;
   m_fillColor = 0xf0;
   m_borderColor = 0xee;
   m_lineColor = 0xef;
   m_sortBitmapTag = IDBMP_SORT_ARROW;
   m_dragBitmapTag = IDBMP_COLUMN_REPOS;
   m_dragMode = DragNone;
   m_dragColumn = 0;
   m_dragStart.set( 0, 0 );
   m_prefPrefix = 0;
}

// SimpleText's onAdd; the column records (0x68 bytes: 60, 30, 120, 0, empty name, own index), then the sort and drag bitmaps.
//@WRITTEN 0x004f9ab4 GuiFancyList::onAdd
bool GuiFancyList::onAdd()
{
   if( !SimpleText::onAdd() )
      return false;
   m_columns = new Column[ m_numColumns ];
   for( Int32 i = 0; i < m_numColumns; i++ )
   {
      m_columns[ i ].width    = 0x3c;
      m_columns[ i ].minWidth = 0x1e;
      m_columns[ i ].maxWidth = 0x78;
      m_columns[ i ].unusedWord    = 0;
      m_columns[ i ].name[ 0 ] = 0;
      m_columns[ i ].index    = i;
   }
   m_sortBitmap = SimResource::loadByTag( manager, m_sortBitmapTag, true );
   m_sortBitmap->attribute |= BMA_TRANSPARENT;
   m_dragBitmap = SimResource::loadByTag( manager, m_dragBitmapTag, true );
   m_dragBitmap->attribute |= BMA_TRANSPARENT;
   return true;
}

// saveColumnPrefs, the column array, then Control::onRemove.
//@WRITTEN 0x004f9ba4 GuiFancyList::onRemove
void GuiFancyList::onRemove()
{
   saveColumnPrefs();
   delete [] m_columns;
   Control::onRemove();
}

// With a preference prefix and columns: per column "%s%d = %d;" (prefix, its id,
// width) and "%sPos%d = %d;" (prefix, its id, its position), then "%sSort = %d;" and
// "%sSortInc = %s;" ("true"/"false").  onRemove calls it.  The column ARRAY is not tested.
//@WRITTEN 0x004f9bc4 GuiFancyList::saveColumnPrefs
void GuiFancyList::saveColumnPrefs()
{
   if (!m_prefPrefix || !m_numColumns)
      return;
   for (Int32 i = 0; i < m_numColumns; i++)
   {
      Console->evaluatef("%s%d = %d;", m_prefPrefix, m_columns[i].index, m_columns[i].width);
      Console->evaluatef("%sPos%d = %d;", m_prefPrefix, m_columns[i].index, i);
   }
   Console->evaluatef("%sSort = %d;", m_prefPrefix, m_sortColumn);
   Console->evaluatef("%sSortInc = %s;", m_prefPrefix, m_sortInc ? "true" : "false");
}

// Rebuild the column order from "<prefix>Pos<id>": every saved position must be in
// range and claimed once, and every slot filled, else the order is left as it was.  The records
// are copied whole (0x1a dwords) through a scratch Vector (grow 5).
//@WRITTEN 0x004f9ca8 GuiFancyList::loadColumnOrder
void GuiFancyList::loadColumnOrder()
{
   if (!m_prefPrefix || !m_numColumns)
      return;
   Vector<Column> cols(5);
   cols.setSize(m_numColumns);
   Int32 i;
   for (i = 0; i < m_numColumns; i++)
      cols[i].index = -1;
   for (i = 0; i < m_numColumns; i++)
   {
      char buf[256];
      sprintf(buf, "%sPos%d", m_prefPrefix, i);
      Int32 pos = Console->getIntVariable(buf, -1);
      if (pos < 0 || pos >= m_numColumns)
         return;
      if (cols[pos].index != -1)
         return;
      cols[pos] = *findColumn(i);
   }
   for (i = 0; i < m_numColumns; i++)
      if (cols[i].index == -1)
         return;
   for (i = 0; i < m_numColumns; i++)
      m_columns[i] = cols[i];
}

// The column record whose id is `index`, or NULL.
//@WRITTEN 0x004f9e30 GuiFancyList::findColumn
GuiFancyList::Column *GuiFancyList::findColumn(Int32 index)
{
   for (Int32 i = 0; i < m_numColumns; i++)
      if (index == m_columns[i].index)
         return &m_columns[i];
   return NULL;
}

// a new row count.  Shrinking pulls the vertical scroll back by the rows removed
// (to 0 when no scrolling row is left) and never leaves it positive; then the selection is
// scrolled into view and the control repainted.
//@WRITTEN 0x004f9e68 GuiFancyList::setRowCount
void GuiFancyList::setRowCount(Int32 rows)
{
   if (rows < m_rows)
   {
      if (rows > m_fixed.y)
         m_scroll.y += (m_rows - rows) * m_rowHeight;
      else
         m_scroll.y = 0;
      if (m_scroll.y > 0)
         m_scroll.y = 0;
   }
   m_rows = rows;
   scrollSelectionIntoView();
   setUpdate();
}

// Select `row`; anything outside [-1, rows) clears the selection without a
// repaint.
//@WRITTEN 0x004f9ec0 GuiFancyList::setSelected
void GuiFancyList::setSelected(Int32 row)
{
   if (row < -1 || row >= m_rows)
      m_selected = -1;
   else
   {
      m_selected = row;
      setUpdate();
   }
}

// a column's width, clamped to its range, then a repaint.
//@WRITTEN 0x004f9ee4 GuiFancyList::setColumnWidth
void GuiFancyList::setColumnWidth(Int32 col, Int32 width)
{
   if (col < 0 || col >= m_numColumns)
      return;
   if (width < m_columns[col].minWidth)
      width = m_columns[col].minWidth;
   if (width > m_columns[col].maxWidth)
      width = m_columns[col].maxWidth;
   m_columns[col].width = width;
   setUpdate();
}

// a column's range; the current width is clamped into it (no repaint).
//@WRITTEN 0x004f9f44 GuiFancyList::setColumnRange
void GuiFancyList::setColumnRange(Int32 col, Int32 minWidth, Int32 maxWidth)
{
   if (col < 0 || col >= m_numColumns)
      return;
   m_columns[col].minWidth = minWidth;
   m_columns[col].maxWidth = maxWidth;
   if (minWidth > m_columns[col].width)
      m_columns[col].width = minWidth;
   if (m_columns[col].width > maxWidth)
      m_columns[col].width = maxWidth;
}

// When the scrolling columns are narrower than their area, share the slack equally
// among them (raising a maximum a column now exceeds); the last one takes whatever is left, its
// range widened to fit.
//@WRITTEN 0x004f9fa8 GuiFancyList::fitScrollColumns
void GuiFancyList::fitScrollColumns()
{
   if (m_fixed.x >= m_numColumns)
      return;
   RectI r;
   if (!getScrollColumnRect(&r))
      return;
   Int32 total = 0;
   Int32 i;
   for (i = m_fixed.x; i < m_numColumns; i++)
      total += m_columns[i].width;
   Int32 avail = r.lowerR.x - r.upperL.x;
   if (avail <= total)
      return;
   Int32 extra = (avail - total) / (m_numColumns - m_fixed.x);
   total = 0;
   for (i = m_fixed.x; i < m_numColumns - 1; i++)
   {
      m_columns[i].width += extra;
      if (m_columns[i].maxWidth < m_columns[i].width)
         m_columns[i].maxWidth = m_columns[i].width;
      total += m_columns[i].width;
   }
   m_columns[i].width = r.lowerR.x - r.upperL.x - total;
   if (m_columns[i].maxWidth < m_columns[i].width)
      m_columns[i].maxWidth = m_columns[i].width;
   if (m_columns[i].minWidth > m_columns[i].width)
      m_columns[i].minWidth = m_columns[i].width;
}

// a click on header `col`: remember it, sort on its id (the same id again
// flips the direction), resort (slot 68) and repaint.
//@WRITTEN 0x004fa10c GuiFancyList::setSortColumn
void GuiFancyList::setSortColumn(Int32 col)
{
   m_clickedColumn = col;
   Int32 id = m_columns[col].index;
   if (id == m_sortColumn)
      m_sortInc = !m_sortInc;
   m_sortColumn = id;
   sortEntries();
   setUpdate();
}

// a row click: nothing in the base.
//@WRITTEN 0x004fa15c GuiFancyList::onCellClicked
void GuiFancyList::onCellClicked(Int32, Int32)
{
}

// Pass a key to onKeyDown only while this list is the canvas's
// first responder.
//@WRITTEN 0x004fa160 GuiFancyList::onKeyRepeat
void GuiFancyList::onKeyRepeat(const Event &event)
{
   if (root->getFirstResponder() == (Responder *)this)
      onKeyDown(event);
}

// The scrolling cells: the scrolling-column rect from the first
// scrolling row down to the bottom of the control. 
//@WRITTEN 0x004fa180 GuiFancyList::getScrollCellRect
bool GuiFancyList::getScrollCellRect(RectI *r)
{
   bool ok = true;
   if (!getScrollColumnRect(r))
      ok = false;
   r->upperL.y = m_rowHeight * m_fixed.y + m_headerHeight;
   r->lowerR.y = extent.y;
   return ok;
}

// The scrolling columns' area: x from the right edge of the fixed columns to the
// control's width, y over the whole control.  False when there is no scrolling column or the area
// is empty.
//@WRITTEN 0x004fa1c0 GuiFancyList::getScrollColumnRect
bool GuiFancyList::getScrollColumnRect(RectI *r)
{
   r->upperL.x = 0;
   r->upperL.y = 0;
   r->lowerR.x = extent.x;
   r->lowerR.y = extent.y;
   if (m_fixed.x >= m_numColumns)
      return false;
   for (Int32 i = 0; i < m_fixed.x; i++)
      r->upperL.x += m_columns[i].width;
   if (r->upperL.x >= r->lowerR.x)
      return false;
   return true;
}

// The scrolling rows: the full width, from the first scrolling row to the last row's
// bottom, cut at the control's bottom.  False when every row is fixed or the span is empty.
//@WRITTEN 0x004fa224 GuiFancyList::getScrollRowRect
bool GuiFancyList::getScrollRowRect(RectI *r)
{
   if (m_fixed.y >= m_rows)
      return false;
   r->upperL.x = 0;
   r->upperL.y = m_rowHeight * m_fixed.y + m_headerHeight;
   r->lowerR.x = extent.x;
   r->lowerR.y = m_rowHeight * m_rows + m_headerHeight;
   if (r->lowerR.y > extent.y)
      r->lowerR.y = extent.y;
   if (r->upperL.y >= r->lowerR.y)
      return false;
   return true;
}

// Right / Left page the scrolling columns so the next column past the view's
// right edge ends at it, or the column before the view's left edge starts at it; Down / Up move
// the selection (clamped; none when there are no rows) through slot 69 and scroll it into view;
// any other key goes to the base.
//@WRITTEN 0x004fa298 GuiFancyList::onKeyDown
void GuiFancyList::onKeyDown(const Event &event)
{
   RectI r;
   Int32 i;
   switch (event.diKeyCode)
   {
      case DIK_RIGHT:
      {
         if (getScrollColumnRect(&r))
         {
            Int32 x = m_scroll.x + r.upperL.x;
            for (i = m_fixed.x; i < m_numColumns; i++)
            {
               Int32 w = m_columns[i].width;
               x += w;
               if (x > r.lowerR.x)
                  break;
            }
            if (i >= m_numColumns)
               i = m_numColumns - 1;
            Int32 w = 0;
            for (Int32 j = m_fixed.x; j <= i; j++)
               w += m_columns[j].width;
            m_scroll.x = r.lowerR.x - r.upperL.x - w;
         }
         setUpdate();
         break;
      }
      case DIK_LEFT:
      {
         if (getScrollColumnRect(&r))
         {
            Int32 x = m_scroll.x + r.upperL.x;
            Int32 last = m_fixed.x;
            for (i = m_fixed.x; i < m_numColumns; i++)
            {
               if (x >= r.upperL.x)
                  break;
               last++;
               x += m_columns[i].width;
            }
            last--;
            if (last < m_fixed.x)
               last = m_fixed.x;
            Int32 w = 0;
            for (i = m_fixed.x; i < last; i++)
               w += m_columns[i].width;
            m_scroll.x = -w;
         }
         setUpdate();
         break;
      }
      case DIK_DOWN:
         m_selected++;
         if (m_selected >= m_rows)
            m_selected = m_rows - 1;
         setSelected(m_selected);
         scrollSelectionIntoView();
         break;
      case DIK_UP:
         m_selected--;
         if (m_selected < 0)
            m_selected = 0;
         if (m_rows == 0)
            m_selected = -1;
         setSelected(m_selected);
         scrollSelectionIntoView();
         break;
      default:
         Parent::onKeyDown(event);
   }
}

// The base's press, a repaint, then (when active) below the header: a
// fixed row, or a scrolling row under the scrolled row rect, is selected (slot 69) and reported
// with its column (slot 71); in the header: near a divider starts a resize (mode 1: a fixed
// column gets its drag limits, a scrolling one remembers the press and its width), elsewhere a
// possible column move (mode 3, the drop marker placed).
//@WRITTEN 0x004fa470 GuiFancyList::onMouseDown
void GuiFancyList::onMouseDown(const Event &event)
{
   Parent::onMouseDown(event);
   setUpdate();
   if (!active)
      return;
   Point2I pt = globalToLocalCoord(event.ptMouse);
   Int32 col;
   bool  nearDivider, leftHalf;
   if (pt.y > m_headerHeight)
   {
      if (columnAtPoint(false, &col, pt, &nearDivider, &leftHalf) == false)
         return;
      Int32 row = (pt.y - m_headerHeight) / m_rowHeight;
      if (row < m_fixed.y)
      {
         setSelected(row);
         onCellClicked(row, col);
         return;
      }
      RectI r;
      if (!getScrollRowRect(&r))
         return;
      row = (pt.y - r.upperL.y - m_scroll.y) / m_rowHeight + m_fixed.y;
      if (row < m_rows)
      {
         setSelected(row);
         onCellClicked(row, col);
      }
      return;
   }
   if (!columnAtPoint(true, &col, pt, &nearDivider, &leftHalf))
      return;
   if (nearDivider)
   {
      m_dragMode = DragResize;
      m_dragColumn = col;
      if (leftHalf)
         m_dragColumn--;
      if ((m_dragFixed = m_dragColumn < m_fixed.x) != false)
      {
         computeDragLimits();
         return;
      }
      m_dragStart = event.ptMouse;
      m_dragOffset = m_columns[m_dragColumn].width;
      return;
   }
   m_dragMode = DragHeaderPress;
   m_dragColumn = col;
   m_dragStart = event.ptMouse;
   updateDropMarker(pt);
}

// After the base: mode 1 drags a fixed or a scrolling
// column edge.  Otherwise a column move becomes mode 2 once the press has moved more
// than 4 px across a movable (scrolling, not the only one) column, else mode 3.  In mode 2 the
// view auto-scrolls when the cursor leaves the scrolling area on either side (the cursor held at
// the edge, the parent GuiFancyScrollList re-laid out when the scroll is clamped), and the drop
// marker follows.
//@WRITTEN 0x004fa680 GuiFancyList::onMouseDragged
void GuiFancyList::onMouseDragged(const Event &event)
{
   Parent::onMouseDragged(event);
   if (m_dragMode == DragNone)
      return;
   if (m_dragMode == DragResize)
   {
      if (m_dragFixed)
         dragFixedColumn(event);
      else
         dragScrollColumn(event);
      return;
   }
   if (m_fixed.x > m_dragColumn || m_numColumns - m_fixed.x <= 1)
      m_dragMode = DragHeaderPress;
   else
      m_dragMode = abs(event.ptMouse.x - m_dragStart.x) > 4 ? DragMove : DragHeaderPress;
   if (m_dragMode != DragMove)
      return;
   RectI r;
   if (!getScrollColumnRect(&r))
      return;
   r.upperL = localToGlobalCoord(r.upperL);
   r.lowerR = localToGlobalCoord(r.lowerR);
   Point2I cursor = event.ptMouse;
   if (event.ptMouse.x < r.upperL.x)
   {
      cursor.set(r.upperL.x, event.ptMouse.y);
      m_scroll.x += r.upperL.x - event.ptMouse.x;
      if (m_scroll.x > 0)
      {
         m_scroll.x = 0;
         GuiFancyScrollList *sl = dynamic_cast<GuiFancyScrollList *>(parent);
         if (sl)
            sl->layoutChildren();
      }
      root->setCursorPos(cursor);
      setUpdate();
   }
   if (event.ptMouse.x > r.lowerR.x)
   {
      cursor.set(r.lowerR.x, event.ptMouse.y);
      m_scroll.x += r.lowerR.x - event.ptMouse.x;
      if (getScrollExtent().x + m_scroll.x < r.lowerR.x - r.upperL.x)
      {
         m_scroll.x = r.lowerR.x - r.upperL.x - getScrollExtent().x;
         GuiFancyScrollList *sl = dynamic_cast<GuiFancyScrollList *>(parent);
         if (sl)
            sl->layoutChildren();
      }
      root->setCursorPos(cursor);
      setUpdate();
   }
   cursor = globalToLocalCoord(cursor);
   updateDropMarker(cursor);
}

// The drop slot for a column move: the scrolling column under `pt` (the one after it
// when `pt` is right of its middle; m_numColumns past the last), and the marker at that edge on
// the header line, kept inside the scrolling area.
//@WRITTEN 0x004fa908 GuiFancyList::updateDropMarker
void GuiFancyList::updateDropMarker(Point2I pt)
{
   RectI r;
   getScrollColumnRect(&r);
   Int32 x = r.upperL.x + m_scroll.x;
   m_dropColumn = m_numColumns;
   for (Int32 i = m_fixed.x; i < m_numColumns; i++)
   {
      Int32 right = m_columns[i].width + x;
      if (right > pt.x)
      {
         m_dropColumn = i;
         if (x + (right - x) / 2 < pt.x)
         {
            m_dropColumn++;
            x = right;
         }
         break;
      }
      x = right;
   }
   m_dragMarker.set(x, m_headerHeight);
   if (r.upperL.x > m_dragMarker.x)
      m_dragMarker.x = r.upperL.x;
   if (r.lowerR.x < m_dragMarker.x)
      m_dragMarker.x = r.lowerR.x;
}

// After the base, when active: mode 3 released over the header on the
// column it was pressed on sorts by that column (slot 70); mode 2 moves the dragged column record
// to the drop slot (the records between shifted by memmove, one byte short of the span, as
// original).  The drag mode is cleared in every case.
//@WRITTEN 0x004fa9c4 GuiFancyList::onMouseUp
void GuiFancyList::onMouseUp(const Event &event)
{
   Parent::onMouseUp(event);
   if (active)
   {
      Point2I pt = globalToLocalCoord(event.ptMouse);
      Int32 col;
      bool  nearDivider, leftHalf;
      Column moved;
      switch (m_dragMode)
      {
         case DragHeaderPress:
            if (pt.y <= m_headerHeight)
            {
               if (columnAtPoint(true, &col, pt, &nearDivider, &leftHalf))
               {
                  if (col == m_dragColumn)
                     setSortColumn(col);
               }
            }
            break;
         case DragMove:
            if (m_dragColumn != m_dropColumn && m_dragColumn + 1 != m_dropColumn)
            {
               moved = m_columns[m_dragColumn];
               if (m_dragColumn < m_dropColumn)
               {
                  m_dropColumn--;
                  memmove(&m_columns[m_dragColumn], &m_columns[m_dragColumn + 1],
                          (m_dropColumn - m_dragColumn) * sizeof(Column) - 1);
               }
               else
                  memmove(&m_columns[m_dropColumn + 1], &m_columns[m_dropColumn],
                          (m_dragColumn - m_dropColumn) * sizeof(Column) - 1);
               m_columns[m_dropColumn] = moved;
            }
            break;
      }
   }
   m_dragMode = DragNone;
}

// For a FIXED column being dragged (0 <= m_dragColumn < min(m_numColumns, m_fixed.x)):
// m_dragMin = the left edge of that column plus its minimum width; m_dragMax = the control width,
// less 100 when scrolling columns exist, less the minimum widths of the fixed columns to its right.
//@WRITTEN 0x004fab68 GuiFancyList::computeDragLimits
void GuiFancyList::computeDragLimits()
{
   if (m_dragColumn < 0 || m_dragColumn >= m_numColumns || m_dragColumn >= m_fixed.x)
      return;
   m_dragMin = 0;
   Int32 i;
   for (i = 0; i < m_dragColumn; i++)
      m_dragMin += m_columns[i].width;
   m_dragMin += m_columns[m_dragColumn].minWidth;
   m_dragMax = extent.x;
   i = m_numColumns - 1;
   if (m_numColumns > m_fixed.x)
   {
      m_dragMax -= 100;
      i = m_fixed.x - 1;
   }
   for (; i > m_dragColumn; i--)
      m_dragMax -= m_columns[i].minWidth;
}

// The mouse drag of a FIXED column's right edge: the local x clamped to
// [m_dragMin, m_dragMax] sets the column's width (from its minimum), capped at its maximum; the
// growth is taken out of the fixed columns to its right, each clamped to its own range, the
// remainder carried on only while a clamp absorbed some of it.
// The column count to the right is a named local tested before the loop; each clamp turns `w` from the old width
// into the change (a subtraction of the width in a register: the result lands in w's register).
//@WRITTEN 0x004fac30 GuiFancyList::dragFixedColumn
void GuiFancyList::dragFixedColumn(const Event &event)
{
   if (m_dragColumn < 0 || m_dragColumn >= m_numColumns || m_dragColumn >= m_fixed.x)
      return;
   Point2I pt = globalToLocalCoord(event.ptMouse);
   if (m_dragMin > pt.x)
      pt.x = m_dragMin;
   if (m_dragMax < pt.x)
      pt.x = m_dragMax;
   Int32 delta = m_columns[m_dragColumn].width;
   m_columns[m_dragColumn].width = m_columns[m_dragColumn].minWidth + (pt.x - m_dragMin);
   if (m_columns[m_dragColumn].maxWidth < m_columns[m_dragColumn].width)
      m_columns[m_dragColumn].width = m_columns[m_dragColumn].maxWidth;
   delta = m_columns[m_dragColumn].width - delta;
   Int32 last = m_fixed.x < m_numColumns ? m_fixed.x : m_numColumns;
   Int32 count = last - m_dragColumn - 1;
   if (count > 0)
   {
      for (Int32 i = m_dragColumn + 1; i < last; i++)
      {
         Int32 w = m_columns[i].width;
         m_columns[i].width -= delta;
         if (m_columns[i].width < m_columns[i].minWidth)
         {
            m_columns[i].width = m_columns[i].minWidth;
            w = m_columns[i].width - w;
            delta += w;
         }
         else if (m_columns[i].width > m_columns[i].maxWidth)
         {
            m_columns[i].width = m_columns[i].maxWidth;
            w = m_columns[i].width - w;
            delta += w;
         }
         else
            break;
      }
   }
   if (parent)
   {
      GuiFancyScrollList *sl = dynamic_cast<GuiFancyScrollList *>(parent);
      if (sl)
         sl->layoutChildren();
   }
   setUpdate();
}

// The mouse drag of a SCROLLING column's right edge (m_fixed.x <= m_dragColumn <
// m_numColumns): width = mouse x - m_dragStart.x + m_dragOffset, clamped to the column's range.
// With a parent, dragging the LAST column re-anchors the horizontal scroll so the content ends
// at the view's right edge, and the parent GuiFancyScrollList is refreshed (slot 53).
//@WRITTEN 0x004fae64 GuiFancyList::dragScrollColumn
void GuiFancyList::dragScrollColumn(const Event &event)
{
   if (m_dragColumn < m_fixed.x || m_dragColumn >= m_numColumns)
      return;
   Int32 dx = event.ptMouse.x - m_dragStart.x;
   m_columns[m_dragColumn].width += dx - m_columns[m_dragColumn].width + m_dragOffset;
   if (m_columns[m_dragColumn].width < m_columns[m_dragColumn].minWidth)
      m_columns[m_dragColumn].width = m_columns[m_dragColumn].minWidth;
   if (m_columns[m_dragColumn].width > m_columns[m_dragColumn].maxWidth)
      m_columns[m_dragColumn].width = m_columns[m_dragColumn].maxWidth;
   if (parent)
   {
      if (m_numColumns - 1 == m_dragColumn)
      {
         RectI r;
         if (getScrollCellRect(&r))
         {
            m_scroll.x = r.lowerR.x - r.upperL.x - getScrollExtent().x;
         }
      }
      GuiFancyScrollList *sl = dynamic_cast<GuiFancyScrollList *>(parent);
      if (sl)
         sl->layoutChildren();
   }
   setUpdate();
}

// GuiFancyList::getMouseCursorTag.  Drag modes 1 and 2 have their own
// cursors (0x224de, 0x224da); mode 3 and anything off a header divider fall back to the control's
// own tag; the header hit-test says whether the canvas cursor is within 4 px of a
// divider.
//@WRITTEN 0x004fafc0 GuiFancyList::getMouseCursorTag
Int32 GuiFancyList::getMouseCursorTag()
{
   switch (m_dragMode)
   {
      case DragHeaderPress:
         return mouseCursorTag;
      case DragResize:
         return IDCUR_COLUMN_RESIZE;
      case DragMove:
         return IDCUR_GRAB;
   }
   Point2I pt = globalToLocalCoord(root->getCursorPos());
   Int32 col;
   bool  nearDivider, leftHalf;
   if (columnAtPoint(true, &col, pt, &nearDivider, &leftHalf) && nearDivider)
      return IDCUR_COLUMN_RESIZE;
   return mouseCursorTag;
}

// The column under a control-local point, in the header band (inHeader) or the row
// area.  *col is left at the hit column, *nearDivider says the point is within 4 px of either
// edge, *leftHalf that it is left of the column's middle.  Fixed columns are tested from x = 0,
// then the scrolling ones from the scrolled content rect.
//@WRITTEN 0x004fb070 GuiFancyList::columnAtPoint
bool GuiFancyList::columnAtPoint(bool inHeader, Int32 *col, Point2I pt, bool *nearDivider, bool *leftHalf)
{
   Int32 fixedCols = m_numColumns > m_fixed.x ? m_fixed.x : m_numColumns;
   Int32 x = 0;
   Int32 right;
   Int32 toLeft, toRight;
   *nearDivider = false;
   if (inHeader)
   {
      if (pt.x < 0 || pt.y < 0 || pt.x >= extent.x || m_headerHeight < pt.y)
         return false;
   }
   else if (pt.x < 0 || m_headerHeight > pt.y || pt.x >= extent.x || extent.y <= pt.y)
      return false;
   for (*col = 0; *col < fixedCols; (*col)++)
   {
      right = m_columns[*col].width + x;
      if (right > pt.x)
      {
         toLeft = pt.x - x;
         toRight = right - pt.x;
         if (toLeft < 4 || toRight < 4)
            *nearDivider = true;
         x += (right - x) / 2;
         *leftHalf = x > pt.x;
         return true;
      }
      x = right;
   }
   RectI r;
   if (getScrollColumnRect(&r))
   {
      Int32 left = m_scroll.x + r.upperL.x;
      for (*col = m_fixed.x; m_numColumns > *col; (*col)++)
      {
         right = m_columns[*col].width + left;
         if (right > pt.x)
         {
            toLeft = pt.x - left;
            toRight = right - pt.x;
            if (toLeft < 4 || toRight < 4)
               *nearDivider = true;
            left += (right - left) / 2;
            *leftHalf = left > pt.x;
            return true;
         }
         left = right;
      }
   }
   return false;
}

// Repaint, then clamp the vertical scroll so
// the rows do not end above the view, and scroll the selected (non-fixed) row fully into view.
//@WRITTEN 0x004fb208 GuiFancyList::scrollSelectionIntoView
void GuiFancyList::scrollSelectionIntoView()
{
   setUpdate();
   RectI r;
   bool ok = getScrollRowRect(&r);
   if (ok)
   {
      Int32 rowsH = (m_rows - m_fixed.y) * m_rowHeight;
      if (rowsH > r.lowerR.y - r.upperL.y && r.lowerR.y > m_scroll.y + rowsH)
         m_scroll.y = r.lowerR.y - r.upperL.y - rowsH;
   }
   if (m_selected < 0)
      return;
   if (m_selected >= m_rows)
      return;
   if (m_selected < m_fixed.y)
      return;
   if (ok)
   {
      Int32 top    = r.upperL.y + m_scroll.y + (m_selected - m_fixed.y) * m_rowHeight;
      Int32 bottom = m_rowHeight + top;
      if (top < r.upperL.y || bottom > r.lowerR.y)
      {
         if (top < r.upperL.y)
            m_scroll.y += r.upperL.y - top;
         if (bottom > r.lowerR.y)
            m_scroll.y += r.lowerR.y - bottom + 1;
      }
   }
}

// The scrolling content's size: the widths of the columns from m_fixed.x on, and the
// height of the rows from m_fixed.y on (0 when there are none).
//@WRITTEN 0x004fb2d0 GuiFancyList::getScrollExtent
Point2I GuiFancyList::getScrollExtent()
{
   Point2I ext(0, 0);
   if (m_rows > m_fixed.y)
      ext.y = (m_rows - m_fixed.y) * m_rowHeight;
   if (m_fixed.x < m_numColumns)
      for (Int32 i = m_fixed.x; i < m_numColumns; i++)
         ext.x += m_columns[i].width;
   return ext;
}

// GuiFancyList::onRender.  The fixed columns, then the scrolling ones
// (from the scrolled content rect), each through drawColumn with the row-area rect; then the right
// edge of the header and of the control and the bottom edge; in drag mode 2 the drag marker
// bitmap centred on m_dragMarker.
//@WRITTEN 0x004fb344 GuiFancyList::onRender
void GuiFancyList::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   RectI clip;
   clip.upperL = updateRect.fMin;
   clip.lowerR = updateRect.fMax;
   clip.lowerR -= 1;
   if (clip.lowerR.y < clip.upperL.y)
      return;
   Int32 fixedCols = m_numColumns > m_fixed.x ? m_fixed.x : m_numColumns;
   Int32 x = offset.x;
   RectI sel;
   bool hasSel = getScrollRowRect(&sel);
   sel.upperL.x += offset.x;
   sel.upperL.y += offset.y;
   sel.lowerR.x += offset.x;
   sel.lowerR.y += offset.y;
   Int32 i;
   for (i = 0; i < fixedCols; i++)
   {
      sfc->setClipRect(&clip);
      drawColumn(sfc, hasSel, Point2I(x, offset.y), clip, sel, i);
      x += m_columns[i].width;
   }
   RectI content;
   if (getScrollColumnRect(&content))
   {
      content.upperL.x += offset.x;
      content.upperL.y += offset.y;
      content.lowerR.x += offset.x;
      content.lowerR.y += offset.y;
      x = content.upperL.x + m_scroll.x;
      if (rectClip(&content, &clip))
      {
         for (i = m_fixed.x; i < m_numColumns; i++)
         {
            sfc->setClipRect(&content);
            drawColumn(sfc, hasSel, Point2I(x, offset.y), content, sel, i);
            x += m_columns[i].width;
         }
      }
   }
   sfc->setClipRect(&clip);
   Point2I a(offset.x + extent.x - 1, offset.y);
   Point2I b(a.x, offset.y + m_headerHeight);
   sfc->drawLine2d(&a, &b, m_borderColor);
   a.y = b.y;
   b.y = offset.y + extent.y;
   sfc->drawLine2d(&a, &b, m_lineColor);
   a.set(offset.x, offset.y + extent.y - 1);
   b.set(offset.x + extent.x - 1, a.y);
   sfc->drawLine2d(&a, &b, m_lineColor);
   if (m_dragMode == DragMove)
   {
      Point2I p(m_dragMarker);
      p.x += offset.x;
      p.y += offset.y;
      p.x--;
      p.y++;
      p.x -= m_dragBitmap->width >> 1;
      sfc->drawBitmap2d(m_dragBitmap, &p);
   }
}

// One column: its header cell (slot 73) clipped to `clip`, the fixed rows (slot 74)
// below it, then -- when there is a row area -- the scrolling rows clipped to that area, offset by
// the vertical scroll; finally the column's right divider in the line colour.
//@WRITTEN 0x004fb6a0 GuiFancyList::drawColumn
void GuiFancyList::drawColumn(GFXSurface *sfc, bool hasSel, Point2I offset, RectI clip, RectI sel, Int32 column)
{
   Int32 x0 = offset.x;
   Int32 x1 = m_columns[column].width + offset.x;
   Int32 fixedRows = m_rows > m_fixed.y ? m_fixed.y : m_rows;
   RectI r(x0, offset.y, x1 - 1, offset.y + m_headerHeight);
   if (rectClip(&r, &clip))
   {
      sfc->setClipRect(&r);
      drawHeaderCell(sfc, column, Point2I(x0, offset.y));
   }
   Int32 y0 = offset.y + m_headerHeight;
   Int32 y1 = y0 + m_rowHeight;
   Int32 i;
   for (i = 0; i < fixedRows; i++)
   {
      RectI rr(x0, y0, x1 - 1, y1);
      if (rectClip(&rr, &clip))
      {
         sfc->setClipRect(&rr);
         drawEntry(sfc, column, Point2I(x0, y0), i);
      }
      y0 += m_rowHeight;
      y1 += m_rowHeight;
   }
   if (hasSel)
   {
      RectI s = sel;
      if (rectClip(&s, &clip))
      {
         sfc->setClipRect(&s);
         Int32 ya = m_scroll.y + sel.upperL.y;
         Int32 yb = ya + m_rowHeight;
         for (i = m_fixed.y; i < m_rows; i++)
         {
            RectI rr(x0, ya, x1 - 1, yb);
            if (rectClip(&rr, &s))
            {
               sfc->setClipRect(&rr);
               drawEntry(sfc, column, Point2I(x0, ya), i);
            }
            ya += m_rowHeight;
            yb += m_rowHeight;
         }
      }
   }
   sfc->setClipRect(&clip);
   Point2I a(m_columns[column].width + offset.x - 1, offset.y + m_headerHeight);
   Point2I b(a.x, offset.y + extent.y);
   sfc->drawLine2d(&a, &b, m_lineColor);
}

// GuiFancyList::drawEntry (GuiIRCServerFancyList overrides it):
// the base cell is only its bottom rule, in the line colour.
//@WRITTEN 0x004fba1c GuiFancyList::drawEntry
void GuiFancyList::drawEntry(GFXSurface *sfc, Int32 column, Point2I offset, Int32)
{
   Point2I a(offset.x, offset.y + m_rowHeight);
   Point2I b(m_columns[column].width + offset.x, a.y);
   sfc->drawLine2d(&a, &b, m_lineColor);
}

// GuiFancyList::drawHeaderCell (slot 73).  Fill the cell (0x34c), outline it (0x350;
// every column but the first one pixel wider to the left), then a named column's title in hFont:
// whole when it fits with the sort arrow, else cut back character by character to fit before a
// "...", and for the sort column the arrow bitmap (0x31c), flipped vertically when m_sortInc.
//@WRITTEN 0x004fba78 GuiFancyList::drawHeaderCell
void GuiFancyList::drawHeaderCell(GFXSurface *sfc, Int32 column, Point2I offset)
{
   RectI r(offset.x, offset.y, m_columns[column].width + offset.x - 1, offset.y + m_headerHeight - 1);
   sfc->drawRect2d_f(&r, m_fillColor);
   if (column != 0)
      r.upperL.x--;
   sfc->drawRect2d(&r, m_borderColor);
   GFXFont *font = hFont;
   if (m_columns[column].name[0])
   {
      bool sorted = m_columns[column].index == m_sortColumn;
      Int32 textW = font->getStrWidth(m_columns[column].name) + 5;
      Int32 need = sorted ? m_sortBitmap->width + textW + 5 : textW;
      Point2I pt;
      pt.x = offset.x + 3;
      pt.y = ((m_headerHeight - font->getHeight()) >> 1) + offset.y + textVPosDelta;
      if (need < r.lowerR.x - r.upperL.x)
      {
         sfc->drawText_p(font, &pt, m_columns[column].name);
         pt.x += textW;
      }
      else
      {
         Int32 avail = r.lowerR.x - r.upperL.x - font->getStrWidth("...") - 5;
         if (sorted)
            avail -= m_sortBitmap->width + 5;
         char buf[256];
         strcpy(buf, m_columns[column].name);
         Int32 length = strlen(buf);
         for (Int32 i = length - 1; i >= 0; i--)
         {
            buf[i] = 0;
            if (font->getStrWidth(buf) < avail)
               break;
         }
         sfc->drawText_p(font, &pt, buf);
         pt.x += font->getStrWidth(buf) + 1;
         sfc->drawText_p(font, &pt, "...");
         pt.x += font->getStrWidth("...") + 5;
      }
      if (sorted)
      {
         pt.y = ((m_headerHeight - m_sortBitmap->height) >> 1) + offset.y;
         if (m_sortInc)
            sfc->drawBitmap2d(m_sortBitmap, &pt, GFX_FLIP_Y);
         else
            sfc->drawBitmap2d(m_sortBitmap, &pt);
      }
   }
}

// GuiFancyList's persistence.  The stream carries ten reserved words (written as zero, skipped when read) before
// SimpleText's; the inspector shows the row count, a "fit" flag that is always off and the fixed cells.
//@ 0x004fbd80
Persistent::Base::Error GuiFancyList::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   return Parent::write( sio, version, user );
}

//@ 0x004fbe64
Persistent::Base::Error GuiFancyList::read( StreamIO &sio, int version, int user )
{
   Int32 skipped;
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   sio.read( &skipped );
   return Parent::read( sio, version, user );
}

//@ 0x004fbf24
void GuiFancyList::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ENUMERATE_LIST, m_rows );
   insp->write( IDITG_ENUMERATE_LIST, false );
   insp->write( IDITG_ENUMERATE_LIST, m_fixed );
}

//@ 0x004fbfac
void GuiFancyList::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   Int32 rows;
   insp->read( IDITG_ENUMERATE_LIST, rows );
   Bool fit;
   setRowCount( rows );
   setUpdate();
   insp->read( IDITG_ENUMERATE_LIST, fit );
   if( fit )
      fitScrollColumns();
   insp->read( IDITG_ENUMERATE_LIST, m_fixed );
}

// Control's constructor, the two vtables, no children, the colours and the scroll bitmap tag.
//@WRITTEN 0x004fc044 GuiFancyScrollList::GuiFancyScrollList
GuiFancyScrollList::GuiFancyScrollList()
{
   m_list = 0;
   m_content = 0;
   m_scrollCtrl = 0;
   m_lastScroll.set( 0, 0 );
   m_lastPosition.set( 0, 0 );
   m_scrollBitmapTag = IDPBA_SCROLL;
   m_fillColor = 0xf0;
   m_borderColor = 0xee;
}

// Unless $Gui::NoAutoCreate is set: the scroll control (both bars always on, no first-responder handling), a content control inside
// it, and the list; the children are laid out.
//@WRITTEN 0x004fc0b8 GuiFancyScrollList::onAdd
bool GuiFancyScrollList::onAdd()
{
   if( !Control::onAdd() )
      return false;
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return true;
   m_scrollCtrl = new GuiScrollCtrl;
   m_scrollCtrl->pbaTag = m_scrollBitmapTag;
   m_scrollCtrl->forceHScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
   m_scrollCtrl->forceVScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
   m_scrollCtrl->willFirstRespond = false;
   manager->addObject( m_scrollCtrl );
   addObject( m_scrollCtrl );
   m_content = new Control;
   manager->addObject( m_content );
   m_scrollCtrl->addObject( m_content );
   m_list = new GuiFancyList;
   manager->addObject( m_list );
   addObject( m_list );
   layoutChildren();
   return true;
}

// With a scroll control, the current list is removed from the manager and deleted, the new one is stored and added, and the children
// are laid out.
//@WRITTEN 0x004fc1d4 GuiFancyScrollList::replaceChildObject
void GuiFancyScrollList::replaceChildObject( GuiFancyList *list )
{
   if( m_scrollCtrl )
   {
      if( m_list )
      {
         manager->unregisterObject( m_list );
         delete m_list;                                                          // the null test and the virtual destructor (3)
      }
      m_list = list;
      addObject( list );
      layoutChildren();
   }
}

// The list fills the control less the bar thickness (the width of the vertical-page bitmap)
// and two pixels; the scroll control starts at the list's first scrolling cell less one pixel and the content control takes the list's scroll offset
// and extent (plus two); the columns are fitted; the content scrolls by a row and 0x14.
//@WRITTEN 0x004fc228 GuiFancyScrollList::layoutChildren
void GuiFancyScrollList::layoutChildren()
{
   if( m_scrollCtrl )
   {
      Int32 bar = m_scrollCtrl->getVerticalPageWidth();
      RectI cell;
      m_list->position.set( 0, 0 );
      m_list->extent.set( extent.x - bar - 2, extent.y - bar - 2 );
      m_list->getScrollCellRect( &cell );
      m_scrollCtrl->extent.set( extent.x - cell.upperL.x + 2, extent.y - cell.upperL.y + 2 );
      m_scrollCtrl->position = cell.upperL;
      m_scrollCtrl->position -= 1;
      m_content->position = m_list->getScrollPosition();
      m_content->extent = m_list->getScrollExtent();
      m_content->extent += 2;
      m_scrollCtrl->resize( m_scrollCtrl->position, m_scrollCtrl->extent );
      m_list->fitScrollColumns();
      m_content->vLineScroll = m_list->m_rowHeight;
      m_content->hLineScroll = 0x14;
   }
}

// The scroll control is disabled (and the list deactivated) when `on` is false.
//@WRITTEN 0x004fc404 GuiFancyScrollList::setIrcListInteractive
void GuiFancyScrollList::setIrcListInteractive( bool on )
{
   if( m_scrollCtrl )
   {
      m_scrollCtrl->disabled = !on;
      m_list->active = on;
   }
}

// The content control follows the list: its extent (plus two) when the list's scroll extent changed, and its position
// when the list's scroll offset changed; when only the content control was scrolled (by the bars) the list takes its position as the scroll offset.
//@WRITTEN 0x004fc430 GuiFancyScrollList::onPreRender
void GuiFancyScrollList::onPreRender()
{
   if( m_scrollCtrl && m_list )
   {
      Point2I scroll = m_list->m_scroll;
      Point2I ext = m_list->getScrollExtent();
      if( m_lastExtent != ext )
      {
         m_content->extent = ext;
         m_content->extent += 2;
         m_lastExtent = ext;
         m_scrollCtrl->resize( m_scrollCtrl->position, m_scrollCtrl->extent );
      }
      if( m_lastScroll != scroll )
      {
         m_content->position = scroll;
         m_lastScroll = scroll;
         m_lastPosition = scroll;
         m_scrollCtrl->resize( m_scrollCtrl->position, m_scrollCtrl->extent );
         m_list->setUpdate();
      }
      else
      {
         scroll = m_content->position;
         if( scroll != m_lastPosition )
         {
            // Keep the original third Point2I copy before assigning m_scroll; Borland spills and reloads it here.
            Point2I scrollForWrite = scroll;
            m_list->m_scroll = scrollForWrite;
            m_lastScroll = scroll;
            m_lastPosition = scroll;
            m_list->setUpdate();
         }
      }
   }
}

// The header band right of the list (between the list's right edge and the control's) is filled and framed.
//@WRITTEN 0x004fc62c GuiFancyScrollList::onRender
void GuiFancyScrollList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( m_list )
   {
      RectI r( m_list->extent.x + offset.x - 1, offset.y,
               offset.x + extent.x - 1, m_list->m_headerHeight + offset.y - 1 );
      sfc->drawRect2d_f( &r, m_fillColor );
      sfc->drawRect2d( &r, m_borderColor );
   }
   Control::onRender( sfc, offset, updateRect );
}


//@WRITTEN 0x004fc6d0 GuiFancyScrollList::resize
void GuiFancyScrollList::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Control::resize( newPosition, newExtent );
   if( m_scrollCtrl && m_list )
      layoutChildren();
}


//@WRITTEN 0x004fc6fc GuiFancyScrollList::editResized
void GuiFancyScrollList::editResized()
{
   Control::editResized();
   if( m_scrollCtrl && m_list )
      layoutChildren();
}

// Ten zero dwords, then Control's.
//@WRITTEN 0x004fc728 GuiFancyScrollList::write
Persistent::Base::Error GuiFancyScrollList::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   return Control::write( sio, version, user );
}

// Ten dwords read and discarded, then Control's.
//@WRITTEN 0x004fc80c GuiFancyScrollList::read
Persistent::Base::Error GuiFancyScrollList::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   return Control::read( sio, version, user );
}


//@WRITTEN 0x004fc8cc GuiFancyScrollList::inspectWrite
void GuiFancyScrollList::inspectWrite( Inspect *insp )
{
   Control::inspectWrite( insp );
}

//@WRITTEN 0x004fc8d4 GuiFancyScrollList::inspectRead
void GuiFancyScrollList::inspectRead( Inspect *insp )
{
   Control::inspectRead( insp );
}
}
