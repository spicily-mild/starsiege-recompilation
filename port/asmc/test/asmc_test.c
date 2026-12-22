/* asmc_test.c - differential test: every function of the original TASM objects (symbols prefixed o_) against the C
 * versions, through one trampoline that hands both the same registers, stack and memory and records everything that comes
 * back.  Built and run by run_test.py.  usage: asmc_test.exe OUTFILE N SEED | asmc_test.exe OUTFILE speed */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../asmc.h"

#define DECL(n) extern char n[], o_##n[];
#define ALL(F) F(m_RealF_to_RealX) F(m_RealF_to_Int32) F(m_sqrt_RealF) F(m_sqrtf_RealF) F(m_invsqrtf_RealF) \
 F(m_log2_RealF) F(m_log2f_RealF) F(m_pow2f_RealF) F(m_fog_RealF) \
 F(m_dotSign2) F(m_dotSign3) F(m_dotSign3e) F(m_asm_dot2) F(m_asm_dot3) F(m_asm_cross3) \
 F(m_fpuGetControlState) F(m_fpuSetControlState) \
 F(m_Point3F_len) F(m_Point3F_lenf) F(m_Point3F_normalizef) F(m_Point3F_Point3I) F(m_Point2F_RMat2F_mul) \
 F(m_Point2F_TMat2F_mul) F(m_Point3F_RMat3F_mul) F(m_Point3F_TMat3F_mul) F(m_Point3F_RMat3F_mulInverse) \
 F(m_Point3F_TMat3F_mulInverse) F(m_TMat3F_TMat3F_mul) F(m_RMat3F_set) \
 F(m_muldiv32) F(m_muludiv32) F(m_QuatF_set) F(m_sqrt_) \
 F(m_AngleX_cos) F(m_AngleX_sin) F(m_AngleF_sincos) F(m_AngleD_sincos) F(m_AngleF_reduce) F(m_AngleD_reduce) \
 F(gfx_push_time) F(gfx_pop_time) \
 F(gfxBitmapInvert) F(MipBlt) \
 F(transform_project_prepare) F(persp_transform_project) F(ortho_transform_project) F(clip_intersect)
ALL(DECL)
extern U32 o_timerVal[], o_timerStore[], timerVal[], timerStore[];
extern U32 RealF_One, RealF_Half, RealF_Zero, RealF_Pi, RealF_2Pi, o_RealF_One, o_RealF_Half, o_RealF_Zero, o_RealF_Pi, o_RealF_2Pi;
extern U32 depth, stamps[40];      /* g_timer.c's private data, visible in the test build */
extern U32 ts_state[5];             /* ts_fast.c's private data; the original's is found through its code */
extern U16 costab[1025], o_costab[1025];
extern U16 plain[1025] __asm__("costab");
void o_markFunctionWritable(void) {}

/* argument kinds: p = pointer into the arena, f = float bits, i = integer, small letters below; result kinds */
enum { R_NONE, R_AX, R_EAX, R_EDXEAX, R_ST0 };
typedef struct { const char *name; char *o, *c; const char *args; int reg, ret; } Fn;
static const Fn fns[] = {
#define E(n, a, reg, ret) { #n, o_##n, n, a, reg, ret },
 E(m_RealF_to_RealX, "pp", 1, R_NONE) E(m_RealF_to_Int32, "pp", 1, R_NONE) E(m_sqrt_RealF, "f", 0, R_ST0)
 E(m_sqrtf_RealF, "f", 0, R_ST0) E(m_invsqrtf_RealF, "f", 0, R_ST0) E(m_log2_RealF, "f", 0, R_ST0)
 E(m_log2f_RealF, "f", 0, R_ST0) E(m_pow2f_RealF, "f", 0, R_ST0) E(m_fog_RealF, "ff", 0, R_ST0)
 E(m_dotSign2, "pp", 0, R_EAX) E(m_dotSign3, "pp", 0, R_EAX) E(m_dotSign3e, "ppi", 0, R_EAX)
 E(m_asm_dot2, "pp", 0, R_ST0) E(m_asm_dot3, "pp", 0, R_ST0) E(m_asm_cross3, "ppp", 0, R_NONE)
 E(m_fpuGetControlState, "", 0, R_AX) E(m_fpuSetControlState, "w", 0, R_NONE)
 E(m_Point3F_len, "p", 0, R_ST0) E(m_Point3F_lenf, "p", 0, R_ST0) E(m_Point3F_normalizef, "p", 0, R_NONE)
 E(m_Point3F_Point3I, "pp", 0, R_NONE) E(m_Point2F_RMat2F_mul, "ppp", 0, R_NONE) E(m_Point2F_TMat2F_mul, "ppp", 0, R_NONE)
 E(m_Point3F_RMat3F_mul, "ppp", 0, R_NONE) E(m_Point3F_TMat3F_mul, "ppp", 0, R_NONE)
 E(m_Point3F_RMat3F_mulInverse, "ppp", 0, R_NONE) E(m_Point3F_TMat3F_mulInverse, "ppp", 0, R_NONE)
 E(m_TMat3F_TMat3F_mul, "ppp", 0, R_NONE) E(m_RMat3F_set, "pp", 0, R_NONE)
 E(m_muldiv32, "iid", 0, R_EAX) E(m_muludiv32, "iid", 0, R_EAX) E(m_QuatF_set, "pp", 0, R_NONE) E(m_sqrt_, "i", 0, R_EAX)
 E(m_AngleX_cos, "i", 1, R_EAX) E(m_AngleX_sin, "i", 1, R_EAX) E(m_AngleF_sincos, "ppp", 1, R_NONE)
 E(m_AngleD_sincos, "ppp", 1, R_NONE) E(m_AngleF_reduce, "p", 1, R_ST0) E(m_AngleD_reduce, "p", 1, R_ST0)
};
#define NF ((int)(sizeof fns / sizeof *fns))

typedef struct {
   U32 a[3], cw;                                   /* in: 0, 12 */
   U32 eax, edx, exc;                              /* 16 20 24 */
   U32 env[7];                                     /* 28: cw sw tag ... */
   U8 st0[12];                                     /* 56 */
   U32 saved, regs_ok;                             /* 68 esp, 72 */
   U32 more[5];                                    /* 76: stack arguments 4 to 8 */
} Call;
void trampoline(Call *k, char *fn);
U32 tick;
Call *volatile g_call;
extern char tramp_land[];
/* a clean x87, the control word, esi/edi/ebx/ebp marked; both conventions get the arguments (regs and stack) */
__asm__(
 "_trampoline:\n pushl %ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n"
 " movl 20(%esp),%esi\n movl 24(%esp),%edi\n fninit\n fldcw 12(%esi)\n"
 " pushl %esi\n movl %esp,68(%esi)\n pushl 92(%esi)\n pushl 88(%esi)\n pushl 84(%esi)\n pushl 80(%esi)\n pushl 76(%esi)\n"
 " pushl 8(%esi)\n pushl 4(%esi)\n pushl 0(%esi)\n"
 " movl 0(%esi),%eax\n movl 4(%esi),%edx\n movl 8(%esi),%ecx\n"
 " movl %edi,%ebx\n movl $0x1234567,%esi\n movl $0x2345678,%edi\n movl $0x3456789,%ebp\n"
 " xchgl %ebx,_tramp_fn\n movl $_rdtsc_hook,%ebx\n call *_tramp_fn\n"
 " cmpl $_rdtsc_hook,%ebx\n jne 1f\n cmpl $0x1234567,%esi\n jne 1f\n cmpl $0x2345678,%edi\n jne 1f\n"
 " cmpl $0x3456789,%ebp\n jne 1f\n movl 32(%esp),%esi\n leal 32(%esp),%ecx\n cmpl %ecx,68(%esi)\n jne 1f\n"
 " movl $1,72(%esi)\n jmp 2f\n"
 "_tramp_land:\n1: movl _g_call,%esi\n movl 68(%esi),%esp\n subl $32,%esp\n movl $0,72(%esi)\n"
 "2: movl %eax,16(%esi)\n movl %edx,20(%esi)\n fnstenv 28(%esi)\n fninit\n fldenv 28(%esi)\n"
 " fstpt 56(%esi)\n fninit\n movl 68(%esi),%esp\n popl %esi\n popl %edi\n popl %esi\n popl %ebx\n popl %ebp\n ret\n"
 ".lcomm _tramp_fn,4\n"
 /* a made-up time stamp, a function of _tick; keeps ecx and the flags as rdtsc does */
 "_rdtsc_hook:\n pushfl\n pushl %ecx\n movl _tick,%eax\n incl _tick\n imull $0x9e3779b1,%eax,%eax\n movl %eax,%ecx\n imull $31,%eax,%edx\n"
 " shrl %cl,%edx\n shrl $13,%eax\n xorl %ecx,%eax\n popl %ecx\n popfl\n ret\n");

static LONG CALLBACK veh(EXCEPTION_POINTERS *e)
{
   U32 code = e->ExceptionRecord->ExceptionCode;
   if (code == EXCEPTION_INT_DIVIDE_BY_ZERO || code == EXCEPTION_INT_OVERFLOW) {
      g_call->exc = code;
      e->ContextRecord->Eip = (DWORD)tramp_land;
      return EXCEPTION_CONTINUE_EXECUTION;
   }
   return EXCEPTION_CONTINUE_SEARCH;
}

static U64 rs;
static U32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (U32)(rs >> 16); }
static const U32 edge[] = { 0, 0x80000000, 1, 0x80000001, 0x7fffff, 0x807fffff, 0x800000, 0x80800000, 0x7f800000, 0xff800000,
 0x7fc00000, 0xffc00000, 0x7f800001, 0xffa12345, 0x7fffffff, 0xffffffff, 0x7f7fffff, 0xff7fffff, 0x3f800000, 0xbf800000,
 0x3f000000, 0xbf000000, 0x3f7fffff, 0x3f800001, 0x40490fdb, 0x40c90fdb, 0xc0c90fdb, 0x3fc90fdb, 0x4b000000, 0x4b7fffff,
 0x4effffff, 0x4f000000, 0xcf000000, 0x4f800000, 0x5e7fffff, 0x5effffff, 0x5f000000, 0xdf000000, 0x5f800000, 0x477fff00, 0x47000000,
 0xc7000000, 0x47000001, 0x3fb504f3, 0x34000000, 2, 3, 0x10000, 0xffff };
#define NE (sizeof edge / sizeof *edge)
static float unitf(void) { return (float)(S32)rnd() * 0x1p-31f; }
static U32 pool[4];
static U32 val(int mode)
{
   switch (mode) {
   case 0: return f2u(unitf() * 2000.0f);            /* world distances */
   case 1: return f2u(unitf());                      /* unit vectors, matrices */
   case 2: return f2u(unitf() * 7.0f);               /* angles */
   case 3: return f2u(1.0f + unitf() * 0.3f);
   case 4: return rnd();                             /* any bits */
   case 5: return edge[rnd() % NE];
   case 6: return f2u(unitf() * (float)(1u << (rnd() % 31)) * (float)(1u << (rnd() % 31)) * (float)(1u << (rnd() % 31)));
   case 8: return pool[rnd() & 3] ^ (rnd() & 0x80000000) ^ ((rnd() & 1) << 29);   /* terms that cancel: see fuzz */
   case 9: return (rnd() & 1 ? 0x80000000u : 0x7fffffffu) + (rnd() & 3 ? 0 : rnd() % 3);   /* integers at the ends */
   case 7:
   default: return rnd() >> (rnd() & 31);            /* integers of every size */
   }
}
#define WORDS 96
static U32 arena[WORDS + 8] __attribute__((aligned(16)));

typedef struct { U64 n; U64 diff, dst0, dmem, dcw, dregs, dexc, dstack, faults, one; double maxulp; Call ci, o, c; U32 mi[WORDS], mo[WORDS], mc[WORDS]; int bad; } Res;

static X st0val(const Call *k) { X v; memcpy(&v, k->st0, 10); return v; }
static int depth_of(const Call *k) { int i, n = 0; for (i = 0; i < 8; i++) n += ((k->env[2] >> (2 * i)) & 3) != 3; return n; }

static U32 ret_o;                   /* what the original returned last */
static void compare(const Fn *f, Call *k, Res *r)
{
   static U32 before[WORDS], after[WORDS];
   Call o = *k, c = *k;
   int d = 0;
   memcpy(before, arena, sizeof before);
   g_call = &o; trampoline(&o, f->o);
   ret_o = o.eax;
   memcpy(after, arena, sizeof after);
   memcpy(arena, before, sizeof before);
   g_call = &c; trampoline(&c, f->c);
   r->n++;
   if (o.exc) r->faults++;
   if (o.exc != c.exc) { r->dexc++; d = 1; }
   if (memcmp(arena, after, sizeof after)) { r->dmem++; d = 1; }
   if (!o.exc && !c.exc) {
      if ((o.env[0] ^ c.env[0]) & 0xffff) { r->dcw++; d = 1; }
      if (depth_of(&o) != depth_of(&c) || depth_of(&o) != (f->ret == R_ST0)) { r->dstack++; d = 1; }
      if (!o.regs_ok || !c.regs_ok) { r->dregs++; d = 1; }
      if ((f->ret == R_AX && (U16)o.eax != (U16)c.eax) || ((f->ret == R_EAX || f->ret == R_EDXEAX) && o.eax != c.eax)
          || (f->ret == R_EDXEAX && o.edx != c.edx)) { r->dregs++; d = 1; }
      if (f->ret == R_ST0 && memcmp(o.st0, c.st0, 10)) {
         U64 a, b; S64 u;
         r->dst0++; d = 1;
         memcpy(&a, o.st0, 8); memcpy(&b, c.st0, 8);
         u = (S64)(a - b); if (u < 0) u = -u;
         if (u == 1) r->one++;
         if (memcmp(o.st0 + 8, c.st0 + 8, 2) == 0 && (double)u > r->maxulp) r->maxulp = (double)u;
      }
   }
   if (d) {
      if (!r->diff) { r->ci = *k; r->o = o; r->c = c; memcpy(r->mi, before, sizeof before); memcpy(r->mo, after, sizeof after); memcpy(r->mc, arena, sizeof after); }
      r->diff++;
   }
}

static void fuzz(const Fn *f, U32 n, U32 cw, Res *r)
{
   U32 i, j;
   int mode = 0, na = (int)strlen(f->args);
   memset(r, 0, sizeof *r);
   for (i = 0; i < n; i++) {
      Call k;
      if (i % 4 == 0) {                             /* a new arena every 4 calls; one case in 4 mixes the kinds */
         mode = rnd() % 13;
         /* four values of both signs, far apart in size: sums lose low bits and cancel, so the order of the additions
            and every extra rounding reach the float result (plain random values hide them behind 40 spare bits) */
         for (j = 0; j < 4; j++) pool[j] = f2u((1.0f + unitf() * 0.5f) * (float)(1u << (rnd() % 24)));
         if (f->args[0] == 'p')
            for (j = 0; j < WORDS; j++)
               arena[j] = val(mode < 8 ? mode : mode > 10 ? (strstr(f->name, "Sign") ? 9 : 8) : mode == 8 ? (int)(rnd() % 8) : mode == 9 ? (rnd() % 8 ? 0 : 5) : (rnd() % 6 ? 2 : 6));
      }
      memset(&k, 0, sizeof k);
      k.cw = cw;
      for (j = 0; j < 3; j++) {
         char t = (int)j < na ? f->args[j] : 'i';
         k.a[j] = rnd();
         if (t == 'p') k.a[j] = (U32)(arena + (rnd() & 1 ? 24 * j + 8 * (rnd() & 1) : rnd() % (WORDS - 14)));
         else if (t == 'f') k.a[j] = val(mode < 8 ? mode : rnd() % 8);
         else if (t == 'w') k.a[j] = (rnd() & 0xffff0c00u) | (rnd() & 1 ? 0x37f : 0x7f) | 0x40;
         else if (t == 'i') k.a[j] = rnd() & 1 ? rnd() : val(rnd() & 7 ? 7 : 5);
         else if (t == 'd') {                       /* divisor: mostly large enough, 1 in 1024 anything (a divide error costs a wineserver round trip) */
            U64 p = (f->name[4] == 'd' || f->name[5] == 'd') ? (U64)llabs((S64)(S32)k.a[0] * (S32)k.a[1]) : (U64)k.a[0] * k.a[1];
            if (f->name[3] == 'u' && f->name[5] == 'u') p = (U64)k.a[0] * k.a[1];
            if (rnd() & 1023) { k.a[2] = (U32)(p >> 31) + 1 + (rnd() >> (rnd() & 31)); if (rnd() & 1 && f->name[4] != 'u' && k.a[2] < 0x7fffffff) k.a[2] = -k.a[2]; }
            else k.a[2] = val(rnd() & 1 ? 7 : 5);
         }
      }
      if (rnd() % 8 == 0 && na > 1 && f->args[1] == 'p') k.a[rnd() % na] = k.a[0];      /* the same object twice */
      compare(f, &k, r);
   }
}

/* every single value of a one-argument float/integer function, both words */
static void exhaust(FILE *o, const char *name, U32 step)
{
   int i; U32 w, cw; Res *r = calloc(1, sizeof *r);
   for (i = 0; i < NF; i++) if (!strcmp(fns[i].name, name)) break;
   for (cw = 0x37f; cw <= 0xf7f; cw += 0xc00) {
      Call k;
      memset(r, 0, sizeof *r);
      memset(&k, 0, sizeof k);
      k.cw = cw; w = 0;
      do {
         k.a[0] = k.a[1] = w; 
         if (fns[i].args[0] == 'p') { arena[0] = w; k.a[0] = (U32)arena; k.a[1] = (U32)(arena + 4); k.a[2] = (U32)(arena + 8); }
         compare(&fns[i], &k, r);
         w += step;
      } while (w >= step);
      fprintf(o, "sweep %-22s cw %04x step %u: %.0f inputs, %.0f differ (%.0f by one unit in 64 bits)\n", name, cw, step, (double)r->n, (double)r->diff, (double)r->one);
   }
   free(r);
}

static void dump(FILE *o, const Fn *f, Res *r)
{
   int i;
   fprintf(o, "   first: args %08x %08x %08x  exc %x/%x eax %08x/%08x cw %04x/%04x regs %d/%d depth %d/%d", r->ci.a[0], r->ci.a[1], r->ci.a[2], r->o.exc,
      r->c.exc, r->o.eax, r->c.eax, r->o.env[0] & 0xffff, r->c.env[0] & 0xffff, r->o.regs_ok, r->c.regs_ok, depth_of(&r->o), depth_of(&r->c));
   if (f->ret == R_ST0) fprintf(o, "  st0 %04x:%08x%08x / %04x:%08x%08x", *(U16 *)(r->o.st0 + 8), *(U32 *)(r->o.st0 + 4), *(U32 *)r->o.st0,
      *(U16 *)(r->c.st0 + 8), *(U32 *)(r->c.st0 + 4), *(U32 *)r->c.st0);
   fprintf(o, "\n");
   for (i = 0; i < (int)strlen(f->args); i++) if (f->args[i] == 'p') {
      U32 *p = (U32 *)r->ci.a[i]; int w = (int)(p - arena), q;
      fprintf(o, "   arg%d @%d:", i, w); for (q = w; q < w + 13 && q < WORDS; q++) fprintf(o, " %08x", r->mi[q]); fprintf(o, "\n");
   }
   for (i = 0; i < WORDS; i++) if (r->mo[i] != r->mc[i]) fprintf(o, "   word %d: orig %08x C %08x\n", i, r->mo[i], r->mc[i]);
}

/* rdtsc (0F 31) becomes `call *%ebx` (FF D3): the trampoline keeps _rdtsc_hook there */
static int patch_rdtsc(char *fn)
{
   U8 *p = (U8 *)fn; int i, n = 0; DWORD old;
   VirtualProtect(fn, 128, PAGE_EXECUTE_READWRITE, &old);
   for (i = 0; i < 96; i++) if (p[i] == 0x0f && p[i + 1] == 0x31) { p[i] = 0xff; p[i + 1] = 0xd3; n++; break; }
   return n;
}

static void timer_test(FILE *o, U32 n, int *bad)
{
   static const Fn fp = { "gfx_push_time", o_gfx_push_time, gfx_push_time, "", 0, R_NONE };
   static const Fn fq = { "gfx_pop_time", o_gfx_pop_time, gfx_pop_time, "", 0, R_EDXEAX };
   static Res rp, rq;
   U32 i, cw; int level = 0, max = 0;
   if (patch_rdtsc(o_gfx_push_time) + patch_rdtsc(o_gfx_pop_time) + patch_rdtsc(gfx_push_time) + patch_rdtsc(gfx_pop_time) != 4) {
      fprintf(o, "rdtsc not found in one of the timer functions\n"); *bad += 1; return; }
   memset(&rp, 0, sizeof rp); memset(&rq, 0, sizeof rq);
   for (i = 0; i < 2 * n; i++) {
      Call k, a, b; int push = level == 0 ? rnd() % 16 != 0 : level >= 38 ? 0 : (i / 64) % 2 ? rnd() % 3 != 0 : rnd() % 3 == 0;
      const Fn *f = push ? &fp : &fq; Res *r = push ? &rp : &rq; U32 t = tick; int d;
      cw = i & 1 ? 0xf7f : 0x37f;
      memset(&k, 0, sizeof k); k.cw = cw; a = b = k;
      g_call = &a; trampoline(&a, f->o);
      tick = t;
      g_call = &b; trampoline(&b, f->c);
      if (push) ++level; else if (level) --level;
      if (level > max) max = level;
      r->n++;
      d = (!push && (a.eax != b.eax || a.edx != b.edx)) || !b.regs_ok || !a.regs_ok || (a.env[0] ^ b.env[0]) & 0xffff || depth_of(&b)
          || depth != o_timerVal[-1] || memcmp(stamps, o_timerVal + 3, 160) || memcmp(o_timerStore, timerStore, 8) || memcmp(o_timerVal, timerVal, 4);
      if (d) { if (!r->diff) { r->ci = k; r->o = a; r->c = b; } r->diff++; depth = o_timerVal[-1]; memcpy(stamps, o_timerVal + 3, 160); }
   }
   fprintf(o, "%-28s both words        n %9.0f  differ %.0f\n", fp.name, (double)rp.n, (double)rp.diff); if (rp.diff) { dump(o, &fp, &rp); ++*bad; }
   fprintf(o, "%-28s both words        n %9.0f  differ %.0f  (max depth %d)\n", fq.name, (double)rq.n, (double)rq.diff, max); if (rq.diff) { dump(o, &fq, &rq); ++*bad; }
}

/* ---- the 3D and bitmap modules: made objects, one call at a time ---- */
#define V 16                         /* words of a TransformedVertex */
static U32 *o_state(void) { return *(U32 **)(o_transform_project_prepare + 5); }     /* its first instruction reads the first cell */
static void set_state(const U32 *st) { memcpy(o_state(), st, 20); memcpy(ts_state, st, 20); }
static void report(FILE *o, const Fn *f, U32 cw, Res *r, int *bad)
{
   fprintf(o, "%-28s cw %04x  n %9.0f  differ %.0f", f->name, cw, (double)r->n, (double)r->diff);
   if (r->diff) fprintf(o, "  [mem %.0f reg %.0f cw %.0f stack %.0f]", (double)r->dmem, (double)r->dregs, (double)r->dcw, (double)r->dstack);
   fprintf(o, "\n");
   if (r->diff) { dump(o, f, r); ++*bad; }
   fflush(o);
}
static void setf(U32 *p, float v) { *p = f2u(v); }

/* matrices 24 (toc), 40 (tos), scale 56, centre 58, raw 60, vertex 64: 1 case in 2 a plausible camera, so that every
 * outcome of the clip test is common; else one kind of value everywhere */
static void camera(int kind)
{
   int j; float s = kind & 1 ? 1.0f : 8.0f;
   for (j = 0; j < WORDS; j++) arena[j] = val(kind < 8 ? 1 : kind == 15 ? 8 : kind == 14 ? (rnd() % 16 ? 1 : 5) : kind - 8);
   if (kind >= 8) return;
   setf(arena + 24 + 1 + 9, 0); setf(arena + 24 + 1 + 10, 2.0f + unitf() * 2.5f); setf(arena + 24 + 1 + 11, unitf());
   setf(arena + 40 + 1 + 11, 0.5f + unitf());
   for (j = 0; j < 3; j++) setf(arena + 60 + j, unitf() * s);
   setf(arena + 56, 320.0f); setf(arena + 57, -240.0f); setf(arena + 58, 320.0f); setf(arena + 59, 240.0f);
   if (kind == 6) arena[24 + 1 + 1] = arena[24 + 1 + 4] = arena[24 + 1 + 7] = arena[24 + 1 + 10] = rnd() & 0x80000000;     /* w = 0 */
   if (kind == 7) { arena[24 + 1 + 10] = 0; for (j = 1; j < 10; j++) arena[24 + j] = (arena[24 + j] & 0x807fffff) | (rnd() % 30 + 1) << 23; }  /* w denormal */
   if (kind >= 6 && rnd() & 1) memset(arena + 41, 0, 48);      /* x = y = z = 0: a w that is 0 only as a float then projects */
}

static void ts_test(FILE *o, U32 n, U32 seed, int *bad)
{
   static const Fn f[4] = { { "transform_project_prepare", o_transform_project_prepare, transform_project_prepare, "", 0, R_NONE },
      { "persp_transform_project", o_persp_transform_project, persp_transform_project, "pp", 0, R_EAX },
      { "ortho_transform_project", o_ortho_transform_project, ortho_transform_project, "pp", 0, R_EAX },
      { "clip_intersect", o_clip_intersect, clip_intersect, "ppp", 0, R_EAX } };
   static Res r; U32 i, cw, st[5], hist[16], j; int which;
   for (which = 0; which < 4; which++) for (cw = 0x37f; cw <= 0xf7f; cw += 0xc00) {
      memset(hist, 0, sizeof hist);
      memset(&r, 0, sizeof r);
      rs = 88172645463325252ull + seed * 1000003ull + 7000 + which * 2;
      for (i = 0; i < n; i++) {
         Call k;
         memset(&k, 0, sizeof k);
         k.cw = cw;
         if (which == 0) {                          /* the five cells are the result: the two sets must start different */
            U32 *os = o_state();
            for (j = 0; j < 5; j++) { os[j] = rnd(); ts_state[j] = ~os[j]; k.a[j < 3 ? j : 0] = 0; }
            for (j = 0; j < 3; j++) k.a[j] = rnd() & 7 ? rnd() : val(5);
            for (j = 0; j < 5; j++) k.more[j] = rnd() & 7 ? rnd() : val(5);
            compare(&f[0], &k, &r);
            if (memcmp(os, ts_state, 20) && !r.diff++) { r.ci = k; memcpy(r.mo, os, 20); memcpy(r.mc, ts_state, 20); }
            continue;
         }
         if (i % 2 == 0) {
            for (j = 0; j < 4; j++) pool[j] = f2u((1.0f + unitf() * 0.5f) * (float)(1u << (rnd() % 24)));
            camera(rnd() % 16);
         }
         st[0] = (U32)(arena + 24); st[1] = (U32)(arena + 40); st[2] = (U32)(arena + 56); st[3] = (U32)(arena + 58);
         st[4] = rnd() & 3 ? f2u(0.5f + unitf() * 0.4f) : rnd() & 1 ? f2u(unitf() * 1e-30f) : val(rnd() & 7);
         if (which < 3) {
            if (which == 2 && rnd() & 7) st[4] = f2u(0.7f + unitf() * 0.6f);
            k.a[0] = (U32)(arena + 60); k.a[1] = (U32)(arena + 64);
            if (rnd() % 8 == 0) k.a[rnd() & 1] = (U32)(arena + rnd() % (WORDS - V));       /* overlaps, matrices included */
         } else {
            U32 *a = arena + V * (rnd() % 5), *b = arena + V * (rnd() % 5);
            U32 *d = arena + (rnd() & 7 ? 80 : rnd() & 1 ? V * (rnd() % 5) : rnd() % (WORDS - V));
            if (rnd() & 3) { st[2] = (U32)(arena + 76); st[3] = (U32)(arena + 78); }
            if (rnd() & 1) { a[7] &= 0x7fffffff; b[7] &= 0x7fffffff; }                       /* w >= 0, as from a camera */
            k.a[0] = (U32)a; k.a[1] = (U32)b; k.a[2] = (U32)d;
            k.more[0] = rnd() & 3 ? f2u(unitf()) : val(rnd() & 7);
            k.more[1] = rnd() & 7 ? rnd() & 7 : rnd(); k.more[2] = rnd() % 7; k.more[3] = rnd(); k.more[4] = rnd();
         }
         set_state(st);
         { U64 d0 = r.diff; compare(&f[which], &k, &r);
           if (memcmp(o_state(), ts_state, 20) && r.diff == d0) ++r.diff; }
         for (j = 0; j < 15 && !(ret_o >> j & 1); j++) ;
         ++hist[j];
      }
      report(o, &f[which], cw, &r, bad);
      if (which) fprintf(o, "   outcomes: near %u far %u left %u right %u top %u bottom %u projected %u\n", hist[0], hist[1], hist[3], hist[4], hist[5], hist[6], hist[13]);
   }
}

/* bitmaps: guarded buffers, both versions on a copy of the same bytes */
#define BUF (1 << 20)
static U8 *big[3];                   /* original's, C's, the start */
static int big_call(const Fn *f, Call *k, Res *r, U32 used, int np)
{
   Call o = *k, c = *k; int j, d;
   for (j = 0; j < 3; j++) if (np >> j & 1) { o.a[j] += (U32)big[0]; c.a[j] += (U32)big[1]; }
   memcpy(big[0], big[2], used); memcpy(big[1], big[2], used);
   g_call = &o; trampoline(&o, f->o);
   g_call = &c; trampoline(&c, f->c);
   r->n++;
   d = memcmp(big[0], big[1], used) != 0;
   r->dmem += d;
   if ((o.env[0] ^ c.env[0]) & 0xffff) { r->dcw++; d = 1; }
   if (depth_of(&o) || depth_of(&c)) { r->dstack++; d = 1; }
   if (!o.regs_ok || !c.regs_ok) { r->dregs++; d = 1; }
   if (d && !r->diff++) { r->ci = *k; r->o = o; r->c = c; }
   return d;
}
static void bitmap_test(FILE *o, U32 n, U32 seed, int *bad)
{
   static const Fn fi = { "gfxBitmapInvert", o_gfxBitmapInvert, gfxBitmapInvert, "", 0, R_NONE };
   static const Fn fm = { "MipBlt", o_MipBlt, MipBlt, "", 0, R_NONE };
   static Res r; U32 i, cw, j; int level, fl;
   for (j = 0; j < 3; j++) big[j] = VirtualAlloc(0, BUF + 65536, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
   for (cw = 0x37f; cw <= 0xf7f; cw += 0xc00) {
      memset(&r, 0, sizeof r);
      rs = 88172645463325252ull + seed * 1000003ull + 9000;
      for (j = 0; j < (BUF + 65536) / 4; j++) ((U32 *)big[2])[j] = rnd();
      for (i = 0; i < n; i++) {                     /* first every width 1..260 by height 1..66, 8 and 24 bit, then random ones */
         U32 h, stride, at; Call k;
         memset(&k, 0, sizeof k); k.cw = cw;
         if (i < 260 * 66 * 2) { h = 1 + i / 2 % 66; stride = ((1 + i / 132) * (i & 1 ? 3 : 1) + 3) & ~3; }
         else if (i % 4096 == 0) { h = 1 + rnd() % 256; stride = 4 * (1 + rnd() % 768); }     /* up to 1024 x 256 at 24 bit */
         else { h = 1 + rnd() % 12; stride = 4 + rnd() % 61; if (rnd() & 7) stride &= ~3; }   /* 1 in 8 no whole dwords */
         at = 64 + rnd() % 8;
         ((U32 *)big[2])[rnd() % 256] = rnd();
         k.a[0] = at; k.a[1] = at + (h - 1) * stride; k.a[2] = stride;
         if (rnd() % 16 == 0) k.a[1] = at + rnd() % 200;                                      /* rows that overlap */
         big_call(&fi, &k, &r, at + h * stride + 512, 3);
      }
      report(o, &fi, cw, &r, bad);
      memset(&r, 0, sizeof r);
      for (i = 0; i < n; i++) {                     /* grdMipMake.cpp's eight placements, and arbitrary steps */
         U32 w, stride, src = 4096; S32 s = 0, inc = 1, adj = 0; Call k;
         memset(&k, 0, sizeof k); k.cw = cw;
         level = i < 4096 ? i / 8 % 9 : rnd() % 4096 == 0 ? rnd() % 9 : rnd() % 5;            /* 1 .. 256 pixels; 1 is never called */
         w = level ? 1u << level : 2; fl = i & 7;
         if (rnd() % 16 == 0 && level < 5) w = 2 + rnd() % 30;                                /* sizes that are no power of two */
         switch (fl) {
         case 1: s = w - 1; inc = -1; adj = 2 * w; break;
         case 2: s = w * w - w; adj = -2 * (S32)w; break;
         case 3: s = w * w - w; inc = -(S32)w; adj = w * w + 1; break;
         case 4: s = w * w - 1; inc = -1; break;
         case 5: s = w * w - 1; inc = -(S32)w; adj = w * w - 1; break;
         case 6: inc = w; adj = -(S32)(w * w - 1); break;
         case 7: s = w - 1; inc = w; adj = -(S32)(w * w + 1); break;
         }
         stride = w * (1 + rnd() % (w < 64 ? 4 : 1)) + (rnd() % 4 == 0 ? rnd() % 9 : 0);
         ((U32 *)big[2])[rnd() % 256] = rnd();
         k.a[0] = src + s; k.a[1] = inc; k.a[2] = src + w * w + 256 + rnd() % 8;
         if (rnd() % 16 == 0) k.a[2] = src + rnd() % (w * w);                                 /* on top of the source */
         k.more[0] = w >> 2; k.more[1] = w; k.more[2] = adj; k.more[3] = stride - w;
         if (rnd() % 16 == 0 && w <= 32) { k.a[0] = 8192; k.a[1] = (S32)(rnd() % 11) - 5; k.more[2] = (S32)(rnd() % 101) - 50; }
         big_call(&fm, &k, &r, w <= 32 ? 16384 : src + w * w + 1024 + w * (stride + 8), 5);
      }
      report(o, &fm, cw, &r, bad);
   }
}

/* ticks for the functions with more than three arguments: 8 stack arguments */
static void speed8(FILE *o, const char *name, char *fo, char *fc, U32 *arg, U32 n)
{
   U64 best[2] = { ~0ull, ~0ull }; int t, v; U32 lo, hi;
   for (t = 0; t < 400; t++) for (v = 0; v < 2; v++) {
      U64 a, b; U32 m = n; char *fn = v ? fc : fo;
      __asm__ volatile("lfence\n rdtsc" : "=a"(lo), "=d"(hi)); a = (U64)hi << 32 | lo;
      __asm__ volatile("1: pushl 28(%%esi)\n pushl 24(%%esi)\n pushl 20(%%esi)\n pushl 16(%%esi)\n pushl 12(%%esi)\n pushl 8(%%esi)\n pushl 4(%%esi)\n"
         " pushl 0(%%esi)\n call *%%edi\n addl $32,%%esp\n decl %%ebx\n jnz 1b\n" : "+b"(m) : "S"(arg), "D"(fn) : "eax", "ecx", "edx", "memory", "cc");
      __asm__ volatile("lfence\n rdtsc" : "=a"(lo), "=d"(hi)); b = (U64)hi << 32 | lo;
      if (b - a < best[v]) best[v] = b - a;
   }
   fprintf(o, "speed %-28s orig %6.1f  C %6.1f  ticks per call (call included)  C/orig %.2f\n", name, (double)best[0] / n, (double)best[1] / n,
      (double)best[1] / best[0]);
}
static void speed_more(FILE *o)
{
   U32 st[5], a[8]; int j; static const U32 pt[] = { 0, 0x3f800000, 0 };
   U32 *p = arena, *q = arena + 16;
   static U8 pic[1 << 18];
   for (j = 0; j < WORDS; j++) setf(arena + j, unitf());
   memcpy(arena + 60, pt, 12);
   setf(arena + 40 + 1 + 9, 0.3f); setf(arena + 40 + 1 + 10, 0.2f); setf(arena + 40 + 1 + 11, 1.5f);
   for (j = 0; j < 9; j++) { setf(arena + 24 + 1 + j, j % 4 ? 0 : 1); setf(arena + 40 + 1 + j, j % 4 ? 0 : 1); }
   setf(arena + 24 + 1 + 9, 0); setf(arena + 24 + 1 + 10, 4); setf(arena + 24 + 1 + 11, 0);
   st[0] = (U32)(arena + 24); st[1] = (U32)(arena + 40); st[2] = (U32)(arena + 56); st[3] = (U32)(arena + 58); st[4] = 0x3f800000;
   set_state(st);
   memset(a, 0, sizeof a); a[0] = (U32)(arena + 60); a[1] = (U32)(arena + 64);
   speed8(o, "persp_transform_project", o_persp_transform_project, persp_transform_project, a, 200);
   fprintf(o, "   outcome %x\n", arena[64]);
   st[4] = 0x40800000; set_state(st);              /* w = 4 */
   speed8(o, "ortho_transform_project", o_ortho_transform_project, ortho_transform_project, a, 200);
   fprintf(o, "   outcome %x\n", arena[64]);
   memset(a, 0, sizeof a);
   setf(p + 4, 0.1f); setf(p + 5, 0.2f); setf(p + 6, -0.5f); setf(p + 7, 2); setf(q + 4, 0.3f); setf(q + 5, -0.2f); setf(q + 6, 1); setf(q + 7, 3);
   a[0] = (U32)p; a[1] = (U32)q; a[2] = (U32)(arena + 80); a[4] = 3;
   speed8(o, "clip_intersect (near)", o_clip_intersect, clip_intersect, a, 200);
   fprintf(o, "   outcome %x\n", arena[80]);
   a[5] = 4;
   speed8(o, "clip_intersect (right)", o_clip_intersect, clip_intersect, a, 200);
   fprintf(o, "   outcome %x\n", arena[80]);
   a[0] = (U32)pic; a[1] = (U32)pic + 255 * 256; a[2] = 256;
   speed8(o, "gfxBitmapInvert 256 x 256", o_gfxBitmapInvert, gfxBitmapInvert, a, 2);
   a[0] = (U32)pic; a[1] = 1; a[2] = (U32)pic + 65536; a[3] = 16; a[4] = 64; a[5] = 0; a[6] = 192;
   speed8(o, "MipBlt 64 x 64", o_MipBlt, MipBlt, a, 8);
}

static void speed(FILE *o)
{
   int i, j, t, v; Call k;
   for (i = 0; i < NF; i++) {
      const Fn *f = &fns[i]; U64 best[2] = { ~0ull, ~0ull };
      memset(&k, 0, sizeof k);
      for (j = 0; j < WORDS; j++) arena[j] = val(strstr(f->name, "Sign") ? 7 : 1);
      for (j = 0; j < 3; j++) k.a[j] = f->args[j] == 'p' ? (U32)(arena + 24 * j) : f->args[0] == 'f' ? f2u(1.7f + j) : f->args[j] == 'w' ? 0xf7f : 123456 + 7777 * j;
      if (!strcmp(f->name, "m_RMat3F_set")) { k.a[1] = (U32)arena; k.a[0] = (U32)(arena + 24); }
      if (!strcmp(f->name, "m_QuatF_set")) { k.a[1] = (U32)arena; k.a[0] = (U32)(arena + 24); }
      __asm__ volatile("fninit\n fldcw %0" : : "m"(*(U16 *)(U32[]){0xf7f}));
      for (t = 0; t < 400; t++) for (v = 0; v < 2; v++) {
         char *fn = v ? f->c : f->o; U64 a, b; U32 n = 200, lo, hi;
         if (!strcmp(f->name, "m_Point3F_normalizef")) for (j = 0; j < 3; j++) arena[j] = f2u(0.5f + j);
         __asm__ volatile("lfence\n rdtsc" : "=a"(lo), "=d"(hi)); a = (U64)hi << 32 | lo;
         __asm__ volatile(
            "1: pushl 8(%%esi)\n pushl 4(%%esi)\n pushl 0(%%esi)\n movl 0(%%esi),%%eax\n movl 4(%%esi),%%edx\n movl 8(%%esi),%%ecx\n call *%%edi\n addl $12,%%esp\n"
            " testl $1,12(%%esi)\n jz 2f\n fstp %%st(0)\n 2: decl %%ebx\n jnz 1b\n"
            : "+b"(n) : "S"((k.cw = f->ret == R_ST0, &k)), "D"(fn) : "eax", "ecx", "edx", "memory", "cc");
         __asm__ volatile("lfence\n rdtsc" : "=a"(lo), "=d"(hi)); b = (U64)hi << 32 | lo;
         if (b - a < best[v]) best[v] = b - a;
      }
      fprintf(o, "speed %-28s orig %6.1f  C %6.1f  ticks per call (call included)  C/orig %.2f\n", f->name, best[0] / 200.0, best[1] / 200.0, (double)best[1] / best[0]);
   }
}

int main(int argc, char **argv)
{
   FILE *o = fopen(argv[1], "w"); int i, bad = 0; U32 n, cw, seed;
   static Res r;
   if (!o || argc < 3) return 2;
   AddVectoredExceptionHandler(1, veh);
   rs = 88172645463325252ull;
   if (!strcmp(argv[2], "speed")) { speed(o); speed_more(o); fclose(o); return 0; }
   n = strtoul(argv[2], 0, 0); seed = argc > 3 ? strtoul(argv[3], 0, 0) : 1;
   for (i = 0; i < NF; i++) for (cw = 0x37f; cw <= 0xf7f; cw += 0xc00) {
      rs = 88172645463325252ull + seed * 1000003ull + i * 2;
      fuzz(&fns[i], n, cw, &r);
      fprintf(o, "%-28s cw %04x  n %9.0f  differ %.0f", fns[i].name, cw, (double)r.n, (double)r.diff);
      if (r.faults) fprintf(o, "  (divide errors %.0f)", (double)r.faults);
      if (r.diff) fprintf(o, "  [exc %.0f mem %.0f st0 %.0f (%.0f by 1, max %.0f) reg %.0f cw %.0f stack %.0f]", (double)r.dexc, (double)r.dmem, (double)r.dst0, (double)r.one, r.maxulp, (double)r.dregs, (double)r.dcw, (double)r.dstack);
      fprintf(o, "\n");
      if (r.diff) { dump(o, &fns[i], &r); if (cw == 0x37f || !r.bad) ++bad; }
      fflush(o);
   }
   timer_test(o, n, &bad);
   bitmap_test(o, n, seed, &bad);
   ts_test(o, n, seed, &bad);
   { U16 *volatile a = plain, *volatile b = costab; i = memcmp(costab, o_costab, sizeof o_costab) || a != b; } bad += i;
   fprintf(o, "%-28s 1025 words, %s\n", "costab (both names)", i ? "differ 1" : "differ 0");
#define K(n) i = n != o_##n; bad += i; fprintf(o, "%-28s %08x, differ %d\n", #n, n, i);
   K(RealF_One) K(RealF_Half) K(RealF_Zero) K(RealF_Pi) K(RealF_2Pi)
   if (argc > 4) {
      U32 st = strtoul(argv[4], 0, 0);
      exhaust(o, "m_sqrt_", st); exhaust(o, "m_log2_RealF", st); exhaust(o, "m_AngleF_reduce", st); exhaust(o, "m_AngleF_sincos", st);
      exhaust(o, "m_invsqrtf_RealF", st); exhaust(o, "m_pow2f_RealF", st); exhaust(o, "m_sqrt_RealF", st);
   }
   fprintf(o, "functions and data with a difference: %d\n", bad);
   fclose(o);
   return bad != 0;
}
