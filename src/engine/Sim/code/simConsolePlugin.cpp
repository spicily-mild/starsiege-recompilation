//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

#include <sim.h>
#include <fn_table.h>

#include "gwMain.h"
#include "simConsolePlugin.h"
#include "simResource.h"
#include "simTSViewport.h"
#include "genericActions.h"



//----------------------------------------------------------------------------

SimConsolePlugin::SimConsolePlugin()
{
	console = 0;
	manager = 0;
}

SimConsolePlugin::~SimConsolePlugin()
{
}


//----------------------------------------------------------------------------

void SimConsolePlugin::init(CMDConsole* con,SimManager* mgr)
{
	console = con;
	manager = mgr;
	// Call derived init method
	init();
}

//@WRITTEN 0x005a06e8 SimConsolePlugin::init
void SimConsolePlugin::init()
{
}
//@WRITTEN 0x005a06ec SimConsolePlugin::startFrame
void SimConsolePlugin::startFrame()
{
}
//@WRITTEN 0x005a06f0 SimConsolePlugin::endFrame
void SimConsolePlugin::endFrame()
{
}
//@WRITTEN 0x005a06f4 SimConsolePlugin::consoleCallback
const char *SimConsolePlugin::consoleCallback(CMDConsole*,int,int,const char *[])
{
	return NULL;
}


//@WRITTEN 0x005a0700 SimConsolePlugin::setManager
void SimConsolePlugin::setManager(SimManager* mgr)
{
   manager = mgr;
}
