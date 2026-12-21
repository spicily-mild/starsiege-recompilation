/* borland_rtl.h - Borland C++ 5.02 runtime behaviour for the clang/MinGW (ucrt) build of Starsiege 1.004.
 *
 * Each item here replaces a ucrt function whose result differs from the Borland RTL linked into 1.004, measured with
 * port/compat/tests/rtl_probe.c and compat_test.cpp (both built with bcc32 5.02 and with clang, outputs diffed; see
 * port/notes/RUNTIME_DIFFERENCES.md).  The C definitions are in borland_rtl.c; linking that object into the exe makes
 * the macros below send the tree's calls of rand/srand/qsort/stricmp family to these port_ functions.
 *
 * Written for the port, not copied from Borland: the algorithms follow the BC5 RTL behaviour that the tests pin down.
 * Never included by the Borland build (all of it is under __clang__ / not __BORLANDC__ at the include site).
 */
#ifndef PORT_BORLAND_RTL_H
#define PORT_BORLAND_RTL_H

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* The mingw-w64 headers declare _stricmp, _strnicmp and _strcmpi as dllimport (_CRTIMP): a call then goes through
   __imp__stricmp to ucrt and an exe definition of the same name is never used (clang warns -Winconsistent-dllimport).
   So the port's functions have their own names and these macros send every call site to them; this header must be
   force-included (-include borland_rtl.h) after which <string.h>/<stdlib.h> are already seen. */
#define rand      port_rand
#define srand     port_srand
#define qsort     port_qsort
#define stricmp   port_stricmp
#define _stricmp  port_stricmp
#define strcmpi   port_stricmp
#define _strcmpi  port_stricmp
#define strnicmp  port_strnicmp
#define _strnicmp port_strnicmp

#ifdef __cplusplus
extern "C" {
#endif

/* rand/srand: Borland's generator (seed = seed * 0x015A4E35 + 1, result (seed >> 16) & 0x7FFF, seed 1 per thread at start).
   ucrt uses 214013 / 2531011: a different sequence for the same srand. */
int  __cdecl port_rand(void);
void __cdecl port_srand(unsigned seed);

/* qsort: Borland's median-of-three quicker-sort; elements that compare equal end in a different order than with ucrt. */
void __cdecl port_qsort(void *base, size_t nelem, size_t width, int (__cdecl *fcmp)(const void *, const void *));

/* Case-insensitive compares fold to UPPER case (Borland); ucrt folds to lower case, so '_' '[' '\\' ']' '^' '`' sort
   on the other side of the letters. */
int __cdecl port_stricmp(const char *a, const char *b);
int __cdecl port_strnicmp(const char *a, const char *b, size_t n);

/* heapcheck: Borland <alloc.h>.  In 1.004 it checks the Borland RTL heap, which the game bypasses (MDFmem.cpp replaces
   malloc/free), so it answers _HEAPOK (2) in practice; so does this one.  ucrt's <malloc.h> (pre-included) has other
   values for the same names (_HEAPOK -2, _HEAPEMPTY -1, _HEAPEND -5, _FREEENTRY 0, _USEDENTRY 1) and no _HEAPCORRUPT,
   _BADNODE, _BADVALUE; the tree uses only heapcheck() != _HEAPCORRUPT (stringTable.cpp asserts, the heapCheck console
   command) and no ucrt heap walk, so every name gets Borland's ALLOC.H value (BC5 INCLUDE/ALLOC.H 39-46).  Gate:
   port/compat/tests/run_heap_test.sh (Borland-built probe against this). */
#undef _HEAPEMPTY
#undef _HEAPOK
#undef _FREEENTRY
#undef _USEDENTRY
#undef _HEAPEND
#undef _HEAPCORRUPT
#undef _BADNODE
#undef _BADVALUE
#define _HEAPEMPTY    1
#define _HEAPOK       2
#define _FREEENTRY    3
#define _USEDENTRY    4
#define _HEAPEND      5
#define _HEAPCORRUPT  (-1)
#define _BADNODE      (-2)
#define _BADVALUE     (-3)
int __cdecl heapcheck(void);

/* findfirst/findnext with Borland's struct ffblk (<dir.h>, __FLAT__): BC5 FINDFRST.C semantics, see borland_rtl.c;
   gate port/compat/tests/run_ff_test.sh. */
#ifndef FA_RDONLY
#define FA_RDONLY  0x01
#define FA_HIDDEN  0x02
#define FA_SYSTEM  0x04
#define FA_LABEL   0x08
#define FA_DIREC   0x10
#define FA_ARCH    0x20
#endif
/* BC5 INCLUDE/DIR.H, the Win32 (__FLAT__) layout: 272 bytes, the full long name.  ff_reserved holds the address of the
   search record (FINDFRST.C get_handle). */
struct ffblk {
   long            ff_reserved;
   long            ff_fsize;
   unsigned long   ff_attrib;
   unsigned short  ff_ftime;
   unsigned short  ff_fdate;
   char            ff_name[256];
};
int __cdecl findfirst(const char *path, struct ffblk *ff, int attrib);
int __cdecl findnext(struct ffblk *ff);

/* The x87 control word 1.004 runs with.  Borland's start-up sets 0x1332 (_default87: invalid, zero-divide and overflow
   NOT masked), and the game's own __ftol (game/code/stdlib.asm, 1.004 0x693f08, 871 call sites) loads 0x0F7F and never
   restores it: from the first float-to-int conversion on, 1.004 computes with 64-bit precision, ROUND TOWARD ZERO and
   all exceptions masked.  MinGW starts with 0x037F (round to nearest).  Call this first thing in WinMain. */
static __inline void port_fpu_set_1004(void)
{
   unsigned short cw = 0x0F7F;
   __asm__ __volatile__("fnclex\n\tfldcw %0" : : "m"(cw));
}
/* What 1.004's __ftol (game/code/stdlib.asm, 0x693f08) does to the control word, and nothing else: fldcw 0x0F7F (no fnclex).
   Clang converts float to int inline and restores the word it found, so where 1.004 has a __ftol right after a call that
   leaves round-to-nearest (exp, pow: F87EXP clears the rounding bits) the clang source calls this after that conversion. */
static __inline void port_fpu_ftol_1004(void)
{
   unsigned short cw = 0x0F7F;
   __asm__ __volatile__("fldcw %0" : : "m"(cw) : "memory");
}
/* A guarded block without SEH (see borland_rtl.c): port_seh_begin(&jb); if( setjmp( jb ) == 0 ) { block } if( port_seh_end() ) { handler } */
#include <setjmp.h>
void port_seh_begin(jmp_buf *buf);
int port_seh_end(void);
/* First statement of WinMain in the clang build: no-op ucrt invalid-parameter handler, math error reports through
   port_matherr_log to the game's console logger ssMathErrLog (stable build; 1.004 and the clang port before it:
   port_error_message, a message box), then port_fpu_set_1004(). */
void port_start_1004(void);
/* Borland's _ErrorMessage (borland_rtl.c): port_is_gui 1 (1.004's ___isGUI) shows the box through port_messagebox. */
extern unsigned char port_is_gui;
void __cdecl port_error_message(const char *s);
unsigned port_mb_modal_flag(void);
static __inline unsigned short port_fpu_get(void)
{
   unsigned short cw;
   __asm__ __volatile__("fnstcw %0" : "=m"(cw));
   return cw;
}

#ifdef __cplusplus
}

/* RTTI class name as Borland's typeid(T).name() gives it ("Player", "Outer::Inner", "Vector<int>"), from the
   Itanium-mangled name clang gives ("6Player").  For AbstractClass::convertClassName (engine/Core/code/PERSIST.CPP):
   every Persistent class registers under this name and the console creates objects by it. */
const char *port_rtti_name(const char *rawName, char *out, size_t outSize);
/* The same as a pointer valid for the whole run (converted once per type); a name that is not an Itanium type name
   (a plain class name from a script) comes back unchanged. */
const char *port_rtti_class_name(const char *rawName);
#endif

#endif
