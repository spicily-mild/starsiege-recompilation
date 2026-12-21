//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#include "simConsolePlugin.h"
#include "simShapePlugin.h"
#include "simShape.h"

//@WRITTEN 0x00687eb0 SimShapePlugin::init
void
SimShapePlugin::init()
{
   console->printf("SimShapePlugin");
#ifdef DEBUG
   console->addCommand(ToggleBoundingBox, "SimShape::toggleBoundingBox", this);
#endif
}


const char *
SimShapePlugin::consoleCallback(CMDConsole* /*console*/,int id,
                                int /*argc*/, const char * /*argv*/[])
{
   switch (id) {
     case ToggleBoundingBox: {
         bool current = SimShape::getDrawShapeBBox();
         current = !current;
         SimShape::setDrawShapeBBox(current);
      }
      break;
   }

   return 0;
}
//@WRITTEN 0x00687ee8 SimShapePlugin::endFrame
void
SimShapePlugin::endFrame()
{
   SimShape::sm_frameKey++;
}
