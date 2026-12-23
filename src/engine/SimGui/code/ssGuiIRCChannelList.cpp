#include <weaponArray.h>
#include "ssGuiIRCDialogs.h"
#include "ssInputBindList.h"
#include "ssGuiScrollWrappers.h"

namespace SimGui
{
enum
{
   IDIRJ_COLUMN_NAME    = 0,
   IDIRJ_COLUMN_TOPIC   = 1,
   IDIRJ_NAME_WIDTH     = 0x96,       // the default widths of the two columns
   IDIRJ_TOPIC_WIDTH    = 0x118,
   IDIRJ_LIST_ROW_PAD   = 5          // gap between the arrow and the name
};

// The comparator's view of the list being sorted.
static bool  gIrcChannelSortInc = false;

static Int32 gIrcChannelSortColumn;

// Orders two channel pointers by the name (sort column 0) or the topic, a missing string first; the answer is flipped when the
// ascending flag reads false.
//@WRITTEN 0x004c1f48 SimGui::compareIrcChannels
static int __cdecl compareIrcChannels( const void *a, const void *b )
{
   GuiIRCChannelFancyList::Channel *left = *(GuiIRCChannelFancyList::Channel * const *) a;
   GuiIRCChannelFancyList::Channel *right = *(GuiIRCChannelFancyList::Channel * const *) b;
   const char *leftText;
   const char *rightText;
   Int32 order;

   if( gIrcChannelSortColumn == IDIRJ_COLUMN_NAME )
   {
      leftText = left->name;
      rightText = right->name;
   }
   else
   {
      leftText = left->topic;
      rightText = right->topic;
   }
   if( !leftText )
      order = -1;
   else if( !rightText )
      order = 1;
   else
      order = strcmp( leftText, rightText );
   return gIrcChannelSortInc ? 0 - order : order;
}

// Two columns, 16-pixel rows, the three fonts, the "$client::IRCChannelList" preference prefix.
//@WRITTEN 0x004c1fc0 SimGui::GuiIRCChannelFancyList::GuiIRCChannelFancyList
GuiIRCChannelFancyList::GuiIRCChannelFancyList()
{
   m_numColumns = 2;
   fontNameTag = IDFNT_LUCIDA_8_3;
   fontNameTagHL = IDFNT_LUCIDA_8_3;
   fontNameTagDisabled = IDFNT_LUCIDA_8_3;
   m_rows = 0;
   m_rowHeight = 0x10;
   m_sortInc = false;
   m_sortColumn = 0;
   m_prefPrefix = "$client::IRCChannelList";
   m_fixed.set( 0, 0 );
}

// The three fonts and the arrow are unlocked, the two channel vectors run their destructors (the channels themselves are not
// freed here: onRemove did that), then GuiFancyList's cells and Control's.
//@WRITTEN 0x004c2084 SimGui::GuiIRCChannelFancyList::~GuiIRCChannelFancyList
GuiIRCChannelFancyList::~GuiIRCChannelFancyList()
{
}

// GuiFancyList::onAdd, the NAME and topic columns (range 50..300 and 50..700, the saved widths),
// the saved sort, a first sort, then the arrow and the three fonts.
//@WRITTEN 0x004c21dc SimGui::GuiIRCChannelFancyList::onAdd
bool GuiIRCChannelFancyList::onAdd()
{
   if( Parent::onAdd() )
   {
      strcpy( m_columns[ IDIRJ_COLUMN_NAME ].name, SimTagDictionary::getString( manager, IDSTR_NAME_NO_COLON ) );
      setColumnRange( IDIRJ_COLUMN_NAME, 0x32, 300 );
      setColumnWidth( IDIRJ_COLUMN_NAME, Console->getIntVariable( "$client::IRCChannelList0", IDIRJ_NAME_WIDTH ) );
      m_columns[ IDIRJ_COLUMN_NAME ].index = IDIRJ_COLUMN_NAME;
      strcpy( m_columns[ IDIRJ_COLUMN_TOPIC ].name, SimTagDictionary::getString( manager, IDSTR_TOPIC ) );
      setColumnRange( IDIRJ_COLUMN_TOPIC, 0x32, 0x2bc );
      setColumnWidth( IDIRJ_COLUMN_TOPIC, Console->getIntVariable( "$client::IRCChannelList1", IDIRJ_TOPIC_WIDTH ) );
      m_columns[ IDIRJ_COLUMN_TOPIC ].index = IDIRJ_COLUMN_TOPIC;

      m_sortColumn = Console->getIntVariable( "$client::IRCChannelListSort", 0 );
      if( m_sortColumn > 1 )
         m_sortColumn = 0;
      m_sortInc = Console->getBoolVariable( "$client::IRCChannelListSortInc", true );
      sortEntries();

      m_arrowBitmap = SimResource::loadByTag( manager, IDBMP_LIST_ARROW, true );
      m_rowFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_2, true );
      m_selectedFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_1, true );
      m_inactiveFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_8_5, true );
      return true;
   }
   return false;
}

// Frees every channel and empties both lists.
//@WRITTEN 0x004c23d8 SimGui::GuiIRCChannelFancyList::clearChannels
void GuiIRCChannelFancyList::clearChannels()
{
   for( Int32 i = 0; i < m_channels.size(); i++ )
      delete m_channels[ i ];
   m_channels.clear();
   m_shown.clear();
   m_rows = 0;
}

// The shown list is rebuilt from the channels whose upper-cased name contains the upper-cased filter (_strupr, not _strlwr)
// (every channel when the filter is empty), the row count follows, and the list sorts itself.
//@WRITTEN 0x004c2418 SimGui::GuiIRCChannelFancyList::showMatches
void GuiIRCChannelFancyList::showMatches( const char *filter )
{
   char upperFilter[ 256 ];
   char upperName[ 256 ];

   m_shown.clear();
   for( Int32 i = 0; i < m_channels.size(); i++ )
   {
      strcpy( upperFilter, filter );
      strcpy( upperName, m_channels[ i ]->name ? m_channels[ i ]->name : "" );
      strupr( upperFilter );
      strupr( upperName );
      if( !strlen( upperFilter ) || strstr( upperName, upperFilter ) )
         m_shown.push_back( m_channels[ i ] );
   }
   m_rows = m_shown.size();
   sortEntries();
}

// Frees the channels, the base class goes, and the client preferences are written out.
//@WRITTEN 0x004c254c SimGui::GuiIRCChannelFancyList::onRemove
void GuiIRCChannelFancyList::onRemove()
{
   clearChannels();
   Parent::onRemove();
   Console->evaluate( "export(\"$client::*\",\"playerPrefs.cs\");", false, 0, 0 );
}

// The row count is the shown count; with two or more channels the shown list is sorted on the saved column.
//@WRITTEN 0x004c2574 SimGui::GuiIRCChannelFancyList::sortEntries
void GuiIRCChannelFancyList::sortEntries()
{
   if( ( m_rows = m_shown.size() ) > 1 )
   {
      gIrcChannelSortInc = m_sortInc;
      gIrcChannelSortColumn = m_sortColumn;
      m_qsort( m_shown.address(), m_rows, sizeof( Channel * ), compareIrcChannels );
      setUpdate();
   }
}

// A channel the list already holds (same name, without case) is left alone; otherwise one is added (the strings are the caller's)
// and the list sorts itself.
//@WRITTEN 0x004c25c0 SimGui::GuiIRCChannelFancyList::addChannel
void GuiIRCChannelFancyList::addChannel( const char *name, const char *topic, bool /*fOwnsStrings*/ )
{
   for( Int32 i = 0; i < m_channels.size(); i++ )
   {
      if( m_channels[ i ]->name && !stricmp( m_channels[ i ]->name, name ) )
         return;
   }
   Channel *channel = new Channel;
   channel->name = name;
   channel->topic = topic;
   m_channels.push_back( channel );
   sortEntries();
}

// The name of the selected row's channel, or NULL.
//@WRITTEN 0x004c2654 SimGui::GuiIRCChannelFancyList::getSelectedChannel
const char *GuiIRCChannelFancyList::getSelectedChannel()
{
   if( m_selected >= 0 && m_selected < m_shown.size() )
      return m_shown[ m_selected ]->name;
   return 0;
}

// Column 0 is the channel's name (with the arrow in front of the selected row), column 1 its topic; the font is the
// selected one for the selected row of an active list, the inactive one otherwise.  GuiFancyList::drawEntry follows.
//@WRITTEN 0x004c2678 SimGui::GuiIRCChannelFancyList::drawEntry
void GuiIRCChannelFancyList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   Resource<GFXFont> font;

   if( row >= 0 && row < m_shown.size() )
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
         case IDIRJ_COLUMN_NAME:
            if( m_shown[ row ]->name )
            {
               if( row == m_selected )
               {
                  Point2I arrow( pt.x, ( ( m_rowHeight - m_arrowBitmap->height ) >> 1 ) + pt.y + 1 );
                  sfc->drawBitmap2d( m_arrowBitmap, &arrow );
               }
               pt.x += m_arrowBitmap->width + IDIRJ_LIST_ROW_PAD;
               sfc->drawText_p( font, &pt, m_shown[ row ]->name );
            }
            break;
         case IDIRJ_COLUMN_TOPIC:
            if( m_shown[ row ]->topic )
               sfc->drawText_p( font, &pt, m_shown[ row ]->topic );
            break;
      }
   }
   Parent::drawEntry( sfc, column, offset, row );
}

// Unless $Gui::NoAutoCreate is set, the IRC channel list is made, tagged 0x233cd and handed to the scroll list.
//@WRITTEN 0x004c2888 SimGui::GuiIRCChannelScrollList::onWake
void GuiIRCChannelScrollList::onWake()
{
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      GuiIRCChannelFancyList *list = new GuiIRCChannelFancyList;
      manager->addObject( list );
      list->setTag( IDIRJ_FLS_CHANNELS );
      list->setMessage( IDIRJ_FLS_CHANNELS );
      replaceChildObject( list );
   }
}

}
