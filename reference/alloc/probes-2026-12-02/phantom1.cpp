int g( int );
void h( int );
struct Obj { int a; int b; int flags; int arr[8]; int get() { return a; } void set( int v ) { a = v; } int twice( int v ) { return v + v; } int ignore( int v ) { return a; } };
Obj *find( int );

// 1 constant-propagated mask
void cpBase( int k ) { Obj *o = find( k ); h( o->a & 5 ); h( o->b & 5 ); h( o->flags & 5 ); }
void cpMask( int k ) { Obj *o = find( k ); unsigned mask = 1 | 4; h( o->a & mask ); h( o->b & mask ); h( o->flags & mask ); }
void cpConst( int k ) { Obj *o = find( k ); const int n = 5; h( o->a & n ); h( o->b & n ); h( o->flags & n ); }
void cpFloat( int k ) { Obj *o = find( k ); float f = 2.0f; h( o->a * f ); h( o->b * f ); }
void cpFloatBase( int k ) { Obj *o = find( k ); h( o->a * 2.0f ); h( o->b * 2.0f ); }
// 2 copy-propagated
void cyBase( Obj *p ) { h( p->a ); h( p->b ); h( p->flags ); }
void cyCopy( Obj *p ) { Obj *v = p; h( v->a ); h( v->b ); h( v->flags ); }
// 3 reference to a member
void rfBase( Obj *p ) { h( p->arr[1] ); h( p->arr[2] ); h( p->arr[3] ); }
void rfRef( Obj *p ) { int (&r)[8] = p->arr; h( r[1] ); h( r[2] ); h( r[3] ); }
void rfIntRef( Obj *p ) { int &r = p->b; h( r ); h( r ); h( r ); }
void rfIntBase( Obj *p ) { h( p->b ); h( p->b ); h( p->b ); }
// 4 removed code
void ifBase( int k ) { h( k ); }
void ifZero( int k ) { int x = g( 3 ); if( 0 ) h( x ); h( k ); }
void ifZero2( int k ) { int x = 3; if( 0 ) h( x ); h( k ); }
// 5 dead store
void dsBase( int k ) { h( k ); h( k ); }
void dsDead( int k ) { int x = k + 1; h( k ); h( k ); }
void dsDead2( int k ) { int x; x = 5; h( k ); h( k ); }
void dsDeadCall( int k ) { int x = g( k ); h( k ); h( k ); }
// 6 inline param never read
void ipBase( Obj *p ) { h( p->a ); }
void ipIgnore( Obj *p ) { h( p->ignore( 7 ) ); }
void ipIgnore2( Obj *p, int k ) { h( p->ignore( k ) ); }
void ipTwice( Obj *p ) { h( p->twice( 7 ) ); }
// 7 inline result discarded
void irBase( Obj *p ) { h( 1 ); }
void irDiscard( Obj *p ) { p->get(); h( 1 ); }
// 8 counter and induction pointer
int lsr( int *p, int n ) { int s = 0; for( int i = 0; i < n; i++ ) s += p[ i ]; return s; }
