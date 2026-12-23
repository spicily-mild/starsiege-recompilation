#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <ssDynamicDataCollections.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

#define OMNIWEB_LIST_WIDTH           213     // onWake: the list's width
#define OMNIWEB_LIST_MIN_HEIGHT      100     // onWake: the list is at least this tall
#define OMNIWEB_FRAME_COLOR          0xec    // the palette index of the focus frame
#define OMNIWEB_RULE_COLOR           0xee    // the palette index of the encyclopedia's rules
#define OMNIWEB_RULE_DATE_RIGHT      0x44    // the first rule's x inset
#define OMNIWEB_RULE_TEXT_LEFT       0x47    // the second rule's x inset
#define OMNIWEB_SCAN_ICON_INSET_X    6
#define OMNIWEB_SCAN_ICON_INSET_Y    8
#define OMNIWEB_SCAN_DATE_STEP_X     0x34
#define OMNIWEB_SCAN_DATE_RISE       -5
#define OMNIWEB_ENCY_DATE_INSET_X    8
#define OMNIWEB_ENCY_DATE_INSET_Y    4
#define OMNIWEB_ENCY_DATE_DROP       2
#define OMNIWEB_ENCY_TEXT_STEP_X     0x48
namespace SimGui
{

//@WRITTEN 0x0050a218 SimGui::GuiEncyList::GuiEncyList
GuiEncyList::GuiEncyList()
{
   m_endRow = 0;
   m_selectedRow = 0;
}

//@WRITTEN 0x0050a258 SimGui::GuiEncyList::onAdd
bool GuiEncyList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   loadPanelBitmapPair();
   active = true;
   return true;
}

//@WRITTEN 0x0050a27c SimGui::GuiEncyList::loadPanelBitmapPair
void GuiEncyList::loadPanelBitmapPair()
{
   m_cornerBitmap = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   m_font = SimResource::loadByTag( manager, IDFNT_LUCIDA_9_2, true );
}

//@WRITTEN 0x0050a2dc GuiEncyList::selectedEntryEventText
const char *GuiEncyList::selectedEntryEventText()
{
   if( gSsEncyclopediaEntries.empty() )
      return 0;
   // Stable build: with no entry dated up to the campaign's date the list shows nothing and no row is selected (-1, or
   // 0 after a click or a key): the entry in front of the first was read, or one still to come.
   if( m_selectedRow < 0 || m_selectedRow >= m_endRow || m_selectedRow >= gSsEncyclopediaEntries.size() )
#line 59
      return 0;
   return gSsEncyclopediaEntries[ m_selectedRow ]->eventRichTxt;
}

//@WRITTEN 0x0050a304 SimGui::GuiEncyList::onWake
void GuiEncyList::onWake()
{
   Int32 fromDate = gCampaignRoster.campaign->unidentifiedTailWord;
   Int32 toDate = gCampaignRoster.campaign->curDate;
   Int32 i;
   position.y = 0;
   extent.y = 0;
   extent.x = OMNIWEB_LIST_WIDTH;
   for( i = 0; i < gSsEncyclopediaEntries.size(); i++ )
   {
      if( fromDate <= gSsEncyclopediaEntries[ i ]->date )
         break;
      extent.y += gSsEncyclopediaEntries[ i ]->textBlockHeight;
      position.y = -extent.y;
   }
   m_selectedRow = i;
   m_endRow = i;
   while( m_endRow < gSsEncyclopediaEntries.size() )
   {
      if( toDate < gSsEncyclopediaEntries[ m_endRow ]->date )
         break;
      extent.y += gSsEncyclopediaEntries[ m_endRow ]->textBlockHeight;
      m_endRow++;
   }
   if( m_selectedRow == m_endRow )
      m_selectedRow--;
   if( extent.y < OMNIWEB_LIST_MIN_HEIGHT )
      extent.y = OMNIWEB_LIST_MIN_HEIGHT;
   resize( position, extent );
}

//@WRITTEN 0x0050a3fc SimGui::GuiEncyList::onRender
void GuiEncyList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( gSsEncyclopediaEntries.empty() || !parent )
      return;
   Int32 y = position.y;
   Int32 next = gSsEncyclopediaEntries[ 0 ]->textBlockHeight + y;
   Int32 row = 0;
   for( ; next <= 0; next += gSsEncyclopediaEntries[ row ]->textBlockHeight )
   {
      row++;
      y = next;
   }
   while( m_endRow > row && parent->extent.y > y )
   {
      Point2I at;
      Int32 i;
      char line[ 256 ];
      RectI box( offset.x, offset.y + y - position.y, offset.x + extent.x + 1, offset.y + next - position.y + 1 );
      if( m_endRow - 1 == row )
         box.lowerR.y--;
      drawFourBorderEdges( sfc, box );
      at.set( offset.x + OMNIWEB_ENCY_DATE_INSET_X, offset.y + y - position.y + OMNIWEB_ENCY_DATE_INSET_Y );
      SSEncyclopediaEntryBlock *entry = gSsEncyclopediaEntries[ row ];
      at.y += OMNIWEB_ENCY_DATE_DROP;
      formatCampaignDate( entry->date, line );
      sfc->drawText_p( m_font, &at, line );
      at.x += OMNIWEB_ENCY_TEXT_STEP_X;
      for( i = 0; i < entry->textRangeCount; i++ )
      {
         strncpy( line, entry->timeLineTxt + entry->textRangeStarts[ i ], entry->textRangeLengths[ i ] );
         line[ entry->textRangeLengths[ i ] ] = '\0';
         sfc->drawText_p( m_font, &at, line );
         at.y += m_font->getHeight();
      }
      if( m_selectedRow == row )
      {
         RectI focus( offset.x, offset.y + y - position.y + 3, offset.x + extent.x - 1, offset.y + next - position.y - 2 );
         drawFocusFrame( sfc, focus );
      }
      row++;
      if( row >= m_endRow )
         return;
      y = next;
      next += gSsEncyclopediaEntries[ row ]->textBlockHeight;
   }
}

//@WRITTEN 0x0050a6e4 SimGui::GuiEncyList::drawFourBorderEdges
void GuiEncyList::drawFourBorderEdges( GFXSurface *sfc, RectI box )
{
   Point2I topFrom( box.upperL.x, box.upperL.y );
   Point2I topTo( box.lowerR.x, box.upperL.y );
   sfc->drawLine2d( &topFrom, &topTo, OMNIWEB_RULE_COLOR );
   Point2I dateFrom( box.upperL.x + OMNIWEB_RULE_DATE_RIGHT, box.upperL.y );
   Point2I dateTo( box.upperL.x + OMNIWEB_RULE_DATE_RIGHT, box.lowerR.y );
   sfc->drawLine2d( &dateFrom, &dateTo, OMNIWEB_RULE_COLOR );
   dateFrom.set( box.upperL.x + OMNIWEB_RULE_TEXT_LEFT, box.upperL.y );
   dateTo.set( box.upperL.x + OMNIWEB_RULE_TEXT_LEFT, box.lowerR.y );
   sfc->drawLine2d( &dateFrom, &dateTo, OMNIWEB_RULE_COLOR );
   Point2I bottomFrom( box.upperL.x, box.lowerR.y - 1 );
   Point2I bottomTo( box.lowerR.x, box.lowerR.y - 1 );
   sfc->drawLine2d( &bottomFrom, &bottomTo, OMNIWEB_RULE_COLOR );
}

//@WRITTEN 0x0050a7b0 SimGui::GuiEncyList::drawFocusFrame
void GuiEncyList::drawFocusFrame( GFXSurface *sfc, RectI box )
{
   sfc->drawBitmap2d( m_cornerBitmap, &box.upperL, GFX_FLIP_NONE );
   Point2I bottomLeft;
   bottomLeft.x = box.upperL.x;
   bottomLeft.y = box.lowerR.y - m_cornerBitmap->height;
   sfc->drawBitmap2d( m_cornerBitmap, &bottomLeft, GFX_FLIP_Y );
   Point2I topRight;
   topRight.x = box.lowerR.x - m_cornerBitmap->width;
   topRight.y = box.upperL.y;
   sfc->drawBitmap2d( m_cornerBitmap, &topRight, GFX_FLIP_X );
   Point2I bottomRight;
   bottomRight.x = box.lowerR.x - m_cornerBitmap->width;
   bottomRight.y = box.lowerR.y - m_cornerBitmap->height;
   sfc->drawBitmap2d( m_cornerBitmap, &bottomRight, GFX_FLIP_XY );
   RectI leftEdge;
   leftEdge.upperL( box.upperL.x, box.upperL.y + m_cornerBitmap->height );
   leftEdge.lowerR( box.upperL.x + 1, box.lowerR.y - m_cornerBitmap->height );
   sfc->drawRect2d( &leftEdge, OMNIWEB_FRAME_COLOR );
   RectI rightEdge;
   rightEdge.upperL( box.lowerR.x - 1, box.upperL.y + m_cornerBitmap->height );
   rightEdge.lowerR( box.lowerR.x - 2, box.lowerR.y - m_cornerBitmap->height );
   sfc->drawRect2d( &rightEdge, OMNIWEB_FRAME_COLOR );
   Point2I topFrom( box.upperL.x + m_cornerBitmap->width, box.upperL.y );
   Point2I topTo( box.lowerR.x - m_cornerBitmap->width, box.upperL.y );
   sfc->drawLine2d( &topFrom, &topTo, OMNIWEB_FRAME_COLOR );
   Point2I bottomFrom( box.upperL.x + m_cornerBitmap->width, box.lowerR.y - 1 );
   Point2I bottomTo( box.lowerR.x - m_cornerBitmap->width, box.lowerR.y - 1 );
   sfc->drawLine2d( &bottomFrom, &bottomTo, OMNIWEB_FRAME_COLOR );
}

//@WRITTEN 0x0050a9c8 SimGui::GuiEncyList::onMouseDown
void GuiEncyList::onMouseDown( const Event &event )
{
   if( stateOver )
   {
      root->mouseLock( this );
      root->makeFirstResponder( this );
      stateDepressed = true;
   }
   setUpdate();
   if( gSsEncyclopediaEntries.empty() )
      return;
   Point2I local = globalToLocalCoord( event.ptMouse );
   Int32 bottom = gSsEncyclopediaEntries[ 0 ]->textBlockHeight;
   m_selectedRow = 0;
   while( m_endRow - 1 > m_selectedRow && bottom < local.y )
   {
      m_selectedRow++;
      bottom += gSsEncyclopediaEntries[ m_selectedRow ]->textBlockHeight;
   }
   onAction();
}

//@WRITTEN 0x0050aa78 SimGui::GuiEncyList::onMouseUp
void GuiEncyList::onMouseUp( const Event &event )
{
   if( root->getMouseLockedControl() == this )
      root->mouseUnlock();
   if( stateDepressed )
      stateDepressed = false;
   setUpdate();
}

//@WRITTEN 0x0050aaac SimGui::GuiEncyList::onKeyDown
void GuiEncyList::onKeyDown( const Event &event )
{
   if( event.diKeyCode == DIK_UP || event.diKeyCode == DIK_DOWN )
   {
      if( gSsEncyclopediaEntries.empty() )
         return;
      if( event.diKeyCode == DIK_UP )
      {
         m_selectedRow--;
         if( m_selectedRow < 0 )
            m_selectedRow = 0;
      }
      if( event.diKeyCode == DIK_DOWN )
      {
         m_selectedRow++;
         if( m_endRow <= m_selectedRow )
            m_selectedRow = m_endRow - 1;
         if( m_selectedRow < 0 )
            m_selectedRow = 0;
      }
      scrollSelectedRowIntoView();
      onAction();
   }
   else
      ActiveCtrl::onKeyDown( event );
}

//@WRITTEN 0x0050ab3c SimGui::GuiEncyList::scrollSelectedRowIntoView
void GuiEncyList::scrollSelectedRowIntoView()
{
   if( gSsEncyclopediaEntries.empty() || !parent )
      return;
   Int32 top = 0;
   Int32 bottom = gSsEncyclopediaEntries[ 0 ]->textBlockHeight;
   Int32 i = 0;
   while( i < m_selectedRow )
   {
      i++;
      top = bottom;
      bottom += gSsEncyclopediaEntries[ i ]->textBlockHeight;
   }
   if( parent->extent.y < position.y + bottom )
      position.y = parent->extent.y - bottom;
   if( position.y + top < 0 )
      position.y = -top;
   resize( position, extent );
}

//@WRITTEN 0x0050abd0 SimGui::GuiEncyList::read
Persistent::Base::Error GuiEncyList::read( StreamIO &sio, int version, int user )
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
   return Parent::read( sio, version, user );
}

//@WRITTEN 0x0050ac80 SimGui::GuiEncyList::write
Persistent::Base::Error GuiEncyList::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   sio.write( Int32( zero ) );
   return Parent::write( sio, version, user );
}

}  // namespace SimGui
