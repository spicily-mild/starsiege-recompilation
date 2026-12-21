#ifndef _SS_GUI_CHAT_RECIEVE_H_
#define _SS_GUI_CHAT_RECIEVE_H_

#include <simGuiSimpleText.h>
#include <simGuiScrollCtrl.h>
#include <chatEvent.h>

#define SS_GUI_CHAT_RECIEVE_OBJECT_ID 0x27f
#define SS_GUI_CHAT_RECIEVE_MESSAGE_LIMIT 30
#define SS_GUI_CHAT_RECIEVE_CONTENT_WIDTH 0x203
#define SS_GUI_CHAT_RECIEVE_LINE_OVERLAP 4
#define SS_GUI_CHAT_RECIEVE_BOTTOM_PADDING 6
#define SS_GUI_CHAT_RECIEVE_EMPTY_HEIGHT 10
#define SS_GUI_CHAT_RECIEVE_FORMATTED_TEXT_CAPACITY 1024
#define SS_GUI_CHAT_RECIEVE_LOCAL_PREFIX "<F0>"
#define SS_GUI_CHAT_RECIEVE_SERVER_PREFIX "<F3>"
#define SS_GUI_CHAT_RECIEVE_REMOTE_PREFIX "<F4>"
#define SS_GUI_CHAT_RECIEVE_PREFIX_LENGTH ( sizeof( SS_GUI_CHAT_RECIEVE_LOCAL_PREFIX ) - 1 )

namespace SimGui
{

class GuiChatRecieve : public SimpleText
{
   typedef SimpleText Parent;

public:
   GuiScrollCtrl *scrollControl;
   Control *messageControl;
   bool keepBottomAligned;

   DECLARE_PERSISTENT( GuiChatRecieve );

   GuiChatRecieve();
   bool onAdd();
   void onRemove();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   void onPreRender();
   void onWake();
   void load( const ChatEvent *event, bool playNotification );
   void layoutMessages();
};


}

#endif
