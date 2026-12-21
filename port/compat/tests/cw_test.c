/* cw_test.c - the x87 control word around the port's start-up and reset calls and around pow/exp.
 *   cw_test port   (clang only) the word after port_start_1004, port_fpu_set_1004 and port_fpu_ftol_1004, each called
 *                  with another word loaded first; run_cw_test.sh expects 0x0f7f three times.
 *   cw_test math   (both builds) for four start words (0x0f7f as 1.004 runs, 0x037f, 0x077f, 0x0b7f) and a list of
 *                  pow/exp arguments (integral and fractional pow paths, gamma-like values, zero, negative base,
 *                  domain, overflow, underflow): the word after the call and the result bits.  Borland's pow/exp
 *                  (cw32mt, F87EXP clears the rounding bits) against the port's (borland_float.c); diffed. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifdef __BORLANDC__
#include <float.h>
static void setcw(unsigned short w) { _control87(w, 0xFFFF); }
static unsigned short getcw(void) { return (unsigned short)_control87(0, 0); }
#else
#include "borland_rtl.h"
static void setcw(unsigned short w) { __asm__ __volatile__("fnclex\n\tfldcw %0" : : "m"(w)); }
static unsigned short getcw(void) { unsigned short c; __asm__ __volatile__("fnstcw %0" : "=m"(c)); return c; }
#endif

static const double powArgs[][2] = {
   { 2, 0.5 }, { 2, 2 }, { 2, -2 }, { 2.5, 3 }, { 0.5, 3.3 }, { 10, 0.25 }, { 0.5, 1.0 / 2.2 }, { 200.0 / 255, 1 / 1.6 },
   { 1.7, 2.2 }, { 0, 0 }, { 0, 2 }, { -2, 3 }, { -8, 1.0 / 3 }, { 10, 400 }, { 10, -400 }, { 1, 1e9 }, { 3, 0.0 }
};
static const double expArgs[] = { 1, 0, -1, 10.5, -0.001, 88.7, -1000, 1000 };

int main(int argc, char **argv)
{
   static const unsigned short starts[] = { 0x0F7F, 0x037F, 0x077F, 0x0B7F };
   int s, i;
   volatile double r;
   unsigned short w;
#ifndef __BORLANDC__
   if (argc > 1 && strcmp(argv[1], "port") == 0) {
      setcw(0x037F); port_start_1004();   printf("port_start_1004: 0x%04x\n", getcw());
      setcw(0x037F); port_fpu_set_1004(); printf("port_fpu_set_1004: 0x%04x\n", getcw());
      setcw(0x0B72); port_fpu_ftol_1004(); printf("port_fpu_ftol_1004: 0x%04x\n", getcw());
      return 0;
   }
#endif
   (void)argc; (void)argv;
   for (s = 0; s < 4; s++) {
      for (i = 0; i < (int)(sizeof powArgs / sizeof powArgs[0]); i++) {
         setcw(starts[s]);
         r = pow(powArgs[i][0], powArgs[i][1]);
         w = getcw();
         printf("start %04x pow(%d) cw %04x r %08lx%08lx\n", starts[s], i, w, ((unsigned long *)&r)[1], ((unsigned long *)&r)[0]);
      }
      for (i = 0; i < (int)(sizeof expArgs / sizeof expArgs[0]); i++) {
         setcw(starts[s]);
         r = exp(expArgs[i]);
         w = getcw();
         printf("start %04x exp(%d) cw %04x r %08lx%08lx\n", starts[s], i, w, ((unsigned long *)&r)[1], ((unsigned long *)&r)[0]);
      }
   }
   return 0;
}
