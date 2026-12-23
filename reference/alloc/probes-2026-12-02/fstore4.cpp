// fstore.py (2026-12-08): can a zero's register be REQUESTED before a run of float stores and STORED after it?
// The radar constructor's shape: a call (the round restarts), five float constant stores, integer stores, then a
// float zero.  Each function below is one construct that might bind the zero early; the register the zero's
// `xor` gets says when it was requested (the base: EAX, one request after the five).
struct Fr { float scale; int c1, c2, c3; int ax, ay, bx, by; int c8, c9; float c10; };
struct G { float m7, m8, n3, n4; Fr f0, f1; int i[ 8 ]; };
extern G g;
int ext( int );

inline void setTail( float scale, int c8, int c9, float c10 )
{
   g.f1.scale = scale; g.f1.c8 = c8; g.f1.c9 = c9; g.f1.c10 = c10;
}
inline void setTailP( Fr &f, float scale, int c9, float c10 ) { f.scale = scale; f.c9 = c9; f.c10 = c10; }

// the base: the zero asks at its own store (5 requests before it: EAX)
void zBase()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   g.f1.scale = 300.0f; g.f1.c8 = 0x23; g.f1.c9 = 0xa; g.f1.c10 = 0.0f;
}
// the zero a by-value parameter of an inline whose body stores it last (constants are substituted: no record)
void zInlineArg()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   setTail( 300.0f, 0x23, 0xa, 0.0f );
}
// the same through a reference to the frame
void zInlineRef()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   setTailP( g.f1, 300.0f, 0xa, 0.0f );
}
// the zero chained with another float zero (the FPU path: fld; fst; fstp)
void zChainF()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   g.f1.scale = 300.0f; g.f1.c8 = 0x23; g.f1.c9 = 0xa; g.f1.c10 = g.f0.c10 = 0.0f;
}
// an integer zero chained into two integer fields (one request, two stores)
void zChainI()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   g.f1.scale = 300.0f; g.f1.c8 = g.f1.c9 = 0; g.f1.c10 = 0.0f;
}
// a zero in a named local declared before the run (a float local: a home, a store and a load)
void zLocal()
{
   ext( 1 );
   float zero = 0.0f;
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   g.f1.scale = 300.0f; g.f1.c8 = 0x23; g.f1.c9 = 0xa; g.f1.c10 = zero;
}
// a whole frame copied from a temporary built by its constructor-like aggregate
void zStruct()
{
   ext( 1 );
   g.m7 = 3.009f; g.m8 = 0.84f; g.n3 = 4.3f; g.n4 = 5.4f;
   Fr t = { 300.0f, 0x42, 0xce, -32, 0x5b, -10, -12, 0x1c, 0x23, 0xa, 0.0f };
   g.f1 = t;
}
