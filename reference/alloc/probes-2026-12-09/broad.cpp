// General constructs that need an address, one function each, to label the 0x37 sites of bcc32's front end
// (which site builds the address node for which construct).  Not only parameters: any object.
// python3 reference/alloc/probes-2026-12-09/addrsites.py reference/alloc/probes-2026-12-09/broad.cpp
struct P3 { float x, y, z; P3() { } P3( float a, float b, float c ) { x = a; y = b; z = c; }
            P3 operator-( const P3 &o ) const { return P3( x - o.x, y - o.y, z - o.z ); }
            P3 &operator+=( const P3 &o ) { x += o.x; y += o.y; z += o.z; return *this; } };
struct B1 { int b1; virtual void v(); };
struct B2 { int b2; };
struct M : B1, B2 { int m; void f(); static int s; operator int() const { return m; } };
struct E { int e; };
void takeP( void * );
void takeB2( B2 * );
void takeRef( const P3 & );
void takeVal( P3 );
void takeFn( void (*)() );
void takeInt( int );
void fn();
P3 retP3();
int arr[ 8 ];
P3 g3;
M gm;
int M::*pm = &M::m;
void (M::*pmf)() = &M::f;
int *const gp = &arr[ 2 ];

void localMember() { M m; m.f(); }
void localVirtual() { M m; m.v(); }
void arrayDecay() { int a[ 4 ]; takeP( a ); }
void arrayElem() { int a[ 4 ]; takeP( &a[ 1 ] ); }
void globalArray() { takeP( arr ); }
void stringLit() { takeP( "abc" ); }
void funcDecay() { takeFn( fn ); }
void funcAddr() { takeFn( &fn ); }
void baseAdjust( M *p ) { takeB2( p ); }
void baseAdjustLocal() { M m; takeB2( &m ); }
void refArgLocal() { P3 p( 1, 2, 3 ); takeRef( p ); }
void refArgTemp() { takeRef( P3( 1, 2, 3 ) ); }
void refArgRet() { takeRef( retP3() ); }
void byValue() { P3 p( 1, 2, 3 ); takeVal( p ); }
void structCopy() { P3 a( 1, 2, 3 ); P3 b = a; g3 = b; }
void retStruct() { g3 = retP3(); }
void opMember() { P3 a( 1, 2, 3 ); g3 = a - g3; }
void opCompound() { P3 a( 1, 2, 3 ); a += g3; g3 = a; }
void memberPtr( M *p ) { takeInt( p->*pm ); }
void memberFnPtr( M *p ) { ( p->*pmf )(); }
void staticMember() { takeP( &M::s ); }
void convOp() { M m; takeInt( m ); }
void newDelete() { M *p = new M; delete p; }
void ptrDeref( int *p ) { takeP( &*p ); }
void arrow( M *p ) { takeP( &p->m ); }
void condLvalue( int k ) { int x, y; ( k ? x : y ) = 0; takeInt( x + y ); }
void localStructMember() { E e; e.e = 1; takeInt( e.e ); }
void refLocal() { int x = 1; int &r = x; r++; takeInt( x ); }
void throwLess() { int x = 2; takeP( &x ); }
