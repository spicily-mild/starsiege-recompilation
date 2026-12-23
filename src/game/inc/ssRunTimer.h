#ifndef _SSRUNTIMER_H_
#define _SSRUNTIMER_H_

//
// ssRunTimer.h -- a Timer that can be stopped.  Its members are defined here and not inline, in an
// unnamed namespace, so every file that includes this header carries its own copies, called or not,
// as the original modules do (in PlayerManager's).
//

#include <timer.h>
#include <ssBlastAlertTimer.h>

namespace
{

SSRunTimer::SSRunTimer()
{
   running = false;
}

void SSRunTimer::start()
{
   running = true;
   timer.reset();
}

// Seconds since start(), or practically forever when the timer was never started.
double SSRunTimer::elapsed() const
{
   if( running )
      return timer.getElapsed();
   return 1.0e31;
}

}

#endif
