#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them

#include <simGame.h>
#include <ssChatFlood.h>
#include <chatScheduler.h>
#include <FearPlayerPSC.h>
#include <ircClient.h>
#include <ssPlayerRep.h>
#include <ssTeamRelation.h>
#include <guiChatRecieve.h>
#include <hudMtrChatRecieve.h>

#define SS_CHAT_IRC_DELIMITERS " /"
#if STARSIEGE_VERSION >= 1004
#define SS_CHAT_VOICE_SIZE_LIMIT ( 30 * 44100 )   // 1.004 routeMessage's `cmp eax, 0x142ff8`
#endif

// and read by pack. The only code references are those codecs and startup initialization, so
// retain the typed runtime cells rather than baking their current values into each call.

IMPLEMENT_PERSISTENT_TAG( ChatEvent, ChatEventType );
IMPLEMENT_PERSISTENT_TAG( ChannelEvent, ChannelEventType );
// The live startup initializer stores 0x286 in this TaggedClass and links it.
IMPLEMENT_PERSISTENT_TAG( ChatDispatcher, SS_CHAT_DISPATCHER_CLASS_TAG );
IMPLEMENT_PERSISTENT_TAG( ChatScheduler, ChatSchedulerId );
float ssChatOriginWorldUnitsPerWireUnit = SS_CHAT_ORIGIN_WORLD_SCALE_INITIAL;

float ssChatOriginWireUnitsPerWorldUnit = 1.0f / ssChatOriginWorldUnitsPerWireUnit;

const char *maskToTagString( UInt8 mask, SimManager *manager );

// The original team bit: zero outside the four teams.
#define SS_CHAT_TEAM_BIT( i ) ( ( (i) >= 0 && (i) < SS_NUM_HOSTILITY_TEAMS ) ? (UInt8) ( 1 << (i) ) : (UInt8) 0 )
static void formatChatEventLogLine( ChatDispatcher *dispatcher, const ChatEvent *event );

//@WRITTEN 0x00559f30 ChatEvent::ChatEvent
ChatEvent::ChatEvent()
{
   type = ChatEventType;
   senderId = 0;
   recipient = 0;
   senderTeamMask = 0;
   messageName[0] = 0;
   messageReference = 0;
   text[0] = 0;
   hasOrigin = false;
   origin.set( 0.0f, 0.0f, 0.0f );
}

//@WRITTEN 0x00559f9c ChatEvent::pack
void ChatEvent::pack( SimManager *manager, Net::PacketStream *packet, BitStream *bits )
{
   SimEvent::pack( manager, packet, bits );
   bits->writeInt( recipient, SS_CHAT_RECIPIENT_BITS );
   bits->writeInt( (UInt32) senderId - ServerManagerId, SS_CHAT_SENDER_BITS );
   bits->writeInt( senderTeamMask, SS_CHAT_TEAM_BITS );
   bits->writeInt( channelId, SS_CHAT_CHANNEL_BITS );

   if( bits->writeFlag( messageName[0] != 0 ) )
   {
      const Int32 length = (Int32) strlen( messageName );
      bits->writeInt( length, SS_CHAT_RECIPIENT_NAME_LENGTH_BITS );
      bits->write( length, messageName );
   }

   if( bits->writeFlag( text[0] != 0 ) )
   {
      const Int32 length = (Int32) strlen( text );
      bits->writeInt( length, SS_CHAT_TEXT_LENGTH_BITS );
      bits->write( length, text );
   }

   if( bits->writeFlag( hasOrigin ) )
   {
      bits->writeInt( originId, SS_CHAT_ORIGIN_ID_BITS );
      bits->writeSignedFloat( origin.x * ssChatOriginWireUnitsPerWorldUnit,
                              SS_CHAT_ORIGIN_COMPONENT_BITS );
      bits->writeSignedFloat( origin.y * ssChatOriginWireUnitsPerWorldUnit,
                              SS_CHAT_ORIGIN_COMPONENT_BITS );
      bits->writeSignedFloat( origin.z * ssChatOriginWireUnitsPerWorldUnit,
                              SS_CHAT_ORIGIN_COMPONENT_BITS );
   }
}

//@WRITTEN 0x0055a100 ChatEvent::packDemoRecord
void ChatEvent::packDemoRecord( StreamIO *stream ) const
{
   stream->write( recipient );
   stream->write( senderId );
   stream->write( senderTeamMask );
   stream->write( channelId );
   stream->write( (UInt32) strlen( messageName ) );
   if( strlen( messageName ) > 0 )
      stream->write( strlen( messageName ), messageName );
   stream->write( (UInt32) strlen( text ) );
   if( strlen( text ) > 0 )
      stream->write( strlen( text ), text );
   stream->write( (UInt8) hasOrigin );
   if( hasOrigin )
   {
      stream->write( originId );
      stream->write( sizeof( origin ), &origin );
   }
}

//@WRITTEN 0x0055a234 ChatEvent::unpackDemoRecord
void ChatEvent::unpackDemoRecord( StreamIO *stream )
{
   Int32 length;
   stream->read( &recipient );
   stream->read( &senderId );
   stream->read( &senderTeamMask );
   stream->read( &channelId );
   stream->read( &length );
   if( length > 0 )
      stream->read( length, messageName );
   messageName[ length ] = 0;
   stream->read( &length );
   if( length > 0 )
      stream->read( length, text );
   text[ length ] = 0;
   stream->read( &hasOrigin );
   if( hasOrigin )
   {
      stream->read( &originId );
      stream->read( sizeof( origin ), &origin );
   }
}

//@WRITTEN 0x0055a344 ChatEvent::unpack
void ChatEvent::unpack( SimManager *manager, Net::PacketStream *packet, BitStream *bits )
{
   SimEvent::unpack( manager, packet, bits );
   recipient = bits->readInt( SS_CHAT_RECIPIENT_BITS );
   senderId = bits->readInt( SS_CHAT_SENDER_BITS ) + ServerManagerId;
   senderTeamMask = (UInt8) bits->readInt( SS_CHAT_TEAM_BITS );
   channelId = bits->readInt( SS_CHAT_CHANNEL_BITS );

   if( bits->readFlag() )
   {
      const Int32 length = bits->readInt( SS_CHAT_RECIPIENT_NAME_LENGTH_BITS );
      bits->read( length, messageName );
      messageName[ length ] = 0;
   }

   if( bits->readFlag() )
   {
      const Int32 length = bits->readInt( SS_CHAT_TEXT_LENGTH_BITS );
      bits->read( length, text );
      text[ length ] = 0;
   }

   if( bits->readFlag() )
   {
      hasOrigin = true;
      originId = bits->readInt( SS_CHAT_ORIGIN_ID_BITS );
      origin.x = bits->readSignedFloat( SS_CHAT_ORIGIN_COMPONENT_BITS )
               * ssChatOriginWorldUnitsPerWireUnit;
      origin.y = bits->readSignedFloat( SS_CHAT_ORIGIN_COMPONENT_BITS )
               * ssChatOriginWorldUnitsPerWireUnit;
      origin.z = bits->readSignedFloat( SS_CHAT_ORIGIN_COMPONENT_BITS )
               * ssChatOriginWorldUnitsPerWireUnit;
   }

   // stable build: on the server the sender is the stream the event came in on.  A client's manager id is its
   // stream's id on the server (ssBuildConnectPacket allocates the stream id and sends it; the client takes it as
   // its manager id through SimGroupObjectIdEvent), and a stock client sends manager->getId(), so for every stock
   // client this changes nothing; a sender that does not match is set to the stream (not dropped), which also covers
   // a stream id past the 10 wire bits.  $Server::chatTrueSender (default true); false = stock (the wire's sender).
   if( packet && manager && manager->isServer() && senderId != packet->getId() &&
       Console->getBoolVariable( "$Server::chatTrueSender", true ) )
      senderId = packet->getId();
#line 164
}

//@WRITTEN 0x0055a510 ChannelEvent::ChannelEvent
ChannelEvent::ChannelEvent()
{
   type = ChannelEventType;
   eventKey = 0;
   activeSoundHandleLimit = SS_CHANNEL_INITIAL_ACTIVE_SOUND_HANDLE_LIMIT;
   pendingChatEventLimit = SS_CHANNEL_INITIAL_PENDING_CHAT_EVENT_LIMIT;
}

//@WRITTEN 0x0055a554 ChannelEvent::pack
void ChannelEvent::pack( SimManager *manager, Net::PacketStream *packet, BitStream *bits )
{
   SimEvent::pack( manager, packet, bits );
   bits->writeInt( eventKey, SS_CHANNEL_EVENT_KEY_BITS );
   bits->writeInt( operation, SS_CHANNEL_VALUE_BITS );
   if( operation == SS_CHANNEL_EVENT_CONFIGURE )
   {
      bits->writeInt( activeSoundHandleLimit - 1, SS_CHANNEL_ACTIVE_SOUND_HANDLE_LIMIT_BITS );
      bits->writeInt( pendingChatEventLimit - 1, SS_CHANNEL_PENDING_CHAT_EVENT_LIMIT_BITS );
   }
}

//@WRITTEN 0x0055a5c0 ChannelEvent::unpack
void ChannelEvent::unpack( SimManager *manager, Net::PacketStream *packet, BitStream *bits )
{
   SimEvent::unpack( manager, packet, bits );
   eventKey = bits->readInt( SS_CHANNEL_EVENT_KEY_BITS );
   operation = bits->readInt( SS_CHANNEL_VALUE_BITS );
   if( operation == SS_CHANNEL_EVENT_CONFIGURE )
   {
      activeSoundHandleLimit = (UInt8) ( bits->readInt( SS_CHANNEL_ACTIVE_SOUND_HANDLE_LIMIT_BITS ) + 1 );
      pendingChatEventLimit = (UInt8) ( bits->readInt( SS_CHANNEL_PENDING_CHAT_EVENT_LIMIT_BITS ) + 1 );
   }
}

//@WRITTEN 0x0055a628 ChatDispatcher::ChatDispatcher
ChatDispatcher::ChatDispatcher()
{
   id = ChatDispatcherId;
}

//@WRITTEN 0x0055a654 ChatDispatcher::onChatEvent
bool ChatDispatcher::onChatEvent( const ChatEvent *event )
{
   if( (UInt32) event->recipient < SS_CHAT_RECIPIENT_MASK_LIMIT )
   {
      SimManager *manager = getManager();
      PlayerManager *players = dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
      for( Vector<PlayerRep *>::iterator player = players->playerReps.begin();
           player != players->playerReps.end(); ++player )
      {
         if( ( event->recipient == 0 || ( event->recipient & (*player)->team ) != 0 )
             && event->senderId != (*player)->id )
         {
            ChatEvent *copy = new ChatEvent( *event );
            copy->flags.set( SimEvent::Guaranteed );
            copy->flags.set( SimEvent::Ordered );
            copy->address.set( ChatSchedulerId, (*player)->id );
            getManager()->postCurrentEvent( copy );
         }
      }
   }
   else
   {
      ChatEvent *copy = new ChatEvent( *event );
      copy->flags.set( SimEvent::Guaranteed );
      copy->flags.set( SimEvent::Ordered );
      copy->address.set( ChatSchedulerId, event->recipient );
      getManager()->postCurrentEvent( copy );
   }

   formatChatEventLogLine( this, event );
   return true;
}

//@WRITTEN 0x0055a998 ChatDispatcher::onChannelEvent
bool ChatDispatcher::onChannelEvent( const ChannelEvent *event )
{
   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      PlayerManager *players = PlayerManager::get( manager );
      for( Vector<PlayerRep *>::iterator player = players->playerReps.begin();
           player != players->playerReps.end(); ++player )
      {
         ChannelEvent *copy = new ChannelEvent( *event );
         copy->flags.set( SimEvent::Guaranteed );
         copy->flags.set( SimEvent::Ordered );
         copy->address.set( ChatSchedulerId, (*player)->id );
         getManager()->postCurrentEvent( copy );
      }
   }
   return true;
}

//@WRITTEN 0x0055ab08 formatChatEventLogLine
static void formatChatEventLogLine( ChatDispatcher *dispatcher, const ChatEvent *event )
{
   if( event->senderId == ServerManagerId )
      return;

   PlayerRep *sender = PlayerManager::get( dispatcher->getManager() )->findEntryById( event->senderId );
   const char *senderName;
   if( sender )
      senderName = sender->name;
   else
      senderName = SimTagDictionary::getString( IDSTR_CHAT_UNKNOWN );
   const char *recipientName;
   char teamNames[ SS_CHAT_TEAM_NAME_BUFFER_CAPACITY ];

   if( (UInt32) event->recipient < SS_CHAT_RECIPIENT_MASK_LIMIT )
   {
      if( event->recipient == SS_CHAT_TO_ALL_TEAMS || event->recipient == 0 )
         recipientName = SimTagDictionary::getString( IDSTR_CHAT_EVERYONE );
      else
      {
         teamNames[0] = 0;
         recipientName = teamNames;
         for( Int32 teamIndex = 0; teamIndex < SS_NUM_HOSTILITY_TEAMS; teamIndex++ )
         {
            if( event->recipient & SS_CHAT_TEAM_BIT( teamIndex ) )
            {
               if( teamNames[0] != 0 )
                  strcat( teamNames, SS_CHAT_TEAM_SEPARATOR );
               strcat( teamNames, maskToTagString( SS_CHAT_TEAM_BIT( teamIndex ), dispatcher->getManager() ) );
            }
         }
      }
   }
   else
   {
      // The original second lookup uses senderId again in this arm.
      PlayerRep *recipient = PlayerManager::get( dispatcher->getManager() )->findEntryById( event->senderId );
      if( recipient )
         recipientName = recipient->name;
      else
         recipientName = SimTagDictionary::getString( IDSTR_CHAT_UNKNOWN );
   }

   const char *arrow = SimTagDictionary::getString( IDSTR_CONSOLE_MESSAGE );
   if( event->text[0] != 0 && event->messageReference != 0 )
   {
      Console->printf( SS_CHAT_LOG_TEXT_WITH_VALUE_AND_TEXT, arrow, senderName, recipientName,
                       SimTagDictionary::getString( event->messageReference ), event->text );
   }

   if( event->text[0] != 0 && event->messageName[0] != 0 )
      Console->printf( SS_CHAT_LOG_TEXT_WITH_NAME_AND_TEXT, arrow, senderName, recipientName,
                       event->messageName, event->text );
   else if( event->text[0] != 0 )
      Console->printf( SS_CHAT_LOG_TEXT, arrow, senderName, recipientName, event->text );
   else if( event->messageReference != 0 )
      Console->printf( SS_CHAT_LOG_VALUE, arrow, senderName, recipientName,
                       SimTagDictionary::getString( event->messageReference ) );
   else if( event->messageName[0] != 0 )
      Console->printf( SS_CHAT_LOG_NAME, arrow, senderName, recipientName, event->messageName );
}

//@WRITTEN 0x0055ad48 ChatDispatcher::processEvent
bool ChatDispatcher::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case ChatEventType:
         return onChatEvent( static_cast<const ChatEvent *>( event ) );
      case ChannelEventType:
         return onChannelEvent( static_cast<const ChannelEvent *>( event ) );
      default:
         return SimObject::processEvent( event );
   }
}

inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}

//@WRITTEN 0x0055ad6c ChatDispatcher::routeMessage
void ChatDispatcher::routeMessage( Int32 recipient, Int32 channelId, const char *text,
                                    const char *messageName, Int32 messageReference,
                                    float delay, Int32 originId, const Point3F *origin )
{
   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      splitLongChatMessage( recipient, manager->getId(), 0, channelId, text,
                            messageName, messageReference, originId, origin );
      while( pendingEvents.size() )
      {
         if( delay == 0.0f )
         {
            onChatEvent( pendingEvents.front() );
            // Dispatch can change the queue; the original re-reads its front.
            delete pendingEvents.front();
         }
         else
         {
            pendingEvents.front()->flags.set( SimEvent::Guaranteed );
            pendingEvents.front()->flags.set( SimEvent::Ordered );
            pendingEvents.front()->address.set( ChatDispatcherId, ServerManagerId );
            pendingEvents.front()->time = manager->getCurrentTime() + delay;
            manager->postEvent( pendingEvents.front(), false );
         }
         pendingEvents.pop_front();
      }
      return;
   }

   if( text && text[ 0 ] == '/' )
   {
      IRCClient *irc = static_cast<IRCClient *>( manager->findObject( IRCClientObjectId ) );
      if( irc )
      {
         char buffer[ SS_CHAT_TEXT_CAPACITY ];
         strncpy( buffer, text + 1, SS_CHAT_TEXT_CHUNK_CAPACITY );
         buffer[ SS_CHAT_TEXT_CHUNK_CAPACITY ] = 0;
         char *target;
         char *token = nextToken( buffer, target, SS_CHAT_IRC_DELIMITERS );
         irc->send( token, target );
         return;
      }
   }

   UInt8 senderTeamMask = 0;
   PlayerManager *players = PlayerManager::get( manager );
   PlayerRep *sender = players->findEntryById( manager->getId() );
   if( sender )
      senderTeamMask = sender->team;

   splitLongChatMessage( recipient, manager->getId(), senderTeamMask, channelId,
                         text, messageName, messageReference, originId, origin );
   while( pendingEvents.size() )
   {
      ChatEvent *event = pendingEvents.front();
      pendingEvents.pop_front();
      if( isdigit( event->messageName[ 0 ] ) )
      {
         event->messageReference = atoi( event->messageName );
         event->messageName[ 0 ] = 0;
      }
#if STARSIEGE_VERSION >= 1004
      // 1.004: a voice (named, or the tag's string) whose file is longer than 1323000 bytes
      // (thirty seconds of 22 kHz 16-bit sound) is dropped, the text kept.
      const char *voice = event->messageName;
      if( !voice[ 0 ] && event->messageReference )
         voice = SimTagDictionary::getString( event->messageReference );
      if( voice && ResourceManager::sm_pManager->getSize( voice ) > SS_CHAT_VOICE_SIZE_LIMIT )
      {
         event->messageReference = 0;
         event->messageName[ 0 ] = 0;
      }
#endif

      ChatScheduler::find( manager )->scheduleChatEvent( event );   // no local: 1.004's allocator cut shows it
      if( event->recipient != event->senderId )
      {
         event->flags.set( SimEvent::Guaranteed );
         event->flags.set( SimEvent::Ordered );
         event->address.set( ChatDispatcherId, ServerManagerId );
         event->time = manager->getCurrentTime() + delay;
         manager->postCurrentEvent( event );

         // Re-read after posting. The test uses the sender's original team mask.
         if( (UInt32) event->recipient >= SS_CHAT_RECIPIENT_MASK_LIMIT
             || event->recipient == 0 || ( senderTeamMask & event->recipient ) )
         {
            PlayerPacketStreamClient *psc = static_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
            if( psc )
               psc->recordChatEventToDemo( event );
         }
      }
      else
         delete event;   // stable build: the self-recipient path (retail 1.000 0x558490, 1.004) left this event
                         // allocated; scheduleChatEvent keeps only copies (new ChatEvent( *event )), nothing else holds it
#line 436
   }
}

//@WRITTEN 0x0055b03c ChatDispatcher::splitLongChatMessage
void ChatDispatcher::splitLongChatMessage( Int32 recipient, Int32 senderId,
                                           UInt8 senderTeamMask, Int32 channelId,
                                           const char *text, const char *messageName,
                                           Int32 messageReference, Int32 originId,
                                           const Point3F *origin )
{
   pendingEvents.clear();

   ChatEvent *event;
   while( text != 0 && strlen( text ) > SS_CHAT_TEXT_CHUNK_CAPACITY - 1 )   // stable build: 511; a piece of 512 has no length in the 9 bits of ChatEvent::pack
   {
      event = new ChatEvent;
      const char *split = text + SS_CHAT_TEXT_CHUNK_CAPACITY - 1;
      while( split > text && *split != ' ' )
         split--;

      if( split == text )
      {
         strncpy( event->text, text, SS_CHAT_TEXT_CHUNK_CAPACITY - 1 );
         event->text[ SS_CHAT_TEXT_CHUNK_CAPACITY - 1 ] = 0;
         text += SS_CHAT_TEXT_CHUNK_CAPACITY - 1;
      }
      else
      {
         strncpy( event->text, text, split - text );
         event->text[ split - text ] = 0;
         text = split + 1;
      }

      event->recipient = recipient;
      event->senderId = senderId;
      event->channelId = channelId;
      event->senderTeamMask = senderTeamMask;
      pendingEvents.push_back( event );
   }

   event = new ChatEvent;
   event->recipient = recipient;
   event->senderId = senderId;
   event->channelId = channelId;
   event->senderTeamMask = senderTeamMask;

   if( messageReference != 0 )
      event->messageReference = messageReference;
   else if( messageName != 0 )
      strcpy( event->messageName, messageName );

   if( text != 0 )
      strcpy( event->text, text );

   if( origin != 0 )
   {
      event->hasOrigin = true;
      event->originId = originId;
      event->origin = *origin;
   }
   pendingEvents.push_back( event );
}

namespace Sfx { float convertFromLinear( float volume ); }

//@WRITTEN 0x0055b228 ChatScheduler::ChatScheduler
ChatScheduler::ChatScheduler()
{
   id = ChatSchedulerId;
   playerPscDeleteNotifyRegistered = false;
}

// Empty: the vptr stored before the members go.
//@ 0x0055b268
ChatScheduler::~ChatScheduler()
{
}

//@WRITTEN 0x0055b2a8 ChatScheduler::onRemove
void ChatScheduler::onRemove()
{
   Parent::onRemove();
   stopAndReleaseAllSounds();
}

//@WRITTEN 0x0055b2bc ChatScheduler::stopAndReleaseAllSounds
void ChatScheduler::stopAndReleaseAllSounds()
{
   while( channels.size() )
   {
      ChatChannel *channel = channels.last();
      while( channel->pendingEvents.size() )         // the drain is inline, as in the original
      {
         delete channel->pendingEvents.last();
         channel->pendingEvents.pop_back();
      }

      Sfx::Manager *sound = Sfx::Manager::find( getManager() );   // the header inline
      while( channel->soundHandles.size() )
      {
         sound->selectHandle( channel->soundHandles.last() );
         sound->stop();
         channel->soundHandles.pop_back();
      }

      delete channels.last();
      channels.pop_back();
   }

   while( recentTextEvents.size() )
   {
      delete recentTextEvents.last();
      recentTextEvents.pop_back();
   }
#if STARSIEGE_VERSION >= 1004
   ignoredPlayers.clear();
#endif
}

//@WRITTEN 0x0055b3e4 ChatScheduler::onGroupAdd
void ChatScheduler::onGroupAdd()
{
   Parent::onGroupAdd();
   SimMessageEvent::post( this, getManager()->getCurrentTime() + SS_CHAT_SCHEDULER_TICK_PERIOD_SECONDS,
                          (Int32) this );
}

//@WRITTEN 0x0055b478 ChatScheduler::playChatVoice
void ChatScheduler::playChatVoice( ChatChannel *channel )
{
   Sfx::Manager *sound = Sfx::Manager::find( getManager() );

   VectorPtr<SFX_HANDLE>::iterator handle = channel->soundHandles.begin();
   while( handle != channel->soundHandles.end() )
   {
      sound->selectHandle( *handle );
      if( sound->isDone() )
         channel->soundHandles.erase( handle );
      else
         ++handle;
   }

   while( channel->soundHandles.size() < channel->activeSoundHandleLimit
       && channel->pendingEvents.size() != 0 )
   {
      ChatEvent *event = channel->pendingEvents.front();
      channel->pendingEvents.pop_front();
#if STARSIEGE_VERSION >= 1004
      // 1.004: what an ignored player sends is dropped here too, and another player's voice
      // longer than routeMessage allows is dropped, the text kept.
      if( isIgnored( event->senderId ) )
      {
         Console->printf( "%s", avar( "SYSTEM: ignoring chat from %d", event->senderId ) );
         delete event;
         continue;
      }
      if( ( event->messageName[ 0 ] != 0 || event->messageReference != 0 )
          && event->senderId != manager->getId() && event->senderId != ServerManagerId )
      {
         const char *voice = event->messageName;
         if( !voice[ 0 ] && event->messageReference )
            voice = SimTagDictionary::getString( event->messageReference );
         if( voice && ResourceManager::sm_pManager->getSize( voice ) > SS_CHAT_VOICE_SIZE_LIMIT )
         {
            event->messageReference = 0;
            event->messageName[ 0 ] = 0;
         }
      }
#endif

      if( event->messageName[ 0 ] != 0 || event->messageReference != 0 )
      {
         SFX_HANDLE soundHandle = SFX_INVALID_HANDLE;
         if( event->messageReference != 0 )
         {
            soundHandle = sound->play( event->messageReference );
            if( soundHandle != SFX_INVALID_HANDLE )
            {
               sound->selectHandle( soundHandle );
               sound->setVolume( Sfx::convertFromLinear( Sfx::Manager::sm_2dVolumeAtten ) );
            }
         }
         else
         {
            StringTableEntry name = stringTable.lookup( event->messageName, false );
            if( event->hasOrigin )
            {
               TMat3F transform;
               transform.identity();
               transform.p = event->origin;
               soundHandle = sound->playAt( name, 1.0f, sound->findProfile( event->originId ), transform, Point3F( 0.0f, 0.0f, 0.0f ) );
               if( soundHandle != SFX_INVALID_HANDLE )
               {
                  sound->selectHandle( soundHandle );
                  sound->setVolume( Sfx::convertFromLinear( Sfx::Manager::sm_3dVolumeAtten ) );
               }
            }
            else
            {
               soundHandle = sound->play( name, 1.0f, sound->findProfile( IDPRF_2D ) );
               if( soundHandle != SFX_INVALID_HANDLE )
               {
                  sound->selectHandle( soundHandle );
                  sound->setVolume( Sfx::convertFromLinear( Sfx::Manager::sm_2dVolumeAtten ) );
               }
            }
         }

         if( soundHandle != SFX_INVALID_HANDLE )
            channel->soundHandles.push_back( soundHandle );
      }
#if STARSIEGE_VERSION >= 1004
      // 1.004: another player's message with no text says so.
      if( !event->text[ 0 ] && event->senderId != manager->getId() && event->senderId != ServerManagerId )
         strcpy( event->text, "(no text)" );
#endif

      if( event->text[ 0 ] != 0 )
      {
         if( Console->getBoolVariable( SS_CHAT_SCHEDULER_CENSOR_PREFERENCE, false ) )
            chatCensorText( event->text );
         recentTextEvents.push_front( event );
         if( recentTextEvents.size() > SS_CHAT_SCHEDULER_RECENT_TEXT_LIMIT )
         {
            delete recentTextEvents.last();
            recentTextEvents.decrement();
         }

         SimObject *receiver = getManager()->findObject( SS_GUI_CHAT_RECIEVE_OBJECT_ID );
         if( receiver != 0 )
            static_cast<SimGui::GuiChatRecieve *>( receiver )->load( event, true );
         else
         {
            receiver = getManager()->findObject( ChatDisplayId );
            if( receiver != 0 )
               static_cast<SimGui::HudMtrChatRecieve *>( receiver )->load( event, true );
         }
      }
      else
         delete event;
   }
}

//@WRITTEN 0x0055b808 ChatScheduler::scheduleChatEvent
bool ChatScheduler::scheduleChatEvent( const ChatEvent *event )
{
#if STARSIEGE_VERSION >= 1004
   if( isIgnored( event->senderId ) )
      return true;
#endif
   ChatChannel *channel = 0;
   ChatChannel **it = channels.begin();
   while( it != channels.end() )
   {
      if( event->channelId == (*it)->eventKey )
      {
         channel = *it;
         break;
      }
      it++;
   }

   if( channel != 0 && channel->blocked )
      return true;

   if( channel == 0 )
   {
      channel = new ChatChannel( event->channelId );
      channels.push_back( channel );
   }

   if( channel->pendingEvents.size() < channel->pendingChatEventLimit )
      channel->pendingEvents.push_back( new ChatEvent( *event ) );
   else
   {
      ChatEvent *oldest = channel->pendingEvents.last();
      if( ( event->messageReference ? event->messageReference == oldest->messageReference
                                    : stricmp( event->messageName, oldest->messageName ) == 0 ) && stricmp( event->text, oldest->text ) == 0 )
         return true;

      delete channel->pendingEvents.front();
      channel->pendingEvents.pop_front();
      channel->pendingEvents.push_back( new ChatEvent( *event ) );
   }
   playChatVoice( channel );
   return true;
}

//@WRITTEN 0x0055bc04 ChatScheduler::processChannelEvent
bool ChatScheduler::processChannelEvent( const ChannelEvent *event )
{
   VectorPtr<ChatChannel *>::iterator it = channels.begin();
   while( it != channels.end() )
   {
      if( event->eventKey == (*it)->eventKey && !(*it)->blocked )
         break;
      it++;
   }

   if( it == channels.end() )
      return true;

   switch( event->operation )
   {
      case SS_CHANNEL_EVENT_CONFIGURE:
         (*it)->activeSoundHandleLimit = event->activeSoundHandleLimit;
         (*it)->pendingChatEventLimit = event->pendingChatEventLimit;
         break;

      case SS_CHANNEL_EVENT_BLOCK_OPERATION:
         while( (*it)->pendingEvents.size() )
         {
            // the element is deleted through last()'s reference
            //
            delete (*it)->pendingEvents.last();
            (*it)->pendingEvents.pop_back();
         }
         while( (*it)->soundHandles.size() )
         {
            Sfx::Manager *sound = Sfx::Manager::find( getManager() );
            sound->selectHandle( (*it)->soundHandles.last() );
            sound->stop();
            (*it)->soundHandles.pop_back();
         }
         (*it)->blocked = true;
         break;

      case SS_CHANNEL_EVENT_STOP_PLAYBACK:
         while( (*it)->pendingEvents.size() )
         {
            // the element is deleted through last()'s reference
            //
            delete (*it)->pendingEvents.last();
            (*it)->pendingEvents.pop_back();
         }
         while( (*it)->soundHandles.size() )
         {
            Sfx::Manager *sound = Sfx::Manager::find( getManager() );
            sound->selectHandle( (*it)->soundHandles.last() );
            sound->stop();
            (*it)->soundHandles.pop_back();
         }
         break;
   }
   return true;
}

//@WRITTEN 0x0055bd98 ChatScheduler::processTickEvent
bool ChatScheduler::processTickEvent( const SimMessageEvent *event )
{
   if( event->message != (Int32) this )
      return false;

   if( !playerPscDeleteNotifyRegistered )
   {
      SimObject *playerPsc = getManager()->findObject( PlayerPSCId );
      if( playerPsc != 0 )
      {
         playerPsc->deleteNotify( this );
         playerPscDeleteNotifyRegistered = true;
      }
   }

   VectorPtr<ChatChannel *>::iterator channel = channels.begin();
   while( channel != channels.end() )
   {
      playChatVoice( *channel );
      channel++;
   }

   SimMessageEvent::post( this, getManager()->getCurrentTime() + SS_CHAT_SCHEDULER_TICK_PERIOD_SECONDS,
                          (Int32) this );
   return true;
}

//@WRITTEN 0x0055be78 ChatScheduler::onDeleteNotify
void ChatScheduler::onDeleteNotify( SimObject *object )
{
   Parent::onDeleteNotify( object );
   if( object->getId() != PlayerPSCId )
      return;

   while( channels.size() )
   {
      ChatChannel *&channel = *( channels.end() - 1 );   // a reference to the last slot (array + count*4 - 4); every use re-reads it
      while( channel->pendingEvents.size() )         // the drain is inline, as in the original
      {
         delete channel->pendingEvents.last();
         channel->pendingEvents.pop_back();
      }

      while( channel->soundHandles.size() )
      {
         Sfx::Manager *sound = Sfx::Manager::find( getManager() );
         sound->selectHandle( channel->soundHandles.last() );
         sound->stop();
         channel->soundHandles.pop_back();
      }

      // Original onDeleteNotify (retail 1.000 0x55959C) removed this pointer from the outer vector but did not
      // destroy the channel record or its two vector members; stable build: deleted here, as
      // stopAndReleaseAllSounds does.  No other holder: channels is the only list of ChatChannel pointers.
      delete channel;
#line 837
      channels.pop_back();
   }
}

//@WRITTEN 0x0055bf50 ChatScheduler::processEvent
bool ChatScheduler::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         return processTickEvent( static_cast<const SimMessageEvent *>( event ) );
      case ChatEventType:
         return scheduleChatEvent( static_cast<const ChatEvent *>( event ) );
      case ChannelEventType:
         return processChannelEvent( static_cast<const ChannelEvent *>( event ) );
      default:
         return Parent::processEvent( event );
   }
}

#if STARSIEGE_VERSION >= 1004
// 1.004: stops every channel's playing voices and forgets their handles; the events stay.  Its
// one caller is ActionCoordinator::dispatchGameUiCommand (the call at 0x0045ce13).  The name is ours.
//@1004 0x0055ef00
void ChatScheduler::stopChannelSounds()
{
   for( ChatChannel **channel = channels.begin(); channel != channels.end(); channel++ )
   {
      while( (*channel)->soundHandles.size() )
      {
         Sfx::Manager *sound = Sfx::Manager::find( getManager() );
         sound->selectHandle( (*channel)->soundHandles.last() );
         sound->stop();
         (*channel)->soundHandles.pop_back();
      }
   }
}

// 1.004's "ignorePlayer" command: a player in the manager's PlayerManager, not ourselves, is put in
// or taken out of the ignore list, and the change is announced as a chat line from the computer
// ("ignore '%s' (%d) ON" / "OFF").  scheduleChatEvent and playChatVoice drop what an ignored
// player sends.
//@1004 0x0055ef70
void ChatScheduler::ignorePlayer( SimObjectId playerId, bool ignore )
{
   if( playerId == manager->getId() )
      return;
   PlayerManager *players = PlayerManager::get( manager );
   if( !players )
      return;

   Vector<PlayerRep *>::iterator rep;
   for( rep = players->playerReps.begin(); rep != players->playerReps.end(); rep++ )
      if( (*rep)->id == playerId )
         break;
   if( rep == players->playerReps.end() )
      return;

   Vector<SimObjectId>::iterator itr = ignoredPlayers.begin();
   if( ignore )
   {
      for( ; itr != ignoredPlayers.end(); itr++ )
         if( *itr == playerId )
            return;
      ignoredPlayers.push_back( playerId );
      ssPostChatMessage( manager, manager->getId(), IDCH_COMPUTER,
                         avar( "ignore '%s' (%d) ON", (*rep)->name, playerId ), 0, 0.0f );
   }
   else
   {
      for( ; itr != ignoredPlayers.end(); itr++ )
         if( *itr == playerId )
         {
            ignoredPlayers.erase( itr );
            ssPostChatMessage( manager, manager->getId(), IDCH_COMPUTER,
                               avar( "ignore '%s' (%d) OFF", (*rep)->name, playerId ), 0, 0.0f );
            return;
         }
   }
}
#endif


//@WRITTEN 0x0055bf80 chatCensorText
void chatCensorText( char *text )
{
   const char *fill = "%!#@&;*^~";
   int len = strlen( fill );
   char name[ 80 ];
   int used = 0;                                                     // the running fill index
   for( int n = 0; ; n++ )
   {
      sprintf( name, "$censor::word%d", n );
      const char *word = Console->getVariable( name );
      if( *word == '\0' )
         return;
      char *it = text;
      while( *it )
      {
         char *it2 = it;
         const char *it3 = word;
         while( *it3 && *it2 && tolower( *it2 ) == *it3 )
         {
            it3++;
            it2++;
         }
         if( *it3 == '\0' )
         {
            for( it3 = word, it2 = it; *it3; it3++ )
            {
               *it2 = fill[ used % len ];
               used++;
               it2++;
            }
            it = it2;
         }
         if( *it2 == '\0' )
            break;
         it++;
      }
   }
}
