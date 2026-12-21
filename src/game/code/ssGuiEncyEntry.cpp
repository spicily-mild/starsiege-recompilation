//--------------------------------------------------------------------------------------------
// ssGuiEncyEntry.cpp -- SimGui::GuiEncyEntry (inc/ssGuiEncyEntry.h): one
// entry of the encyclopedia, a framed block of wrapped text.  The module opens with the header
// statics (the armour, axis, sensor and timer helpers every module of this period carries),
// then the class in address order; the vtable holds all of them.  The
// thunks after read are the compiler's, for the Responder base.
//--------------------------------------------------------------------------------------------

#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "ssGuiEncyEntry.h"
#include "ssTags.h"
#include "simGuiTextWrap.h"
#include "darkstar.strings.h"
#include <string.h>
#include <g_surfac.h>

#include <ssCampaignSquadState.h>

namespace SimGui
{

enum { ENCY_MSG_CANCEL = IDSTR_CANCEL };         // the cancel button's tag; onAction sends it to the siblings
enum { ENCY_RULE_COLOR = 0xee, ENCY_RULE_DATE_RIGHT = 0x4f, ENCY_RULE_TEXT_LEFT = 0x51 };
enum { ENCY_FRAME_COLOR = 0xec };

//@ 0x00502920
GuiEncyEntry::GuiEncyEntry()
{
   onSelectedCursorTag = IDCUR_HAND;
   m_fontTag = IDFNT_LUCIDA_9_2;
   m_lineHeight = 0;
   m_textLift = 1;
   m_textTag = 0;
   m_text = NULL;
   extent.set( 100, 25 );
   m_margin.set( 8, 4 );
   m_pad.set( 2, 3 );
   m_cornerBitmap = (ResourceObject *) 0;
   m_dirty = false;
}

//@ 0x00502a00
void GuiEncyEntry::setEntry( Int32 date, const char *text )
{
   m_textTag = date;
   m_text = text;
   reflow();
}

//@ 0x00502a14
void GuiEncyEntry::reflow()
{
   setUpdate();
   wrapText( m_font, m_text, extent.x - 0x50 - m_margin.x - m_margin.x, m_lineStart, m_lineLen );
   extent.y = getMinYExtent();
}

//@WRITTEN 0x00502adc SimGui::GuiEncyEntry::editResized
void GuiEncyEntry::editResized()
{
   Parent::editResized();
   reflow();
}

//@WRITTEN 0x00502af0 SimGui::GuiEncyEntry::setFont
void GuiEncyEntry::setFont( Int32 tag )
{
   m_fontTag = tag;
   m_font = SimResource::loadByTag( manager, m_fontTag, true );
   reflow();
}

//@WRITTEN 0x00502b30 SimGui::GuiEncyEntry::resize
void GuiEncyEntry::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Parent::resize( newPosition, newExtent );
   reflow();
}

//@WRITTEN 0x00502b44 SimGui::GuiEncyEntry::onMessage
DWORD GuiEncyEntry::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case ENCY_MSG_CANCEL:
         m_dirty = false;
         reflow();
         return 1;
   }
   return Responder::onMessage( sender, msg );
}

//@WRITTEN 0x00502b6c SimGui::GuiEncyEntry::onRender
void GuiEncyEntry::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   drawControlBorderBox( sfc, offset );
   drawFontTextAtIndent( sfc, offset );
   drawFontTextRow( sfc, offset );
   drawLabelWithBitmap( sfc, offset );
}

//@ 0x00502bac
void GuiEncyEntry::drawControlBorderBox( GFXSurface *sfc, const Point2I &offset )
{
   RectI box( offset.x, offset.y, offset.x + extent.x, offset.y + extent.y );
   Point2I from( box.upperL.x, box.upperL.y );
   Point2I to( box.lowerR.x, box.upperL.y );
   sfc->drawLine2d( &from, &to, ENCY_RULE_COLOR );
   Point2I ruleFrom, ruleTo;
   ruleFrom.set( box.upperL.x + ENCY_RULE_DATE_RIGHT, box.upperL.y );
   ruleTo.set( box.upperL.x + ENCY_RULE_DATE_RIGHT, box.lowerR.y );
   sfc->drawLine2d( &ruleFrom, &ruleTo, ENCY_RULE_COLOR );
   ruleFrom.set( box.upperL.x + ENCY_RULE_TEXT_LEFT, box.upperL.y );
   ruleTo.set( box.upperL.x + ENCY_RULE_TEXT_LEFT, box.lowerR.y );
   sfc->drawLine2d( &ruleFrom, &ruleTo, ENCY_RULE_COLOR );
   Point2I bottomFrom( box.upperL.x, box.lowerR.y - 1 );
   Point2I bottomTo( box.lowerR.x, box.lowerR.y - 1 );
   sfc->drawLine2d( &bottomFrom, &bottomTo, ENCY_RULE_COLOR );
}

//@ 0x00502cc4
void GuiEncyEntry::drawFontTextAtIndent( GFXSurface *sfc, const Point2I &offset )
{
   if( !(bool) m_font )
      return;
   Point2I at;
   char text[ 32 ];
   at.set( offset.x + m_margin.x, offset.y + m_margin.y );
   at.y -= ( m_font->getHeight() - m_font->fi.baseline ) + m_textLift;
   formatCampaignDate( m_textTag, text );
   sfc->drawText_p( m_font, &at, text );
}

//@ 0x00502d70
void GuiEncyEntry::drawFontTextRow( GFXSurface *sfc, const Point2I &offset )
{
   if( (bool) m_font && m_text && m_lineStart.size() )
   {
      Int32 height = m_font->getHeight();
      Point2I at;
      char text[ 256 ];
      at.x = offset.x + m_margin.x + ENCY_RULE_TEXT_LEFT;
      at.y = offset.y + m_margin.y;
      at.y -= ( height - m_font->fi.baseline ) + m_textLift;
      for( Int32 i = 0; i < m_lineStart.size(); i++ )
      {
         strncpy( text, m_text + m_lineStart[ i ], m_lineLen[ i ] );
         text[ m_lineLen[ i ] ] = '\0';
         sfc->drawText_p( m_font, &at, text );
         at.y += height + m_lineHeight;
      }
   }
}

//@ 0x00502e98
void GuiEncyEntry::drawLabelWithBitmap( GFXSurface *sfc, const Point2I &offset )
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
      sfc->drawRect2d( &leftEdge, ENCY_FRAME_COLOR );
      RectI rightEdge;
      rightEdge.upperL( box.lowerR.x - 1, box.upperL.y + m_cornerBitmap->height );
      rightEdge.lowerR( box.lowerR.x - 2, box.lowerR.y - m_cornerBitmap->height );
      sfc->drawRect2d( &rightEdge, ENCY_FRAME_COLOR );
      Point2I topFrom( box.upperL.x + m_cornerBitmap->width, box.upperL.y );
      Point2I topTo( box.lowerR.x - m_cornerBitmap->width, box.upperL.y );
      sfc->drawLine2d( &topFrom, &topTo, ENCY_FRAME_COLOR );
      Point2I bottomFrom( box.upperL.x + m_cornerBitmap->width, box.lowerR.y - 1 );
      Point2I bottomTo( box.lowerR.x - m_cornerBitmap->width, box.lowerR.y - 1 );
      sfc->drawLine2d( &bottomFrom, &bottomTo, ENCY_FRAME_COLOR );
   }
}

//@ 0x00503170
bool GuiEncyEntry::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   setFont( m_fontTag );
   m_cornerBitmap = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   return true;
}

//@WRITTEN 0x005031c0 SimGui::GuiEncyEntry::onAction
void GuiEncyEntry::onAction()
{
   m_dirty = true;
   messageSiblings( ENCY_MSG_CANCEL );
   ActiveCtrl::onAction();
}

//@ 0x005031e0
void GuiEncyEntry::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_fontTag );
   insp->read( IDITG_LINE_SPACING, m_lineHeight );
   setFont( m_fontTag );
}

//@ 0x00503250
void GuiEncyEntry::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT, (Int32) m_fontTag );
   insp->write( IDITG_LINE_SPACING, m_lineHeight );
}

//@ 0x005032c8
Persistent::Base::Error GuiEncyEntry::write( StreamIO &sio, int version, int user )
{
   sio.write( m_fontTag );
   sio.write( m_lineHeight );
   return Parent::write( sio, version, user );
}

//@ 0x00503324
Persistent::Base::Error GuiEncyEntry::read( StreamIO &sio, int version, int user )
{
   sio.read( &m_fontTag );
   sio.read( &m_lineHeight );
   return Parent::read( sio, version, user );
}

}  // namespace SimGui
