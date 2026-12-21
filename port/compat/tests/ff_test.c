/* ff_test.c - gate for findfirst/findnext and struct ffblk of port/compat/borland_rtl.c against the BC5 RTL.
   usage: ff_test setup DIR   (creates the test files and sets their attributes; run once, by either build)
          ff_test list DIR    (prints the layout and every search; the Borland and clang outputs must be identical) */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <windows.h>
#ifdef __clang__
#include "borland_rtl.h"
#else
#include <dir.h>
#include <dos.h>
#endif
static void mk(const char *dir, const char *name, int size, DWORD attr)
{
   char p[512]; FILE *f; int i;
   sprintf(p, "%s\\%s", dir, name);
   SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
   f = fopen(p, "wb");
   for (i = 0; i < size; i++) fputc('a' + i % 26, f);
   fclose(f);
   if (attr) SetFileAttributesA(p, attr);
}
static void search(const char *dir, const char *pat, int attrib, struct ffblk *ff)
{
   char p[512]; int done, n = 0;
   sprintf(p, "%s\\%s", dir, pat);
   printf("search %s attrib %02x:", pat, attrib);
   for (done = findfirst(p, ff, attrib); !done && n < 50; done = findnext(ff), n++)
      printf(" [%s a=%lx s=%ld t=%04x d=%04x]", ff->ff_name, (unsigned long)ff->ff_attrib, (long)ff->ff_fsize,
             (unsigned)ff->ff_ftime, (unsigned)ff->ff_fdate);
   printf(" end=%d n=%d\n", done, n);
}
int main(int argc, char **argv)
{
   struct ffblk ff, ff2;
   const char *d;
   int done;
   char p[512];
   if (argc < 3) return 2;
   d = argv[2];
   if (!strcmp(argv[1], "setup")) {
      char s[512]; sprintf(s, "%s\\subdir.dat", d); CreateDirectoryA(s, NULL);
      sprintf(s, "%s\\hiddendir", d); CreateDirectoryA(s, NULL); SetFileAttributesA(s, FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_DIRECTORY);
      mk(d, "plain.dat", 10, 0);
      mk(d, "a very long file name that is longer than thirteen.dat", 20, 0);
      mk(d, "hidden.dat", 30, FILE_ATTRIBUTE_HIDDEN);
      mk(d, "system.dat", 40, FILE_ATTRIBUTE_SYSTEM);
      mk(d, "readonly.dat", 50, FILE_ATTRIBUTE_READONLY);
      mk(d, "hidsys.dml", 60, FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM);
      mk(d, "archive.dml", 70, FILE_ATTRIBUTE_ARCHIVE);
      mk(d, "UPPER.DML", 80, 0);
      return 0;
   }
   printf("sizeof %d reserved %d fsize %d attrib %d ftime %d fdate %d name %d namesize %d\n", (int)sizeof(struct ffblk),
          (int)offsetof(struct ffblk, ff_reserved), (int)offsetof(struct ffblk, ff_fsize), (int)offsetof(struct ffblk, ff_attrib),
          (int)offsetof(struct ffblk, ff_ftime), (int)offsetof(struct ffblk, ff_fdate), (int)offsetof(struct ffblk, ff_name),
          (int)sizeof(ff.ff_name));
   search(d, "*.dat", 0, &ff);
   search(d, "*.dml", 0, &ff);                      /* same ffblk again, as main.cpp deleteStaleDataFiles */
   search(d, "*", 0, &ff2);
   search(d, "*", FA_HIDDEN, &ff2);
   search(d, "*", FA_SYSTEM, &ff2);
   search(d, "*", FA_DIREC, &ff2);
   search(d, "*", FA_RDONLY|FA_ARCH, &ff2);
   search(d, "*", FA_HIDDEN|FA_SYSTEM|FA_DIREC, &ff);
   search(d, "*.none", 0, &ff);
   search(d, "nosuchdir\\*.dat", 0, &ff);
   sprintf(p, "%s\\*.dat", d);                      /* restart a search in the middle */
   done = findfirst(p, &ff, 0);
   printf("restart first=%d [%s]", done, done ? "" : ff.ff_name);
   done = findfirst(p, &ff, 0);
   printf(" again=%d [%s]", done, done ? "" : ff.ff_name);
   done = findnext(&ff);
   printf(" next=%d [%s]\n", done, done ? "" : ff.ff_name);
   return 0;
}
