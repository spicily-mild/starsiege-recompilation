//--------------------------------------------------------------------------------------------
// ssGuiScanxEntry.cpp -- SimGui::GuiScanxEntry (inc/ssGuiScanxEntry.h):
// one entry of the scan-X list, a sibling of GuiEncyEntry (ssGuiEncyEntry.cpp) with a state icon.
// The module opens with the same header statics as its neighbours; the thunks after read
// are the compiler's, for the Responder base.
//--------------------------------------------------------------------------------------------

#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "ssGuiScanxEntry.h"
#include "ssGuiSummaryControls.h"
#include "ssTags.h"
#include "simGuiTextWrap.h"
#include "darkstar.strings.h"
#include <stdlib.h>
#include <string.h>
#include <g_surfac.h>

#include <ssCampaignSquadState.h>

namespace SimGui
{

enum { SCANX_MSG_CANCEL = IDSTR_CANCEL };        // the cancel button's tag; onAction sends it to the siblings
enum { SCANX_FRAME_COLOR = 0xec };
enum { SCANX_TEXT_GUTTER = 0x32 };          // the fixed gutter left of the wrapped text

//@ 0x005034b8
GuiScanxEntry::GuiScanxEntry()
{
   onSelectedCursorTag = IDCUR_HAND;
   m_fontTag = IDFNT_LUCIDA_9_2;
   m_lineHeight = 0;
   m_baselineAdjust = 4;
   m_textTag = 0;
   m_text = NULL;
   extent.set( 100, 25 );
   m_margin.set( 4, 6 );
   m_pad.set( 0, 1 );
   m_cornerBitmap = (ResourceObject *) 0;
   m_dirty = false;
}

// The state the entry shows picks its icon; the arms are in the order of the compare chain.
//@ 0x005035a0
void GuiScanxEntry::setEntry( Int32 type, Int32 date, const char *text )
{
   m_textTag = date;
   m_text = text;
   Int32 iconTag = 0;
   switch( type )
   {
      case IDSTR_SCANX_NEWSNET:  iconTag = IDBMP_SCANX_IMP_LARGE;  break;
      case IDSTR_SCANX_MARS:  iconTag = IDBMP_SCANX_RBL_LARGE;  break;
      case IDSTR_SCANX_CYBRID:  iconTag = IDBMP_SCANX_CYB_LARGE;  break;
      case IDSTR_SCANX_ALLI:  iconTag = IDBMP_SCANX_ALLI_LARGE;  break;
      case IDSTR_SCANX_INQU:  iconTag = IDBMP_SCANX_INQU_LARGE;  break;
      case IDSTR_SCANX_MACH:  iconTag = IDBMP_SCANX_MACH_LARGE;  break;
      case IDSTR_SCANX_MELAN:  iconTag = IDBMP_SCANX_MELAN_LARGE;  break;
      case IDSTR_SCANX_NAVY:  iconTag = IDBMP_SCANX_NAVY_LARGE;  break;
      case IDSTR_SCANX_ORBIT:  iconTag = IDBMP_SCANX_ORBIT_LARGE;  break;
      case IDSTR_SCANX_VENUS:  iconTag = IDBMP_SCANX_VENUS_LARGE;  break;
      case IDSTR_SCANX_POLICE:  iconTag = IDBMP_SCANX_POLICE_LARGE;  break;
      case IDSTR_SCANX_PROVOCATEURS:  iconTag = IDBMP_SCANX_PROV_LARGE;  break;
      case IDSTR_SCANX_DYSTOPIAN:  iconTag = IDBMP_SCANX_DYSTOPIAN_LARGE;  break;
      case IDSTR_SCANX_CARDINAL:  iconTag = IDBMP_SCANX_CARDINAL_LARGE;  break;
   }
   if( iconTag )
      m_iconBitmap = SimResource::loadByTag( manager, iconTag, true );
   reflow();
}

//@ 0x005036c0
void GuiScanxEntry::reflow()
{
   setUpdate();
   wrapText( m_font, m_text, extent.x - SCANX_TEXT_GUTTER - m_margin.x - m_margin.x - m_margin.x, m_lineStart, m_lineLen );
   extent.y = getMinYExtent();
}

//@ 0x0050371c
void GuiScanxEntry::editResized()
{
   Parent::editResized();
   reflow();
}

//@ 0x00503730
void GuiScanxEntry::setFont( Int32 tag )
{
   m_fontTag = tag;
   m_font = SimResource::loadByTag( manager, m_fontTag, true );
   reflow();
}

//@ 0x00503770
void GuiScanxEntry::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Parent::resize( newPosition, newExtent );
   reflow();
}

//@ 0x00503784
DWORD GuiScanxEntry::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case SCANX_MSG_CANCEL:
         m_dirty = false;
         reflow();
         return 1;
   }
   return Responder::onMessage( sender, msg );
}

//@ 0x005037ac
Int32 GuiScanxEntry::getMinYExtent()
{
   Int32 numLines = m_lineStart.size();
   if( !numLines || !(bool) m_font )
      return 0;
   Int32 height = m_font->getHeight() * ( numLines + 1 ) + numLines * m_lineHeight + m_margin.y + m_margin.y;
   Int32 least = m_margin.y + m_margin.y + SCANX_TEXT_GUTTER;
   height = max( least, height );
   return height;
}

//@ 0x00503848
void GuiScanxEntry::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   drawIconAtMargin( sfc, offset );
   drawDateAtIndent( sfc, offset );
   drawFontTextRow( sfc, offset );
   drawLabelWithBitmap( sfc, offset );
}

//@ 0x00503888
void GuiScanxEntry::drawIconAtMargin( GFXSurface *sfc, const Point2I &offset )
{
   if( (bool) m_iconBitmap )
   {
      Point2I at( offset.x + m_margin.x, offset.y + m_margin.y );
      sfc->drawBitmap2d( m_iconBitmap, &at, GFX_FLIP_NONE );
   }
}

//@ 0x005038f4
void GuiScanxEntry::drawDateAtIndent( GFXSurface *sfc, const Point2I &offset )
{
   if( !(bool) m_font )
      return;
   Point2I at;
   char text[ 32 ];
   at.set( offset.x + m_margin.x + m_margin.x + SCANX_TEXT_GUTTER, offset.y + m_margin.y );
   at.y -= ( m_font->getHeight() - m_font->fi.baseline ) + m_baselineAdjust;
   formatCampaignDate( m_textTag, text );
   sfc->drawText_p( m_font, &at, text );
}

//@ 0x005039ac
void GuiScanxEntry::drawFontTextRow( GFXSurface *sfc, const Point2I &offset )
{
   if( ( (bool) m_font && m_text ) || m_lineStart.size() )
   {
      Int32 height = m_font->getHeight();
      Point2I at;
      char text[ 256 ];
      at.x = offset.x + m_margin.x + m_margin.x + SCANX_TEXT_GUTTER;
      at.y = offset.y + m_margin.y + m_lineHeight;
      at.y -= m_baselineAdjust - m_font->fi.baseline;
      for( Int32 i = 0; i < m_lineStart.size(); i++ )
      {
         strncpy( text, m_text + m_lineStart[ i ], m_lineLen[ i ] );
         text[ m_lineLen[ i ] ] = '\0';
         sfc->drawText_p( m_font, &at, text );
         at.y += height + m_lineHeight;
      }
   }
}

//@ 0x00503ad0
void GuiScanxEntry::drawLabelWithBitmap( GFXSurface *sfc, const Point2I &offset )
{
   if( m_dirty && (bool) m_cornerBitmap )
   {
      RectI box( offset.x + m_pad.x, offset.y + m_pad.y, offset.x + extent.x - m_pad.x, offset.y + extent.y - m_pad.y );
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
      sfc->drawRect2d( &leftEdge, SCANX_FRAME_COLOR );
      RectI rightEdge;
      rightEdge.upperL( box.lowerR.x - 1, box.upperL.y + m_cornerBitmap->height );
      rightEdge.lowerR( box.lowerR.x - 2, box.lowerR.y - m_cornerBitmap->height );
      sfc->drawRect2d( &rightEdge, SCANX_FRAME_COLOR );
      Point2I topFrom( box.upperL.x + m_cornerBitmap->width, box.upperL.y );
      Point2I topTo( box.lowerR.x - m_cornerBitmap->width, box.upperL.y );
      sfc->drawLine2d( &topFrom, &topTo, SCANX_FRAME_COLOR );
      Point2I bottomFrom( box.upperL.x + m_cornerBitmap->width, box.lowerR.y - 1 );
      Point2I bottomTo( box.lowerR.x - m_cornerBitmap->width, box.lowerR.y - 1 );
      sfc->drawLine2d( &bottomFrom, &bottomTo, SCANX_FRAME_COLOR );
   }
}

//@ 0x00503da8
bool GuiScanxEntry::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   setFont( m_fontTag );
   m_cornerBitmap = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   return true;
}

//@ 0x00503df8
void GuiScanxEntry::onAction()
{
   m_dirty = true;
   messageSiblings( SCANX_MSG_CANCEL );
   ActiveCtrl::onAction();
}

//@ 0x00503e18
void GuiScanxEntry::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_fontTag );
   insp->read( IDITG_LINE_SPACING, m_lineHeight );
   setFont( m_fontTag );
}

//@ 0x00503e88
void GuiScanxEntry::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32) m_fontTag );
   insp->write( IDITG_LINE_SPACING, m_lineHeight );
}

//@ 0x00503f00
Persistent::Base::Error GuiScanxEntry::write( StreamIO &sio, int version, int user )
{
   sio.write( m_fontTag );
   sio.write( m_lineHeight );
   return Parent::write( sio, version, user );
}

//@ 0x00503f5c
Persistent::Base::Error GuiScanxEntry::read( StreamIO &sio, int version, int user )
{
   sio.read( &m_fontTag );
   sio.read( &m_lineHeight );
   return Parent::read( sio, version, user );
}

}  // namespace SimGui
