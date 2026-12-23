#include "guiButton.h"
#include "ssHudControls.h"
#include "ssMapViewDelegate.h"
#include "guiIRCServerFancyList.h"

#define SS_MAP_VIEW_LOW_RES_BUTTON_WIDTH 30
#define SS_MAP_VIEW_LOW_RES_BUTTON_HEIGHT 28
#define SS_MAP_VIEW_HIGH_RES_BUTTON_WIDTH 40
#define SS_MAP_VIEW_HIGH_RES_BUTTON_HEIGHT 32
#define SS_MAP_VIEW_LOW_RES_SPACING 2
#define SS_MAP_VIEW_HIGH_RES_SPACING 5
#define SS_MAP_VIEW_SCROLL_INSET 1
#define SS_MAP_VIEW_HELP_TEXT_LEFT_INSET 3
#define SS_MAP_VIEW_HELP_TEXT_TOP_INSET 6
#define SS_MAP_VIEW_HELP_TEXT_HORIZONTAL_INSET 6
#define SS_MAP_VIEW_HELP_PANEL_SPACING_COUNT 3
#define SS_MAP_VIEW_INSET_SIDE_COUNT 2

#include "ssHudMapView.h"
#include "ssActionCoordinator.h"
#include <simTerrain.h>

namespace SimGui
{
//@WRITTEN 0x00549a18 SimGui::MapViewDelegate::MapViewDelegate
MapViewDelegate::MapViewDelegate()
 : m_canvas( 0 ), m_canvasMeetsMinimumResolution( 0 ),
   m_previousContentExtent( 0, 0 ), m_helpControl( 0 ) {}

//@WRITTEN 0x00549a64 SimGui::MapViewDelegate::onMessage
DWORD MapViewDelegate::onMessage( SimObject *sender, DWORD message )
{
   switch( message )
   {
      case SS_MAP_VIEW_CLOSE_MESSAGE:
      {
         Console->setBoolVariable( "$Client::InMapView", false );
         ActionCoordinator *coordinator = static_cast<ActionCoordinator *>( manager->findObject( ActionCoordinatorId ) );
         coordinator->returnToPlayScreen();
         return 0;
      }
      case IDMVI_BTN_ZOOM_IN:
      {
         HudMapView *map = static_cast<HudMapView *>( m_canvas->getContentControl()->findControlWithTag( IDMVI_MAP_VIEW ) );
         if( map ) map->stepMapZoomLevel( true );
         return 0;
      }
      case IDMVI_BTN_ZOOM_OUT:
      {
         HudMapView *map = static_cast<HudMapView *>( m_canvas->getContentControl()->findControlWithTag( IDMVI_MAP_VIEW ) );
         if( map ) map->stepMapZoomLevel( false );
         return 0;
      }
      case IDMVI_BTN_CENTER:
      {
         HudMapView *map = static_cast<HudMapView *>( m_canvas->getContentControl()->findControlWithTag( IDMVI_MAP_VIEW ) );
         if( map ) map->centerMapViewOnDefaultIcon();
         return 0;
      }
   }
   return Parent::onMessage( sender, message );
}

//@WRITTEN 0x00549b14 SimGui::MapViewDelegate::preRender
void MapViewDelegate::preRender()
{
   Point2I extent = m_canvas->getContentControl()->extent;
   if( extent.x != m_previousContentExtent.x || extent.y != m_previousContentExtent.y ) {
      m_previousContentExtent = extent;
      loadHudButtonBitmaps();
   }
}

//@WRITTEN 0x00549b60 SimGui::MapViewDelegate::onAdd
bool MapViewDelegate::onAdd()
{
   if( !Parent::onAdd() ) return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   m_helpControl = new GuiSPHelpCtrl;
   Console->setBoolVariable( "$Gui::ResumeNoFade", true );
   return true;
}

//@WRITTEN 0x00549bcc SimGui::MapViewDelegate::onGainDelegation
void MapViewDelegate::onGainDelegation()
{
   if( m_helpControl ) m_canvas->setHelpCtrl( m_helpControl );
}

//@WRITTEN 0x00549be0 SimGui::MapViewDelegate::onLoseDelegation
void MapViewDelegate::onLoseDelegation()
{
   m_helpControl = 0;
   m_canvas->setHelpCtrl( 0 );
}

// The original takes newContent's address and drops it (the parameter homed at entry, never read): the same case
// as InputConfigDelegate::onNewContentControl, where the comment says what is known (maintainer's ruling, 2026-12-09).
//@WRITTEN 0x00549bf0 SimGui::MapViewDelegate::onNewContentControl
void MapViewDelegate::onNewContentControl( Control *oldContent, Control *newContent )
{
   &newContent;             // see above: the address taken, nothing else
   Console->evaluate( "clientCursorOn();", true, 0, 0 );
   m_previousContentExtent.set( 0, 0 );
   loadHudButtonBitmaps();
   HudPalModCtrl *palette = new HudPalModCtrl;
   manager->addObject( palette );
   palette->applyPalette( palette->m_paletteIndex );
   manager->deleteObject( palette );
}

//@WRITTEN 0x00549c64 SimGui::MapViewDelegate::onKeyRepeat
void MapViewDelegate::onKeyRepeat( const Event &event )
{
   if( event.diKeyCode != DIK_ESCAPE ) onKeyDown( event );
}

//@WRITTEN 0x00549c74 SimGui::MapViewDelegate::onKeyDown
void MapViewDelegate::onKeyDown( const Event &event )
{
   GuiScrollCtrl *scroll = dynamic_cast<GuiScrollCtrl *>(
      m_canvas->getContentControl()->findControlWithTag( IDMVI_SCROLL_VIEW ) );
   if( event.diKeyCode == DIK_ESCAPE ) {
      Control *dialog = m_canvas->getTopDialog();
      if( dialog && m_canvas->getTopDialog()->getTag() == IDDLG_FORCE_EXIT ) return;
      onMessage( NULL, SS_MAP_VIEW_CLOSE_MESSAGE );
      return;
   }
   Control *map = m_canvas->getContentControl()->findControlWithTag( IDMVI_MAP_VIEW );
   if( !map ) return;
   const bool canLeft = map->position.x <= 0;
   const bool canUp = map->position.y <= 0;
   switch( event.diKeyCode ) {
      case DIK_DELETE: static_cast<HudMapView *>( map )->clearSelectedMapIcon(); return;
      case DIK_NUMPAD5: onMessage( NULL, IDMVI_BTN_CENTER ); return;
      case DIK_SUBTRACT: onMessage( NULL, IDMVI_BTN_ZOOM_OUT ); return;
      case DIK_ADD: onMessage( NULL, IDMVI_BTN_ZOOM_IN ); return;
      case DIK_NUMPAD8:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::UpArrow );
         return;
      case DIK_NUMPAD2:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::DownArrow );
         return;
      case DIK_NUMPAD4:
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::LeftArrow );
         return;
      case DIK_NUMPAD6:
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::RightArrow );
         return;
      case DIK_NUMPAD7:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::UpArrow );
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::LeftArrow );
         return;
      case DIK_NUMPAD9:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::UpArrow );
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::RightArrow );
         return;
      case DIK_NUMPAD1:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::DownArrow );
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::LeftArrow );
         return;
      case DIK_NUMPAD3:
         if( canUp ) scroll->scrollByRegion( ScrollCtrl::DownArrow );
         if( canLeft ) scroll->scrollByRegion( ScrollCtrl::RightArrow );
         return;
      default: Parent::onKeyDown( event ); return;
   }
}

//@WRITTEN 0x00549ed4 SimGui::MapViewDelegate::loadHudButtonBitmaps
void MapViewDelegate::loadHudButtonBitmaps()
{
   m_canvasMeetsMinimumResolution = hudCanvasMeetsMinResolution( manager );
   Control *content = m_canvas->getContentControl();
   GuiButton *back = dynamic_cast<GuiButton *>( content->findControlWithTag( IDMVI_BTN_EXIT ) );
   GuiButton *zoomIn = dynamic_cast<GuiButton *>( content->findControlWithTag( IDMVI_BTN_ZOOM_IN ) );
   GuiButton *zoomOut = dynamic_cast<GuiButton *>( content->findControlWithTag( IDMVI_BTN_ZOOM_OUT ) );
   GuiButton *center = dynamic_cast<GuiButton *>( content->findControlWithTag( IDMVI_BTN_CENTER ) );
   Control *viewport = content->findControlWithTag( IDMVI_MAP_FRAME );
   Control *helpPanel = content->findControlWithTag( IDMVI_STATUS_FRAME );
   Control *scroll = content->findControlWithTag( IDMVI_SCROLL_VIEW );
   GuiTextFormat *label = dynamic_cast<GuiTextFormat *>( content->findControlWithTag( IDMVI_STATUS_VIEW ) );
   Int32 gap;
   if( m_canvasMeetsMinimumResolution == 0 ) {
      gap = SS_MAP_VIEW_LOW_RES_SPACING;
      back->extent.set( SS_MAP_VIEW_LOW_RES_BUTTON_WIDTH, SS_MAP_VIEW_LOW_RES_BUTTON_HEIGHT );
      back->setBitmapArrayByName( "but_hud_back_low.pba" );
      zoomIn->setBitmapArrayByName( "but_hud_zoomin_low.pba" );
      zoomOut->setBitmapArrayByName( "but_hud_zoomout_low.pba" );
      center->setBitmapArrayByName( "but_hud_center_low.pba" );
   }
   else {
      gap = SS_MAP_VIEW_HIGH_RES_SPACING;
      back->extent.set( SS_MAP_VIEW_HIGH_RES_BUTTON_WIDTH, SS_MAP_VIEW_HIGH_RES_BUTTON_HEIGHT );
      back->setBitmapArrayByName( "but_hud_back.pba" );
      zoomIn->setBitmapArrayByName( "but_hud_zoomin.pba" );
      zoomOut->setBitmapArrayByName( "but_hud_zoomout.pba" );
      center->setBitmapArrayByName( "but_hud_center.pba" );
   }
   zoomIn->extent = back->extent; zoomOut->extent = back->extent;
   helpPanel->extent = back->extent;
   center->extent = back->extent;
   back->position.set( gap, content->extent.y - back->extent.y - gap );
   zoomOut->position.set( content->extent.x - gap - zoomOut->extent.x, back->position.y );
   zoomIn->position.set( zoomOut->position.x - gap - zoomIn->extent.x, back->position.y );
   center->position.set( zoomIn->position.x - gap - center->extent.x, back->position.y );
   helpPanel->extent.x = center->position.x - SS_MAP_VIEW_HELP_PANEL_SPACING_COUNT * gap - back->extent.x;
   helpPanel->position.set( back->position.x + back->extent.x + gap, back->position.y );
   viewport->position.set( gap, gap );
   viewport->extent.set( content->extent.x - gap - gap, back->position.y - gap - gap );
   scroll->position.set( SS_MAP_VIEW_SCROLL_INSET, SS_MAP_VIEW_SCROLL_INSET );
   scroll->extent = viewport->extent;
   scroll->extent -= SS_MAP_VIEW_INSET_SIDE_COUNT * SS_MAP_VIEW_SCROLL_INSET;
   scroll->resize( scroll->position, scroll->extent );
   label->setFont( 0, m_canvasMeetsMinimumResolution == SS_HUD_HIGH_RESOLUTION
                     ? IDFNT_HUD_HIGH_RES_GRAY : IDFNT_HUD_LOW_RES_GRAY );
   label->position.set( SS_MAP_VIEW_HELP_TEXT_LEFT_INSET, SS_MAP_VIEW_HELP_TEXT_TOP_INSET );
   label->extent = helpPanel->extent;
   label->extent.x -= SS_MAP_VIEW_HELP_TEXT_HORIZONTAL_INSET;
   if( m_helpControl ) m_helpControl->setTextControl( label );
}
}
