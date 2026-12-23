#include <console.h>
#include <ssShellControls.h>
#include <ssTeamBalance.h>
#include <ssPlayerRep.h>
#include <grdFile.h>              // the original's string pool starts .sae .dtb .dtf
#include <ssTeamRelation.h>

#define SCOREBOARD_SUMMARY_TITLE_DELTA      2

#define SCORE_LIST_STYLE_SHELL      0
#define SCORE_LIST_STYLE_HUD_HIGH   1
#define SCORE_LIST_STYLE_HUD_LOW    2

#define SCORE_TEAMS                 4          // the team rows the manager keeps
#define SCORE_MAX_DATA_COLUMNS      0x31       // data columns after the name column; the column array of the base list holds 50
#define SCORE_ALL_TEAMS_MASK        0x0f

namespace SimGui
{

// The original sort state of the comparator below: whether the first rows' sort-column cells read as numbers, and the sort direction.
static bool sNumericSort = false;
static bool sSortAscending = true;

// The team index 0..3 as the team MASK bit the summary rows and the allowed-team byte use; anything else is no team.
static inline UInt8 teamMaskOfIndex( Int32 index )
{
   if( index >= 0 && index < SCORE_TEAMS )
      return (UInt8) ( 1 << index );
   return 0;
}

// The first column's title: the player board's, or the team summary's two string ids further on.
static inline Int32 firstColumnTitleTag( Int32 summary )
{
   Int32 tag = IDSTR_LL_PLAYER;
   if( summary )
      tag += SCOREBOARD_SUMMARY_TITLE_DELTA;
   return tag;
}

// m_qsort's comparator over two Rows: the sort column's cells as numbers when the
// first rows read as numbers, else without case, a missing cell before any text; equal cells fall back to the id.  The direction flips the sign.
//@WRITTEN 0x005003d0 SimGui::GuiScoreList::compareRows
static int __cdecl compareRows( const void *pa, const void *pb )
{
   const GuiScoreList::Row *a = (const GuiScoreList::Row *) pa;
   const GuiScoreList::Row *b = (const GuiScoreList::Row *) pb;
   bool less = true;
   bool equal = false;
   bool decided = false;
   if( a->text == b->text )
   {
      equal = true;
      decided = true;
   }
   if( !decided && !a->text )
   {
      less = true;
      decided = true;
   }
   if( !decided && !b->text )
   {
      less = false;
      decided = true;
   }
   if( !decided )
   {
      if( sNumericSort )
      {
         float fa = atof( a->text );
         float fb = atof( b->text );
         if( fa == fb )
            equal = true;
         else
            less = fa < fb;
      }
      else
      {
         int diff = stricmp( a->text, b->text );
         if( diff == 0 )
            equal = true;
         else
            less = diff < 0;
      }
   }
   if( equal )
      less = (UInt32) a->id < (UInt32) b->id;
   int result;
   if( less )
   {
      result = -1;
      if( !sSortAscending )
         result += 2;
   }
   else
   {
      result = 1;
      if( !sSortAscending )
         result += -2;
   }
   return result;
}

// GuiFancyList's constructor, the two vtables, the row vector (block size 5), then fifty columns, the highlight / disabled font
// tags, the shell style on the player board and the fixed cells {1,0}: the name column is fixed, the header is not a row.
//@WRITTEN 0x005004c4 SimGui::GuiScoreList::GuiScoreList
GuiScoreList::GuiScoreList()
{
   m_numColumns = SCORE_MAX_DATA_COLUMNS + 1;
   fontNameTagHL = IDFNT_LUCIDA_9_1;
   fontNameTagDisabled = IDFNT_LUCIDA_9_2;
   listStyle = SCORE_LIST_STYLE_SHELL;
   summary = 0;
   m_fixed.set( 1, 0 );
}

// Lays the columns out again: the base records reset, the name column titled and given the
// style's range, then one column per header the client manager received (at most 49), each as wide as its title and the sort arrow need, its width
// the console variable $client::GFL...<index> when set; the sort column and direction come from the same prefix.
// The title tag is `!summary ? BASE : BASE + 2` (Borland builds the first arm in a register, adds the difference).
//@WRITTEN 0x00500530 SimGui::GuiScoreList::buildColumnsFromPrefs
void GuiScoreList::buildColumnsFromPrefs()
{
   Int32 minWidth;
   Vector<char *> *headers;
   Int32 count;
   char sortPref[ 256 ];
   char widthPref[ 256 ];
   Int32 col = 0;

   for( Int32 i = 0; i < m_numColumns; i++ )
   {
      m_columns[ i ].width = 0x3c;
      m_columns[ i ].minWidth = 0x1e;
      m_columns[ i ].maxWidth = 0x78;
      m_columns[ i ].unusedWord = 0;
      m_columns[ i ].name[ 0 ] = 0;
      m_columns[ i ].index = i;
   }
   strncpy( m_columns[ col ].name, SimTagDictionary::getString( manager, !summary ? IDSTR_LL_PLAYER : IDSTR_LL_PLAYER + SCOREBOARD_SUMMARY_TITLE_DELTA ), 80 );
   m_columns[ col ].name[ 80 ] = 0;
   switch( listStyle )
   {
      case SCORE_LIST_STYLE_HUD_LOW:
         minWidth = 0x18;
         setColumnRange( col, minWidth, 0x12c );
         if( !summary )
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerScoreHudL0", 0x69 ) );
            m_prefPrefix = "$client::GFLPlayerScoreHudL";
         }
         else
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLTeamScoreHudL0", 0x32 ) );
            m_prefPrefix = "$client::GFLTeamScoreHudL";
         }
         break;
      case SCORE_LIST_STYLE_HUD_HIGH:
         minWidth = 0x1c;
         setColumnRange( col, minWidth, 0x12c );
         if( !summary )
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerScoreHudH0", 0x91 ) );
            m_prefPrefix = "$client::GFLPlayerScoreHudH";
         }
         else
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLTeamScoreHudH0", 0x41 ) );
            m_prefPrefix = "$client::GFLTeamScoreHudH";
         }
         break;
      default:
         minWidth = 0x1e;
         setColumnRange( col, minWidth, 0x12c );
         if( !summary )
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLPlayerScoreShell0", 0xa0 ) );
            m_prefPrefix = "$client::GFLPlayerScoreShell";
         }
         else
         {
            setColumnWidth( col, Console->getIntVariable( "$client::GFLTeamScoreShell0", 0x50 ) );
            m_prefPrefix = "$client::GFLTeamScoreShell";
         }
         break;
   }
   col++;
   PlayerManager *pm = PlayerManager::get( manager );
   if( pm )
   {
      headers = !summary ? &pm->playerColumnHeaders : &pm->teamColumnHeaders;
      count = headers->size() < SCORE_MAX_DATA_COLUMNS ? headers->size() : SCORE_MAX_DATA_COLUMNS;
      m_numColumns = count + 1;
      for( Int32 j = 0; j < count; j++ )
      {
         strncpy( m_columns[ col ].name, (*headers)[ j ], 80 );
         m_columns[ col ].name[ 80 ] = 0;
         Int32 width = hFont->getStrWidth( m_columns[ col ].name );
         width += m_sortBitmap->width + 10;
         setColumnRange( col, minWidth, width + 0xc8 );
         switch( listStyle )
         {
            case SCORE_LIST_STYLE_HUD_LOW:
               if( !summary )
                  sprintf( widthPref, "$client::GFLPlayerScoreHudL%d", m_columns[ col ].index );
               else
                  sprintf( widthPref, "$client::GFLTeamScoreHudL%d", m_columns[ col ].index );
               break;
            case SCORE_LIST_STYLE_HUD_HIGH:
               if( !summary )
                  sprintf( widthPref, "$client::GFLPlayerScoreHudH%d", m_columns[ col ].index );
               else
                  sprintf( widthPref, "$client::GFLTeamScoreHudH%d", m_columns[ col ].index );
               break;
            default:
               if( !summary )
                  sprintf( widthPref, "$client::GFLPlayerScoreShell%d", m_columns[ col ].index );
               else
                  sprintf( widthPref, "$client::GFLTeamScoreShell%d", m_columns[ col ].index );
               break;
         }
         setColumnWidth( col, Console->getIntVariable( widthPref, width + 0x14 ) );
         col++;
      }
   }
   if( col == 1 )
   {
      m_columns[ col ].name[ 0 ] = 0;
      setColumnRange( col, minWidth, 0xc8 );
      setColumnWidth( col, 0x14 );
      col++;
   }
   m_numColumns = col;
   sprintf( sortPref, "%sSort", m_prefPrefix );
   m_sortColumn = Console->getIntVariable( sortPref, 0 );
   if( m_sortColumn >= m_numColumns )
      m_sortColumn = 0;
   strcat( sortPref, "Inc" );
   m_sortInc = Console->getBoolVariable( sortPref, true );
   sortEntries();
   loadColumnOrder();
   fitScrollColumns();
}

// The virtual at slot 68.  With more than one row: the direction is taken from the list, the first row (or the second when the
// first is not) decides whether the column reads as numbers, and m_qsort orders the rows.
//@WRITTEN 0x00500a74 SimGui::GuiScoreList::sortEntries
void GuiScoreList::sortEntries()
{
   float probe;
   if( rows.size() > 1 )
   {
      sSortAscending = m_sortInc;
      const char *first = rows[ 0 ].text;
      sNumericSort = first && sscanf( first, "%f", &probe ) == 1;
      if( !sNumericSort && rows.size() > 1 )
      {
         const char *second = rows[ 1 ].text;
         sNumericSort = second && sscanf( second, "%f", &probe ) == 1;
      }
      m_qsort( rows.address(), rows.size(), sizeof( Row ), compareRows );
   }
}

// Only a visible list: the old copies are freed and the rows rebuilt from the client manager,
// one per player rep, or one per allowed team on the summary, each holding a new[]'d copy of its sort column's cell (a player's name for column
// 0; a team's name from the string table), then sorted.
//@WRITTEN 0x00500b20 SimGui::GuiScoreList::rebuildRows
void GuiScoreList::rebuildRows()
{
   Int32 i;
   if( flags.test( Visible ) )
   {
      for( i = 0; i < rows.size(); i++ )
         delete [] rows[ i ].text;
      rows.clear();
      m_rows = 0;
      PlayerManager *pm = PlayerManager::get( manager );
      if( pm )
      {
         if( !summary )
         {
            Vector<PlayerRep *> &reps = pm->playerReps;
            for( i = 0; i < reps.size(); i++ )
            {
               Row row;
               row.id = reps[ i ]->id;
               row.text = 0;
               const char *source = 0;
               if( m_sortColumn == 0 )
                  source = reps[ i ]->name;
               else if( m_sortColumn - 1 < reps[ i ]->scoreCells.count )
                  source = reps[ i ]->scoreCells.strings[ m_sortColumn - 1 ];
               if( source && *source )
               {
                  row.text = new char[ strlen( source ) + 1 ];
                  strcpy( row.text, source );
               }
               rows.push_back( row );
            }
         }
         else
         {
            UInt8 allowed = !gServerSettings.teamsEnabled ? SCORE_ALL_TEAMS_MASK : gServerSettings.allowedTeamMask;
            ScoreRowInfo *cells;
            for( i = 0, cells = pm->teamScoreCells; i < SCORE_TEAMS; i++, cells++ )
            {
               if( teamMaskOfIndex( i ) & allowed )
               {
                  Row row;
                  row.id = i;
                  row.text = 0;
                  const char *source = 0;
                  if( m_sortColumn == 0 )
                  {
                     switch( teamMaskOfIndex( row.id ) )
                     {
                        case TeamMaskYellow: source = SimTagDictionary::getString( manager, IDSTR_TEAM_YELLOW ); break;
                        case TeamMaskBlue: source = SimTagDictionary::getString( manager, IDSTR_TEAM_BLUE ); break;
                        case TeamMaskRed: source = SimTagDictionary::getString( manager, IDSTR_TEAM_RED ); break;
                        case TeamMaskPurple: source = SimTagDictionary::getString( manager, IDSTR_TEAM_PURPLE ); break;
                     }
                  }
                  else if( m_sortColumn - 1 < cells->count )
                     source = cells->strings[ m_sortColumn - 1 ];
                  if( source && *source )
                  {
                     row.text = new char[ strlen( source ) + 1 ];
                     strcpy( row.text, source );
                  }
                  rows.push_back( row );
               }
            }
         }
         m_rows = rows.size();
         sortEntries();
      }
   }
}

// The style number, then its fonts, row and header heights, text offset and colours: the shell
// look (the base list's own), or the HUD look at high or low resolution.
//@WRITTEN 0x00500e0c SimGui::GuiScoreList::setListStyle
void GuiScoreList::setListStyle( Int32 style )
{
   listStyle = style;
   switch( listStyle )
   {
      case SCORE_LIST_STYLE_SHELL:
         setFont( IDFNT_FONTIS_10_4 );
         setFontHL( IDFNT_LUCIDA_9_1 );
         setFontDisabled( IDFNT_LUCIDA_9_2 );
         m_rowHeight = 0x14;
         m_headerHeight = 0x13;
         textVPosDelta = -3;
         m_fillColor = 0xf0;
         m_borderColor = 0xee;
         m_lineColor = 0xef;
         break;
      case SCORE_LIST_STYLE_HUD_HIGH:
         setFont( IDFNT_HUD_HIGH_RES );
         setFontHL( IDFNT_HUD_HIGH_RES );
         setFontDisabled( IDFNT_HUD_HIGH_RES_DIM );
         m_rowHeight = 0xf;
         m_headerHeight = 0xd;
         textVPosDelta = -2;
         m_fillColor = 0xf7;
         m_borderColor = 0xf1;
         m_lineColor = 0xf1;
         break;
      case SCORE_LIST_STYLE_HUD_LOW:
         setFont( IDFNT_HUD_LOW_RES );
         setFontHL( IDFNT_HUD_LOW_RES );
         setFontDisabled( IDFNT_HUD_LOW_RES_DIM );
         m_rowHeight = 0xa;
         m_headerHeight = 9;
         textVPosDelta = -1;
         m_fillColor = 0xf7;
         m_borderColor = 0xf1;
         m_lineColor = 0xf1;
         break;
   }
}

// (slot 74).  One cell: the selected row in the highlight font, the others in the disabled one.  The text is the row's own copy
// in the sort column; otherwise column 0 is the player's name (or the team's) and the rest are the manager's cells.  A cell with a decimal point
// that reads as a number is shown with one decimal.  Then the base list's rule.
//@WRITTEN 0x00500f68 SimGui::GuiScoreList::drawEntry
void GuiScoreList::drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row )
{
   GFXFont *font = row == m_selected ? hFontHL : hFontDisabled;
   const char *text = 0;
   if( m_columns[ column ].index == m_sortColumn )
      text = rows[ row ].text;
   else if( column == 0 )
   {
      if( !summary )
      {
         PlayerManager *pm = PlayerManager::get( manager );
         if( pm )
         {
            PlayerRep *rep = pm->findEntryById( rows[ row ].id );
            text = rep->name;
         }
      }
      else
      {
         switch( teamMaskOfIndex( rows[ row ].id ) )
         {
            case TeamMaskYellow: text = SimTagDictionary::getString( manager, IDSTR_TEAM_YELLOW ); break;
            case TeamMaskBlue: text = SimTagDictionary::getString( manager, IDSTR_TEAM_BLUE ); break;
            case TeamMaskRed: text = SimTagDictionary::getString( manager, IDSTR_TEAM_RED ); break;
            case TeamMaskPurple: text = SimTagDictionary::getString( manager, IDSTR_TEAM_PURPLE ); break;
         }
      }
   }
   else
   {
      PlayerManager *pm = PlayerManager::get( manager );
      if( pm )
      {
         if( !summary )
         {
            PlayerRep *rep = pm->findEntryById( rows[ row ].id );
            Int32 cell = m_columns[ column ].index;
            if( cell - 1 < rep->scoreCells.count )
               text = rep->scoreCells.strings[ cell - 1 ];
         }
         else
         {
            Int32 cell = m_columns[ column ].index;
            if( pm->teamScoreCells[ rows[ row ].id ].count > cell - 1 )
               text = pm->teamScoreCells[ rows[ row ].id ].strings[ cell - 1 ];
         }
      }
   }
   if( text && *text )
   {
      Point2I pt( 4, ( ( m_rowHeight - font->getHeight() ) >> 1 ) - 3 );
      pt += offset;
      switch( listStyle )
      {
         case SCORE_LIST_STYLE_HUD_HIGH: pt.y++; break;
         case SCORE_LIST_STYLE_HUD_LOW: pt.y += 2; break;
      }
      float value;
      if( text && strchr( text, '.' ) && sscanf( text, "%f", &value ) == 1 )
      {
         char formatted[ 256 ];
         sprintf( formatted, "%.1f", (double) value );
         sfc->drawText_p( font, &pt, formatted );
      }
      else
         sfc->drawText_p( font, &pt, text );
   }
   Parent::drawEntry( sfc, column, offset, row );
}

//@WRITTEN 0x005012ac GuiScoreBoardController::GuiScoreBoardController
GuiScoreBoardController::GuiScoreBoardController()
{
   scoreScroll = 0;
   summaryScroll = 0;
   scoreList = 0;
   summaryList = 0;
   listStyle = 0;
}

// (slot 13).  SimpleText's onAdd, the text cleared; unless "Gui::NoAutoCreate" is set (the original name has no '$'), two scroll
// lists each holding a score list: the player board in scoreScroll and the team summary (summary = 1) in summaryScroll.  A styled board
// (the HUD's) gets the HUD scroll bar and the HUD's sort arrow and drag marker.  Then the columns are laid out from the prefs and the request
// clock started.
//@WRITTEN 0x005012f0 GuiScoreBoardController::onAdd
bool GuiScoreBoardController::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   text[ 0 ] = 0;
   if( Console->getBoolVariable( "Gui::NoAutoCreate", false ) )
      return true;
   scoreScroll = new GuiFancyScrollList;
   if( listStyle )
      scoreScroll->m_scrollBitmapTag = IDPBA_HUD_SCROLL;
   manager->addObject( scoreScroll );
   addObject( scoreScroll );
   scoreList = new GuiScoreList;
   if( listStyle )
   {
      scoreList->m_sortBitmapTag = IDBMP_SORT_ARROW_HUD;
      scoreList->m_dragBitmapTag = IDBMP_COLUMN_REPOS_HUD;
   }
   manager->addObject( scoreList );
   scoreScroll->replaceChildObject( scoreList );
   summaryScroll = new GuiFancyScrollList;
   if( listStyle )
      summaryScroll->m_scrollBitmapTag = IDPBA_HUD_SCROLL;
   manager->addObject( summaryScroll );
   addObject( summaryScroll );
   summaryList = new GuiScoreList;
   if( listStyle )
   {
      summaryList->m_sortBitmapTag = IDBMP_SORT_ARROW_HUD;
      summaryList->m_dragBitmapTag = IDBMP_COLUMN_REPOS_HUD;
   }
   summaryList->summary = 1;
   manager->addObject( summaryList );
   summaryScroll->replaceChildObject( summaryList );
   applyScoreHudPrefs();
   lastRequestTime = manager->getCurrentTime();
   return true;
}

// The style number is kept and handed to both lists; a styled board also gets the HUD's
// scroll colours on both scrolls.
//@WRITTEN 0x005014bc GuiScoreBoardController::setListStyle
void GuiScoreBoardController::setListStyle( Int32 style )
{
   listStyle = style;
   if( summaryList )
   {
      summaryList->setListStyle( listStyle );
      scoreList->setListStyle( listStyle );
      if( listStyle )
      {
         summaryScroll->m_fillColor = 0xf7;
         summaryScroll->m_borderColor = 0xf1;
         scoreScroll->m_fillColor = 0xf7;
         scoreScroll->m_borderColor = 0xf1;
      }
   }
}

// Once the lists exist: the summary shows only while teams are on; the columns of both are laid out again
// from the prefs and the whole control re-laid out.
//@WRITTEN 0x0050152c GuiScoreBoardController::applyScoreHudPrefs
void GuiScoreBoardController::applyScoreHudPrefs()
{
   if( summaryScroll )
   {
      bool teams = gServerSettings.teamsEnabled;
      summaryScroll->setVisible( teams );
      summaryList->setVisible( teams );
      if( teams )
         summaryList->buildColumnsFromPrefs();
      scoreList->buildColumnsFromPrefs();
      resize( position, extent );
   }
}

// (slot 31).  Control's, then laid out again.
//@WRITTEN 0x00501590 GuiScoreBoardController::editResized
void GuiScoreBoardController::editResized()
{
   Parent::editResized();
   resize( position, extent );
}

// (slot 32).  Control's resize, then the summary (while visible) at the top, as tall as its header and one row per allowed team,
// and the player board under it filling the rest.
//@WRITTEN 0x005015b4 GuiScoreBoardController::resize
void GuiScoreBoardController::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Parent::resize( newPosition, newExtent );
   if( summaryScroll )
   {
      Int32 y = 0;
      if( summaryScroll->isVisible() )
      {
         UInt8 allowed = !gServerSettings.teamsEnabled ? SCORE_ALL_TEAMS_MASK : gServerSettings.allowedTeamMask;
         Int32 teams = 0;
         for( Int32 i = 0; i < SCORE_TEAMS; i++ )
            if( teamMaskOfIndex( i ) & allowed )
               teams++;
         summaryScroll->position.set( 0, 0 );
         y = summaryList->m_rowHeight * teams + summaryList->m_headerHeight;
         y += 0xe;
         summaryScroll->extent.set( extent.x, y );
         if( listStyle == SCORE_LIST_STYLE_HUD_LOW )
            y += 3;
         else
            y += 7;
         summaryScroll->resize( summaryScroll->position, summaryScroll->extent );
      }
      scoreScroll->position.set( 0, y );
      scoreScroll->extent.set( extent.x, extent.y - y );
      scoreScroll->resize( scoreScroll->position, scoreScroll->extent );
   }
}

// The virtual at slot 43.  When the manager has received the column headers (the flag resizeScoreboardArrays
// sets) the flag is cleared and the lists laid out from the prefs.  The manager is not tested.
//@WRITTEN 0x005016f8 GuiScoreBoardController::onPreRender
void GuiScoreBoardController::onPreRender()
{
   PlayerManager *pm = PlayerManager::get( manager );
   if( pm->scoreboardColumnsBuilt )
   {
      pm->scoreboardColumnsBuilt = false;
      applyScoreHudPrefs();
   }
}

// (slot 30).  Once more than a second has passed since the last request the full board is asked for again (the manager is
// tested); both lists rebuild their rows every paint (the second only when the first exists), then Control's.
//@WRITTEN 0x0050174c GuiScoreBoardController::onRender
void GuiScoreBoardController::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( manager->getCurrentTime() - lastRequestTime > 1.0f )
   {
      lastRequestTime = manager->getCurrentTime();
      PlayerManager *pm = PlayerManager::get( manager );
      if( pm )
         pm->requestScoreInfo( 1 );
   }
   if( summaryList )
   {
      summaryList->rebuildRows();
      scoreList->rebuildRows();
   }
   Parent::onRender( sfc, offset, updateRect );
}

// (slot 1).  Ten zero words, then the base.
//@WRITTEN 0x0050180c GuiScoreBoardController::write
Persistent::Base::Error GuiScoreBoardController::write( StreamIO &sio, int version, int user )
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

// (slot 0).  Ten words read and discarded, then the base.
//@WRITTEN 0x005018f0 GuiScoreBoardController::read
Persistent::Base::Error GuiScoreBoardController::read( StreamIO &sio, int version, int user )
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
   return Parent::read( sio, version, user );
}

// (slot 11).  Control's, then the lists laid out from the prefs.
//@WRITTEN 0x005019b0 GuiScoreBoardController::inspectRead
void GuiScoreBoardController::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   applyScoreHudPrefs();
}

// (slot 12).
//@WRITTEN 0x005019c4 GuiScoreBoardController::inspectWrite
void GuiScoreBoardController::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
}

}
