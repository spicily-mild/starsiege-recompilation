#include <ssGuiSummaryControls.h>

SSComponent *findRegistryEntryByKey( Int32 key );
Vehicle *findLocalPlayerVehicle( SimManager *manager );   // ssVehicleModule.cpp

// Global, not SimGui: defined in ssCampaignSquadState.cpp; the ticker prints each entry's date with it.
#include <ssCampaignSquadState.h>

namespace SimGui
{

// The two clock times are set by onAdd.
//@WRITTEN 0x004f66e0 GuiLoadDisplay::GuiLoadDisplay
GuiLoadDisplay::GuiLoadDisplay()
{
   fontNameTag = IDFNT_FONTIS_10_3;
   textTag = IDSTR_LOADING;
   extent.set( 100, 30 );
   blinkOn = true;
   progress = 0;
}

// Loads the end-cap bitmap and starts both clocks.
//@WRITTEN 0x004f673c GuiLoadDisplay::onAdd
bool GuiLoadDisplay::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   bitmap    = SimResource::loadByTag( manager, IDBMP_LOAD_CAP, true );
   startTime = manager->getCurrentTime();
   blinkTime = manager->getCurrentTime();
   return true;
}

// Only on a change of visibility: shows or hides the control and restarts the display.
//@WRITTEN 0x004f67a0 GuiLoadDisplay::show
void GuiLoadDisplay::show( bool visible )
{
   if( visible != isVisible() )
   {
      setVisible( visible );
      progress  = 0;
      blinkOn   = true;
      startTime = manager->getCurrentTime();
      blinkTime = manager->getCurrentTime();
   }
}

// While visible: repaints; progress is the fractional part of a tenth of the time since
// startTime, and blinkOn flips every 0.3 seconds.
//@WRITTEN 0x004f67f8 GuiLoadDisplay::onPreRender
void GuiLoadDisplay::onPreRender()
{
   if( !flags.test( Visible ) )
      return;
   setUpdate();
   float dt = manager->getCurrentTime();
   dt -= startTime;
   progress = dt * 0.1L;
   progress -= int( progress );
   dt = manager->getCurrentTime();
   dt -= blinkTime;
   if( dt > 0.3f )
   {
      blinkOn   = !blinkOn;
      blinkTime = manager->getCurrentTime();
   }
}

// Draws the blinking text, then the end-cap bitmap twice (flipped at the left, plain at the
// right) with a rail between them along its top and bottom, and progress filled cells.
//@WRITTEN 0x004f68c0 GuiLoadDisplay::onRender
void GuiLoadDisplay::onRender( GFXSurface *sfc, Point2I offset, const Box2I & )
{
   if( !bool( hFont ) )
      return;
   if( blinkOn )
      sfc->drawText_p( hFont, &offset, text );
   Point2I pos( offset.x, offset.y + hFont->getHeight() + 2 );
   sfc->drawBitmap2d( bitmap, &pos, GFX_FLIP_X );
   pos.x += extent.x - 1 - bitmap->width;
   sfc->drawBitmap2d( bitmap, &pos );
   Point2I a, b;
   a.x = bitmap->width + offset.x;
   b.x = pos.x;
   a.y = b.y = pos.y;
   sfc->drawLine2d( &a, &b, 0xf5 );
   a.y = b.y = pos.y + bitmap->height - 1;
   sfc->drawLine2d( &a, &b, 0xf5 );
   Int32 cells = ( b.x - a.x + 1 ) / 6;
   Int32 count = cells * progress;
   RectI r( a.x, pos.y + 2, a.x + 4, b.y - 2 );
   for( Int32 i = 0; i < count; i++ )
   {
      sfc->drawRect2d_f( &r, 0xf6 );
      r.upperL.x += 6;
      r.lowerR.x += 6;
   }
}

}  // namespace SimGui
