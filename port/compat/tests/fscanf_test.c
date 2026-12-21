/* fscanf_test.c - gate of port_fscanf/port_vfscanf (borland_float.c) against Borland C++ 5.02's fscanf (cw32mt).
 * Built by bcc32 (-WC) and by clang + borland_float.o (-include borland_float.h, so fscanf is port_fscanf).
 *   fscanf_test setup   writes the input files into fs\ (binary writes: the bytes are exact)
 *   fscanf_test run     opens each file (text "r" unless marked "rb"), runs its fscanf calls, prints every return value
 *                       and every argument slot that was written (hex), then what fgetc still reads (pushed-back and
 *                       unread bytes) and feof.  The output of the two builds must be identical (run_fscanf_test.sh).
 * Cases: the three formats of LSMapper.cpp 209/222/232 with its fgets loop (CR LF and LF files), a short file, a bad
 * token, EOF in the middle of a token, a lone CR, ^Z, a 0xFF and a 0 byte, binary mode, an empty file, %s %c %[ %n,
 * a literal mismatch; fgets (port_fgets) over seven files, "r" and "rb", buffer sizes 256, 5 and 2. */
#include <stdio.h>
#include <string.h>

#define RULEFMT "%d,%f,%f,%f,%f,%f,%d,%f,%f,%f,%f,%f,%d\n"

typedef struct { const char *name; const char *bytes; int len; const char *mode; const char *fmts[4]; } Case;

#define S(x) x, (int)(sizeof(x) - 1)
static const Case cases[] = {
   { "rule_crlf", S("1,0.5,100.25,50,10,1.5,2,0,45.5,20,5,0.75,3\r\n7,-1e2,3.25e+1,0.1,1e-3,.5,0,1.,2.5,3,4,5,6\r\n"), "r",
     { RULEFMT, RULEFMT, RULEFMT, 0 } },
   { "rule_lf", S("1,0.5,100.25,50,10,1.5,2,0,45.5,20,5,0.75,3\n7,-1e2,3.25e+1,0.1,1e-3,.5,0,1.,2.5,3,4,5,6\n"), "r",
     { RULEFMT, RULEFMT, RULEFMT, 0 } },
   { "int_nl", S("42\r\n\r\n  \t17\r\nx"), "r", { "%d\n", "%d\n", "%d\n", 0 } },
   { "short", S("12"), "r", { "%d\n", "%d\n", 0 } },
   { "empty", S(""), "r", { "%d\n", "%s", 0 } },
   { "bad_token", S("1,abc,3\n"), "r", { RULEFMT, "%s", 0 } },
   { "bad_float", S("5,1.5x,2\n"), "r", { RULEFMT, "%s", 0 } },
   { "eof_exp", S("1,2.5e"), "r", { RULEFMT, 0 } },
   { "eof_exps", S("1,2.5e+"), "r", { RULEFMT, 0 } },
   { "eof_sign", S("-"), "r", { "%d", 0 } },
   { "eof_hex", S("0x"), "r", { "%i", "%d", 0 } },
   { "eof_dot", S("3,."), "r", { "%d,%f", 0 } },
   { "lone_cr", S("1\r2\n3\r\r\n4"), "r", { "%d", "%d", "%d", 0 } },
   { "lone_cr_s", S("ab\rcd ef"), "r", { "%s", "%s", 0 } },
   { "ctrl_z", S("5\x1a" "6\n"), "r", { "%d", "%d", 0 } },
   { "ctrl_z_rb", S("5\x1a" "6\n"), "rb", { "%d", "%d", 0 } },
   { "crlf_rb", S("1\r\n2\r\n"), "rb", { "%d\n", "%d\n", "%c", 0 } },
   { "ff_s", S("ab\xff" "cd 7"), "r", { "%s", "%d", 0 } },
   { "ff_d", S("12\xff" "3"), "r", { "%d", "%c", 0 } },
   { "ff_lit", S("1\xff" "2"), "r", { "%d,%d", "%c", 0 } },
   { "nul_s", S("ab\0cd 7"), "r", { "%s", "%s", "%d", 0 } },
   { "nul_d", S("4\0" "5"), "r", { "%d", "%c", "%d", 0 } },
   { "chars", S("  xy[abc]def 9z"), "r", { "%c%c", "[%[abc]]%n%3c", "%*s %d%n", "%[^z]" } },
   { "lit_miss", S("10;20"), "r", { "%d,%d", "%c", 0 } },
   { "high", S("\xe9t\xe9 -0 +5 1e400 1e-400"), "r", { "%s %d %d %f %f", 0 } },
};

static void put(const char *name, const char *b, int len)
{
   char path[64]; FILE *f;
   sprintf(path, "fs\\%s.txt", name);
   f = fopen(path, "wb");
   if (!f) { printf("cannot write %s\n", path); return; }
   fwrite(b, 1, len, f);
   fclose(f);
}

static void hex(const unsigned char *p, int n)
{
   int i;
   for (i = 0; i < n; i++) printf("%02x", p[i]);
}

/* LSMapper::loadRules: the fgets loop, then fscanf "%d\n" twice and the rule format (LSMapper.cpp 190-250) */
static int ieq(const char *a, const char *b)
{
   for (;; a++, b++) {
      int x = *a, y = *b;
      if (x >= 'a' && x <= 'z') x -= 32;
      if (y >= 'a' && y <= 'z') y -= 32;
      if (x != y) return 0;
      if (!x) return 1;
   }
}
static void lsmapper(const char *name)
{
   char path[64], buff[256]; FILE *fp; int version = -7, numRules = -7, r, i;
   sprintf(path, "fs\\%s.txt", name);
   printf("== loadRules %s\n", name);
   fp = fopen(path, "r");
   if (!fp) { printf("open failed\n"); return; }
   do { if (!fgets(buff, 256, fp)) { printf("no VERSION\n"); fclose(fp); return; } } while (!ieq(buff, "VERSION\n"));
   r = fscanf(fp, "%d\n", &version);
   printf("version r=%d v=%d\n", r, version);
   do { if (!fgets(buff, 256, fp)) { printf("no NUMRULES\n"); fclose(fp); return; } } while (!ieq(buff, "NUMRULES\n"));
   r = fscanf(fp, "%d\n", &numRules);
   printf("numRules r=%d n=%d\n", r, numRules);
   for (i = 0; numRules > 0 && i < 8; numRules--, i++) {
      struct { int g; float a[5]; int ah; float s[5]; int as; } rule;
      memset(&rule, 0xCC, sizeof rule);
      r = fscanf(fp, RULEFMT, &rule.g, &rule.a[0], &rule.a[1], &rule.a[2], &rule.a[3], &rule.a[4], &rule.ah,
                 &rule.s[0], &rule.s[1], &rule.s[2], &rule.s[3], &rule.s[4], &rule.as);
      printf("rule %d r=%d ", i, r);
      hex((const unsigned char *)&rule, sizeof rule);
      printf("\n");
   }
   printf("rest:");
   while ((r = fgetc(fp)) != EOF) printf(" %02x", r);
   printf(" eof=%d\n", feof(fp) != 0);
   fclose(fp);
}

/* fgets (port_fgets, FGETS.C): each file read line by line with buffer sizes 256, 5 and 2, in "r" and "rb".  n == 1 is
   left out: Borland's buffered path stores one character and the NUL there (two bytes); LSMapper passes 256. */
static const Case gcases[] = {
   { "g_crlf", S("VERSION\r\n2\r\nNUMRULES\r\n"), "", { 0 } },
   { "g_lonecr", S("VER\rSION\r\nab\r\r\ncd\r"), "", { 0 } },
   { "g_ctrlz", S("ab\x1a" "cd\n"), "", { 0 } },
   { "g_empty", S(""), "", { 0 } },
   { "g_noeol", S("abc"), "", { 0 } },
   { "g_long", S("abcdefghij\r\nk\n"), "", { 0 } },
   { "g_nul_ff", S("a\0b\xff\n\xff"), "", { 0 } },
};

static void fgets_cases(void)
{
   static const int sizes[3] = { 256, 5, 2 };
   static const char *modes[2] = { "r", "rb" };
   char path[64], buf[300]; FILE *fp; char *p;
   int c, m, z, k;
   for (c = 0; c < (int)(sizeof gcases / sizeof gcases[0]); c++)
      for (m = 0; m < 2; m++)
         for (z = 0; z < 3; z++) {
            sprintf(path, "fs\\%s.txt", gcases[c].name);
            printf("== fgets %s (%s) n=%d\n", gcases[c].name, modes[m], sizes[z]);
            fp = fopen(path, modes[m]);
            if (!fp) { printf("open failed\n"); continue; }
            for (k = 0; k < 16; k++) {
               memset(buf, 0xCC, sizeof buf);
               p = fgets(buf, sizes[z], fp);
               if (!p) { printf("NULL eof=%d\n", feof(fp) != 0); break; }
               printf("%s ", p == buf ? "s" : "?");
               hex((const unsigned char *)buf, sizes[z] < 16 ? sizes[z] + 1 : 16);
               printf(" eof=%d\n", feof(fp) != 0);
            }
            fclose(fp);
         }
}

#define LSFILE "; Landscape mapper rules\r\nversion\r\n2\r\nNUMRULES\r\n3\r\n" \
   "1,0.5,100.25,50,10,1.5,2,0,45.5,20,5,0.75,3\r\n7,-1e2,3.25e+1,0.1,1e-3,.5,0,1.,2.5,3,4,5,6\r\n" \
   "2,1,2,3,4,5,6,7,8,9,10,11,12"
#define LSFILE_LF "version\n2\nNUMRULES\n2\n1,0.5,100.25,50,10,1.5,2,0,45.5,20,5,0.75,3\n\n\n7,1,2,3,4,5,6,7,8,9,10,11\n"

int main(int argc, char **argv)
{
   int c, k, f, r, i;
   static unsigned char slot[13][32];
   if (argc > 1 && strcmp(argv[1], "setup") == 0) {
      for (c = 0; c < (int)(sizeof cases / sizeof cases[0]); c++) put(cases[c].name, cases[c].bytes, cases[c].len);
      put("ls_crlf", LSFILE, (int)sizeof(LSFILE) - 1);
      put("ls_lf", LSFILE_LF, (int)sizeof(LSFILE_LF) - 1);
      for (c = 0; c < (int)(sizeof gcases / sizeof gcases[0]); c++) put(gcases[c].name, gcases[c].bytes, gcases[c].len);
      return 0;
   }
   for (c = 0; c < (int)(sizeof cases / sizeof cases[0]); c++) {
      char path[64]; FILE *fp;
      sprintf(path, "fs\\%s.txt", cases[c].name);
      printf("== %s (%s)\n", cases[c].name, cases[c].mode);
      fp = fopen(path, cases[c].mode);
      if (!fp) { printf("open failed\n"); continue; }
      for (f = 0; f < 4 && cases[c].fmts[f]; f++) {
         memset(slot, 0xCC, sizeof slot);
         r = fscanf(fp, cases[c].fmts[f], slot[0], slot[1], slot[2], slot[3], slot[4], slot[5], slot[6], slot[7],
                    slot[8], slot[9], slot[10], slot[11], slot[12]);
         printf("fmt %d r=%d", f, r);
         for (k = 0; k < 13; k++) {
            for (i = 0; i < 32 && slot[k][i] == 0xCC; i++) ;
            if (i < 32) { printf(" [%d]", k); hex(slot[k], 16); }
         }
         printf(" eof=%d\n", feof(fp) != 0);
      }
      printf("rest:");
      for (k = 0; k < 24 && (r = fgetc(fp)) != EOF; k++) printf(" %02x", r);
      printf(" eof=%d\n", feof(fp) != 0);
      fclose(fp);
   }
   lsmapper("ls_crlf");
   lsmapper("ls_lf");
   fgets_cases();
   return 0;
}
