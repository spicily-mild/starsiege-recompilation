#ifndef _SSSHELLRETURN_H_
#define _SSSHELLRETURN_H_


#include <base.h>

struct SSShellReturnState
{
   UInt8 boardFrozen;
   UInt8 shellLatch;
};

// One instance per process, read by PlayerManager.cpp (the arms) and ssJoinEvents.cpp (the gate).
extern SSShellReturnState ssShellReturn;

#endif
