/* borland_float.c - see borland_float.h and port/notes/FLOAT_RTL.md.  Built only for the clang/MinGW port.
 *
 * Written for the port after the algorithms of the BC5 RTL (SCANTOD.C, _POW10.C, QMUL10.ASM, FUILDQ/FUISTQ.ASM,
 * LDTRUNC.C, STRTOD.C, ATOL.C, SCANNER.C, SCN2I64.C, VPRINTER.C, REALCVT.C, XCVT.C and the math .ASM files): the same
 * arithmetic in the same order, so that the x87 control word acts on it as it does in 1.004.  All long double
 * arithmetic below is x87 80-bit (clang, i686): it follows the precision and rounding fields of the control word. */
#include "borland_float.h"
/* this file calls the real ucrt functions */
#undef atof
#undef strtod
#undef atol
#undef atoi
#undef sscanf
#undef vsscanf
#undef fscanf
#undef vfscanf
#undef sprintf
#undef vsprintf
#undef _snprintf
#undef snprintf
#undef _vsnprintf
#undef vsnprintf
#undef fprintf
#undef vfprintf
#undef printf
#undef vprintf
#undef sin
#undef cos
#undef tan
#undef atan
#undef atan2
#undef acos
#undef asin
#undef sqrt
#undef fmod
#undef pow
#undef exp
#undef log
#undef floor
#undef ceil
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <io.h>
#include <fcntl.h>

typedef unsigned long long bf_u64;
typedef long long bf_i64;
typedef union { long double ld; struct { bf_u64 m; unsigned short se; } p; } BfLD;

/* ---------------------------------------------------------------------------------------------- math errors -- */
void (__cdecl *port_matherr_report)(const char *text) = 0;
void (__cdecl *port_matherr_log)(int why, const char *fun, double arg1, double arg2, double retval) = 0;   /* stable build */

double __cdecl port_matherr(int why, const char *fun, double *arg1, double *arg2, double retval);
double __cdecl port_matherr(int why, const char *fun, double *arg1, double *arg2, double retval)
{
   static const char *const whyName[] = { "DOMAIN", "SING", "OVERFLOW", "UNDERFLOW", "TLOSS", "PLOSS" };
   if (why == 4) return 0.0;          /* default _matherr: underflow flushed to 0, no message */
   if (why == 5) return retval;       /* total loss of significance: ignored */
   errno = (why == 2 || why == 3 || why == 4) ? ERANGE : EDOM;
   if (port_matherr_log)              /* stable build: the game's logger, never a box */
      port_matherr_log(why, fun, arg1 ? *arg1 : 0.0, arg2 ? *arg2 : 0.0, retval);
   else if (port_matherr_report) {
      char msg[80];
      snprintf(msg, sizeof msg, "%s: %s error", fun, (why >= 1 && why <= 6) ? whyName[why - 1] : "?");
      port_matherr_report(msg);
   }
   return retval;
}

#include "borland_float_x87.inc"

/* ------------------------------------------------------------------------------------------- x87 helpers -- */
static unsigned short bf_getcw(void) { unsigned short cw; __asm__ __volatile__("fnstcw %0" : "=m"(cw) : : "memory"); return cw; }
static void bf_setcw(unsigned short cw) { __asm__ __volatile__("fldcw %0" : : "m"(cw) : "memory"); }

/* _fuildq: unsigned 64-bit integer to long double (fild, or the mantissa with exponent 63 when the top bit is set) */
static long double bf_fuildq(bf_u64 m)
{
   BfLD r;
   if (m >> 63) { r.p.m = m; r.p.se = 0x403E; return r.ld; }
   return (long double)(bf_i64)m;
}

/* _fuistq: long double to unsigned 64-bit integer by fistp (current rounding), mantissa copy for 2^63 <= v < 2^64 */
static bf_u64 bf_fuistq(long double v)
{
   BfLD x; bf_i64 q;
   x.ld = v;
   if (x.p.se == 0x403E) return x.p.m;
   __asm__ __volatile__("fistpll %0" : "=m"(q) : "t"(v) : "st");
   return (bf_u64)q;
}

/* _pow10: 10^p from a table of 10^0..10^7 and 10^8 .. 10^4096 */
static const long double bf_e0to7[8] = { 1.0L, 1e1L, 1e2L, 1e3L, 1e4L, 1e5L, 1e6L, 1e7L };
static const BfLD bf_eBig[11] = {
   { .p = { 0xBEBC200000000000ULL, 0x4019 } },   /* 1e8 (exact) */
   { .p = { 0x8E1BC9BF04000000ULL, 0x4034 } },   /* 1e16 (exact) */
   { .p = { 0x9DC5ADA82B70B59EULL, 0x4069 } },
   { .p = { 0xC2781F49FFCFA6D5ULL, 0x40D3 } },
   { .p = { 0x93BA47C980E98CE0ULL, 0x41A8 } },
   { .p = { 0xAA7EEBFB9DF9DE8EULL, 0x4351 } },
   { .p = { 0xE319A0AEA60E91C7ULL, 0x46A3 } },
   { .p = { 0xC976758681750C17ULL, 0x4D48 } },
   { .p = { 0x9E8B3B5DC53D5DE5ULL, 0x5A92 } },
   { .p = { 0xC46052028A20979BULL, 0x7525 } },
   { .p = { 0x8000000000000000ULL, 0x7FFF } },   /* infinity */
};
static long double bf_pow10(int p)
{
   int e, i;
   long double r;
   if (p < -4932) return 0.0L;
   if (p > 4932) return bf_eBig[10].ld;
   if (p == 0) return 1.0L;
   e = p < 0 ? -p : p;
   r = bf_e0to7[e & 7];
   e >>= 3;
   for (i = 0; e != 0 && i < 10; i++, e >>= 1)
      if (e & 1) r *= bf_eBig[i].ld;
   if (p < 0) return 1.0L / r;
   return r;
}

/* ------------------------------------------------------------------------------------------- text -> number -- */
/* Two character sources, as in the RTL: strtod's Get reads a signed char (a byte >= 0x80 comes back negative, 0xFF as
   EOF); sscanf's Get reads an unsigned char.  The scanner keeps the character in a char variable where it scans
   literals, %s, %c and %[ (bf_getc below), so there the byte 0xFF reads as EOF too; %d and %f see 255 (measured).  Both return -1 for the terminating 0 and step past it. */
/* A third source, fscanf's (FSCANF.C/VFSCANF.C: _scanner over fgetc and ungetc): fp set.  fgetc gives 0..255 (a 0 byte
   is a character, not the end) or EOF; in text mode Borland's __read (__READ.C) drops EVERY carriage return (ucrt's text
   mode only the CR of a CR LF, so the rest are skipped here) and stops at ^Z (ucrt does too).  UnGet is ungetc of the
   character the scanner holds: a byte 0xFF read into the scanner's char variable is -1, ungetc(EOF) does nothing, so that
   byte is consumed; ssEOF's UnGet(EOF) does nothing either (UNGETC.C). */
typedef struct { const char *p; int uns; FILE *fp; int text; int last; } BfSrc;
static int bf_get(BfSrc *s)
{
   int c;
   if (s->fp) {
      do c = fgetc(s->fp); while (c == '\r' && s->text);
      return s->last = c;
   }
   c = s->uns ? (int)(unsigned char)*s->p++ : (int)(signed char)*s->p++;
   return c == 0 ? -1 : c;
}
static void bf_unget(BfSrc *s)
{
   if (!s->fp) { --s->p; return; }
   if (s->last != -1) ungetc(s->last, s->fp);
}
static int bf_getc(BfSrc *s) { int c = bf_get(s); if (c == 0xFF) c = s->last = -1; return c; }
static int bf_isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }

static void bf_scantod(long double *valueP, BfSrc *src, int width, int *countP, int *statusP)
{
   int decimals = 0x8000, digits = -2, maxdigits = 19, exponent;
   char sign = 0, firstDigit = 1, sawSign = 0, expSign = 0, expOflow = 0;
   int ct = 0, status = 1, ch;
   bf_u64 m = 0;
   long double frac = 0.0L;
   BfLD special;

   for (;;) {
      ct++;
      if ((ch = bf_get(src)) == -1) { status = -1; goto noResult; }
      if ((ch & 0x80) != 0 || !bf_isspace(ch)) break;
   }
   if (--width < 0) goto fractionLimited;
   if (ch == '+') sawSign = 1;
   else if (ch == '-') sign = sawSign = 1;
   else goto gotChar;
   for (;;) {
      if (--width < 0) goto fractionLimited;
      ct++;
      ch = bf_get(src);
gotChar:
      if (firstDigit == 1 && sawSign != 0) {
         if (ch == 'I') goto possibleINF;
         else if (ch == 'N') goto possibleNAN;
      }
      firstDigit = 0;
      if (ch == '.') {
         if (decimals != 0x8000) break;
         decimals = digits > 0 ? digits : 0;
         continue;
      }
      if (ch < '0' || ch > '9') break;
      ch -= '0';
      if (++digits <= 0) {
         m = (m & ~0xFFFFULL) | (unsigned)ch;
         if (ch != 0) digits = 1;
         else { digits = -1; if (decimals != 0x8000) decimals--; }
         continue;
      }
      if (digits <= 9)
         m = (m & 0xFFFFFFFF00000000ULL) | (unsigned)((unsigned)m * 10u + (unsigned)ch);
      else if (digits <= maxdigits) {          /* _qmul10 */
         bf_u64 lo = (bf_u64)(unsigned)m * 10u + (unsigned)ch;
         bf_u64 hi = (m >> 32) * 10u + (lo >> 32);
         if ((hi >> 32) != 0) maxdigits = digits - 1;
         else m = (hi << 32) | (unsigned)lo;
      }
      continue;
fractionLimited:
      ch = 'e';
      break;
   }
   if (digits == -2) goto noDigitSeen;
   if (decimals == 0x8000) decimals = digits;
   exponent = 0;
   if (ch == 'e' || ch == 'E') {
      int signStage = 1;
      for (;;) {
         if (--width < 0) goto exponentLimited;
         ct++;
         ch = bf_get(src);
         if (signStage) {
            signStage = 0;
            if (ch == '-') { expSign = 1; continue; }
            else if (ch == '+') continue;
         }
         if (ch < '0' || ch > '9') break;
         if ((exponent = (int)((unsigned)exponent * 10u + (unsigned)(ch - '0'))) > 4932) expOflow = 1;
      }
   }
   bf_unget(src);
   ct--;
exponentLimited:
   if (expSign) { exponent = -exponent; expOflow = -expOflow; }
   if (digits < 0) { frac = 0.0L; goto end; }
   if (expOflow) {
      if (expOflow == 1) { special.p.m = ~0ULL; special.p.se = 0x7FFE; frac = special.ld; }
      else frac = 0.0L;
      status = 2;
      goto end;
   }
   exponent += decimals - (digits > maxdigits ? maxdigits : digits);
   frac = bf_fuildq(m);
   if (exponent != 0) {
      long double e = bf_pow10(exponent > 0 ? exponent : -exponent);
      if (exponent < 0) frac = frac / e;
      else frac = frac * e;
   }
end:
   if (sign) frac = -frac;
exitNow:
   *countP += ct;
   *statusP = status;
   *valueP = frac;
   return;
noDigitSeen:
   status = 0;
noResult:
   if (width >= 0) { bf_unget(src); ct--; }
   frac = 0.0L;
   goto end;
possibleINF:
   ct++; ch = bf_get(src);
   if (--width < 0 || ch != 'N') goto noDigitSeen;
   ct++; ch = bf_get(src);
   if (--width < 0 || ch != 'F') goto noDigitSeen;
   special.p.m = 0x8000000000000000ULL; special.p.se = sign ? 0xFFFF : 0x7FFF;
   frac = special.ld;
   goto exitNow;
possibleNAN:
   ct++; ch = bf_get(src);
   if (--width < 0 || ch != 'A') goto noDigitSeen;
   ct++; ch = bf_get(src);
   if (--width < 0 || ch != 'N') goto noDigitSeen;
   special.p.m = 0xC000000000000001ULL; special.p.se = sign ? 0xFFFF : 0x7FFF;
   frac = special.ld;
   goto exitNow;
}

/* __ldtrunc: flag 0 float, 1 double.  The normal path returns x itself: Borland's `return (double)x` of a long double
   emits no store, so the caller gets the 80-bit value and rounds it when it stores. */
static long double bf_ldtrunc(int flag, long double x, double xhuge)
{
   BfLD v;
   unsigned short sign, exponent, maxexp, minexp;
   volatile double dv;
   volatile float fv;
   if (flag == 0) { maxexp = 0x407E; minexp = 0x3F6A; }
   else           { maxexp = 0x43FE; minexp = 0x3BCD; }
   v.ld = x;
   sign = v.p.se & 0x8000;
   exponent = v.p.se & 0x7FFF;
   if (exponent == 0x7FFF) return x;
   if (exponent > maxexp) { dv = xhuge; goto error; }
   if (exponent == maxexp) {
      unsigned short cw = bf_getcw();
      bf_setcw((unsigned short)((cw & ~0x0C00) | 0x0C00));
      if (flag == 0) { fv = (float)x; dv = fv; }
      else dv = (double)x;
      bf_setcw((unsigned short)((bf_getcw() & ~0x0C00) | (cw & 0x0C00)));
      return dv;
   }
   if (exponent == 0 && v.p.m == 0) return x;
   if (exponent < minexp) {
      dv = 0.0;
error:
      errno = ERANGE;
      return sign ? -dv : dv;
   }
   return x;
}

/* HUGE_VAL as the cw32mt linked into 1.004 has it: +infinity (measured: strtod("1e400") gives inf; HUGEVAL.C also
   holds a DBL_MAX variant, not the one in the library) */
static const union { unsigned short w[4]; double d; } bf_hugeDble = { { 0, 0, 0, 0x7FF0 } };

long double __cdecl port_strtod_ld(const char *s, char **rest);
long double __cdecl port_strtod_ld(const char *s, char **rest)
{
   int count = 0, status;
   long double r;
   BfSrc src; src.p = s; src.uns = 0; src.fp = 0;
   bf_scantod(&r, &src, 0x7FFF, &count, &status);
   if (status <= 0) src.p -= count;
   else if (status == 2) errno = ERANGE;
   if (rest) *rest = (char *)src.p;
   return bf_ldtrunc(1, r, bf_hugeDble.d);
}
long double __cdecl port_atof_ld(const char *s);
long double __cdecl port_atof_ld(const char *s) { return port_strtod_ld(s, 0); }
/* the header's double-returning names are these long double functions: same cdecl return in ST(0), not rounded */
__asm__(".globl _port_strtod\n.set _port_strtod, _port_strtod_ld\n.globl _port_atof\n.set _port_atof, _port_atof_ld\n");

long __cdecl port_atol(const char *s)
{
   char c; int neg; unsigned long r = 0;
   while (bf_isspace((unsigned char)(c = *s++)) && (signed char)c >= 0) ;
   if (c == '+' || c == '-') { neg = c == '-'; c = *s++; } else neg = 0;
   while (c >= '0' && c <= '9') { r = r * 10u + (unsigned long)(c - '0'); c = *s++; }
   return neg ? (long)(0u - r) : (long)r;
}
int __cdecl port_atoi(const char *s) { return (int)port_atol(s); }

/* ------------------------------------------------------------------------------------------------- sscanf -- */
static bf_i64 bf_scantoint64(BfSrc *src, int radix, int width, int *countP, int *statusP)
{
   char sign = 0; int ct = 0, status = 1, ch, ndigits = 0, stage = 0;   /* 0 space, 1 sign, 2 radix, 3 digits */
   bf_u64 result = 0;
   for (;;) {
      ct++;
      ch = bf_get(src);
      if (stage == 0) { if (ch >= 0 && ch < 128 && bf_isspace(ch)) continue; stage = 1; }
      if (--width < 0) break;
      if (stage == 1) { stage = 2; if (ch == '+' || ch == '-') { sign = ch == '-'; continue; } }
      if (stage == 2) {
         stage = 3;
         if (ch == '0') {
            ndigits = 1;
            if (radix == 0 || radix == 16) {
               ct++;
               ch = bf_get(src);
               if (--width < 0) break;
               if (ch == 'x' || ch == 'X') { radix = 16; continue; }
               else if (radix == 0) radix = 8;
            }
         }
         if (radix == 0) radix = 10;
         else if (radix < 1 || radix > 36) break;
      }
      if (stage == 3) {
         int digit; bf_u64 old;
         if (ch >= '0' && ch <= '9') digit = ch - '0';
         else if (ch >= 'a' && ch <= 'z') digit = ch - 'a' + 10;
         else if (ch >= 'A' && ch <= 'Z') digit = ch - 'A' + 10;
         else break;
         if (digit >= radix) break;
         ndigits++;
         old = result;
         result = result * (unsigned)radix + (unsigned)digit;
         if ((result - (unsigned)digit) / (unsigned)radix != old) {
            status = 2;
            result = sign ? (bf_u64)LLONG_MIN : (bf_u64)LLONG_MAX;
            break;
         }
      }
   }
   if (status != 2) {
      bf_unget(src); ct--;
      if (sign) result = (bf_u64)(bf_i64)-(int)result;   /* RTL: -(signed)result, an int cast */
   }
   if (ndigits == 0) status = ch == -1 ? -1 : 0;
   *statusP = status;
   *countP += ct;
   return (bf_i64)result;
}

enum { BF_SUP = 1, BF_HALF = 2, BF_LONG = 4, BF_LDBL = 8 };
static int bf_iswhite(int c) { return (c & 0x80) == 0 && bf_isspace(c); }

static int bf_vscan(BfSrc src, const char *fmt, va_list ap)
{
   int count = 0, charCt = 0, status, width, base, flags, a, b, exclude, nscanned;
   bf_i64 lRes;
   long double ldRes;
   unsigned char bits[32];
   char *cP = 0;
next:
   if ((b = (unsigned char)*fmt++) == 0) return count;
   if (b != '%' || '%' == (b = (unsigned char)*fmt++)) {
      charCt++;
      if ((a = bf_getc(&src)) == -1) goto eof;
      if (bf_iswhite(b)) {
         while (bf_iswhite(a)) { charCt++; if ((a = bf_getc(&src)) == -1) goto eof; }
         bf_unget(&src); charCt--;
      } else if (a != b) { bf_unget(&src); goto done; }
      goto next;
   }
   flags = 0; width = -1;
sw:
   switch (b) {
   case '*': flags |= BF_SUP; b = (unsigned char)*fmt++; goto sw;
   case 'h': flags |= BF_HALF; b = (unsigned char)*fmt++; goto sw;
   case 'l': flags |= BF_LONG; b = (unsigned char)*fmt++; goto sw;
   case 'L': flags |= BF_LDBL; b = (unsigned char)*fmt++; goto sw;
   case 'N': case 'F': b = (unsigned char)*fmt++; goto sw;           /* near/far pointer modifiers */
   case 'I':
      if (fmt[0] == '6' && fmt[1] == '4') { flags = BF_LDBL | (flags & ~(BF_LONG | BF_HALF)); fmt += 2; }
      else if (fmt[0] == '3' && fmt[1] == '2') { flags = BF_LONG | (flags & ~(BF_LDBL | BF_HALF)); fmt += 2; }
      else if (fmt[0] == '1' && fmt[1] == '6') { flags = BF_HALF | (flags & ~(BF_LDBL | BF_LONG)); fmt += 2; }
      else if (fmt[0] == '8') { flags &= ~(BF_LDBL | BF_LONG | BF_HALF); fmt += 1; }
      b = (unsigned char)*fmt++; goto sw;
   case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
      width = width < 0 ? b - '0' : 10 * width + b - '0'; b = (unsigned char)*fmt++; goto sw;
   case 'p':
      lRes = bf_scantoint64(&src, 16, 8, &charCt, &status);
      if (status <= 0) goto done;
      if (!(flags & BF_SUP)) { *va_arg(ap, long *) = (long)lRes; count++; }
      goto next;
   case 'd': case 'D': case 'u': case 'U': base = 10; goto sint;
   case 'o': case 'O': base = 8; goto sint;
   case 'x': case 'X': base = 16; goto sint;
   case 'i': base = 0; goto sint;
   case 'n': lRes = charCt; goto putint;
   case 'e': case 'E': case 'f': case 'g': case 'G': goto sfloat;
   case 's': case 'S': goto stoken;
   case 'c': case 'C': goto schar;
   case '[': goto sscanset;
   default: goto done;
   }
sint:
   lRes = bf_scantoint64(&src, base, width & 0x7FFF, &charCt, &status);
   if (status < 0) goto eof;
   else if (status == 0) goto done;
putint:
   if ('A' <= b && b <= 'Z' && b != 'X') flags |= BF_LONG;
   if (!(flags & BF_SUP)) {
      if (flags & BF_LDBL) *va_arg(ap, bf_i64 *) = lRes;
      else if (flags & BF_LONG) *va_arg(ap, long *) = (long)lRes;
      else if (flags & BF_HALF) *va_arg(ap, short *) = (short)lRes;
      else *va_arg(ap, int *) = (int)lRes;
      if (b != 'n') count++;
   }
   goto next;
sfloat:
   bf_scantod(&ldRes, &src, width & 0x7FFF, &charCt, &status);
   if (status < 0) goto eof;
   else if (status == 0) goto done;
   if (!(flags & BF_SUP)) {
      void *p = va_arg(ap, void *);
      if (flags & BF_LONG) *(double *)p = (double)bf_ldtrunc(1, ldRes, bf_hugeDble.d);
      else if (flags & BF_LDBL) memcpy(p, &ldRes, 10);                /* Borland long double: 10 bytes */
      else *(float *)p = (float)bf_ldtrunc(0, ldRes, (double)bf_eBig[10].ld);
      count++;
   }
   goto next;
stoken:   /* SCANNER.C ssTOKEN: the field is counted only after the leading white space, so EOF there returns -1 */
   do { charCt++; if ((a = bf_getc(&src)) == -1) goto eof; } while (bf_iswhite(a));
   if (!(flags & BF_SUP)) { cP = va_arg(ap, char *); count++; }
   if (width == -1) width = 0x7FFF;
   do {
      if (!(flags & BF_SUP)) *cP++ = (char)a;
      ++charCt;
      a = bf_getc(&src);
   } while (a != -1 && a != 0 && !bf_iswhite(a) && --width > 0);
   bf_unget(&src); --charCt;
   if (!(flags & BF_SUP)) *cP = 0;
   goto next;
schar:
   if (!(flags & BF_SUP)) cP = va_arg(ap, char *);
   if (width < 0) width = 1;
   if (width) {
      do {
         charCt++;
         if ((a = bf_getc(&src)) == -1) goto eof;
         if (!(flags & BF_SUP)) *cP++ = (char)a;
      } while (--width > 0);
   }
   if (!(flags & BF_SUP)) count++;
   goto next;
sscanset:
   memset(bits, 0, sizeof bits);
   exclude = 0;
   if ('^' == (a = (unsigned char)*fmt++)) { exclude = 1; a = (unsigned char)*fmt++; }
   for (;;) {
      b = a;
      if (a == 0) goto done;
      bits[(a >> 3) & 0x1F] |= (unsigned char)(1 << (a & 7));
      if (']' == (a = (unsigned char)*fmt++)) break;
      if ('-' == a && b < (unsigned char)*fmt && ']' != *fmt) {
         a = (unsigned char)*fmt++;
         while (++b < a) bits[(b >> 3) & 0x1F] |= (unsigned char)(1 << (b & 7));
      }
   }
   if (width == -1) width = 0x7FFF;
   if (!(flags & BF_SUP)) cP = va_arg(ap, char *);
   nscanned = 0;
   while (--width >= 0) {
      charCt++;
      if ((a = bf_getc(&src)) == -1) break;
      if (exclude == ((bits[(a >> 3) & 0x1F] & (1 << (a & 7))) != 0)) break;
      nscanned++;
      if (!(flags & BF_SUP)) *cP++ = (char)a;
   }
   if (width >= 0) { bf_unget(&src); charCt--; }
   if (nscanned != 0 && !(flags & BF_SUP)) { *cP++ = 0; count++; }
   if (a == -1) goto eof;
   goto next;
eof:
   if (count == 0) return -1;
done:
   return count;
}

int __cdecl port_vsscanf(const char *srcStr, const char *fmt, va_list ap)
{
   BfSrc src;
   src.p = srcStr; src.uns = 1; src.fp = 0; src.text = 0; src.last = 0;
   return bf_vscan(src, fmt, ap);
}

int __cdecl port_vfscanf(FILE *fp, const char *fmt, va_list ap)
{
   BfSrc src;
   int r, mode;
   src.p = 0; src.uns = 1; src.fp = fp; src.last = 0;
   /* text or binary: ucrt has no getter; _setmode returns the old mode and is set back at once (nothing is read
      between).  Borland's stream lock around the scan is _lock_file here. */
   mode = _setmode(_fileno(fp), _O_TEXT);
   if (mode != -1 && mode != _O_TEXT) _setmode(_fileno(fp), mode);
   src.text = mode == _O_TEXT;
   _lock_file(fp);
   r = bf_vscan(src, fmt, ap);
   _unlock_file(fp);
   return r;
}

int __cdecl port_fscanf(FILE *fp, const char *fmt, ...)
{
   va_list ap; int r;
   va_start(ap, fmt); r = port_vfscanf(fp, fmt, ap); va_end(ap);
   return r;
}

/* fgets (FGETS.C _fgetts): up to n-1 characters, stops after '\n' and keeps it, NULL when the end comes before any
   character or the stream has an error.  In text mode every CR is dropped, as Borland's __read does under its buffer
   (ucrt's text mode keeps a lone CR); ^Z ends the file in both.  LSMapper.cpp 203/216 (the rule file's header lines). */
char * __cdecl port_fgets(char *s, int n, FILE *fp)
{
   char *P = s;
   int c = 0, text, mode;
   mode = _setmode(_fileno(fp), _O_TEXT);
   if (mode != -1 && mode != _O_TEXT) _setmode(_fileno(fp), mode);
   text = mode == _O_TEXT;
   _lock_file(fp);
   while (--n > 0) {
      do c = fgetc(fp); while (c == '\r' && text);
      if (c == EOF) break;
      *P++ = (char)c;
      if (c == '\n') break;
   }
   if (c == EOF && P == s) P = NULL;
   else { *P = 0; P = ferror(fp) ? NULL : s; }
   _unlock_file(fp);
   return P;
}

int __cdecl port_sscanf(const char *src, const char *fmt, ...)
{
   va_list ap; int r;
   va_start(ap, fmt); r = port_vsscanf(src, fmt, ap); va_end(ap);
   return r;
}

/* ------------------------------------------------------------------------------------------- number -> text -- */
#define BF_XCVTDIG 40
#define BF_INF_NUMBER 32767
#define BF_NAN_NUMBER 32766

/* __xcvt: digits > 0: that many significant digits; digits <= 0: -digits decimals after the point.  Returns the
   decimal exponent (digits left of the point), the digit string in strP, the sign in *signP. */
static int bf_xcvt(long double value, int digits, int *signP, char *strP)
{
   BfLD f;
   long double frac, power10;
   unsigned short exponent;
   short tempw;
   long templ;
   int prec, decimals, power, abspower, roundup, ndigs;
   char *p, *endp;
   bf_u64 q;

   f.ld = value;
   exponent = f.p.se;
   f.p.se = exponent & 0x7FFF;
   *signP = (exponent & 0x8000) != 0;
   if (f.p.se == 0 && f.p.m == 0) {
roundToZero:
      if ((ndigs = digits) <= 0) ndigs = -ndigs + 1;
      if (ndigs > BF_XCVTDIG) ndigs = BF_XCVTDIG;
      memset(strP, '0', (size_t)ndigs);
      strP[ndigs] = 0;
      *signP = 0;
      return 1;
   }
   if (f.p.se == 0x7FFF) return (f.p.m << 1) == 0 ? BF_INF_NUMBER : BF_NAN_NUMBER;
   frac = f.ld;

   templ = (long)(exponent & 0x7FFF) - 0x3FFF;
   templ *= 0x4D10L;
   tempw = (short)((((unsigned char)(f.p.m >> 56) << 1) & 0xFF) * 0x4D);
   templ += (long)tempw & 0xFFFFL;
   decimals = (int)(templ >> 16);
   if ((templ & 0xFFFF) != 0) decimals++;

   if ((prec = digits) <= 0)
      if ((prec = decimals - digits) < 0) goto roundToZero;
   if (prec > 19) prec = 19;

   power = prec - decimals;
   while (power != 0) {
      if ((abspower = power) < 0) abspower = -power;
      if (abspower > 4932) abspower = 4932;
      power10 = bf_pow10(abspower);
      if (power < 0) { frac /= power10; power += abspower; }
      else { frac *= power10; power -= abspower; }
   }
   power10 = bf_pow10(prec);
   if (frac > power10) {
      decimals++;
      prec++;
      if (prec <= 19 && digits > 0) { frac /= (long double)(short)10; prec--; }
   } else {
      power10 = bf_pow10(prec - 1);
      if (frac < power10) {
         decimals--;
         prec--;
         if (digits > 0) { frac *= (long double)(short)10; prec++; }
      }
   }
   if (prec < 0) goto roundToZero;

   q = bf_fuistq(frac);
   p = endp = &strP[prec];
   *p-- = 0;
   roundup = 0;
   if (prec == 0) {
      if ((roundup = (int)(q & 0xFF) ^ 1) != 0) goto roundToZero;
   } else {
      for (;;) {
         int ch = (int)(q % 10u);
         q /= 10u;
         roundup |= ch;
         *p-- = (char)(ch + '0');
         if (--prec == 0) break;
      }
   }
   if (roundup == 0) {
      decimals++;
      if (digits <= 0) *endp = '0';
      endp++;
      *(p + 1) = '1';
   }
   if ((ndigs = digits) <= 0) ndigs = decimals - digits;
   if (ndigs > BF_XCVTDIG) ndigs = BF_XCVTDIG;
   *endp = 0;
   ndigs -= (int)(endp - strP);
   if (ndigs > 0) { memset(endp, '0', (size_t)ndigs); endp[ndigs] = 0; }
   return decimals;
}

static char *bf_trimTrailing(char formCh, char *start, char *end)
{
   if (formCh == 'G' || formCh == 'g')
      while (*(end - 1) == '0')
         if (--end <= start) return start;
   if (*(end - 1) == '.') --end;
   return end;
}

/* __realcvt */
static void bf_realcvt(long double value, int ndec, char *strP, char formCh, int altFormat)
{
   char buf[BF_XCVTDIG + 4];
   int sign, realcnt, cnt, exponent;
   char form, ch, *src, *dst;
   if (ndec > BF_XCVTDIG) ndec = BF_XCVTDIG;
   realcnt = ndec;
   if ((form = (char)(formCh & 0xDF)) == 'F') {
      if ((cnt = -realcnt) > 0) ndec = cnt = 0;
   } else {
      if ((cnt = realcnt) <= 0) cnt = 1;
      else if (form == 'E') cnt++, ndec++;
   }
   exponent = bf_xcvt(value, cnt, &sign, buf);
   dst = strP;
   if (exponent == BF_INF_NUMBER) { strcpy(dst, sign ? "-INF" : "+INF"); return; }
   if (exponent == BF_NAN_NUMBER) { strcpy(dst, sign ? "-NAN" : "+NAN"); return; }
   if (sign) *dst++ = '-';
   if ((form == 'F' || (form == 'G' && exponent >= -3 && exponent <= (ndec == 0 ? 1 : ndec))) && exponent <= BF_XCVTDIG) {
      if (exponent <= 0) {
         *dst++ = '0';
         *dst++ = '.';
         while (exponent != 0) { *dst++ = '0'; exponent++; }
      }
      for (cnt = 0, src = buf; (ch = *src) != 0; src++) {
         *dst++ = ch;
         if (--exponent == 0) { *dst++ = '.'; cnt++; }
      }
      cnt += realcnt;
      if (ndec > cnt) {
         cnt = ndec - cnt;
         exponent += cnt;
         memset(dst, '0', (size_t)cnt);
         dst += cnt;
         if (--exponent == 0) goto checkEmpty;
      } else if (--exponent != 0 && altFormat == 0)
         dst = bf_trimTrailing(formCh, strP, dst);
checkEmpty:
      if (dst == strP) *dst++ = '0';
      *dst = 0;
   } else {
      src = buf;
      *dst++ = *src++;
      if ((ch = *src++) != 0) {
         *dst++ = '.';
         while (ch != 0) { *dst++ = ch; ch = *src++; }
         if (altFormat == 0) dst = bf_trimTrailing(formCh, strP, dst);
      } else if (altFormat)
         *dst++ = '.';
      *dst++ = (char)((formCh & 0x20) | 'E');
      if (--exponent < 0) { exponent = -exponent; *dst++ = '-'; }
      else *dst++ = '+';
      cnt = exponent >= 1000 ? 4 : exponent >= 100 ? 3 : 2;
      dst[cnt] = 0;
      while (cnt != 0) { cnt--; dst[cnt] = (char)(exponent % 10 + '0'); exponent /= 10; }
   }
}

/* output sink: a buffer with a limit (sprintf: none) or a FILE */
typedef struct { char *buf; size_t cap; size_t len; FILE *f; int err; } BfOut;
static void bf_put(BfOut *o, char c)
{
   if (o->f) { if (putc(c, o->f) == EOF) o->err = 1; }
   else if (o->len < o->cap) o->buf[o->len] = c;
   o->len++;
}
static void bf_puts(BfOut *o, const char *s, size_t n) { while (n--) bf_put(o, *s++); }

/* __vprinter: float conversions here, the others one at a time through ucrt's snprintf. */
static void bf_vprinter(BfOut *o, const char *fmt, va_list ap)
{
   for (;;) {
      const char *start;
      char c, plusSign, spec[64], *sp;
      int width, precision, leftJust, fillZeros, alt, isLong, isShort, isLD, stage;   /* stage 0 flags,1 width,2 prec,3 size */
      if ((c = *fmt++) == 0) return;
      if (c != '%') { bf_put(o, c); continue; }
      start = fmt - 1;
      if (*fmt == '%') { bf_put(o, '%'); fmt++; continue; }
      width = precision = -1; leftJust = fillZeros = alt = isLong = isShort = isLD = stage = 0; plusSign = 0;
      for (;;) {
         c = *fmt++;
         if ((unsigned char)c < ' ' || (unsigned char)c > 0x7F) goto abandon;
         switch (c) {
         /* stages of VPRINTER.C: 0 flags, 1 fill zeros, 2 width, 3 dot, 4 precision, 5 size letter */
         case '#': if (stage > 0) goto abandon; alt = 1; continue;
         case '-': if (stage > 0) goto abandon; leftJust = 1; continue;
         case ' ': case '+': if (stage > 0) goto abandon; if (plusSign != '+') plusSign = c; continue;
         case 'N': case 'F': stage = 5; continue;
         case '0':
            if (stage == 0) { if (!leftJust) { fillZeros = 1; stage = 1; } continue; }
            /* fall through: an ordinary digit */
         case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
            if (stage <= 2) {
               stage = 2;
               width = width == -1 ? c - '0' : width * 10 + (c - '0');
            } else {
               if (stage != 4) goto abandon;
               precision = precision * 10 + (c - '0');
            }
            continue;
         case '*': {
            int t = va_arg(ap, int);
            if (stage < 2) { if (t < 0) { width = -t; leftJust = 1; } else width = t; stage = 3; }
            else { if (stage != 4) goto abandon; precision = t; stage++; }
            continue;
         }
         case '.': if (stage >= 4) goto abandon; stage = 4; precision++; continue;
         case 'l': isLong = 1; stage = 5; continue;
         case 'L': isLD = 1; isLong = 0; stage = 5; continue;
         case 'h': case 'H': isShort = 1; isLong = 0; stage = 5; continue;
         case 'e': case 'E': case 'f': case 'g': case 'G': {
            char tempStr[BF_XCVTDIG + 64], *cP = &tempStr[1];
            long double v = isLD ? (long double)va_arg(ap, long double) : (long double)va_arg(ap, double);
            int leadZ = 0, len;
            bf_realcvt(v, precision < 0 ? 6 : precision, cP, c, alt);
            if (fillZeros && width > 0) {
               len = (int)strlen(cP);
               if (*cP == '-') len--;
               if (width > len) leadZ = width - len;
            }
            if (*cP == '-' || plusSign != 0) {
               if (*cP != '-') *--cP = plusSign;
               if (leadZ > 0 && precision < 0) leadZ--;
            }
            len = (int)strlen(cP);
            len += leadZ;
            if (!leftJust) while (width > len) { bf_put(o, ' '); width--; }
            if (leadZ > 0) {
               len -= leadZ; width -= leadZ;
               if (*cP == '-' || *cP == ' ' || *cP == '+') { bf_put(o, *cP++); len--; width--; }
               while (leadZ--) bf_put(o, '0');
            }
            if (len != 0) { width -= len; while (len--) bf_put(o, *cP++); }
            while (width-- > 0) bf_put(o, ' ');
            goto nextSpec;
         }
         case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'c': case 's': case 'p': case 'n': {
            char tmp[512]; int n;
            sp = spec; *sp++ = '%';
            if (leftJust) *sp++ = '-';
            if (plusSign) *sp++ = plusSign;
            if (alt) *sp++ = '#';
            if (fillZeros) *sp++ = '0';
            if (width >= 0) sp += sprintf(sp, "%d", width);
            if (precision >= 0) sp += sprintf(sp, ".%d", precision);
            if (c == 'n') {
               if (isLong) *va_arg(ap, long *) = (long)o->len;
               else if (isShort) *va_arg(ap, short *) = (short)o->len;
               else *va_arg(ap, int *) = (int)o->len;
               goto nextSpec;
            }
            if (c == 's') {
               const char *s = va_arg(ap, const char *);
               *sp++ = 's'; *sp = 0;
               n = snprintf(0, 0, spec, s);
               if (n > 0) {
                  char *big = (size_t)n < sizeof tmp ? tmp : (char *)malloc((size_t)n + 1);
                  if (big) { snprintf(big, (size_t)n + 1, spec, s); bf_puts(o, big, (size_t)n); if (big != tmp) free(big); }
               }
               goto nextSpec;
            }
            if (isLD && c != 'c' && c != 'p') {
               *sp++ = 'l'; *sp++ = 'l'; *sp++ = c; *sp = 0;
               n = snprintf(tmp, sizeof tmp, spec, va_arg(ap, long long));
            } else if (c == 'p') {
               *sp++ = 'p'; *sp = 0;
               n = snprintf(tmp, sizeof tmp, spec, va_arg(ap, void *));
            } else {
               int v = va_arg(ap, int);
               if (isShort && c != 'c') v = (c == 'd' || c == 'i') ? (int)(short)v : (int)(unsigned short)v;
               *sp++ = c; *sp = 0;
               n = snprintf(tmp, sizeof tmp, spec, v);
            }
            if (n > 0) bf_puts(o, tmp, (size_t)n < sizeof tmp ? (size_t)n : sizeof tmp - 1);
            goto nextSpec;
         }
         default:
            goto abandon;
         }
      }
abandon:
      /* VPRINTER.C: the rest of the format, from the '%', is copied as it is and the call ends */
      while (*start) bf_put(o, *start++);
      return;
nextSpec:;
   }
}

int __cdecl port_vsprintf(char *dst, const char *fmt, va_list ap)
{
   BfOut o; o.buf = dst; o.cap = (size_t)-1; o.len = 0; o.f = 0; o.err = 0;
   bf_vprinter(&o, fmt, ap);
   dst[o.len] = 0;
   return (int)o.len;
}
int __cdecl port_sprintf(char *dst, const char *fmt, ...)
{ va_list ap; int r; va_start(ap, fmt); r = port_vsprintf(dst, fmt, ap); va_end(ap); return r; }

/* _vsnprintf as the Microsoft-style RTLs define it: at most n chars, a 0 only if it fits, -1 when cut.  (Not used by
   the tree; given for completeness.) */
int __cdecl port_vsnprintf(char *dst, size_t n, const char *fmt, va_list ap)
{
   BfOut o; o.buf = dst; o.cap = n; o.len = 0; o.f = 0; o.err = 0;
   bf_vprinter(&o, fmt, ap);
   if (o.len < n) { dst[o.len] = 0; return (int)o.len; }
   return -1;
}
int __cdecl port_snprintf(char *dst, size_t n, const char *fmt, ...)
{ va_list ap; int r; va_start(ap, fmt); r = port_vsnprintf(dst, n, fmt, ap); va_end(ap); return r; }

int __cdecl port_vfprintf(FILE *f, const char *fmt, va_list ap)
{
   BfOut o; o.buf = 0; o.cap = 0; o.len = 0; o.f = f; o.err = 0;
   bf_vprinter(&o, fmt, ap);
   return o.err ? EOF : (int)o.len;
}
int __cdecl port_fprintf(FILE *f, const char *fmt, ...)
{ va_list ap; int r; va_start(ap, fmt); r = port_vfprintf(f, fmt, ap); va_end(ap); return r; }
int __cdecl port_vprintf(const char *fmt, va_list ap) { return port_vfprintf(stdout, fmt, ap); }
int __cdecl port_printf(const char *fmt, ...)
{ va_list ap; int r; va_start(ap, fmt); r = port_vfprintf(stdout, fmt, ap); va_end(ap); return r; }
