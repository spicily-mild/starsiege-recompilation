#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssShellControls.h>
#include <grdFile.h>
#include <ssGuiSummaryControls.h>
#include <ssCampaignSquadState.h>
#include <ssDynamicDataCollections.h>
#include <simGuiTextWrap.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

static int sUnknownData_ssTicker = 0;

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.

namespace SimGui
{

//------------------------------------------------------------------------------------------------
// GuiTickerControl ('Gtik', SPMain.gui), declared in ssGuiSummaryControls.h: the news ticker.
//------------------------------------------------------------------------------------------------

extern "C" __declspec(dllimport) unsigned long __stdcall GetTickCount( void );

// The bitmap tag of each state icon, slots 1..16.
static const Int32 ssTickerStateBitmapTags[ GUI_TICKER_STATE_COUNT ] =
{
   IDBMP_SCANX_IMP_SMALL, IDBMP_SCANX_RBL_SMALL, IDBMP_SCANX_CYB_SMALL, IDBMP_SCANX_ALLI_SMALL, IDBMP_SCANX_INQU_SMALL, IDBMP_SCANX_MACH_SMALL, IDBMP_SCANX_MELAN_SMALL, IDBMP_SCANX_NAVY_SMALL,
   IDBMP_SCANX_ORBIT_SMALL, IDBMP_SCANX_VENUS_SMALL, IDBMP_SCANX_POLICE_SMALL, IDBMP_SCANX_PROV_SMALL, IDBMP_SCANX_DYSTOPIAN_SMALL, IDBMP_SCANX_CARDINAL_SMALL, IDBMP_SCANX_CANN_SMALL, IDBMP_SCANX_BECK_SMALL
};

//@WRITTEN 0x004e0f14 SimGui::GuiTickerControl::GuiTickerControl
GuiTickerControl::GuiTickerControl()
{
   active = true;
   onSelectedCursorTag = IDCUR_HAND;
}

//@WRITTEN 0x004e0f84 SimGui::GuiTickerControl::~GuiTickerControl
GuiTickerControl::~GuiTickerControl()
{
}

//@WRITTEN 0x004e1020 SimGui::GuiTickerControl::onAdd
bool GuiTickerControl::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   loadStateBitmapSet();
   m_lastTick = GetTickCount();
   m_scroll = 0;
   return true;
}

//@WRITTEN 0x004e1050 SimGui::GuiTickerControl::onRemove
void GuiTickerControl::onRemove()
{
   for( Int32 i = 0; i < m_entries.size(); i++ )
      delete m_entries[ i ];
   m_entries.clear();
   Parent::onRemove();
}

//@WRITTEN 0x004e10a8 SimGui::GuiTickerControl::onWake
void GuiTickerControl::onWake()
{
   Int32 fromDate = gCampaignRoster.campaign->unidentifiedTailWord;
   Int32 toDate = gCampaignRoster.campaign->curDate;
   Int32 i;
   for( i = 0; i < gSsScanXEntries.size(); i++ )
   {
      if( gSsScanXEntries[ i ]->date >= fromDate )
         break;
   }
   for( ; i < gSsScanXEntries.size(); i++ )
   {
      if( gSsScanXEntries[ i ]->date > toDate )
         break;
      TickerEntry *entry = new TickerEntry;
      switch( gSsScanXEntries[ i ]->type )
      {
         case SCANX_TYPE_ICON_1:  entry->state = 1;  break;
         case SCANX_TYPE_ICON_2:  entry->state = 2;  break;
         case SCANX_TYPE_ICON_3:  entry->state = 3;  break;
         case SCANX_TYPE_ICON_4:  entry->state = 4;  break;
         case SCANX_TYPE_ICON_5:  entry->state = 5;  break;
         case SCANX_TYPE_ICON_6:  entry->state = 6;  break;
         case SCANX_TYPE_ICON_7:  entry->state = 7;  break;
         case SCANX_TYPE_ICON_8:  entry->state = 8;  break;
         case SCANX_TYPE_ICON_9:  entry->state = 9;  break;
         case SCANX_TYPE_ICON_10:  entry->state = 10; break;
         case SCANX_TYPE_ICON_11:  entry->state = 11; break;
         case SCANX_TYPE_ICON_12:  entry->state = 12; break;
         case SCANX_TYPE_ICON_13:  entry->state = 13; break;
         case SCANX_TYPE_ICON_14:  entry->state = 14; break;
         case SCANX_TYPE_ICON_15:  entry->state = 15; break;
         case SCANX_TYPE_ICON_16:  entry->state = 16; break;
         default:       entry->state = 0;  break;
      }
      entry->date = gSsScanXEntries[ i ]->date;
      entry->text = gSsScanXEntries[ i ]->shortTxt;
      wrapText( m_font, entry->text, extent.x - 35, entry->lineStarts, entry->lineLengths );
      entry->height = m_font->getHeight() * ( entry->lineStarts.size() + 1 ) + 8;
      if( entry->state && m_stateBitmaps[ entry->state ]->height + 8 > entry->height )
         entry->height = m_stateBitmaps[ entry->state ]->height + 8;
      m_entries.push_back( entry );
   }
}

//@WRITTEN 0x004e132c SimGui::GuiTickerControl::onPreRender
void GuiTickerControl::onPreRender()
{
   if( m_entries.empty() )
      return;
   Int32 elapsed = GetTickCount();
   elapsed -= m_lastTick;
   Int32 steps = elapsed / GUI_TICKER_STEP_MS;
   if( !steps )
      return;
   setUpdate();
   m_scroll -= steps;
   m_lastTick += steps * GUI_TICKER_STEP_MS;
   if( m_entries[ 0 ]->height < -m_scroll )
   {
      m_scroll += m_entries[ 0 ]->height;
      TickerEntry *first = m_entries[ 0 ];
      m_entries.erase( 0 );
      m_entries.push_back( first );
   }
}

//@WRITTEN 0x004e13fc SimGui::GuiTickerControl::onRender
void GuiTickerControl::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   drawVisibleTextRows( sfc, offset );
   drawFocusedControlContent( sfc, offset );
}

//@WRITTEN 0x004e1440 SimGui::GuiTickerControl::drawVisibleTextRows
void GuiTickerControl::drawVisibleTextRows( GFXSurface *sfc, Point2I offset )
{
   if( m_entries.empty() )
      return;
   Int32 y = m_scroll + 3;
   Int32 row = 0;
   while( extent.y > y )
   {
      Point2I at( offset.x + 4, offset.y + y );
      TickerEntry *entry = m_entries[ row ];
      if( entry->state )
         sfc->drawBitmap2d( m_stateBitmaps[ entry->state ], &at, GFX_FLIP_NONE );
      at.x += 27;
      at.y += GUI_TICKER_DATE_RISE;
      char line[ 256 ];
      formatCampaignDate( entry->date, line );
      sfc->drawText_p( m_font, &at, line );
      at.y += m_font->getHeight();
      for( Int32 i = 0; i < entry->lineStarts.size(); i++ )
      {
         strncpy( line, entry->text + entry->lineStarts[ i ], entry->lineLengths[ i ] );
         line[ entry->lineLengths[ i ] ] = '\0';
         sfc->drawText_p( m_font, &at, line );
         at.y += m_font->getHeight();
      }
      y += entry->height;
      row++;
      if( m_entries.size() <= row )
         row = 0;
   }
}

//@WRITTEN 0x004e15f4 SimGui::GuiTickerControl::drawFocusedControlContent
void GuiTickerControl::drawFocusedControlContent( GFXSurface *sfc, Point2I offset )
{
   if( static_cast<Responder *>( this ) == root->getFirstResponder() && (bool)m_corner )
   {
      RectI box( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y );
      sfc->drawBitmap2d( m_corner, &box.upperL, GFX_FLIP_NONE );
      Point2I bottomLeft;
      bottomLeft.x = box.upperL.x;
      bottomLeft.y = box.lowerR.y - m_corner->height;
      sfc->drawBitmap2d( m_corner, &bottomLeft, GFX_FLIP_Y );
      Point2I topRight;
      topRight.x = box.lowerR.x - m_corner->width;
      topRight.y = box.upperL.y;
      sfc->drawBitmap2d( m_corner, &topRight, GFX_FLIP_X );
      Point2I bottomRight;
      bottomRight.x = box.lowerR.x - m_corner->width;
      bottomRight.y = box.lowerR.y - m_corner->height;
      sfc->drawBitmap2d( m_corner, &bottomRight, GFX_FLIP_XY );
      RectI leftEdge;
      leftEdge.upperL( box.upperL.x, box.upperL.y + m_corner->height );
      leftEdge.lowerR( box.upperL.x + 1, box.lowerR.y - m_corner->height );
      sfc->drawRect2d( &leftEdge, GUI_TICKER_FRAME_COLOR );
      RectI rightEdge;
      rightEdge.upperL( box.lowerR.x - 1, box.upperL.y + m_corner->height );
      rightEdge.lowerR( box.lowerR.x - 2, box.lowerR.y - m_corner->height );
      sfc->drawRect2d( &rightEdge, GUI_TICKER_FRAME_COLOR );
      Point2I topFrom( box.upperL.x + m_corner->width, box.upperL.y );
      Point2I topTo( box.lowerR.x - m_corner->width, box.upperL.y );
      sfc->drawLine2d( &topFrom, &topTo, GUI_TICKER_FRAME_COLOR );
      Point2I bottomFrom( box.upperL.x + m_corner->width, box.lowerR.y - 1 );
      Point2I bottomTo( box.lowerR.x - m_corner->width, box.lowerR.y - 1 );
      sfc->drawLine2d( &bottomFrom, &bottomTo, GUI_TICKER_FRAME_COLOR );
   }
}

//@WRITTEN 0x004e1880 SimGui::GuiTickerControl::loadStateBitmapSet
void GuiTickerControl::loadStateBitmapSet()
{
   for( Int32 i = 1; i < GUI_TICKER_STATE_COUNT + 1; i++ )
   {
      m_stateBitmaps[ i ] = SimResource::loadByTag( manager, ssTickerStateBitmapTags[ i - 1 ], true );
      m_stateBitmaps[ i ]->attribute |= BMA_TRANSPARENT;
   }
   m_corner = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   m_font = SimResource::loadByTag( manager, IDFNT_LUCIDA_10_2, true );
}

//@WRITTEN 0x004e1944 SimGui::GuiTickerControl::read
Persistent::Base::Error GuiTickerControl::read( StreamIO &sio, int version, int user )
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

//@WRITTEN 0x004e19f4 SimGui::GuiTickerControl::write
Persistent::Base::Error GuiTickerControl::write( StreamIO &sio, int version, int user )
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
