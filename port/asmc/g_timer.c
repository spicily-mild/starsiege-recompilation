/* g_timer.c - rbgfx.lib:g_timer in C: a small stack of CPU time stamps (rdtsc), and the two cells the rasterisers share.
 * The original's faults are kept: the entries are 8 bytes but the index steps by 4, so neighbours overlap; the pop
 * subtracts the stored high half from the high half first and takes the borrow into the LOW half; entry 20 and up are
 * counted but not stored.  __rdtsc() is the compiler's name for the counter; another CPU needs its own there. */
#include "asmc.h"
#include <x86intrin.h>

#ifndef PRIVATE                      /* the differential test looks at these two */
#define PRIVATE static
#endif
PRIVATE S32 depth;
S32 timerVal[1];
U32 timerStore[2];
PRIVATE U32 stamps[40];

void gfx_push_time(void)
{
   S32 i = depth++;
   if (depth < 20) {
      U64 t = __rdtsc();
      stamps[i] = (U32)t;
      stamps[i + 1] = (U32)(t >> 32);
   }
}

U64 gfx_pop_time(void)
{
   U64 t = __rdtsc();
   U32 lo = (U32)t, hi = (U32)(t >> 32);
   S32 i = depth - 1;
   if (i >= 0) {
      U32 borrow = hi < stamps[i + 1];
      depth = i;
      hi -= stamps[i + 1];
      lo -= stamps[i] + borrow;
   }
   return ((U64)hi << 32) | lo;
}
