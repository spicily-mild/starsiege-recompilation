/* seh_test.c - the guarded block of borland_rtl.c (port_seh_begin / setjmp / port_seh_end, used by ssCpuPreferences.cpp
 * in place of Borland's __try/__except) with the handler filter as it is: clang only, run by run_seh_test.sh, whose
 * expected output is written in the script.  An access violation is caught twice in a row (and a block without a fault
 * still finishes after it); OutputDebugString's 0x40010006, a breakpoint 0x80000003 and an MSVC C++ throw 0xE06D7363
 * raised inside the block are NOT taken (a later vectored handler here, standing for the inner frame or debugger that
 * owns them, sees them and continues); a fault raised after port_seh_end is not taken either; an integer divide by zero
 * (0xC0000094) is taken. A guard-page code 0x80000001 is not taken. */
#include <stdio.h>
#include <windows.h>
#include "borland_rtl.h"

static volatile int *nullp = 0;
static volatile int zero = 0;
static DWORD seen[8]; static int nseen;

static LONG CALLBACK owner(PEXCEPTION_POINTERS p)
{
   DWORD c = p->ExceptionRecord->ExceptionCode;
   if (c == 0xE06D7363u || c == 0x80000003u || c == 0x80000001u || c == 0x40010006u || c == 0xC0000005u) {
      if (nseen < 8) seen[nseen++] = c;
      /* wine (as Windows) reports a breakpoint with Eip one byte back (on the int3); measured: continuing without the
         step forward lands inside the RaiseException return and faults, which the port's handler then takes */
      if (c == 0x80000003u) p->ContextRecord->Eip++;
      if (p->ExceptionRecord->ExceptionFlags == 0) return EXCEPTION_CONTINUE_EXECUTION;   /* RaiseException: continuable */
   }
   return EXCEPTION_CONTINUE_SEARCH;
}

static int block(int what, volatile int *ok)
{
   jmp_buf jb;
   int r = 0;
   *ok = 0;
   port_seh_begin(&jb);
   if (setjmp(jb) == 0) {
      switch (what) {
      case 1: *nullp = 1; break;
      case 2: OutputDebugStringA("seh_test\n"); break;
      case 3: RaiseException(0xE06D7363u, 0, 0, 0); break;
      case 4: RaiseException(0x80000003u, 0, 0, 0); break;
      case 5: r = 7 / zero; break;
      case 6: RaiseException(0x80000001u, 0, 0, 0); break;
      }
      *ok = 1;
   }
   if (port_seh_end()) r = -1;
   return r;
}

int main(void)
{
   static const char *const name[] = { "no fault", "access violation", "OutputDebugString", "0xE06D7363 throw",
                                        "0x80000003 breakpoint", "divide by zero",
                                        "0x80000001 guard page" };
   static const int order[] = { 0, 1, 1, 0, 2, 3, 4, 6, 5, 0 };
   volatile int ok; int i, k, r;
   AddVectoredExceptionHandler(0, owner);
   for (i = 0; i < (int)(sizeof order / sizeof order[0]); i++) {
      nseen = 0;
      r = block(order[i], &ok);
      printf("%s: %s ok=%d owner saw", name[order[i]], r == -1 ? "taken" : "not taken", ok);
      for (k = 0; k < nseen; k++) printf(" %08lx", (unsigned long)seen[k]);
      printf("\n");
   }
   nseen = 0;
   RaiseException(0xC0000005u, 0, 0, 0);   /* after port_seh_end: the port's handler must pass it on */
   printf("0xC0000005 raised outside a block: owner saw");
   for (k = 0; k < nseen; k++) printf(" %08lx", (unsigned long)seen[k]);
   printf("\n");
   return 0;
}
