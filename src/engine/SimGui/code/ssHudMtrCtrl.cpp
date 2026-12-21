#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudControls.h>
#include <darkstar.strings.h>
#include <g_surfac.h>
#include <simResource.h>
#include <ssHudManager.h>
#include <ssVehicleClass.h>
#include <soundFX.h>

#define SS_HUD_METER_DEFAULT_RESOURCE_EXTENT 100
#define SS_HUD_METER_INITIAL_BLINK_COUNT 100
#define SS_HUD_METER_FIXED_BLINK_MODE 3
#define SS_HUD_METER_FIXED_BLINK_INTERVAL 0.25f
#define SS_HUD_METER_FIXED_BLINK_TICKS 2
#include <grdFile.h>

namespace SimGui
{

#define SS_HUD_METER_BITMAP_TAG_FILTER "IDBMP_*"
#define SS_HUD_METER_DRAGGING_OUTLINE_COLOR 0xf0
#define SS_HUD_METER_IDLE_OUTLINE_COLOR 0xf1


//@WRITTEN 0x00515abc SimGui::HudMtrCtrl::HudMtrCtrl
HudMtrCtrl::HudMtrCtrl()
{
   m_watchedVehicle = 0;
   m_isDeletable = true;
   Control *self = this;
   self->setVisible( false );
   m_isShown = false;
   m_watchedVehicleState = 0;
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      m_resourceSets[ i ].fontTag = 0;
      m_resourceSets[ i ].font = (ResourceObject *) 0;
      m_resourceSets[ i ].firstBitmapTag = 0;
      m_resourceSets[ i ].firstBitmap = (ResourceObject *) 0;
      m_resourceSets[ i ].secondBitmapTag = 0;
      m_resourceSets[ i ].secondBitmap = (ResourceObject *) 0;
      m_resourceSets[ i ].thirdBitmapTag = 0;
      m_resourceSets[ i ].thirdBitmap = (ResourceObject *) 0;
      m_resourceSets[ i ].extent.set( SS_HUD_METER_DEFAULT_RESOURCE_EXTENT,
                                      SS_HUD_METER_DEFAULT_RESOURCE_EXTENT );
   }
   m_phaseMode = 0;
   m_firstPhaseInterval = 0;
   m_firstPhaseTicks = 1;
   m_secondPhaseInterval = 0;
   m_secondPhaseTicks = 1;
   m_blinkTime = 0;
   m_blinkCount = SS_HUD_METER_INITIAL_BLINK_COUNT;
   memset( &m_layoutSettings, 0, sizeof( m_layoutSettings ) );
   m_options.push_back( (OptionType) 1 );
   m_options.push_back( (OptionType) 0 );
}

// HudBaseCtrl's, then for a shown element: the lit flag follows the watched vehicle's target flag
// (1 with none), the control is shown, and hidden again unless the HUD cursor is up or the lit flag is set.
//@WRITTEN 0x00515cb8 SimGui::HudMtrCtrl::setInteractive
void HudMtrCtrl::setInteractive( bool on )
{
   Parent::setInteractive( on );
   if( m_isShown )
   {
      m_watchedVehicleState = m_watchedVehicle ? m_watchedVehicle->subsystemDrainSatisfied : 1;
      setVisible( true );
      if( !m_isInteractive && !m_watchedVehicleState )
         setVisible( false );
   }
}

//---------------------------------------------------------------------------------------------
// Persist the enabled byte, refresh the local shown/highlight state, set visibility, then refresh.
//@WRITTEN 0x00515d1c SimGui::HudMtrCtrl::showHud
void HudMtrCtrl::showHud()
{
   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout )
      layout->elements[ HudManager::ElementTable[ m_layoutElementId ].group ].enabled = true;

   m_isShown = true;
   m_watchedVehicleState = m_watchedVehicle ? m_watchedVehicle->subsystemDrainSatisfied : 1;
   setVisible( m_watchedVehicleState || m_isInteractive );
   refreshHud();
}

// Clear the persisted and local shown/highlight state, visibility and drag state;
// release the canvas capture only when this control owns it.
//@WRITTEN 0x00515da8 SimGui::HudMtrCtrl::hideHud
void HudMtrCtrl::hideHud()
{
   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout )
      layout->elements[ HudManager::ElementTable[ m_layoutElementId ].group ].enabled = false;

   m_isShown = false;
   m_watchedVehicleState = 0;
   setVisible( false );
   m_isDragging = false;
   if( root && root->getMouseLockedControl() == this )
      root->mouseUnlock();
}

//---------------------------------------------------------------------------------------------
// (not virtual).  A shown element outside the HUD-cursor mode: lit shows it, a change
// of the lit byte starts a phase (1 = lighting, 2 = going dark), and the phase clock restarts.
//@WRITTEN 0x00515e14 SimGui::HudMtrCtrl::setHighlightStateAndAnimate
void HudMtrCtrl::setHighlightStateAndAnimate( UInt8 lit )
{
   if( !m_isInteractive && m_isShown )
   {
      if( lit )
         setVisible( true );
      if( lit != m_watchedVehicleState )
         m_phaseMode = lit ? 1 : 2;
      m_watchedVehicleState = lit;
      m_phaseStartTime = manager->getCurrentTime();
      m_phaseIndex = PhaseStage1A;
      m_phaseTickCount = 0;
   }
}

// The element id zero is excluded; otherwise load its five opaque settings dwords.
//@WRITTEN 0x00515e8c SimGui::HudMtrCtrl::loadLayoutSettings
void HudMtrCtrl::loadLayoutSettings()
{
   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout && m_layoutElementId != 0 )
   {
      Hud::HudLayoutSettings *dest = &m_layoutSettings;
      Int32 group = HudManager::ElementTable[ m_layoutElementId ].group;
      *dest = layout->elements[ group ].settings;
   }
}

// The element id zero is excluded; otherwise save the same five settings dwords.
//@WRITTEN 0x00515edc SimGui::HudMtrCtrl::saveLayoutSettings
void HudMtrCtrl::saveLayoutSettings()
{
   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout && m_layoutElementId != 0 )
   {
      Int32 group = HudManager::ElementTable[ m_layoutElementId ].group;
      Hud::HudLayoutSettings *source = &m_layoutSettings;
      layout->elements[ group ].settings = *source;
   }
}

// Mode 0 shows, mode 1 hides, any mode then saves the layout.
//@WRITTEN 0x00515f2c SimGui::HudMtrCtrl::setHudDisplayMode
void HudMtrCtrl::setHudDisplayMode( Int32 mode )
{
   switch( mode )
   {
      case OptionOn:
         showHud();
         break;
      case OptionOff:
         hideHud();
         break;
   }
   saveLayoutSettings();
}

//@WRITTEN 0x00515f5c SimGui::HudMtrCtrl::options
Vector<OptionType> *HudMtrCtrl::options()
{
   return &m_options;
}

// Returns the display mode: 0 while shown, 1 while hidden.
//@WRITTEN 0x00515f64 SimGui::HudMtrCtrl::getHudDisplayMode
Int32 HudMtrCtrl::getHudDisplayMode()
{
   if( isHudShown() )
      return 0;
   return 1;
}

// The blink mode; mode 3 forces interval 0.25f and 2 ticks, any other mode takes the caller's
// interval and tick count.
//@WRITTEN 0x00515f7c SimGui::HudMtrCtrl::setBlinkConfiguration
void HudMtrCtrl::setBlinkConfiguration( Int32 mode, Int32 ticks, float interval )
{
   m_blinkMode = mode;
   if( m_blinkMode == SS_HUD_METER_FIXED_BLINK_MODE )
   {
      m_blinkInterval = SS_HUD_METER_FIXED_BLINK_INTERVAL;
      m_blinkTicks = SS_HUD_METER_FIXED_BLINK_TICKS;
   }
   else
   {
      m_blinkInterval = interval;
      m_blinkTicks = ticks;
   }
}

// Empty in the base class; the meters override it.
//@WRITTEN 0x00515fb8 SimGui::HudMtrCtrl::refreshHud
void HudMtrCtrl::refreshHud()
{
}

// Mode 1 never blinks this tick, mode 0 always; otherwise a tick is due when the tick count has
// reached its threshold and the interval has passed since the last blink.
//@WRITTEN 0x00515fbc SimGui::HudMtrCtrl::blinkTick
bool HudMtrCtrl::blinkTick()
{
   if( m_blinkMode == 1 )
      return false;
   if( m_blinkMode == 0 )
      return true;
   float elapsed = manager->getCurrentTime() - m_blinkTime;
   if( m_blinkCount >= m_blinkTicks && elapsed >= m_blinkInterval )
   {
      m_blinkCount = 0;
      m_blinkTime = manager->getCurrentTime();
      return true;
   }
   m_blinkCount++;
   return false;
}

// Phase mode 0 never advances.  Mode 1 and any other mode each use their own tick count and
// interval; when the phase tick count reaches the threshold and the interval has passed since the
// last step, the phase index steps.  The tick count then always increments and the answer is true.
//@WRITTEN 0x0051602c SimGui::HudMtrCtrl::phaseTick
bool HudMtrCtrl::phaseTick()
{
   if( m_phaseMode == 0 )
      return false;
   float elapsed = manager->getCurrentTime() - m_phaseStartTime;
   Int32 ticks = m_phaseMode == 1 ? m_firstPhaseTicks : m_secondPhaseTicks;
   float interval = (float) ( m_phaseMode == 1 ? m_firstPhaseInterval : m_secondPhaseInterval );
   if( ticks <= m_phaseTickCount && elapsed >= interval )
   {
      m_phaseTickCount = 0;
      m_phaseStartTime = manager->getCurrentTime();
      m_phaseIndex++;
   }
   m_phaseTickCount++;
   return true;
}

// Plays a sound through the manager's Sfx::Manager, when there is one.
//@ 0x005160c8
void HudMtrCtrl::playSound( DWORD id )
{
   Sfx::Manager::Play( manager, id );
}

// HudBaseCtrl's store, then the control's extent is the chosen set's.
//@WRITTEN 0x005160e8 SimGui::HudMtrCtrl::setCanvasMeetsMinimumResolution
void HudMtrCtrl::setCanvasMeetsMinimumResolution( Int32 ok )
{
   Parent::setCanvasMeetsMinimumResolution( ok );
   extent = m_resourceSets[ m_canvasMeetsMinimumResolution ].extent;
}

// Draw the meter's outline only for an interactive, shown meter.
//@WRITTEN 0x00516118 SimGui::HudMtrCtrl::onRender
void HudMtrCtrl::onRender( GFXSurface *surface, Point2I offset, const Box2I & )
{
   if( m_isInteractive && m_isShown )
   {
      RectI outline( offset.x, offset.y,
                     offset.x + extent.x - 1, offset.y + extent.y - 1 );
      DWORD color = m_isDragging ? SS_HUD_METER_DRAGGING_OUTLINE_COLOR
                                 : SS_HUD_METER_IDLE_OUTLINE_COLOR;
      surface->drawRect2d( &outline, color );
   }
}


// The set's font is released, then, with a manager and a ResourceManager, the font tagged `tag`
// is loaded into it; when it loaded, the tag is remembered.
//@WRITTEN 0x00516188 SimGui::HudMtrCtrl::setFontResource
void HudMtrCtrl::setFontResource( Int32 index, Int32 tag )
{
   releaseFontResource( index );
   if( !manager )
      return;
   ResourceManager *rm = SimResource::get( manager );
   if( rm )
   {
      const char *name = SimTagDictionary::getString( manager, tag );
      m_resourceSets[ index ].font = rm->load( name, true );
      if( (bool) m_resourceSets[ index ].font )
         m_resourceSets[ index ].fontTag = tag;
   }
}

// The set's font tag is cleared and its font released.
//@WRITTEN 0x00516248 SimGui::HudMtrCtrl::releaseFontResource
void HudMtrCtrl::releaseFontResource( Int32 index )
{
   m_resourceSets[ index ].fontTag = 0;
   if( (bool) m_resourceSets[ index ].font )
      m_resourceSets[ index ].font.unlock();
}

// Each of the set's three bitmap tags that is set is loaded, and a bitmap that loaded is made transparent.
//@WRITTEN 0x005162ac SimGui::HudMtrCtrl::loadBitmapResources
void HudMtrCtrl::loadBitmapResources( Int32 index )
{
   if( !manager ) return;
   if( 1 )
   {
      ResourceManager *rm = SimResource::get( manager );
      if( rm )
      {
         if( m_resourceSets[ index ].firstBitmapTag )
         {
            const char *name0 = SimTagDictionary::getString( m_resourceSets[ index ].firstBitmapTag );
            m_resourceSets[ index ].firstBitmap = rm->load( name0, true );
            if( (bool) m_resourceSets[ index ].firstBitmap )
               m_resourceSets[ index ].firstBitmap->attribute |= BMA_TRANSPARENT;
         }
         if( m_resourceSets[ index ].secondBitmapTag )
         {
            const char *name1 = SimTagDictionary::getString( m_resourceSets[ index ].secondBitmapTag );
            m_resourceSets[ index ].secondBitmap = rm->load( name1, true );
            if( (bool) m_resourceSets[ index ].secondBitmap )
               m_resourceSets[ index ].secondBitmap->attribute |= BMA_TRANSPARENT;
         }
         if( m_resourceSets[ index ].thirdBitmapTag )
         {
            const char *name2 = SimTagDictionary::getString( m_resourceSets[ index ].thirdBitmapTag );
            m_resourceSets[ index ].thirdBitmap = rm->load( name2, true );
            if( (bool) m_resourceSets[ index ].thirdBitmap )
               m_resourceSets[ index ].thirdBitmap->attribute |= BMA_TRANSPARENT;
         }
      }
   }
}

// The set's three bitmap tags are cleared and the bitmaps released.
//@WRITTEN 0x00516488 SimGui::HudMtrCtrl::releaseBitmapResources
void HudMtrCtrl::releaseBitmapResources( Int32 index )
{
   m_resourceSets[ index ].firstBitmapTag = 0;
   if( (bool) m_resourceSets[ index ].firstBitmap )
      m_resourceSets[ index ].firstBitmap.unlock();
   m_resourceSets[ index ].secondBitmapTag = 0;
   if( (bool) m_resourceSets[ index ].secondBitmap )
      m_resourceSets[ index ].secondBitmap.unlock();
   m_resourceSets[ index ].thirdBitmapTag = 0;
   if( (bool) m_resourceSets[ index ].thirdBitmap )
      m_resourceSets[ index ].thirdBitmap.unlock();
}

// The parent installs placement/visibility first.  The row configures blinking;
// layout settings load before either resource family, then the current manager clock is stored.
//@WRITTEN 0x005165a8 SimGui::HudMtrCtrl::onAdd
bool HudMtrCtrl::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   setBlinkConfiguration( HudManager::ElementTable[ m_layoutElementId ].blinkMode,
                          HudManager::ElementTable[ m_layoutElementId ].blinkTicks,
                          HudManager::ElementTable[ m_layoutElementId ].blinkInterval );
   loadLayoutSettings();

   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      if( m_resourceSets[ i ].firstBitmapTag || m_resourceSets[ i ].secondBitmapTag ||
          m_resourceSets[ i ].thirdBitmapTag )
         loadBitmapResources( i );
      if( m_resourceSets[ i ].fontTag )
         setFontResource( i, m_resourceSets[ i ].fontTag );
   }

   m_blinkTime = manager->getCurrentTime();
   return true;
}

// Both sets' bitmaps and fonts are released, then HudBaseCtrl::onRemove.
//@WRITTEN 0x00516654 SimGui::HudMtrCtrl::onRemove
void HudMtrCtrl::onRemove()
{
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      releaseBitmapResources( i );
      releaseFontResource( i );
   }
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// Read the two resource sets' font and first two bitmap tags, then refresh their resources.
//@WRITTEN 0x00516684 SimGui::HudMtrCtrl::inspectRead
void HudMtrCtrl::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );

   for( Int32 index = 0; index < ResourceSetCount; index++ )
   {
      inspector->readDivider();
      inspector->read( index == 0 ? IDITG_LOW_RES : IDITG_HIGH_RES );
      inspector->read( IDITG_FONTNAME_TAG, NULL, NULL, NULL, m_resourceSets[ index ].fontTag );
      inspector->read( IDITG_BMP_TAG, NULL, NULL, m_resourceSets[ index ].firstBitmapTag );
      inspector->read( IDITG_BMP_TAG, NULL, NULL, m_resourceSets[ index ].secondBitmapTag );
      setFontResource( index, m_resourceSets[ index ].fontTag );
      loadBitmapResources( index );
   }
}

// Present the two resource sets with their respective resource tags.
//@WRITTEN 0x00516798 SimGui::HudMtrCtrl::inspectWrite
void HudMtrCtrl::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );

   for( Int32 index = 0; index < ResourceSetCount; index++ )
   {
      inspector->writeDivider();
      inspector->write( index == 0 ? IDITG_LOW_RES : IDITG_HIGH_RES );
      inspector->write( IDITG_FONTNAME_TAG, true, IDRES_BEG_GUI_FNT, IDRES_END_GUI_FNT,
                        m_resourceSets[ index ].fontTag );
      inspector->write( IDITG_BMP_TAG, true, SS_HUD_METER_BITMAP_TAG_FILTER,
                        m_resourceSets[ index ].firstBitmapTag );
      inspector->write( IDITG_BMP_TAG, true, SS_HUD_METER_BITMAP_TAG_FILTER,
                        m_resourceSets[ index ].secondBitmapTag );
   }
}

// Each set's tags are stored, then HudBaseCtrl's.
//@WRITTEN 0x005168bc SimGui::HudMtrCtrl::write
Persistent::Base::Error HudMtrCtrl::write( StreamIO &sio, int version, int user )
{
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      sio.write( m_resourceSets[ i ].fontTag );
      sio.write( m_resourceSets[ i ].firstBitmapTag );
   }
   return Parent::write( sio, version, user );
}

//---------------------------------------------------------------------------------------------
// slot 0.
//@WRITTEN 0x00516928 SimGui::HudMtrCtrl::read
Persistent::Base::Error HudMtrCtrl::read( StreamIO &sio, int version, int user )
{
   for( Int32 i = 0; i < ResourceSetCount; i++ )
   {
      sio.read( &m_resourceSets[ i ].fontTag );
      sio.read( &m_resourceSets[ i ].firstBitmapTag );
   }
   return Parent::read( sio, version, user );
}

#undef SS_HUD_METER_BITMAP_TAG_FILTER
#undef SS_HUD_METER_DRAGGING_OUTLINE_COLOR
#undef SS_HUD_METER_IDLE_OUTLINE_COLOR

}  // namespace SimGui
