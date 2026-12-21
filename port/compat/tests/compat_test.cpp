// compat_test.cpp - gate for port/compat/borland_rtl.c and port_rtti_name.cpp.
// Built with bcc32 5.02 it prints what the Borland RTL does; built with clang++ plus the compat objects it prints what
// the port does.  The two outputs must be identical (diff).  Run: see port/compat/tests/run_compat_test.sh.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <typeinfo>
#ifndef __BORLANDC__
#include "borland_rtl.h"
#endif

struct Player { virtual ~Player() {} };
struct Outer { struct Inner { virtual ~Inner() {} }; };
template <class T> struct Vec { T t; };
class SimObject { public: virtual ~SimObject() {} };
class GameBase : public SimObject {};

static unsigned lcg = 7;
static unsigned nextData() { lcg = lcg * 1103515245u + 12345u; return lcg >> 8; }
struct Rec { int key; int id; };
static int __cdecl cmpRec(const void *a, const void *b) { return ((const Rec *)a)->key - ((const Rec *)b)->key; }

static const char *nameOf(const char *raw, char *buf)
{
#ifdef __BORLANDC__
   strcpy(buf, raw);
   return buf;
#else
   return port_rtti_name(raw, buf, 256);
#endif
}

int main()
{
   int i, n, c; char buf[256];
   unsigned h;
   // rand
   printf("rand:"); for (i = 0; i < 8; i++) printf(" %d", rand()); printf("\n");
   for (unsigned s = 0; s < 5; s++) { srand(s * 977u); h = 0; for (i = 0; i < 10000; i++) h = h * 31u + (unsigned)rand(); printf("rand srand(%u) hash %08x\n", s * 977u, h); }
   // qsort: many sizes, few distinct keys (equal elements decide the order)
   static Rec r[300];
   for (n = 0; n < 300; n += (n < 20 ? 1 : 37)) {
      for (c = 1; c <= 7; c += 3) {
         for (i = 0; i < n; i++) { r[i].key = (int)(nextData() % (unsigned)c); r[i].id = i; }
         qsort(r, n, sizeof(Rec), cmpRec);
         h = 0; for (i = 0; i < n; i++) h = h * 131u + (unsigned)r[i].id;
         printf("qsort n=%d keys=%d hash %08x\n", n, c, h);
      }
   }
   // stricmp / strnicmp signs over all byte pairs
   int neg = 0, pos = 0, zero = 0; h = 0;
   for (i = 1; i < 256; i++) for (c = 1; c < 256; c++) {
      char a[3] = { (char)i, 'x', 0 }, b[3] = { (char)c, 'x', 0 };
      int s = stricmp(a, b); s = (s > 0) - (s < 0); if (s < 0) neg++; else if (s > 0) pos++; else zero++; h = h * 3u + (unsigned)(s + 1);
   }
   printf("stricmp pairs neg %d pos %d zero %d hash %08x\n", neg, pos, zero, h);
   neg = pos = zero = 0; h = 0;
   for (i = 1; i < 256; i++) for (c = 1; c < 256; c++) {
      char a[3] = { 'q', (char)i, 0 }, b[3] = { 'Q', (char)c, 0 };
      int s = strnicmp(a, b, 2); s = (s > 0) - (s < 0); if (s < 0) neg++; else if (s > 0) pos++; else zero++; h = h * 3u + (unsigned)(s + 1);
   }
   printf("strnicmp pairs neg %d pos %d zero %d hash %08x\n", neg, pos, zero, h);
   { static const unsigned char hv[] = { 0x01, 0x41, 0x61, 0x7f, 0x80, 0xc0, 0xe0, 0xff };
     printf("strnicmp values:");
     for (i = 0; i < 8; i++) for (c = 0; c < 8; c++) { char a[2] = { (char)hv[i], 0 }, b[2] = { (char)hv[c], 0 }; printf(" %d", strnicmp(a, b, 1)); }
     printf("\n"); }
   printf("strnicmp(\"abcd\",\"ABCE\",3) %d stricmp(\"a\",\"\") sign %d\n", strnicmp("abcd", "ABCE", 3), stricmp("a", "") > 0);
   // typeid names
   Player p; Outer::Inner oi; GameBase g; SimObject *so = &g; Vec<int> v; Vec< Vec<char> > vv;
   printf("typeid: [%s]", nameOf(typeid(p).name(), buf)); printf(" [%s]", nameOf(typeid(oi).name(), buf));
   printf(" [%s]", nameOf(typeid(*so).name(), buf)); printf(" [%s]", nameOf(typeid(v).name(), buf));
   printf(" [%s]\n", nameOf(typeid(vv).name(), buf));
   return 0;
}
