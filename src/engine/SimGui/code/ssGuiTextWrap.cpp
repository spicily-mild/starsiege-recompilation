//
// ssGuiTextWrap.cpp -- SimGui::GuiTextWrap ('Gftw'), the wrapped-text control the campaign shell screens build at
// run time; the .gui loader builds it too.  Declared in inc/ssGuiTextWrap.h.
//
#include "guiTextWrap.h"
#include "simResource.h"
#include "g_surfac.h"
#include "editor.strings.h"
#include "ssTags.h"

namespace SimGui
{

#define TEXTWRAP_FRAME_COLOR         0xec       // the palette index of the focus frame's edges

// The GuiTextWrap constructor: TextWrap's, then the hand cursor, no line spacing, a 5 by 4 inset, an active
// control, and an empty corner bitmap.
//@WRITTEN 0x00501b48 SimGui::GuiTextWrap::GuiTextWrap
GuiTextWrap::GuiTextWrap()
{
   onSelectedCursorTag = IDCUR_HAND;
   lineSpacing = 0;
   inset.set( 5, 4 );
   active = true;
   m_corner = 0;
   m_focusEntry = false;
}

// The implicit destructor: Resource<GFXBitmap>'s release of the corner bitmap, TextWrap's members, then Control's.
//@WRITTEN 0x004ce564 SimGui::GuiTextWrap::~GuiTextWrap
// (no body: the compiler-generated destructor)

// Load the focus frame's corner bitmap.
//@WRITTEN 0x00501bbc SimGui::GuiTextWrap::onAdd
bool GuiTextWrap::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_corner = SimResource::loadByTag( manager, IDBMP_TW_CRNR, true );
   return true;
}

// While this entry is the first responder: the corner bitmap in each corner of the control (flipped to suit), the left and right
// edges between the corners and the top and bottom edges, all in the frame colour.  Then the text.
//@WRITTEN 0x00501c00 SimGui::GuiTextWrap::onRender
void GuiTextWrap::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( static_cast<Responder *>( this ) == root->getFirstResponder() )
      if( (bool)m_corner )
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
         sfc->drawRect2d( &leftEdge, TEXTWRAP_FRAME_COLOR );
         RectI rightEdge;
         rightEdge.upperL( box.lowerR.x - 1, box.upperL.y + m_corner->height );
         rightEdge.lowerR( box.lowerR.x - 2, box.lowerR.y - m_corner->height );
         sfc->drawRect2d( &rightEdge, TEXTWRAP_FRAME_COLOR );
         Point2I topFrom( box.upperL.x + m_corner->width, box.upperL.y );
         Point2I topTo( box.lowerR.x - m_corner->width, box.upperL.y );
         sfc->drawLine2d( &topFrom, &topTo, TEXTWRAP_FRAME_COLOR );
         Point2I bottomFrom( box.upperL.x + m_corner->width, box.lowerR.y - 1 );
         Point2I bottomTo( box.lowerR.x - m_corner->width, box.lowerR.y - 1 );
         sfc->drawLine2d( &bottomFrom, &bottomTo, TEXTWRAP_FRAME_COLOR );
      }
   Parent::onRender( sfc, offset, updateRect );
}


//@WRITTEN 0x00501eb0 SimGui::GuiTextWrap::inspectRead
void GuiTextWrap::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_ALIGNMENT, textVPosDelta );
}


//@WRITTEN 0x00501eec SimGui::GuiTextWrap::inspectWrite
void GuiTextWrap::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_ALIGNMENT, textVPosDelta );
}

// Nine zero values (the persisted form's leading spares), then the text's vertical delta, then TextWrap's.
//@WRITTEN 0x00501f2c SimGui::GuiTextWrap::write
Persistent::Base::Error GuiTextWrap::write( StreamIO &sio, int version, int user )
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
   sio.write( textVPosDelta );
   return Parent::write( sio, version, user );
}

// Nine discarded values, then the text's vertical delta, then TextWrap's.
//@WRITTEN 0x00502018 SimGui::GuiTextWrap::read
Persistent::Base::Error GuiTextWrap::read( StreamIO &sio, int version, int user )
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
   sio.read( &textVPosDelta );
   return Parent::read( sio, version, user );
}

// A focusable entry only records that the press landed on it (onMouseUp acts); any other entry behaves as an ActiveCtrl and
// fires at once.
//@WRITTEN 0x005020dc SimGui::GuiTextWrap::onMouseDown
void GuiTextWrap::onMouseDown( const Event &event )
{
   if( m_focusEntry )
   {
      if( inHitArea( globalToLocalCoord( event.ptMouse ) ) )
         stateDepressed = true;
      return;
   }
   Parent::onMouseDown( event );
   onAction();
}


//@WRITTEN 0x0050212c SimGui::GuiTextWrap::onMouseUp
void GuiTextWrap::onMouseUp( const Event &event )
{
   if( m_focusEntry )
   {
      if( stateDepressed )
      {
         stateDepressed = false;
         onAction();
      }
      return;
   }
   if( !active )
   {
      Parent::onMouseUp( event );
      return;
   }
   if( root->getMouseLockedControl() == this )
   {
      root->mouseUnlock();
      root->rootMouseMove( event );
   }
   if( stateDepressed )
      stateDepressed = false;
   setUpdate();
}

}  // namespace SimGui

// Gftw: SimGui::GuiTextWrap's IMPLEMENT_PERSISTENT_TAG (getClass) is in simGuiPersTags.cpp, where the original one sits.
