/* m_base.c - rbml.lib:m_base in C (square root, reciprocal root, log2, pow2, fog; the f versions are bit tricks). */
#include "asmc.h"

REG void m_RealF_to_RealX(const float *a, S32 *r) { *r = rint32((X)*a * 65536.0f); }
REG void m_RealF_to_Int32(const float *a, S32 *r) { *r = rint32(*a); }

X m_sqrt_RealF(float a) { return __builtin_sqrtl(a); }
X m_sqrtf_RealF(U32 a) { return u2f((a >> 1) + 0x1fc00000u); }
X m_invsqrtf_RealF(U32 a) { return u2f(0x5f400000u - (a >> 1)); }

extern X log2l(X);
X m_log2_RealF(float a) { return log2l(a); }
X m_log2f_RealF(S32 a) { return (X)(S32)((U32)a - 0x3f800000u) * 0x1p-23f; }

static __inline__ X pow2f(X e) { return u2f((U32)rint32(e * 8388608.0f) + 0x3f800000u); }
X m_pow2f_RealF(float a) { return pow2f(a); }
/* 1 - 2^(-ln2 * d * w) */
X m_fog_RealF(float w, float d) { return 1.0L - pow2f((X)d * -0x1.62e430p-1f * w); }
