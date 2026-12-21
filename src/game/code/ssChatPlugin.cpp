#include <grdFile.h>
#include <chatPlugin.h>
#include <ssChatFlood.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssPlayerRep.h>
#include <ssVehicleClass.h>
#include <simGame.h>

#define SS_CHAT_COMMAND_WAVE_NAME_MAXIMUM 64
#define SS_CHAT_REPORTED_WAVE_NAME_MAXIMUM 512


inline void ChatPlugin::postEventTo( SimEvent *event, int target )
{
   event->address.set( target, 0 );
   manager->postEvent( event, true );
}

//@WRITTEN 0x005509a4 ChatPlugin::init
void ChatPlugin::init()
{
   console->addCommand( Say, "say", this, 0 );
   console->addCommand( Say3D, "say3D", this, 0 );
   console->addCommand( SetChannel, "setChannel", this, 0 );
   console->addCommand( KillChannel, "killChannel", this, 0 );
   console->addCommand( FlushChannel, "flushChannel", this, 0 );
}

//@WRITTEN 0x00550a10 ChatPlugin::consoleCallback
const char *ChatPlugin::consoleCallback( CMDConsole *con, int id,
                                        int argc, const char *argv[] )
{
   if( manager->getId() == 0 )
      return "false";

   switch( id )
   {
      case Say:
      {
         if( argc < 2 )
            break;
         --argc;
         ++argv;
         Int32 recipient = atoi( *argv );
         Int32 channel;
         const char *messageName = 0;
         const char *text = 0;
         switch( recipient )
         {
            case 0:
            {
               if( !stricmp( *argv, "Target" ) )
               {
                  Vehicle *vehicle = findLocalPlayerVehicle( manager );
                  if( vehicle && vehicle->trackedTarget )
                  {
                     Vehicle *target;
                     SimObject *tracked = vehicle->trackedTarget;
                     target = dynamic_cast<Vehicle *>( tracked );
                     if( target )
                        recipient = target->ownerClientId;
                     break;
                  }
#if STARSIEGE_VERSION >= 1004
                  return "false";       // 1.004: no target, no message
#endif
               }
               else if( !stricmp( *argv, "TargetTeam" ) )
               {
                  Vehicle *vehicle = findLocalPlayerVehicle( manager );
                  if( vehicle && vehicle->trackedTarget )
                  {
                     Vehicle *target;
                     SimObject *tracked = vehicle->trackedTarget;
                     target = dynamic_cast<Vehicle *>( tracked );
                     if( target )
                        recipient = target->team;
                     break;
                  }
#if STARSIEGE_VERSION >= 1004
                  return "false";       // 1.004: no target, no message
#endif
               }
#if STARSIEGE_VERSION >= 1004
               else if( !stricmp( *argv, "Team" ) )       // 1.004's name for it
#else
               else if( !stricmp( *argv, "MyTeam" ) )
#endif
               {
                  Vehicle *vehicle = findLocalPlayerVehicle( manager );
                  if( vehicle )
                     recipient = vehicle->team;
                  break;
               }
               else if( recipient == 0 || !stricmp( *argv, "Everybody" ) )
               {
                  recipient = 0;
                  break;
               }
               // anything else falls into the neutral case
            }
            case IDSTR_TEAM_NEUTRAL: recipient = 0; break;
            case IDSTR_TEAM_YELLOW: recipient = 1; break;
            case IDSTR_TEAM_RED: recipient = 4; break;
            case IDSTR_TEAM_BLUE: recipient = 2; break;
            case IDSTR_TEAM_PURPLE: recipient = 8; break;
            default:
            {
               PlayerManager *players = PlayerManager::get( manager );
               if( !players )
                  return "false";
               Vector<PlayerRep *>::iterator entry = players->playerReps.begin();
               for( ; entry != players->playerReps.end(); ++entry )
               {
                  if( (*entry)->id == recipient )
                     break;
                  if( (*entry)->selectedVehicleDefinitionId == recipient )
                  {
                     recipient = (*entry)->id;
                     break;
                  }
               }
               if( entry == players->playerReps.end() )
                  return 0;
               break;
            }
         }
         --argc;
         ++argv;
         if( argc > 0 && isdigit( **argv ) )
         {
            channel = atoi( *argv );
            --argc;
            ++argv;
         }
         else
            return 0;
         const char *extension = strrchr( *argv, '.' );
         if( !( extension && !stricmp( extension, ".wav" ) ) )
         {
            text = *argv;
            --argc;
            ++argv;
         }
         if( argc > 0 )
            messageName = argv[ GetTickCount() % argc ];
         if( messageName && strlen( messageName ) > SS_CHAT_COMMAND_WAVE_NAME_MAXIMUM )
            break;
         ssPostChatMessage( manager, recipient, channel, text, messageName, 0.0f );
         break;
      }
      case Say3D:
      {
         if( argc >= 5 )
         {
         --argc;
         ++argv;
         Int32 recipient = atoi( *argv );
         Int32 channel;
         Int32 profileId;
         const char *messageName;
         const char *text = 0;
         switch( recipient )
         {
            case 0:
            case IDSTR_TEAM_NEUTRAL: recipient = 0; break;
            case IDSTR_TEAM_YELLOW: recipient = 1; break;
            case IDSTR_TEAM_RED: recipient = 4; break;
            case IDSTR_TEAM_BLUE: recipient = 2; break;
            case IDSTR_TEAM_PURPLE: recipient = 8; break;
            default:
            {
               PlayerManager *players = PlayerManager::get( manager );
               if( !players )
                  return "false";
               Vector<PlayerRep *>::iterator entry = players->playerReps.begin();
               for( ; entry != players->playerReps.end(); ++entry )
               {
                  if( (*entry)->id == recipient )
                     break;
                  if( (*entry)->selectedVehicleDefinitionId == recipient )
                  {
                     recipient = (*entry)->id;
                     break;
                  }
               }
               if( entry == players->playerReps.end() )
               {
                  Console->dbprintf( 1, "error: say3D: bad 'to' Id" );
                  return 0;
               }
               break;
            }
         }
         --argc;
         ++argv;
         if( isdigit( **argv ) )
            channel = atoi( *argv );
         else
         {
            Console->dbprintf( 1, "error: say3D: bad 'channel' number" );
            return 0;
         }
         --argc;
         ++argv;
         const char *extension = strrchr( *argv, '.' );
         if( !( extension && !stricmp( extension, ".wav" ) ) )
         {
            text = *argv;
            --argc;
            ++argv;
         }
         messageName = *argv;
         if( messageName && strlen( messageName ) > SS_CHAT_COMMAND_WAVE_NAME_MAXIMUM )
         {
            // The original reports 512 here despite checking a 64-byte limit.
            con->dbprintf( 1, "error: say3D: wave filename too long (%d max)",
                          SS_CHAT_REPORTED_WAVE_NAME_MAXIMUM );
            break;
         }
         --argc;
         ++argv;
         if( isdigit( **argv ) )
            profileId = atoi( *argv );
         else
         {
            Console->dbprintf( 1, "error: say3D: bad 'profile' id" );
            return 0;
         }
         --argc;
         ++argv;
         if( argc != 3 && argc != 1 )
            break;
         Point3F origin;
         if( argc == 3 )
         {
            origin.x = (float) atoi( argv[0] );
            origin.y = (float) atoi( argv[1] );
            origin.z = (float) atoi( argv[2] );
         }
         else
         {
            SimObject *object = manager->findObject( argv[0] );
            SimObjectTransformQuery query;
            if( object && object->processQuery( &query ) )
               origin = query.tmat.p;
            else
            {
               Console->dbprintf( 1, "error: say3D: unable to find object name: %s ", argv[0] );
               return 0;
            }
         }
         ssPostSpatialChatMessage( manager, recipient, channel, text, messageName, profileId, &origin );
         }
         else
            con->printf( "say3D(to, channel, \"message\", wav, profileid, [{x,y,z} | {simObject}] );" );
         break;
      }
      case SetChannel:
      {
         if( argc != 4 )
            break;
         ChannelEvent *event = new ChannelEvent;
         event->eventKey = atoi( argv[1] );
         event->activeSoundHandleLimit = (UInt8) atoi( argv[2] );
         event->pendingChatEventLimit = (UInt8) atoi( argv[3] );
         if( event->activeSoundHandleLimit >= 1 && event->activeSoundHandleLimit <= ( 1U << SS_CHANNEL_ACTIVE_SOUND_HANDLE_LIMIT_BITS )
          && event->pendingChatEventLimit >= 1 && event->pendingChatEventLimit <= ( 1U << SS_CHANNEL_PENDING_CHAT_EVENT_LIMIT_BITS )
          && (UInt32) event->eventKey <= SS_CHANNEL_EVENT_KEY_MAXIMUM )
         {
            event->operation = SS_CHANNEL_EVENT_CONFIGURE;
            if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
            {
               postEventTo( event, ChatDispatcherId );
            }
            else
            {
               postEventTo( event, ChatSchedulerId );
            }
         }
         else
            delete event;
         break;
      }
      case KillChannel:
      {
         if( argc != 2 )
            break;
         Int32 channel = atoi( argv[1] );
         ChannelEvent *event = new ChannelEvent;
         event->eventKey = channel;
         event->operation = SS_CHANNEL_EVENT_BLOCK_OPERATION;
         if( (UInt32) event->eventKey <= SS_CHANNEL_EVENT_KEY_MAXIMUM )
         {
            if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
            {
               postEventTo( event, ChatDispatcherId );
            }
            else
            {
               postEventTo( event, ChatSchedulerId );
            }
         }
         else
            delete event;
         break;
      }
      case FlushChannel:
      {
         if( argc == 2 )
         {
            Int32 channel = atoi( argv[1] );
            ChannelEvent *event = new ChannelEvent;
            event->eventKey = channel;
            event->operation = SS_CHANNEL_EVENT_STOP_PLAYBACK;
            if( (UInt32) event->eventKey <= SS_CHANNEL_EVENT_KEY_MAXIMUM )
            {
               if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
               {
                  postEventTo( event, ChatDispatcherId );
               }
               else
               {
                  postEventTo( event, ChatSchedulerId );
               }
               break;
            }
            else
               delete event;
         }
         con->printf( "flushChannel(channel);" );
         break;
      }
   }
   return "false";
}
