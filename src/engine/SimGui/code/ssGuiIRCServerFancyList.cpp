#include "guiButton.h"
#include "ssHudManager.h"
#include "guiIRCServerFancyList.h"

// compareListEntries reads two globals the sort sets first: the key column
// and (the SortInc byte).  A non-zero SortInc negates both comparisons.
static Int32 gSSIrcSortColumn;
static bool  gSSIrcSortInc    = false;

#include "ssGuiScrollWrappers.h"

//@WRITTEN 0x004c4d2c ircCompareEntries
static int __cdecl ircCompareEntries( const void *in_a, const void *in_b )
{
   const SimGui::GuiIRCServerFancyList::IRCServer *a = *(SimGui::GuiIRCServerFancyList::IRCServer *const *) in_a;
   const SimGui::GuiIRCServerFancyList::IRCServer *b = *(SimGui::GuiIRCServerFancyList::IRCServer *const *) in_b;
   const char *sa, *sb, *ka, *kb;
   if( gSSIrcSortColumn == 0 )                                   // one test picks both column pairs
   {
      ka = a->name;
      kb = b->name;                                              // the key column
      sa = a->port;
      sb = b->port;                                              // the tie-break column
   }
   else
   {
      ka = a->port;
      kb = b->port;
      sa = a->name;
      sb = b->name;
   }
   int cmp;
   if( ( cmp = stricmp( ka, kb ) ) == 0 )
      return gSSIrcSortInc ? 0 - stricmp( sa, sb ) : stricmp( sa, sb );
   else
      return gSSIrcSortInc ? 0 - cmp : cmp;
}

namespace SimGui
{
// constructIrcListView over initListRowText: the fields this class keeps.
// Column count 2 , selection -1, rows 0
// (over initListRowText's 10), sort column 0 and SortInc 0,
// and the preference prefix "$client::IRCServerList".
//@WRITTEN 0x004c4dc4 GuiIRCServerFancyList::GuiIRCServerFancyList
GuiIRCServerFancyList::GuiIRCServerFancyList()
{
   m_numColumns = 2;
   fontNameTag = IDFNT_LUCIDA_8_3;
   fontNameTagHL = IDFNT_LUCIDA_8_3;
   fontNameTagDisabled = IDFNT_LUCIDA_8_3;
   m_rows = 0;
   m_rowHeight = 0x10;
   m_sortInc = false;
   m_sortColumn = 0;
   m_prefPrefix = "$client::IRCServerList";
   m_fixed.set( 0, 0 );
}

// a declared destructor, laid out after the constructor; it stores the two vtables
// first; the members go in reverse (the three fonts, the entry vector, the bitmap).
//@ 0x004c4e78
GuiIRCServerFancyList::~GuiIRCServerFancyList()
{
}

// readIrcServerListPrefs, the list's onAdd (slot 13), over
// GuiFancyList::onAdd.  The base allocates its columns of 0x68 bytes, each
// {60, 30, 120, 0, "", i}.  Then: column 0 header = tag 0x2001b, range 200..500, width from
// $client::IRCServerList0 (default 0x177); column 1 header = tag 0x1fc8c, range 30..300, width from
// $client::IRCServerList1 (default 0x68); sort column from $client::IRCServerListSort (>1 -> 0);
// SortInc from $client::IRCServerListSortInc (default true); then the sortEntries virtual.
// The base (GuiFancyList::onAdd) also loads its two bitmaps; this onAdd's own four are the last stores.
//@WRITTEN 0x004c4fc0 GuiIRCServerFancyList::onAdd
bool GuiIRCServerFancyList::onAdd()
{
   if( Parent::onAdd() )
   {
      strcpy( m_columns[ 0 ].name, SimTagDictionary::getString( manager, IDSTR_NAME_NO_COLON ) );
      setColumnRange( 0, 200, 500 );
      setColumnWidth( 0, Console->getIntVariable( "$client::IRCServerList0", 0x177 ) );
      m_columns[ 0 ].index = 0;
      strcpy( m_columns[ 1 ].name, SimTagDictionary::getString( manager, IDSTR_PORT ) );
      setColumnRange( 1, 0x1e, 300 );
      setColumnWidth( 1, Console->getIntVariable( "$client::IRCServerList1", 0x68 ) );
      m_columns[ 1 ].index = 1;
      m_sortColumn = Console->getIntVariable( "$client::IRCServerListSort", 0 );
      if( m_sortColumn > 1 )
         m_sortColumn = 0;
      m_sortInc = Console->getBoolVariable( "$client::IRCServerListSortInc", true );
      sortEntries();
      m_arrowBitmap = SimResource::loadByTag( manager, IDBMP_LIST_ARROW, true );
      m_rowFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_2, true );
      m_selectedFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_1, true );
      m_inactiveFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_5, true );
      return true;
   }
   return false;
}

// clearIrcServerList: free both strings and the record of every entry, then
// count = 0 and a trailing member = 0.
//@WRITTEN 0x004c51bc GuiIRCServerFancyList::clearEntries
void GuiIRCServerFancyList::clearEntries()
{
   for( Int32 i = 0; i < m_entries.size(); i++ )
   {
      delete [] m_entries[ i ]->name;
      delete [] m_entries[ i ]->port;
      delete m_entries[ i ];
   }
   m_entries.clear();
   m_rows = 0;
}

// onRemove: clearIrcServerList, then GuiFancyList::onRemove
// (saveListColumnPrefs, delete[] the columns, Control::onRemove), then
// evaluate("export(\"$client::*\",\"playerPrefs.cs\");", false) -- the original's six "$client"
// lines and the export after the MainMenu load.
//@WRITTEN 0x004c5218 GuiIRCServerFancyList::onRemove
void GuiIRCServerFancyList::onRemove()
{
   clearEntries();
   Parent::onRemove();
   Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false );
}

// The sortEntries override: rows = count; with more than one entry,
// remember the selected name, set the two comparator globals, m_qsort the array with
// compareListEntries, setUpdate, and re-select the remembered name.
//@WRITTEN 0x004c5240 GuiIRCServerFancyList::sortEntries
void GuiIRCServerFancyList::sortEntries()
{
   const char *name = NULL;
   m_rows = m_entries.size();
   if( m_rows <= 1 )
      return;
   if( m_selected >= 0 && m_selected < m_entries.size() )
      name = m_entries[ m_selected ]->name;
   gSSIrcSortInc    = m_sortInc;
   gSSIrcSortColumn = m_sortColumn;
   m_qsort( m_entries.address(), m_rows, sizeof( IRCServer * ), ircCompareEntries );
   setUpdate();
   if( name )
      selectByName( name );
}

// addIrcServerEntry: an empty name adds nothing; an empty port becomes "6667";
// an exact (case-insensitive) duplicate of both adds nothing; else copy both,
// push_back, and the sortEntries virtual.
//@WRITTEN 0x004c52bc GuiIRCServerFancyList::addEntry
void GuiIRCServerFancyList::addEntry( const char *in_name, const char *in_port )
{
   if( !in_name || !*in_name )
      return;
   if( !in_port || !*in_port )
      in_port = "6667";
   for( Int32 i = 0; i < m_entries.size(); i++ )
      if( !stricmp( m_entries[ i ]->name, in_name ) && !stricmp( m_entries[ i ]->port, in_port ) )
         return;
   IRCServer *e = new IRCServer;
   e->name = strnew( in_name );
   e->port = strnew( in_port );
   m_entries.push_back( e );
   sortEntries();
}

// selectEntryByName: first case-insensitive name match becomes the selection.
//@WRITTEN 0x004c53fc GuiIRCServerFancyList::selectByName
void GuiIRCServerFancyList::selectByName( const char *in_name )
{
   if( !in_name || !*in_name )
      return;
   for( Int32 i = 0; i < m_entries.size(); i++ )
      if( !stricmp( in_name, m_entries[ i ]->name ) )
      {
         m_selected = i;
         return;
      }
}

//@WRITTEN 0x004c5444 GuiIRCServerFancyList::getSelected
GuiIRCServerFancyList::IRCServer *GuiIRCServerFancyList::getSelected()
{
   if( m_selected >= 0 && m_selected < m_entries.size() )
      return m_entries[ m_selected ];
   return NULL;
}

//@WRITTEN 0x004c5464 GuiIRCServerFancyList::getSelectedIndex
Int32 GuiIRCServerFancyList::getSelectedIndex()
{
   return m_selected;
}

// setSelectedIndex: -1 <= index < count stores it, and a non-negative selection
// then calls the selection-changed notify virtual (the original list's; not carried by this class).
//@WRITTEN 0x004c546c GuiIRCServerFancyList::setSelectedIndex
void GuiIRCServerFancyList::setSelectedIndex( Int32 in_index )
{
   if( in_index >= -1 && in_index < m_entries.size() )
   {
      m_selected = in_index;
      if( m_selected >= 0 )
         onAction();
   }
}

//@WRITTEN 0x004c5490 GuiIRCServerFancyList::getEntryAt
GuiIRCServerFancyList::IRCServer *GuiIRCServerFancyList::getEntryAt( Int32 in_index )
{
   if( in_index >= 0 && in_index < m_entries.size() )
      return m_entries[ in_index ];
   return NULL;
}

// drawEntry.  Column 0 is the server name (the arrow in front of the selected row), column 1 the port; the font is the
// selected one for the selected row of an active list, the inactive one otherwise.  GuiFancyList::drawEntry follows.
//@WRITTEN 0x004c54ac GuiIRCServerFancyList::drawEntry
void GuiIRCServerFancyList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   Resource<GFXFont> font;

   if( row >= 0 && row < m_entries.size() )
   {
      Point2I pt( offset.x + 4, offset.y );

      if( active )
      {
         if( row == m_selected )
            font = m_selectedFont;
         else
            font = m_rowFont;
      }
      else
         font = m_inactiveFont;

      switch( m_columns[ column ].index )
      {
         case 0:
            if( m_entries[ row ]->name )
            {
               if( row == m_selected )
               {
                  Point2I arrow( pt.x, ( ( m_rowHeight - m_arrowBitmap->height ) >> 1 ) + pt.y + 1 );
                  sfc->drawBitmap2d( m_arrowBitmap, &arrow );
               }
               pt.x += m_arrowBitmap->width + 5;
               sfc->drawText_p( font, &pt, m_entries[ row ]->name );
            }
            break;
         case 1:
            if( m_entries[ row ]->port )
               sfc->drawText_p( font, &pt, m_entries[ row ]->port );
            break;
      }
   }
   Parent::drawEntry( sfc, column, offset, row );
}

//@WRITTEN 0x004c56bc GuiIRCServerFancyList::getEntryCount
Int32 GuiIRCServerFancyList::getEntryCount()
{
   return m_entries.size();
}

// removeSelectedEntry: free the selected record's two strings and the record, close
// the gap (memmove), count-- when positive, selection = -1, then the sortEntries virtual.
//@WRITTEN 0x004c56c4 GuiIRCServerFancyList::removeSelectedEntry
void GuiIRCServerFancyList::removeSelectedEntry()
{
   if( m_selected < 0 || m_selected >= m_entries.size() )
      return;
   delete [] m_entries[ m_selected ]->name;
   delete [] m_entries[ m_selected ]->port;
   delete m_entries[ m_selected ];
   m_entries.erase( m_selected );
   m_selected = -1;
   sortEntries();
}

// onListNavigationKey.  The base's key handling, then the selection-changed notify (onAction virtual).
//@WRITTEN 0x004c5778 GuiIRCServerFancyList::onKeyDown
void GuiIRCServerFancyList::onKeyDown( const Event &event )
{
   Parent::onKeyDown( event );
   onAction();
}

// Unless $Gui::NoAutoCreate is set, the IRC server list is made, tagged 0x2316a and handed to the scroll list.
//@WRITTEN 0x004c5790 SimGui::GuiIRCServerScrollList::onWake
void GuiIRCServerScrollList::onWake()
{
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      GuiIRCServerFancyList *list = new GuiIRCServerFancyList;
      manager->addObject( list );
      list->setTag( IDOPT_CHT_LST_SERVERS );
      list->setMessage( IDOPT_CHT_LST_SERVERS );
      replaceChildObject( list );
   }
}
}
