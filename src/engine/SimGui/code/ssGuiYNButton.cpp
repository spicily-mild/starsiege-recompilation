#include <g_bitmap.h>
#include <g_surfac.h>
#include "soundFX.h"
#include "guiYNButton.h"
#include "ssTags.h"

namespace SimGui
{

#define YN_FRAME_COUNT            7
#define YN_TEXT_VPOS_DELTA        -2
#define YN_FILL_BRIGHT            0xef       // the half that matches the state
#define YN_FILL_DIM               0xf0
#define YN_LINE_FOCUSED           0xec
#define YN_LINE_ACTIVE            0xee
#define YN_LINE_INACTIVE          0xf1

// The seven frames: inactive, then three for the unselected half (idle, focused, pressed), then three for the selected half.
#define YN_FRAME_INACTIVE         0
#define YN_FRAME_OFF_IDLE         1
#define YN_FRAME_OFF_FOCUSED      2
#define YN_FRAME_OFF_PRESSED      3
#define YN_FRAME_ON_IDLE          4
#define YN_FRAME_ON_FOCUSED       5
#define YN_FRAME_ON_PRESSED       6

// SimpleText's constructor, then the frames Resource cleared, the cursor tag, active, the two messages and the state.
//@WRITTEN 0x004dd3d4 GuiYNButton::GuiYNButton
GuiYNButton::GuiYNButton()
{
   setSelectedCursorTag( IDCUR_HAND );
   active = true;
   m_yesMessage = 0;
   m_noMessage = 0;
   m_state = true;
}

// The message of the current state goes to the responder chain.
//@WRITTEN 0x004dd424 GuiYNButton::onAction
void GuiYNButton::onAction()
{
   if( active )
      static_cast<Responder *>( this )->onMessage( this, m_state ? m_yesMessage : m_noMessage );
}

// The pointer entering an active control clicks (when the sound manager exists).
//@WRITTEN 0x004dd454 GuiYNButton::onMouseEnter
void GuiYNButton::onMouseEnter( const Event &event )
{
   if( active )
   {
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   }
   Responder::onMouseEnter( event );
}

// A press takes the mouse and the focus, and the half it landed in becomes the state.
//@WRITTEN 0x004dd48c GuiYNButton::onMouseDown
void GuiYNButton::onMouseDown( const Event &event )
{
   if( !active )
   {
      SimpleText::onMouseDown( event );
      return;
   }
   root->mouseLock( this );
   root->makeFirstResponder( this );
   stateDepressed = true;
   Point2I local = globalToLocalCoord( event.ptMouse );
   m_state = ( extent.x >> 1 ) >= local.x;
}

// Return flips the state unless the mouse holds the control.
//@WRITTEN 0x004dd4f4 GuiYNButton::onKeyDown
void GuiYNButton::onKeyDown( const Event &event )
{
   if( !active || event.diKeyCode != DIK_RETURN )
   {
      SimpleText::onKeyDown( event );
      return;
   }
   if( root->getMouseLockedControl() != this )
   {
      m_state = !m_state;
      stateDepressed = true;
   }
}

// Both halves, once both fonts are loaded.
//@WRITTEN 0x004dd538 GuiYNButton::onRender
void GuiYNButton::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( (bool)hFont && (bool)hFontHL )
   {
      drawYesHalf( sfc, offset );
      drawNoHalf( sfc, offset );
   }
}

// The left half: the frame bitmap at the control's corner, the fill and three frame lines beside it, and the YES label in the middle
// of what is left.
//@WRITTEN 0x004dd5bc GuiYNButton::drawYesHalf
void GuiYNButton::drawYesHalf( GFXSurface *sfc, Point2I offset )
{
   GFXBitmap *bmp;
   bool focused = ( static_cast<Responder *>( this ) == root->getFirstResponder() );
   if( active )
   {
      if( m_state )
      {
         if( focused )
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( stateDepressed ? YN_FRAME_ON_PRESSED : YN_FRAME_ON_FOCUSED );
         }
         else
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( YN_FRAME_ON_IDLE );
         }
      }
      else
      {
         if( focused )
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( stateDepressed ? YN_FRAME_OFF_PRESSED : YN_FRAME_OFF_FOCUSED );
         }
         else
            bmp = m_frames->getBitmap( YN_FRAME_OFF_IDLE );
      }
   }
   else
   {
      bmp = m_frames->getBitmap( YN_FRAME_INACTIVE );
   }
   RectI r( bmp->width + offset.x - 1, offset.y + 1, ( extent.x >> 1 ) + offset.x - 1, offset.y + extent.y - 2 );
   sfc->drawRect2d_f( &r, m_state ? YN_FILL_BRIGHT : YN_FILL_DIM );
   r.upperL.x--;
   r.upperL.y--;
   r.lowerR.x++;
   r.lowerR.y++;
   DWORD color = active ? ( ( root->getFirstResponder() == static_cast<Responder *>( this ) ) ? YN_LINE_FOCUSED : YN_LINE_ACTIVE ) : YN_LINE_INACTIVE;
   Point2I a( r.upperL.x + 2, r.upperL.y );
   Point2I b( r.lowerR.x, r.upperL.y );
   sfc->drawLine2d( &a, &b, color );
   a.y = r.lowerR.y;
   b.y = r.lowerR.y;
   sfc->drawLine2d( &a, &b, color );
   a.x = r.lowerR.x;
   a.y = r.upperL.y;
   b = r.lowerR;
   sfc->drawLine2d( &a, &b, color );
   Point2I at( offset.x, offset.y );
   sfc->drawBitmap2d( bmp, &at, GFX_FLIP_NONE );
   r.upperL.x += 4;
   r.upperL.y += 4;
   r.upperL.x += 2;
   r.lowerR.x -= 4;
   r.lowerR.y -= 4;
   const char *label = SimTagDictionary::getString( manager, IDSTR_YES );
   Int32 labelWidth = hFont->getStrWidth( label );
   Point2I text( ( ( r.lowerR.x - r.upperL.x - labelWidth ) >> 1 ) + r.upperL.x,
                 ( ( ( r.lowerR.y - r.upperL.y ) - hFont->getHeight() ) >> 1 ) + r.upperL.y + textVPosDelta );
   GFXFont *font = m_state ? hFontHL : hFont;
   sfc->drawText_p( font, &text, label );
}

// The right half, mirrored: the frame bitmap at the right edge, the lines to its left, the NO label.
//@WRITTEN 0x004dd97c GuiYNButton::drawNoHalf
void GuiYNButton::drawNoHalf( GFXSurface *sfc, Point2I offset )
{
   GFXBitmap *bmp;
   bool focused = ( static_cast<Responder *>( this ) == root->getFirstResponder() );
   GFXFont *font;
   if( active )
   {
      if( !m_state )
      {
         if( focused )
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( stateDepressed ? YN_FRAME_ON_PRESSED : YN_FRAME_ON_FOCUSED );
         }
         else
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( YN_FRAME_ON_IDLE );
         }
      }
      else
      {
         if( focused )
         {
            GFXBitmapArray &frames = *m_frames;
            bmp = frames.getBitmap( stateDepressed ? YN_FRAME_OFF_PRESSED : YN_FRAME_OFF_FOCUSED );
         }
         else
            bmp = m_frames->getBitmap( YN_FRAME_OFF_IDLE );
      }
   }
   else
      bmp = m_frames->getBitmap( YN_FRAME_INACTIVE );

   RectI r( ( extent.x >> 1 ) + offset.x + 2, offset.y + 1, offset.x + extent.x - bmp->width, offset.y + extent.y - 2 );
   sfc->drawRect2d_f( &r, !m_state ? YN_FILL_BRIGHT : YN_FILL_DIM );
   r.upperL.x--;
   r.upperL.y--;
   r.lowerR.x++;
   r.lowerR.y++;
   DWORD color = active ? ( ( root->getFirstResponder() == static_cast<Responder *>( this ) ) ? YN_LINE_FOCUSED : YN_LINE_ACTIVE ) : YN_LINE_INACTIVE;
   Point2I a( r.upperL.x, r.upperL.y );
   Point2I b( r.lowerR.x - 2, r.upperL.y );
   sfc->drawLine2d( &a, &b, color );
   a.y = r.lowerR.y;
   b.y = r.lowerR.y;
   sfc->drawLine2d( &a, &b, color );
   a.set( r.upperL.x, r.upperL.y );
   b.set( r.upperL.x, r.lowerR.y );
   sfc->drawLine2d( &a, &b, color );
   Point2I at( offset.x + extent.x - bmp->width, offset.y );
   sfc->drawBitmap2d( bmp, &at, GFX_FLIP_X );
   r.upperL.x += 4;
   r.upperL.y += 4;
   r.lowerR.x -= 4;
   r.lowerR.y -= 4;
   r.lowerR.x -= 2;
   const char *label = SimTagDictionary::getString( manager, IDSTR_NO );
   Int32 labelWidth = hFont->getStrWidth( label );
   Point2I text( ( ( r.lowerR.x - r.upperL.x - labelWidth ) >> 1 ) + r.upperL.x,
                 ( ( ( r.lowerR.y - r.upperL.y ) - hFont->getHeight() ) >> 1 ) + r.upperL.y + textVPosDelta );
   font = !m_state ? hFontHL : hFont;
   sfc->drawText_p( font, &text, label );
}

//@WRITTEN 0x004ddd64 GuiYNButton::inspectRead
void GuiYNButton::inspectRead( Inspect *insp )
{
   SimpleText::inspectRead( insp );
   insp->read( IDITG_YES_MESG, NULL, NULL, m_yesMessage );
   insp->read( IDITG_NO_MESG, NULL, NULL, m_noMessage );
}

//@WRITTEN 0x004dddd0 GuiYNButton::inspectWrite
void GuiYNButton::inspectWrite( Inspect *insp )
{
   SimpleText::inspectWrite( insp );
   insp->write( IDITG_YES_MESG, true, "*", m_yesMessage );
   insp->write( IDITG_NO_MESG, true, "*", m_noMessage );
}

// The two fonts and the vertical text nudge, SimpleText's onAdd, then the frames.
//@WRITTEN 0x004dde80 GuiYNButton::onAdd
bool GuiYNButton::onAdd()
{
   fontNameTag = IDFNT_FONTIS_12_2;
   fontNameTagHL = IDFNT_FONTIS_12_1;
   textVPosDelta = YN_TEXT_VPOS_DELTA;
   if( !SimpleText::onAdd() )
      return false;
   loadFrames( IDPBA_TOGGLE_BTN );
   return true;
}

// The frame array by tag out of the resource manager, each of the seven frames transparent; the control is as tall as frame 0.
//@WRITTEN 0x004ddec0 GuiYNButton::loadFrames
void GuiYNButton::loadFrames( Int32 tag )
{
   if( manager )
   {
      ResourceManager *rm = SimResource::get( manager );
      if( rm )
      {
         const char *name = SimTagDictionary::getString( manager, tag );
         m_frames = rm->load( name, true );
         for( Int32 i = 0; i < YN_FRAME_COUNT; i++ )
            m_frames->getBitmap( i )->attribute |= BMA_TRANSPARENT;
         extent.y = m_frames->getBitmap( 0 )->height;
      }
   }
}

// The YES message, the NO message, then SimpleText's.
//@WRITTEN 0x004ddfb4 GuiYNButton::write
Persistent::Base::Error GuiYNButton::write( StreamIO &sio, int version, int user )
{
   sio.write( m_yesMessage );
   sio.write( m_noMessage );
   return SimpleText::write( sio, version, user );
}

//@WRITTEN 0x004de010 GuiYNButton::read
Persistent::Base::Error GuiYNButton::read( StreamIO &sio, int version, int user )
{
   sio.read( &m_yesMessage );
   sio.read( &m_noMessage );
   return SimpleText::read( sio, version, user );
}

// 'ESyn' IMPLEMENT_PERSISTENT_TAG lives in simGuiPersTags.cpp.

}  // namespace SimGui

