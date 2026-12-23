#ifndef _SS_HUD_MTR_CHAT_RECIEVE_H_
#define _SS_HUD_MTR_CHAT_RECIEVE_H_

#include <ssHudControls.h>

class ChatEvent;

#define SS_HUD_MTR_CHAT_RECENT_MESSAGE_LIMIT 25
#define SS_HUD_MTR_CHAT_FORMAT_BUFFER_CAPACITY 1024
#define SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT 3
#define SS_HUD_MTR_CHAT_SCROLL_SECONDS_PER_PIXEL 0.017f
#define SS_HUD_MTR_CHAT_LOW_RES_WIDTH 310
#define SS_HUD_MTR_CHAT_LOW_RES_SMALL_HEIGHT 31
#define SS_HUD_MTR_CHAT_LOW_RES_MEDIUM_HEIGHT 63
#define SS_HUD_MTR_CHAT_LOW_RES_LARGE_HEIGHT 87
#define SS_HUD_MTR_CHAT_HIGH_RES_WIDTH 400
#define SS_HUD_MTR_CHAT_HIGH_RES_SMALL_HEIGHT 39
#define SS_HUD_MTR_CHAT_HIGH_RES_MEDIUM_HEIGHT 83
#define SS_HUD_MTR_CHAT_HIGH_RES_LARGE_HEIGHT 116
#define SS_HUD_MTR_CHAT_DISPLAY_MODE_STANDARD 7
#define SS_HUD_MTR_CHAT_DISPLAY_MODE_DIM 8
#define SS_HUD_MTR_CHAT_FILL_BACKGROUND_FLAG 0x2
#define SS_HUD_MTR_CHAT_CORNER_LENGTH 5
#define SS_HUD_MTR_CHAT_PANEL_ALPHA 0.7f
#define SS_HUD_MTR_CHAT_PANEL_OUTLINE_COLOR 0xf6
#define SS_HUD_MTR_CHAT_PANEL_FILL_COLOR 0xf7
#define SS_HUD_MTR_CHAT_MESSAGE_LINE_OVERLAP 4
#define SS_HUD_MTR_CHAT_EMPTY_CONTENT_HEIGHT 10
#define SS_HUD_MTR_CHAT_CONTENT_BOTTOM_PADDING 2
#define SS_HUD_MTR_CHAT_VIEWPORT_BORDER_INSET 2
#define SS_HUD_MTR_CHAT_VIEWPORT_MARGIN 6
#define SS_HUD_MTR_CHAT_FONT_CONTROL_F0 "<F0>"
#define SS_HUD_MTR_CHAT_FONT_CONTROL_F1 "<F1>"
#define SS_HUD_MTR_CHAT_FONT_CONTROL_F3 "<F3>"
#define SS_HUD_MTR_CHAT_FONT_CONTROL_F4 "<F4>"
#define SS_HUD_MTR_CHAT_FONT_CONTROL_F5 "<F5>"

namespace SimGui
{

class HudMtrChatRecieve : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   class FontProfile
   {
   public:
      Int32   grayFontTag;
      Int32   dimFontTag;
      Int32   standardFontTag;
      Point2I formatExtents[ SS_HUD_MTR_CHAT_SIZE_PRESET_COUNT ];
      Int32   contentVerticalOffset;
      UInt32  unclassifiedWords[ 3 ];

      FontProfile() {}
   };

   FontProfile fontProfiles[ ResourceSetCount ];
   Int32 sizePresetIndex;
   Control *chatViewport;
   Control *messageList;
   Int32 pendingScrollDistance;

   DECLARE_PERSISTENT( HudMtrChatRecieve );

   HudMtrChatRecieve();
   bool onAdd();
   void onRemove();
   bool setViewModeAndRefresh( Int32 mode );
   bool processEvent( const SimEvent *event );
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void onPreRender();
   Control *findHitControl( const Point2I & ) { return this; }
   void loadLayoutSettings();
   void saveLayoutSettings();
   void setCanvasMeetsMinimumResolution( Int32 ok );
   void setHudDisplayMode( Int32 mode );
   Int32 getHudDisplayMode();
   void load( const ChatEvent *event, bool playNotification );

private:
   void layoutMessages();

};


}

#endif
