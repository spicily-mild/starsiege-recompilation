int g( int );
void h( int );
struct Obj { int a; int b; int flags; int arr[8]; Obj *next;
  int get() { return a; }
  int sq( int v ) { int r = v * v; return r; }
  int clampv( int v ) { if( v < 0 ) v = 0; return v; }
  int use2( int v ) { return v + a + v; }
  int ignore( int v ) { return a; }
  int ignoreBranch( int v, int m ) { if( m ) return v; return a; }
  int fromThis() { return get() + b; }
  const int &ref() const { return b; }
};
Obj *find( int );

void lpBase( Obj *p, int n ) { for( int i = 0; i < n; i++ ) h( p->arr[ i & 7 ] ); }
void lpDead( Obj *p, int n ) { for( int i = 0; i < n; i++ ) { int d = p->b; h( p->arr[ i & 7 ] ); } }
void lpDead2( Obj *p, int n ) { int d; for( int i = 0; i < n; i++ ) { d = i; h( p->arr[ i & 7 ] ); } }
void lpConst( Obj *p, int n ) { for( int i = 0; i < n; i++ ) { const int m = 7; h( p->arr[ i & m ] ); } }
void lpNested( Obj *p, int n ) { for( int j = 0; j < n; j++ ) for( int i = 0; i < n; i++ ) { const int m = 7; h( p->arr[ i & m ] ); } }

void inSq( Obj *p, int k ) { h( p->sq( k ) ); }
void inSqC( Obj *p ) { h( p->sq( 3 ) ); }
void inClamp( Obj *p, int k ) { h( p->clampv( k ) ); }
void inClampC( Obj *p ) { h( p->clampv( 3 ) ); }
void inUse2( Obj *p, int k ) { h( p->use2( k ) ); }
void inUse2L( Obj *p ) { h( p->use2( p->b ) ); }
void inIgnoreL( Obj *p ) { h( p->ignore( p->b ) ); }
void inIgnoreCall( Obj *p ) { h( p->ignore( g( 1 ) ) ); }
void inIgBranch( Obj *p, int k ) { h( p->ignoreBranch( k, 0 ) ); }
void inFromThis( Obj *p ) { h( p->fromThis() ); }
void inRef( Obj *p ) { h( p->ref() ); h( p->ref() ); }
void inRefLocal( Obj *p ) { const int &r = p->ref(); h( r ); h( r ); }
void inRefBase( Obj *p ) { h( p->b ); h( p->b ); }
