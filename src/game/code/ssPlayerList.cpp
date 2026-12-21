//
// ssPlayerList.cpp -- SimGui::GuiPlayerList and its scroll wrapper (the first of the three list modules of the Join screen).  See ssServerPhoneLists.h.
//
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "ssServerPhoneLists.h"
#include "console.h"
#include "ssVehicleDefClasses.h"
#include <grdFile.h>

// The list's columns by their header (m_columns[ n ].index and the sort column).
enum PlayerListColumn { PlayerColName = 0, PlayerColTeam, PlayerColVehicle };

static Int32       gPlayerSortColumn = 0;
static bool        gPlayerSortInc = true;
static SimManager *gPlayerSortManager = 0;

const char *maskToTagString( UInt8 mask, SimManager * );

// The player list's qsort callback: name, team mask, or the vehicle's display name; ties fall to the name.
//@WRITTEN 0x004e6430 comparePlayerListEntries
static int __cdecl comparePlayerListEntries( const void *pa, const void *pb )
{
   const ESCSDelegate::GameInfo::PlayerInfo *a = (const ESCSDelegate::GameInfo::PlayerInfo *) pa;
   const ESCSDelegate::GameInfo::PlayerInfo *b = (const ESCSDelegate::GameInfo::PlayerInfo *) pb;
   bool tie = false;
   bool less = true;
   int r;

   switch( gPlayerSortColumn )
   {
      case PlayerColName:
         r = stricmp( a->name, b->name );
         if( r == 0 )
            tie = true;
         else
            less = r < 0;
         break;
      case PlayerColTeam:
         if( a->mask == b->mask )
            tie = true;
         else
            less = a->mask < b->mask;
         break;
      case PlayerColVehicle:
      {
         VehicleDefinition *da = ssVehicleDefRecord( a->vehicle );
         VehicleDefinition *db = ssVehicleDefRecord( b->vehicle );
         const char *sa = 0;
         const char *sb = 0;
         if( da )
            sa = SimTagDictionary::getString( gPlayerSortManager, da->displayNameTag );
         if( db )
            sb = SimTagDictionary::getString( gPlayerSortManager, db->displayNameTag );
         if( sa == sb )
            tie = true;
         else if( !sa )
            less = true;
         else if( !sb )
            less = false;
         else
         {
            r = stricmp( sa, sb );
            if( r == 0 )
               tie = true;
            else
               less = r < 0;
         }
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
      return gPlayerSortInc ? -1 : 1;
   return gPlayerSortInc ? 1 : -1;
}

namespace SimGui
{


// Three columns, the same fixed cells and fonts as the others, and no source yet.
//@WRITTEN 0x004e658c SimGui::GuiPlayerList::GuiPlayerList
GuiPlayerList::GuiPlayerList()
{
   m_numColumns = 3;
   m_fixed.set( 1, 0 );
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   m_rows = 0;
   m_prefPrefix = "$client::GFLPlayerList";
   tag = IDJNM_FLT_PLAYER_LIST;
   m_sortInc = false;
   m_source = 0;
}

// GuiFancyList::onAdd, the name / team / vehicle columns, the saved sort, then the list is pointed at
// the Join delegate's selected server.
//@WRITTEN 0x004e6604 SimGui::GuiPlayerList::onAdd
bool GuiPlayerList::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   Int32 col = 0;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_PLAYER_NAME ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerList0", 0x9b ) );
   m_columns[ col ].index = PlayerColName;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_TEAM ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerList1", 0x32 ) );
   m_columns[ col ].index = PlayerColTeam;
   col++;
   strcpy( m_columns[ col ].name, SimTagDictionary::getString( manager, IDSTR_L_VEHICLE ) );
   setColumnRange( col, 0x1e, 300 );
   setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerList2", 0x50 ) );
   m_columns[ col ].index = PlayerColVehicle;
   col++;
   m_numColumns = col;

   m_sortColumn = Console->getIntVariable( "$client::GFLPlayerListSort", 0 );
   if( m_sortColumn >= m_numColumns )
      m_sortColumn = 0;
   m_sortInc = Console->getBoolVariable( "$client::GFLPlayerListSortInc", true );
   sortEntries();
   loadColumnOrder();
   JoinDelegateSelectedView *join = (JoinDelegateSelectedView *) manager->findObject( JoinDelegateId );
   setPlayerListSourceAndSyncColumn( &join->selected );
   return true;
}

// Points the list at a record, re-sorts, and takes its player count as the row count.
//@WRITTEN 0x004e6830 SimGui::GuiPlayerList::setPlayerListSourceAndSyncColumn
void GuiPlayerList::setPlayerListSourceAndSyncColumn( ESCSDelegate::GameInfo *rec )
{
   m_source = rec;
   sortEntries();
   if( m_source )
      m_rows = m_source->players.size();
}

//@WRITTEN 0x004e685c SimGui::GuiPlayerList::sortEntries
void GuiPlayerList::sortEntries()
{
   if( m_source )
   {
      gPlayerSortColumn = m_sortColumn;
      gPlayerSortInc = m_sortInc;
      gPlayerSortManager = manager;
      if( m_source->players.size() > 1 )
         m_qsort( m_source->players.address(), m_source->players.size(), sizeof( ESCSDelegate::GameInfo::PlayerInfo ), comparePlayerListEntries );
   }
}

//@WRITTEN 0x004e68ac SimGui::GuiPlayerList::onPreRender
void GuiPlayerList::onPreRender()
{
}

// Column 0 the player's name, 1 the team, 2 the vehicle's display name.
//@WRITTEN 0x004e68b0 SimGui::GuiPlayerList::drawEntry
void GuiPlayerList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   if( m_source )
   {
      Resource<GFXFont> &fontRes = row == m_selected ? hFontHL : hFontDisabled;
      GFXFont *font = fontRes;
      bool drawText = true;
      const char *text = 0;
      Int32 xoff = 0;

      switch( m_columns[ column ].index )
      {
         case PlayerColName:
            text = m_source->players[ row ].name;
            break;
         case PlayerColTeam:
         {
            if( m_source->players[ row ].mask > 0 && m_source->players[ row ].mask <= 8 )
               text = maskToTagString( m_source->players[ row ].mask, manager );
            break;
         }
         case PlayerColVehicle:
         {
            VehicleDefinition *def = ssVehicleDefRecord( m_source->players[ row ].vehicle );
            if( def )
               text = SimTagDictionary::getString( manager, def->displayNameTag );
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
}

// Unless $Gui::NoAutoCreate is set, the player list is made and handed to the scroll list.
//@WRITTEN 0x004e6a50 SimGui::GuiPlayerScrollList::onWake
void GuiPlayerScrollList::onWake()
{
   if( !Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
   {
      GuiPlayerList *list = new GuiPlayerList;
      manager->addObject( list );
      replaceChildObject( list );
   }
}
}
