//
// ssHudMtrSelectPopUp.cpp -- SimGui::HudMtrSelectPopUp (the original TU).  Layout
// and evidence: SimGui/inc/ssHudControls.h.
//
// The popup's own child controls and preference rows are created by the original bodies below.
//
#include <grdFile.h>
#include <ssHudControls.h>
#include <console.h>
#include <g_surfac.h>
#include <simGuiCanvas.h>
#include <simTagDictionary.h>
#include <ssTags.h>

namespace SimGui
{

#define SS_HUD_PREFS_PANEL_COLOR 0xf7
#define SS_HUD_PREFS_DIVIDER_DRAGGING_COLOR 0xf0
#define SS_HUD_PREFS_DIVIDER_IDLE_COLOR 0xf1
#define SS_HUD_PREFS_FIXED_ROWS 2
#define SS_HUD_PREFS_BORDER_SIDES 2
#define SS_HUD_PREFS_LOW_SIDE_PADDING 2
#define SS_HUD_PREFS_HIGH_SIDE_PADDING 4
#define SS_HUD_PREFS_LOW_VERTICAL_PADDING 1
#define SS_HUD_PREFS_HIGH_VERTICAL_PADDING 2
#define SS_HUD_PREFS_LOW_ROW_WIDTH 120
#define SS_HUD_PREFS_HIGH_ROW_WIDTH 165
#define SS_HUD_PREFS_LOW_ROW_HEIGHT 11
#define SS_HUD_PREFS_HIGH_ROW_HEIGHT 14
#define SS_HUD_PREFS_PALETTE_ROW_TOP_GAPS 3

//---------------------------------------------------------------------------------------------
// HudMtrCtrl(), the two vtables, Point2I[2] (vector_new_ldtc_,
// element constructor), then the body: popup identity and manager element id, side padding,
// close-box insets, per-resolution row extents, font tags and each resource set's width.
//@WRITTEN 0x00527718 SimGui::HudMtrSelectPopUp::HudMtrSelectPopUp
HudMtrSelectPopUp::HudMtrSelectPopUp()
{
   tag = IDHUD_SELECT;
   m_layoutElementId = SS_HUD_SELECT_POPUP_ELEMENT_ID;
   m_isDeletable = false;
   m_closeBox = 0;
   m_paletteControl = 0;
   m_sidePadding[ SS_HUD_LOW_RESOLUTION ] = SS_HUD_PREFS_LOW_SIDE_PADDING;
   m_closeBoxInset[ SS_HUD_LOW_RESOLUTION ] = SS_HUD_PREFS_LOW_VERTICAL_PADDING;
   m_sidePadding[ SS_HUD_HIGH_RESOLUTION ] = SS_HUD_PREFS_HIGH_SIDE_PADDING;
   m_closeBoxInset[ SS_HUD_HIGH_RESOLUTION ] = SS_HUD_PREFS_HIGH_VERTICAL_PADDING;
   m_preferenceRowExtent[ SS_HUD_LOW_RESOLUTION ].set(
      Console->getIntVariable( "$Localize::HudPrefExtent_LR", SS_HUD_PREFS_LOW_ROW_WIDTH ),
      SS_HUD_PREFS_LOW_ROW_HEIGHT );
   m_preferenceRowExtent[ SS_HUD_HIGH_RESOLUTION ].set(
      Console->getIntVariable( "$Localize::HudPrefExtent_HR", SS_HUD_PREFS_HIGH_ROW_WIDTH ),
      SS_HUD_PREFS_HIGH_ROW_HEIGHT );
   m_resourceSets[ SS_HUD_LOW_RESOLUTION ].fontTag = IDFNT_HUD_LOW_RES;
   m_resourceSets[ SS_HUD_HIGH_RESOLUTION ].fontTag = IDFNT_HUD_HIGH_RES;
   m_resourceSets[ SS_HUD_LOW_RESOLUTION ].extent.x =
      m_sidePadding[ SS_HUD_LOW_RESOLUTION ] * SS_HUD_PREFS_BORDER_SIDES +
      m_preferenceRowExtent[ SS_HUD_LOW_RESOLUTION ].x;
   m_resourceSets[ SS_HUD_HIGH_RESOLUTION ].extent.x =
      m_sidePadding[ SS_HUD_HIGH_RESOLUTION ] * SS_HUD_PREFS_BORDER_SIDES +
      m_preferenceRowExtent[ SS_HUD_HIGH_RESOLUTION ].x;
}

//---------------------------------------------------------------------------------------------
// Parent onAdd, create the close box and palette control, then add each to the
// manager before adding it as a child of this popup.
//@WRITTEN 0x00527828 SimGui::HudMtrSelectPopUp::onAdd
bool HudMtrSelectPopUp::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_closeBox = new HudCloseBox;
   Int32 size = m_preferenceRowExtent[ 0 ].y;
   m_closeBox->m_resourceSets[ 0 ].extent.set( size, size );
   size = m_preferenceRowExtent[ 1 ].y;
   m_closeBox->m_resourceSets[ 1 ].extent.set( size, size );
   m_closeBox->setTargetTag( tag );
   manager->addObject( m_closeBox );
   addObject( m_closeBox );

   m_paletteControl = new HudPalModCtrl;
   m_paletteControl->m_resourceSets[ 0 ].extent = m_preferenceRowExtent[ 0 ];
   m_paletteControl->m_resourceSets[ 1 ].extent = m_preferenceRowExtent[ 1 ];
   manager->addObject( m_paletteControl );
   addObject( m_paletteControl );
   return true;
}

//---------------------------------------------------------------------------------------------
// Build one meter-option row for every element id in the by-value vector.
//@WRITTEN 0x00527930 SimGui::HudMtrSelectPopUp::openHudElementPrefs
void HudMtrSelectPopUp::openHudElementPrefs( Vector<Hud::MeterType> elementIds )
{
   if( !m_paletteControl || !m_closeBox )
      return;

   for( Int32 index = 0; index < elementIds.size(); index++ )
   {
      HudMeterCheckBox *row = new HudMeterCheckBox;
      row->m_resourceSets[ 0 ].extent = m_preferenceRowExtent[ 0 ];
      row->m_resourceSets[ 1 ].extent = m_preferenceRowExtent[ 1 ];
      row->setHudElement( elementIds[ index ] );
      manager->addObject( row );
      addObject( row );
   }

   m_resourceSets[ 0 ].extent.y =
      ( m_preferenceRowExtent[ 0 ].y + m_closeBoxInset[ 0 ] ) * ( elementIds.size() + SS_HUD_PREFS_FIXED_ROWS ) +
      m_closeBoxInset[ 0 ] * SS_HUD_PREFS_BORDER_SIDES;
   m_resourceSets[ 1 ].extent.y =
      ( m_preferenceRowExtent[ 1 ].y + m_closeBoxInset[ 1 ] ) * ( elementIds.size() + SS_HUD_PREFS_FIXED_ROWS ) +
      m_closeBoxInset[ 1 ] * SS_HUD_PREFS_BORDER_SIDES;

   m_isShown = true;
   m_isInteractive = true;
   setVisible( true );
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
}

//---------------------------------------------------------------------------------------------
// Keep the two popup controls; remove and queue every preference row.
//@WRITTEN 0x00527a78 SimGui::HudMtrSelectPopUp::hideHud
void HudMtrSelectPopUp::hideHud()
{
   if( size() )
      for( SimSet::iterator cursor = end() - 1; cursor >= begin(); --cursor )
         if( *cursor != m_closeBox && *cursor != m_paletteControl )
         {
            removeObject( *cursor );
            manager->deleteObject( *cursor );
         }

   m_isShown = false;
   m_isInteractive = false;
   setVisible( false );
   if( root && root->getMouseLockedControl() == this )
      root->mouseUnlock();
}

//---------------------------------------------------------------------------------------------
// The hit area ends at the close-box row, not at the popup's full height.
//@WRITTEN 0x00527afc SimGui::HudMtrSelectPopUp::containsPoint
bool HudMtrSelectPopUp::containsPoint( Point2I pt )
{
   if( m_closeBox )
   {
      Point2I lowerRight( extent.x - 1,
         m_closeBox->extent.y + m_closeBoxInset[ m_canvasMeetsMinimumResolution ] * SS_HUD_PREFS_BORDER_SIDES - 1 );
      if( pt.x < 0 || pt.y < 0 || pt.x > lowerRight.x || pt.y > lowerRight.y )
         return false;
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// Draw the translucent panel, the meter body, its divider and title, then children.
//@WRITTEN 0x00527b64 SimGui::HudMtrSelectPopUp::onRender
void HudMtrSelectPopUp::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   if( !m_isShown || size() == 0 )
      return;

   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setFillMode( GFX_FILL_CONSTANT );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( SS_HUD_OVERLAY_OPACITY );

   RectI panel( offset.x, offset.y, offset.x + extent.x - 1, offset.y + extent.y - 1 );
   surface->drawRect2d_f( &panel, SS_HUD_PREFS_PANEL_COLOR );
   surface->setAlphaSource( GFX_ALPHA_NONE );

   Parent::onRender( surface, offset, updateRect );

   if( m_closeBox )
   {
      Point2I dividerStart( 0, m_closeBox->extent.y + m_closeBoxInset[ m_canvasMeetsMinimumResolution ] * SS_HUD_PREFS_BORDER_SIDES - 1 );
      Point2I dividerEnd( extent.x - 1, dividerStart.y );
      dividerStart += offset;
      dividerEnd += offset;
      const DWORD color = m_isDragging ? SS_HUD_PREFS_DIVIDER_DRAGGING_COLOR
                                       : SS_HUD_PREFS_DIVIDER_IDLE_COLOR;
      surface->drawLine2d( &dividerStart, &dividerEnd, color );
   }

   Point2I titlePosition( m_sidePadding[ m_canvasMeetsMinimumResolution ], m_closeBoxInset[ m_canvasMeetsMinimumResolution ] );
   titlePosition += offset;
   surface->drawText_p( m_resourceSets[ m_canvasMeetsMinimumResolution ].font, &titlePosition, SimTagDictionary::getString( manager, IDSTR_HUD_PREFS ) );
   renderChildControls( surface, offset, updateRect );
}

//---------------------------------------------------------------------------------------------
// Reposition the close box, palette control and every preference row.
//@WRITTEN 0x00527d24 SimGui::HudMtrSelectPopUp::setCanvasMeetsMinimumResolution
void HudMtrSelectPopUp::setCanvasMeetsMinimumResolution( Int32 ok )
{
   Parent::setCanvasMeetsMinimumResolution( ok );
   if( size() == 0 )
      return;

   m_closeBox->position.set( extent.x - m_closeBoxInset[ m_canvasMeetsMinimumResolution ]
                             - m_preferenceRowExtent[ m_canvasMeetsMinimumResolution ].y,
                             m_closeBoxInset[ m_canvasMeetsMinimumResolution ] );

   Int32 rowY = m_preferenceRowExtent[ m_canvasMeetsMinimumResolution ].y
              + m_closeBoxInset[ m_canvasMeetsMinimumResolution ] * 2
              + m_closeBoxInset[ m_canvasMeetsMinimumResolution ];
   m_paletteControl->position.set( m_sidePadding[ m_canvasMeetsMinimumResolution ], rowY );

   rowY += m_preferenceRowExtent[ m_canvasMeetsMinimumResolution ].y
         + m_closeBoxInset[ m_canvasMeetsMinimumResolution ];
   for( Int32 index = size() - 1; index >= 0; index-- )
   {
      if( objectList[ index ] != m_closeBox && objectList[ index ] != m_paletteControl )
      {
         Control *row = static_cast<Control *>( objectList[ index ] );
         if( !row )
            continue;
         row->position.set( m_sidePadding[ m_canvasMeetsMinimumResolution ], rowY );
         rowY += m_preferenceRowExtent[ m_canvasMeetsMinimumResolution ].y
               + m_closeBoxInset[ m_canvasMeetsMinimumResolution ];
      }
   }
}

}  // namespace SimGui
