//
// ssHudBaseCtrl.cpp -- SimGui::HudBaseCtrl. Layout:
// SimGui/inc/ssHudControls.h.
//
// The HUD base inspector implementations preserve its own fields as well as the inherited
// ActiveCtrl inspector data.
//
#include <ssHudControls.h>
#include <ssHudManager.h>

#define HUD_POSITION_FRACTION_MINIMUM 0.0f
#define HUD_POSITION_FRACTION_MAXIMUM 1.0f

namespace SimGui
{

//---------------------------------------------------------------------------------------------
// ActiveCtrl(), the two vtables, then the member stores in the original order.
//@WRITTEN 0x0050e430 SimGui::HudBaseCtrl::HudBaseCtrl
HudBaseCtrl::HudBaseCtrl()
{
   m_positionFraction.set( 0.5f, 0.5f );
   m_isInteractive = false;
   m_isDragging    = false;
   m_layoutElementId   = 0;
   m_canvasMeetsMinimumResolution = 1;
   active           = false;
   m_useHudManager = true;
}

// Stores a clamped content fraction, places the control, then persists it.
//@WRITTEN 0x0050e48c SimGui::HudBaseCtrl::setPositionFraction
void HudBaseCtrl::setPositionFraction( Point2F fraction )
{
   enum { FirstContentPosition = 0, PositionBeforeExtentEnd = 1 };

   m_positionFraction = fraction;
   if( m_positionFraction.x < HUD_POSITION_FRACTION_MINIMUM )
      m_positionFraction.x = HUD_POSITION_FRACTION_MINIMUM;
   if( m_positionFraction.x > HUD_POSITION_FRACTION_MAXIMUM )
      m_positionFraction.x = HUD_POSITION_FRACTION_MAXIMUM;
   if( m_positionFraction.y < HUD_POSITION_FRACTION_MINIMUM )
      m_positionFraction.y = HUD_POSITION_FRACTION_MINIMUM;
   if( m_positionFraction.y > HUD_POSITION_FRACTION_MAXIMUM )
      m_positionFraction.y = HUD_POSITION_FRACTION_MAXIMUM;

   Control *content = 0;
   if( m_useHudManager )
      content = dynamic_cast<Control *>( manager->findObject( HudManagerObjectId ) );
   else if( root )
      content = root->getContentControl();
   if( !content )
      return;

   Point2I &controlPosition = position;
   Point2I availableExtent = content->extent;
   availableExtent -= extent;
   Int32 xPosition = (Int32)( availableExtent.x * m_positionFraction.x );
   Int32 yPosition = (Int32)( availableExtent.y * m_positionFraction.y );
   controlPosition.x = xPosition;
   controlPosition.y = yPosition;
   if( position.x < FirstContentPosition )
      position.x = FirstContentPosition;
   if( position.y < FirstContentPosition )
      position.y = FirstContentPosition;
   if( availableExtent.x <= position.x )
      position.x = availableExtent.x - PositionBeforeExtentEnd;
   if( availableExtent.y <= position.y )
      position.y = availableExtent.y - PositionBeforeExtentEnd;

   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( !layout || m_layoutElementId == 0 )
      return;
   Int32 group = HudManager::ElementTable[ m_layoutElementId ].group;
   Point2F savedFraction = m_positionFraction;
   layout->elements[ group ].fraction = savedFraction;
}

// True when the point lies inside [0, extent].
//@WRITTEN 0x0050e660 SimGui::HudBaseCtrl::containsPoint
bool HudBaseCtrl::containsPoint( Point2I pt )
{
   if( pt.x < 0 || pt.x > extent.x || pt.y < 0 || pt.y > extent.y )
      return false;
   return true;
}

//@WRITTEN 0x0050e690 SimGui::HudBaseCtrl::onAdd
bool HudBaseCtrl::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   Hud::HudLayout *layout = static_cast<Hud::HudLayout *>( manager->findObject( HudLayoutObjectId ) );
   if( layout && m_layoutElementId != 0 )
      setPositionFraction( layout->getFraction( HudManager::ElementTable[ m_layoutElementId ].group ) );
   else
      setPositionFraction( m_positionFraction );

   setCanvasMeetsMinimumResolution( hudCanvasMeetsMinResolution( manager ) );

   if( layout && m_layoutElementId != 0 )
      setPositionFraction( layout->getFraction( HudManager::ElementTable[ m_layoutElementId ].group ) );
   else
      setPositionFraction( m_positionFraction );
   return true;
}

//---------------------------------------------------------------------------------------------
// slot 14.  Control::onRemove, then let go of the mouse if this
// control holds it.
//@WRITTEN 0x0050e79c SimGui::HudBaseCtrl::onRemove
void HudBaseCtrl::onRemove()
{
   Parent::onRemove();
   if( root && this == root->getMouseLockedControl() )
      root->mouseUnlock();
}

// Control::resize, then the resolution flag and the placement again from the stored fraction.
//@WRITTEN 0x0050e7c0 SimGui::HudBaseCtrl::resize
void HudBaseCtrl::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   Parent::resize( newPosition, newExtent );
   setCanvasMeetsMinimumResolution( hudCanvasMeetsMinResolution( manager ) );
   setPositionFraction( m_positionFraction );
}

// The HUD cursor tells every element whether it is up; with it clear, an element holding the
// mouse lock lets go.
//@WRITTEN 0x0050e800 SimGui::HudBaseCtrl::setInteractive
void HudBaseCtrl::setInteractive( bool on )
{
   m_isDragging = false;
   m_isInteractive = on;
   if( !m_isInteractive && root && this == root->getMouseLockedControl() )
      root->mouseUnlock();
}

//---------------------------------------------------------------------------------------------
// slot 56.  An interactive control hit by the click takes the mouse lock and starts
// a drag (the click point and the fraction at that moment are kept); anything else is ActiveCtrl's.
//@WRITTEN 0x0050e840 SimGui::HudBaseCtrl::onMouseDown
void HudBaseCtrl::onMouseDown( const Event &event )
{
   if( !m_isInteractive || !containsPoint( globalToLocalCoord( event.ptMouse ) ) )
   {
      m_isDragging = false;
      Parent::onMouseDown( event );
      return;
   }
   mouseLock();
   m_isDragging = true;
   m_dragStartPoint = event.ptMouse;
   m_dragStartPositionFraction = m_positionFraction;
}

//---------------------------------------------------------------------------------------------
// slot 57.  Not dragging: ActiveCtrl's.  Dragging: release the mouse lock and stop.
//@WRITTEN 0x0050e8c0 SimGui::HudBaseCtrl::onMouseUp
void HudBaseCtrl::onMouseUp( const Event &event )
{
   if( !m_isDragging )
   {
      Parent::onMouseUp( event );
      return;
   }
   mouseUnlock();
   m_isDragging = false;
}

// Not dragging: ActiveCtrl::onMouseUp.  Dragging: the mouse movement since the click, as a fraction
// of the room left in the content control, is added to the fraction at the click and applied.
//@WRITTEN 0x0050e8f4 SimGui::HudBaseCtrl::onMouseDragged
void HudBaseCtrl::onMouseDragged( const Event &event )
{
   if( !m_isDragging )
   {
      Parent::onMouseUp( event );
      return;
   }
   Point2I delta = event.ptMouse;
   delta -= m_dragStartPoint;
   Control *content = m_useHudManager
      ? dynamic_cast<Control *>( manager->findObject( HudManagerObjectId ) )
      : root->getContentControl();
   Point2I span = content->extent;
   span -= extent;
   Point2F rel( (float) delta.x / (float) span.x, (float) delta.y / (float) span.y );
   Point2F target( m_dragStartPositionFraction.x + rel.x, m_dragStartPositionFraction.y + rel.y );
   setPositionFraction( target );
}

//@WRITTEN 0x0050ea18 SimGui::HudBaseCtrl::setCanvasMeetsMinimumResolution
void HudBaseCtrl::setCanvasMeetsMinimumResolution( Int32 ok )
{
   m_canvasMeetsMinimumResolution = ok;
}

//---------------------------------------------------------------------------------------------
// slot 40.  A drag in progress shows cursor 0x224da; an interactive control with
// the cursor over it shows 0x224dc; otherwise none.
//@WRITTEN 0x0050ea20 SimGui::HudBaseCtrl::getMouseCursorTag
Int32 HudBaseCtrl::getMouseCursorTag()
{
   Point2I cursor = root->getCursorPos();
   if( m_isDragging )
      return IDCUR_GRAB;
   if( m_isInteractive && containsPoint( globalToLocalCoord( cursor ) ) )
      return IDCUR_OPEN_HAND;
   return 0;
}

//---------------------------------------------------------------------------------------------
// slot 1.  The element id and the interactive byte, then ActiveCtrl's.
//@WRITTEN 0x0050ea98 SimGui::HudBaseCtrl::write
Persistent::Base::Error HudBaseCtrl::write( StreamIO &sio, int version, int user )
{
   sio.write( m_layoutElementId );
   sio.write( m_isInteractive );
   return Parent::write( sio, version, user );
}

//---------------------------------------------------------------------------------------------
// slot 0.
//@WRITTEN 0x0050eaf4 SimGui::HudBaseCtrl::read
Persistent::Base::Error HudBaseCtrl::read( StreamIO &sio, int version, int user )
{
   sio.read( &m_layoutElementId );
   sio.read( &m_isInteractive );
   return Parent::read( sio, version, user );
}

//@WRITTEN 0x0050eb68 SimGui::HudBaseCtrl::inspectRead
void HudBaseCtrl::inspectRead( Inspect *inspector )
{
   Parent::inspectRead( inspector );
   inspector->read( IDITG_METER_TYPE, m_layoutElementId );
   inspector->read( IDITG_DRAGABLE, m_isInteractive );
   if( m_layoutElementId >= Hud::LayoutElementCount )
      m_layoutElementId = 0;
}

//@WRITTEN 0x0050ebd4 SimGui::HudBaseCtrl::inspectWrite
void HudBaseCtrl::inspectWrite( Inspect *inspector )
{
   Parent::inspectWrite( inspector );
   inspector->write( IDITG_METER_TYPE, m_layoutElementId );
   inspector->write( IDITG_DRAGABLE, m_isInteractive );
}

} // namespace SimGui
