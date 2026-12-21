// forscope_test.cpp - the old for scope under Borland 5.02 with the game flags (-5 -O2 -a4 -ff -k- -x- -pr -Jg -V -P) and clang: after the loop the name means the outer local, the global, the member (run_forscope_test.sh)
#include <stdio.h>
int i = 100;                 // global of the same name
struct M { int k; int f(); };
int M::f() { for (int k = 7; k < 8; k++) ; return k; }   // member k vs for k
int main() {
  int j = 1;
  { for (int j = 5; j < 6; j++) ; printf("after-loop j=%d\n", j); }
  for (int i = 3; i < 4; i++) ;
  printf("after-loop i=%d\n", i);
  M m; m.k = 42; printf("member k: %d\n", m.f());
  return 0;
}
