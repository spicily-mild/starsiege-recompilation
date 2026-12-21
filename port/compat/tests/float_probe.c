/* float_probe.c - the gate of borland_float.c.  Built twice: bcc32 5.02 (cw32mt, the RTL of 1.004) and clang with
   -include borland_float.h.  Reads the inputs float_gate.py writes, calls each function under one x87 control word,
   writes every result as raw bytes (80-bit for the math and atof results) or text; float_gate.py compares.  errno after
   each math call goes to OUTPREFIX_errno.bin; math error reports go to the standard error handle (Borland: its
   _ErrorMessage, console branch; clang: port_error_message with port_is_gui 0), which float_gate.py compares too.
   usage: float_probe MODE INDIR OUTPREFIX   (MODE: chop = 0x0F7F, the 1.004 word; near = 0x137F, round to nearest,
   all exceptions masked, the start-up phase before the first __ftol).  No game code, no game data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>

static unsigned short gCW;
#ifdef __BORLANDC__
#include <float.h>
static void setcw(void) { _control87(gCW, 0xFFFF); }
static unsigned short getcw(void) { return (unsigned short)_control87(0, 0); }
#else
static void setcw(void) { __asm__ __volatile__("fnclex\n\tfldcw %0" : : "m"(gCW)); }
static unsigned short getcw(void) { unsigned short c; __asm__ __volatile__("fnstcw %0" : "=m"(c)); return c; }
/* the port's replica of Borland's _ErrorMessage (borland_rtl.c), console branch as this bcc32 -WC probe has */
extern unsigned char port_is_gui;
void __cdecl port_error_message(const char *s);
#endif

static void put10(FILE *f, long double v) { fwrite(&v, 1, 10, f); }

int main(int argc, char **argv)
{
   char path[512], line[1100], out[1100];
   FILE *in, *fo, *fs, *fp, *fe;
   unsigned char rec[17];
   long nm = 0, ns = 0, np = 0;
   if (argc < 4) return 2;
   gCW = strcmp(argv[1], "chop") == 0 ? 0x0F7F : 0x137F;
#ifndef __BORLANDC__
   port_matherr_report = port_error_message;
   port_is_gui = 0;
#endif
   /* math: records of id, x, y */
   sprintf(path, "%s/math.bin", argv[2]); in = fopen(path, "rb");
   sprintf(path, "%s_math.bin", argv[3]); fo = fopen(path, "wb");
   sprintf(path, "%s_errno.bin", argv[3]); fe = fopen(path, "wb");
   if (!in || !fo || !fe) return 3;
   while (fread(rec, 1, 17, in) == 17) {
      double x, y, ip; long double r = 0; unsigned short cw; unsigned char en;
      memcpy(&x, rec + 1, 8); memcpy(&y, rec + 9, 8);
      errno = 0;
      setcw();
      switch (rec[0]) {
      case 0: r = sin(x); break;
      case 1: r = cos(x); break;
      case 2: r = tan(x); break;
      case 3: r = atan(x); break;
      case 4: r = atan2(x, y); break;
      case 5: r = acos(x); break;
      case 6: r = asin(x); break;
      case 7: r = sqrt(x); break;
      case 8: r = fmod(x, y); break;
      case 9: r = pow(x, y); break;
      case 10: r = exp(x); break;
      case 11: r = log(x); break;
      case 12: r = floor(x); break;
      case 13: r = ceil(x); break;
      case 14: r = fabs(x); break;
      case 15: r = modf(x, &ip); break;
      case 16: modf(x, &ip); r = ip; break;
      }
      cw = getcw();
      en = (unsigned char)errno;
      put10(fo, r); fwrite(&cw, 1, 2, fo); fwrite(&en, 1, 1, fe);
      nm++;
   }
   fclose(in); fclose(fo); fclose(fe);
   /* strings: one per line */
   sprintf(path, "%s/strings.txt", argv[2]); in = fopen(path, "rb");
   sprintf(path, "%s_str.bin", argv[3]); fs = fopen(path, "wb");
   if (!in || !fs) return 4;
   while (fgets(line, sizeof line, in)) {
      size_t n = strlen(line);
      long double v; float fv, f3[3]; double dv; char *rest; int iv, ret, r2, r3, r4, xv, i2;
      if (n && line[n - 1] == '\n') line[--n] = 0;
      setcw(); v = atof(line); put10(fs, v);
      setcw(); fv = (float)atof(line); fwrite(&fv, 1, 4, fs);
      setcw(); dv = atof(line); fwrite(&dv, 1, 8, fs);
      setcw(); v = strtod(line, &rest); put10(fs, v); iv = (int)(rest - line); fwrite(&iv, 1, 4, fs);
      iv = atoi(line); fwrite(&iv, 1, 4, fs);
      iv = (int)atol(line); fwrite(&iv, 1, 4, fs);
      fv = -1.0f; setcw(); ret = sscanf(line, "%f", &fv); fwrite(&ret, 1, 4, fs); fwrite(&fv, 1, 4, fs);
      dv = -1.0; setcw(); ret = sscanf(line, "%lf", &dv); fwrite(&ret, 1, 4, fs); fwrite(&dv, 1, 8, fs);
      f3[0] = f3[1] = f3[2] = -1.0f; setcw(); ret = sscanf(line, "%f %f %f", &f3[0], &f3[1], &f3[2]);
      fwrite(&ret, 1, 4, fs); fwrite(f3, 1, 12, fs);
      f3[0] = f3[1] = f3[2] = -1.0f; setcw(); ret = sscanf(line, "%f, %f, %f", &f3[0], &f3[1], &f3[2]);
      fwrite(&ret, 1, 4, fs); fwrite(f3, 1, 12, fs);
      iv = -7; ret = sscanf(line, "%d", &iv); fwrite(&ret, 1, 4, fs); fwrite(&iv, 1, 4, fs);
      xv = -7; ret = sscanf(line, "%x", &xv); fwrite(&ret, 1, 4, fs); fwrite(&xv, 1, 4, fs);
      i2 = -7; ret = sscanf(line, "%i", &i2); fwrite(&ret, 1, 4, fs); fwrite(&i2, 1, 4, fs);
      r2 = r3 = r4 = -7; fv = -1.0f; ret = sscanf(line, ",%d,%d,%f", &r2, &r3, &fv);
      fwrite(&ret, 1, 4, fs); fwrite(&r2, 1, 4, fs); fwrite(&r3, 1, 4, fs); fwrite(&fv, 1, 4, fs);
      memset(out, 0, 64); ret = sscanf(line, "%[^,],%s", out, out + 32); out[31] = 0; out[63] = 0;
      fwrite(&ret, 1, 4, fs); fwrite(out, 1, 64, fs);
      ns++;
   }
   fclose(in); fclose(fs);
   /* printf: doubles with a list of formats, one output line each */
   sprintf(path, "%s/printf.bin", argv[2]); in = fopen(path, "rb");
   sprintf(path, "%s_printf.txt", argv[3]); fp = fopen(path, "wb");
   if (!in || !fp) return 5;
   {
      static const char *const fmts[] = { "%f", "%e", "%g", "%.0f", "%6.2f", "%.1f", "%5.3f", "% g", "%08f", "%G",
         "%.17g", "%#g", "%+e", "%-10.3f|", "%E", "%.10e", "%.20f", "%3.0f", "%0.0f", "%08.2f", "%.3g", "% le", "%#.0f",
         "%+08.3e", "%.0e", "%.40f", "%*.*f" };
      double d;
      while (fread(&d, 1, 8, in) == 8) {
         int k;
         for (k = 0; k < (int)(sizeof fmts / sizeof fmts[0]); k++) {
            setcw();
            if (k == 26) sprintf(out, fmts[k], 9, 3, d);
            else sprintf(out, fmts[k], d);
            fputs(out, fp); fputc('\n', fp);
         }
         { volatile float fl; setcw(); fl = (float)d; sprintf(out, "%d|%5.2f|%s|%x|%g", 42, d, "ab", 255, fl); } fputs(out, fp); fputc('\n', fp);
         np++;
      }
   }
   fclose(in); fclose(fp);
   printf("math %ld strings %ld printf %ld\n", nm, ns, np);
   return 0;
}
