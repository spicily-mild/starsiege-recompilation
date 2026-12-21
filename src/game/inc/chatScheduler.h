#ifndef _SS_CHAT_SCHEDULER_H_
#define _SS_CHAT_SCHEDULER_H_

#include <simBase.h>
#include <simEv.h>
#include <soundFX.h>
#include <chatEvent.h>
#include <channelEvent.h>

#define SS_CHAT_SCHEDULER_TICK_PERIOD_SECONDS          2.0f
#define SS_CHAT_SCHEDULER_CENSOR_PREFERENCE            "$pref::ChatCensor"
#define SS_CHAT_SCHEDULER_RECENT_TEXT_LIMIT            30

class ChatScheduler : public SimObject
{
   typedef SimObject Parent;

public:
   class ChatChannel
   {
   public:
      Int32 eventKey;
      Int32 activeSoundHandleLimit;
      Int32 pendingChatEventLimit;
      bool blocked;
      VectorPtr<ChatEvent *> pendingEvents;
      Vector<SFX_HANDLE> soundHandles;

      ChatChannel( Int32 key )
      {
         eventKey = key;
         activeSoundHandleLimit = SS_CHANNEL_INITIAL_ACTIVE_SOUND_HANDLE_LIMIT;
         pendingChatEventLimit = SS_CHANNEL_INITIAL_PENDING_CHAT_EVENT_LIMIT;
         blocked = false;
      }
   };

   VectorPtr<ChatEvent *> recentTextEvents;
   VectorPtr<ChatChannel *> channels;
   bool playerPscDeleteNotifyRegistered;
#if STARSIEGE_VERSION >= 1004
   // 1.004's "ignorePlayer" command ("ignore '%s' (%d) ON/OFF"): the constructor builds a Vector<SimObjectId>
   // at 0x70, and scheduleChatEvent drops an event whose sender a search of it finds (0x0047bfa8).
   Vector<SimObjectId> ignoredPlayers;
#endif

private:
   friend class PlayerPacketStreamClient;
   bool processTickEvent( const SimMessageEvent *event );
   bool processChannelEvent( const ChannelEvent *event );
   void stopAndReleaseAllSounds();

   // pending ChatEvents, plays SFX, records text and calls one of
   // GuiChatRecieve::load / HudMtrChatRecieve::load. Their owner
   // implementations own the primary and fallback display paths.
   void playChatVoice( ChatChannel *channel );

public:
   ChatScheduler();
   ~ChatScheduler();
   DECLARE_PERSISTENT( ChatScheduler );
   bool scheduleChatEvent( const ChatEvent *event );
#if STARSIEGE_VERSION >= 1004
   void ignorePlayer( SimObjectId playerId, bool ignore );         // 1.004: the "ignorePlayer" command's work
   void stopChannelSounds();                                 // 1.004
   // 1.004: scheduleChatEvent's test.  The loop keeps bcc32 from inlining it: the image has it once,
   // out of line, at 0x0047bfa8.
   bool isIgnored( SimObjectId playerId )
   {
      for( Vector<SimObjectId>::iterator itr = ignoredPlayers.begin(); itr != ignoredPlayers.end(); itr++ )
         if( *itr == playerId )
            return true;
      return false;
   }
#endif

   virtual bool processEvent( const SimEvent *event );
   virtual void onRemove();
   virtual void onGroupAdd();
   virtual void onDeleteNotify( SimObject *object );

   static ChatScheduler *find( SimManager *manager );      // manager->findObject( ChatSchedulerId ); defined where FearDcl.h is in scope
};


#endif
