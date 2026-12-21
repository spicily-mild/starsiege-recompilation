#ifndef _SS_DATABASE_PLUGIN_H_
#define _SS_DATABASE_PLUGIN_H_

#include <simConsolePlugin.h>

// The plugin that owns the three data-store console commands.  Original: consoleCallback
// ~DatabasePlugin (implicit), SimConsolePlugin::setManager, init,
// then its own empty startFrame and endFrame.  No members beyond the SimConsolePlugin
// base (sizeof 0xc, EarthSiegeGame::init's operator new(0xc)).
class DatabasePlugin : public SimConsolePlugin
{
public:
   enum Command { DataStore, DataRetrieve, DataRelease };       // the ids init registers, 0, 1, 2

   virtual const char *consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] );
   virtual void init();
   virtual void startFrame() {}
   virtual void endFrame() {}
};


#endif
