/* rtl_probe.c - prints how the C runtime behaves on cases the Starsiege tree may depend on.
   Built twice, with Borland C++ 5.02 (bcc32 -WC) and with clang/llvm-mingw (ucrt); the two outputs are diffed.
   No game code, no game data. See port/notes/RUNTIME_DIFFERENCES.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <float.h>

static void hexd(const char *what, double d) { unsigned char *b = (unsigned char *)&d; int i;
   printf("%-22s ", what); for (i = 7; i >= 0; i--) printf("%02x", b[i]); printf("  %.17g\n", d); }
static void hexf(const char *what, float f) { unsigned u; memcpy(&u, &f, 4); printf("%-22s %08x  %.9g\n", what, u, f); }

typedef struct { int key; int id; } Rec;
static int cmpRec(const void *a, const void *b) { return ((const Rec *)a)->key - ((const Rec *)b)->key; }

int main(int argc, char **argv)
{
   int i; char buf[128]; void *p;
   volatile float vf; volatile double vd;
   Rec r[13];
   setvbuf(stdout, NULL, _IONBF, 0);
   if (argc > 1 && strcmp(argv[1], "chop") == 0) { /* the control word 1.004 runs with after its first __ftol */
#ifdef __BORLANDC__
      _control87(0x0f7f, 0xffff);
#else
      unsigned short cw = 0x0f7f; __asm__ volatile("fldcw %0" : : "m"(cw));
#endif
   }
#ifdef __BORLANDC__
   else if (argc > 1) _control87(MCW_EM, MCW_EM); /* "mask": run the overflow and out-of-range cases without traps */
   printf("Borland start-up control word 0x%04x (argument given: masked)\n", _control87(0, 0));
#endif
   printf("sizeof long double %d, time_t %d, wchar_t %d\n", (int)sizeof(long double), (int)sizeof(time_t), (int)sizeof(wchar_t));
   printf("RAND_MAX %d\n", RAND_MAX);
   printf("rand (no srand):"); for (i = 0; i < 6; i++) printf(" %d", rand()); printf("\n");
   srand(12345); printf("rand (srand 12345):"); for (i = 0; i < 6; i++) printf(" %d", rand()); printf("\n");
   for (i = 0; i < 13; i++) { r[i].key = (i * 7) % 3; r[i].id = i; }
   qsort(r, 13, sizeof(Rec), cmpRec);
   printf("qsort equal keys (key:id):"); for (i = 0; i < 13; i++) printf(" %d:%d", r[i].key, r[i].id); printf("\n");
   printf("stricmp(\"_a\",\"Aa\") sign %d, stricmp(\"[\",\"a\") sign %d, strnicmp(\"abc_\",\"ABCa\",4) sign %d\n",
      (stricmp("_a", "Aa") > 0) - (stricmp("_a", "Aa") < 0), (stricmp("[", "a") > 0) - (stricmp("[", "a") < 0),
      (strnicmp("abc_", "ABCa", 4) > 0) - (strnicmp("abc_", "ABCa", 4) < 0));
   hexd("atof(\"0x10\")", atof("0x10"));
   hexd("atof(\"inf\")", atof("inf"));
   hexd("atof(\"nan\")", atof("nan"));
   hexd("atof(\"1e400\")", atof("1e400"));
   hexd("atof(\"1e-400\")", atof("1e-400"));
   hexd("atof(\"0.1\")", atof("0.1"));
   hexd("atof(\"3.14159265358979\")", atof("3.14159265358979"));
   hexd("atof(\"123456.789e-3\")", atof("123456.789e-3"));
   hexd("atof(\"2.2250738585072011e-308\")", atof("2.2250738585072011e-308"));
   hexf("(float)atof(\"0.3\")", (float)atof("0.3"));
   { char *e; double d = strtod("1.5f", &e); printf("strtod(\"1.5f\") %g rest \"%s\"\n", d, e); d = strtod("  -.5e", &e); printf("strtod(\"  -.5e\") %g rest \"%s\"\n", d, e); }
   printf("atoi(\"4294967296\") %d atoi(\"-2147483649\") %d atoi(\"99999999999\") %d atol(\"0x1F\") %ld strtol(\"0x1F\",0,0) %ld\n",
      atoi("4294967296"), atoi("-2147483649"), atoi("99999999999"), atol("0x1F"), strtol("0x1F", 0, 0));
   sprintf(buf, "%g|%e|%.0f|%.0f|%5.1f|%f|%x|%.3g|%G", 1e-5, 12345.678, 2.5, 3.5, 0.05, -0.0, -1, 0.0001234, 1e20); printf("printf: %s\n", buf);
   sprintf(buf, "%s|%5s|%-5d|%+d|%#x|%#o|%c|%%|%.2s", (char *)0, "ab", 7, 7, 255, 8, 65, "abc"); printf("printf2: %s\n", buf);
   sprintf(buf, "%.20f|%.15g|%f", 0.1, 1.0 / 3.0, 1e300 * 10); printf("printf3: %s\n", buf);
   { float f = 0; int x = 0, n = 0; char s[16]; n = sscanf("1.5abc 0x1f zz", "%f%s", &f, s); printf("sscanf n=%d f=%g s=%s\n", n, f, s);
     n = sscanf("ff", "%x", &x); printf("sscanf %%x n=%d x=%d\n", n, x); n = sscanf("", "%d", &x); printf("sscanf empty n=%d\n", n); }
   itoa(-5, buf, 16); printf("itoa(-5,16) %s ", buf); itoa(-5, buf, 10); printf("itoa(-5,10) %s\n", buf);
   p = malloc(0); printf("malloc(0) %s\n", p ? "non-NULL" : "NULL"); free(p);
   p = realloc(NULL, 10); printf("realloc(NULL,10) %s\n", p ? "non-NULL" : "NULL");
   p = realloc(p, 0); printf("realloc(p,0) %s\n", p ? "non-NULL" : "NULL");
   vf = 3e9f; printf("(int)3e9f %d ", (int)vf); vf = -3e9f; printf("(int)-3e9f %d ", (int)vf); vf = 3e9f; printf("(unsigned)3e9f %u ", (unsigned)vf);
   vd = 1e20; printf("(int)1e20 %d ", (int)vd); vd = -0.7; printf("(int)-0.7 %d ", (int)vd); vf = 2.5f; printf("(int)2.5f %d\n", (int)vf);
   hexd("sin(1e6)", sin(1e6)); hexd("cos(0.5)", cos(0.5)); hexd("tan(1.2)", tan(1.2)); hexd("atan2(1,3)", atan2(1.0, 3.0));
   hexd("pow(1.1,10.3)", pow(1.1, 10.3)); hexd("exp(2.5)", exp(2.5)); hexd("log(7)", log(7.0)); hexd("sqrt(2)", sqrt(2.0));
   hexd("fmod(10.3,3)", fmod(10.3, 3.0)); hexd("acos(0.3)", acos(0.3)); hexd("asin(0.3)", asin(0.3)); hexd("floor(-2.5)", floor(-2.5));
   hexd("log10(3)", log10(3.0)); hexd("sinh(0.5)", sinh(0.5));
   hexf("sinf-ish (float)sin(1.3f)", (float)sin(1.3f));
   { time_t t = 0; struct tm *tm = gmtime(&t); printf("gmtime(0) %d-%d-%d %d:%d\n", tm->tm_year, tm->tm_mon, tm->tm_mday, tm->tm_hour, tm->tm_min); }
   { char s[] = "a,,b, c"; char *t = strtok(s, ", "); printf("strtok:"); while (t) { printf(" [%s]", t); t = strtok(NULL, ", "); } printf("\n"); }
   return 0;
}
