#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <ssDynamicDataCollections.h>
#include <grdFile.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

static int sUnknownData_ssScanXList = 0;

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

// The bitmap tag of each scan-X state icon, slots 1..16.
static const Int32 ssScanXStateBitmapTags[ 16 ] =
{
   IDBMP_SCANX_IMP_LARGE, IDBMP_SCANX_RBL_LARGE, IDBMP_SCANX_CYB_LARGE, IDBMP_SCANX_ALLI_LARGE, IDBMP_SCANX_INQU_LARGE, IDBMP_SCANX_MACH_LARGE, IDBMP_SCANX_MELAN_LARGE, IDBMP_SCANX_NAVY_LARGE,
   IDBMP_SCANX_ORBIT_LARGE, IDBMP_SCANX_VENUS_LARGE, IDBMP_SCANX_POLICE_LARGE, IDBMP_SCANX_PROV_LARGE, IDBMP_SCANX_DYSTOPIAN_LARGE, IDBMP_SCANX_CARDINAL_LARGE, IDBMP_SCANX_CANN_LARGE, IDBMP_SCANX_BECK_LARGE
};

namespace SimGui
{

//@WRITTEN 0x00509324 SimGui::GuiScanXList::GuiScanXList
GuiScanXList::GuiScanXList()
{
   m_endRow = 0;
   m_selectedRow = 0;
}

//@WRITTEN 0x00509384 SimGui::GuiScanXList::onAdd
bool GuiScanXList::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   loadStateBitmapSet();
   active = true;
   return true;
}

//@WRITTEN 0x005093a8 SimGui::GuiScanXList::loadStateBitmapSet
void GuiScanXList::loadStateBitmapSet()
{
   for( Int32 i = 1; i < 17; i++ )
   {
      m_stateBitmaps[ i ] = SimResource::loadByTag( manager, ssScanXStateBitmapTags[ i - 1 ], true );
      m_stateBitmaps[ i ]->attribute |= BMA_TRANSPARENT;
   }
   m_cornerBitmap = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   m_font = SimResource::loadByTag( manager, IDFNT_LUCIDA_9_2, true );
}

//@WRITTEN 0x0050946c GuiScanXList::getResourceHandleForTag
GFXBitmap *GuiScanXList::getResourceHandleForTag( Int32 tag )
{
   switch( tag )
   {
      case IDSTR_SCANX_NEWSNET:  return m_stateBitmaps[ 1 ];
      case IDSTR_SCANX_MARS:  return m_stateBitmaps[ 2 ];
      case IDSTR_SCANX_CYBRID:  return m_stateBitmaps[ 3 ];
      case IDSTR_SCANX_ALLI:  return m_stateBitmaps[ 4 ];
      case IDSTR_SCANX_INQU:  return m_stateBitmaps[ 5 ];
      case IDSTR_SCANX_MACH:  return m_stateBitmaps[ 6 ];
      case IDSTR_SCANX_MELAN:  return m_stateBitmaps[ 7 ];
      case IDSTR_SCANX_NAVY:  return m_stateBitmaps[ 8 ];
      case IDSTR_SCANX_ORBIT:  return m_stateBitmaps[ 9 ];
      case IDSTR_SCANX_VENUS:  return m_stateBitmaps[ 10 ];
      case IDSTR_SCANX_POLICE:  return m_stateBitmaps[ 11 ];
      case IDSTR_SCANX_PROVOCATEURS:  return m_stateBitmaps[ 12 ];
      case IDSTR_SCANX_DYSTOPIAN:  return m_stateBitmaps[ 13 ];
      case IDSTR_SCANX_CARDINAL:  return m_stateBitmaps[ 14 ];
      case IDSTR_SCANX_CAANON:  return m_stateBitmaps[ 15 ];
      case IDSTR_SCANX_HARABEC:  return m_stateBitmaps[ 16 ];
   }
   return 0;
}

//@WRITTEN 0x00509688 GuiScanXList::getActionRowResourceTag
Int32 GuiScanXList::getActionRowResourceTag()
{
   if( gSsScanXEntries.empty() )
      return 0;
   // Stable build: with no entry dated up to the campaign's date the list shows nothing and no row is selected (-1, or
   // 0 after a click or a key): the entry in front of the first was read, or one still to come.
   if( m_selectedRow < 0 || m_selectedRow >= m_endRow || m_selectedRow >= gSsScanXEntries.size() )
#line 100
      return 0;
   switch( gSsScanXEntries[ m_selectedRow ]->type )
   {
      case SCANX_TYPE_ICON_1:   return IDSMK_SCANX_TERRAN;
      case SCANX_TYPE_ICON_2:   return IDSMK_SCANX_REBEL;
      case SCANX_TYPE_ICON_3:   return IDSMK_SCANX_CYBRID;
      case SCANX_TYPE_ICON_4:   return IDSMK_SCANX_ALLI;
      case SCANX_TYPE_ICON_5:   return IDSMK_SCANX_INQU;
      case SCANX_TYPE_ICON_6:   return IDSMK_SCANX_MACH;
      case SCANX_TYPE_ICON_7:   return IDSMK_SCANX_MELAN;
      case SCANX_TYPE_ICON_8:   return IDSMK_SCANX_NAVY;
      case SCANX_TYPE_ICON_9:   return IDSMK_SCANX_ORBIT;
      case SCANX_TYPE_ICON_10:  return IDSMK_SCANX_VENUS;
      case SCANX_TYPE_ICON_11:  return IDSMK_SCANX_POLICE;
      case SCANX_TYPE_ICON_12:  return IDSMK_SCANX_PROV;
      case SCANX_TYPE_ICON_13:  return IDSMK_SCANX_DYSTOPIAN;
      case SCANX_TYPE_ICON_14:  return IDSMK_SCANX_CARDINAL;
      case SCANX_TYPE_ICON_15:  return IDSMK_SCANX_CAANON;
      case SCANX_TYPE_ICON_16:  return IDSMK_SCANX_HARABEC;
   }
   return 0;
}

//@WRITTEN 0x0050979c SimGui::GuiScanXList::onWake
void GuiScanXList::onWake()
{
   Int32 fromDate = gCampaignRoster.campaign->unidentifiedTailWord;
   Int32 toDate = gCampaignRoster.campaign->curDate;
   Int32 i;
   position.y = 0;
   extent.y = 0;
   extent.x = OMNIWEB_LIST_WIDTH;
   for( i = 0; i < gSsScanXEntries.size(); i++ )
   {
      if( fromDate <= gSsScanXEntries[ i ]->date )
         break;
      extent.y += gSsScanXEntries[ i ]->textBlockHeight;
      position.y = -extent.y;
   }
   m_selectedRow = i;
   m_endRow = i;
   while( m_endRow < gSsScanXEntries.size() )
   {
      if( toDate < gSsScanXEntries[ m_endRow ]->date )
         break;
      extent.y += gSsScanXEntries[ m_endRow ]->textBlockHeight;
      m_endRow++;
   }
   if( m_selectedRow == m_endRow )
      m_selectedRow--;
   if( extent.y < OMNIWEB_LIST_MIN_HEIGHT )
      extent.y = OMNIWEB_LIST_MIN_HEIGHT;
   resize( position, extent );
}

//@WRITTEN 0x00509894 SimGui::GuiScanXList::onRender
void GuiScanXList::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( gSsScanXEntries.empty() || !parent )
      return;
   Int32 y = position.y;
   Int32 next = gSsScanXEntries[ 0 ]->textBlockHeight + y;
   Int32 row = 0;
   for( ; next <= 0; next += gSsScanXEntries[ row ]->textBlockHeight )
   {
      row++;
      y = next;
   }
   while( m_endRow > row && parent->extent.y > y )
   {
      Point2I at;
      Int32 i;
      char line[ 256 ];
      at.set( offset.x + OMNIWEB_SCAN_ICON_INSET_X, offset.y + y - position.y + OMNIWEB_SCAN_ICON_INSET_Y );
      SSScanXEntryBlock *entry = gSsScanXEntries[ row ];
      GFXBitmap *icon = getResourceHandleForTag( entry->type );
      if( icon )
         sfc->drawBitmap2d( icon, &at, GFX_FLIP_NONE );
      at.x += OMNIWEB_SCAN_DATE_STEP_X;
      at.y += OMNIWEB_SCAN_DATE_RISE;
      formatCampaignDate( entry->date, line );
      sfc->drawText_p( m_font, &at, line );
      at.y += m_font->getHeight();
      for( i = 0; i < entry->textRangeCount; i++ )
      {
         strncpy( line, entry->longTxt + entry->textRangeStarts[ i ], entry->textRangeLengths[ i ] );
         line[ entry->textRangeLengths[ i ] ] = '\0';
         sfc->drawText_p( m_font, &at, line );
         at.y += m_font->getHeight();
      }
      if( m_selectedRow == row )
      {
         RectI focus( offset.x, offset.y + y - position.y, offset.x + extent.x - 1, offset.y + next - position.y - 1 );
         drawFocusFrame( sfc, focus );
      }
      row++;
      if( row >= m_endRow )
         return;
      y = next;
      next += gSsScanXEntries[ row ]->textBlockHeight;
   }
}

//@WRITTEN 0x00509b3c SimGui::GuiScanXList::drawFocusFrame
void GuiScanXList::drawFocusFrame( GFXSurface *sfc, RectI box )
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

//@WRITTEN 0x00509d54 SimGui::GuiScanXList::onMouseDown
void GuiScanXList::onMouseDown( const Event &event )
{
   if( stateOver )
   {
      root->mouseLock( this );
      root->makeFirstResponder( this );
      stateDepressed = true;
   }
   setUpdate();
   if( gSsScanXEntries.empty() )
      return;
   Point2I local = globalToLocalCoord( event.ptMouse );
   Int32 bottom = gSsScanXEntries[ 0 ]->textBlockHeight;
   m_selectedRow = 0;
   while( m_endRow - 1 > m_selectedRow && bottom < local.y )
   {
      m_selectedRow++;
      bottom += gSsScanXEntries[ m_selectedRow ]->textBlockHeight;
   }
   onAction();
}

//@WRITTEN 0x00509e04 SimGui::GuiScanXList::onMouseUp
void GuiScanXList::onMouseUp( const Event &event )
{
   if( root->getMouseLockedControl() == this )
      root->mouseUnlock();
   if( stateDepressed )
      stateDepressed = false;
   setUpdate();
}

//@WRITTEN 0x00509e38 SimGui::GuiScanXList::onKeyDown
void GuiScanXList::onKeyDown( const Event &event )
{
   if( event.diKeyCode == DIK_UP || event.diKeyCode == DIK_DOWN )
   {
      if( gSsScanXEntries.empty() )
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

//@WRITTEN 0x00509ec8 SimGui::GuiScanXList::scrollSelectedRowIntoView
void GuiScanXList::scrollSelectedRowIntoView()
{
   if( gSsScanXEntries.empty() || !parent )
      return;
   Int32 top = 0;
   Int32 bottom = gSsScanXEntries[ 0 ]->textBlockHeight;
   Int32 i = 0;
   while( i < m_selectedRow )
   {
      i++;
      top = bottom;
      bottom += gSsScanXEntries[ i ]->textBlockHeight;
   }
   if( parent->extent.y < position.y + bottom )
      position.y = parent->extent.y - bottom;
   if( position.y + top < 0 )
      position.y = -top;
   resize( position, extent );
}

//@WRITTEN 0x00509f5c SimGui::GuiScanXList::read
Persistent::Base::Error GuiScanXList::read( StreamIO &sio, int version, int user )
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

//@WRITTEN 0x0050a00c SimGui::GuiScanXList::write
Persistent::Base::Error GuiScanXList::write( StreamIO &sio, int version, int user )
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
