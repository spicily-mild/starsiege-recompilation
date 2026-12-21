/* heap_test.c - heapcheck() and the <alloc.h> heap constants, Borland C++ 5.02 (cw32mt) against the port
 * (borland_rtl.h/.c).  The game uses heapcheck() != _HEAPCORRUPT (stringTable.cpp asserts, esBasePlugin.cpp heapCheck
 * command); the other constants are printed so that a use added later meets Borland's values.  run_heap_test.sh diffs. */
#include <stdio.h>
#include <stdlib.h>
#ifdef __BORLANDC__
#include <alloc.h>
#else
#include "borland_rtl.h"
#endif
#define P(n) printf("%-12s %d\n", #n, (int)(n))
int main(void)
{
   void *a, *b;
   printf("heapcheck at start %d\n", heapcheck());
   a = malloc(100); b = malloc(5000);
   printf("heapcheck with 2 blocks %d\n", heapcheck());
   free(a);
   printf("heapcheck after a free %d\n", heapcheck());
   free(b);
   printf("heapcheck != _HEAPCORRUPT %d\n", heapcheck() != _HEAPCORRUPT);
   P(_HEAPCORRUPT); P(_HEAPEMPTY); P(_HEAPOK); P(_FREEENTRY); P(_USEDENTRY); P(_HEAPEND); P(_BADNODE); P(_BADVALUE);
   return 0;
}
