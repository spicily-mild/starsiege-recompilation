#include <ssGuiSummaryControls.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

namespace SimGui
{

// Matches only when compiled after ssGuiChatController.cpp in one bcc32 run (ssm.json `after`): the tail window reads a stale
// decoder record (reference/BCC32-ALLOCATOR.md, "The instruction scheduler").
//@WRITTEN 0x004f8490 GuiActiveArray::GuiActiveArray
GuiActiveArray::GuiActiveArray()
{
   for( Int32 row = 0; row < 256; row++ )
   {
      for( Int32 col = 0; col < 4; col++ )
      {
         cells[ row ][ col ].used = 0;
         cells[ row ][ col ].object = 0;
      }
   }
   columns = 4;
   cellSize.set( 50, 100 );
   spacing.set( 5, 10 );
   persistedFlag = false;
}

//@WRITTEN 0x004f8510 SimGui::GuiActiveArray::setColumns
void GuiActiveArray::setColumns( Int32 count )
{
   columns = count;
}

//@ 0x004f8518
bool GuiActiveArray::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   return true;
}

//@ 0x004f8530
void GuiActiveArray::onRemove()
{
   Parent::onRemove();
}

// A child that leaves frees its cell, the last occupied cell's child moves into the first free one, and the tab order is rebuilt.
//@ 0x004f8538
void GuiActiveArray::removeObject( SimObject *object )
{
   Point2I cell = findGridCell( object );
   if( cell.x != -1 )
   {
      cells[ cell.y ][ cell.x ].object = 0;
      cells[ cell.y ][ cell.x ].used = 0;
      Control *last = findLastOccupiedGridCell();
      if( last )
         findFreeGridCell( last );
      root->rebuildTabList();
   }
   Parent::removeObject( object );
}

// The same for a child that was deleted.
//@ 0x004f85ac
void GuiActiveArray::onDeleteNotify( SimObject *object )
{
   Point2I cell = findGridCell( object );
   if( cell.x != -1 )
   {
      cells[ cell.y ][ cell.x ].object = 0;
      cells[ cell.y ][ cell.x ].used = 0;
      Control *last = findLastOccupiedGridCell();
      if( last )
         findFreeGridCell( last );
      root->rebuildTabList();
   }
   Parent::onDeleteNotify( object );
}

// The child of the last cell, scanning back from the end, that is not fixed in place; its cell is emptied.  Zero when there is none.
//@ 0x004f8620
Control *GuiActiveArray::findLastOccupiedGridCell()
{
   for( Int32 row = 255; row >= 0; row-- )
   {
      for( Int32 col = columns - 1; col >= 0; col-- )
      {
         if( cells[ row ][ col ].object && !cells[ row ][ col ].used )
         {
            Control *child = cells[ row ][ col ].object;
            cells[ row ][ col ].object = 0;
            return child;
         }
      }
   }
   return 0;
}

//@ 0x004f866c
Point2I GuiActiveArray::findGridCell( SimObject *object )
{
   for( Int32 row = 0; row < 256; row++ )
   {
      for( Int32 col = 0; col < 4; col++ )
      {
         if( object == cells[ row ][ col ].object )
            return Point2I( col, row );
      }
   }
   return Point2I( -1, -1 );
}

//@ 0x004f86b4
SimObject *GuiActiveArray::addObject( SimObject *object )
{
   SimObject *added = Parent::addObject( object );
   findFreeGridCell( (Control *) object );
   return added;
}

// The child joins the control, then the cell (cell.x = column, cell.y = row, passed by value) is claimed; an occupant
// is filed in the first free cell.
//@WRITTEN 0x004f86d8 SimGui::GuiActiveArray::setGridCellObject
SimObject *GuiActiveArray::setGridCellObject( Control *child, Point2I cell )
{
   SimObject *added = Control::addObject( child );
   Control *occupant = cells[ cell.y ][ cell.x ].object;
   if( occupant )
   {
      Control *again = cells[ cell.y ][ cell.x ].object;
      cells[ cell.y ][ cell.x ].object = child;
      cells[ cell.y ][ cell.x ].used = 1;
      findFreeGridCell( occupant );
   }
   else
   {
      cells[ cell.y ][ cell.x ].object = child;
      cells[ cell.y ][ cell.x ].used = 1;
   }
   positionGridCellObject( cell );
   return added;
}

// The first empty cell in row-major order takes the child (its `used` byte is not touched).  A full grid runs
// off the end of the table, as in the original.
//@WRITTEN 0x004f878c SimGui::GuiActiveArray::findFreeGridCell
void GuiActiveArray::findFreeGridCell( Control *child )
{
   bool found = false;
   Int32 row;
   Int32 col;
   for( row = 0; row < 256; row++ )
   {
      for( col = 0; col < columns; col++ )
      {
         if( cells[ row ][ col ].object == 0 )
         {
            found = true;
            break;
         }
      }
      if( found )
         break;
   }
   cells[ row ][ col ].object = child;
   positionGridCellObject( Point2I( col, row ) );
}

// The cell's child goes to (col * cellSize.x + spacing.x, row * cellSize.y + spacing.y); then the grid resizes to
// end one cell below the last row that holds a child.
//@WRITTEN 0x004f87f8 SimGui::GuiActiveArray::positionGridCellObject
void GuiActiveArray::positionGridCellObject( Point2I cell )
{
   if( cells[ cell.y ][ cell.x ].object )
   {
      cells[ cell.y ][ cell.x ].object->position.set( cell.x * cellSize.x + spacing.x,
                                                      cell.y * cellSize.y + spacing.y );
   }
   for( Int32 r = 255; r >= 0; r-- )
   {
      for( Int32 c = columns - 1; c >= 0; c-- )
      {
         if( cells[ r ][ c ].object )
         {
            extent.y = ( r + 1 ) * cellSize.y + spacing.y;
            resize( position, extent );
            return;
         }
      }
   }
}

// Every cell of the grid is laid out again (after a load has replaced the cells).
//@ 0x004f88b4
void GuiActiveArray::positionAllGridCellObjects()
{
   for( Int32 row = 0; row < 256; row++ )
   {
      for( Int32 col = 0; col < columns; col++ )
         positionGridCellObject( Point2I( col, row ) );
   }
}

// Tab (Shift-Tab) makes the last (first) child the first responder and tabs on from there.  An arrow moves to the next visible
// cell in its direction, clamped to the grid; with persistedFlag set the cell's control is also actioned.
//@ 0x004f88f0
void GuiActiveArray::onKeyDown( const Event &event )
{
   bool tab = false;
   iterator i;
   switch( event.diKeyCode )
   {
      case DIK_TAB:
         tab = true;
         break;
      case DIK_UP:
      case DIK_LEFT:
      case DIK_RIGHT:
      case DIK_DOWN:
         break;
      default:
         Parent::onKeyDown( event );
   }

   if( tab )
   {
      if( event.modifier & SI_SHIFT )
      {
         for( i = begin(); i < end(); i++ )
         {
            Control *child = static_cast<Control *>( *i );
            root->makeFirstResponder( child );
            if( root->getFirstResponder() == child )
               break;
         }
         root->tabPrev();
      }
      else
      {
         for( i = end() - 1; i >= begin(); i-- )
         {
            Control *child = static_cast<Control *>( *i );
            root->makeFirstResponder( child );
            if( root->getFirstResponder() == child )
               break;
         }
         root->tabNext();
      }
      return;
   }

   Point2I cell = findGridCell( dynamic_cast<Control *>( root->getFirstResponder() ) );
   bool clamped = false;
   for( ;; )
   {
      switch( event.diKeyCode )
      {
         case DIK_DOWN:  cell.y++; break;
         case DIK_UP:    cell.y--; break;
         case DIK_LEFT:  cell.x--; break;
         case DIK_RIGHT: cell.x++; break;
         default:
            return;
      }
      if( cell.x < 0 )
      {
         cell.x = 0;
         clamped = true;
      }
      if( cell.x >= columns )
      {
         cell.x = columns - 1;
         clamped = true;
      }
      if( cell.y < 0 )
      {
         cell.y = 0;
         clamped = true;
      }
      if( cell.y >= 256 )
      {
         cell.y = 255;
         clamped = true;
      }
      Control *ctrl = dynamic_cast<Control *>( static_cast<SimObject *>( cells[ cell.y ][ cell.x ].object ) );
      if( ctrl && ctrl->isVisible() )
      {
         root->makeFirstResponder( ctrl );
         if( root->getFirstResponder() == ctrl )
         {
            if( persistedFlag )
            {
               ActiveCtrl *active = dynamic_cast<ActiveCtrl *>( ctrl );
               if( active )
                  active->onAction();
            }
            scrollToGridCell( cell.x, cell.y );
            return;
         }
      }
      if( clamped )
         return;
   }
}

// The array is moved just far enough that the cell lies inside its parent.
//@ 0x004f8b94
void GuiActiveArray::scrollToGridCell( Int32 column, Int32 row )
{
   RectI bounds( 0, 0, parent->extent.x - 1, parent->extent.y );
   RectI cell( cellSize.x * column + position.x, cellSize.y * row + position.y, cellSize.x, cellSize.y );
   cell.lowerR += cell.upperL;
   if( cell.upperL.y < bounds.upperL.y || cell.lowerR.y > bounds.lowerR.y ||
       cell.upperL.x < bounds.upperL.x || cell.lowerR.x > bounds.lowerR.x )
   {
      if( cell.upperL.y < bounds.upperL.y )
         position.y += bounds.upperL.y - cell.upperL.y;
      if( cell.lowerR.y > bounds.lowerR.y )
         position.y += bounds.lowerR.y - cell.lowerR.y;
      if( cell.lowerR.x > bounds.lowerR.x )
      {
         position.x += bounds.lowerR.x - cell.lowerR.x;
         cell.upperL.x = cellSize.x * column + position.x;
      }
      if( cell.upperL.x < bounds.upperL.x )
         position.x += bounds.upperL.x - cell.upperL.x;
      resize( position, extent );
   }
}

// The write twin of read: seven reserved zero dwords, the flag, the spacing, the cell size and the column count, then the base.
//@ 0x004f8cb0
Persistent::Base::Error GuiActiveArray::write( StreamIO &sio, int version, int user )
{
   Int32 dummy = 0;
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( Int32( persistedFlag ) );
   sio.write( spacing.x );
   sio.write( spacing.y );
   sio.write( cellSize.x );
   sio.write( cellSize.y );
   sio.write( columns );
   return Parent::write( sio, version, user );
}

// Seven discarded dwords, the flag, the spacing, the cell size and the column count, then the base.
//@ 0x004f8e04
Persistent::Base::Error GuiActiveArray::read( StreamIO &sio, int version, int user )
{
   Int32 discard;
   Int32 flag;
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &discard );
   sio.read( &flag );
   persistedFlag = flag != 0;
   sio.read( &spacing.x );
   sio.read( &spacing.y );
   sio.read( &cellSize.x );
   sio.read( &cellSize.y );
   sio.read( &columns );

   return Parent::read( sio, version, user );
}

//@ 0x004f8f1c
void GuiActiveArray::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ENUMERATE_LIST, columns );
   insp->write( IDITG_ENUMERATE_LIST, spacing );
   insp->write( IDITG_ENUMERATE_LIST, cellSize );
   insp->write( IDITG_ENUMERATE_LIST, persistedFlag );
}

//@ 0x004f8fd4
void GuiActiveArray::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_ENUMERATE_LIST, columns );
   insp->read( IDITG_ENUMERATE_LIST, spacing );
   insp->read( IDITG_ENUMERATE_LIST, cellSize );
   insp->read( IDITG_ENUMERATE_LIST, persistedFlag );
   positionAllGridCellObjects();
}

}  // namespace SimGui
