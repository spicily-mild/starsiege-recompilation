// Which "float lvalue = constant" forms reach the floating store routine 0x41ba78 and its scratch request
// (fstore.py; reference/BCC32-ALLOCATOR.md, "Which float constant store asks").  Each function stores 5.4f
// (0x40accccd) to a global float field one way.
struct P2F { float x, y; void set( float a, float b ) { x = a; y = b; } P2F() {} P2F( float a, float b ) { x = a; y = b; } };
struct One { float v; };
struct G { int a; float f; float f2; float arr[4]; double d; P2F p; One one; int b; };
extern G g;
void ext();
static const float kStatic = 5.4f;
struct K { static const float ks; };
#define K_DEFINE 5.4f
enum { K_ENUM = 5 };
inline void setf( float &f, float v ) { f = v; }
inline float five4() { return 5.4f; }
static const One kOne = { 5.4f };

void fBase()        { g.f = 5.4f; }
void fInt()         { g.f = 5; }
void fDouble()      { g.f = 5.4; }
void fLong()        { g.f = 5.4L; }
void fCast()        { g.f = (float) 5.4; }
void fQuot()        { g.f = 27.0f / 5.0f; }
void fNeg()         { g.f = -5.4f; }
void fProd()        { g.f = 2 * 2.7f; }
void fSum()         { g.f = 4.3f + 1.1f; }
void fConstLocal()  { const float k = 5.4f; g.f = k; }
void fLocal()       { float k = 5.4f; g.f = k; }
void fStatic()      { g.f = kStatic; }
void fClassStatic() { g.f = K::ks; }
void fDefine()      { g.f = K_DEFINE; }
void fEnum()        { g.f = K_ENUM; }
void fConstInt()    { const int ci = 5; g.f = ci; }
void fCompound()    { g.f = 0; g.f += 5.4f; }
void fSet()         { g.p.set( 1.0f, 5.4f ); }
void fCtorTemp()    { g.p = P2F( 1.0f, 5.4f ); }
void fStructCopy()  { g.one = kOne; }
void fDoubleMem()   { g.d = 5.4; }
void fDoubleZero()  { g.d = 2.0; }
void fRef()         { float &c = g.f; c = 5.4f; }
void fPtr()         { float *c = &g.f; *c = 5.4f; }
void fArray()       { g.arr[ 1 ] = 5.4f; }
void fChain()       { g.f = g.f2 = 5.4f; }
void fInlineRef()   { setf( g.f, 5.4f ); }
void fInlineRet()   { g.f = five4(); }
void fConstDouble() { const double kd = 5.4; g.f = kd; }
void fZero()        { g.f = 0.0f; }
void fIntZero()     { g.a = 0; }
void fIntConst()    { g.a = 0x40accccd; }

// a constructor's initialiser list against its body (the store through `this`)
struct WithF { float f; int i; WithF(); WithF( int ); };
WithF::WithF() : f( 5.4f ) { i = 0; }
WithF::WithF( int ) { f = 5.4f; i = 0; }
