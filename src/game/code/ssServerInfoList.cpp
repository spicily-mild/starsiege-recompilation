#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <ssPlayerRep.h>
#include <ssVehicleClass.h>
#include <ssConnectRequest.h>
#include <weaponArray.h>
#include <ssTeamRelation.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

static inline PlayerManager *getPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssTeamBalance.h>


#define SERVERLIST_COLUMN_MIN_WIDTH   0x1e     // every column's bounds
#define SERVERLIST_COLUMN_MAX_WIDTH   300
#define SERVERLIST_TEAM_COLUMN        7        // the team column's sort / preference id
enum ServerInfoColumn { InfoColStatus = 0, InfoColPlayer, InfoColSquad, InfoColVehicle, InfoColTechLevel, InfoColMass, InfoColCombatValue };   // the ids below SERVERLIST_TEAM_COLUMN
#define SERVERLIST_TEAM_FIRST_COLOR   0xe8     // the team swatch colours, by team bit
#define SERVERLIST_ROW_MARGIN         3
#define SERVERLIST_SWATCH_RIGHT       0x1e
#define SERVERLIST_TEXT_INDENT        4

// The sort being applied: sortEntries copies the list's, the comparator reads them.
static Int32 sServerSortColumn = 0;
static bool sServerSortInc = true;

namespace SimGui
{

// m_qsort's comparator for the player rows: by the sort column's key, ties by client id; the direction reverses the sense.
//@ 0x004fd180
static int __cdecl compareServerRows( const void *a, const void *b )
{
   const GuiServerInfoList::Row *left = (const GuiServerInfoList::Row *) a;
   const GuiServerInfoList::Row *right = (const GuiServerInfoList::Row *) b;
   bool equal = false;
   bool less = true;
   switch( sServerSortColumn )
   {
      case InfoColStatus:
         if( right->ready == left->ready )
            equal = true;
         else
            less = !left->ready;
         break;
      case InfoColPlayer:
      {
         int order = stricmp( left->name, right->name );
         if( order == 0 )
            equal = true;
         else
            less = order < 0;
         break;
      }
      case InfoColSquad:
      {
         int order = stricmp( left->squad, right->squad );
         if( order == 0 )
            equal = true;
         else
            less = order < 0;
         break;
      }
      case InfoColVehicle:
      {
         if( right->owned == left->owned )
            equal = true;
         else if( left->owned == 0 )
            less = true;
         else if( right->owned == 0 )
            less = false;
         else
         {
            int order = stricmp( left->owned, right->owned );
            if( order == 0 )
               equal = true;
            else
               less = order < 0;
         }
         break;
      }
      case InfoColTechLevel:
         if( right->techLevel == left->techLevel )
            equal = true;
         else
            less = left->techLevel < right->techLevel;
         break;
      case InfoColMass:
         if( left->mass == right->mass )
            equal = true;
         else
            less = left->mass < right->mass;
         break;
      case InfoColCombatValue:
         if( left->combatValue == right->combatValue )
            equal = true;
         else
            less = left->combatValue < right->combatValue;
         break;
      case SERVERLIST_TEAM_COLUMN:
         if( right->team == left->team )
            equal = true;
         else
            less = left->team < right->team;
         break;
   }
   if( equal )
      less = (UInt32) left->id < (UInt32) right->id;
   if( less )
      return sServerSortInc ? -1 : 1;
   return sServerSortInc ? 1 : -1;
}

// GuiFancyList's constructor, the two vtables, the row vector (block size 5), then the changed stores: eight
// columns, the fixed cells {2,1}, the highlight / disabled font tags, no rows, and the column-preference prefix.
//@WRITTEN 0x004fd370 GuiServerInfoList::GuiServerInfoList
GuiServerInfoList::GuiServerInfoList()
{
   m_numColumns = 8;
   m_fixed.set( 2, 1 );
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   m_rows = 0;
   m_prefPrefix = "$client::GFLServerInfo";
}

// The columns, each titled from the tag dictionary, 30..300 wide, its width and its sort / preference id from the console
// ($client::GFLServerInfo<id>): status, player, then team (only while teams are on) and squad, vehicle, tech level, mass, combat value.
// Then the saved sort, the sort itself and the saved column order.
//@ 0x004fd3e0
bool GuiServerInfoList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   strcpy( m_columns[ 0 ].name, SimTagDictionary::getString( manager, IDSTR_STATUS ) );
   setColumnRange( 0, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( 0, Console->getIntVariable( "$client::GFLServerInfo0", 0x4b ) );
   strcpy( m_columns[ 1 ].name, SimTagDictionary::getString( manager, IDSTR_LL_PLAYER ) );
   setColumnRange( 1, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( 1, Console->getIntVariable( "$client::GFLServerInfo1", 0xa0 ) );
   Int32 column = 2;
   if( gServerSettings.teamsEnabled )
   {
      strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_TEAM ) );
      setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
      setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo7", 0x3c ) );
      m_columns[ column ].index = SERVERLIST_TEAM_COLUMN;
      column++;
   }
   strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_SQUAD ) );
   setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo2", 0xa0 ) );
   m_columns[ column ].index = InfoColSquad;
   column++;
   strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_VEHICLE ) );
   setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo3", 0xa0 ) );
   m_columns[ column ].index = InfoColVehicle;
   column++;
   strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_TECH_LEVEL ) );
   setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo4", 0x78 ) );
   m_columns[ column ].index = InfoColTechLevel;
   column++;
   strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_MASS ) );
   setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo5", 100 ) );
   m_columns[ column ].index = InfoColMass;
   column++;
   strcpy( m_columns[ column ].name, SimTagDictionary::getString( manager, IDSTR_LL_COMBAT_VALUE ) );
   setColumnRange( column, SERVERLIST_COLUMN_MIN_WIDTH, SERVERLIST_COLUMN_MAX_WIDTH );
   setColumnWidth( column, Console->getIntVariable( "$client::GFLServerInfo6", 0x8c ) );
   m_columns[ column ].index = InfoColCombatValue;
   column++;
   m_numColumns = column;
   m_sortColumn = Console->getIntVariable( "$client::GFLServerInfoSort", 1 );
   if( m_numColumns <= m_sortColumn )
      m_sortColumn = 0;
   m_sortInc = Console->getBoolVariable( "$client::GFLServerInfoSortInc", true );
   sortEntries();
   loadColumnOrder();
   return true;
}

// The row at index 0 is the local player's and stays first; the rest are sorted by the list's column.
//@ 0x004fd878
void GuiServerInfoList::sortEntries()
{
   sServerSortColumn = m_sortColumn;
   sServerSortInc = m_sortInc;
   if( rows.size() > 2 )
      m_qsort( &rows[ 1 ], rows.size() - 1, sizeof( Row ), compareServerRows );
}

//@ 0x004fd8bc
void GuiServerInfoList::onRemove()
{
   for( Int32 i = 0; i < rows.size(); i++ )
   {
      delete[] rows[ i ].owned;
      rows[ i ].owned = 0;
   }
   Parent::onRemove();
}

// One cell: the selected row in the highlight font, the column's id picking what it shows (ready, player, squad, vehicle, tech
// level, mass, combat value as text; the team as a coloured swatch), then the list's own cell drawing.
//@ 0x004fd908
void GuiServerInfoList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   GFXFont *font = ( row == m_selected ) ? hFontHL : hFontDisabled;
   char text[ 128 ];
   bool showText = true;
   const char *cell = 0;
   switch( m_columns[ column ].index )
   {
      case InfoColStatus:
         if( rows[ row ].ready )
            cell = SimTagDictionary::getString( manager, IDSTR_LL_READY );
         else
            cell = 0;
         break;
      case InfoColPlayer:
         cell = rows[ row ].name;
         break;
      case InfoColSquad:
         cell = rows[ row ].squad;
         break;
      case InfoColVehicle:
         cell = rows[ row ].owned;
         break;
      case InfoColTechLevel:
         sprintf( text, "%d", rows[ row ].techLevel );
         cell = text;
         break;
      case InfoColMass:
         sprintf( text, "%.2f", rows[ row ].mass );
         cell = text;
         break;
      case InfoColCombatValue:
         sprintf( text, "%.2f", rows[ row ].combatValue );
         cell = text;
         break;
      case SERVERLIST_TEAM_COLUMN:
      {
         showText = false;
         RectI swatch( offset.x + SERVERLIST_ROW_MARGIN, offset.y + SERVERLIST_ROW_MARGIN,
                       offset.x + SERVERLIST_SWATCH_RIGHT, offset.y + m_rowHeight - 4 );
         Int32 color = 0;
         switch( rows[ row ].team )
         {
            case TeamMaskYellow:  color = SERVERLIST_TEAM_FIRST_COLOR;  break;
            case TeamMaskRed:  color = SERVERLIST_TEAM_FIRST_COLOR + 3;  break;
            case TeamMaskBlue:  color = SERVERLIST_TEAM_FIRST_COLOR + 1;  break;
            case TeamMaskPurple:  color = SERVERLIST_TEAM_FIRST_COLOR + 2;  break;
         }
         if( color )
            sfc->drawRect2d_f( &swatch, color );
         break;
      }
   }
   if( showText && cell && *cell )
   {
      Point2I at( SERVERLIST_TEXT_INDENT, ( ( m_rowHeight - font->getHeight() ) >> 1 ) - 3 );
      at += offset;
      sfc->drawText_p( font, &at, cell );
   }
   Parent::drawEntry( sfc, column, offset, row );
}

// The first row represents this manager even before its PlayerRep arrives.  Waking again
// inserts another row; the original routine does not clear the vector or call its parent.
//@WRITTEN 0x004fdc08 GuiServerInfoList::onWake
void GuiServerInfoList::onWake()
{
   Row row;
   row.id = manager->getId();
   row.ready = 0;
   row.name[ 0 ] = 0;
   row.squad[ 0 ] = 0;
   row.owned = 0;
   row.combatValue = 0;
   row.mass = 0;
   row.techLevel = 0;
   row.team = 0;
   rows.push_front( row );
   setRowCount( rows.size() );

   PlayerManager *pm = getPlayerManager( manager );
   if( pm )
   {
      Vector<PlayerRep *> &reps = pm->playerReps;
      for( int i = 0; i < reps.size(); i++ )
      {
         refreshEntryList( reps[ i ]->id );
         loadScreenVehicleDefinition( reps[ i ]->id );
      }
   }
}

// A player already listed is refreshed in place; otherwise a row is built from the record and added -- at the front
// (replacing the first row) when it is the local player's, at the back for anyone else -- and the list re-sorted.
//@WRITTEN 0x004fdd20 GuiServerInfoList::refreshEntryList
void GuiServerInfoList::refreshEntryList( SimObjectId clientId )
{
   PlayerManager *pm = getPlayerManager( manager );
   if( pm )
   {
      PlayerRep *rep = pm->findEntryById( clientId );
      if( rep )
      {
         for( int i = 0; i < rows.size(); i++ )
         {
            if( clientId == rows[ i ].id )
            {
               refreshFromPlayerSubsystem( clientId );
               return;
            }
         }

         Row row;
         row.id = clientId;
         row.ready = rep->ready;
         strcpy( row.name, rep->name );
         strcpy( row.squad, rep->squad );
         row.owned = 0;
         row.team = rep->team;
         if( clientId == manager->getId() )
         {
            rows.pop_front();
            rows.push_front( row );
         }
         else
            rows.push_back( row );
         setRowCount( rows.size() );
         sortEntries();
         setUpdate();
      }
   }
}

// A listed player's row takes the record's current state.
//@WRITTEN 0x004fdf10 GuiServerInfoList::refreshFromPlayerSubsystem
void GuiServerInfoList::refreshFromPlayerSubsystem( Int32 clientId )
{
   PlayerManager *pm = getPlayerManager( manager );
   if( pm )
   {
      PlayerRep *rep = pm->findEntryById( clientId );
      if( rep )
      {
         int i = 0;
         for( ; i < rows.size(); i++ )
            if( rows[ i ].id == clientId )
               break;
         if( i != rows.size() )
         {
            rows[ i ].id = clientId;
            rows[ i ].ready = rep->ready;
            strcpy( rows[ i ].name, rep->name );
            strcpy( rows[ i ].squad, rep->squad );
            rows[ i ].team = rep->team;
            sortEntries();
            setUpdate();
         }
      }
   }
}

// The departing player's row is freed and removed (the local player's own row is kept).
//@WRITTEN 0x004fe060 GuiServerInfoList::removePlayerRowById
void GuiServerInfoList::removePlayerRowById( SimObjectId clientId )
{
   if( clientId != manager->getId() )
   {
      for( int i = 0; i < rows.size(); i++ )
      {
         if( clientId == rows[ i ].id )
         {
            delete[] rows[ i ].owned;
            rows[ i ].owned = 0;
            rows.erase( i );
            setRowCount( rows.size() );
            return;
         }
      }
      sortEntries();
      setUpdate();
   }
}

// Replace the row's saved-vehicle display fields from its PlayerRep payload.
//@WRITTEN 0x004fe130 GuiServerInfoList::loadScreenVehicleDefinition
void GuiServerInfoList::loadScreenVehicleDefinition( Int32 clientId )
{
   SimManager *lookupManager = manager;
   PlayerManager *pm = dynamic_cast<PlayerManager *>( lookupManager->findObject( PlayerManagerId ) );
   if( !pm )
      return;
   PlayerRep *rep = pm->findEntryById( clientId );
   if( !rep )
      return;

   Int32 i;
   for( i = 0; i < rows.size(); i++ )
      if( rows[ i ].id == clientId )
         break;

   if( i != rows.size() )
   {
      bool noVehicle = false;
      Vehicle *vehicle;       // assigned only on the load path, and only read there (the no-payload arm skips the delete)
      if( !rep->vehicleBlobSize || !rep->vehicleBlob )
         noVehicle = true;
      else
      {
         vehicle = static_cast<Vehicle *>( loadPersistentFromMemory( rep->vehicleBlobSize, rep->vehicleBlob ) );
         if( !vehicle )
            noVehicle = true;
      }

      delete[] rows[ i ].owned;
      rows[ i ].owned = 0;

      if( noVehicle )
      {
         rows[ i ].combatValue = 0;
         rows[ i ].mass = 0;
         rows[ i ].techLevel = 0;
      }
      else
      {
         VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
         if( definition )
         {
            const char *name = SimTagDictionary::getString( manager, definition->displayNameTag );
            if( name && *name )
            {
               rows[ i ].owned = new char[ strlen( name ) + 1 ];
               strcpy( rows[ i ].owned, name );
            }
            rows[ i ].techLevel = vehicle->techLevel;
            rows[ i ].combatValue = vehicle->totalCombatValue;
            rows[ i ].mass = vehicle->totalMass;
         }
         delete vehicle;
      }

      sortEntries();
      setUpdate();
   }
}

}  // namespace SimGui
