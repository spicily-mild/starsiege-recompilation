//
// ssServerList.cpp -- SimGui::GuiServerList and its scroll wrapper (the second list module).  See ssServerPhoneLists.h.
//
#include "ssServerPhoneLists.h"
#include <string.h>
#include <stdio.h>
#include <simResource.h>
#include "console.h"
#include "tagDictionary.h"
#include <g_font.h>
#include <g_bitmap.h>
#include <m_qsort.h>
#include "ssVehicleDefClasses.h"
#include "ssTags.h"
#include <grdFile.h>

// The columns, by the id the header carries; the sort callback and drawEntry switch on it.
enum ServerListColumn
{
   ServerColName = 0, ServerColPing, ServerColVersion, ServerColAddress, ServerColGameType,
   ServerColCpuSpeed, ServerColPlayers, ServerColMission, ServerColStatus, ServerColSave
};

// The comparator's two globals: the sort sets them, qsort's callback reads them.
static Int32 gServerSortColumn = 0;
static bool  gServerSortInc = true;

// The server list's qsort callback: the sort column picks the key, ties fall to the name, and the result is flipped when the sort is not ascending.
// The status rank of case 8 is written out for each record, as drawEntry's case 8 is (an inline returning it, as a ternary chain or as returns or a
// local, compiles to other code).
//@WRITTEN 0x004e6af0 compareServerListEntries
static int __cdecl compareServerListEntries( const void *pa, const void *pb )
{
   bool less = true;
   ESCSDelegate::GameInfo *a = *(ESCSDelegate::GameInfo **) pa;
   ESCSDelegate::GameInfo *b = *(ESCSDelegate::GameInfo **) pb;
   bool done = false;
   bool tie = false;
   int r;

   if( gServerSortColumn > 3 && gServerSortColumn < 8 )
   {
      if( !a->hasInfo && !b->hasInfo )
      {
         r = stricmp( a->name, b->name );
         if( r == 0 )
            tie = true;
         else
            less = r < 0;
         done = true;
      }
      else
      {
         if( !a->hasInfo )
            return 1;
         if( !b->hasInfo )
            return -1;
      }
   }
   if( !done )
   {
      if( gServerSortColumn != 0 && gServerSortColumn < 8 && gServerSortColumn != 3 )
      {
         if( !a->responded && !b->responded )
         {
            r = stricmp( a->name, b->name );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
            done = true;
         }
         else
         {
            if( !a->responded )
               return 1;
            if( !b->responded )
               return -1;
         }
      }
   }
   if( !done )
   {
      if( gServerSortColumn > 3 && gServerSortColumn < 8 && gServerSortColumn != 6 )
      {
         if( a->pingOnly && a->pingOnly )      // the original test reads a's flag twice
         {
            r = stricmp( a->name, b->name );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
            done = true;
         }
         else
         {
            if( a->pingOnly )
               return 1;
            if( b->pingOnly )
               return -1;
         }
      }
   }
   if( !done )
   {
      switch( gServerSortColumn )
      {
         case ServerColName:
            r = stricmp( a->name, b->name );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
            break;
         case ServerColPing:
            if( b->version == a->version )
               tie = true;
            else
               less = a->version < b->version;
            break;
         case ServerColVersion:
            r = stricmp( a->hostName, b->hostName );
            if( r == 0 )
            {
               less = a->getVersionNumber() < b->getVersionNumber();
               if( a->getVersionNumber() == b->getVersionNumber() )
                  tie = true;
            }
            else
               less = r < 0;
            break;
         case ServerColAddress:
            r = stricmp( a->address, b->address );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
            break;
         case ServerColGameType:
            if( b->gameType == a->gameType )
               tie = true;
            else
               less = a->gameType < b->gameType;
            break;
         case ServerColCpuSpeed:
            if( b->cpuClass == a->cpuClass )
               tie = true;
            else
               less = a->cpuClass < b->cpuClass;
            break;
         case ServerColPlayers:
            if( b->playerCount == a->playerCount )
               tie = true;
            else
               less = a->playerCount < b->playerCount;
            break;
         case ServerColMission:
            r = stricmp( a->missionName, b->missionName );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
            break;
         case ServerColStatus:
         {
            int ra, rb;
            if( a->pinged || a->pingOnly )
            {
               if( a->pingOnly && !a->hasInfo )
                  ra = 1;
               else
                  ra = 3;
            }
            else if( a->pingTimedOut )
               ra = 4;
            else if( !a->responded )
               ra = 2;
            else if( a->allowsDropIn() )
               ra = 5;
            else
               ra = 6;
            if( b->pinged || b->pingOnly )
            {
               if( b->pingOnly && !b->hasInfo )
                  rb = 1;
               else
                  rb = 3;
            }
            else if( b->pingTimedOut )
               rb = 4;
            else if( !b->responded )
               rb = 2;
            else if( b->allowsDropIn() )
               rb = 5;
            else
               rb = 6;
            tie = ra == rb;
            if( !tie )
               less = ra < rb;
            break;
         }
         case ServerColSave:
            tie = b->favorite == a->favorite;
            if( !tie )
               less = !b->favorite;
            break;
      }
   }
   if( tie )
   {
      r = stricmp( a->name, b->name );
      if( r == 0 )
         return 0;
      less = r < 0;
   }
   if( less )
      return gServerSortInc ? -1 : 1;
   return gServerSortInc ? 1 : -1;
}

namespace SimGui
{

// The vector instance.
template class Vector< ESCSDelegate::GameInfo * >;

//=============================================================================================================================
// GuiServerList --, constructor, destructor (the implicit one: it unlocks the eight cells and the base's).
//=============================================================================================================================

// GuiFancyList's constructor, the two vtables, the cells cleared, the record vector (block size 5), then the changed stores.
//@WRITTEN 0x004e6f7c SimGui::GuiServerList::GuiServerList
GuiServerList::GuiServerList()
 : records( 5 )
{
   m_numColumns = 10;
   m_fixed.set( 1, 0 );
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   tag = IDJNM_FLT_SERVER_LIST;
   m_rows = 0;
   m_prefPrefix = "$client::GFLServerList";
   m_selectedAddress = 0;
   m_sortInc = false;
}

// GuiFancyList::onAdd, the row bitmaps and font, then the ten columns (title, range 30..300, saved
// width, the column's id), the saved sort, and a first sort.
//@WRITTEN 0x004e7050 SimGui::GuiServerList::onAdd
bool GuiServerList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_arrowBitmap = SimResource::loadByTag( manager, IDBMP_LIST_ARROW, true );
   m_arrowBitmap->attribute |= BMA_TRANSPARENT;
   m_passLockBitmap = SimResource::loadByTag( manager, IDBMP_PASSLOCK, true );
   m_passLockBitmap->attribute |= BMA_TRANSPARENT;
   m_wonBitmap = SimResource::loadByTag( manager, IDBMP_ICON_WON, true );
   m_wonBitmap->attribute |= BMA_TRANSPARENT;
   m_checkOnBitmap = SimResource::loadByTag( manager, IDBMP_SL_CHECK_ON, true );
   m_checkOnBitmap->attribute |= BMA_TRANSPARENT;
   m_checkOffBitmap = SimResource::loadByTag( manager, IDBMP_SL_CHECK_OFF, true );
   m_checkOffBitmap->attribute |= BMA_TRANSPARENT;
   m_dynamixBitmap = SimResource::loadByTag( manager, IDBMP_ICON_DYNAMIX, true );
   m_dynamixBitmap->attribute |= BMA_TRANSPARENT;
   m_dedicatedBitmap = SimResource::loadByTag( manager, IDBMP_DEDICATED, true );
   m_dedicatedBitmap->attribute |= BMA_TRANSPARENT;
   m_noInfoFont = SimResource::loadByTag( manager, IDFNT_LUCIDA_9_5, true );

   Int32 col = 0;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_NAME ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList0", 0x91 ) );
   m_columns[ col ].index = ServerColName;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_PING ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList1", 0x3c ) );
   m_columns[ col ].index = ServerColPing;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_PLAYERS ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList6", 0x50 ) );
   m_columns[ col ].index = ServerColPlayers;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_MISSION ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList7", 0x82 ) );
   m_columns[ col ].index = ServerColMission;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_STATUS ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList8", 0x50 ) );
   m_columns[ col ].index = ServerColStatus;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_GAME_TYPE ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList4", 0x64 ) );
   m_columns[ col ].index = ServerColGameType;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_CPU_SPEED ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList5", 0x50 ) );
   m_columns[ col ].index = ServerColCpuSpeed;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_SAVE ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList9", 0x3c ) );
   m_columns[ col ].index = ServerColSave;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_VERSION ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList2", 0x5a ) );
   m_columns[ col ].index = ServerColVersion;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_ADDRESS ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLServerList3", 0xc8 ) );
   m_columns[ col ].index = ServerColAddress;
   col++;
   m_numColumns = col;

   m_sortColumn = Console->getIntVariable( "$client::GFLServerListSort", 0 );
   if( m_sortColumn >= m_numColumns )
      m_sortColumn = 0;
   m_sortInc = Console->getBoolVariable( "$client::GFLServerListSortInc", true );
   sortEntries();
   loadColumnOrder();
   return true;
}

// A click in the favourite column (id 9) flips that row's favourite flag.
//@WRITTEN 0x004e77d4 SimGui::GuiServerList::onCellClicked
void GuiServerList::onCellClicked( Int32 row, Int32 col )
{
   if( m_columns[ col ].index == ServerColSave )
   {
      records[ row ]->favorite = !records[ row ]->favorite;
      setUpdate();
   }
}

// GuiFancyList::setSelected, then the kept address is replaced by a copy of the selected row's.
//@WRITTEN 0x004e7814 SimGui::GuiServerList::setSelected
void GuiServerList::setSelected( Int32 row )
{
   Parent::setSelected( row );
   delete [] m_selectedAddress;
   m_selectedAddress = 0;
   Int32 sel = m_selected;
   if( sel >= 0 && sel < m_rows )
      m_selectedAddress = strnew( records[ sel ]->address );
}

// Selects the row whose address is the kept copy; with no such row nothing is selected and the copy is dropped.
//@WRITTEN 0x004e7898 SimGui::GuiServerList::findServerListEntryByName
void GuiServerList::findServerListEntryByName()
{
   bool found = false;
   if( m_selectedAddress )
   {
      for( int i = 0; i < records.size(); i++ )
      {
         if( strcmp( m_selectedAddress, records[ i ]->address ) == 0 )
         {
            m_selected = i;
            found = true;
            break;
         }
      }
   }
   if( !found )
   {
      m_selected = -1;
      delete [] m_selectedAddress;
      m_selectedAddress = 0;
   }
}

// Builds a record for a name/address pair of the address book and adds it to the list.
//@WRITTEN 0x004e791c SimGui::GuiServerList::buildServerListEntryRecord
void GuiServerList::buildServerListEntryRecord( const char *name, const char *address, bool flag )
{
   ESCSDelegate::GameInfo rec;
   rec.name[ 0 ] = 0;
   if( name )
   {
      strncpy( rec.name, name, 0x16 );
      rec.name[ 21 ] = 0;
   }
   strncpy( rec.address, address, 0x28 );
   rec.address[ 39 ] = 0;
   rec.hostName[ 0 ] = 0;
   rec.responded = false;
   rec.hasInfo = true;
   rec.favorite = flag;
   rec.version = 0x1869f;
   rec.serverFlags = 0;
   addServerRecord( &rec );
}

// Adds a copy of the record, or replaces the row that has the same address (keeping that row's flag), then re-sorts.
//@WRITTEN 0x004e7a54 SimGui::GuiServerList::addServerRecord
void GuiServerList::addServerRecord( ESCSDelegate::GameInfo *rec )
{
   bool found = false;
   rec->name[ 21 ] = 0;
   rec->address[ 39 ] = 0;
   ESCSDelegate::GameInfo *copy = new ESCSDelegate::GameInfo;
   *copy = *rec;
   for( int i = 0; i < records.size(); i++ )
   {
      if( strcmp( rec->address, records[ i ]->address ) == 0 )
      {
         copy->favorite = records[ i ]->favorite;
         delete records[ i ];
         records[ i ] = copy;
         found = true;
         break;
      }
   }
   if( !found )
      records.push_back( copy );
   sortEntries();
}

//@WRITTEN 0x004e7d48 SimGui::GuiServerList::removeServerListEntryByName
void GuiServerList::removeServerListEntryByName( const char *address )
{
   for( int i = 0; i < records.size(); i++ )
   {
      if( strcmp( address, records[ i ]->address ) == 0 )
      {
         int next;
         if( i + 1 < records.size() )
            next = i + 1;
         else
            next = i - 1;
         setSelected( next );
         delete records[ i ];
         records.erase( i );
         sortEntries();
         break;
      }
   }
}

//@WRITTEN 0x004e7e1c SimGui::GuiServerList::freeServerListEntries
void GuiServerList::freeServerListEntries()
{
   m_rows = 0;
   for( int i = 0; i < records.size(); i++ )
      delete records[ i ];
   records.clear();
   delete [] m_selectedAddress;
   m_selectedAddress = 0;
}

// Rows = records, the two comparator globals, a sort when there is more than one, then the selection follows its address.
//@WRITTEN 0x004e7e80 SimGui::GuiServerList::sortEntries
void GuiServerList::sortEntries()
{
   m_rows = records.size();
   gServerSortColumn = m_sortColumn;
   gServerSortInc = m_sortInc;
   if( records.size() > 1 )
      m_qsort( records.address(), records.size(), sizeof( ESCSDelegate::GameInfo * ), compareServerListEntries );
   findServerListEntryByName();
   setUpdate();
}

// One cell of a row.  A row with server info is drawn in the highlight font when selected and in the disabled font otherwise; a row
// without any in the cell font m_noInfoFont.  Column ids: 0 the flag icons and the name, 1 the ping icon and its number, 2 the version, 3 the address,
// 4..7 the game info (cleared of the rest when the server did not answer), 8 the status text, 9 the favourite star.
//@WRITTEN 0x004e7edc SimGui::GuiServerList::drawEntry
void GuiServerList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   ESCSDelegate::GameInfo *rec = records[ row ];
   Resource<GFXFont> &fontRes = rec->hasInfo ? ( row == m_selected ? hFontHL : hFontDisabled ) : m_noInfoFont;
   GFXFont *font = fontRes;
   bool drawText = true;
   const char *text = 0;
   Int32 xoff = 0;
   char buf[ 128 ];
   char num[ 100 ];                                       // case 2's "%02d"

   switch( m_columns[ column ].index )
   {
      case ServerColName:
      {
         Point2I pt( offset.x + 4, ( ( m_rowHeight - m_arrowBitmap->height ) >> 1 ) + offset.y );
         if( row == m_selected )
            sfc->drawBitmap2d( m_arrowBitmap, &pt );
         xoff += m_arrowBitmap->width + 3;
         if( rec->isPassworded() )
         {
            pt.x = offset.x + xoff + 4;
            pt.y = ( ( m_rowHeight - m_passLockBitmap->height ) >> 1 ) + offset.y;
            sfc->drawBitmap2d( m_passLockBitmap, &pt );
            xoff += m_passLockBitmap->width + 3;
         }
         if( rec->isDedicated() )
         {
            pt.x = offset.x + xoff + 4;
            pt.y = ( ( m_rowHeight - m_dedicatedBitmap->height ) >> 1 ) + offset.y;
            sfc->drawBitmap2d( m_dedicatedBitmap, &pt );
            xoff += m_dedicatedBitmap->width + 3;
         }
         if( rec->isWonnet() )
         {
            pt.x = offset.x + xoff + 4;
            pt.y = ( ( m_rowHeight - m_wonBitmap->height ) >> 1 ) + offset.y;
            sfc->drawBitmap2d( m_wonBitmap, &pt );
            xoff += m_wonBitmap->width + 3;
         }
         if( rec->isDynamix() )
         {
            pt.x = offset.x + xoff + 4;
            pt.y = ( ( m_rowHeight - m_dynamixBitmap->height ) >> 1 ) + offset.y;
            sfc->drawBitmap2d( m_dynamixBitmap, &pt );
            xoff += m_dynamixBitmap->width + 3;
         }
         text = rec->name;
         break;
      }
      case ServerColPing:
         if( rec->responded )
         {
            Resource<GFXBitmap> bmp;
            Point2I pt( offset.x + 4, ( ( m_rowHeight - m_arrowBitmap->height ) >> 1 ) + offset.y );
            sprintf( buf, "%d", rec->version );
            text = buf;
            Int32 tag;                                     // the version stays in a register, three constants
            if( rec->version > 300 )
               tag = IDBMP_PING_RED;
            else if( rec->version > 100 )
               tag = IDBMP_PING_YELLOW;
            else
               tag = IDBMP_PING_GREEN;
            bmp = SimResource::loadByTag( manager, tag, true );
            pt.x = offset.x + xoff + 4;
            pt.y = ( ( m_rowHeight - bmp->height ) >> 1 ) + offset.y + 1;
            sfc->drawBitmap2d( bmp, &pt );
            xoff += bmp->width + 8;
         }
         break;
      case ServerColVersion:
         if( rec->responded )
         {
            strcpy( buf, rec->hostName );
            Int32 ver = ( rec->serverFlags >> 24 ) & 0xff;
            sprintf( num, "%02d", ver );
            buf[ 7 ] = num[ 0 ];
            buf[ 8 ] = num[ 1 ];
            buf[ 10 ] = 0;
            text = buf;
         }
         break;
      case ServerColAddress:
         text = rec->address;
         break;
      case ServerColStatus:
         if( rec->pinged || rec->pingOnly )
         {
            if( rec->pingOnly && !rec->hasInfo )
               text = SimTagDictionary::getString( manager, IDSTR_WRONG_VERSION );
            else
               text = SimTagDictionary::getString( manager, IDSTR_JNM_BEING_QUERIED );
         }
         else if( rec->pingTimedOut )
            text = SimTagDictionary::getString( manager, IDSTR_JNM_TIMED_OUT );
         else if( !rec->responded )
            text = "???";
         else if( rec->allowsDropIn() )
            text = SimTagDictionary::getString( manager, IDSTR_ST_DROP_IN_PROGRESS );
         else
            text = SimTagDictionary::getString( manager, rec->isMissionStarted() ? IDSTR_ST_SIMULTANEOUS_DROP_CLOSED : IDSTR_ST_SIMULTANEOUS_DROP_OPEN );
         break;
      case ServerColSave:
      {
         Point2I pt( offset.x + 4, ( ( m_rowHeight - m_checkOnBitmap->height ) >> 1 ) + offset.y );
         sfc->drawBitmap2d( rec->favorite ? m_checkOnBitmap : m_checkOffBitmap, &pt );
         break;
      }
   }
   if( rec->hasInfo && rec->responded )
   {
      switch( m_columns[ column ].index )
      {
         case ServerColGameType:
            if( !rec->pingOnly )
               text = SimTagDictionary::getString( manager, rec->gameType == 2 ? IDSTR_TEAM_PLAY : IDSTR_DEATH_MATCH );
            break;
         case ServerColCpuSpeed:
            if( !rec->pingOnly )
            {
               sprintf( buf, "%d", rec->cpuClass );
               text = buf;
            }
            break;
         case ServerColPlayers:
            sprintf( buf, "%d/%d", rec->playerCount, rec->maxPlayers );
            text = buf;
            break;
         case ServerColMission:
            if( !rec->pingOnly )
               text = rec->missionName;
            break;
      }
   }
   if( drawText && text && *text )
   {
      Point2I pt( xoff + 4, ( ( m_rowHeight - font->getHeight() ) >> 1 ) - 3 );
      pt.x += offset.x;
      pt.y += offset.y;
      sfc->drawText_p( font, &pt, text );
   }
   Parent::drawEntry( sfc, column, offset, row );
}


//@WRITTEN 0x004e8660 SimGui::GuiServerScrollList::onWake
void GuiServerScrollList::onWake()
{
   GuiServerList *list = new GuiServerList;
   manager->addObject( list );
   replaceChildObject( list );
}
}
