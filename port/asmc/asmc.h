/* asmc.h - shared types of port/asmc: the C versions of the Borland/TASM objects of the 1.004 link (notes/ASM_TO_C.md).
 *
 * New C written from the objects' disassembly; the original asm is Dynamix's (Darkstar Ml, Core, Dgfx).
 * These files declare their own prototypes and do not include the game's headers on purpose: the originals return
 * float results in ST(0) with all 64 bits of precision, which the headers call `float`; `long double` (X) is the C type
 * that returns the same register unrounded.  Callers built from the headers read ST(0) either way.
 * X stands for "x87 register": every product and sum below is made at 64-bit precision and rounded once, at the store.
 * Built by build.py with the exe's code-generation flags plus -fno-math-errno (sqrtl becomes one fsqrt).
 */
#ifndef ASMC_H
#define ASMC_H
typedef unsigned char U8;
typedef unsigned short U16;
typedef signed int S32;
typedef unsigned int U32;
typedef signed long long S64;
typedef unsigned long long U64;
typedef long double X;
#define REG __attribute__((regparm(3)))   /* Borland __fastcall: eax, edx, ecx (port/notes/OMF2COFF.md) */

static __inline__ U32 f2u(float f) { U32 u; __builtin_memcpy(&u, &f, 4); return u; }
static __inline__ float u2f(U32 u) { float f; __builtin_memcpy(&f, &u, 4); return f; }
/* a product as the original makes it: a loaded, then multiplied by b in memory.  The order only shows when b is a
 * signalling NaN (an fld makes it quiet, an fmul from memory does not, and the CPU picks another payload).  The volatile
 * reads keep clang from loading b once for two products. */
#define PROD(a, b) ((X)*(const volatile float *)&(a) * *(const volatile float *)&(b))
/* round to integer in the current rounding mode; out of range and NaN give 0x80000000 on x87 */
static __inline__ S32 rint32(X v) { return (S32)__builtin_lrintl(v); }
extern void sincosl(X, X *s, X *c);        /* MinGW runtime: one fsincos below 2^63 */
/* fsincos changes nothing (C2 = 1) when 2^63 <= |x| < infinity.  From the exponent bits: an x87 compare costs more. */
static __inline__ int trig_exp(U32 e, U32 first, U32 inf) { return e >= first && e != inf; }
static __inline__ int trig_range_f(float v) { return trig_exp(f2u(v) >> 23 & 0xff, 127 + 63, 0xff); }
static __inline__ int trig_range_half(float v) { return trig_exp(f2u(v) >> 23 & 0xff, 127 + 64, 0xff); }   /* v / 2 */
static __inline__ int trig_range_d(double v) { U32 w[2]; __builtin_memcpy(w, &v, 8); return trig_exp(w[1] >> 20 & 0x7ff, 1023 + 63, 0x7ff); }
#endif
