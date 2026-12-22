/* x87stack.h - a small model of the x87 register stack with its empty tags, for one case only: an angle of 2^63 or more,
 * where fsincos pushes nothing and the original asm goes on with a stack that is one register short.  An empty register
 * reads as the "indefinite" NaN (masked stack underflow).  Results in memory are then the original's garbage, bit for bit.
 */
#ifndef X87STACK_H
#define X87STACK_H
#include "asmc.h"
typedef struct { X r[8]; U8 full[8]; int top; } Stk;
#define P_(i) ((s->top + (i)) & 7)
static __inline__ X st_ind(void) { return u2f(0xffc00000u); }
static __inline__ X st_get(Stk *s, int i) { return s->full[P_(i)] ? s->r[P_(i)] : st_ind(); }
static __inline__ void st_set(Stk *s, int i, X v) { s->r[P_(i)] = v; s->full[P_(i)] = 1; }
static __inline__ void st_push(Stk *s, X v) { s->top = P_(-1); st_set(s, 0, v); }
static __inline__ X st_pop(Stk *s) { X v = st_get(s, 0); s->full[s->top] = 0; s->top = P_(1); return v; }
static __inline__ int st_both(Stk *s, int i) { return s->full[P_(0)] && s->full[P_(i)]; }
static __inline__ void st_dup(Stk *s, int i) { st_push(s, st_get(s, i)); }                                    /* fld st(i) */
static __inline__ void st_xch(Stk *s, int i) { X a = st_get(s, 0), b = st_get(s, i); st_set(s, 0, b); st_set(s, i, a); }
static __inline__ void st_chs(Stk *s) { st_set(s, 0, s->full[s->top] ? -s->r[s->top] : st_ind()); }
static __inline__ void st_mul(Stk *s, int i) { st_set(s, 0, st_both(s, i) ? st_get(s, 0) * st_get(s, i) : st_ind()); }
static __inline__ void st_multo(Stk *s, int i) { st_set(s, i, st_both(s, i) ? st_get(s, 0) * st_get(s, i) : st_ind()); }
static __inline__ void st_mulp(Stk *s, int i) { st_multo(s, i); st_pop(s); }
static __inline__ void st_addp(Stk *s, int i) { st_set(s, i, st_both(s, i) ? st_get(s, i) + st_get(s, 0) : st_ind()); st_pop(s); }
static __inline__ void st_subp(Stk *s, int i) { st_set(s, i, st_both(s, i) ? st_get(s, i) - st_get(s, 0) : st_ind()); st_pop(s); }
static __inline__ void st_subrp(Stk *s, int i) { st_set(s, i, st_both(s, i) ? st_get(s, 0) - st_get(s, i) : st_ind()); st_pop(s); }
static __inline__ void st_sincos(Stk *s)
{
   X a, b, v = __builtin_fabsl(st_get(s, 0));
   if (!s->full[s->top]) { st_set(s, 0, st_ind()); st_push(s, st_ind()); return; }
   if (v >= 0x1p63L && v < __builtin_infl()) return;
   sincosl(s->r[s->top], &a, &b);
   st_set(s, 0, a);
   st_push(s, b);
}
#undef P_
#endif
