#include <ssChatFlood.h> // the three post wrappers lead the module
#include <guiChatRecieve.h>

#include <chatScheduler.h>
#include <ssShellControls.h>
#include <ssPlayerRep.h>
#include <PlayerManager.h>
#include <FearDcl.h>
#include <simEvDcl.h>
#include <soundFX.h>
#include <stdio.h>
#include <string.h>
#include <ssTags.h>
#include <grdFile.h>


namespace SimGui
{

//@WRITTEN 0x004f7310 SimGui::GuiChatRecieve::GuiChatRecieve
GuiChatRecieve::GuiChatRecieve()
   : Parent(), scrollControl( 0 ), messageControl( 0 ), keepBottomAligned( true )
{
}

//@WRITTEN 0x004f7344 SimGui::GuiChatRecieve::onAdd
bool GuiChatRecieve::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   scrollControl = new GuiScrollCtrl;
   scrollControl->forceHScrollBar = ScrollCtrl::ScrollBarAlwaysOff;
   scrollControl->forceVScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
   scrollControl->pbaTag = IDPBA_SCROLL;
   getManager()->addObject( scrollControl );
   addObject( scrollControl );

   messageControl = new Control;
   getManager()->addObject( messageControl );
   scrollControl->addObject( messageControl );
   messageControl->setStable( true );

   getManager()->assignId( this, SS_GUI_CHAT_RECIEVE_OBJECT_ID );
   resize( position, extent );
   return true;
}

//@WRITTEN 0x004f7428 SimGui::GuiChatRecieve::onWake
void GuiChatRecieve::onWake()
{
   SimManager *manager = getManager();
   VectorPtr<ChatEvent *> &events = static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) )->recentTextEvents;
   for( Int32 index = events.size() - 1; index >= 0; --index )
      load( events[ index ], false );
}

//@WRITTEN 0x004f7468 SimGui::GuiChatRecieve::onRender
void GuiChatRecieve::onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect )
{
   renderChildControls( surface, offset, updateRect );
}

//@WRITTEN 0x004f748c SimGui::GuiChatRecieve::onRemove
void GuiChatRecieve::onRemove()
{
   Parent::onRemove();
}

//@WRITTEN 0x004f7494 SimGui::GuiChatRecieve::resize
void GuiChatRecieve::resize( const Point2I &newPosition, const Point2I &newExtent )
{
   position = newPosition;
   extent = newExtent;
   scrollControl->position.set( 0, 0 );
   scrollControl->extent = extent;
   messageControl->extent.x = SS_GUI_CHAT_RECIEVE_CONTENT_WIDTH;
   layoutMessages();
   setUpdate();
}

//@WRITTEN 0x004f7510 SimGui::GuiChatRecieve::onPreRender
void GuiChatRecieve::onPreRender()
{
   if( messageControl->size() != 0 )
   {
      SimObjectList::const_iterator lastChild = messageControl->getObjectList().end();
      --lastChild;
      TextFormat *lastMessage = static_cast<TextFormat *>( *lastChild );
      keepBottomAligned = lastMessage->position.y + messageControl->position.y < scrollControl->extent.y;
   }
}

//@WRITTEN 0x004f7560 SimGui::GuiChatRecieve::layoutMessages
void GuiChatRecieve::layoutMessages()
{
   Point2I oldPosition = messageControl->position;
   Point2I oldExtent = messageControl->extent;
   Int32 nextY = 0;
   TextFormat *lastMessage = 0;

   Control::iterator child = messageControl->begin();
   while( child < messageControl->end() )
   {
      lastMessage = static_cast<TextFormat *>( *child );
      lastMessage->position.set( 0, nextY );
      lastMessage->extent.y = lastMessage->getHeight();
      nextY += lastMessage->extent.y - SS_GUI_CHAT_RECIEVE_LINE_OVERLAP;
      ++child;
   }

   if( messageControl->size() == 0 )
      messageControl->extent.y = SS_GUI_CHAT_RECIEVE_EMPTY_HEIGHT;
   else
      messageControl->extent.y = nextY + SS_GUI_CHAT_RECIEVE_BOTTOM_PADDING;

   messageControl->position.set( 0, 0 );
   if( messageControl->extent.y > scrollControl->extent.y )
   {
      if( keepBottomAligned )
         messageControl->position.y = scrollControl->extent.y - messageControl->extent.y;
      else
      {
         messageControl->position.y = oldPosition.y - ( messageControl->extent.y - oldExtent.y ) + lastMessage->extent.y;
         if( 0 < messageControl->position.y )
            messageControl->position.y = 0;

         if( messageControl->position.y < scrollControl->extent.y - messageControl->extent.y )
            messageControl->position.y = scrollControl->extent.y - messageControl->extent.y;
      }
   }

   messageControl->resize( messageControl->position, messageControl->extent );
}

//@WRITTEN 0x004f76f8 SimGui::GuiChatRecieve::load
void GuiChatRecieve::load( const ChatEvent *event, bool playNotification )
{
   GuiTextFormat *message;
   if( messageControl->size() >= SS_GUI_CHAT_RECIEVE_MESSAGE_LIMIT )
   {
      message = dynamic_cast<GuiTextFormat *>( messageControl->front() );
      messageControl->removeObject( message );
   }
   else
   {
      message = new GuiTextFormat;
      getManager()->addObject( message );
      message->applyFontSet( IDFNT_LUCIDA_9_3 );
   }

   messageControl->addObject( message );
   message->extent.x = messageControl->extent.x;

   char formattedText[ SS_GUI_CHAT_RECIEVE_FORMATTED_TEXT_CAPACITY ];
   if( event->recipient == getManager()->getId() )
      strcpy( formattedText, SS_GUI_CHAT_RECIEVE_LOCAL_PREFIX );
   else if( event->senderId == ServerManagerId )
      strcpy( formattedText, SS_GUI_CHAT_RECIEVE_SERVER_PREFIX );
   else
      strcpy( formattedText, SS_GUI_CHAT_RECIEVE_REMOTE_PREFIX );

   if( event->senderId == ServerManagerId )
      strcpy( formattedText, event->text );
   else
   {
      SimManager *manager = getManager();
      PlayerManager *playerManager = dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
      PlayerRep *sender = playerManager->findEntryById( event->senderId );
      if( sender != 0 && event->senderId != event->recipient )
         sprintf( formattedText + SS_GUI_CHAT_RECIEVE_PREFIX_LENGTH, "%s: %s", sender->name, event->text );
      else
         sprintf( formattedText + SS_GUI_CHAT_RECIEVE_PREFIX_LENGTH, "%s", event->text );
   }

   message->formatControlString( formattedText, message->extent.x );
   layoutMessages();

   if( playNotification )
   {
      SimManager *manager = getManager();
      Sfx::Manager *sound = static_cast<Sfx::Manager *>( manager->findObject( SimSoundFXObjectId ) );
      if( sound != 0 )
         sound->play( IDSFX_NEW_MESSAGE );
   }
}

}
