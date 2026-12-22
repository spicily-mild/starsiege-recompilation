/* ts_fast.c - rbts3.lib:ts_fast in C: transform, clip test and projection of one vertex, and the vertex where an edge
 * crosses a clipping plane.  Comparisons are made on the float bits as signed integers, as in the original (NaN and
 * infinity follow from that).  The order of additions, and of stores against loads, is the original's. */
#include "asmc.h"

typedef struct { U32 flags; float m[9]; float p[3]; } TMat3F;
typedef struct {
   U32 status;
   float px, py, pz;             /* projected point */
   float x, y, z, w;             /* transformed point */
   float tx, ty;                 /* texture */
   float dist;                   /* for the far sphere */
   float haze, red, green, blue, alpha;
} Vertex;
enum { NEAR_ = 1, FAR_ = 2, LEFT_ = 8, RIGHT_ = 0x10, TOP_ = 0x20, BOTTOM_ = 0x40, PROJECTED = 0x2000 };
enum { USE_TEXTURES = 1, USE_INTENSITIES = 2 };
#define SIGN 0x80000000u
#define BITS(f) (*(U32 *)&(f))
/* Every float is read with a volatile read (PROD in asmc.h says why: a signalling NaN).  As the reads stay in order, one
 * that is followed by another read its sum depends on is loaded into a register, and the last one is taken from memory by
 * the instruction itself; the order of the reads below puts each where the original has it. */
#define MEM(f) ((X)*(const volatile float *)&(f))
#define LERP(r, a, b, t) { X b_ = MEM(b), a_ = MEM(a); r = (b_ - a_) * (t) + a_; }

void m_Point3F_TMat3F_mul(const float *v, const TMat3F *t, float *r);

#ifndef PRIVATE                      /* the differential test looks at it */
#define PRIVATE static
#endif
PRIVATE struct { const TMat3F *toc, *tos; const float *vs, *vc; U32 inv_near; } ts_state;    /* the original's order */

void transform_project_prepare(const TMat3F *toc, const TMat3F *tos, const float *vs, const float *vc, U32 inv_near)
{
   ts_state.toc = toc;
   ts_state.tos = tos;
   ts_state.vs = vs;
   ts_state.vc = vc;
   ts_state.inv_near = inv_near;                   /* a float, copied as bits */
}

/* both transforms from here on: the clip test, and the projection when the point is inside.  inv = 1 / w */
static __inline__ __attribute__((always_inline)) S32 classify(Vertex *d, X inv, int ortho)
{
   S32 z = BITS(d->z), w = BITS(d->w), ax, ay;
   if (z < 0) return d->status = NEAR_;
   if (z > w) return d->status = FAR_;
   ax = BITS(d->x) & ~SIGN;
   ay = BITS(d->y) & ~SIGN;
   w &= ~SIGN;
   if (ax > w) return d->status = BITS(d->x) & SIGN ? LEFT_ : RIGHT_;
   if (ay > w) return d->status = BITS(d->y) & SIGN ? BOTTOM_ : TOP_;
   d->status = PROJECTED;
   {
      const float *vs = ts_state.vs, *vc = ts_state.vc;
      X px = inv * MEM(d->x) * MEM(vs[0]) + MEM(vc[0]);
      X py = inv * MEM(d->y) * MEM(vs[1]) + MEM(vc[1]);
      d->pz = ortho ? inv * MEM(d->z) : inv;
      d->px = px;
      d->py = py;
   }
   return PROJECTED;
}

S32 persp_transform_project(const float *raw, Vertex *d)
{
   const TMat3F *toc;
   X w, inv_near, ty;
   m_Point3F_TMat3F_mul(raw, ts_state.tos, &d->x);
   toc = ts_state.toc;
   inv_near = MEM(ts_state.inv_near);
   ty = MEM(toc->p[1]);
   w = (PROD(raw[0], toc->m[1]) + PROD(raw[1], toc->m[4])) + (PROD(raw[2], toc->m[7]) + ty);
   w *= inv_near;
   d->w = w;
   if (BITS(d->w) & ~SIGN) w = 1.0f / w;           /* the stored float decides, the 80-bit value is divided */
   return classify(d, w, 0);
}

S32 ortho_transform_project(const float *raw, Vertex *d)
{
   X w;
   m_Point3F_TMat3F_mul(raw, ts_state.tos, &d->x);
   w = *(const float *)&ts_state.inv_near;
   d->w = w;
   return classify(d, 1.0f / w, 1);
}

/* d = the point of the edge a-b on clipping plane `plane` (0 near, 1 far, 2 far sphere, 3 left, 4 right, 5 top, 6 bottom).
 * Another plane number is undefined here; the original jumped through whatever follows its table. */
S32 clip_intersect(const Vertex *a, const Vertex *b, Vertex *d, float far_dist, U32 use, U32 plane, const float *rect, U32 ortho)
{
   X t, u, v;
   S32 status;
   (void)rect;
   switch (plane) {
   case 0: t = MEM(a->z); u = t - MEM(b->z); break;
   case 1: t = MEM(a->w) - MEM(a->z); u = t - (MEM(b->w) - MEM(b->z)); break;
   case 2: t = (X)far_dist - MEM(a->dist); u = MEM(b->dist) - MEM(a->dist); break;
   case 3: t = MEM(a->x) + MEM(a->w); u = t - (MEM(b->x) + MEM(b->w)); break;
   case 4: t = MEM(a->x) - MEM(a->w); u = t - (MEM(b->x) - MEM(b->w)); break;
   case 5: t = MEM(a->y) - MEM(a->w); u = t - (MEM(b->y) - MEM(b->w)); break;
   case 6: t = MEM(a->y) + MEM(a->w); u = t - (MEM(b->y) + MEM(b->w)); break;
   default: __builtin_unreachable();
   }
   t = t / u;
   {
      X haze, w, z, s, h1 = MEM(a->haze);
      haze = MEM(b->haze);
      haze = (haze - MEM(a->haze)) * t;
      LERP(w, a->w, b->w, t)
      LERP(z, a->z, b->z, t)
      LERP(s, a->dist, b->dist, t)
      haze += h1;
      d->dist = s;
      d->z = z;
      d->w = w;
      d->haze = haze;
   }
   if (plane >= 5) {                               /* on the plane y = w or y = -w exactly */
      u = MEM(b->x);
      u = (u - MEM(a->x)) * t;
      BITS(d->y) = BITS(d->w) | (plane == 6 ? SIGN : 0);
      d->x = u + MEM(a->x);
      goto project;
   }
   if (plane >= 3) {
      u = MEM(b->y);
      u = (u - MEM(a->y)) * t;
      BITS(d->x) = BITS(d->w) | (plane == 3 ? SIGN : 0);
      d->y = u + MEM(a->y);
   } else {
      LERP(u, a->x, b->x, t)
      LERP(v, a->y, b->y, t)
      d->x = u;
      d->y = v;
      if ((S32)(BITS(d->x) & ~SIGN) > (S32)BITS(d->w)) {
         status = BITS(d->x) & SIGN ? LEFT_ : RIGHT_;
         goto colours;
      }
   }
   if ((S32)(BITS(d->y) & ~SIGN) > (S32)BITS(d->w)) {
      status = BITS(d->y) & SIGN ? BOTTOM_ : TOP_;
      goto colours;
   }
project:
   {
      const float *vs = ts_state.vs, *vc = ts_state.vc;
      X inv = 1.0f / (X)d->w;
      status = PROJECTED;
      u = inv * MEM(d->x) * MEM(vs[0]) + MEM(vc[0]);
      v = inv * MEM(d->y) * MEM(vs[1]) + MEM(vc[1]);
      d->pz = ortho & 1 ? inv * MEM(b->z) : inv;   /* the original takes b's z, not the new point's */
      d->px = u;
      d->py = v;
   }
colours:
   d->status = status;
   if (use & USE_TEXTURES) {
      LERP(u, a->tx, b->tx, t)
      LERP(v, a->ty, b->ty, t)
      d->tx = u;
      d->ty = v;
   }
   if (use & USE_INTENSITIES) {
      X r, g, l;
      LERP(r, a->red, b->red, t)
      LERP(g, a->green, b->green, t)
      LERP(l, a->blue, b->blue, t)
      d->blue = l;
      d->green = g;
      d->red = r;
   }
   return status;
}
