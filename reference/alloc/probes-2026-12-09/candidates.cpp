// The brief's untried candidates and the ordinary constructs that build an address node, one function each,
// newGui the parameter under test.  `MARK newGui` in the output = the construct takes its address.
// python3 reference/alloc/probes-2026-12-09/addrsites.py reference/alloc/probes-2026-12-09/candidates.cpp --asm
#include <stdarg.h>
struct SimObject { int id; virtual ~SimObject(); };
struct Control : SimObject { int tag; int getTag() const { return tag; } };
struct Holder { Control *&r; Holder( Control *&g ) : r( g ) { } };
struct Pair { Control *a; Control *b; };
template<class T> inline const T &tmax( const T &a, const T &b ) { return a > b ? a : b; }
template<class T> inline void tswap( T &a, T &b ) { T t = a; a = b; b = t; }
template<class T> inline T *addressOf( T &x ) { return &x; }
inline Control *&self( Control *&g ) { return g; }
void takeV( Control * );
int flag;

struct D {
   void a();
   void ecx( Control *oldGui, Control *newGui );
   void notOp( Control *oldGui, Control *newGui );
   void eqOp( Control *oldGui, Control *newGui );
   void commaL( Control *oldGui, Control *newGui );
   void commaR( Control *oldGui, Control *newGui );
   void condLv( Control *oldGui, Control *newGui );
   void condConst( Control *oldGui, Control *newGui );
   void assignDrop( Control *oldGui, Control *newGui );
   void preInc( Control *oldGui, Control *newGui );
   void holder( Control *oldGui, Control *newGui );
   void tmaxDrop( Control *oldGui, Control *newGui );
   void tswapSelf( Control *oldGui, Control *newGui );
   void addrOfDrop( Control *oldGui, Control *newGui );
   void selfDrop( Control *oldGui, Control *newGui );
   void selfUse( Control *oldGui, Control *newGui );
   void aggInit( Control *oldGui, Control *newGui );
   void castVoidRef( Control *oldGui, Control *newGui );
   void staticCastRef( Control *oldGui, Control *newGui );
   void constCastRef( Control *oldGui, Control *newGui );
   void reinterpretRef( Control *oldGui, Control *newGui );
   void typedefRef( Control *oldGui, Control *newGui );
   void nestedShadow( Control *oldGui, Control *newGui );
   void ifAddr( Control *oldGui, Control *newGui );
   void addrCmp( Control *oldGui, Control *newGui );
   void sizeofAddr( Control *oldGui, Control *newGui );
   void refInit( Control *oldGui, Control *newGui );
   void constRefLocal( Control *oldGui, Control *newGui );
   void forInit( Control *oldGui, Control *newGui );
};

void D::ecx( Control *oldGui, Control *newGui ) { a(); }
void D::notOp( Control *oldGui, Control *newGui ) { !newGui; a(); }
void D::eqOp( Control *oldGui, Control *newGui ) { newGui == oldGui; a(); }
void D::commaL( Control *oldGui, Control *newGui ) { newGui, a(); }
void D::commaR( Control *oldGui, Control *newGui ) { a(), newGui; }
void D::condLv( Control *oldGui, Control *newGui ) { flag ? newGui : oldGui; a(); }
void D::condConst( Control *oldGui, Control *newGui ) { true ? newGui : oldGui; a(); }
void D::assignDrop( Control *oldGui, Control *newGui ) { ( newGui = oldGui ); a(); }
void D::preInc( Control *oldGui, Control *newGui ) { ++flag; a(); }
void D::holder( Control *oldGui, Control *newGui ) { Holder h( newGui ); a(); }
void D::tmaxDrop( Control *oldGui, Control *newGui ) { tmax( oldGui, newGui ); a(); }
void D::tswapSelf( Control *oldGui, Control *newGui ) { tswap( newGui, newGui ); a(); }
void D::addrOfDrop( Control *oldGui, Control *newGui ) { addressOf( newGui ); a(); }
void D::selfDrop( Control *oldGui, Control *newGui ) { self( newGui ); a(); }
void D::selfUse( Control *oldGui, Control *newGui ) { takeV( self( newGui ) ); a(); }
void D::aggInit( Control *oldGui, Control *newGui ) { Pair p = { oldGui, newGui }; a(); }
void D::castVoidRef( Control *oldGui, Control *newGui ) { (void) (Control *&) newGui; a(); }
void D::staticCastRef( Control *oldGui, Control *newGui ) { static_cast<Control *&>( newGui ); a(); }
void D::constCastRef( Control *oldGui, Control *newGui ) { const_cast<Control *const &>( newGui ); a(); }
void D::reinterpretRef( Control *oldGui, Control *newGui ) { reinterpret_cast<int &>( newGui ); a(); }
typedef Control *ControlPtr;
void D::typedefRef( Control *oldGui, Control *newGui ) { (ControlPtr &) newGui; a(); }
void D::nestedShadow( Control *oldGui, Control *newGui ) { { Control *newGui = oldGui; } a(); }
void D::ifAddr( Control *oldGui, Control *newGui ) { if( &newGui ) a(); }
void D::addrCmp( Control *oldGui, Control *newGui ) { if( &newGui != 0 ) a(); }
void D::sizeofAddr( Control *oldGui, Control *newGui ) { flag = sizeof( &newGui ); a(); }
void D::refInit( Control *oldGui, Control *newGui ) { Control *&r = newGui; a(); }
void D::constRefLocal( Control *oldGui, Control *newGui ) { const ControlPtr &r = newGui; a(); }
void D::forInit( Control *oldGui, Control *newGui ) { for( Control **p = &newGui; 0; ) ; a(); }
