/* m_matf.c - rbml.lib:m_matf in C: vector and matrix products, row vectors times column-stored matrices.
 * RMat3F = flags, m[9]; TMat3F = flags, m[9], p[3].  The order of the additions is the original's (it decides the last
 * bit), and so is the order of loads and stores: callers pass the same object as input and output. */
#include "x87stack.h"
typedef struct { U32 flags; float m[4]; float p[2]; } TMat2F;
typedef struct { U32 flags; float m[9]; float p[3]; } TMat3F;    /* an RMat3F ends after m */
#define FLAG_ROTATE 1u          /* set when the matrix is not the identity */
#define FLAG_4 4u               /* cleared by RMat3F_set */

static __inline__ X square_len(const float *v) { return (X)v[0] * v[0] + (X)v[1] * v[1] + (X)v[2] * v[2]; }

X m_Point3F_len(const float *v) { return __builtin_sqrtl(square_len(v)); }
X m_Point3F_lenf(const float *v) { return u2f((f2u((float)square_len(v)) >> 1) + 0x1fc00000u); }

void m_Point3F_normalizef(float *v)
{
   X f = u2f(0x5f400000u - (f2u((float)square_len(v)) >> 1));
   v[0] = v[0] * f;
   v[1] = v[1] * f;
   v[2] = v[2] * f;
}

void m_Point3F_Point3I(const float *v, S32 *r)
{
   r[0] = rint32(v[0]);
   r[1] = rint32(v[1]);
   r[2] = rint32(v[2]);
}

/* The two 2D functions store both results in r[0], as the original does (r[1] is never written), and the second TMat2F
 * sum takes p[0] again.  Nothing in the game calls them. */
void m_Point2F_RMat2F_mul(const float *v, const TMat2F *t, float *r)
{
   r[0] = (X)v[0] * t->m[0] + (X)v[1] * t->m[2];
   r[0] = (X)v[0] * t->m[1] + (X)v[1] * t->m[3];
}

void m_Point2F_TMat2F_mul(const float *v, const TMat2F *t, float *r)
{
   r[0] = ((X)v[0] * t->m[0] + t->p[0]) + (X)v[1] * t->m[2];
   r[0] = ((X)v[0] * t->m[1] + t->p[0]) + (X)v[1] * t->m[3];
}

void m_Point3F_RMat3F_mul(const float *v, const TMat3F *t, float *r)
{
   r[0] = (X)v[0] * t->m[0] + (X)v[1] * t->m[3] + (X)v[2] * t->m[6];
   r[1] = (X)v[0] * t->m[1] + (X)v[1] * t->m[4] + (X)v[2] * t->m[7];
   r[2] = (X)v[0] * t->m[2] + (X)v[1] * t->m[5] + (X)v[2] * t->m[8];
}

void m_Point3F_TMat3F_mul(const float *v, const TMat3F *t, float *r)
{
   X x = ((X)v[0] * t->m[0] + (X)v[1] * t->m[3] + (X)v[2] * t->m[6]) + t->p[0];
   X xy = (X)v[0] * t->m[1] + (X)v[1] * t->m[4];
   X z = (X)v[2] * t->m[7];
   r[0] = x;
   z = xy + (z + t->p[1]);
   xy = (X)v[0] * t->m[2] + (X)v[1] * t->m[5];    /* with r == v this v[0] is the new one, as in the original */
   x = (X)v[2] * t->m[8];
   r[1] = z;
   r[2] = xy + (x + t->p[2]);
}

void m_Point3F_RMat3F_mulInverse(const float *v, const TMat3F *t, float *r)
{
   r[0] = (X)v[0] * t->m[0] + (X)v[1] * t->m[1] + (X)v[2] * t->m[2];
   r[1] = (X)v[0] * t->m[3] + (X)v[1] * t->m[4] + (X)v[2] * t->m[5];
   r[2] = (X)v[0] * t->m[6] + (X)v[1] * t->m[7] + (X)v[2] * t->m[8];
}

void m_Point3F_TMat3F_mulInverse(const float *v, const TMat3F *t, float *r)
{
   X x = (X)v[0] - t->p[0], y = (X)v[1] - t->p[1], z = (X)v[2] - t->p[2];
   X a = x * t->m[0] + y * t->m[1] + z * t->m[2];
   X b = y * t->m[4] + z * t->m[5];
   r[0] = a;
   a = b + x * t->m[3];
   b = y * t->m[7] + z * t->m[8];
   r[1] = a;
   r[2] = b + x * t->m[6];
}

/* r = a * b, a as rows times b.  Each result is stored after the first two products of the next one were read. */
void m_TMat3F_TMat3F_mul(const TMat3F *a, const TMat3F *b, TMat3F *r)
{
   X sum, next;
   U32 flags;
#define TWO(row, c) (PROD((row)[0], b->m[c]) + PROD((row)[1], b->m[3 + (c)]))
#define THIRD(row, c) PROD((row)[2], b->m[6 + (c)])
#define STEP(dst, nrow, nc) next = TWO(nrow, nc); dst = sum; sum = next
   sum = TWO(a->m, 0);
   sum += THIRD(a->m, 0); STEP(r->m[0], a->m, 1);
   sum += THIRD(a->m, 1); STEP(r->m[1], a->m, 2);
   sum += THIRD(a->m, 2); STEP(r->m[2], a->m + 3, 0);
   sum += THIRD(a->m + 3, 0); STEP(r->m[3], a->m + 3, 1);
   sum += THIRD(a->m + 3, 1); STEP(r->m[4], a->m + 3, 2);
   sum += THIRD(a->m + 3, 2); STEP(r->m[5], a->m + 6, 0);
   sum += THIRD(a->m + 6, 0); STEP(r->m[6], a->m + 6, 1);
   sum += THIRD(a->m + 6, 1); STEP(r->m[7], a->m + 6, 2);
   sum += THIRD(a->m + 6, 2); STEP(r->m[8], a->p, 0);
   sum = (sum + b->p[0]) + THIRD(a->p, 0); STEP(r->p[0], a->p, 1);
   sum = (sum + b->p[1]) + THIRD(a->p, 1); STEP(r->p[1], a->p, 2);
   sum = (sum + b->p[2]) + THIRD(a->p, 2);
   flags = a->flags | b->flags;
   r->p[2] = sum;
   r->flags = flags;
#undef TWO
#undef THIRD
#undef STEP
}

static __attribute__((noinline)) void set_out_of_range(TMat3F *t, X x, X y, X z)
{
   Stk st = {{0}}, *s = &st;
   st_push(s, x); st_push(s, y); st_push(s, z);
   st_sincos(s); st_xch(s, 2); st_sincos(s); st_xch(s, 4); st_sincos(s);
   st_dup(s, 5); st_mul(s, 1); st_dup(s, 5); st_mul(s, 2); st_xch(s, 1); t->m[8] = st_pop(s); t->m[4] = st_pop(s);
   st_chs(s); st_dup(s, 2); st_mul(s, 1); st_xch(s, 1); st_mul(s, 4); st_xch(s, 1); t->m[2] = st_pop(s); t->m[3] = st_pop(s);
   st_xch(s, 4); st_dup(s, 0); st_mul(s, 3); st_xch(s, 1); st_mul(s, 4); st_xch(s, 2); st_multo(s, 3); st_mulp(s, 4);
   st_xch(s, 4); t->m[5] = st_get(s, 0); st_dup(s, 2); st_dup(s, 2); st_dup(s, 2); st_mulp(s, 1); st_dup(s, 2); st_xch(s, 3);
   st_mulp(s, 2); st_subp(s, 4); st_subp(s, 2); st_xch(s, 2); t->m[7] = st_pop(s); t->m[0] = st_pop(s);
   st_dup(s, 2); st_dup(s, 2); st_dup(s, 2); st_xch(s, 1); st_mulp(s, 3); st_mulp(s, 1); st_xch(s, 1); st_addp(s, 3);
   st_addp(s, 1); st_xch(s, 1); t->m[1] = st_pop(s); t->m[6] = st_pop(s);
}

/* ftst; sahf; jne: a NaN counts as zero */
static __inline__ int is_zero(X v) { return !(v < 0 || v > 0); }

/* a rotation from three angles */
void m_RMat3F_set(TMat3F *t, const float *angle)
{
   X x = angle[0], y = angle[1], z = angle[2];
   X sx, cx, sy, cy, sz, cz, cysz, cycz, sysz, sycz;
   int big = trig_range_f(angle[0]) || trig_range_f(angle[1]) || trig_range_f(angle[2]);
   if (is_zero(x) && is_zero(y)) {
      t->m[2] = t->m[5] = t->m[6] = t->m[7] = 0.0f;
      t->m[8] = 1.0f;
      if (is_zero(z)) {
         t->m[0] = t->m[4] = 1.0f;
         t->m[1] = t->m[3] = 0.0f;
         t->flags &= ~(FLAG_ROTATE | FLAG_4);
         return;
      }
      if (big && trig_range_f(z)) {      /* fsincos gave no second value */
         cz = z;
         t->m[1] = u2f(0xffc00000u);
         t->m[3] = u2f(0x7fc00000u);
      } else {
         sincosl(z, &sz, &cz);
         t->m[1] = sz;
         t->m[3] = -sz;
      }
      t->m[0] = cz;
      t->m[4] = cz;
   } else if (big) {
      set_out_of_range(t, x, y, z);
   } else {
      sincosl(z, &sz, &cz);
      sincosl(y, &sy, &cy);
      sincosl(x, &sx, &cx);
      cysz = cy * sz;
      cycz = cy * cz;
      sysz = sy * sz;
      sycz = sy * cz;
      t->m[8] = cy * cx;
      t->m[4] = cz * cx;
      t->m[2] = -cx * sy;
      t->m[3] = -cx * sz;
      t->m[5] = sx;
      t->m[7] = sysz - cycz * sx;
      t->m[0] = cycz - sysz * sx;
      t->m[1] = cysz + sx * sycz;
      t->m[6] = sycz + cysz * sx;
   }
   t->flags = (t->flags | FLAG_ROTATE) & ~FLAG_4;
}
