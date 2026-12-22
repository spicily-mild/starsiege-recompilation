/* m_quatf.c - rbml.lib:m_quatf in C: a quaternion from three angles.  Angles are halved with a minus sign. */
#include "x87stack.h"

static __attribute__((noinline)) void set_out_of_range(float *q, X hx, X hy, X hz)
{
   Stk st = {{0}}, *s = &st;
   st_push(s, hx); st_sincos(s);
   st_push(s, hy); st_sincos(s);
   st_push(s, hz); st_sincos(s);
   st_dup(s, 0); st_mul(s, 3); st_xch(s, 1); st_mul(s, 4); st_xch(s, 4); st_mul(s, 2); st_xch(s, 2); st_mulp(s, 3);
   st_dup(s, 0); st_mul(s, 5); st_dup(s, 2); st_mul(s, 7); st_addp(s, 1); q[3] = st_pop(s);
   st_mul(s, 5); st_xch(s, 1); st_mul(s, 4); st_addp(s, 1); q[0] = st_pop(s);
   st_dup(s, 1); st_mul(s, 3); st_dup(s, 1); st_mul(s, 5); st_subp(s, 1); q[1] = st_pop(s);
   st_mulp(s, 2); st_mulp(s, 2); st_subrp(s, 1); q[2] = st_pop(s);
}

void m_QuatF_set(float *q, const float *angle)
{
   X hx = angle[0] * -0.5L, hy = angle[1] * -0.5L, hz = angle[2] * -0.5L;
   X sx, cx, sy, cy, sz, cz, cc, ss, cs, sc;
   if (trig_range_half(angle[0]) || trig_range_half(angle[1]) || trig_range_half(angle[2])) {
      set_out_of_range(q, hx, hy, hz);
      return;
   }
   sincosl(hx, &sx, &cx);
   sincosl(hy, &sy, &cy);
   sincosl(hz, &sz, &cz);
   cc = cz * cy;
   ss = sy * sz;
   cs = cy * sz;
   sc = cz * sy;
   q[3] = cc * cx + ss * sx;
   q[0] = cc * sx + ss * cx;
   q[1] = sc * cx - cs * sx;
   q[2] = cs * cx - sc * sx;
}
