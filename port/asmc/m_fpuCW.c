/* m_fpuCW.c - rbml.lib:m_fpuCW.  The x87 control word has no C form (ucrt's _control87 also changes the SSE word), so
 * these two are the only inline assembly of port/asmc.  A target without an x87 needs its own rounding-mode calls here.
 * The original leaves the upper half of eax as it was; the header's return type is Int16. */
#include "asmc.h"

U16 m_fpuGetControlState(void)
{
   U16 cw;
   __asm__ __volatile__("fnstcw %0" : "=m"(cw));
   return cw;
}

void m_fpuSetControlState(U32 state)
{
   U16 cw = (U16)state;
   __asm__ __volatile__("fclex\n\tfldcw %0\n\tfwait" : : "m"(cw));
}
