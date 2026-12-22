/* m_mdiv.c - rbml.lib:m_mdiv in C (a * b / c through 64 bits).  The original's idiv/div raises the CPU's divide error for
 * c = 0 and for a quotient over 32 bits; divide_error() keeps both exceptions (x86; elsewhere it is undefined C). */
#include "asmc.h"

static __attribute__((noinline)) S32 divide_error(U32 c)
{
   volatile S32 n = (S32)0x80000000u, d = c ? -1 : 0;   /* the integer overflow or the divide by zero */
   return n / d;
}

S32 m_muldiv32(S32 a, S32 b, S32 c)
{
   S64 p = (S64)a * b, q;
   if (c == 0)
      return divide_error(0);
   if (p == (S32)p && c != -1)
      return (S32)p / c;
   q = p / c;
   return q == (S32)q ? (S32)q : divide_error(1);
}

U32 m_muludiv32(U32 a, U32 b, U32 c)
{
   U64 p = (U64)a * b;
   if ((U32)(p >> 32) >= c)                             /* c = 0 or a quotient of 2^32 and more */
      return (U32)divide_error(c);
   if ((p >> 32) == 0)
      return (U32)p / c;
   return (U32)(p / c);
}
