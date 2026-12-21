// Compiler-generated code that needs addresses (constructors, destructors, vectors of objects, statics with
// dynamic initialisers, member-function pointers to virtuals), to label the remaining 0x37 sites.  addrsites.py.
struct DT { int d; DT(); DT( const DT & ); ~DT(); };
struct VD { int v; VD(); virtual ~VD(); virtual void f(); };
struct VV : VD { int w; VV() { } ~VV() { } void f(); };
struct V0 { int v; };
struct VB : virtual V0 { int vb; VB() { } };
struct Gen { DT a; VD b; int c; };
int pick();
void takeI( int );
void takeP( void * );
DT gObj;
VV gvv;
static DT gArr[ 3 ];

void staticLocalCtor() { static DT s; takeI( s.d ); }
void objArray() { DT a[ 3 ]; takeI( a[ 1 ].d ); }
void newObjArray() { DT *p = new DT[ 3 ]; delete[] p; }
void newVirt() { VD *p = new VV; delete p; }
void virtPmf( VD *p ) { void (VD::*m)() = &VD::f; ( p->*m )(); }
void genCopy( Gen &a, Gen &b ) { a = b; }
void genLocal() { Gen g; takeI( g.c ); }
void vbLocal() { VB b; takeI( b.v ); }
void tempDtorCond( int k ) { takeI( k ? DT().d : 0 ); }
void retObj( DT &o ) { o = DT(); }
DT byValRet() { return DT(); }
void charArrInit() { char b[ 8 ] = "hello"; takeP( b ); }
void localStaticArr() { static int t[ 3 ] = { 1, 2, 3 }; takeP( t ); }
void dynStatic() { static int s = pick(); takeI( s ); }
