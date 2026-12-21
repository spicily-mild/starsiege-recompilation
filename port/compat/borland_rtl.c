/* borland_rtl.c - see borland_rtl.h.  Built only for the clang/MinGW port. */
#include "borland_rtl.h"
#include <string.h>
#include <stdlib.h>
#include <windows.h>

/* ---- rand / srand ------------------------------------------------------------------------------------------- */
static __thread unsigned portRandSeed = 1;     /* Borland: per thread, 1 when the thread starts */

int __cdecl port_rand(void)
{
   portRandSeed = portRandSeed * 0x015A4E35u + 1u;
   return (int)((portRandSeed >> 16) & 0x7FFF);
}

void __cdecl port_srand(unsigned seed)
{
   portRandSeed = seed;
}

/* ---- qsort -------------------------------------------------------------------------------------------------- */
/* Hoare partition with a median of three and the keys equal to the pivot gathered at the front, then swapped to the
   middle; the smaller part is sorted first.  This is the order of operations of the BC5 RTL qsort, which decides where
   equal elements end up; the gate is compat_test.cpp against the real Borland qsort. */
typedef int (__cdecl *PortCmp)(const void *, const void *);

static void portSwap(char *a, char *b, size_t w)
{
   while (w--) { char t = *a; *a++ = *b; *b++ = t; }
}

static void portSort(char *base, size_t n, size_t w, PortCmp cmp)
{
   char *lo, *hi, *mid, *eqEnd, *p, *q;
   size_t leftCount, rightCount;
   int c;

   for (;;) {
      if (n <= 2) {
         if (n == 2 && cmp(base, base + w) > 0)
            portSwap(base, base + w, w);
         return;
      }
      hi  = base + (n - 1) * w;
      mid = base + (n >> 1) * w;
      if (cmp(mid, hi) > 0)
         portSwap(mid, hi, w);
      if (cmp(mid, base) > 0)
         portSwap(mid, base, w);
      else if (cmp(base, hi) > 0)
         portSwap(base, hi, w);
      if (n == 3) {
         portSwap(base, mid, w);
         return;
      }

      lo = eqEnd = base + w;               /* base holds the pivot */
      do {
         while ((c = cmp(lo, base)) <= 0) {
            if (c == 0) {
               portSwap(lo, eqEnd, w);
               eqEnd += w;
            }
            if (lo < hi)
               lo += w;
            else
               goto partitioned;
         }
         while (lo < hi) {
            if ((c = cmp(base, hi)) < 0)
               hi -= w;
            else {
               portSwap(lo, hi, w);
               if (c != 0) {
                  lo += w;
                  hi -= w;
               }
               break;
            }
         }
      } while (lo < hi);
partitioned:
      if (cmp(lo, base) <= 0)
         lo += w;
      q = lo - w;
      p = base;
      while (p < eqEnd && q >= eqEnd) {
         portSwap(p, q, w);
         p += w;
         q -= w;
      }
      leftCount  = (size_t)(lo - eqEnd) / w;
      rightCount = (size_t)((base + n * w) - lo) / w;
      if (rightCount < leftCount) {
         portSort(lo, rightCount, w, cmp);
         n = leftCount;
      } else {
         portSort(base, leftCount, w, cmp);
         base = lo;
         n = rightCount;
      }
   }
}

void __cdecl port_qsort(void *base, size_t nelem, size_t width, PortCmp fcmp)
{
   if (nelem > 1 && width)
      portSort((char *)base, nelem, width, fcmp);
}

/* ---- case-insensitive compares ------------------------------------------------------------------------------- */
/* ASCII a..z folded to A..Z, bytes compared unsigned (the game's own @_stricmp in game/code/stdlib.asm does exactly
   this; the RTL strnicmp folds the same way, measured). */
static int portUpper(unsigned char c) { return (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c; }

int __cdecl port_stricmp(const char *a, const char *b)
{
   const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
   int d;
   for (;; x++, y++) {
      d = portUpper(*x) - portUpper(*y);
      if (d != 0 || *y == 0)
         return d;
   }
}

/* The RTL strnicmp (BC5 CSTRINGS/COMMON32/STRNICMP.C): _totupper(*str) on a signed char.  Measured (compat_test): byte
   0xFF arrives as -1 = EOF and stays -1, every other byte counts as its unsigned value, only a..z are folded; the
   length is checked before the terminator. */
static int portUpperSigned(signed char c)
{
   int u = (unsigned char)c;
   if (c == -1)
      return -1;
   return (u >= 'a' && u <= 'z') ? u - ('a' - 'A') : u;
}

int __cdecl port_strnicmp(const char *a, const char *b, size_t n)
{
   const signed char *x = (const signed char *)a, *y = (const signed char *)b;
   while (n != 0 && *x != 0 && portUpperSigned(*x) == portUpperSigned(*y)) {
      n--;
      x++;
      y++;
   }
   if (n == 0)
      return 0;
   return portUpperSigned(*x) - portUpperSigned(*y);
}

/* ---- heapcheck ---------------------------------------------------------------------------------------------- */
int __cdecl heapcheck(void) { return 2; }   /* Borland ALLOC.H _HEAPOK */

/* ---- findfirst / findnext ------------------------------------------------------------------------------------ */
/* BC5 SOURCE/RTL/SOURCE/IO/COMMON32/FINDFRST.C, line for line (ANSI, no thread lock: the game calls it from one
   thread).  One search record per ffblk address, kept for the whole run; findfirst on a known ffblk closes its old
   handle.  A normal file is returned always; a hidden, system or directory entry only when the attribute asks for one
   of its bits.  ff_attrib is the whole Win32 attribute word; ff_name the long name.  Return 0, or -1 when the search
   fails (as BC5: 0 if GetLastError() says no error).  errno is not set (BC5 __DOSerror sets it; the game never reads it). */
typedef struct PortHandleRec {
   struct ffblk         *finfo;
   HANDLE                handle;
   DWORD                 attr;
   const char           *name;
   struct PortHandleRec *next;
} PortHandleRec;
static PortHandleRec *portHandleList;
#define PORT_SPECIAL_BITS (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)

static PortHandleRec *portGetHandle(struct ffblk *fileinfo)
{
   PortHandleRec *r;
   for (r = portHandleList; r != NULL && r->finfo != fileinfo; r = r->next)
      ;
   if (r != NULL)
      FindClose(r->handle);                  /* used before: close it (BC5 does this even for an ended search) */
   else if ((r = (PortHandleRec *)malloc(sizeof(PortHandleRec))) != NULL) {
      r->finfo = fileinfo;
      r->next = portHandleList;
      portHandleList = r;
   }
   fileinfo->ff_reserved = (long)r;
   return r;
}

static int portDosError(void)
{
   return GetLastError() == 0 ? 0 : -1;
}

int __cdecl findnext(struct ffblk *fileinfo)
{
   WIN32_FIND_DATAA ff;
   PortHandleRec *hr = (PortHandleRec *)fileinfo->ff_reserved;
   FILETIME local;
   BOOL found;
   if ((hr->attr & FA_LABEL) && hr->handle == (HANDLE)-2)
      return -1;
   if ((hr->attr & FA_LABEL) && hr->handle == (HANDLE)-1) {
      static char buf[256];
      char full[260], drive[4];
      fileinfo->ff_attrib = FA_LABEL;
      buf[0] = 0;
      if (GetFullPathNameA(hr->name, sizeof full, full, NULL) >= 2 && full[1] == ':') {
         drive[0] = full[0]; drive[1] = ':'; drive[2] = '\\'; drive[3] = 0;
         if (GetVolumeInformationA(drive, buf, 255, NULL, NULL, NULL, NULL, 0)) {
            strcpy(fileinfo->ff_name, buf);
            hr->handle = (HANDLE)-2;
            return 0;
         }
      }
      return portDosError();
   }
   for (;;) {
      if (hr->handle == (HANDLE)-1 || hr->handle == (HANDLE)-2) {
         hr->handle = (HANDLE)-1;
         hr->handle = FindFirstFileA(hr->name, &ff);
         found = hr->handle != (HANDLE)-1;
      } else
         found = FindNextFileA(hr->handle, &ff);
      if (!found)
         return portDosError();
      else if ((ff.dwFileAttributes & PORT_SPECIAL_BITS) == 0 || (hr->attr & ff.dwFileAttributes & PORT_SPECIAL_BITS) != 0)
         break;
   }
   fileinfo->ff_attrib = ff.dwFileAttributes;
   FileTimeToLocalFileTime(&ff.ftLastWriteTime, &local);
   FileTimeToDosDateTime(&local, &fileinfo->ff_fdate, &fileinfo->ff_ftime);
   fileinfo->ff_fsize = (long)ff.nFileSizeLow;
   strcpy(fileinfo->ff_name, ff.cFileName);
   return 0;
}

int __cdecl findfirst(const char *pathname, struct ffblk *fileinfo, int attrib)
{
   PortHandleRec *hr;
   if ((hr = portGetHandle(fileinfo)) == NULL)
      return ERROR_NOT_ENOUGH_MEMORY;        /* BC5: __IOerror(ERROR_NOT_ENOUGH_MEMORY) and this value */
   hr->handle = (HANDLE)-1;
   hr->attr = (DWORD)attrib;
   hr->name = pathname;                      /* BC5 keeps the caller's pointer, not a copy */
   return findnext(fileinfo);
}

/* ---- start of WinMain (gwMain.cpp, clang only) ----
   ucrt ends the process on an invalid parameter (fclose(NULL), a bad format) where the Borland RTL returned an error:
   a handler that returns makes ucrt return the error code (EINVAL) instead.  Then the x87 control word of 1.004 (see
   port_fpu_set_1004 in borland_rtl.h). */
static void __cdecl port_invalid_parameter(const wchar_t *e, const wchar_t *f, const wchar_t *file, unsigned int line,
                                           uintptr_t r)
{
   (void)e; (void)f; (void)file; (void)line; (void)r;
}

/* ---- Borland's _ErrorMessage (BC5 SOURCE/MISC/WIN32/ERRORMSG.C), the path of a math error report ----
   1.004's __matherr (0x6d27c4) formats "%s: %s error" (no newline in 1.004's string at file offset 0x343e18; the
   shipped _MATHERR.C has one) and calls _ErrorMessage (0x6d4238).  There _messagefile (0x745498) is 0 and nothing in
   src/ sets it; ___isGUI (0x6d7812) is the c0w32 byte 1, a link-time constant, so every 1.004 process, the dedicated
   server included, takes the message box branch: MessageBoxA(NULL, text, exe name after the last '\\' or ':' of an
   80-byte GetModuleFileNameA, mbModalFlag() | MB_ICONSTOP | MB_SETFOREGROUND); mbModalFlag (0x6d41f0) gives
   MB_TASKMODAL on NT, else MB_TASKMODAL if the thread has a window, MB_SYSTEMMODAL if not.  port_is_gui 0 gives the
   console branch (CRLF, text, CRLF to the standard error handle), which the float gate compares with a bcc32 -WC probe;
   port_messagebox lets a test see the box's arguments without a window.  The _messagefile branch is not reproduced. */
unsigned char port_is_gui = 1;
/* defined in borland_float.c; weak here so that a test linking borland_rtl.c alone still links (the address is 0 then) */
extern void (__cdecl *port_matherr_report)(const char *text) __attribute__((weak));
/* stable build: the full-error hook (borland_float.c) and the game's console logger (console.cpp); weak for
   the same reason (a test without the game links; the address is 0 then and math errors are reported nowhere) */
extern void (__cdecl *port_matherr_log)(int why, const char *fun, double arg1, double arg2, double retval) __attribute__((weak));
extern void __cdecl ssMathErrLog(int why, const char *fun, double arg1, double arg2, double retval) __attribute__((weak));
int (WINAPI *port_messagebox)(HWND, LPCSTR, LPCSTR, UINT) = MessageBoxA;

static BOOL CALLBACK port_threadHasWnd(HWND h, LPARAM has) { (void)h; *(BOOL *)has = TRUE; return FALSE; }

unsigned port_mb_modal_flag(void)
{
   BOOL has = FALSE;
   if (!(HIWORD(GetVersion()) & 0x8000))
      return MB_TASKMODAL;
   EnumThreadWindows(GetCurrentThreadId(), port_threadHasWnd, (LPARAM)&has);
   return has ? MB_TASKMODAL : MB_SYSTEMMODAL;
}

void __cdecl port_error_message(const char *s)
{
   if (port_is_gui) {
      char filename[80];
      char *progname;
      GetModuleFileNameA(NULL, filename, sizeof(filename));
      filename[sizeof(filename) - 1] = 0;   /* a path of 80 or more: Windows Vista and later end the cut text with 0,
                                               wine does not (measured), Borland's code then reads past the array */
      if ((progname = strrchr(filename, '\\')) == NULL && (progname = strrchr(filename, ':')) == NULL)
         progname = filename;
      else
         progname++;
      port_messagebox(NULL, s, progname, port_mb_modal_flag() | MB_ICONSTOP | MB_SETFOREGROUND);
   } else {
      DWORD nwritten;
      HANDLE herr = GetStdHandle(STD_ERROR_HANDLE);
      WriteFile(herr, "\r\n", 2, &nwritten, NULL);
      WriteFile(herr, s, (DWORD)strlen(s), &nwritten, NULL);
      WriteFile(herr, "\r\n", 2, &nwritten, NULL);
   }
}

void port_start_1004(void)
{
   _set_invalid_parameter_handler(port_invalid_parameter);
   /* stable build (math-error freeze fix): 1.004 reported math errors with port_error_message's modal box
      (above); a 192-AI City client froze in "acos: DOMAIN error".  Now they go to the game's rate-limited console
      logger and never to a box (no switch: a box that stops the game is never wanted).  port_error_message stays,
      for the tests that compare it with Borland's _ErrorMessage. */
   if (&port_matherr_log && &ssMathErrLog)
      port_matherr_log = ssMathErrLog;
   port_fpu_set_1004();
}

/* ---- a guarded block without SEH (ssCpuPreferences.cpp writePreferenceGuarded, clang only) ----
   Borland compiles `try { } except( EXCEPTION_EXECUTE_HANDLER ) { }` to an SEH frame; clang for i686 MinGW parses
   __try/__except but installs no handler (measured: a NULL write in __try kills the test program under wine).  Instead
   port_seh_begin arms a vectored handler for the calling thread, the caller does setjmp on BUF, and a fault in the
   block longjmps back (measured: caught twice in a row under wine, compat/tests/seh_test.c).  port_seh_end disarms
   and says whether the block faulted.  Only error codes (high bit set: access violation, illegal instruction, FPU
   faults: severity error 0xC..., not the customer bit) are taken.  The handler runs before every frame handler of the
   block, so it leaves alone what an inner frame or a debugger owns: informational codes (OutputDebugString's 0x40010006),
   warnings (0x80000001 guard page, 0x80000003 breakpoint, 0x80000004 single step) and customer codes (0xE06D7363 = an MSVC
   C++ throw inside a driver); Borland's except would only have seen those after the inner frames passed them on. */
static jmp_buf *portSehBuf;
static DWORD    portSehThread;
static PVOID    portSehHandler;
static int      portSehFaulted;

static LONG CALLBACK portSehVeh(PEXCEPTION_POINTERS p)
{
   if (portSehBuf && GetCurrentThreadId() == portSehThread && (p->ExceptionRecord->ExceptionCode & 0xE0000000u) == 0xC0000000u) {
      jmp_buf *b = portSehBuf;
      portSehBuf = 0;
      portSehFaulted = 1;
      longjmp(*b, 1);
   }
   return EXCEPTION_CONTINUE_SEARCH;
}

void port_seh_begin(jmp_buf *buf)
{
   if (!portSehHandler)
      portSehHandler = AddVectoredExceptionHandler(1, portSehVeh);
   portSehThread = GetCurrentThreadId();
   portSehFaulted = 0;
   portSehBuf = buf;
}

int port_seh_end(void)
{
   portSehBuf = 0;
   return portSehFaulted;
}
