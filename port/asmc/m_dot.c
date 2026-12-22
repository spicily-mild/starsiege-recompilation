/* m_dot.c - rbml.lib:m_dot in C (signs of 64-bit integer dot products; float dot and cross products). */
#include "asmc.h"

/* sign of the exact sum of two 64-bit values, as add/adc/jl sees it: -1 below zero, else 1 */
static __inline__ S32 sumsign(S64 a, S64 b)
{
   S64 r;
   int over = __builtin_add_overflow(a, b, &r);
   return ((r < 0) ^ over) ? -1 : 1;
}
#define MUL(i) ((S64)a[i] * b[i])

S32 m_dotSign2(const S32 *a, const S32 *b) { return sumsign(MUL(0), MUL(1)); }
/* the first sum wraps at 64 bits, only the last one keeps its carry */
S32 m_dotSign3(const S32 *a, const S32 *b) { return sumsign((S64)((U64)MUL(0) + (U64)MUL(1)), MUL(2)); }
/* e is added without its sign (adc edx,0) */
S32 m_dotSign3e(const S32 *a, const S32 *b, U32 e)
{
   return sumsign((S64)((U64)MUL(0) + (U64)MUL(1) + (U64)MUL(2)), (S64)e);
}

X m_asm_dot2(const float *a, const float *b) { return (X)a[0] * b[0] + (X)a[1] * b[1]; }
X m_asm_dot3(const float *a, const float *b) { return (X)a[0] * b[0] + (X)a[1] * b[1] + (X)a[2] * b[2]; }

/* everything is read before the first store: r may be a or b */
void m_asm_cross3(const float *a, const float *b, float *r)
{
   X x = PROD(a[1], b[2]) - PROD(a[2], b[1]);
   X y = PROD(a[2], b[0]) - PROD(a[0], b[2]);
   X z = PROD(a[0], b[1]) - PROD(a[1], b[0]);
   r[0] = x;
   r[1] = y;
   r[2] = z;
}
