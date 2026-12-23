//
// ssGuiVehIcon.cpp -- SimGui::GuiVehIcon ('Gvin'), the vehicle icon of the single-player squad screen (SPMain.gui).  Its own module in the
// link.  GuiSquadController (ssGuiSquadController.cpp) follows it.
//
#include <simAction.h>
#include <ssAngles.h>
#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssRandomScale.h>
#include "guiVehIcon.h"
#include "ssCampaignSquadState.h"
#include "soundFX.h"

#define VEH_ICON_RANDOM_SEED           0x8377
#define VEH_ICON_HEADING_SPREAD        SS_DEGREES( 45.0 )    // pi / 4
#define VEH_ICON_HEADING_BASE          2.7488937f    // 7 pi / 8, 157.5 degrees
#define VEH_ICON_RESERVED_WORDS        7             // the words the stream reserves ahead of the icon's own
#define VEH_ICON_DEFAULT_DISTANCE_SCALE 0.5f         // the scale a stream that carries none gets
#define VEH_ICON_MESSAGE_RELEASE       3             // posted to the siblings on a press; the answer clears the pressed look
#define VEH_ICON_DOUBLE_CLICK          2             // the mouse-down count that opens the depot

// The corner bitmaps of IDPBA_EIGHT_PACK_CRNR: for each state (inactive, idle, pressed) one right piece (0..2) and one left piece (3..5).
#define VEH_ICON_RIGHT_CORNER_INACTIVE 0
#define VEH_ICON_RIGHT_CORNER_IDLE     1
#define VEH_ICON_RIGHT_CORNER_PRESSED  2
#define VEH_ICON_LEFT_CORNER_INACTIVE  3
#define VEH_ICON_LEFT_CORNER_IDLE      4
#define VEH_ICON_LEFT_CORNER_PRESSED   5
#define VEH_ICON_LINE_PRESSED          0xec
#define VEH_ICON_LINE_IDLE             0xee
#define VEH_ICON_LINE_INACTIVE         0xf2

static Random ssVehIconRandom;

namespace SimGui
{

// The frame bitmaps (transparent), the ghost herc of the player's race for an empty slot, and the random heading the preview starts at.
//@WRITTEN 0x0050506c SimGui::GuiVehIcon::onAdd
bool GuiVehIcon::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   autoRotateEnabled = false;
   keyboardControlsEnabled = false;
   interactionEnabled = false;
   setSelectedCursorTag( IDCUR_HAND );
   renderPadShape = false;
   m_frames = SimResource::loadByTag( manager, IDPBA_EIGHT_PACK_CRNR, true );
   for( Int32 i = 0; i < m_frames->numBitmaps; i++ )
      m_frames->getBitmap( i )->attribute |= BMA_TRANSPARENT;
   if( stricmp( gCampaignRoster.player.race, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) ) == 0 )
      m_emptyBitmap = SimResource::loadByName( manager, "Ghostherc_cybrid.bmp", true );
   else
      m_emptyBitmap = SimResource::loadByName( manager, "Ghostherc_human.bmp", true );
   float spread = VEH_ICON_HEADING_SPREAD;
   m_heading = (UInt32) ssVehIconRandom.getInt() * SS_RANDOM_UNIT_F * spread + VEH_ICON_HEADING_BASE;
   return true;
}

// The preview when a vehicle is assigned, else the ghost bitmap stretched over the control; the frame is drawn for style 0.
//@WRITTEN 0x005051e8 SimGui::GuiVehIcon::onRender
void GuiVehIcon::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   extent.y--;
   extent.x -= 2;
   if( previewObject )
      GuiShapeView::onRender( sfc, offset, updateRect );
   else if( bool( m_emptyBitmap ) )
      sfc->drawBitmap2d( m_emptyBitmap, &offset, &extent, GFX_FLIP_NONE );
   extent.y++;
   extent.x += 2;
   if( m_frameStyle == 0 )
      drawFrames( sfc, offset );
}

// The pointer entering an active icon rolls over (when the sound manager exists).
//@WRITTEN 0x005052ac SimGui::GuiVehIcon::onMouseEnter
void GuiVehIcon::onMouseEnter( const Event &event )
{
   if( active )
   {
      Sfx::Manager::Play( manager, IDSFX_ROLLOVER );
   }
   Responder::onMouseEnter( event );
}

// A press on an active icon is the preview's; a double click opens the depot for the slot.
//@WRITTEN 0x005052e4 SimGui::GuiVehIcon::onMouseDown
void GuiVehIcon::onMouseDown( const Event &event )
{
   if( active )
   {
      GuiShapeView::onMouseDown( event );
      if( event.mouseDownCount == VEH_ICON_DOUBLE_CLICK )
         onMessage( this, IDSMC_BTN_VEH_EXCHANGE );
   }
}

// Pressed: the siblings are told, then ActiveCtrl's action (the control's message).
//@WRITTEN 0x00505318 SimGui::GuiVehIcon::onAction
void GuiVehIcon::onAction()
{
   m_pressed = true;
   messageSiblings( VEH_ICON_MESSAGE_RELEASE );
   Parent::onAction();
}

// The siblings' answer clears the pressed look; every other message is Responder's.
//@WRITTEN 0x00505338 SimGui::GuiVehIcon::onMessage
DWORD GuiVehIcon::onMessage( SimObject *sender, DWORD msg )
{
   if( msg == VEH_ICON_MESSAGE_RELEASE )
   {
      m_pressed = false;
      return 0;
   }
   return Parent::onMessage( sender, msg );
}

// The four corner pieces of the state's two bitmaps, and the edge lines between them.
//@WRITTEN 0x00505350 SimGui::GuiVehIcon::drawFrames
void GuiVehIcon::drawFrames( GFXSurface *sfc, Point2I offset )
{
   if( bool( m_frames ) )
   {
      GFXBitmap *right = m_frames->getBitmap( active ? ( m_pressed ? VEH_ICON_RIGHT_CORNER_PRESSED : VEH_ICON_RIGHT_CORNER_IDLE ) : VEH_ICON_RIGHT_CORNER_INACTIVE );
      GFXBitmap *left = m_frames->getBitmap( active ? ( m_pressed ? VEH_ICON_LEFT_CORNER_PRESSED : VEH_ICON_LEFT_CORNER_IDLE ) : VEH_ICON_LEFT_CORNER_INACTIVE );
      Point2I at;
      at = offset;
      sfc->drawBitmap2d( left, &at, GFX_FLIP_X );
      at.y += extent.y - left->height - 1;
      sfc->drawBitmap2d( left, &at, GFX_FLIP_XY );
      at.x += extent.x - right->width - 1;
      sfc->drawBitmap2d( right, &at, GFX_FLIP_XY );
      at.y = offset.y;
      sfc->drawBitmap2d( right, &at, GFX_FLIP_X );
      DWORD color = active ? ( m_pressed ? VEH_ICON_LINE_PRESSED : VEH_ICON_LINE_IDLE ) : VEH_ICON_LINE_INACTIVE;
      Point2I a;
      a = offset;
      a.x += left->width;
      Point2I b;
      b = offset;
      b.x += extent.x - right->width - 2;
      sfc->drawLine2d( &a, &b, color );
      a.y += extent.y - 2;
      b.y = a.y;
      sfc->drawLine2d( &a, &b, color );
      a.x = offset.x;
      b.x = offset.x;
      a.y = offset.y + left->height;
      b.y = offset.y + extent.y - 2 - left->height;
      sfc->drawLine2d( &a, &b, color );
      a.x++;
      b.x++;
      sfc->drawLine2d( &a, &b, color );
      a.x = offset.x + extent.x - 2;
      b.x = a.x;
      sfc->drawLine2d( &a, &b, color );
      a.x--;
      b.x--;
      sfc->drawLine2d( &a, &b, color );
   }
}

// GuiShapeView's, then the frame style and the empty bitmap's tag, loading the bitmap when there is one.
//@WRITTEN 0x005055e8 SimGui::GuiVehIcon::inspectRead
void GuiVehIcon::inspectRead( Inspect *insp )
{
   Parent::inspectRead( insp );
   insp->read( IDITG_FRAME_STYLE, m_frameStyle );
   insp->read( IDITG_EMPTY_BMP_TAG, NULL, NULL, m_emptyBmpTag );
   if( m_emptyBmpTag )
      m_emptyBitmap = SimResource::loadByTag( manager, m_emptyBmpTag, true );
}

//@WRITTEN 0x0050567c SimGui::GuiVehIcon::inspectWrite
void GuiVehIcon::inspectWrite( Inspect *insp )
{
   Parent::inspectWrite( insp );
   insp->write( IDITG_FRAME_STYLE, m_frameStyle );
   insp->write( IDITG_EMPTY_BMP_TAG, true, VEH_ICON_EMPTY_BMP_FILTER, m_emptyBmpTag );
}

// Seven reserved words, the empty bitmap's tag, the frame style and the distance scale, then GuiShapeView's.
//@WRITTEN 0x00505704 SimGui::GuiVehIcon::write
Persistent::Base::Error GuiVehIcon::write( StreamIO &sio, int version, int user )
{
   Int32 zero = 0;
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( zero );
   sio.write( m_emptyBmpTag );
   sio.write( m_frameStyle );
   sio.write( cameraDistanceScale );
   return Parent::write( sio, version, user );
}

// GuiVehicleView's, then the heading goes back to the icon's own.
//@WRITTEN 0x00505800 SimGui::GuiVehIcon::setPreviewObject
void GuiVehIcon::setPreviewObject( SimObject *object )
{
   Parent::setPreviewObject( object );
   cameraHeading = m_heading;
}

//@WRITTEN 0x00505818 SimGui::GuiVehIcon::setPreviewFromPersistentData
void GuiVehIcon::setPreviewFromPersistentData( Int32 length, void *data )
{
   Parent::setPreviewFromPersistentData( length, data );
   cameraHeading = m_heading;
}

//@WRITTEN 0x00505830 SimGui::GuiVehIcon::setPreviewFromVehicleName
void GuiVehIcon::setPreviewFromVehicleName( const char *name )
{
   Parent::setPreviewFromVehicleName( name );
   cameraHeading = m_heading;
}

// Seven reserved words, the empty bitmap's tag, the frame style and the distance scale (a stream without one gets half), then GuiShapeView's.
//@WRITTEN 0x00505848 SimGui::GuiVehIcon::read
Persistent::Base::Error GuiVehIcon::read( StreamIO &sio, int version, int user )
{
   Int32 reserved;
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &reserved );
   sio.read( &m_emptyBmpTag );
   sio.read( &m_frameStyle );
   sio.read( &cameraDistanceScale );
   if( cameraDistanceScale == 0.0f )
      cameraDistanceScale = VEH_ICON_DEFAULT_DISTANCE_SCALE;
   return Parent::read( sio, version, user );
}

// The implicit destructor: the two resources, then GuiVehicleView's.
//@WRITTEN 0x004ce1b0 SimGui::GuiVehIcon::~GuiVehIcon
// (no body: the compiler-generated destructor releases m_frames and m_emptyBitmap, then the base)

}  // namespace SimGui

//@WRITTEN 0x004c7b9c SimGui::GuiVehIcon::getClass
