#ifndef _SS_CHAT_PLUGIN_H_
#define _SS_CHAT_PLUGIN_H_

#include <simConsolePlugin.h>

// Original: no members beyond the SimConsolePlugin base.
class ChatPlugin : public SimConsolePlugin
{
public:
   enum Command { Say, Say3D, SetChannel, KillChannel, FlushChannel };

   virtual void init();
   virtual const char *consoleCallback( CMDConsole *console, int id,
                                       int argc, const char *argv[] );

   void postEventTo( class SimEvent *event, int target );
};


#endif
