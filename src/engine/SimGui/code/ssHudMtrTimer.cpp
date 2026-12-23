#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssHudControls.h>
#include <simGuiTextWrap.h>
#include <hudTimerEvent.h>
#include <simResource.h>
#include <g_surfac.h>
#include <simTerrain.h>

#define HUD_TIMER_BORDER_COLOR           0xf6
#define HUD_TIMER_BACKGROUND_COLOR       0xf7
#define HUD_TIMER_TEXT_SPACING           4       // between the two text children, and the width padding
#define HUD_TIMER_FRAME_PADDING          6       // the control is this much larger than the text container
#define HUD_TIMER_TEXT_INSET             3       // text container position, and the divider line below the label
#define HUD_TIMER_EMPTY_HEIGHT           10      // text container height with no children

namespace SimGui
{

//@WRITTEN 0x00527f90 SimGui::HudMtrTimer::HudMtrTimer
HudMtrTimer::HudMtrTimer()
{
   m_isDeletable = true;
   m_options.clear();
   m_options.push_back( (OptionType) 8 );
   m_options.push_back( (OptionType) 7 );
   m_textContainer = 0;
   m_resolutionSlots[ 0 ].tag = IDFNT_HUD_LOW_RES_DIM;
   m_resolutionSlots[ 0 ].f0C = 0;
   m_resolutionSlots[ 0 ].pos.set( 0xa0, 0 );
   m_resolutionSlots[ 1 ].tag = IDFNT_HUD_HIGH_RES_DIM;
   m_resolutionSlots[ 1 ].f0C = 0;
   m_resolutionSlots[ 1 ].pos.set( 0xd2, 0 );
   m_timerState = TimerStateIdle;
   m_timerValue = -1.0f;
   m_labelText = 0;
   m_contentWidth = 0;
   m_refreshText = false;
}

// The only HUD class with a written destructor: the two vtables are stored again, the buffer is
// released with operator delete[], and the members and bases are destroyed by the compiler.
//@WRITTEN 0x005280b0 SimGui::HudMtrTimer::~HudMtrTimer
HudMtrTimer::~HudMtrTimer()
{
   if( m_labelText )
      delete [] m_labelText;
}

//---------------------------------------------------------------------------------------------
// Add as the timer object of this element, format the label "%s<n>", build the
// text container with its two wrapped children, show the idle display, then settle the resolution
// and position and start hidden; a timer record that is still running is shown again.
//@WRITTEN 0x00528140 SimGui::HudMtrTimer::onAdd
bool HudMtrTimer::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   Int32 timerIndex = m_layoutElementId - Hud::MeterTimerA;
   SimObjectId timerId = timerIndex + FirstTimerObjectId;
   manager->assignId( this, timerId );
   sprintf( m_label, "%s%d", SimTagDictionary::getString( IDSTR_TIMER_TITLE ), timerIndex + 1 );

   m_textContainer = new Control;
   manager->addObject( m_textContainer );
   addObject( m_textContainer );
   Int32 y = 0;
   m_textContainer->setStable( true );

   y = createWrappedTextChild( y );
   y += HUD_TIMER_TEXT_SPACING;
   m_textContainer->extent.y = createWrappedTextChild( y );
   extent.y = m_textContainer->extent.y + HUD_TIMER_FRAME_PADDING;

   initTimerDisplay();
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
   hideHud();
   if( !gSSHudTimerRecords[ timerIndex ].idle )
      resumeRunningTimer();
   return true;
}

//---------------------------------------------------------------------------------------------
// Show the label (setTimerText), put "00:00" in child 1 and go idle.
//@WRITTEN 0x00528270 SimGui::HudMtrTimer::initTimerDisplay
void HudMtrTimer::initTimerDisplay()
{
   setTimerText( m_label );
   ( (TextWrap *) getChildControlAtIndex( 1 ) )->setText( "00:00" );
   m_timerState = TimerStateIdle;
   m_timerValue = -1.0f;
}

//---------------------------------------------------------------------------------------------
// slot 14.  HudMtrCtrl::onRemove and nothing else.
//@WRITTEN 0x005282ac SimGui::HudMtrTimer::onRemove
void HudMtrTimer::onRemove()
{
   Parent::onRemove();
}

// HudBaseCtrl's store of the resolution (this is setCanvasMeetsMinimumResolution), then the
// resolution's font, the text container moved to its inset and every text child given the font,
// the label text redone, and the layout.
//@WRITTEN 0x005282b4 SimGui::HudMtrTimer::setCanvasMeetsMinimumResolution
void HudMtrTimer::setCanvasMeetsMinimumResolution( Int32 ok )
{
   HudBaseCtrl::setCanvasMeetsMinimumResolution( ok );
   m_timerFont = SimResource::loadByTag( manager, m_resolutionSlots[ m_canvasMeetsMinimumResolution ].tag, true );

   if( m_textContainer )
   {
      m_textContainer->position.set( HUD_TIMER_TEXT_INSET, HUD_TIMER_TEXT_INSET );
      SimObjectList::iterator child = m_textContainer->begin();
      while( child < m_textContainer->end() )
      {
         TextWrap *wrap = (TextWrap *) *child; wrap->setFont( m_resolutionSlots[ m_canvasMeetsMinimumResolution ].tag );
         ++child;
      }
      if( m_labelText )
         setTimerText( m_labelText );
   }
   layoutTextChildren();
}

//---------------------------------------------------------------------------------------------
// Stack the text children in the container (the first at 0, the second below it plus 4),
// size each to its text, size the container to them (10 when empty), then put the container at the
// inset (plus the resolution's vertical offset) and size the control around it.
//@WRITTEN 0x0052836c SimGui::HudMtrTimer::layoutTextChildren
void HudMtrTimer::layoutTextChildren()
{
   if( !m_textContainer )
      return;

   Int32 y = 0;
   SimObjectList::iterator child = m_textContainer->begin();
   while( child < m_textContainer->end() )
   {
      TextWrap *wrap = dynamic_cast<TextWrap *>( *child );
      wrap->position.set( 0, y );
      wrap->extent.y = wrap->getMinYExtent();
      if( y == 0 )
         y += HUD_TIMER_TEXT_SPACING;
      y += wrap->extent.y;
      ++child;
   }

   if( m_textContainer->size() == 0 )
      m_textContainer->extent.y = HUD_TIMER_EMPTY_HEIGHT;
   else
      m_textContainer->extent.y = y;

   m_textContainer->position.set( HUD_TIMER_TEXT_INSET, HUD_TIMER_TEXT_INSET );
   m_textContainer->position.y += m_resolutionSlots[ m_canvasMeetsMinimumResolution ].f0C;
   extent.y = m_textContainer->extent.y + HUD_TIMER_FRAME_PADDING;
}

// Modes 7 and 8 store the layout word and save; any other mode is the base class's.
//@WRITTEN 0x005284e4 SimGui::HudMtrTimer::setHudDisplayMode
void HudMtrTimer::setHudDisplayMode( Int32 mode )
{
   switch( mode )
   {
      case OptionInnerBackground:
         m_layoutSettings[ 0 ] = 1;
         saveLayoutSettings();
         return;
      case OptionSolidBackground:
         m_layoutSettings[ 0 ] = 2;
         saveLayoutSettings();
         return;
   }
   Parent::setHudDisplayMode( mode );
}

//@WRITTEN 0x0052851c SimGui::HudMtrTimer::getHudDisplayMode
Int32 HudMtrTimer::getHudDisplayMode()
{
   return m_layoutSettings[ 0 ] == 2 ? OptionSolidBackground : OptionInnerBackground;
}

// Sets the text, direction and time of the HUD timer control with the given index; the timer
// controls are found through the manager by id and used without a type check.
//@WRITTEN 0x00528530 hudTimerSetState
bool hudTimerSetState( SimManager *manager, Int32 index, const char *text, float time, Int32 direction )
{
   if( !gSSHudTimerRecords[ index ].idle
       && manager->getCurrentTime() < gSSHudTimerRecords[ index ].endTime
       && time > 0.0f )
      return false;

   SSHudTimerRecord *rec = &gSSHudTimerRecords[ index ];
   if( time < 0.0f )
   {
      rec->idle = 1;
      SimGui::HudMtrTimer *timer = static_cast<SimGui::HudMtrTimer *>(
         manager->findObject( (SimObjectId) ( index + SimGui::HudMtrTimer::FirstTimerObjectId ) ) );
      if( timer )
         timer->initTimerDisplay();
      return true;
   }

   rec->idle = 0;
   rec->endTime = time + manager->getCurrentTime();
   strcpy( rec->text, text );
   rec->direction = direction > 0 ? 1 : 0;
   SimGui::HudMtrTimer *timer = static_cast<SimGui::HudMtrTimer *>(
      manager->findObject( (SimObjectId) ( index + SimGui::HudMtrTimer::FirstTimerObjectId ) ) );
   if( timer )
      timer->resumeRunningTimer();
   return true;
}

//---------------------------------------------------------------------------------------------
// Restart this control
// from its timer record (the manager objects 0x283.. map to records 0..2).  The remaining time is the
// record's end time less the manager clock; when it is already negative the record is marked idle and
// nothing else happens.  Otherwise the record's direction becomes the state; a count-down starts one unit
// and a hair above the remaining time, a count-up just under zero.  Then the label is set from the record's
// text, the control is shown and made visible.
//@WRITTEN 0x0052862c SimGui::HudMtrTimer::resumeRunningTimer
void HudMtrTimer::resumeRunningTimer()
{
   SSHudTimerRecord *record = &gSSHudTimerRecords[ getId() - FirstTimerObjectId ];
   m_timerLimit = record->endTime - getManager()->getCurrentTime();
   if( m_timerLimit < 0.0f ) {
      record->idle = true;
      return;
   }

   m_timerState = record->direction;
   if( record->direction == 0 )
      m_timerValue = m_timerLimit + 1.0f + 0.000001f;
   else
      m_timerValue = -0.000001f;
   m_refreshText = true;
   m_lastTime = getManager()->getCurrentTime();
   setTimerText( record->text );
   showHud();
   setVisible( true );
}

//---------------------------------------------------------------------------------------------
// Keep a heap copy of the label, size the two text children to the wider of it and
// "00:00" plus 4, show it in child 0 and free the previous copy.
//@WRITTEN 0x005286f4 SimGui::HudMtrTimer::setTimerText
void HudMtrTimer::setTimerText( const char *text )
{
   char *previousText = m_labelText;
   m_labelText = new char[ strlen( text ) + 1 ];
   strcpy( m_labelText, text );

   SimObjectList::iterator child = m_textContainer->begin();
   TextWrap *textChild = (TextWrap *) nextChild( child );
   m_contentWidth = m_timerFont->getStrWidth( m_labelText );
   m_contentWidth = max( m_contentWidth, m_timerFont->getStrWidth( "00:00" ) );
   m_contentWidth += HUD_TIMER_TEXT_SPACING;
   textChild->extent.x = m_contentWidth;
   textChild->setText( m_labelText );

   textChild = (TextWrap *) nextChild( child );
   textChild->extent.x = m_contentWidth;
   m_textContainer->extent.x = m_contentWidth; extent.x = m_textContainer->extent.x + HUD_TIMER_FRAME_PADDING;

   if( previousText )
      delete [] previousText;
}

// While the state is the constructor's, re-applies the HUD visibility (shown when interactive,
// else hidden), then refreshes the display.
//@WRITTEN 0x0052880c SimGui::HudMtrTimer::onPreRender
void HudMtrTimer::onPreRender()
{
   if( m_timerState == TimerStateIdle ) {
      if( m_isInteractive )
         showHud();
      else
         hideHud();
   }
   updateTimerDisplay();
}

//---------------------------------------------------------------------------------------------
// slot 30.  Draw the base, then while shown: the translucent background (layout bit 2) and a
// frame with a divider under the first text child, and the children.
//@WRITTEN 0x00528840 SimGui::HudMtrTimer::onRender
void HudMtrTimer::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   Parent::onRender( surface, offset, updateRect );
   if( m_isShown )
   {
      RectI bounds( offset.x + 1, offset.y + 1, offset.x + extent.x - 2, offset.y + extent.y - 2 );
      surface->setHazeSource( GFX_HAZE_NONE );
      surface->setShadeSource( GFX_SHADE_NONE );
      surface->setFillMode( GFX_FILL_CONSTANT );
      surface->setAlphaSource( GFX_ALPHA_CONSTANT );
      surface->setConstantAlpha( SS_HUD_OVERLAY_OPACITY );
      if( m_layoutSettings[ 0 ] & 2 )
         surface->drawRect2d_f( &bounds, HUD_TIMER_BACKGROUND_COLOR );
      surface->setAlphaSource( GFX_ALPHA_NONE );

      Point2I topLeft;
      topLeft = bounds.upperL;
      Point2I bottomLeft( topLeft.x, bounds.lowerR.y );
      Point2I bottomRight;
      bottomRight = bounds.lowerR;
      Point2I topRight( bounds.lowerR.x, topLeft.y );
      surface->drawLine2d( &topLeft, &bottomLeft, HUD_TIMER_BORDER_COLOR );
      surface->drawLine2d( &bottomLeft, &bottomRight, HUD_TIMER_BORDER_COLOR );
      surface->drawLine2d( &bottomRight, &topRight, HUD_TIMER_BORDER_COLOR );
      surface->drawLine2d( &topRight, &topLeft, HUD_TIMER_BORDER_COLOR );

      Control *text = (Control *) m_textContainer->front();
      topLeft.y += text->extent.y + HUD_TIMER_TEXT_INSET;
      topRight.y += text->extent.y + HUD_TIMER_TEXT_INSET;
      surface->drawLine2d( &topLeft, &topRight, HUD_TIMER_BORDER_COLOR );
      renderChildControls( surface, offset, updateRect );
   }
}

// Makes a centred TextWrap in the HUD font of the current resolution, sizes it to its (empty)
// text, places it at (0, y) in the text container and returns the y below it.
//@WRITTEN 0x005289e0 SimGui::HudMtrTimer::createWrappedTextChild
Int32 HudMtrTimer::createWrappedTextChild( Int32 y )
{
   TextWrap *wrap = new TextWrap;
   getManager()->addObject( wrap );
   wrap->setFont( m_resolutionSlots[ m_canvasMeetsMinimumResolution ].tag );
   wrap->setLineSpacing( 0 );
   wrap->alignment = TextWrap::CenterJustify;
   wrap->extent.y = wrap->getMinYExtent();
   wrap->position.set( 0, y );
   m_textContainer->addObject( wrap );
   y += wrap->extent.y;
   return y;
}

//---------------------------------------------------------------------------------------------
// The index'th child of the text container: begin() advanced index times.
//@WRITTEN 0x00528ad0 SimGui::HudMtrTimer::getChildControlAtIndex
Control *HudMtrTimer::getChildControlAtIndex( Int32 index )
{
   SimObjectList::iterator child = m_textContainer->begin();
   while( index-- )
      ++child;
   return (Control *) *child;
}

//---------------------------------------------------------------------------------------------
// The cursor's target, then the cursor moved on one place.
//@WRITTEN 0x00528aec SimGui::HudMtrTimer::nextChild
Control *HudMtrTimer::nextChild( SimObjectList::iterator &child )
{
   return (Control *) *child++;
}

//---------------------------------------------------------------------------------------------
// Advance the
// timer by the manager time elapsed since the last call, according to m_timerState, then rewrite the
// text of child 1 when the whole seconds changed (or m_refreshText asks).
//   CountUp   (1): value += dt, held at m_timerLimit, then Blinking.
//   CountDown (0): value -= dt; under 1.0 it is zeroed, then Blinking.
//   Blinking  (2): value += dt; a non-interactive timer shows/hides every half time unit for 3.0
//                  units, then initTimerDisplay() and hideHud().  Nothing is redrawn.
//   Idle      (3): nothing.
// The text: m_timerLimit under 60.0 shows seconds as ":%i" (":0%i" under 10); otherwise minutes and
// seconds as "%i:%i%i" ("0%i:%i%i" under 10 minutes).
//@WRITTEN 0x00528af4 SimGui::HudMtrTimer::updateTimerDisplay
void HudMtrTimer::updateTimerDisplay()
{
   float previousValue = m_timerValue;
   float elapsed = getManager()->getCurrentTime() - m_lastTime;
   m_lastTime = getManager()->getCurrentTime();

   switch( m_timerState )
   {
      case TimerStateBlinking:
         m_timerValue += elapsed;
         if( !m_isInteractive ) {
            if( m_timerValue > 3.0f ) {
               initTimerDisplay();
               hideHud();
            }
            else
               setVisible( (Int32) ( m_timerValue * 2.0f ) % 2 == 1 );
         }
         return;
      case TimerStateCountUp:
         m_timerValue += elapsed;
         if( m_timerValue > m_timerLimit ) {
            m_timerValue = m_timerLimit;
            m_timerState = TimerStateBlinking;
         }
         break;
      case TimerStateCountDown:
         m_timerValue -= elapsed;
         if( m_timerValue < 1.0f ) {
            m_timerValue = 0;
            m_timerState = TimerStateBlinking;
         }
         break;
      case TimerStateIdle:
         return;
   }

   Int32 seconds = (Int32) m_timerValue;
   m_timerValue = m_timerState == TimerStateBlinking ? 0.0f : m_timerValue;

   if( seconds == (Int32) previousValue && !m_refreshText )
      return;

   m_refreshText = false;
   TextWrap *digits = (TextWrap *) getChildControlAtIndex( 1 );
   char text[ 64 ];
   if( m_timerLimit < 60.0f ) {
      if( (float) seconds < 10.0f )
         sprintf( text, ":0%i", seconds );
      else
         sprintf( text, ":%i", seconds );
   }
   else if( seconds < 600 )
      sprintf( text, "0%i:%i%i", seconds / 60, seconds % 60 / 10, seconds % 10 );
   else
      sprintf( text, "%i:%i%i", seconds / 60, seconds % 60 / 10, seconds % 10 );
   digits->setText( text );
}

}  // namespace SimGui



SSHudTimerRecord gSSHudTimerRecords[ 3 ];

IMPLEMENT_PERSISTENT_TAG( HudTimerEvent, HudTimerEventType );

//@WRITTEN 0x00528d94 HudTimerEvent::pack
void HudTimerEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->writeInt( timerMask, 3 );
   bstream->writeString( text );
   if( bstream->writeFlag( time > 0.0f ) )
      bstream->writeInt( (Int32)( time * 4.0f ), 14 );
   bstream->writeFlag( direction == 1 );
}

//@WRITTEN 0x00528e18 HudTimerEvent::unpack
void HudTimerEvent::unpack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   timerMask = bstream->readInt( 3 );
   bstream->readString( text );
   if( bstream->readFlag() )
      time = bstream->readInt( 14 ) * 0.25f;
   else
      time = -1.0f;
   direction = bstream->readFlag() ? 1 : 0;
   address.set( SS_HUD_TIMER_EVENT_ADDRESSEE );
}
