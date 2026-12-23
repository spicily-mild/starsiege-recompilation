//----------------------------------------------------------------------------
// Placeholder registrations for Starsiege game-layer persistent classes.
//
// STATUS: SSIRCClient now derives the recovered native IRCClient base but its full game behavior
// remains owed. This file originally registered names to let newObject()
// succeed; the original failure context is retained below.
//
// Why this is worth having as a scaffold:
//
//   console.cs issues newObject() for each of these.  All five failed:
//
//       newObject: persistent create failed (ChatDispatcher)
//       newObject: persistent create failed (ChatScheduler)
//       newObject: persistent create failed (SSIRCClient)
//       Creating dust manager
//       newObject: persistent create failed (DustManager)
//       newObject: persistent create failed (ShellMusic)
//
//   and shortly afterwards the process dies with eip=0x0327AA57 -- outside the image entirely,
//   reading address 0x160.  That is a call through a pointer that was never initialised, which is
//   what a failed create leaves behind when the caller does not check.  Registering the names tests
//   that directly: if the wild jump goes away, the hypothesis holds and the remaining work is to
//   give each class its real behaviour; if it does not, the fault is elsewhere and the scaffold
//   costs nothing.
//
//   None of these five names exists anywhere in the reference engine tree -- they are Starsiege's
//   own, so there is no source to compile and no shape to copy.  The persistent name is taken from
//   RTTI (Persistent::TaggedClass does convertClassName(typeid(t).name(), name)), so an empty
//   subclass declared under the right name registers under the right name.
//----------------------------------------------------------------------------

#include <ssChatFlood.h> // the three post wrappers lead the module
#include <stdarg.h>
#include <stdio.h>
#include "simBase.h"
#include "PERSIST.H"
#include "ircClient.h"
#include "simTagDictionary.h"
#include "console.h"
#include <string.h>

// The original SSIRCClient constructor calls IRCClient's
// constructor and installs its own vtable. Both RTTI records
// report sizeof 0x914: the game class adds no storage. The base constructor
// owns IRCClientObjectId and the message-history field used by GuiIRCView.
class SSIRCClient : public IRCClient
{
public:
   DECLARE_PERSISTENT(SSIRCClient);
   SSIRCClient();
   virtual void newMessage( Channel *c, const char *message );
   virtual void statusMessage( DWORD tag, ... );
};


// The original initializer registers this class by numeric tag;
// IMPLEMENT_PERSISTENT would instead use the default PERS tag.
#define SS_IRC_CLIENT_PERSIST_TAG 0x288
IMPLEMENT_PERSISTENT_TAG(SSIRCClient, SS_IRC_CLIENT_PERSIST_TAG);

// The persistent factory in the original game calls this constructor at
// after allocating the inherited 0x914-byte object.
SSIRCClient::SSIRCClient()
{
}

// The base files the line; a private (not channel) conversation is also posted to the chat window, to the
// client's own id.
//@WRITTEN 0x0055c8e4 SSIRCClient::newMessage
void SSIRCClient::newMessage( Channel *c, const char *message )
{
   IRCClient::newMessage( c, message );
   if( c && c->flags.test( CHANNEL_PRIVATE ) && c->name[ 0 ] != '#' && c->name[ 0 ] != '&' )
      ssPostChatMessage( manager, manager->getId(), 0, message, 0, 0.0f );
}

// The status line, formatted from its tag, goes to $IRCMsg::Status; a line that opens with <F4> or <F5> is
// published without that marker.
//@WRITTEN 0x0055c934 SSIRCClient::statusMessage
void SSIRCClient::statusMessage( DWORD tag, ... )
{
   char text[ 2048 ];
   va_list args;
   va_start( args, tag );
   const char *format = SimTagDictionary::getString( manager, tag );
   vsnprintf( text, sizeof( text ) - 1, format, args ); text[ sizeof( text ) - 1 ] = 0;   // stable build: bounded
   if( strnicmp( text, "<F4>", 4 ) != 0 && strnicmp( text, "<F5>", 4 ) != 0 )
      Console->setVariable( "$IRCMsg::Status", text );
   else
      Console->setVariable( "$IRCMsg::Status", text + 4 );
   va_end( args );
}

// DustManager is no longer a stub: src/game/ssDustPool.cpp holds the recovered class (inc/ssDustManager.h).
// ShellMusic is no longer a stub: it is implemented in ssShellScreens.cpp with its two
// recovered fields and its onAdd, as part of the shell-music cluster.


//----------------------------------------------------------------------------
// ESCSDelegate -- the original client/server delegate (class: ESCSDelegate.h).  Creating "ESCSDelegate" by name is what the
// startup scripts do (newObject(cDel, ESCSDelegate, ...)); its processArguments builds the per-world managers.
//----------------------------------------------------------------------------
#include "ESCSDelegate.h"

// The class itself is ESCSDelegate.h (original layout, 0x1e8 on Net::CSDelegate); FearCSDelegate.cpp and
// ESCSDelegate.cpp hold its members and the registration.

// Referenced from main.cpp so the linker cannot discard this module and silently take the
// registrations with it -- the same failure mode that let a stale main.obj sit in the build.
int ssStubClasses_link;

#include <stdlib.h>

//  ss_diag_ctrlread, the "DIAG ctrlread" sink Control::read called three times, is gone with its calls: the
// original Control::read has none. To ask the same question again, a gdbtrace point on Control::read's
// version-byte read reports it without touching the code.

