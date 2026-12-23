#include "ssInputBindList.h"


#include "fearGuiSlider.h"
#include "cdAudio.h"
#include "soundFX.h"
#include "gOGLSfc.h"

extern CDAudio *getRedbookDevice();
extern void loadModule( const char *name );          // ssCmdLineJoin.cpp, (setResourceSearchPath)
extern void applyVolumeToCurrentSound( float vol );
namespace Sfx
{
   extern float convertFromLinear( float vol );
}


namespace SimGui
{

#define SLIDER_FRAME_COUNT         13
#define SLIDER_TRACK_ENDS          0.0f
#define SLIDER_DEFAULT_FRACTION    0.5f       // the default value's place on the track
#define SLIDER_KEY_STEP            0.05f
#define SLIDER_PAGE_STEP           0.1f
#define SLIDER_TICK_COLOR          0xee

// The frames, as bitmap array indices: four states of the left cap, four of the right, three of the stretched track, then the thumb.
#define SLIDER_LEFT_CAP_INACTIVE   0
#define SLIDER_LEFT_CAP_ACTIVE     1
#define SLIDER_LEFT_CAP_FOCUSED    2          // the slider is the canvas's first responder
#define SLIDER_LEFT_CAP_PRESSED    3          // ... and the key or button is down
#define SLIDER_RIGHT_CAP_INACTIVE  4
#define SLIDER_RIGHT_CAP_ACTIVE    5
#define SLIDER_RIGHT_CAP_FOCUSED   6
#define SLIDER_RIGHT_CAP_PRESSED   7
#define SLIDER_TRACK_INACTIVE      8
#define SLIDER_TRACK_ACTIVE        9
#define SLIDER_TRACK_FOCUSED       10
#define SLIDER_THUMB               11
#define SLIDER_THUMB_HELD          12

#define SLIDER_FIRST_RESPONDER_VOLUME_HALF   0.5f
#define SLIDER_VOLUME_FLOOR        0.0f
#define SLIDER_VOLUME_CEILING      1.0f

#define SLIDER_SIM_CANVAS_NAME     "simCanvas"
#define SLIDER_SET_GAMMA_COMMAND   "setGamma(simCanvas, $pref::Display::gammaValue);"
#define SLIDER_FLUSH_TEXTURES      "flushTextureCache();"
#define SLIDER_GAMMA_VARIABLE      "$pref::Display::gammaValue"
#define SLIDER_CD_VOLUME_VARIABLE  "$pref::CDAudioVolume"
#define SLIDER_MUSIC_VOLUME_VARIABLE  "$pref::2DAudioVolume"
#define SLIDER_POSITIONAL_VOLUME_VARIABLE  "$pref::3DAudioVolume"

// The original size.

// ActiveCtrl's constructor, the frames Resource cleared, then the stores in the image's order.  m_unused is not stored.
//@WRITTEN 0x004df850 GuiSlider::GuiSlider
GuiSlider::GuiSlider()
{
   active = true;
   m_min = SLIDER_TRACK_ENDS;
   m_default = SLIDER_DEFAULT_FRACTION;
   m_max = 1.0f;
   m_keyStep = SLIDER_KEY_STEP;
   m_pageStep = SLIDER_PAGE_STEP;
   m_fraction = 0.0f;
   m_dragging = false;
   m_pageLeft = true;
   setSelectedCursorTag( IDCUR_HAND );
   m_tickColor = SLIDER_TICK_COLOR;
   m_kind = SLIDER_KIND_PLAIN;
}


//@WRITTEN 0x004df8e0 GuiSlider::onAdd
bool GuiSlider::onAdd()
{
   if( !ActiveCtrl::onAdd() )
      return false;
   reloadFramesFromTag( IDPBA_SLIDER );
   return true;
}

// What the slider's value does besides sit in its console variable, by kind.  The gamma is applied by script, and an OpenGL
// surface flushes its texture cache so the textures are rebuilt with it; the CD volume is the redbook device's (inverted); the two sound volumes are
// the value limited to 0..1 in their globals.  The root's content control is repainted after the gamma.
//@WRITTEN 0x004df904 GuiSlider::applyPreferenceEffect
void GuiSlider::applyPreferenceEffect()
{
   switch( m_kind )
   {
      case SLIDER_KIND_PLAIN:
         break;
      case SLIDER_KIND_GAMMA:
         Console->evaluate( SLIDER_SET_GAMMA_COMMAND, true, NULL, 0 );
         if( !m_dragging )
         {
            SimObject *object = manager->findObject( SLIDER_SIM_CANVAS_NAME );
            SimCanvas *canvas = object ? dynamic_cast<SimCanvas *>( object ) : NULL;
            if( canvas && dynamic_cast<OpenGL::Surface *>( canvas->getSurface() ) )
               Console->evaluate( SLIDER_FLUSH_TEXTURES, true, NULL, 0 );
         }
         if( root )
            root->getContentControl()->setUpdate();
         break;
      case SLIDER_KIND_CD_AUDIO_VOLUME:
      {
         CDAudio *device = getRedbookDevice();
         if( device )
            device->setVolume( 1.0f - Console->getFloatVariable( SLIDER_CD_VOLUME_VARIABLE, SLIDER_FIRST_RESPONDER_VOLUME_HALF ) );
         break;
      }
      case SLIDER_KIND_SOUND_MUSIC_VOLUME:
         Sfx::Manager::sm_2dVolumeAtten = getValue();        // the 2D (shell music) volume
         if( Sfx::Manager::sm_2dVolumeAtten < SLIDER_VOLUME_FLOOR )
            Sfx::Manager::sm_2dVolumeAtten = SLIDER_VOLUME_FLOOR;
         if( Sfx::Manager::sm_2dVolumeAtten > SLIDER_VOLUME_CEILING )
            Sfx::Manager::sm_2dVolumeAtten = SLIDER_VOLUME_CEILING;
         applyVolumeToCurrentSound( Sfx::convertFromLinear( Sfx::Manager::sm_2dVolumeAtten ) );
         break;
      case SLIDER_KIND_SOUND_POSITIONAL_VOLUME:
         Sfx::Manager::sm_3dVolumeAtten = getValue();
         if( Sfx::Manager::sm_3dVolumeAtten < SLIDER_VOLUME_FLOOR )
            Sfx::Manager::sm_3dVolumeAtten = SLIDER_VOLUME_FLOOR;
         if( Sfx::Manager::sm_3dVolumeAtten > SLIDER_VOLUME_CEILING )
            Sfx::Manager::sm_3dVolumeAtten = SLIDER_VOLUME_CEILING;
         break;
   }
}

// The slider's console variable, range and default are bound when its screen wakes.
//@WRITTEN 0x004dfad8 GuiSlider::onWake
void GuiSlider::onWake()
{
   bindSliderToPreference( m_min, m_default, m_max, consoleVariable );
}

// The frame array by tag, every one of the thirteen frames transparent.
//@WRITTEN 0x004dfaf8 GuiSlider::reloadFramesFromTag
void GuiSlider::reloadFramesFromTag( Int32 tag )
{
   m_frames = SimResource::loadByTag( manager, tag, true );
   for( Int32 i = 0; i < SLIDER_FRAME_COUNT; i++ )
      m_frames->getBitmap( i )->attribute |= BMA_TRANSPARENT;
}

// Set the value: limited to min..max, then the fraction that value sits at (the default is the middle of the track), then the
// console variable.
//@WRITTEN 0x004dfb80 GuiSlider::setValue
void GuiSlider::setValue( float value )
{
   if( value < m_min )
      value = m_min;
   if( value > m_max )
      value = m_max;
   if( value > m_default )
   {
      float range = m_max - m_default;
      if( range == 0.0f )
         m_fraction = 1.0f;
      else
         m_fraction = ( value - m_default ) / range * 0.5f + 0.5f;
   }
   else
   {
      float range = m_default - m_min;
      if( range == 0.0f )
         m_fraction = 0.0f;
      else
         m_fraction = ( value - m_min ) / range * 0.5f;
   }
   setFloatVariable( value );
}


//@WRITTEN 0x004dfc64 GuiSlider::setFloatVariable
void GuiSlider::setFloatVariable( float value )
{
   Control::setFloatVariable( value );
}

// The value at the fraction: the lower half of the track runs min..default, the upper half default..max.
//@WRITTEN 0x004dfc74 GuiSlider::getValue
float GuiSlider::getValue()
{
   if( m_fraction > 0.5f )
   {
      float range = m_max - m_default;
      return ( m_fraction - 0.5f ) * 2.0f * range + m_default;
   }
   else
   {
      float range = m_default - m_min;
      return m_fraction * 2.0f * range + m_min;
   }
}


//@WRITTEN 0x004dfcec GuiSlider::onKeyDown
void GuiSlider::onKeyDown( const Event &event )
{
   setUpdate();
   if( !adjustByKey( event ) )
      ActiveCtrl::onKeyDown( event );
}


//@WRITTEN 0x004dfd14 GuiSlider::onKeyRepeat
void GuiSlider::onKeyRepeat( const Event &event )
{
   setUpdate();
   if( !adjustByKey( event ) )
      Responder::onKeyRepeat( event );
}

// The arrow keys move the thumb a key step (right adds, left subtracts) of an active slider and say they handled it.
//@WRITTEN 0x004dfd3c GuiSlider::adjustByKey
bool GuiSlider::adjustByKey( const Event &event )
{
   if( active )
   {
      switch( event.diKeyCode )
      {
         case DIK_RIGHT:
            setFraction( m_fraction + m_keyStep );
            setFloatVariable( getValue() );
            applyPreferenceEffect();
            setUpdate();
            return true;
         case DIK_LEFT:
            setFraction( m_fraction - m_keyStep );
            setFloatVariable( getValue() );
            applyPreferenceEffect();
            setUpdate();
            return true;
      }
   }
   return false;
}

// A press on the thumb grabs it; a press elsewhere on the track pages toward the pointer.
//@WRITTEN 0x004dfe40 GuiSlider::onMouseDown
void GuiSlider::onMouseDown( const Event &event )
{
   if( active )
   {
      Point2I local = globalToLocalCoord( event.ptMouse );
      m_dragging = hitTestThumb( local );
      if( !m_dragging )
      {
         m_pageLeft = getThumbOffset() > local.x;
         updateFromMouse( event );
      }
   }
   setUpdate();
   ActiveCtrl::onMouseDown( event );
}

// The pointer entering an active slider clicks.
//@WRITTEN 0x004dfebc GuiSlider::onMouseEnter
void GuiSlider::onMouseEnter( const Event &event )
{
   if( active )
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   Responder::onMouseEnter( event );
}


//@WRITTEN 0x004dfef4 GuiSlider::onMouseUp
void GuiSlider::onMouseUp( const Event &event )
{
   m_dragging = false;
   applyPreferenceEffect();
   setUpdate();
   ActiveCtrl::onMouseUp( event );
}

// A held press keeps paging.
//@WRITTEN 0x004dff1c GuiSlider::onMouseRepeat
void GuiSlider::onMouseRepeat( const Event &event )
{
   updateFromMouse( event );
   setUpdate();
   Responder::onMouseRepeat( event );
}

// A press off the thumb pages the fraction a page step toward the pointer, and stops once the pointer is over the thumb.
//@WRITTEN 0x004dff40 GuiSlider::updateFromMouse
void GuiSlider::updateFromMouse( const Event &event )
{
   if( !m_dragging )
   {
      setUpdate();
      Point2I local = globalToLocalCoord( event.ptMouse );
      Int32 thumbLeft = getThumbOffset();
      Int32 thumbRight = m_frames->getBitmap( SLIDER_THUMB )->width + thumbLeft;
      if( thumbLeft > local.x && m_pageLeft )
      {
         setFraction( m_fraction - m_pageStep );
         setFloatVariable( getValue() );
      }
      else if( thumbRight < local.x && !m_pageLeft )
      {
         setFraction( m_fraction + m_pageStep );
         setFloatVariable( getValue() );
      }
   }
}

// Dragging the grabbed thumb follows the pointer, but only while this slider still holds the mouse.
//@WRITTEN 0x004e0098 GuiSlider::onMouseDragged
void GuiSlider::onMouseDragged( const Event &event )
{
   if( m_dragging )
   {
      if( this == root->getMouseLockedControl() )
      {
         Point2I local = globalToLocalCoord( event.ptMouse );
         setFractionFromDrag( local.x );
      }
      setFraction( m_fraction );
      setFloatVariable( getValue() );
      applyPreferenceEffect();
      setUpdate();
      ActiveCtrl::onMouseDragged( event );
   }
}

// Where the thumb's left edge is: the left cap's width plus the fraction of the track that is clear of both caps and the thumb.
//@WRITTEN 0x004e0150 GuiSlider::getThumbOffset
Int32 GuiSlider::getThumbOffset()
{
   GFXBitmap *cap = m_frames->getBitmap( SLIDER_LEFT_CAP_ACTIVE );
   GFXBitmap *thumb = m_frames->getBitmap( SLIDER_THUMB );
   float track = (float)( extent.x - cap->width * 2 - thumb->width );
   return (Int32)( m_fraction * track ) + cap->width;
}

// The fraction that puts the thumb's centre at the local x.
//@WRITTEN 0x004e01f8 GuiSlider::setFractionFromDrag
void GuiSlider::setFractionFromDrag( Int32 x )
{
   GFXBitmap *cap = m_frames->getBitmap( SLIDER_LEFT_CAP_ACTIVE );
   GFXBitmap *thumb = m_frames->getBitmap( SLIDER_THUMB );
   float track = (float)( extent.x - cap->width * 2 - thumb->width );
   float f = (float)( x - cap->width - ( thumb->width >> 1 ) ) / track;
   setFraction( f );
   setFloatVariable( getValue() );
}

// The thumb's box in the control's own space, tested inclusively.
//@WRITTEN 0x004e0308 GuiSlider::hitTestThumb
bool GuiSlider::hitTestThumb( Point2I pt )
{
   GFXBitmap *thumb = m_frames->getBitmap( SLIDER_THUMB );
   RectI box;
   box.upperL.x = getThumbOffset();
   box.upperL.y = 0;
   box.lowerR( box.upperL.x + thumb->width, thumb->height );
   if( pt.x >= box.upperL.x && pt.x <= box.lowerR.x && pt.y >= box.upperL.y && pt.y <= box.lowerR.y )
      return true;
   return false;
}

// Bind to a console variable: the range and default (kept in order min <= default <= max), the variable's value as the position,
// and the kind from the variable's name.
//@WRITTEN 0x004e039c GuiSlider::bindSliderToPreference
void GuiSlider::bindSliderToPreference( float min, float def, float max, const char *name )
{
   m_min = min;
   m_default = def;
   m_max = max;
   if( m_min > m_max )
      m_min = m_max;
   if( m_default > m_max )
      m_default = m_max;
   if( m_default < m_min )
      m_default = m_min;
   if( name && *name )
   {
      setConsoleVariable( name );
      setValue( Console->getFloatVariable( name, 1.0f ) );
   }
   if( !stricmp( consoleVariable, SLIDER_GAMMA_VARIABLE ) )
      m_kind = SLIDER_KIND_GAMMA;
   else if( !stricmp( consoleVariable, SLIDER_CD_VOLUME_VARIABLE ) )
      m_kind = SLIDER_KIND_CD_AUDIO_VOLUME;
   else if( !stricmp( consoleVariable, SLIDER_MUSIC_VOLUME_VARIABLE ) )
      m_kind = SLIDER_KIND_SOUND_MUSIC_VOLUME;
   else if( !stricmp( consoleVariable, SLIDER_POSITIONAL_VOLUME_VARIABLE ) )
      m_kind = SLIDER_KIND_SOUND_POSITIONAL_VOLUME;
}

// Pull the console variable's current value into the slider and apply it.
//@WRITTEN 0x004e04cc GuiSlider::syncControlToConsoleVariable
void GuiSlider::syncControlToConsoleVariable()
{
   if( consoleVariable[ 0 ] )
   {
      setConsoleVariable( consoleVariable );
      setValue( Console->getFloatVariable( consoleVariable, 1.0f ) );
      applyPreferenceEffect();
      setUpdate();
   }
}


//@WRITTEN 0x004e0518 GuiSlider::onRender
void GuiSlider::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   bool focused = ( static_cast<Responder *>( this ) == root->getFirstResponder() );
   GFXBitmap *leftCap = m_frames->getBitmap( active ? ( focused ? ( stateDepressed ? SLIDER_LEFT_CAP_PRESSED : SLIDER_LEFT_CAP_FOCUSED ) : SLIDER_LEFT_CAP_ACTIVE ) : SLIDER_LEFT_CAP_INACTIVE );
   GFXBitmap *rightCap = m_frames->getBitmap( active ? ( focused ? ( stateDepressed ? SLIDER_RIGHT_CAP_PRESSED : SLIDER_RIGHT_CAP_FOCUSED ) : SLIDER_RIGHT_CAP_ACTIVE ) : SLIDER_RIGHT_CAP_INACTIVE );
   Point2I drawAt;
   drawAt.x = offset.x;
   drawAt.y = offset.y;
   drawAt.x += leftCap->width - 1;
   Point2I stretch = Point2I( extent.x - ( leftCap->width + rightCap->width ) + 2, leftCap->height );
   GFXBitmap *track = m_frames->getBitmap( active ? ( focused ? SLIDER_TRACK_FOCUSED : SLIDER_TRACK_ACTIVE ) : SLIDER_TRACK_INACTIVE );
   sfc->drawBitmap2d( track, &drawAt, &stretch, GFX_FLIP_NONE );
   drawAt = offset;
   sfc->drawBitmap2d( leftCap, &drawAt, GFX_FLIP_NONE );
   drawAt.x += extent.x - leftCap->width;
   sfc->drawBitmap2d( rightCap, &drawAt, GFX_FLIP_NONE );

   Int32 tickHeight = leftCap->height - 2;
   Point2I tickTop( extent.x >> 1, ( tickHeight >> 1 ) + 1 );
   Point2I tickBottom( tickTop.x, tickHeight + 1 );
   tickTop.x += offset.x;
   tickTop.y += offset.y;
   tickBottom.x += offset.x;
   tickBottom.y += offset.y;
   sfc->drawLine2d( &tickTop, &tickBottom, m_tickColor );
   tickTop.x -= extent.x >> 2;
   tickBottom.x = tickTop.x;
   tickTop.y += ( tickHeight >> 2 ) + 2;
   sfc->drawLine2d( &tickTop, &tickBottom, m_tickColor );
   tickTop.x += extent.x >> 1;
   tickBottom.x = tickTop.x;
   sfc->drawLine2d( &tickTop, &tickBottom, m_tickColor );

   Int32 thumbX = getThumbOffset() + offset.x;
   Int32 thumbY = offset.y + 1;
   drawAt.x = thumbX;
   drawAt.y = thumbY;
   sfc->drawBitmap2d( m_frames->getBitmap( m_dragging ? SLIDER_THUMB_HELD : SLIDER_THUMB ), &drawAt, GFX_FLIP_NONE );
}

// Nine zero values (the persisted form's leading spares), then min, default and max, then ActiveCtrl's.
//@WRITTEN 0x004e0840 GuiSlider::write
Persistent::Base::Error GuiSlider::write( StreamIO &sio, int version, int user )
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
   sio.write( m_min );
   sio.write( m_default );
   sio.write( m_max );
   return ActiveCtrl::write( sio, version, user );
}

// Nine discarded values, then min, default and max, then ActiveCtrl's.
//@WRITTEN 0x004e0960 GuiSlider::read
Persistent::Base::Error GuiSlider::read( StreamIO &sio, int version, int user )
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
   sio.read( &m_min );
   sio.read( &m_default );
   sio.read( &m_max );
   return ActiveCtrl::read( sio, version, user );
}


//@WRITTEN 0x004e0a4c GuiSlider::inspectRead
void GuiSlider::inspectRead( Inspect *insp )
{
   ActiveCtrl::inspectRead( insp );
   insp->read( IDITG_WIN_TITLE_MARGIN, m_min );
   insp->read( IDITG_WIN_TITLE_MARGIN, m_default );
   insp->read( IDITG_WIN_TITLE_MARGIN, m_max );
}


//@WRITTEN 0x004e0aac GuiSlider::inspectWrite
void GuiSlider::inspectWrite( Inspect *insp )
{
   ActiveCtrl::inspectWrite( insp );
   insp->write( IDITG_WIN_TITLE_MARGIN, m_min );
   insp->write( IDITG_WIN_TITLE_MARGIN, m_default );
   insp->write( IDITG_WIN_TITLE_MARGIN, m_max );
}
}
