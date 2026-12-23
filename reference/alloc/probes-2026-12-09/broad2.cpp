// More constructs that need an address, to label the remaining 0x37 sites (see broad.cpp).
// python3 reference/alloc/probes-2026-12-09/addrsites.py reference/alloc/probes-2026-12-09/broad2.cpp
struct V { int v; };
struct VB : virtual V { int vb; };
struct DT { int d; DT(); DT( const DT & ); ~DT(); int get() const; };
struct RM { int &r; const int &cr; RM( int &a ) : r( a ), cr( a ) { } };
struct BF { unsigned a : 3, b : 5; };
struct Big { int a[ 8 ]; };
struct S { int s; S &operator=( const S & ); void m(); static void sm(); int get() const { return s; } };
enum Col { RED, GREEN };
void takeP( void * );
void takeI( int );
void takeDT( DT );
void takeCI( const int & );
DT makeDT();
Big makeBig();
int gi;
S gs;
DT gdt;

void virtBase( VB *p ) { takeI( p->v ); }
void virtBaseLocal() { VB b; takeI( b.v ); }
void dtorLocal() { DT d; takeI( d.get() ); }
void dtorTemp() { takeI( makeDT().get() ); }
void copyCtor() { DT d( gdt ); takeDT( d ); }
void refMember( int k ) { RM r( k ); takeI( r.r ); }
void bitField( BF *p ) { p->a = 3; takeI( p->b ); }
void bitFieldLocal() { BF b; b.a = 1; takeI( b.b ); }
void bigReturn() { Big b = makeBig(); takeI( b.a[ 1 ] ); }
void bigTernary( int k, Big &x, Big &y ) { Big b = k ? x : y; takeI( b.a[ 0 ] ); }
void opAssign() { S a; a = gs; takeI( a.s ); }
void staticLocal() { static int sl = 3; takeP( &sl ); }
void constRefLiteral() { takeCI( 5 ); }
void constRefIntLocal( int k ) { takeCI( k ); }
void enumRef() { Col c = RED; takeCI( c ); }
void thisInMember();
void S::m() { takeP( this ); takeI( get() ); }
void staticMemberFn() { S::sm(); }
void newArray() { int *p = new int[ 4 ]; delete[] p; }
void strArray() { char buf[ 4 ] = "ab"; takeP( buf ); }
void compoundArr() { int a[ 2 ] = { 1, 2 }; a[ 0 ] += a[ 1 ]; takeI( a[ 0 ] ); }
void ptrArith( int *p ) { takeP( p + 2 ); }
void incDecRef( int k ) { int &r = k; r += 2; takeI( k ); }
void returnRefFn();
int &refRet() { return gi; }
void useRefRet() { refRet() = 4; }
const S &crefRetLocal( const S &s ) { return s; }
void condStruct( int k, S &a, S &b ) { S c = k ? a : b; takeI( c.s ); }
