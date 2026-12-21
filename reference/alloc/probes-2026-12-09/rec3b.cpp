// rec3.py's second probe: how a global object's uses are COUNTED (its priority is count / 2 - 3 whatever
// its declaration, rec3.cpp): direct member stores, a member inline's stores, a static inline's, a struct
// copy into a member, a by-value inline parameter.

struct P { float x, y; };
struct S
{
   int a, b, c, d;
   bool e, f, g, h;
   P bounds;
   void setE( bool v ) { e = v; }
   void setF( bool v ) { f = v; }
   void setG( bool v ) { g = v; }
   void setH( bool v ) { h = v; }
   void setBounds( P p ) { bounds = p; }
};
extern S gs;

int h( int );
bool hb( int );
P hp( int );

static inline void sSetE( bool v ) { gs.e = v; }
static inline void sSetF( bool v ) { gs.f = v; }

void fDirect()
{
   int i = h( 1 ); int j = h( 2 );
   gs.a = i; gs.b = j; gs.c = i + j; gs.d = i - j;
   gs.e = hb( 1 ); gs.f = hb( 2 ); gs.g = hb( 3 ); gs.h = hb( 4 );
   h( i + j );
}

void fMember()
{
   int i = h( 1 ); int j = h( 2 );
   gs.a = i; gs.b = j; gs.c = i + j; gs.d = i - j;
   gs.setE( hb( 1 ) ); gs.setF( hb( 2 ) ); gs.setG( hb( 3 ) ); gs.setH( hb( 4 ) );
   h( i + j );
}

void fStaticInline()
{
   int i = h( 1 ); int j = h( 2 );
   gs.a = i; gs.b = j; gs.c = i + j; gs.d = i - j;
   sSetE( hb( 1 ) ); sSetF( hb( 2 ) );
   h( i + j );
}

void fBoundsFields()
{
   P p = hp( 1 );
   P copy( p );
   gs.bounds.x = copy.x;
   gs.bounds.y = copy.y;
}

void fBoundsCopy()
{
   P p = hp( 1 );
   P copy( p );
   gs.bounds = copy;
}

void fBoundsMember()
{
   P p = hp( 1 );
   gs.setBounds( p );
}
