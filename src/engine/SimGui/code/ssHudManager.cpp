
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>              // only for its default-argument literals ".dtb", ".dtf" (this module's pool opens ".dtb .dtf .sae")
#include <simGame.h>
#include <soundFX.h>
#include <ssActionCoordinator.h>
#include <ssHudManager.h>
#include <ssHudControls.h>
#include <ssVehicleClass.h>
class Vehicle;

// Viewport flags, and: the module's first statics (its string pool follows them).  setViewportFlags
// writes them; the chat receiver and resize read them.
BYTE gViewportFlag0 = 0;
BYTE gViewportFlag1 = 0;

// The well-known id the viewport resize looks up: 0x28b = 651, the Starsiege-only block (640 Database, 649 ForceScopeHandler,
// 650 CDAudio, 651 the HudManager).
#define SimHudManagerId    651      // 0x28b

#define SS_HUD_LAG_INDICATOR_POSITION_FRACTION 0.65f

namespace SimGui
{

// The ids and tags the bodies name by value.
enum
{
   HmSelfId          = HudManagerObjectId,
   HmPrefsObjectId   = HudLayoutObjectId,
   HmCursorAction    = IDACTION_TOGGLE_HUD_CONFIG,
   HmLetterboxTop    = IDPLY_TOP_WIDSCREEN_BAND,
   HmLetterboxBottom = IDPLY_BOTTOM_WIDSCREEN_BAND,
   HmSfxLockOn       = IDSFX_COMPUTER_ON,
};

// TSControl's constructor, then the element vector, the target state and the two-pass setup of
// the element tables.
//@WRITTEN 0x0050b50c SimGui::HudManager::HudManager
HudManager::HudManager()
{
   m_watchedVehicle       = 0;
   m_cursorVisible = 0;
   m_targetStateTime = 0.0f;
   for( Int32 i = 0; i < SS_HUD_CAMERA_LABEL_COUNT; i++ )
      m_cameraLabels[ i ] = 0;
}


// Control::findHitControl's z-order walk with one extra test: a HudMtrCtrl child that is not
// shown is passed over.
//@WRITTEN 0x0050b564 SimGui::HudManager::findHitControl
Control *HudManager::findHitControl( const Point2I &pt )
{
   Point2I ptemp = pt;
   iterator i;
   for( i = end();; )
   {
      if( i == begin() )
         break;
      i--;
      Control *ctrl = dynamic_cast<Control *>( *i );
      if( ctrl->flags.test( Visible ) && ctrl->pointInControl( ptemp ) )
      {
         HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>( ctrl );
         if( meter && !meter->m_isInteractive )
            continue;
         ptemp.x -= ctrl->position.x;
         ptemp.y -= ctrl->position.y;
         return ctrl->findHitControl( ptemp );
      }
   }
   return this;
}

// Stores the two viewport flags, then re-applies the HUD's current position and extent, which
// re-lays the HUD out for the flags just written.  The manager is looked up by well-known id and
// not tested for null.
//@WRITTEN 0x0050b648 SimGui::HudManager::setViewportFlags
void SimGui::HudManager::setViewportFlags(bool in_flag0, bool in_flag1)
{
   gViewportFlag0 = in_flag0;
   gViewportFlag1 = in_flag1;

   SimManager *manager = SimGame::get()->getManager(SimGame::CLIENT);
   SimGui::HudManager *hud =
      dynamic_cast<SimGui::HudManager *>(manager->findObject((SimObjectId)SimHudManagerId));

   if (hud)
      hud->resize(hud->position, hud->extent);
}

//---------------------------------------------------------------------------------------------
// Returns the client HUD object: the client manager's object with the well-known HUD id, cast to
// a HudManager.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0050b6b0 SimGui::HudManager::get
SimGui::HudManager *SimGui::HudManager::get()
{
   SimManager *mgr = SimGame::get()->getManager( SimGame::CLIENT );
   return dynamic_cast<SimGui::HudManager *>( mgr->findObject( (SimObjectId) HudManagerId ) );
}

// Builds the two HudSimpleText controls, then re-applies the HUD's own position and extent.  It
// does not call Control::onWake.
//@WRITTEN 0x0050b6f4 SimGui::HudManager::onWake
void HudManager::onWake()
{
   for( Int32 i = 0; i < SS_HUD_CAMERA_LABEL_COUNT; i++ )
   {
      m_cameraLabels[ i ] = new HudSimpleText;
      m_cameraLabels[ i ]->m_resourceSets[ SS_HUD_LOW_RESOLUTION ].fontTag = IDFNT_HUD_LOW_RES;
      m_cameraLabels[ i ]->m_resourceSets[ SS_HUD_HIGH_RESOLUTION ].fontTag = IDFNT_HUD_HIGH_RES;
      manager->addObject( m_cameraLabels[ i ] );
      root->getContentControl()->addObject( m_cameraLabels[ i ] );
      m_cameraLabels[ i ]->setVisible( false );
      HudSimpleText *label = m_cameraLabels[ i ];
      label->m_useHudManager = false;
      label->setPositionFraction( label->m_positionFraction );
   }
   resize( position, extent );
}

//---------------------------------------------------------------------------------------------
// Adds the HUD to the manager.
//@WRITTEN 0x0050b7cc SimGui::HudManager::onAdd
bool HudManager::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   if( Console->getBoolVariable( "$Gui::NoAutoCreate", false ) )
      return true;

   manager->assignId( this, HmSelfId );
   HudMtrSelectPopUp *popup = new HudMtrSelectPopUp;
   manager->addObject( popup );
   addObject( popup );
   addHudElement( 9 );
   HudBitmapCtrl *lagIndicator = new HudBitmapCtrl;
   manager->addObject( lagIndicator );
   manager->assignId( lagIndicator, LagIndicatorId );
   addObject( lagIndicator );
   lagIndicator->setPositionFraction(
      Point2F( SS_HUD_LAG_INDICATOR_POSITION_FRACTION, 0.0f ) );
   lagIndicator->setBitmapResourceTag( IDBMP_LIGHTNING_LOW,
      HudBitmapCtrl::LowResolutionBitmap );
   lagIndicator->setBitmapResourceTag( IDBMP_LIGHTNING_HIGH,
      HudBitmapCtrl::HighResolutionBitmap );
   lagIndicator->setDrawEnabled( false );
   resize( position, extent );
   return true;
}

//---------------------------------------------------------------------------------------------
// Drops the watched vehicle's notify link, then removes the HUD.
//@WRITTEN 0x0050b8e4 SimGui::HudManager::onRemove
void HudManager::onRemove()
{
   if( m_watchedVehicle )
      clearNotify( m_watchedVehicle );
   m_watchedVehicle = 0;
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// Forgets the watched vehicle when it is deleted.
//@WRITTEN 0x0050b90c SimGui::HudManager::onDeleteNotify
void HudManager::onDeleteNotify( SimObject *object )
{
   Parent::onDeleteNotify( object );
   if( object == m_watchedVehicle )
   {
      removeDeletableHudElements();
      m_watchedVehicle = 0;
   }
}

// The HUD's attached-vehicle setter: drops the old vehicle's notify link and takes the new one's.
//@WRITTEN 0x0050b938 SimGui::HudManager::eventSetNotifiedRefs
void SimGui::HudManager::eventSetNotifiedRefs( Vehicle *vehicle )
{
   if( m_watchedVehicle != 0 )
      {
      clearNotify( m_watchedVehicle );
      onDeleteNotify( m_watchedVehicle );
      }

   Vehicle *attached = vehicle;
   m_watchedVehicle = attached;
   if( attached != 0 )
      {
      m_targetState = attached->subsystemDrainSatisfied;
      deleteNotify( m_watchedVehicle );
      }
}

// The HUD cursor: off releases the mouse and gives the watched vehicle focus back, on takes it
// away and opens the element preferences popup; either way every element is told whether it is up.
//@WRITTEN 0x0050b988 SimGui::HudManager::setClientCursorVisible
void HudManager::setClientCursorVisible( Int32 visible )
{
   if( visible == m_cursorVisible )
      return;
   m_cursorVisible = visible;

   HudMtrSelectPopUp *popup = dynamic_cast<HudMtrSelectPopUp *>(
      findControlWithTag( ElementTable[ SS_HUD_SELECT_POPUP_ELEMENT_ID ].tag ) );
   if( !visible )
   {
      if( popup && popup->isHudShown() )
         hideHudElement( SS_HUD_SELECT_POPUP_ELEMENT_ID );
      root->mouseUnlock();
      Console->evaluate( "clientCursorOff();", false );
      if( m_watchedVehicle )
         SimGainFocusEvent::post( m_watchedVehicle );
   }
   else
   {
      Console->evaluate( "clientCursorOn();", false );
      if( m_watchedVehicle )
         SimLoseFocusEvent::post( m_watchedVehicle );
      if( popup )
         popup->openHudElementPrefs( m_hudElementIds );
   }

   for( Int32 i = 0; i < m_hudElementIds.size(); i++ )
   {
      HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
         findControlWithTag( ElementTable[ m_hudElementIds[ i ] ].tag ) );
      if( meter )
         meter->setInteractive( visible == 1 );
   }
}

// Replaces any element of the same group, builds this one if it is not already a child, then
// shows or hides it by its group's setting and keeps the popup on top.
//@WRITTEN 0x0050bba4 SimGui::HudManager::addHudElement
void HudManager::addHudElement( Int32 id )
{
   const Int32 group = ElementTable[ id ].group;
   for( Int32 i = 0; i < m_hudElementIds.size(); i++ )
   {
      if( group == ElementTable[ m_hudElementIds[ i ] ].group )
         removeHudElement( m_hudElementIds[ i ] );
   }

   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>( findControlWithTag( ElementTable[ id ].tag ) );
   if( !meter )
   {
      SimObject *createdObject = static_cast<SimObject *>(
         Persistent::AbstractTaggedClass::create( ElementTable[ id ].className ) );
      meter = dynamic_cast<HudMtrCtrl *>( createdObject );

      if( meter->m_isDeletable )
         meter->setWatchedVehicle( m_watchedVehicle );

      meter->setTag( ElementTable[ id ].tag );
      meter->m_layoutElementId = id;
      manager->addObject( createdObject );
      addObject( createdObject );
      m_hudElementIds.push_back( (Hud::MeterType) id );
   }

   SimObject *prefs = manager->findObject( HmPrefsObjectId );
   if( !prefs
       || static_cast<Hud::HudLayout *>( prefs )->elements[ ElementTable[ id ].group ].enabled )
      showHudElement( id );
   else
      hideHudElement( id );

   Control *control = findControlWithTag( ElementTable[ SS_HUD_SELECT_POPUP_ELEMENT_ID ].tag );
   if( control )
   {
      objectList.removeStable( control );
      objectList.pushBack( control );
   }
}

// The first entry equal to `id` decides: its control, if it is an element, is erased from the
// element list, removed, deleted and the tab list rebuilt; either way the walk ends there.
//@WRITTEN 0x0050bd40 SimGui::HudManager::removeHudElement
void HudManager::removeHudElement( Int32 id )
{
   for( Int32 i = 0; i < m_hudElementIds.size(); i++ )
   {
      if( id == m_hudElementIds[ i ] )
      {
         HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
            findControlWithTag( ElementTable[ id ].tag ) );
         if( meter )
         {
            m_hudElementIds.erase( i );
            removeObject( meter );
            manager->deleteObject( meter );
            if( root )
               root->rebuildTabList();
         }
         return;
      }
   }
}

// From the last entry down, removes the elements flagged deletable; then drops the cursor if it
// was up.
//@WRITTEN 0x0050be10 SimGui::HudManager::removeDeletableHudElements
void HudManager::removeDeletableHudElements()
{
   for( Int32 i = m_hudElementIds.size() - 1; i >= 0; i-- )
   {
      HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
         findControlWithTag( ElementTable[ m_hudElementIds[ i ] ].tag ) );
      if( meter && meter->m_isDeletable )
         removeHudElement( m_hudElementIds[ i ] );
   }
   if( m_cursorVisible == 1 )
      setClientCursorVisible( 0 );
}

//@WRITTEN 0x0050be9c SimGui::HudManager::showHudElement
void HudManager::showHudElement( Int32 id )
{
   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
      findControlWithTag( ElementTable[ id ].tag ) );
   if( meter )
      meter->showHud();
}

//@WRITTEN 0x0050beec SimGui::HudManager::hideHudElement
void HudManager::hideHudElement( Int32 id )
{
   HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
      findControlWithTag( ElementTable[ id ].tag ) );
   if( meter )
      meter->hideHud();
}

// Looks the element up in the element table by code and, if it is a shown HudMtrCtrl, refreshes it.
//@WRITTEN 0x0050bf3c SimGui::Control::refreshHudElementIfShown
void SimGui::Control::refreshHudElementIfShown( Int32 code )
{
   SimGui::HudMtrCtrl *m = dynamic_cast<SimGui::HudMtrCtrl *>(
      findControlWithTag( SimGui::HudManager::ElementTable[ code ].tag ) );
   if( m && m->isHudShown() )
      m->refreshHud();
}

// Refreshes every shown HudMtrCtrl whose table record is in group `id`.  The loop does not stop
// at the first match.
//@WRITTEN 0x0050bf9c refreshHudElementsInGroup
void refreshHudElementsInGroup( SimGui::HudManager *hud, Int32 group )
{
   // is HudMtrCtrl); the rows are SimGui::HudManager::ElementTable, 0x1c bytes each, matched by group.
   Int32 i;
   const SimGui::HudManager::ElementRow *row;
   for( i = 0, row = SimGui::HudManager::ElementTable; i < 18; i++, row++ )
   {
      if( group != row->group )
         continue;

      SimGui::HudMtrCtrl *c = dynamic_cast<SimGui::HudMtrCtrl *>(
         ( (SimGui::Control *) hud )->findControlWithTag( row->tag ) );
      if( c == 0 )
         continue;
      if( c->isHudShown() )
         c->refreshHud();
   }
}

// With the cursor up, a right click opens the preferences popup when it is not already open;
// then TSControl's handler.
//@WRITTEN 0x0050c010 SimGui::HudManager::onRightMouseDown
void HudManager::onRightMouseDown( const Event &event )
{
   if( m_cursorVisible == 1 )
   {
      HudMtrSelectPopUp *popup = dynamic_cast<HudMtrSelectPopUp *>(
         findControlWithTag( ElementTable[ SS_HUD_SELECT_POPUP_ELEMENT_ID ].tag ) );
      if( popup && !popup->isHudShown() )
         popup->openHudElementPrefs( m_hudElementIds );
   }
   Parent::onRightMouseDown( event );
}

//---------------------------------------------------------------------------------------------
// Handles the HUD's events.
//@WRITTEN 0x0050c088 SimGui::HudManager::processEvent
bool HudManager::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimActionEventType:
         return processCursorVisibilityEvent( event );
      default:
         return Parent::processEvent( event );
   }
}

// Refused while a dialog is up; the cursor action toggles the HUD cursor.
//@WRITTEN 0x0050c0a0 SimGui::HudManager::processCursorVisibilityEvent
bool HudManager::processCursorVisibilityEvent( const SimEvent *event )
{
   if( root->getNumDialogs() )
      return false;
   switch( ( (const SimActionEvent *) event )->action )
   {
      case HmCursorAction:
         setClientCursorVisible( m_cursorVisible == 0 ? 1 : 0 );
         break;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The canvas's update regions are reset before every frame.  TSControl's onPreRender is not
// called.
//@WRITTEN 0x0050c0e8 SimGui::HudManager::onPreRender
void HudManager::onPreRender()
{
   root->resetUpdateRegions();
}

// On an edge of the watched vehicle's target flag (held two seconds before it may fall back):
// latches it, stamps the clock and caches the target when it rises, tells the elements, and plays
// the lock-on sound unless $muteComputer is set, in which case $mutComputer (sic) is set instead.
// Then TSControl's onRender.
//@WRITTEN 0x0050c0f4 SimGui::HudManager::onRender
void HudManager::onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect )
{
   if( m_watchedVehicle && m_watchedVehicle->subsystemDrainSatisfied != m_targetState )
   {
      if( !m_targetState
          || !( m_targetStateTime + 2.0f > manager->getCurrentTime() ) )
      {
         m_targetState = m_watchedVehicle->subsystemDrainSatisfied;
         if( m_targetState )
         {
            m_targetStateTime = manager->getCurrentTime();
            m_watchedVehicle->cacheCurrentTargetAsPrevious();
         }
         for( Int32 i = 0; i < m_hudElementIds.size(); i++ )
         {
            HudMtrCtrl *meter = dynamic_cast<HudMtrCtrl *>(
               findControlWithTag( ElementTable[ m_hudElementIds[ i ] ].tag ) );
            if( meter && meter->m_isDeletable )
               meter->setHighlightStateAndAnimate( m_targetState );
         }
         if( !Console->getBoolVariable( "$muteComputer", false ) )
            Sfx::Manager::Play( manager, m_targetState ? HmSfxLockOn : HmSfxLockOn + 1 );
         else
            Console->setBoolVariable( "$mutComputer", true );
      }
   }
   Parent::onRender( sfc, offset, updateRect );
}

//---------------------------------------------------------------------------------------------
// The HUD always fills the canvas's client area; with the viewport flag set it is letterboxed to
// 0.6 of the width and centred, and the two bars fill above and below it.  The arguments are
// not read: Control::resize is given the HUD's own new position and extent.

//@WRITTEN 0x0050c264 SimGui::HudManager::resize
void HudManager::resize( const Point2I &, const Point2I & )
{
   Canvas *canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   Control *content = canvas->getContentControl();
   if( !content )
      return;

   Control *top    = content->findControlWithTag( HmLetterboxTop );
   Control *bottom = content->findControlWithTag( HmLetterboxBottom );

   if( gViewportFlag0 )
   {
      extent.x   = canvas->getClientSize().x;
      extent.y   = (Int32) ( extent.x * 0.6f );
      position.x = 0;
      if( canvas->getClientSize().y <= extent.y )
      {
         extent.y   = canvas->getClientSize().y;
         position.y = 0;
      }
      else
         position.y = ( canvas->getClientSize().y - extent.y ) >> 1;

      if( top && bottom )
      {
         top->setVisible( true );
         bottom->setVisible( true );
         top->position.set( 0, 0 );
         top->extent.set( extent.x, position.y - 1 );
         top->mbOpaque  = 1;
         top->fillColor = 0;
         bottom->position.set( 0, position.y + extent.y + 1 );
         bottom->extent.set( extent.x,
                              canvas->getClientSize().y - bottom->position.y );
         bottom->mbOpaque  = 1;
         bottom->fillColor = 0;
      }
   }
   else
   {
      Point2I client = canvas->getClientSize();
      extent = client;
      position.set( 0, 0 );
      if( top && bottom )
      {
         top->setVisible( false );
         bottom->setVisible( false );
      }
   }
   Control::resize( position, extent );
}

//---------------------------------------------------------------------------------------------
// Writes the label string, then reloads the array slot before measuring the new text.
//@WRITTEN 0x0050c488 SimGui::HudManager::setCameraLabelText
void HudManager::setCameraLabelText( Int32 index, const char *text )
{
   HudSimpleText *label = m_cameraLabels[ index ];
   if( label )
   {
      label->setHudLabelString( text );
      label = m_cameraLabels[ index ];
      label->updateTextExtent();
   }
}

//@WRITTEN 0x0050c4b0 SimGui::HudManager::setCameraLabelPositionFraction
void HudManager::setCameraLabelPositionFraction( Int32 index, Point2F fraction )
{
   if( m_cameraLabels[ index ] )
      m_cameraLabels[ index ]->setPositionFraction( fraction );
}

//@WRITTEN 0x0050c4e0 SimGui::HudManager::setCameraLabelVisible
void HudManager::setCameraLabelVisible( Int32 index, bool visible )
{
   if( m_cameraLabels[ index ] )
      m_cameraLabels[ index ]->setVisible( visible );
}

}  // namespace SimGui
