//----------------------------------------------------------------------------------------------
// ssBulletSimpleText.cpp -- SimGui::BulletSimpleText: constructor, destructor,
// onAdd, onRender, resize.  They sat in FearGuiChat.cpp, the Tribes chat edit's unit, until
// that unit was deleted.  In the original image they lie between GuiBitmapCtrl and GuiCanvas.
//----------------------------------------------------------------------------------------------
#include <g_surfac.h>
#include "ssTags.h"
#include "simGuiBulletSimpleText.h"

namespace SimGui
{

// SimGui::BulletSimpleText --, base SimpleText.
// Draws a bullet bitmap, then the text beside it.

//@WRITTEN 0x004c057c SimGui::BulletSimpleText::BulletSimpleText
BulletSimpleText::BulletSimpleText()
{
}

//@WRITTEN 0x004c05a4 SimGui::BulletSimpleText::~BulletSimpleText
BulletSimpleText::~BulletSimpleText()
{
}

//@WRITTEN 0x004c0650 SimGui::BulletSimpleText::onAdd
bool BulletSimpleText::onAdd()
{
   if( Parent::onAdd() )
   {
      hBullet = SimResource::loadByTag( manager, IDBMP_PING_GREEN, true );
      hBullet->attribute |= BMA_TRANSPARENT;
      extent.x += hBullet->getWidth() + 5;
      return true;
   }
   return false;
}

//@WRITTEN 0x004c06b8 SimGui::BulletSimpleText::onRender
void BulletSimpleText::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( bool( hFont ) )
   {
      Point2I bulletOffset;
      bulletOffset.set( offset.x, offset.y );
      bulletOffset.y += ( hFont->fi.fontHeight - hBullet->getHeight() ) / 2;
      bulletOffset.y += 3;
      sfc->drawBitmap2d( hBullet, &bulletOffset );
      offset.x += hBullet->getWidth() + 5;
      sfc->drawText_p( hFont, &offset, text );
   }
   renderChildControls( sfc, offset, updateRect );
}

//@WRITTEN 0x004c07a8 SimGui::BulletSimpleText::resize
void BulletSimpleText::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Parent::resize( newPosition, Point2I( hBullet->getWidth() + newExtent.x + 5, newExtent.y ) );
}

} // namespace SimGui
