
#include "ssTags.h"
#ifndef _SSCHATFLOOD_H_
#define _SSCHATFLOOD_H_

#include <FearDcl.h>
#include <chatEvent.h>

class PlayerManager;
class SimManager;
class Point3F;

enum { SS_CHAT_TO_ALL_TEAMS = 0xf };

extern "C" void ss_register_chat_flood_commands();

// The original wrappers resolve ChatDispatcher through their manager.  They are static, so each
// file that calls them carries its own copy.
static void ssPostChatMessage( SimManager *manager, Int32 recipient, Int32 channelId,
                               const char *text, const char *messageName, float delay )
{
   static_cast<ChatDispatcher *>( manager->findObject( ChatDispatcherId ) )->routeMessage(
      recipient, channelId, text, messageName, 0, delay, 0, 0 );
}

static void ssPostReferencedChatMessage( SimManager *manager, Int32 recipient, Int32 channelId,
                                         const char *text, Int32 messageReference )
{
   static_cast<ChatDispatcher *>( manager->findObject( ChatDispatcherId ) )->routeMessage(
      recipient, channelId, text, 0, messageReference, 0.0f, 0, 0 );
}

static void ssPostSpatialChatMessage( SimManager *manager, Int32 recipient, Int32 channelId,
                                      const char *text, const char *messageName,
                                      Int32 profileId, const Point3F *origin )
{
   static_cast<ChatDispatcher *>( manager->findObject( ChatDispatcherId ) )->routeMessage(
      recipient, channelId, text, messageName, 0, 0.0f, profileId, origin );
}


#endif
