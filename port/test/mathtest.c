/* Gate 2 of port/omf2coff.py: call the converted TASM math objects (rbml.lib m_*, m_trig.obj,
   types.obj) from a clang-built console exe and compare with plain C.  Prints one line per check and
   a last line "PASS n FAIL m". */
#include <stdio.h>
#include <math.h>

typedef struct { float x, y; } Point2F;
typedef struct { float x, y, z; } Point3F;
typedef struct { int x, y; } Point2I;
typedef struct { int x, y, z; } Point3I;
typedef struct { int flags; float m[3][3]; } RMat3F;                 /* m_mat3.h: Int32 flags; float m[3][3] */
typedef struct { int flags; float m[3][3]; Point3F p; } TMat3F;      /* TMat3F : RMat3F { Point3F p; } */

/* cdecl, as m_base.h, m_dot.h, m_point.h, m_mul.h declare them */
float m_sqrt_RealF(float); float m_sqrtf_RealF(float); float m_invsqrtf_RealF(float);
float m_log2_RealF(float); float m_log2f_RealF(float); float m_pow2f_RealF(float);
int m_sqrt_(int); int m_muldiv32(int, int, int); int m_muludiv32(int, int, unsigned);
short m_fpuGetControlState(void); void m_fpuSetControlState(short);
float m_asm_dot2(const Point2F *, const Point2F *); float m_asm_dot3(const Point3F *, const Point3F *);
void m_asm_cross3(const Point3F *, const Point3F *, Point3F *);
int m_dotSign2(const Point2I *, const Point2I *); int m_dotSign3(const Point3I *, const Point3I *);
float m_Point3F_len(const Point3F *); float m_Point3F_lenf(const Point3F *);
void m_Point3F_normalizef(Point3F *);
void m_Point3F_RMat3F_mul(const Point3F *, const RMat3F *, Point3F *);
void m_Point3F_TMat3F_mul(const Point3F *, const TMat3F *, Point3F *);
void m_TMat3F_TMat3F_mul(const TMat3F *, const TMat3F *, TMat3F *);
/* Borland __fastcall (register: eax, edx, ecx) = clang regparm(3); omf2coff renames @name -> _name */
#define BREG __attribute__((regparm(3)))
BREG void m_RealF_to_Int32(const float *, int *);
BREG void m_AngleF_sincos(const float *, float *, float *);
BREG float m_AngleF_reduce(const float *);
BREG double m_AngleD_reduce(const double *);

static int npass, nfail;
static void chk(const char *what, double got, double exp, double rel)
{
   double tol = rel * (fabs(exp) > 1 ? fabs(exp) : 1);
   int ok = fabs(got - exp) <= tol;
   printf("%-4s %-34s got %.7g expected %.7g\n", ok ? "ok" : "FAIL", what, got, exp);
   if (ok) npass++; else nfail++;
}

int main(void)
{
   const double E = 1e-5, A = 7e-2;     /* exact x87 results; Blinn bit-trick approximations ("6.5% MAX error", m_base.asm) */
   float v[] = { 0.25f, 2.0f, 10.0f, 1234.5f };
   char nm[64];
   setvbuf(stdout, NULL, _IONBF, 0);
   for (int i = 0; i < 4; i++) {
      float x = v[i];
      sprintf(nm, "m_sqrt_RealF(%g)", x);     chk(nm, m_sqrt_RealF(x), sqrt(x), E);
      sprintf(nm, "m_sqrtf_RealF(%g)", x);    chk(nm, m_sqrtf_RealF(x), sqrt(x), A);
      sprintf(nm, "m_invsqrtf_RealF(%g)", x); chk(nm, m_invsqrtf_RealF(x), 1 / sqrt(x), A);
      sprintf(nm, "m_log2_RealF(%g)", x);     chk(nm, m_log2_RealF(x), log2(x), E);
      sprintf(nm, "m_log2f_RealF(%g)", x);    chk(nm, m_log2f_RealF(x), log2(x), A);
   }
   { float p[] = { -2.5f, 0.5f, 3.0f };
     for (int i = 0; i < 3; i++) { sprintf(nm, "m_pow2f_RealF(%g)", p[i]); chk(nm, m_pow2f_RealF(p[i]), pow(2, p[i]), A); } }
   { int s[] = { 0, 1, 99, 100, 65536, 1000000, 2147395600 };
     for (int i = 0; i < 7; i++) { sprintf(nm, "m_sqrt_(%d)", s[i]); chk(nm, m_sqrt_(s[i]), floor(sqrt((double)s[i])), 0); } }
   chk("m_muldiv32(100000,30000,7)", m_muldiv32(100000, 30000, 7), (int)(100000LL * 30000 / 7), 0);
   chk("m_muldiv32(-5000,123456,-11)", m_muldiv32(-5000, 123456, -11), (int)(-5000LL * 123456 / -11), 0);
   chk("m_muludiv32(70000,90000,3)", m_muludiv32(70000, 90000, 3u), (int)(70000ULL * 90000 / 3), 0);
   { short cw = m_fpuGetControlState(); m_fpuSetControlState((short)0x027F);
     chk("m_fpuGet after Set(0x027F)", m_fpuGetControlState() & 0x1F3F, 0x027F & 0x1F3F, 0);
     m_fpuSetControlState(cw); chk("m_fpuGet after restore", m_fpuGetControlState(), cw, 0); }
   { Point2F a = { 1.5f, -2 }, b = { 4, 0.25f }; chk("m_asm_dot2", m_asm_dot2(&a, &b), 1.5 * 4 - 2 * 0.25, E); }
   Point3F a = { 1, 2, 3 }, b = { -4, 0.5f, 2 }, r;
   chk("m_asm_dot3", m_asm_dot3(&a, &b), -4 + 1 + 6, E);
   m_asm_cross3(&a, &b, &r);
   chk("m_asm_cross3.x", r.x, 2 * 2 - 3 * 0.5, E); chk("m_asm_cross3.y", r.y, 3 * -4 - 1 * 2, E); chk("m_asm_cross3.z", r.z, 1 * 0.5 - 2 * -4, E);
   { Point2I p = { 3, -4 }, q = { 5, 2 }; chk("m_dotSign2 sign", m_dotSign2(&p, &q) > 0 ? 1 : (m_dotSign2(&p, &q) < 0 ? -1 : 0), 1, 0); }
   { Point3I p = { 3, -4, 1 }, q = { 1, 2, 1 }; chk("m_dotSign3 sign", m_dotSign3(&p, &q) > 0 ? 1 : (m_dotSign3(&p, &q) < 0 ? -1 : 0), -1, 0); }
   chk("m_Point3F_len", m_Point3F_len(&a), sqrt(14.0), E);
   chk("m_Point3F_lenf", m_Point3F_lenf(&a), sqrt(14.0), A);
   { Point3F n = a; m_Point3F_normalizef(&n); chk("m_Point3F_normalizef len", sqrt(n.x * n.x + n.y * n.y + n.z * n.z), 1, A);
     chk("m_Point3F_normalizef x/z", n.x / n.z, 1.0 / 3, A); }
   TMat3F m = { 3, { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 2 } }, { 10, 20, 30 } };
   m_Point3F_RMat3F_mul(&a, (const RMat3F *)&m, &r);   /* r_j = sum_i a_i m[i][j] (m_matf.asm) */
   chk("m_Point3F_RMat3F_mul.x", r.x, -2, E); chk("m_Point3F_RMat3F_mul.y", r.y, 1, E); chk("m_Point3F_RMat3F_mul.z", r.z, 6, E);
   m_Point3F_TMat3F_mul(&a, &m, &r);
   chk("m_Point3F_TMat3F_mul.x", r.x, 8, E); chk("m_Point3F_TMat3F_mul.y", r.y, 21, E); chk("m_Point3F_TMat3F_mul.z", r.z, 36, E);
   { TMat3F c; m_TMat3F_TMat3F_mul(&m, &m, &c);        /* (p*m)*m: rotation m*m, translation p*m + p */
     chk("m_TMat3F_TMat3F_mul m[0][0]", c.m[0][0], -1, E); chk("m_TMat3F_TMat3F_mul m[2][2]", c.m[2][2], 4, E);
     chk("m_TMat3F_TMat3F_mul p.x", c.p.x, -20 + 10, E); chk("m_TMat3F_TMat3F_mul p.z", c.p.z, 60 + 30, E); }
   { float f = 2.4f; int i = 0; m_RealF_to_Int32(&f, &i); chk("m_RealF_to_Int32(2.4) [fastcall]", i, 2, 0);
     f = -7.6f; m_RealF_to_Int32(&f, &i); chk("m_RealF_to_Int32(-7.6) [fastcall]", i, -8, 0); }
   { float an = 0.7f, s = 0, c = 0; m_AngleF_sincos(&an, &s, &c);
     chk("m_AngleF_sincos(0.7).sin [fastcall]", s, sin(0.7), 1e-4); chk("m_AngleF_sincos(0.7).cos [fastcall]", c, cos(0.7), 1e-4);
     an = 7.0f; chk("m_AngleF_reduce(7) [fastcall]", m_AngleF_reduce(&an), fmod(7.0, (float)(2 * M_PI)), 1e-5);
     /* fprem keeps the sign of the angle (m_trig.asm says 0..2pi; a negative angle stays negative) */
     double ad = -1.0; chk("m_AngleD_reduce(-1) [fastcall]", m_AngleD_reduce(&ad), fmod(-1.0, (float)(2 * M_PI)), 1e-6);
     ad = 20.0; chk("m_AngleD_reduce(20) [fastcall]", m_AngleD_reduce(&ad), fmod(20.0, (float)(2 * M_PI)), 1e-6); }
   printf("PASS %d FAIL %d\n", npass, nfail);
   return nfail != 0;
}
