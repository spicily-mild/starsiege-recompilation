#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudMtrWeapDisplay.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>
#include <simResource.h>
#include <g_surfac.h>
#include <grdFile.h>

extern SSComponent *findRegistryEntryByKey( Int32 );
void drawHudPanelBackground( GFXSurface *s, Int32 color, RectI rect );

namespace SimGui {

enum {
   GroupOnBitmap = IDBMP_WP_CIRCLE_FILLED, GroupOffBitmap = IDBMP_WP_CIRCLE_OPEN,
   PanelColor = 0xf7, GaugeBorderColor = 0xf4, HighlightColor = 0xf6,
   TextDestroyedTag = IDSTR_OFFLINE,
   ComponentCloak = 0x40, ComponentEcm = 0x80, ComponentThermal = 0x100,
   ComponentCapacitor = 0x8000, ComponentBoosterA = 0x10000,
   ComponentBoosterB = 0x40000, ComponentShieldCapacitor = 0x100000,
   ComponentDamageCodeBase = 0x46, CloakActiveFlag = 0x20
};

//@WRITTEN 0x00521dcc SimGui::HudMtrWeapDisplay::HudMtrWeapDisplay
HudMtrWeapDisplay::HudMtrWeapDisplay()
{
   m_options.push_back( OptionBackground );
   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[0].firstBitmapTag = GroupOnBitmap;
   m_resourceSets[0].secondBitmapTag = GroupOffBitmap;
   m_display[0].columnGap = 4; m_display[0].rowGap = 2;
   m_display[0].baseline = -1; m_display[0].groupWidth = 10;
   m_display[0].nameWidth = 45; m_display[0].gaugeWidth = 30;
   m_display[0].rowHeight = 7; m_display[0].headerGap = 2;
   m_display[0].slack = Console->getIntVariable( "$Localize::HudWeapDispSlack_LR", 0 );
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_resourceSets[1].firstBitmapTag = GroupOnBitmap;
   m_resourceSets[1].secondBitmapTag = GroupOffBitmap;
   m_display[1].columnGap = 4; m_display[1].rowGap = 5;
   m_display[1].baseline = -3; m_display[1].groupWidth = 15;
   m_display[1].nameWidth = 60; m_display[1].gaugeWidth = 60;
   m_display[1].rowHeight = 8; m_display[1].headerGap = 4;
   m_display[1].slack = Console->getIntVariable( "$Localize::HudWeapDispSlack_LR", 0 );
   m_extraCount = 0; m_firstExtra = 0; m_weaponHeight = 0;
}

//@WRITTEN 0x00521f54 SimGui::HudMtrWeapDisplay::onAdd
bool HudMtrWeapDisplay::onAdd()
{
   if( !Parent::onAdd() ) return false;
   m_display[0].grayFont = SimResource::loadByTag( manager, IDFNT_HUD_LOW_RES_GRAY, true );
   m_display[1].grayFont = SimResource::loadByTag( manager, IDFNT_HUD_HIGH_RES_GRAY, true );
   m_display[0].dimFont = SimResource::loadByTag( manager, IDFNT_HUD_LOW_RES_DIM, true );
   m_display[1].dimFont = SimResource::loadByTag( manager, IDFNT_HUD_HIGH_RES_DIM, true );
   Int32 count = m_watchedVehicle->vehicleDefinition->mountPointDefinitions.size();
   bool found = false;
   for( Int32 i = 0; i < count; ++i ) {
      MountPoint *slot = m_watchedVehicle->mountSlotAt( i );
      DWORD descTag = slot->describeSingleMountedType();
      if( !descTag ) {
         if( !found ) { m_firstExtra = i; found++; }
         ++m_extraCount;
      } else if( found ) break;
   }
   return true;
}

//@WRITTEN 0x00522094 SimGui::HudMtrWeapDisplay::setHudDisplayMode
void HudMtrWeapDisplay::setHudDisplayMode( Int32 mode )
{
   switch( mode ) {
      case OptionBackground:
         m_layoutSettings[0] = 2;
         saveLayoutSettings();
         return;
      default:
         m_layoutSettings[0] = 0;
         Parent::setHudDisplayMode( mode );
   }
}

//@WRITTEN 0x005220bc SimGui::HudMtrWeapDisplay::getHudDisplayMode
Int32 HudMtrWeapDisplay::getHudDisplayMode()
{
   return m_layoutSettings[0] == 2 ? OptionBackground : Parent::getHudDisplayMode();
}

//@WRITTEN 0x005220d8 SimGui::HudMtrWeapDisplay::onPreRender
void HudMtrWeapDisplay::onPreRender()
{
   if( !m_phaseMode && m_isShown && m_watchedVehicle ) {
      WeaponArray *weaponArray = m_watchedVehicle->weaponArray;
      if( !weaponArray ) return;
      Int32 columnGap = m_display[m_canvasMeetsMinimumResolution].columnGap;
      Int32 rowGap = m_display[m_canvasMeetsMinimumResolution].rowGap;
      Int32 groupWidth = m_display[m_canvasMeetsMinimumResolution].groupWidth;
      Int32 nameWidth = m_display[m_canvasMeetsMinimumResolution].nameWidth;
      Int32 gaugeWidth = m_display[m_canvasMeetsMinimumResolution].gaugeWidth;
      Int32 rowHeight = m_display[m_canvasMeetsMinimumResolution].rowHeight;
      Int32 slack = m_display[m_canvasMeetsMinimumResolution].slack;
      Int32 groupColumnsWidth = groupWidth * 3;
      extent.set( groupWidth + columnGap * 4 + nameWidth + gaugeWidth + groupColumnsWidth + slack,
                  (rowGap + rowHeight) * (weaponArray->mounts.size() + 1) + rowGap );
      m_weaponHeight = extent.y;
      if( m_extraCount > 0 )
         extent.y += rowGap + (rowGap + rowHeight) * m_extraCount;
      setPositionFraction( m_positionFraction );
   }
}

} // namespace SimGui

namespace SimGui {
//@WRITTEN 0x005221fc SimGui::HudMtrWeapDisplay::onRender
void HudMtrWeapDisplay::onRender( GFXSurface *s, Point2I offset, const Box2I &update )
{
   if( phaseTick() ) {
      if( m_phaseMode == 2 ) setVisible( false );
      m_phaseMode = 0;
      return;
   }
   if( !m_isShown || !m_watchedVehicle ) return;
   WeaponArray *wa = m_watchedVehicle->weaponArray;
   if( !wa ) return;
   Parent::onRender( s, offset, update );
   Int32 columnGap = m_display[m_canvasMeetsMinimumResolution].columnGap;
   Int32 rowGap = m_display[m_canvasMeetsMinimumResolution].rowGap;
   Int32 baseline = m_display[m_canvasMeetsMinimumResolution].baseline;
   Int32 groupWidth = m_display[m_canvasMeetsMinimumResolution].groupWidth;
   Int32 nameWidth = m_display[m_canvasMeetsMinimumResolution].nameWidth;
   Int32 gaugeWidth = m_display[m_canvasMeetsMinimumResolution].gaugeWidth;
   Int32 rowHeight = m_display[m_canvasMeetsMinimumResolution].rowHeight;
   Int32 headerGap = m_display[m_canvasMeetsMinimumResolution].headerGap;
   Int32 slack = m_display[m_canvasMeetsMinimumResolution].slack;
   GFXFont *font = m_resourceSets[m_canvasMeetsMinimumResolution].font;
   GFXFont *gray = m_display[m_canvasMeetsMinimumResolution].grayFont;
   GFXFont *dim = m_display[m_canvasMeetsMinimumResolution].dimFont;
   // -reads the watched vehicle's array after Parent::onRender;
   // the group and row walks below retain the earlier `wa`.
   Weapon *selected;
   Vehicle *selectionVehicle = m_watchedVehicle;
   selected = selectionVehicle->weaponArray ? selectionVehicle->weaponArray->getSelectedWeapon() : 0;
   bool groupMode = wa->getCurrentWeaponGroupMode() == 1;
   s->setHazeSource( GFX_HAZE_NONE );
   s->setShadeSource( GFX_SHADE_NONE );
   s->setFillMode( GFX_FILL_CONSTANT );
   s->setAlphaSource( GFX_ALPHA_CONSTANT );
   s->setConstantAlpha( 0.7f );
   if( m_layoutSettings[0] & 2 ) {
      RectI panel( offset.x + 1, offset.y + rowGap + rowHeight + rowGap, offset.x + extent.x - 2, offset.y + extent.y - 2 );
      if( m_canvasMeetsMinimumResolution == 1 ) panel.upperL.y -= 3;
      drawHudPanelBackground( s, PanelColor, panel );
      panel.upperL.x = columnGap * 3 + offset.x + nameWidth + groupWidth - headerGap - 1;
      panel.lowerR.y = panel.upperL.y;
      panel.upperL.y = offset.y + 1;
      panel.lowerR.x = panel.upperL.x + groupWidth * 3 - 1;
      drawHudPanelBackground( s, PanelColor, panel );
   }
   s->setAlphaSource( GFX_ALPHA_NONE );
   Point2I cursor = Point2I( offset.x, offset.y + rowGap + baseline );
   Point2I at = cursor;
   at.x += columnGap * 3 + groupWidth + nameWidth;
   char text[100];
   for( Int32 g = 0; g < 3; ++g ) {
      text[0] = '1' + g; text[1] = 0;
      s->drawText_p( font, &at, text ); at.x += groupWidth;
   }
   cursor.y += rowHeight + rowGap;
   for( Int32 i = 0; i < wa->mounts.size(); ++i ) {
      Weapon *w = wa->mountedItem( i );
      at = cursor;
      at.x += columnGap;
      text[0] = '1' + i; text[1] = 0;
      s->drawText_p( font, &at, text );
      if( w ) {
         at.x += columnGap + groupWidth;
         s->drawText_p( w->enabled ? font : gray, &at, w->shortName );
         at.x += columnGap + nameWidth;
         for( Int32 group = 0; group < 3; ++group ) {
            Point2I bitmapAt( at.x - 1, at.y + 1 - baseline );
            Point2I size( m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap->getWidth(), m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap->getHeight() );
            if( wa->getWeaponGroup(group)->getSlot(i) )
               s->drawBitmap2d( m_resourceSets[m_canvasMeetsMinimumResolution].firstBitmap, &bitmapAt, &size );
            else
               s->drawBitmap2d( m_resourceSets[m_canvasMeetsMinimumResolution].secondBitmap, &bitmapAt, &size );
            at.x += groupWidth;
         }
         if( w->typeDefinition->usesAmmo ) {
            at.x += gaugeWidth;
            sprintf( text, "%d", w->ammoCount );
            at.x -= font->getStrWidth( text );
            s->drawText_p( font, &at, text );
         } else {
            RectI box( at.x, cursor.y + 1 - baseline, at.x + gaugeWidth, cursor.y + rowHeight - 1 - baseline );
            s->drawRect2d( &box, GaugeBorderColor );
            RectI fill( box.upperL.x + 1, box.upperL.y + 1, box.upperL.x + (Int32)((gaugeWidth - 1) * w->energyFraction()), box.lowerR.y - 1 );
            s->drawRect2d_f( &fill, HighlightColor );
         }
         if( w == selected || ( groupMode && wa->getWeaponGroup(wa->currentGroup)->getSlot(i) ) ) {
            RectI box( cursor.x + 1, cursor.y - 1 - baseline, cursor.x + extent.x - 2 - slack, cursor.y + rowHeight + 1 - baseline );
            s->drawRect2d( &box, HighlightColor );
         }
      }
      cursor.y += rowHeight + rowGap;
   }
   Int32 shownGroup = wa->currentGroup;
   if( shownGroup < 3 ) {
      Int32 left = columnGap * 3 + nameWidth + groupWidth - headerGap + shownGroup * groupWidth - 1;
      Int32 right = left + groupWidth - 1;
      RectI box( offset.x + left, offset.y + 1, offset.x + right, offset.y + m_weaponHeight - 1 );
      s->drawRect2d( &box, HighlightColor );
   }
   cursor.set( offset.x, offset.y + m_weaponHeight + rowGap + baseline );
   MountPoint *slot;
   SSComponent *component;
   for( Int32 j = 0; j < m_extraCount; ++j ) {
      slot = m_watchedVehicle->mountSlotAt( j + m_firstExtra );
      if( slot->code ) {
         component = findRegistryEntryByKey( slot->code );
         UInt8 queued;
         Damage::Component *entry = m_watchedVehicle->esDamageRecord.findEntryByCode( j + m_firstExtra + ComponentDamageCodeBase );
         queued = entry->queued;
         at = cursor;
         at.x += columnGap;
         at.x += columnGap + groupWidth;
         s->drawText_p( queued ? gray : font, &at, entry->displayText );
         at.x += columnGap + nameWidth;
         at.x += groupWidth * 3;
         at.x += slack;
         const char *label = 0; bool hasLabel = false; bool hasGauge = false; float value = 0.0f;
         if( queued ) { hasLabel = true; label = SimTagDictionary::getString( manager, TextDestroyedTag ); }
         else switch( component->typeBit ) {
            case ComponentEcm: hasLabel = true; if( m_watchedVehicle->ecmRecord.enabled ) label = SimTagDictionary::getString( manager, IDSTR_OPT_ON ); else label = SimTagDictionary::getString( manager, IDSTR_OPT_OFF ); break;
            case ComponentCloak: hasLabel = true; if( m_watchedVehicle->testStatusFlag(CloakActiveFlag) ) label = SimTagDictionary::getString( manager, IDSTR_OPT_ON ); else label = SimTagDictionary::getString( manager, IDSTR_OPT_OFF ); break;
            case ComponentThermal: hasLabel = true; if( m_watchedVehicle->thermalRecord.enabled ) label = SimTagDictionary::getString( manager, IDSTR_OPT_ON ); else label = SimTagDictionary::getString( manager, IDSTR_OPT_OFF ); break;
            case ComponentBoosterA: case ComponentBoosterB: hasGauge = true; value = m_watchedVehicle->turbineBoostRecord.turbineBoostLevelOverDef(); break;
            case ComponentShieldCapacitor: hasGauge = true; value = m_watchedVehicle->shieldCapacitorRecord.drawSubsystemGaugeIfActive(); break;
            case ComponentCapacitor: hasGauge = true; value = m_watchedVehicle->capacitorRecord.drawSubsystemGaugeIfActive(); break;
            default: hasLabel = true; label = SimTagDictionary::getString( manager, IDSTR_OPT_ON ); break;
         }
         if( value + 0.005f >= 1.0f ) value = 1.0f;
         else if( value - 0.005f <= 0.0f ) value = 0.0f;
         if( hasLabel && label ) { at.x += gaugeWidth; at.x -= font->getStrWidth(label); s->drawText_p( font, &at, label ); }
         if( hasGauge ) {
            RectI box( at.x, cursor.y + 1 - baseline, at.x + gaugeWidth, cursor.y + rowHeight - 1 - baseline );
            s->drawRect2d( &box, GaugeBorderColor );
            RectI fill( box.upperL.x + 1, box.upperL.y + 1, box.upperL.x + (Int32)((gaugeWidth - 1) * value), box.lowerR.y - 1 );
            s->drawRect2d_f( &fill, HighlightColor );
         }
      }
      cursor.y += rowHeight + rowGap;
   }
}
} // namespace SimGui
