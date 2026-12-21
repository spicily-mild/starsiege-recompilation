// forscope_err.cpp - must NOT compile under Borland with the game flags (run_forscope_test.sh): the for variable is out of scope after its loop
#include <stdio.h>
int main() {
  for (int q = 3; q < 9; q++) if (q == 5) break;
  printf("q=%d\n", q);
  return 0;
}
