//
// ssGuiHeadAnimate.cpp -- SimGui::GuiHeadAnimate, see inc/ssGuiHeadAnimate.h.
//

#include <simAction.h>
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "guiHeadAnimate.h"
#include "soundFX.h"
#include "simGame.h"
#include "ssCampaignSquadState.h"

#define HEAD_PALETTE_START 1                   // the palette slots the head's movie owns
#define HEAD_PALETTE_COLORS 0x50
#define HEAD_MIN_SEGMENTED_FRAMES 0x86         // a shorter movie is not a segmented head movie
#define HEAD_NO_SEGMENT -1
#define HEAD_SEGMENTS 4                        // the movie is cut into this many talking segments
#define HEAD_TALK_DELAY_MIN 1.5f               // the pause between segments, seconds
#define HEAD_TALK_DELAY_MAX 6.0f
#define HEAD_LAST_SEGMENT_FRAME 0x85           // the movie's last segment starts here
#define HEAD_MESSAGE_SIBLINGS_PRESSED 3        // the message onAction sends the siblings, and they answer with
#define HEAD_PALETTE_FALLBACK_REPLACE -1       // setPalette transition: none
#define HEAD_BORDER_LEFT_COLOR 0xee            // the border's line colours
#define HEAD_BORDER_PRESSED_COLOR 0xec
#define HEAD_BORDER_INACTIVE_COLOR 0xf2

// The talking pauses are drawn from this generator, the only one this control uses.
static Random ssHeadRandom;

namespace SimGui
{

//@WRITTEN 0x005040f0 SimGui::GuiHeadAnimate::GuiHeadAnimate
GuiHeadAnimate::GuiHeadAnimate()
{
   m_ghostPilot = (ResourceObject *)0;
   m_mode = 0;
   m_pendingSegment = HEAD_NO_SEGMENT;
   m_segmentDelay = 0.0f;
   m_segmentStart = 0.0f;
   palStart = HEAD_PALETTE_START;
   palColors = HEAD_PALETTE_COLORS;
   m_phase = 0;
   m_hideBorder = 0;
   m_pressed = false;
   m_seekToEnd = false;
}

// Opens the movie with the given tag and starts the first segment, as loadSmackerMovie does for a name.
//@WRITTEN 0x00504198 SimGui::GuiHeadAnimate::setMovieFromTag
void GuiHeadAnimate::setMovieFromTag( Int32 tag )
{
   m_pendingSegment = HEAD_NO_SEGMENT;
   open( tag );
   paused = true;
   if( smk )
   {
      if( smk->Frames < HEAD_MIN_SEGMENTED_FRAMES )
         close();
      else
      {
         m_seekToEnd = false;
         m_pendingSegment = 0;
         m_phase = 1;
         m_segmentStart = manager->getCurrentTime();
         m_segmentDelay = 0.0f;
      }
   }
   else
      m_still = SimResource::loadByTag( manager, tag, true );
}

//@WRITTEN 0x00504234 SimGui::GuiHeadAnimate::loadSmackerMovie
void GuiHeadAnimate::loadSmackerMovie( const char *name )
{
   m_pendingSegment = HEAD_NO_SEGMENT;
   if( !name )
   {
      close();
      m_still = (ResourceObject *)0;
      return;
   }
   open( name );
   paused = true;
   if( smk )
   {
      if( smk->Frames < HEAD_MIN_SEGMENTED_FRAMES )
         close();
      else
      {
         m_seekToEnd = false;
         m_pendingSegment = 0;
         m_phase = 1;
         m_segmentStart = manager->getCurrentTime();
         m_segmentDelay = 0.0f;
      }
   }
   else
      m_still = SimResource::loadByName( manager, name, true );
}


// The ghost pilot's bitmap tags are chosen by race: a Cybrid player sees the Cybrid pilot, anyone else the human one.
//@WRITTEN 0x005042fc SimGui::GuiHeadAnimate::onAdd
bool GuiHeadAnimate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_frames = SimResource::loadByTag( manager, IDPBA_EIGHT_PACK_CRNR, true );
   for( Int32 i = 0; i < m_frames->getCount(); i++ )
      m_frames->getBitmap( i )->attribute |= BMA_TRANSPARENT;
   onSelectedCursorTag = IDCUR_HAND;
   if( stricmp( gCampaignRoster.player.race, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) ) == 0 )
      m_ghostPilot = SimResource::loadByName( manager, "Ghostpilot_cybrid.bmp", true );
   else
      m_ghostPilot = SimResource::loadByName( manager, "Ghostpilot_human.bmp", true );
   return true;
}

// A double click on an active head asks its own onMessage for the action.
//@WRITTEN 0x00504418 SimGui::GuiHeadAnimate::onMouseDown
void GuiHeadAnimate::onMouseDown( const SimGui::Event &event )
{
   if( active )
   {
      ActiveCtrl::onMouseDown( event );
      if( event.mouseDownCount == 2 )
         onMessage( this, IDSMC_BTN_SQM_EXCHANGE );
   }
}

//@WRITTEN 0x0050444c SimGui::GuiHeadAnimate::onAction
void GuiHeadAnimate::onAction()
{
   m_pressed = true;
   messageSiblings( HEAD_MESSAGE_SIBLINGS_PRESSED );
   ActiveCtrl::onAction();
}

// The siblings' answer to the message onAction sent them releases the pressed look.
//@WRITTEN 0x0050446c SimGui::GuiHeadAnimate::onMessage
DWORD GuiHeadAnimate::onMessage( SimObject *sender, DWORD msg )
{
   if( msg == HEAD_MESSAGE_SIBLINGS_PRESSED )
   {
      m_pressed = false;
      return 0;
   }
   return Responder::onMessage( sender, msg );
}

// The movie palette is put in the world's palette (palStart .. palStart + palColors) and the world re-lit with it.
//@WRITTEN 0x00504484 SimGui::GuiHeadAnimate::applyWorldPalette
void GuiHeadAnimate::applyWorldPalette()
{
   if( smk )
   {
      Resource<GFXPalette> palette = SimGame::get()->getWorld( SimGame::FOCUSED )->getPalette();
      if( (bool)palette )
      {
         const UInt8 *rgb = smk->Palette;
         PALETTEENTRY *entry = &palette->palette[ 0 ].color[ palStart ];
         for( Int32 i = 0; i < palColors; i++, entry++ )
         {
            entry->peRed = *rgb++;
            entry->peGreen = *rgb++;
            entry->peBlue = *rgb++;
         }
         SimGame::get()->getWorld( SimGame::FOCUSED )->setPalette( palette, HEAD_PALETTE_FALLBACK_REPLACE );
      }
   }
}

// Showing the head restarts the talking: the first segment is due at once, and the world gets the movie's palette.
//@WRITTEN 0x00504540 SimGui::GuiHeadAnimate::setVisible
void GuiHeadAnimate::setVisible( bool visState )
{
   if( visState )
   {
      m_pendingSegment = 0;
      m_phase = 1;
      m_segmentStart = manager->getCurrentTime();
      m_segmentDelay = 0.0f;
      applyWorldPalette();
   }
   Control::setVisible( visState );
}

// Each segment of the movie ends on a frame; when it is reached the delay to the next one runs, and the pending segment is started by
// seeking to its first frame.  A head told to seek to the end (m_seekToEnd) is sent to the last segment instead.
//@WRITTEN 0x0050458c SimGui::GuiHeadAnimate::onPreRender
void GuiHeadAnimate::onPreRender()
{
   if( flags.test( Visible ) )
   {
      if( m_seekToEnd && smk && smk->FrameNum != HEAD_LAST_SEGMENT_FRAME )
      {
         paused = false;
         SmackGoto( smk, HEAD_MIN_SEGMENTED_FRAMES );
         m_phase = HEAD_LAST_SEGMENT_FRAME;
      }
      else if( smk && m_pendingSegment >= 0 && manager->getCurrentTime() - m_segmentStart >= m_segmentDelay )
      {
         paused = false;
         switch( m_pendingSegment )
         {
            case 0:
               SmackGoto( smk, 1 );
               m_phase = 1;
               break;
            case 1:
               SmackGoto( smk, 2 );
               m_phase = 0x34;
               break;
            case 2:
               SmackGoto( smk, 0x35 );
               m_phase = 0x64;
               break;
            case 3:
               SmackGoto( smk, 0x65 );
               m_phase = 0x84;
               break;
         }
         m_pendingSegment = HEAD_NO_SEGMENT;
      }
      if( smk )
         Parent::onPreRender();
   }
}

// The movie plays; with none, the still (or the ghost pilot) stands in its place.  A segment whose end frame was reached starts the pause
// before the next one, which is chosen at random.
//@WRITTEN 0x005046d4 SimGui::GuiHeadAnimate::onRender
void GuiHeadAnimate::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   Parent::onRender( sfc, offset, updateRect );
   if( smk )
   {
      if( !m_seekToEnd && !paused && m_phase <= smk->FrameNum )
      {
         paused = true;
         m_segmentStart = manager->getCurrentTime();
         m_segmentDelay = ssHeadRandom.getFloat( HEAD_TALK_DELAY_MIN, HEAD_TALK_DELAY_MAX );
         Int32 segments = HEAD_SEGMENTS;
         m_pendingSegment = m_muludiv( ssHeadRandom.getInt(), segments, 0xffffffff );
         if( m_pendingSegment > HEAD_SEGMENTS - 1 )
            m_pendingSegment = 0;
      }
   }
   else if( (bool)m_still )
   {
      sfc->drawBitmap2d( m_still, &Point2I( offset.x + 1, offset.y ), &Point2I( extent.x - 2, extent.y - 2 ), GFX_FLIP_NONE );
   }
   else if( (bool)m_ghostPilot )
   {
      sfc->drawBitmap2d( m_ghostPilot, &Point2I( offset.x + 1, offset.y ), &Point2I( extent.x - 2, extent.y - 2 ), GFX_FLIP_NONE );
   }
   if( !m_hideBorder )
      drawBorder( sfc, offset );
}

// whether the head's movie is sent to its last segment (the pilot summary shows a finished clip).
//@WRITTEN 0x005048e0 SimGui::GuiHeadAnimate::setSeekToEnd
void GuiHeadAnimate::setSeekToEnd( bool seek )
{
   m_seekToEnd = seek;
}

// The head's border: the corner bitmaps of the array (selected by the state: idle, active, pressed) mirrored into the four corners and
// joined by lines.
//@WRITTEN 0x005048e8 SimGui::GuiHeadAnimate::drawBorder
void GuiHeadAnimate::drawBorder( GFXSurface *sfc, Point2I offset )
{
   if( (bool)m_frames )
   {
      GFXBitmap *leftCorner = m_frames->getBitmap( active ? ( m_pressed ? 2 : 1 ) : 0 );
      GFXBitmap *rightCorner = m_frames->getBitmap( active ? ( m_pressed ? 5 : 4 ) : 3 );

      Point2I at;
      at = offset;
      sfc->drawBitmap2d( leftCorner, &at, GFX_FLIP_NONE );
      at.y += extent.y - leftCorner->height - 1;
      sfc->drawBitmap2d( leftCorner, &at, GFX_FLIP_Y );
      at.x += extent.x - rightCorner->width - 1;
      sfc->drawBitmap2d( rightCorner, &at, GFX_FLIP_Y );
      at.y = offset.y;
      sfc->drawBitmap2d( rightCorner, &at, GFX_FLIP_NONE );

      DWORD color = active ? ( m_pressed ? HEAD_BORDER_PRESSED_COLOR : HEAD_BORDER_LEFT_COLOR ) : HEAD_BORDER_INACTIVE_COLOR;
      Point2I from;
      from = offset;
      from.x += leftCorner->width;
      Point2I to;
      to = offset;
      to.x += extent.x - rightCorner->width - 2;
      sfc->drawLine2d( &from, &to, color );
      from.y += extent.y - 2;
      to.y = from.y;
      sfc->drawLine2d( &from, &to, color );
      to.x = from.x = offset.x;
      from.y = offset.y + leftCorner->height;
      to.y = offset.y + extent.y - 2 - leftCorner->height;
      sfc->drawLine2d( &from, &to, color );
      from.x++;
      to.x++;
      sfc->drawLine2d( &from, &to, color );
      to.x = from.x = offset.x + extent.x - 2;
      sfc->drawLine2d( &from, &to, color );
      from.x--;
      to.x--;
      sfc->drawLine2d( &from, &to, color );
   }
}

// The rollover sound of an active head, then Responder's.
//@WRITTEN 0x00504b80 SimGui::GuiHeadAnimate::onMouseEnter
void GuiHeadAnimate::onMouseEnter( const SimGui::Event &event )
{
   if( active )
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   Responder::onMouseEnter( event );
}

// The inspector tags are Starsiege's own (scripts.vol), as SmackerCtrl's.
//@WRITTEN 0x00504bb8 SimGui::GuiHeadAnimate::inspectRead
void GuiHeadAnimate::inspectRead( Inspect *insp )
{
   Int32 movieTag;
   Int32 hide;
   Parent::inspectRead( insp );
   insp->read( IDITG_SMACK_TAG, NULL, NULL, movieTag );
   insp->read( IDITG_FRAME_STYLE, hide );
   m_hideBorder = hide;
   setMovieFromTag( movieTag );
   insp->read( IDITG_EMPTY_BMP_TAG, NULL, NULL, m_mode );
   if( m_mode )
      m_ghostPilot = SimResource::loadByTag( manager, m_mode, true );
}

//@WRITTEN 0x00504c78 SimGui::GuiHeadAnimate::inspectWrite
void GuiHeadAnimate::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_SMACK_TAG, true, "IDSMK_*", 0 );
   insp->write( IDITG_FRAME_STYLE, m_hideBorder );
   insp->write( IDITG_EMPTY_BMP_TAG, true, "IDBMP_*", m_mode );
}

// Eight words of the stream are reserved (written as zero, skipped when read), then the bitmap tag and the border flag.
//@WRITTEN 0x00504d4c SimGui::GuiHeadAnimate::write
Persistent::Base::Error GuiHeadAnimate::write( StreamIO &sio, int version, int user )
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
   sio.write( m_mode );
   sio.write( m_hideBorder );
   return Parent::write( sio, version, user );
}

//@WRITTEN 0x00504e40 SimGui::GuiHeadAnimate::read
Persistent::Base::Error GuiHeadAnimate::read( StreamIO &sio, int version, int user )
{
   Int32 reserved;
   Int32 hide;
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &m_mode );
   sio.read( &hide );
   m_hideBorder = hide;
   return Parent::read( sio, version, user );
}

}; // namespace SimGui

// namespace, as ssSmkCinDelegate.cpp does.
//@WRITTEN 0x004c7b94 SimGui::GuiHeadAnimate::getClass

