#include <ssGuiSummaryControls.h>
#include <ts_pointArray.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

#define TEXT_LIST_MARKER_INSET     4       // the selection marker's x inset
#define TEXT_LIST_TEXT_INSET       13      // the row text's x inset
#define TEXT_LIST_TEXT_TOP_INSET   4       // the row text's y inset
#define TEXT_LIST_SEPARATOR_COLOR  0xf0    // palette index of the line under every row
#define TEXT_LIST_ROW_PADDING         8           // pixels added to the font height for one row
#define TEXT_LIST_STEP_MODIFIER_MASK  0x30
namespace SimGui
{

// qsort's comparator: the rows' texts, case-blind.  (A file static in the original TU; a static member here.)
//@WRITTEN 0x004e4d1c GuiTextList::compareByString
int __cdecl GuiTextList::compareByString( const void *a, const void *b )
{
   const Entry *entryA = (const Entry *) a;
   const Entry *entryB = (const Entry *) b;
   return stricmp( entryA->text, entryB->text );
}

// `ret 4`: the entry comes back through a hidden pointer.  A tag is resolved through the dictionary; a text is copied.
//@WRITTEN 0x004e4d38 GuiTextList::createEntry
GuiTextList::Entry GuiTextList::createEntry( Int32 stdTag, const char *text )
{
   Entry entry;

   entry.stdTag = stdTag;
   if( stdTag )
   {
      const char *temp = SimTagDictionary::getString( manager, stdTag );
      entry.text = new char[ strlen( temp ) + 1 ];
      strcpy( entry.text, temp );
      return entry;                                                         // data is NOT set on this path (the stack word is copied)
   }

   if( text )
   {
      entry.text = new char[ strlen( text ) + 1 ];
      strcpy( entry.text, text );
   }
   else
      entry.text = NULL;

   entry.data = NULL;
   return entry;
}

// The row's text is a new[]'d copy.
//@WRITTEN 0x004e4e10 GuiTextList::clearEntry
void GuiTextList::clearEntry( Entry *entry )
{
   if( entry->text )
      delete[] entry->text;
}

// SimpleText's onAdd, then the marker bitmap, made transparent.
//@WRITTEN 0x004e4e20 GuiTextList::onAdd
bool GuiTextList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   bitmap = SimResource::loadByTag( manager, IDBMP_LIST_ARROW, true );
   bitmap->attribute |= BMA_TRANSPARENT;
   return true;
}

// A click selects the row under the mouse.
//@WRITTEN 0x004e4e74 GuiTextList::onMouseDown
void GuiTextList::onMouseDown( const Event &event )
{
   Point2I local = globalToLocalCoord( event.ptMouse );
   setSelectedIndex( local.y / rowHeight );
   Parent::onMouseDown( event );
}

// Moves the selection one row (down = 1) inside the list, answers an action-on-select list with its action, and moves the
// list in its parent so the selected row stays in view.
//@WRITTEN 0x004e4eac GuiTextList::stepListSelection
void GuiTextList::stepListSelection( Int32 down )
{
   setUpdate();
   if( down == 1 )
   {
      selected++;
      if( !( getNumEntries() - 1 > selected ) )
         selected = getNumEntries() - 1;
   }
   else
   {
      selected--;
      if( selected < -1 )
         selected = -1;
      if( selected == -1 && getNumEntries() )
         selected = 0;
   }
   if( actionOnSelect )
      onAction();

   Box2I view( 0, 0, parent->extent.x - 1, parent->extent.y - 1 );
   Int32 top = selected * rowHeight + position.y;
   Int32 bottom = top + rowHeight;
   if( top < view.fMin.y || bottom > view.fMax.y )
   {
      Point2I newPosition = position;
      if( down == 1 )
      {
         newPosition.y -= rowHeight;
         Int32 lowest = view.fMax.y - view.fMin.y - ( extent.y - 1 );
         if( lowest > newPosition.y )
            newPosition.y = lowest;
         if( selected == getNumEntries() - 1 )
            newPosition.y = lowest;
      }
      else
      {
         newPosition.y += rowHeight;
         if( newPosition.y > 0 )
            newPosition.y = 0;
         if( selected == 0 )
            newPosition.y = 0;
      }
      resize( newPosition, extent );
   }
}

// A repeated key is handled as a key press while the list is the canvas's first responder.
//@WRITTEN 0x004e501c GuiTextList::onKeyRepeat
void GuiTextList::onKeyRepeat( const Event &event )
{
   if( root->getFirstResponder() == static_cast<Responder *>( this ) )
      onKeyDown( event );
}

// Up and Down (Alt and Ctrl not held) step the selection; every other key goes on.
//@WRITTEN 0x004e503c GuiTextList::onKeyDown
void GuiTextList::onKeyDown( const Event &event )
{
   if( getNumEntries() )
   {
      switch( event.diKeyCode )
      {
         case DIK_DOWN:
            if( !( event.modifier & TEXT_LIST_STEP_MODIFIER_MASK ) )
            {
               stepListSelection( 1 );
               return;
            }
            // the original switch falls through: Down with a modifier is tested again as Up
         case DIK_UP:
            if( !( event.modifier & TEXT_LIST_STEP_MODIFIER_MASK ) )
            {
               stepListSelection( 0 );
               return;
            }
            break;
      }
   }
   Parent::onKeyDown( event );
}

//@WRITTEN 0x004e5090 GuiTextList::resizeToFitEntries
void GuiTextList::resizeToFitEntries()
{
   Point2I newExtent = extent;
   newExtent.y = getNumEntries() * rowHeight;
   resize( position, newExtent );
}

// Draws the rows the update rectangle touches: the selected row's marker bitmap, the row text (the highlight font for the
// selected row while the list has the focus), and a separator line under the row.  SimpleText's text is not drawn.
//@WRITTEN 0x004e50d0 GuiTextList::onRender
void GuiTextList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( entries.size() == 0 )
      return;

   Int32 top = updateRect.fMin.y - offset.y;
   Int32 bottom = updateRect.fMax.y - offset.y;
   Int32 first = top / rowHeight;
   Int32 last = bottom / rowHeight;
   if( first >= entries.size() )
      first = entries.size() - 1;
   if( entries.size() <= last )
      last = entries.size() - 1;

   Point2I rowAt( offset.x, offset.y );
   rowAt.y += first * rowHeight;
   Int32 i;
   Point2I at;
   for( i = first; i <= last; i++ )
   {
      if( i == selected )
      {
         at.x = rowAt.x + TEXT_LIST_MARKER_INSET;
         at.y = ( ( rowHeight - bitmap->height ) >> 1 ) + rowAt.y;
         sfc->drawBitmap2d( bitmap, &at, GFX_FLIP_NONE );
      }
      at.set( rowAt.x + TEXT_LIST_TEXT_INSET, rowAt.y + textVPosDelta + TEXT_LIST_TEXT_TOP_INSET );
      GFXFont *font = ( i == selected && this == root->getFirstResponder() ) ? hFontHL : hFont;
      if( (bool)hFontHL && entries[ i ].text )
         sfc->drawText_p( font, &at, entries[ i ].text );
      rowAt.y += rowHeight;
      at = rowAt;
      at.y--;
      Point2I lineEnd( updateRect.fMax.x - 1, at.y );
      if( at.y < updateRect.fMax.y )
         sfc->drawLine2d( &at, &lineEnd, TEXT_LIST_SEPARATOR_COLOR );
   }
}

// Once the font is loaded a row is the font's height plus the padding, and the list is sized to its rows.
//@WRITTEN 0x004e52a8 GuiTextList::onWake
void GuiTextList::onWake()
{
   if( (bool)hFont )
   {
      rowHeight = hFont->getHeight() + TEXT_LIST_ROW_PADDING;
      resizeToFitEntries();
   }
}

//@WRITTEN 0x004e52ec GuiTextList::clearEntries
void GuiTextList::clearEntries()
{
   while( entries.size() != 0 )
      removeLastEntry();
   resizeToFitEntries();
}

// The first row whose text matches, case-blind; -1 for none.
//@WRITTEN 0x004e530c GuiTextList::findEntry
Int32 GuiTextList::findEntry( const char *text )
{
   for( int i = 0; i < getNumEntries(); i++ )
   {
      if( stricmp( entries[ i ].text, text ) == 0 )
         return i;
   }
   return -1;
}

// Sorts the rows by text (two or more).
//@WRITTEN 0x004e534c GuiTextList::sortListEntries
void GuiTextList::sortListEntries()
{
   if( getNumEntries() < 2 )
      return;

   m_qsort( (void *) &entries[ 0 ], entries.size(), sizeof( Entry ), compareByString );
}

//@WRITTEN 0x004e5378 GuiTextList::getRowHeight
Int32 GuiTextList::getRowHeight()
{
   return rowHeight;
}

// The two flags as single bytes, then the base.
//@WRITTEN 0x004e5380 GuiTextList::write
Persistent::Base::Error GuiTextList::write( StreamIO &sio, int version, int user )
{
   UInt8 a = actionOnSelect;
   sio.write( a );
   UInt8 b = noDuplicates;
   sio.write( b );
   return Parent::write( sio, version, user );
}

// Only the base is read.
//@ 0x004e53dc
Persistent::Base::Error GuiTextList::read( StreamIO &sio, int version, int user )
{
   sio.read( &actionOnSelect );
   sio.read( &noDuplicates );

   return Parent::read( sio, version, user );
}

//@WRITTEN 0x004e5474 GuiTextList::inspectWrite
void GuiTextList::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ENUMERATE_LIST, actionOnSelect );
   insp->write( IDITG_NO_DUPLICATES, noDuplicates );
}

//@WRITTEN 0x004e54cc GuiTextList::inspectRead
void GuiTextList::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_ENUMERATE_LIST, actionOnSelect );
   insp->read( IDITG_NO_DUPLICATES, noDuplicates );
}

// The rows go before the control does.
//@WRITTEN 0x004e5514 GuiTextList::onRemove
void GuiTextList::onRemove()
{
   clearEntries();
   Parent::onRemove();
}

//@ 0x004e5528
GuiTextList::GuiTextList()
{
   active = true;
   actionOnSelect = false;
   selected = -1;
   rowHeight = 0;
   noDuplicates = true;
   setSelectedCursorTag( IDCUR_HAND );
}

//@WRITTEN 0x004e5590 GuiTextList::getNumEntries
Int32 GuiTextList::getNumEntries()
{
   return entries.size();
}

// addEntryFront for an entry made from a standard tag instead of a text.
//@ 0x004e5598
void GuiTextList::addEntryFrontTag( Int32 stdTag )
{
   Entry entry = createEntry( stdTag, 0 );
   if( noDuplicates && findEntry( entry.text ) > -1 )
   {
      clearEntry( &entry );
      return;
   }

   entries.push_front( entry );
   resizeToFitEntries();
}

// Adds a copy of the text at the front, unless it is a duplicate and duplicates are refused.
//@WRITTEN 0x004e5628 GuiTextList::addEntryFront
void GuiTextList::addEntryFront( const char *text )
{
   Entry entry = createEntry( 0, text );
   if( noDuplicates && findEntry( entry.text ) > -1 )
   {
      clearEntry( &entry );
      return;
   }

   entries.push_front( entry );
   resizeToFitEntries();
}

// addEntryBack for an entry made from a standard tag instead of a text.
//@WRITTEN 0x004e56bc GuiTextList::addEntryBackTag
void GuiTextList::addEntryBackTag( Int32 stdTag )
{
   Entry entry = createEntry( stdTag, 0 );
   if( noDuplicates && findEntry( entry.text ) > -1 )
   {
      clearEntry( &entry );
      return;
   }

   entries.push_back( entry );
   resizeToFitEntries();
}

// The same as addEntryFront, at the back.
//@WRITTEN 0x004e573c GuiTextList::addEntryBack
void GuiTextList::addEntryBack( const char *text )
{
   Entry entry = createEntry( 0, text );
   if( noDuplicates && findEntry( entry.text ) > -1 )
   {
      clearEntry( &entry );
      return;
   }

   entries.push_back( entry );
   resizeToFitEntries();
}

//@WRITTEN 0x004e57bc GuiTextList::removeEntryFront
void GuiTextList::removeEntryFront()
{
   if( entries.size() == 0 )
      return;

   Entry entry = entries.first();
   clearEntry( &entry );

   entries.pop_front();
   if( selected >= entries.size() )
      setSelectedIndex( -1 );
   resizeToFitEntries();
}

// The back twin of removeEntryFront.
//@WRITTEN 0x004e5848 GuiTextList::removeLastEntry
void GuiTextList::removeLastEntry()
{
   if( entries.size() == 0 )
      return;

   Entry entry = entries.last();
   clearEntry( &entry );

   entries.pop_back();
   if( selected >= entries.size() )
      setSelectedIndex( -1 );
   resizeToFitEntries();
}

// Selects a row (-1 clears): the console variable follows the row's text, and the action fires when the list is
// flagged to.  An index past the end, or below -1, does nothing at all.
//@WRITTEN 0x004e58c4 GuiTextList::setSelectedIndex
void GuiTextList::setSelectedIndex( Int32 index )
{
   if( index >= -1 && index < entries.size() )
   {
      selected = index;
      const char *value = getSelectedText();
      if( value )
      {
         setVariable( value );
         if( actionOnSelect )
            onAction();
      }
      setUpdate();
   }
}

// The selected row, -1 for none.
//@WRITTEN 0x004e5910 GuiTextList::getSelectedIndex
Int32 GuiTextList::getSelectedIndex()
{
   return selected;
}

// The selected row's text; NULL when nothing is selected.
//@WRITTEN 0x004e5918 GuiTextList::getSelectedText
const char *GuiTextList::getSelectedText()
{
   if( selected == -1 || selected >= getNumEntries() )
      return NULL;
   return entries[ selected ].text;
}

// The selected row's standard tag; 0 when nothing is selected.
//@WRITTEN 0x004e5950 GuiTextList::getSelectedStdTag
Int32 GuiTextList::getSelectedStdTag()
{
   if( selected == -1 )
      return 0;
   return entries[ selected ].stdTag;
}

// Removes the selected row (after releasing its entry) and clears the selection.
//@WRITTEN 0x004e596c GuiTextList::removeSelectedListRow
void GuiTextList::removeSelectedListRow()
{
   if( selected >= 0 && selected < entries.size() )
   {
      Entry entry = entries[ selected ];
      clearEntry( &entry );
      entries.erase( selected );
      setSelectedIndex( -1 );
      resizeToFitEntries();
   }
}

// The list takes the focus while it is enabled and has rows.
//@WRITTEN 0x004e5a10 GuiTextList::becomeFirstResponder
bool GuiTextList::becomeFirstResponder()
{
   return active && getNumEntries() != 0;
}

// (no direct caller).  The text of row `index`, or 0 outside the list.
//@WRITTEN 0x004e5a34 GuiTextList::getEntryText
const char *GuiTextList::getEntryText( Int32 index )
{
   if( index >= 0 && index < entries.size() )
      return entries[ index ].text;
   return 0;
}

// (no direct caller): removeSelectedListRow's variant for a given row.
//@WRITTEN 0x004e5a54 GuiTextList::removeEntryAt
void GuiTextList::removeEntryAt( Int32 index )
{
   if( index >= 0 && index < entries.size() )
   {
      Entry entry = entries[ index ];
      clearEntry( &entry );
      entries.erase( index );
      setSelectedIndex( -1 );
      resizeToFitEntries();
   }
}

}  // namespace SimGui
