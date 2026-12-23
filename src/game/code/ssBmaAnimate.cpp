#include <ssShellControls.h>

namespace SimGui
{

// onAdd/onPreRender/onRender below read them; frameInterval keeps the stand-in's 0 (the read replaces it).
//@WRITTEN 0x004f6ad0 GuiBmaAnimate::GuiBmaAnimate
GuiBmaAnimate::GuiBmaAnimate()
{
   frameInterval = 0.3f;
   frame = 0;
   bitmapArrayTag = 0;
   holdFrames = 0;
   loop = true;
   playing = true;
   onSelectedCursorTag = IDCUR_HAND;
}

//@WRITTEN 0x004f6b30 GuiBmaAnimate::stop
void GuiBmaAnimate::stop()
{
   loop    = false;
   playing = false;
}

//@WRITTEN 0x004f6b40 GuiBmaAnimate::restart
void GuiBmaAnimate::restart()
{
   playing = true;
   frame   = 0;
}

// SimpleText's onAdd, the frame clock from the manager time, the bitmap array by its tag, and a
// non-looping animation is stopped.
//@WRITTEN 0x004f6b50 GuiBmaAnimate::onAdd
bool GuiBmaAnimate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   lastTime = manager->getCurrentTime();
   loadBma( bitmapArrayTag );
   if( !loop )
      stop();
   return true;
}

// Stores the tag and loads the array (blocking); when it loaded, marks every bitmap transparent
// and sizes the control to bitmap 0.
//@WRITTEN 0x004f6b94 GuiBmaAnimate::loadBma
void GuiBmaAnimate::loadBma( Int32 tag )
{
   bitmapArrayTag = tag;
   bma = SimResource::loadByTag( manager, bitmapArrayTag, true );
   if( bool( bma ) )
   {
      for( Int32 i = 0; i < bma->numBitmaps; i++ )
         bma->getBitmap( i )->attribute |= BMA_TRANSPARENT;
      extent.set( bma->getBitmap( 0 )->width, bma->getBitmap( 0 )->height );
   }
}

// Visible, loaded, and looping or playing: once more than frameInterval seconds have passed, steps
// the frame; past numBitmaps + holdFrames it wraps to 0, and a non-looping animation stops playing
// and hides.  Then restamps the clock and repaints.
//@WRITTEN 0x004f6cc0 GuiBmaAnimate::onPreRender
void GuiBmaAnimate::onPreRender()
{
   if( !flags.test( Visible ) )
      return;
   if( !bool( bma ) )
      return;
   if( !loop && !playing )
      return;
   float elapsed = manager->getCurrentTime();
   elapsed -= lastTime;
   if( elapsed > frameInterval )
   {
      frame++;
      if( bma->numBitmaps + holdFrames <= frame )
      {
         frame = 0;
         if( !loop )
         {
            playing = false;
            setVisible( false );
         }
      }
      lastTime = manager->getCurrentTime();
      setUpdate();
   }
}

// Draws the current frame at the offset, or the last bitmap once frame has run past the array (the
// held frames).  No children are drawn.
//@WRITTEN 0x004f6da0 GuiBmaAnimate::onRender
void GuiBmaAnimate::onRender( GFXSurface *sfc, Point2I offset, const Box2I & )
{
   if( bool( bma ) )
   {
      if( bma->numBitmaps > frame )
         sfc->drawBitmap2d( bma->getBitmap( frame ), &offset );
      else
         sfc->drawBitmap2d( bma->getBitmap( bma->numBitmaps - 1 ), &offset );
   }
}

// SimpleText's, then the array tag, frameInterval, holdFrames and loop; then the array is reloaded.
//@WRITTEN 0x004f6e70 GuiBmaAnimate::inspectRead
void GuiBmaAnimate::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_PBA_TAG, NULL, NULL, bitmapArrayTag );
   insp->read( IDITG_TEXT_TAG, frameInterval );
   insp->read( IDITG_TEXT_TAG, holdFrames );
   insp->read( IDITG_TEXT_TAG, loop );
   loadBma( bitmapArrayTag );
}

// SimpleText's, then the array tag with the "IDPBA*" filter, then frameInterval, holdFrames and loop.
//@WRITTEN 0x004f6f14 GuiBmaAnimate::inspectWrite
void GuiBmaAnimate::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_PBA_TAG, true, "IDPBA*", bitmapArrayTag );
   insp->write( IDITG_TEXT_TAG, frameInterval );
   insp->write( IDITG_TEXT_TAG, holdFrames );
   insp->write( IDITG_TEXT_TAG, loop );
}

// The mirror of read: eight zero words (unused fields), the loop flag as a word (set when it is clear: the
// original reader's `loop = ( value == 0 )`), the hold frames, the frame interval and the bitmap array tag, then the base.
//@WRITTEN 0x004f6fe4 GuiBmaAnimate::write
Persistent::Base::Error GuiBmaAnimate::write( StreamIO &sio, int version, int user )
{
   Int32 dummy = 0;
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   sio.write( dummy );
   dummy = !loop;
   sio.write( dummy );
   sio.write( holdFrames );
   sio.write( frameInterval );
   sio.write( bitmapArrayTag );
   return Parent::write( sio, version, user );
}

// Reads and discards 12 leading values, then the base.
//@ 0x004f7118
Persistent::Base::Error GuiBmaAnimate::read( StreamIO &sio, int version, int user )
{
   Int32 value;
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   sio.read( &value );
   loop = ( value == 0 );
   sio.read( &holdFrames );
   sio.read( &frameInterval );
   sio.read( &bitmapArrayTag );

   return Parent::read( sio, version, user );
}

}  // namespace SimGui
