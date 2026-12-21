/* matherr_test.c - the math error report of the clang build against Borland's.  Built by bcc32 -WC (cw32mt: __matherr
 * -> _ErrorMessage, console branch: CRLF text CRLF on standard error) and by clang + borland_float.c + borland_rtl.c,
 * where port_start_1004 must point port_matherr_report at port_error_message and the box branch (port_is_gui 1, as
 * 1.004's ___isGUI) goes to a capture instead of MessageBoxA: the capture writes the text on standard error in the
 * console form (CRLF text CRLF) and "BOX hwnd|title|flags" on standard output.  Both builds print the return value and
 * errno of each call on standard output.  run_matherr_test.sh diffs the two outputs and checks the box arguments. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#ifdef __BORLANDC__
#include <float.h>
static void setcw(unsigned short w) { _control87(w, 0xFFFF); }
#else
#include <windows.h>
#include "borland_rtl.h"
extern int (WINAPI *port_messagebox)(HWND, LPCSTR, LPCSTR, UINT);
static int WINAPI capture(HWND h, LPCSTR text, LPCSTR title, UINT flags)
{
   DWORD n; HANDLE e = GetStdHandle(STD_ERROR_HANDLE);
   WriteFile(e, "\r\n", 2, &n, NULL); WriteFile(e, text, (DWORD)strlen(text), &n, NULL); WriteFile(e, "\r\n", 2, &n, NULL);
   fprintf(stdout, "BOX %08lx|%s|0x%x\n", (unsigned long)(UINT_PTR)h, title, flags);
   fflush(stdout);
   return IDOK;
}
static void setcw(unsigned short w) { __asm__ __volatile__("fnclex\n\tfldcw %0" : : "m"(w)); }
#endif

static void show(const char *what, double r)
{
   unsigned char b[8]; int i;
   memcpy(b, &r, 8);
   printf("%-18s ", what);
   for (i = 7; i >= 0; i--) printf("%02x", b[i]);
   printf(" errno %d\n", errno);
   fflush(stdout);
}

#define T(name, call) do { errno = 0; setcw(0x0F7F); r = call; show(name, r); } while (0)

int main(void)
{
   double r;
#ifndef __BORLANDC__
   port_messagebox = capture;
   port_start_1004();
   printf("report hook: %s\n", port_matherr_report == port_error_message ? "port_error_message" : "OTHER");
#else
   printf("report hook: port_error_message\n");
#endif
   fflush(stdout);
   T("acos(2)", acos(2.0));
   T("acos(-1.5)", acos(-1.5));
   T("asin(3)", asin(3.0));
   T("sqrt(-1)", sqrt(-1.0));
   T("log(-1)", log(-1.0));
   T("log(0)", log(0.0));
   T("exp(1000)", exp(1000.0));
   T("exp(-1000)", exp(-1000.0));
   T("pow(0,-2)", pow(0.0, -2.0));
   T("pow(-8,0.5)", pow(-8.0, 0.5));
   T("pow(10,400)", pow(10.0, 400.0));
   T("pow(10,-400)", pow(10.0, -400.0));
   T("sin(1e300)", sin(1e300));
   T("cos(1e300)", cos(1e300));
   T("tan(1e300)", tan(1e300));
   T("atan2(0,0)", atan2(0.0, 0.0));
   T("fmod(1,0)", fmod(1.0, 0.0));
   T("acos(0.5)", acos(0.5));
   return 0;
}
