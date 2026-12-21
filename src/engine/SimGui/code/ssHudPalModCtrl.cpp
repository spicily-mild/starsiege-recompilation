//
// ssHudPalModCtrl.cpp -- SimGui::HudPalModCtrl. Layout:
// SimGui/inc/ssHudControls.h.
//
#include <ssHudControls.h>
#include <g_surfac.h>
#include "simGame.h"
#include <ssHudManager.h>

namespace SimGui
{

// HudSimpleText, the vtables, active state, palette index and font tags.
//@WRITTEN 0x0050e0e8 SimGui::HudPalModCtrl::HudPalModCtrl
HudPalModCtrl::HudPalModCtrl()
{
   active = true;
   m_paletteIndex = 0;
   m_textTag = IDSTR_COLOR_SCHEME;
   m_resourceSets[ LowResolutionResourceSet ].fontTag = IDFNT_HUD_LOW_RES_DIM;
   m_resourceSets[ LowResolutionResourceSet ].highlightFontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[ HighResolutionResourceSet ].fontTag = IDFNT_HUD_HIGH_RES_DIM;
   m_resourceSets[ HighResolutionResourceSet ].highlightFontTag = IDFNT_HUD_HIGH_RES;
}

//---------------------------------------------------------------------------------------------
// (79 bytes). Add the control, assign its object id,
// then restore and clamp the palette index from HudLayout.
//@WRITTEN 0x0050e144 SimGui::HudPalModCtrl::onAdd
bool HudPalModCtrl::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   manager->assignId( this, SS_HUD_PALETTE_CONTROL_OBJECT_ID );
   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   Int32 paletteIndex = layout ? layout->paletteIndex : 0;
   if( paletteIndex >= PaletteCount )
      paletteIndex = 0;
   m_paletteIndex = paletteIndex;
   return true;
}

//---------------------------------------------------------------------------------------------
// Install the selected HUD colors into the client palette and persist the index.
//@WRITTEN 0x0050e194 SimGui::HudPalModCtrl::applyPalette
void HudPalModCtrl::applyPalette( Int32 paletteIndex )
{
   enum { BaseColorCount = 8, AccentColorCount = 6 };
   struct HudPaletteColor { Int32 index; BYTE rgb[ 3 ]; BYTE reserved; };
   static const HudPaletteColor baseColors[ BaseColorCount ] =
   {
      { 240, { 255, 255,   0 }, 0 }, { 241, {   0,   0, 255 }, 0 },
      { 242, { 255,   0,   0 }, 0 }, { 243, { 128,   0, 128 }, 0 },
      { 249, {   2, 253, 222 }, 0 }, { 250, { 253, 140,  49 }, 0 },
      { 252, { 192, 192, 192 }, 0 }, { 253, { 128, 128, 128 }, 0 }
   };
   static const HudPaletteColor accentColors[ HudPalModCtrl::PaletteCount ][ AccentColorCount ] =
   {
      { { 244, {  55, 151,  32 }, 0 }, { 245, {  43, 198,   7 }, 0 }, { 246, {   0, 252,  32 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 235, 250,   0 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, { 213, 179,  10 }, 0 }, { 245, { 255, 218,  35 }, 0 }, { 246, { 255, 246,   0 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 240,   9, 248 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, {   8, 121, 225 }, 0 }, { 245, {   0, 187, 252 }, 0 }, { 246, {   2, 213, 250 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 255, 222,   0 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, { 205, 132,   4 }, 0 }, { 245, { 252, 158,   0 }, 0 }, { 246, { 254, 193,   6 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, {   9, 157, 210 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, { 176,  47,  47 }, 0 }, { 245, { 221,  42,  42 }, 0 }, { 246, { 255, 218,  35 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 255, 218,  35 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, {  78,  69,  69 }, 0 }, { 245, { 116, 107, 107 }, 0 }, { 246, { 139, 139, 134 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 243, 237, 237 }, 0 }, { 251, {  32,  32,  32 }, 0 } },
      { { 244, { 128,  27, 140 }, 0 }, { 245, { 175,  44, 190 }, 0 }, { 246, { 229,   2, 255 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, { 255, 217,  32 }, 0 }, { 251, { 128, 128, 128 }, 0 } },
      { { 244, {  47,  30, 213 }, 0 }, { 245, { 255,  55,   1 }, 0 }, { 246, { 173, 251, 146 }, 0 },
        { 247, {  10,  10,  10 }, 0 }, { 248, {   0, 162, 255 }, 0 }, { 251, { 128, 128, 128 }, 0 } }
   };

   if( paletteIndex >= HudPalModCtrl::PaletteCount )
      paletteIndex = 0;
   m_paletteIndex = paletteIndex;

   Resource<GFXPalette> palette = SimGame::get()->getWorld( SimGame::CLIENT )->getPalette();
   if( palette.operator bool() )
   {
      Int32 i;
      for( i = 0; i < BaseColorCount; ++i )
      {
         const HudPaletteColor &source = baseColors[ i ];
         Int32 index = source.index;
         palette->palette[ 0 ].color[ index ].peRed = source.rgb[ 0 ];
         palette->palette[ 0 ].color[ index ].peGreen = source.rgb[ 1 ];
         palette->palette[ 0 ].color[ index ].peBlue = source.rgb[ 2 ];
      }
      for( i = 0; i < AccentColorCount; ++i )
      {
         const HudPaletteColor &source = accentColors[ m_paletteIndex ][ i ];
         Int32 index = source.index;
         palette->palette[ 0 ].color[ index ].peRed = source.rgb[ 0 ];
         palette->palette[ 0 ].color[ index ].peGreen = source.rgb[ 1 ];
         palette->palette[ 0 ].color[ index ].peBlue = source.rgb[ 2 ];
      }
      SimGame::get()->getWorld( SimGame::CLIENT )->setPalette( palette, -1 );
      palette->notePaletteChanged();
   }

   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout )
      layout->paletteIndex = m_paletteIndex;
}

//---------------------------------------------------------------------------------------------
// (nothing refers to it).  The client world palette gets a grey ramp in entries 0xec..0xfb (14, 28 ... 224).
//@WRITTEN 0x0050e2b4 hudInstallGrayRamp
static void hudInstallGrayRamp()
{
   Resource<GFXPalette> palette = SimGame::get()->getWorld( SimGame::CLIENT )->getPalette();
   if( palette.operator bool() )
   {
      BYTE step = 14;
      BYTE level = step;
      for( Int32 i = 0xec; i < 0xfc; ++i )
      {
         palette->palette[ 0 ].color[ i ].peRed = level;
         palette->palette[ 0 ].color[ i ].peGreen = level;
         palette->palette[ 0 ].color[ i ].peBlue = level;
         level += step;
      }
      SimGame::get()->getWorld( SimGame::CLIENT )->setPalette( palette, -1 );
      palette->notePaletteChanged();
   }
}

//---------------------------------------------------------------------------------------------
// Advance the selected HUD palette and apply it.
//@WRITTEN 0x0050e358 SimGui::HudPalModCtrl::onAction
void HudPalModCtrl::onAction()
{
   applyPalette( m_paletteIndex + 1 );
}

//---------------------------------------------------------------------------------------------
// Draw the normal or highlighted label font for the current resolution.
//@WRITTEN 0x0050e368 SimGui::HudPalModCtrl::onRender
void HudPalModCtrl::onRender( GFXSurface *sfc, Point2I offset, const Box2I & /*updateRect*/ )
{
   Resource<GFXFont> *fontResource = stateOver
      ? &m_resourceSets[ m_canvasMeetsMinimumResolution ].highlightFont
      : &m_resourceSets[ m_canvasMeetsMinimumResolution ].font;
   GFXFont *font = *fontResource;
   if( font )
      sfc->drawText_p( font, &offset, m_text );
}

} // namespace SimGui
