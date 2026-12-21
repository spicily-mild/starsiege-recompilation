// ssBlastAlertTimer.h -- the vehicle's blast-alert timer.  Moved out of ssAreaDamage.h so
// ssVehicleClass.h can embed it as a typed member without pulling in the collision headers.
#ifndef _SSBLASTALERTTIMER_H_
#define _SSBLASTALERTTIMER_H_

#include <types.h>
#include <timer.h>

// The class is ssRunTimer.h's SSRunTimer: a Timer plus the byte the Timer does not own (0x1c bytes, `running` at
// the last field).  Its members are the module's header statics (ctor, start, elapsed) and are
// defined by ssRunTimer.h; only ssVehicleModule.cpp constructs a Vehicle, so only that file includes it.  Declared
// here so the Vehicle can embed it as a typed member.
namespace
{

class SSRunTimer
{
public:
   Timer timer;
   bool  running;

   SSRunTimer();
   void   start();
   double elapsed() const;
};

}

typedef SSRunTimer SSBlastAlertTimer;

#endif
