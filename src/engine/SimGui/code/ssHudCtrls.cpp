#include <ssHudControls.h>
#include <g_surfac.h>
#include <simResource.h>
#include <grdFile.h>


namespace SimGui
{


//---------------------------------------------------------------------------------------------
// SimGui::HudBitmapCtrl.  Its two Resource<GFXBitmap> elements have their own array lifetime; the
// compiler-generated destructor follows the recorded Resource array and then the HudBaseCtrl lifetime.
#define SS_HUD_BITMAP_TAG_FILTER "IDBMP_*"

// HudBaseCtrl, child vtables, two Resource<GFXBitmap> values, then flag/tag stores.
//@WRITTEN 0x0050d614 SimGui::HudBitmapCtrl::HudBitmapCtrl
HudBitmapCtrl::HudBitmapCtrl()
{
   m_drawEnabled = true;
   m_bitmapTags[ LowResolutionBitmap ] = 0;
   m_bitmapTags[ HighResolutionBitmap ] = 0;
}

// the inherited add must succeed before tagged resources are loaded.
//@WRITTEN 0x0050d664 SimGui::HudBitmapCtrl::onAdd
bool HudBitmapCtrl::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   reloadBitmapResources();
   return true;
}

// stores one tag and reloads both resources, as HudManager does for each tag in order.
//@WRITTEN 0x0050d684 SimGui::HudBitmapCtrl::setBitmapResourceTag
void HudBitmapCtrl::setBitmapResourceTag( Int32 tag, Int32 index )
{
   m_bitmapTags[ index ] = tag;
   reloadBitmapResources();
}

// Each nonzero tag loads and replaces its Resource, then marks loaded bitmap data transparent.
//@WRITTEN 0x0050d694 SimGui::HudBitmapCtrl::reloadBitmapResources
void HudBitmapCtrl::reloadBitmapResources()
{
   ResourceManager *resourceManager = SimResource::get( manager );
   if( m_bitmapTags[ LowResolutionBitmap ] )
   {
      const char *name = SimTagDictionary::getString( manager, m_bitmapTags[ LowResolutionBitmap ] );
      m_bitmapResources[ LowResolutionBitmap ] = resourceManager->load( name, true );
      if( m_bitmapResources[ LowResolutionBitmap ].operator bool() )
         m_bitmapResources[ LowResolutionBitmap ]->attribute |= BMA_TRANSPARENT;
   }
   if( m_bitmapTags[ HighResolutionBitmap ] )
   {
      const char *name = SimTagDictionary::getString( manager, m_bitmapTags[ HighResolutionBitmap ] );
      m_bitmapResources[ HighResolutionBitmap ] = resourceManager->load( name, true );
      if( m_bitmapResources[ HighResolutionBitmap ].operator bool() )
         m_bitmapResources[ HighResolutionBitmap ]->attribute |= BMA_TRANSPARENT;
   }
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
}

// Stores the resolution index, then uses the selected bitmap size.
//@WRITTEN 0x0050d7bc SimGui::HudBitmapCtrl::setCanvasMeetsMinimumResolution
void HudBitmapCtrl::setCanvasMeetsMinimumResolution( Int32 ok )
{
   Parent::setCanvasMeetsMinimumResolution( ok );
   if( m_bitmapResources[ m_canvasMeetsMinimumResolution ].operator bool() )
   {
      extent.set( m_bitmapResources[ m_canvasMeetsMinimumResolution ]->width,
                  m_bitmapResources[ m_canvasMeetsMinimumResolution ]->height );
   }
}

// Only the enabled, loaded bitmap is drawn; the update rectangle is unused by the body.
//@WRITTEN 0x0050d81c SimGui::HudBitmapCtrl::onRender
void HudBitmapCtrl::onRender( GFXSurface *surface, Point2I offset, const Box2I & )
{
   if( !m_drawEnabled )
      return;
   if( !m_bitmapResources[ m_canvasMeetsMinimumResolution ].operator bool() )
      return;

   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setAlphaSource( GFX_ALPHA_NONE );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( SS_HUD_OVERLAY_OPACITY );
   surface->drawBitmap2d( m_bitmapResources[ m_canvasMeetsMinimumResolution ], &offset, GFX_FLIP_NONE );
}

// tag choices first, then the inherited relative position.
//@WRITTEN 0x0050d8d0 SimGui::HudBitmapCtrl::inspectWrite
void HudBitmapCtrl::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
   inspector->write( IDITG_LOW_BMP_TAG, true, SS_HUD_BITMAP_TAG_FILTER,
                     m_bitmapTags[ LowResolutionBitmap ] );
   inspector->write( IDITG_HIGH_BMP_TAG, true, SS_HUD_BITMAP_TAG_FILTER,
                     m_bitmapTags[ HighResolutionBitmap ] );
   inspector->write( IDITG_REL_POSITION, m_positionFraction );
}

// reads the tags and inherited position then reloads both bitmap slots.
//@WRITTEN 0x0050d9b0 SimGui::HudBitmapCtrl::inspectRead
void HudBitmapCtrl::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   inspector->read( IDITG_LOW_BMP_TAG, NULL, NULL,
                    m_bitmapTags[ LowResolutionBitmap ] );
   inspector->read( IDITG_HIGH_BMP_TAG, NULL, NULL,
                    m_bitmapTags[ HighResolutionBitmap ] );
   inspector->read( IDITG_REL_POSITION, m_positionFraction );
   reloadBitmapResources();
}

#undef SS_HUD_BITMAP_TAG_FILTER

// serializes the inherited relative position, both resource tags, then HudBaseCtrl.
//@WRITTEN 0x0050da4c SimGui::HudBitmapCtrl::write
Persistent::Base::Error HudBitmapCtrl::write( StreamIO &sio, int version, int user )
{
   sio.write( m_positionFraction.x );
   sio.write( m_positionFraction.y );
   sio.write( m_bitmapTags[ LowResolutionBitmap ] );
   sio.write( m_bitmapTags[ HighResolutionBitmap ] );
   return Parent::write( sio, version, user );
}

// reads the same four words before HudBaseCtrl.
//@WRITTEN 0x0050dad8 SimGui::HudBitmapCtrl::read
Persistent::Base::Error HudBitmapCtrl::read( StreamIO &sio, int version, int user )
{
   sio.read( &m_positionFraction.x );
   sio.read( &m_positionFraction.y );
   sio.read( &m_bitmapTags[ LowResolutionBitmap ] );
   sio.read( &m_bitmapTags[ HighResolutionBitmap ] );
   return Parent::read( sio, version, user );
}

}  // namespace SimGui
