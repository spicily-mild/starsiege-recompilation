//
// ssGuiProfilePack.cpp -- SimGui::GuiProfilePack ('Gppk'), the campaign profile screen's face and squad-logo picker.  The class is declared in
// inc/ssGuiProfilePack.h; its tag is registered by simGuiPersTags.cpp.  setTwoColumnMode, selectCellByName and
// getSelectedCellName are defined in game/code/ssCampaignScreen.cpp beside their only caller.
//
#include <simResource.h>
#include "guiProfilePack.h"
#include <g_surfac.h>
#include <ssTags.h>

#define GUI_PROFILE_PACK_FRAME_COUNT 3             // frames 0..2 are made transparent
#define GUI_PROFILE_PACK_FRAME_IDLE 1              // the frame round an unselected cell
#define GUI_PROFILE_PACK_FRAME_SELECTED 2          // the frame round the selected cell
#define GUI_PROFILE_PACK_FACE_CELL 0x6c            // pixels
#define GUI_PROFILE_PACK_FACE_COLUMNS 2
#define GUI_PROFILE_PACK_LOGO_CELL 0x36
#define GUI_PROFILE_PACK_LOGO_COLUMNS 4
#define GUI_PROFILE_PACK_COLOR_SELECTED 0xec       // palette entries of the outline round a cell
#define GUI_PROFILE_PACK_COLOR_IDLE 0xee
#define GUI_PROFILE_PACK_BITMAP_DEPTH 8            // only 8-bit bitmaps are kept

#define GUI_PROFILE_PACK_FACE_PATTERN "faces\\*.bmp"
#define GUI_PROFILE_PACK_FACE_DIRECTORY "faces\\"
#define GUI_PROFILE_PACK_LOGO_PATTERN "logos\\*.bmp"
#define GUI_PROFILE_PACK_LOGO_DIRECTORY "logos\\"

namespace SimGui
{

// Compares two cell pointers by the cell's file name, without case.
//@WRITTEN 0x004d8444 SimGui::GuiProfilePack::compareCellNames
int __cdecl GuiProfilePack::compareCellNames( const void *a, const void *b )
{
   const CellItem *left = *(CellItem * const *) a;
   const CellItem *right = *(CellItem * const *) b;
   return stricmp( left->name, right->name );
}

//@WRITTEN 0x004d8464 SimGui::GuiProfilePack::GuiProfilePack
GuiProfilePack::GuiProfilePack()
   : m_cells( 5 )
{
   onSelectedCursorTag = IDCUR_HAND;
   m_kind = PackKindFaces;
   m_twoColumn = true;
}

// The destructor stores both vtable pointers first, so it is declared and empty; the members then go in reverse
// order: the cell vector, then the frame array's lock.
//@WRITTEN 0x004d84b4 SimGui::GuiProfilePack::~GuiProfilePack
GuiProfilePack::~GuiProfilePack()
{
}

// Loads the frame bitmaps, makes the first three transparent and fills the grid.
//@WRITTEN 0x004d8518 SimGui::GuiProfilePack::onAdd
bool GuiProfilePack::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_frames = SimResource::loadByTag( manager, IDPBA_COMP_LIST_PANE, true );
   for( Int32 i = 0; i < GUI_PROFILE_PACK_FRAME_COUNT; i++ )
      m_frames->getBitmap( i )->attribute |= BMA_TRANSPARENT;
   loadCells( m_kind );
   return true;
}

//@WRITTEN 0x004d85c0 SimGui::GuiProfilePack::onRemove
void GuiProfilePack::onRemove()
{
   Parent::onRemove();
   freeCells();
}

// Unlocks and deletes every cell and empties the grid.
//@WRITTEN 0x004d85d4 SimGui::GuiProfilePack::freeCells
void GuiProfilePack::freeCells()
{
   for( Int32 i = 0; i < m_cells.size(); i++ )
      delete m_cells[ i ];
   m_cells.clear();
}

// Chooses the directory by kind (cell size and column count with it), then replaces the cells with the 8-bit bitmaps found there, sorted by
// name; the first cell is selected, or none.  A file that is not an 8-bit bitmap leaves its cell record unreleased.
//@WRITTEN 0x004d8628 SimGui::GuiProfilePack::loadCells
void GuiProfilePack::loadCells( Int32 kind )
{
   const char *pattern = NULL;
   const char *directory = NULL;
   m_kind = kind;
   m_twoColumn = true;
   switch( m_kind )
   {
      case PackKindFaces:
         cellSize.set( GUI_PROFILE_PACK_FACE_CELL, GUI_PROFILE_PACK_FACE_CELL );
         pattern = GUI_PROFILE_PACK_FACE_PATTERN;
         size.x = GUI_PROFILE_PACK_FACE_COLUMNS;
         directory = GUI_PROFILE_PACK_FACE_DIRECTORY;
         break;
      case PackKindLogos:
         cellSize.set( GUI_PROFILE_PACK_LOGO_CELL, GUI_PROFILE_PACK_LOGO_CELL );
         pattern = GUI_PROFILE_PACK_LOGO_PATTERN;
         size.x = GUI_PROFILE_PACK_LOGO_COLUMNS;
         directory = GUI_PROFILE_PACK_LOGO_DIRECTORY;
         break;
   }
   freeCells();
   char path[ 256 ];
   WIN32_FIND_DATA data;
   HANDLE find = FindFirstFile( pattern, &data );
   if( find != INVALID_HANDLE_VALUE )
   {
      do
      {
         sprintf( path, "%s%s", directory, data.cFileName );
         CellItem *item = new CellItem;
         item->bitmap = SimResource::loadByName( manager, path, true );
         if( (bool)item->bitmap && item->bitmap->bitDepth == GUI_PROFILE_PACK_BITMAP_DEPTH )
         {
            item->name = stringTable.insert( path );
            m_cells.push_back( item );
         }
      } while( FindNextFile( find, &data ) );
      FindClose( find );
   }
   qsort( m_cells.address(), m_cells.size(), sizeof( CellItem * ), compareCellNames );
   size.y = m_cells.size() / size.x;
   if( m_cells.size() % size.x )
      size.y++;
   if( m_cells.size() )
      setSelectedCell( Point2I( 0, 0 ) );
   else
      setSelectedCell( Point2I( -1, -1 ) );
}

// Reverses the cell order when the mode changes, then selects the first cell (none when the picker is empty).
//@WRITTEN 0x004d883c SimGui::GuiProfilePack::setTwoColumnMode
void GuiProfilePack::setTwoColumnMode( bool twoColumn )
{
   if( m_twoColumn == twoColumn )
      return;
   m_twoColumn = twoColumn;
   Int32 half = m_cells.size() / 2;
   for( Int32 i = 0; i < half; i++ )
   {
      GuiProfilePack::CellItem *swap = m_cells[ i ];
      m_cells[ i ] = m_cells[ m_cells.size() - i - 1 ];
      m_cells[ m_cells.size() - i - 1 ] = swap;
   }
   if( m_cells.size() )
      setSelectedCell( Point2I( 0, 0 ) );
   else
      setSelectedCell( Point2I( -1, -1 ) );
}

// Keeps the mouse cursor rule of ActiveCtrl's: the selected-cursor tag while the pointer is over the control.
//@WRITTEN 0x004d88d0 SimGui::GuiProfilePack::onMouseMove
void GuiProfilePack::onMouseMove( const Event &event )
{
   Parent::onMouseMove( event );
   mouseCursorTag = stateOver ? onSelectedCursorTag : 0;
}

// Selects the cell whose file name is the one given.
//@WRITTEN 0x004d88f8 SimGui::GuiProfilePack::selectCellByName
void GuiProfilePack::selectCellByName( const char *name )
{
   StringTableEntry key = stringTable.insert( name );
   for( Int32 i = 0; i < m_cells.size(); i++ )
   {
      if( key == m_cells[ i ]->name )
      {
         cellSelected( Point2I( i % size.x, i / size.x ) );
         return;
      }
   }
}

// The file name of the selected cell; NULL when none is selected.
//@WRITTEN 0x004d8958 SimGui::GuiProfilePack::getSelectedCellName
const char *GuiProfilePack::getSelectedCellName()
{
   if( selectedCell.x < 0 || selectedCell.y < 0 )
      return NULL;
   Int32 index = selectedCell.y * size.x + selectedCell.x;
   if( index < m_cells.size() )
      return m_cells[ index ]->name;
   return NULL;
}

// Selects the cell when it holds a picture, tells the screen (Responder slot 0xd8 / 0x36) and repaints.
//@WRITTEN 0x004d8998 SimGui::GuiProfilePack::cellSelected
bool GuiProfilePack::cellSelected( Point2I cell )
{
   if( cell.y * size.x + cell.x < m_cells.size() )
   {
      Parent::cellSelected( cell );
      onAction();
      setUpdate();
      return true;
   }
   return false;
}

//@WRITTEN 0x004d89e8 SimGui::GuiProfilePack::onPreRender
void GuiProfilePack::onPreRender()
{
   Parent::onPreRender();
}

// The cell's picture inset by two pixels, a box round it and a rounded frame with the four corners of the frame array's bitmap 1 (bitmap 2 and
// a different outline colour when the cell is selected).
//@WRITTEN 0x004d89f0 SimGui::GuiProfilePack::onRenderCell
void GuiProfilePack::onRenderCell( GFXSurface *sfc, Point2I offset, Point2I cell, bool selected, bool mouseOver )
{
   Int32 index = cell.y * size.x + cell.x;
   if( index >= m_cells.size() )
      return;
   Resource<GFXBitmap> picture = m_cells[ index ]->bitmap;
   Point2I pictureAt( offset.x + 2, offset.y + 1 );
   Point2I pictureSize( cellSize.x - 3, cellSize.y - 3 );
   sfc->drawBitmap2d( picture, &pictureAt, &pictureSize, GFX_FLIP_NONE );
   GFXBitmap *corner = m_frames->getBitmap( selected ? GUI_PROFILE_PACK_FRAME_SELECTED : GUI_PROFILE_PACK_FRAME_IDLE );
   Int32 color = selected ? GUI_PROFILE_PACK_COLOR_SELECTED : GUI_PROFILE_PACK_COLOR_IDLE;
   RectI box( offset.x + 1, offset.y, offset.x + cellSize.x - 3, offset.y + cellSize.y - 2 );
   sfc->drawRect2d( &box, color );
   Point2I topLeft( offset.x, offset.y + 3 );
   Point2I bottomLeft( offset.x, offset.y + cellSize.y - 3 );
   sfc->drawLine2d( &topLeft, &bottomLeft, color );
   Point2I topRight( offset.x + cellSize.x - 2, offset.y + 3 );
   sfc->drawLine2d( &topRight, &Point2I( offset.x + cellSize.x - 2, offset.y + cellSize.y - 3 ), color );
   sfc->drawBitmap2d( corner, &offset, GFX_FLIP_NONE );
   sfc->drawBitmap2d( corner, &Point2I( offset.x + cellSize.x - 1 - corner->width, offset.y ), GFX_FLIP_X );
   sfc->drawBitmap2d( corner, &Point2I( offset.x, offset.y + cellSize.y - 1 - corner->height ), GFX_FLIP_Y );
   sfc->drawBitmap2d( corner, &Point2I( offset.x + cellSize.x - 1 - corner->width, offset.y + cellSize.y - 1 - corner->height ), GFX_FLIP_XY );
}

// The kind, as an integer under the original inspector tag.
//@WRITTEN 0x004d8ccc SimGui::GuiProfilePack::inspectWrite
void GuiProfilePack::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ENUMERATE_LIST, m_kind );
}

// The kind read back, and the grid filled for it.
//@WRITTEN 0x004d8d0c SimGui::GuiProfilePack::inspectRead
void GuiProfilePack::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_ENUMERATE_LIST, m_kind );
   loadCells( m_kind );
}

// Eight values the stream carries and the class never uses, then the kind, then ArrayCtrl's.
//@WRITTEN 0x004d8d58 SimGui::GuiProfilePack::read
Persistent::Base::Error GuiProfilePack::read( StreamIO &sio, int version, int user )
{
   Int32 unused;
   Int32 kind;
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &unused );
   sio.read( &kind );
   m_kind = kind;
   return Parent::read( sio, version, user );
}

// Eight zeros, the kind, then ArrayCtrl's.
//@WRITTEN 0x004d8e14 SimGui::GuiProfilePack::write
Persistent::Base::Error GuiProfilePack::write( StreamIO &sio, int version, int user )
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
   sio.write( m_kind );
   return Parent::write( sio, version, user );
}

}
