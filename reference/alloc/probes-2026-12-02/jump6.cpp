int g( int );
void h( int );

// Which of two nested ifs folds (jump5.cpp jE3 halves z once, not twice; `probe.py jump6.cpp --uses`).
// a plain if as an if/else's then-arm, no if/else inside
void jF1( int n, int a ) { int z = g( 2 ); for( int i = 0; i < n; i++ ) { if( a ) { if( g( 3 ) ) { h( z ); } } else h( 8 ); h( 9 ); } }
// the same at function level
void jF2( int a ) { int z = g( 2 ); if( a ) { if( g( 3 ) ) { h( z ); } } else h( 8 ); h( 9 ); }
// a plain if ending in an if/else, followed by continue (x in the inner then-arm)
void jF3( int n ) { int x = g( 1 ), z = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( 3 ) ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } continue; } }
// an if/else ending in a plain if ending in an if/else, at function level
void jF4( int a ) { int x = g( 1 ), z = g( 2 ), y = g( 3 ); if( a ) { h( y ); if( g( 3 ) ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } } else h( 8 ); h( 9 ); }
// two plain ifs nested in a then-arm, no if/else
void jF5( int a ) { int z = g( 2 ), y = g( 3 ); if( a ) { h( y ); if( g( 3 ) ) { if( g( 5 ) ) h( z ); } } else h( 8 ); h( 9 ); }
// a plain if ending in an if/else inside a plain if ending in continue
void jF6( int n ) { int x = g( 1 ), z = g( 2 ), y = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( 5 ) ) { h( y ); if( g( 3 ) ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } continue; } h( 9 ); } }
