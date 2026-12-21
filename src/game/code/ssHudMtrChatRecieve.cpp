#include <hudMtrChatRecieve.h>

#include <ssChatFlood.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <chatScheduler.h>
#include <ssHudManager.h>
#include <ssPlayerRep.h>
#include <ssShellControls.h>
#include <FearPlayerPSC.h>
#include <ssTeamRelation.h>
#include <ssVehicleClass.h>
#include <grdFile.h>

// The original load expands this inline (the manager argument is spilled to a frame temp).
static inline PlayerManager *findPlayerManager( SimManager *simManager, SimObjectId id )
{
   SimObject *object = simManager->findObject( id );
   return dynamic_cast<PlayerManager *>( object );
}

extern BYTE gViewportFlag0;
extern BYTE gViewportFlag1;

static float gHudMtrChatLastScrollTime = 0.0f;

#define SS_HUD_MTR_CHAT_DIM_LAYOUT_FLAGS 1
#define SS_HUD_MTR_CHAT_INITIAL_MESSAGE_TOP -2


namespace SimGui
{

//@WRITTEN 0x00526a7c SimGui::HudMtrChatRecieve::HudMtrChatRecieve
HudMtrChatRecieve::HudMtrChatRecieve()
{
   m_isDeletable = false;
   sizePresetIndex = 0;
   m_options.clear();
   m_options.push_back( (OptionType) SS_HUD_MTR_CHAT_DISPLAY_MODE_DIM );
   m_options.push_back( (OptionType) SS_HUD_MTR_CHAT_DISPLAY_MODE_STANDARD );
   chatViewport = 0;
   messageList = 0;
   pendingScrollDistance = 0;

   fontProfiles[ 0 ].grayFontTag = IDFNT_HUD_LOW_RES_GRAY;
   fontProfiles[ 0 ].dimFontTag = IDFNT_HUD_LOW_RES_DIM;
   fontProfiles[ 0 ].standardFontTag = IDFNT_HUD_LOW_RES;
   fontProfiles[ 0 ].contentVerticalOffset = 0;
   fontProfiles[ 0 ].formatExtents[ 0 ].set( SS_HUD_MTR_CHAT_LOW_RES_WIDTH, SS_HUD_MTR_CHAT_LOW_RES_SMALL_HEIGHT );
   fontProfiles[ 0 ].formatExtents[ 1 ].set( SS_HUD_MTR_CHAT_LOW_RES_WIDTH, SS_HUD_MTR_CHAT_LOW_RES_MEDIUM_HEIGHT );
   fontProfiles[ 0 ].formatExtents[ 2 ].set( SS_HUD_MTR_CHAT_LOW_RES_WIDTH, SS_HUD_MTR_CHAT_LOW_RES_LARGE_HEIGHT );

   fontProfiles[ 1 ].grayFontTag = IDFNT_HUD_HIGH_RES_GRAY;
   fontProfiles[ 1 ].dimFontTag = IDFNT_HUD_HIGH_RES_DIM;
   fontProfiles[ 1 ].standardFontTag = IDFNT_HUD_HIGH_RES;
   fontProfiles[ 1 ].contentVerticalOffset = 0;
   fontProfiles[ 1 ].formatExtents[ 0 ].set( SS_HUD_MTR_CHAT_HIGH_RES_WIDTH, SS_HUD_MTR_CHAT_HIGH_RES_SMALL_HEIGHT );
   fontProfiles[ 1 ].formatExtents[ 1 ].set( SS_HUD_MTR_CHAT_HIGH_RES_WIDTH, SS_HUD_MTR_CHAT_HIGH_RES_MEDIUM_HEIGHT );
   fontProfiles[ 1 ].formatExtents[ 2 ].set( SS_HUD_MTR_CHAT_HIGH_RES_WIDTH, SS_HUD_MTR_CHAT_HIGH_RES_LARGE_HEIGHT );
}

//@WRITTEN 0x00526bf8 SimGui::HudMtrChatRecieve::onAdd
bool HudMtrChatRecieve::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   chatViewport = new Control;
   manager->addObject( chatViewport );
   addObject( chatViewport );

   messageList = new Control;
   manager->addObject( messageList );
   chatViewport->addObject( messageList );
   messageList->setStable( true );

   manager->assignId( this, ChatDisplayId );
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );

   SimManager *simManager = manager;
   VectorPtr<ChatEvent *> *events = &static_cast<ChatScheduler *>( simManager->findObject( ChatSchedulerId ) )->recentTextEvents;
   for( Int32 index = events->size() - 1; index >= 0; --index )
      load( (*events)[ index ], false );
   return true;
}

//@WRITTEN 0x00526d0c SimGui::HudMtrChatRecieve::onRemove
void HudMtrChatRecieve::onRemove()
{
   Parent::onRemove();
}

//@WRITTEN 0x00526d14 SimGui::HudMtrChatRecieve::saveLayoutSettings
void HudMtrChatRecieve::saveLayoutSettings()
{
   m_layoutSettings[ 1 ] = sizePresetIndex;
   Parent::saveLayoutSettings();
}

//@WRITTEN 0x00526d28 SimGui::HudMtrChatRecieve::loadLayoutSettings
void HudMtrChatRecieve::loadLayoutSettings()
{
   Parent::loadLayoutSettings();
   sizePresetIndex = m_layoutSettings[ 1 ];
   if( sizePresetIndex < 0 )
      sizePresetIndex = 0;
   if( sizePresetIndex >= 2 )
      sizePresetIndex = 2;
}

//@WRITTEN 0x00526d64 SimGui::HudMtrChatRecieve::setCanvasMeetsMinimumResolution
void HudMtrChatRecieve::setCanvasMeetsMinimumResolution( Int32 ok )
{
   HudBaseCtrl::setCanvasMeetsMinimumResolution( ok );
   extent = fontProfiles[ m_canvasMeetsMinimumResolution ].formatExtents[ sizePresetIndex ];
   pendingScrollDistance = 0;

   if( chatViewport )
   {
      Point2I *viewportPosition = &chatViewport->position;
      viewportPosition->x = SS_HUD_MTR_CHAT_VIEWPORT_MARGIN / 2;
      viewportPosition->y = SS_HUD_MTR_CHAT_VIEWPORT_MARGIN / 2;
      Point2I *viewportExtent = &chatViewport->extent;
      viewportExtent->set( extent.x - SS_HUD_MTR_CHAT_VIEWPORT_MARGIN,
                           extent.y - SS_HUD_MTR_CHAT_VIEWPORT_MARGIN );
   }

   if( messageList )
   {
      messageList->extent.x = chatViewport->extent.x;
      Control::iterator child = messageList->begin();
      while( child < messageList->end() )
      {
         GuiTextFormat *message = dynamic_cast<GuiTextFormat *>( *child );
         message->extent.x = messageList->extent.x;
         message->applyFontSet( !m_canvasMeetsMinimumResolution
            ? IDFNT_HUD_LOW_RES : IDFNT_HUD_HIGH_RES );
         message->formatControlString( 0, message->extent.x, true, true );
         ++child;
      }
   }
   layoutMessages();
}

//@WRITTEN 0x00526e94 SimGui::HudMtrChatRecieve::layoutMessages
void HudMtrChatRecieve::layoutMessages()
{
   if( !messageList )
      return;

   Int32 nextY = 0;
   Control::iterator child = messageList->begin();
   while( child < messageList->end() )
   {
      GuiTextFormat *message = dynamic_cast<GuiTextFormat *>( *child );
      message->position.set( 0, nextY );
      message->extent.y = message->getHeight();
      nextY += message->extent.y - SS_HUD_MTR_CHAT_MESSAGE_LINE_OVERLAP;
      ++child;
   }

   if( messageList->size() == 0 )
      messageList->extent.y = SS_HUD_MTR_CHAT_EMPTY_CONTENT_HEIGHT;
   else
      messageList->extent.y = nextY + SS_HUD_MTR_CHAT_CONTENT_BOTTOM_PADDING;

   Point2I *messagePosition = &messageList->position;
   messagePosition->x = 0;
   messagePosition->y = SS_HUD_MTR_CHAT_INITIAL_MESSAGE_TOP;
   if( chatViewport->extent.y < messageList->extent.y - SS_HUD_MTR_CHAT_VIEWPORT_BORDER_INSET )
      messageList->position.y = chatViewport->extent.y - messageList->extent.y + pendingScrollDistance;
   else
      pendingScrollDistance = 0;

   messageList->position.y += fontProfiles[ m_canvasMeetsMinimumResolution ].contentVerticalOffset;
}

//@WRITTEN 0x00526fc0 SimGui::HudMtrChatRecieve::setHudDisplayMode
void HudMtrChatRecieve::setHudDisplayMode( Int32 mode )
{
   switch( mode )
   {
      case SS_HUD_MTR_CHAT_DISPLAY_MODE_DIM:
         m_layoutSettings[ 0 ] = SS_HUD_MTR_CHAT_DIM_LAYOUT_FLAGS;
         saveLayoutSettings();
         break;
      case SS_HUD_MTR_CHAT_DISPLAY_MODE_STANDARD:
         m_layoutSettings[ 0 ] = SS_HUD_MTR_CHAT_FILL_BACKGROUND_FLAG;
         saveLayoutSettings();
         break;
      default:
         Parent::setHudDisplayMode( mode );
         break;
   }
}

//@WRITTEN 0x00526ff8 SimGui::HudMtrChatRecieve::getHudDisplayMode
Int32 HudMtrChatRecieve::getHudDisplayMode()
{
   return m_layoutSettings[ 0 ] == SS_HUD_MTR_CHAT_FILL_BACKGROUND_FLAG
      ? SS_HUD_MTR_CHAT_DISPLAY_MODE_STANDARD : SS_HUD_MTR_CHAT_DISPLAY_MODE_DIM;
}

//@WRITTEN 0x0052700c SimGui::HudMtrChatRecieve::onPreRender
void HudMtrChatRecieve::onPreRender()
{
   if( pendingScrollDistance != 0 && messageList && chatViewport )
   {
      float elapsedSeconds = manager->getCurrentTime() - gHudMtrChatLastScrollTime;
      Int32 scrollPixels = (Int32) ( 1.0L / SS_HUD_MTR_CHAT_SCROLL_SECONDS_PER_PIXEL * elapsedSeconds );
      if( scrollPixels != 0 )
         gHudMtrChatLastScrollTime = manager->getCurrentTime();

      while( pendingScrollDistance != 0 && scrollPixels != 0
          && messageList->extent.y > chatViewport->extent.y )
      {
         --messageList->position.y;
         --pendingScrollDistance;
         --scrollPixels;
      }
   }
   else
      gHudMtrChatLastScrollTime = manager->getCurrentTime();
}

//@WRITTEN 0x005270c8 SimGui::HudMtrChatRecieve::onRender
void HudMtrChatRecieve::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   if( gViewportFlag0 )
   {
      HudManager *hudManager = static_cast<HudManager *>( manager->findObject( HudManagerObjectId ) );
      if( ( !hudManager || !hudManager->m_watchedVehicle ) && !gViewportFlag1 )
         return;
   }

   Parent::onRender( surface, offset, updateRect );
   if( !m_isShown )
      return;

   RectI panel( offset.x + 1, offset.y + 1,
                offset.x + extent.x - SS_HUD_MTR_CHAT_VIEWPORT_BORDER_INSET,
                offset.y + extent.y - SS_HUD_MTR_CHAT_VIEWPORT_BORDER_INSET );

   surface->setHazeSource( GFX_HAZE_NONE );
   surface->setShadeSource( GFX_SHADE_NONE );
   surface->setFillMode( GFX_FILL_CONSTANT );
   surface->setAlphaSource( GFX_ALPHA_CONSTANT );
   surface->setConstantAlpha( SS_HUD_MTR_CHAT_PANEL_ALPHA );
   if( m_layoutSettings[ 0 ] & SS_HUD_MTR_CHAT_FILL_BACKGROUND_FLAG )
      surface->drawRect3d_f( &panel, 1.0f, SS_HUD_MTR_CHAT_PANEL_FILL_COLOR );
   surface->setAlphaSource( GFX_ALPHA_NONE );

   // The outline is four corner brackets drawn with three reused points.
   Point2I corner;
   corner = panel.upperL;
   Point2I opposite( corner.x, panel.lowerR.y );
   surface->drawLine2d( &corner, &opposite, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   Point2I bracketEnd( corner.x + SS_HUD_MTR_CHAT_CORNER_LENGTH, corner.y );
   surface->drawLine2d( &corner, &bracketEnd, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   bracketEnd.y = opposite.y;
   surface->drawLine2d( &opposite, &bracketEnd, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   opposite = panel.lowerR;
   corner.set( opposite.x, panel.upperL.y );
   surface->drawLine2d( &corner, &opposite, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   bracketEnd.set( corner.x - SS_HUD_MTR_CHAT_CORNER_LENGTH, corner.y );
   surface->drawLine2d( &bracketEnd, &corner, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   bracketEnd.y = opposite.y;
   surface->drawLine2d( &bracketEnd, &opposite, SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR );
   renderChildControls( surface, offset, updateRect );
}

//@WRITTEN 0x005272bc SimGui::HudMtrChatRecieve::load
void HudMtrChatRecieve::load( const ChatEvent *event, bool playNotification )
{
   GuiTextFormat *message;
   if( messageList->size() >= SS_HUD_MTR_CHAT_RECENT_MESSAGE_LIMIT )
   {
      message = dynamic_cast<GuiTextFormat *>( messageList->front() );
      messageList->removeObject( message );
   }
   else
   {
      message = new GuiTextFormat;
      manager->addObject( message );
      message->applyFontSet( !m_canvasMeetsMinimumResolution ? IDFNT_HUD_LOW_RES : IDFNT_HUD_HIGH_RES );
   }

   messageList->addObject( message );
   message->extent.x = messageList->extent.x;

   char formattedText[ SS_HUD_MTR_CHAT_FORMAT_BUFFER_CAPACITY ];
   PlayerPacketStreamClient *playerPsc = static_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
   Vehicle *vehicle = playerPsc->ssGetControlObject();
   if( event->recipient == event->senderId && event->recipient == manager->getId() )
      strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F4 );
   else if( event->recipient == event->senderId && event->recipient != manager->getId() )
      strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F5 );
   else if( event->recipient == SS_CHAT_TO_ALL_TEAMS )
      strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F3 );
   else if( event->recipient != event->senderId )
   {
      strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F0 );
      if( vehicle && teamsHostile( (UInt8) vehicle->team, event->senderTeamMask ) )
         strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F5 );
   }
   else
      strcpy( formattedText, SS_HUD_MTR_CHAT_FONT_CONTROL_F1 );

   if( event->senderId == ServerManagerId )
      strcpy( formattedText, event->text );
   else
   {
      PlayerManager *playerManager = findPlayerManager( manager, PlayerManagerId );
      PlayerRep *sender = playerManager->findEntryById( event->senderId );
      if( sender && event->senderId != event->recipient )
         sprintf( formattedText + 4, "%s: %s", sender->name, event->text );
      else
         sprintf( formattedText + 4, "%s", event->text );
   }

   message->formatControlString( formattedText, message->extent.x, false, true );
   pendingScrollDistance += message->getHeight() - SS_HUD_MTR_CHAT_MESSAGE_LINE_OVERLAP;
   layoutMessages();

   if( playNotification )
   {
      Sfx::Manager::Play( manager, IDSFX_NEW_MESSAGE );
   }
}

// picks the window size preset (0..2; anything else is refused) and re-applies it -- the same three calls as the
// toggle in processEvent below.  The setHudChatDisplayType console command is its caller.
//@WRITTEN 0x005275a0 SimGui::HudMtrChatRecieve::setViewModeAndRefresh
bool HudMtrChatRecieve::setViewModeAndRefresh( Int32 mode )
{
   if( mode < 0 || mode >= SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT )
      return false;
   sizePresetIndex = mode;
   setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
   setPositionFraction( m_positionFraction );
   saveLayoutSettings();
   return true;
}

//@WRITTEN 0x005275f4 SimGui::HudMtrChatRecieve::processEvent
bool HudMtrChatRecieve::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         Int32 message;
         message = static_cast<const SimMessageEvent *>( event )->message;
         if( message == IDACTION_TOGGLE_CHAT_DISPLAY )
         {
            if( !m_isShown )
            {
               sizePresetIndex = 0;
               setHudDisplayMode( 0 );
            }
            else
            {
               ++sizePresetIndex;
               if( sizePresetIndex >= SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT )
               {
                  sizePresetIndex = 0;
                  setHudDisplayMode( 1 );
               }
            }
            setCanvasMeetsMinimumResolution( m_canvasMeetsMinimumResolution );
            setPositionFraction( m_positionFraction );
            saveLayoutSettings();
         }
   }
   return ::SimSet::processEvent( event );
}

}
