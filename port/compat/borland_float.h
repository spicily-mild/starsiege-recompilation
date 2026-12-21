/* borland_float.h - the floating-point runtime of Borland C++ 5.02 (cw32mt, the RTL linked into Starsiege 1.004) for the
 * clang/MinGW (ucrt) build.  Built only for the clang port; the Borland build never includes it.
 *
 * Why: 1.004 runs with the x87 control word 0x0F7F (64-bit precision, round toward zero; the game's __ftol sets it and
 * never restores it).  Borland's text<->number conversions and math functions are x87 code that follows the control
 * word; ucrt's do not (port/notes/RUNTIME_DIFFERENCES.md items 4-6).  The functions here use the same arithmetic as the
 * BC5 RTL (same x87 instructions in the same order, the same 64-bit integer digit gathering, the same powers-of-ten
 * table), written for the port from the algorithm; no Borland source text is copied.  Details and the gate:
 * port/notes/FLOAT_RTL.md.
 *
 * Return values: like Borland's, every double-returning function here leaves the 80-bit x87 value in ST(0) without
 * rounding it to double (Borland's `return (double)x;` of a long double emits no store).  The caller rounds when it
 * stores, exactly as the Borland-compiled caller does.
 *
 * Include: force-included after borland_rtl.h (the system headers are already seen through borland_compat.h, so the
 * object-like macros below rename only the tree's own uses; an object-like macro also renames CMDConsole::log
 * consistently in its declaration, definition and calls, which is harmless).
 */
#ifndef PORT_BORLAND_FLOAT_H
#define PORT_BORLAND_FLOAT_H

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/* text -> number (SCANTOD.C, STRTOD.C, ATOF.C, ATOL.C) */
double __cdecl port_atof(const char *s);
double __cdecl port_strtod(const char *s, char **rest);
long   __cdecl port_atol(const char *s);
int    __cdecl port_atoi(const char *s);

/* scanf family (SCANNER.C, SCANTOL.C): the whole scanner, not only %f */
int __cdecl port_sscanf(const char *src, const char *fmt, ...);
int __cdecl port_vsscanf(const char *src, const char *fmt, va_list ap);
/* fscanf/vfscanf (FSCANF.C, VFSCANF.C): the same scanner over fgetc/ungetc, text mode as Borland's __read */
int __cdecl port_fscanf(FILE *fp, const char *fmt, ...);
int __cdecl port_vfscanf(FILE *fp, const char *fmt, va_list ap);
/* fgets (FGETS.C): text mode as Borland's __read, every CR dropped */
char * __cdecl port_fgets(char *s, int n, FILE *fp);

/* printf family (VPRINTER.C, REALCVT.C, XCVT.C): float conversions by the Borland algorithm, the integer, string, char
   and pointer conversions passed one by one to ucrt (measured equal, RUNTIME_DIFFERENCES.md item 5). */
int __cdecl port_sprintf(char *dst, const char *fmt, ...);
int __cdecl port_vsprintf(char *dst, const char *fmt, va_list ap);
int __cdecl port_snprintf(char *dst, size_t n, const char *fmt, ...);
int __cdecl port_vsnprintf(char *dst, size_t n, const char *fmt, va_list ap);
int __cdecl port_fprintf(FILE *f, const char *fmt, ...);
int __cdecl port_vfprintf(FILE *f, const char *fmt, va_list ap);
int __cdecl port_printf(const char *fmt, ...);
int __cdecl port_vprintf(const char *fmt, va_list ap);

/* math (x87 code of the BC5 RTL: SIN/COS/TAN via F87SINE, ATAN/ATAN2 via F87ATAN, ACOSASIN, EXP via F87EXP, LOG via
   F87LOG, POW, SQRT, FMOD, FLOOR/CEIL via _round).  Error cases call port_matherr like Borland's __matherr. */
double __cdecl port_sin(double x);
double __cdecl port_cos(double x);
double __cdecl port_tan(double x);
double __cdecl port_atan(double x);
double __cdecl port_atan2(double y, double x);
double __cdecl port_acos(double x);
double __cdecl port_asin(double x);
double __cdecl port_sqrt(double x);
double __cdecl port_fmod(double x, double y);
double __cdecl port_pow(double x, double y);
double __cdecl port_exp(double x);
double __cdecl port_log(double x);
double __cdecl port_floor(double x);
double __cdecl port_ceil(double x);

/* Borland's default _matherr: UNDERFLOW gives 0 silently, TLOSS the NaN silently, the others set errno (EDOM/ERANGE)
   and report "name: WHY error" (in 1.004, a GUI program, the Borland RTL shows that text in a message box).  The port
   calls this hook with the text; NULL (the default) writes nothing.  The clang port's port_start_1004 pointed it at
   port_error_message, the replica of Borland's _ErrorMessage (the box, as 1.004); the stable build sets
   port_matherr_log below instead and leaves this NULL; gate: tests/float_gate.py (the
   console branch against a bcc32 probe, every message of the sweep) and tests/run_matherr_test.sh (the box branch). */
extern void (__cdecl *port_matherr_report)(const char *text);
/* stable build (math-error freeze fix): when set, port_matherr calls this with the whole error instead of
   port_matherr_report (why as Borland's _mexcep, the function name, the arguments as Borland's __matherr fills
   struct exception: a NULL argument pointer gives 0, and the result).  port_start_1004 points it at the game's
   rate-limited console logger (console.cpp ssMathErrLog) and no longer at the modal box: a math error never stops
   the game.  Result and errno are unchanged (set by port_matherr before the call). */
extern void (__cdecl *port_matherr_log)(int why, const char *fun, double arg1, double arg2, double retval);

#ifdef __cplusplus
}
#endif

#ifndef PORT_BORLAND_FLOAT_NO_REDIRECT
#define atof       port_atof
#define strtod     port_strtod
#define atol       port_atol
#define atoi       port_atoi
#define sscanf     port_sscanf
#define vsscanf    port_vsscanf
#define fscanf     port_fscanf
#define vfscanf    port_vfscanf
#define fgets      port_fgets
#define sprintf    port_sprintf
#define vsprintf   port_vsprintf
#define _snprintf  port_snprintf
#define snprintf   port_snprintf
#define _vsnprintf port_vsnprintf
#define vsnprintf  port_vsnprintf
#define fprintf    port_fprintf
#define vfprintf   port_vfprintf
#define printf     port_printf
#define vprintf    port_vprintf
#define sin        port_sin
#define cos        port_cos
#define tan        port_tan
#define atan       port_atan
#define atan2      port_atan2
#define acos       port_acos
#define asin       port_asin
#define sqrt       port_sqrt
#define fmod       port_fmod
#define pow        port_pow
#define exp        port_exp
#define log        port_log
#define floor      port_floor
#define ceil       port_ceil
#endif

#endif
