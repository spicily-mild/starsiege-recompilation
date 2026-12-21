/* borland_compat.h - Borland C++ 5.02 compatibility for the clang (i686-w64-mingw32) build of Starsiege 1.004.
   Force-included (-include) into every file by port/build.py; never seen by the Borland build.
   Each item names the Borland RTL behaviour it stands in for;
   the measurements behind them are in port/notes/. */
#ifndef SS_BORLAND_COMPAT_H
#define SS_BORLAND_COMPAT_H

#ifndef SS_BORLANDC
#error "build with -DSS_BORLANDC=0x520 (the Borland branch of the source is the 1.004 behaviour)"
#endif

/* Borland defines these for Win32 targets; the source tests them in a few places. */
#ifndef __WIN32__
#define __WIN32__ 1
#endif
#ifndef __FLAT__
#define __FLAT__ 1
#endif

/* Borland's windef.h defines the min/max macros only for C (`!defined(__cplusplus)`); in C++ its stdlib.h gives
   templates (below). MinGW's windef.h would define macros: NOMINMAX keeps Borland's meaning. */
#ifndef NOMINMAX
#define NOMINMAX
#endif

#define _USERENTRY __cdecl            /* Borland _defs.h: calling convention of qsort/bsearch callbacks */

/* Struct packing. The game is built with Borland -a4 (and `#pragma option -a4` in the Borland branch, which clang
   ignores); build.py passes -fpack-struct=4 for the same effect. That flag also reaches the MinGW Windows and CRT
   headers, and their own pragmas do NOT protect them: measured (port/notes/packing.md), 100 records change
   size or offsets, among them struct _stat64, _finddata64*, timespec, and LARGE_INTEGER-holding winnt/winioctl
   structs. So the system headers the game uses are included here first, at the platform's natural packing (8),
   and their include guards keep them from being parsed again at 4 later. */
#pragma pack(push, 8)
#include <windows.h>
#include <mmsystem.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <io.h>
#include <direct.h>
#include <malloc.h>
#include <math.h>
#include <float.h>
#include <process.h>
#pragma pack(pop)

#ifdef __cplusplus
/* Borland stdlib.h declares min/max as templates in C++ */
/* the bodies of BC5 INCLUDE/STDLIB.H:630-644 (C++, not __MFC_COMPAT__): on equal values and with a NaN, min gives t2
   and max gives t2, so the comparison and its order are Borland's */
template <class T> inline const T &min( const T &t1, const T &t2 )
{
    if  (t1 < t2)
        return t1;
    else
        return t2;
}

template <class T> inline const T &max( const T &t1, const T &t2 )
{
    if  (t1 > t2)
        return t1;
    else
        return t2;
}
#endif

/* Layout guards: these structs are shared with Windows or the C runtime and must keep the platform layout
   (values measured with clang i686-w64-mingw32 without -fpack-struct). */
#ifdef __cplusplus
#define SS_COMPAT_ASSERT(e) static_assert(e, #e)
#else
#define SS_COMPAT_ASSERT(e) _Static_assert(e, #e)
#endif
SS_COMPAT_ASSERT(sizeof(LARGE_INTEGER) == 8);
SS_COMPAT_ASSERT(__alignof__(LARGE_INTEGER) == 8);
SS_COMPAT_ASSERT(sizeof(WIN32_FIND_DATAA) == 320);
SS_COMPAT_ASSERT(sizeof(MSG) == 28);
SS_COMPAT_ASSERT(sizeof(WAVEFORMATEX) == 18);
SS_COMPAT_ASSERT(sizeof(OPENFILENAMEA) == 88);
SS_COMPAT_ASSERT(sizeof(struct stat) == 48);
SS_COMPAT_ASSERT(sizeof(struct _stat64) == 56);
SS_COMPAT_ASSERT(sizeof(struct _finddata64i32_t) == 296);
SS_COMPAT_ASSERT(sizeof(struct timespec) == 16);
SS_COMPAT_ASSERT(sizeof(FILE_BASIC_INFO) == 40);
SS_COMPAT_ASSERT(sizeof(QUOTA_LIMITS) == 32);
#undef SS_COMPAT_ASSERT

/* SS_VINLINE: the `inline` of virtual functions defined only in one .cpp (ssHercInit.cpp, ssFlyerInit.cpp). Borland emitted an out-of-line copy for the vtable; clang emits an inline function only where it is used, and the vtables sit in other modules, so under clang they are plain (out-of-line) definitions. port/notes/LINK.md */
#define SS_VINLINE

#endif
