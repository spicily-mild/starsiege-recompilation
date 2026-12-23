int g( int );
void h( int );

// The fold's limits (see jump1.cpp, jump2.cpp; `probe.py jump3.cpp --uses`).
// the continue in braces; in a block that declares a local
void jC1( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { continue; } h( x ); } }
void jC2( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { int t = g( i ); if( t ) continue; h( x ); } }
void jC3( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { { int t = g( i ); if( t ) continue; h( x ); } } }
// a loop holding a break in the rest; a do loop in the rest; a while loop in the rest
void jC4( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); for( int j = 0; j < n; j++ ) { if( g( j ) ) break; } h( z ); } }
void jC5( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); int j = n; do { h( j ); } while( j-- ); h( z ); } }
void jC6( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); int j = n; while( j-- ) h( j ); h( z ); } }
// an if/else in the rest directly followed by continue (the end label threaded): does the first continue fold?
void jC7( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); if( g( n ) ) h( 1 ); else h( 0 ); continue; } }
// a plain if holding an if/else, a statement, then continue: not directly followed
void jC8( int n ) { int x = g( 1 ), z = g( 3 ), w = g( 4 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( z ); if( g( n ) ) h( x ); else h( 0 ); h( w ); continue; } h( i ); } }
// a plain if holding a switch, ending in continue
void jC9( int n ) { int z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( z ); switch( g( n ) ) { case 1: h( 1 ); break; case 2: h( 2 ); break; } continue; } h( i ); } }
// a plain if holding a plain if holding an if/else
void jC10( int k ) { int z = g( 3 ), y = g( 2 ); if( g( k ) ) { h( z ); if( g( 1 ) ) { h( y ); if( g( 5 ) ) h( 1 ); else h( 0 ); } } }
// if/else: the then-arm holding an if/else not followed by a jump (is the then-arm halved?), and followed by one
void jC11( int k ) { int z = g( 3 ), y = g( 2 ); if( g( k ) ) { h( z ); if( g( 5 ) ) h( 1 ); else h( 0 ); h( 7 ); } else h( y ); }
void jC12( int k ) { int z = g( 3 ), y = g( 2 ); if( g( k ) ) { h( z ); if( g( 5 ) ) h( 1 ); else h( 0 ); } else h( y ); }
// an else-if chain: the second then-arm
void jC13( int k ) { int z = g( 3 ), y = g( 2 ), x = g( 1 ); if( g( k ) ) h( z ); else if( g( 1 ) ) h( y ); else h( x ); }
// two continue tests with an if/else between: the second folds its rest
void jC14( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( y ); if( g( n ) ) h( 1 ); else h( 0 ); if( g( 2 ) ) continue; h( x ); } }
// a for loop with no increment, and for( ;; ) with continue
void jC15( int n ) { int x = g( 1 ); for( int i = 0; i < n; ) { i = g( i ); if( i ) continue; h( x ); } }
void jC16( int n ) { int x = g( 1 ); for( ;; ) { if( g( n ) ) break; if( g( 2 ) ) continue; h( x ); } }
// the rest holds a plain if holding an if/else (not folded): does it block?
void jC17( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); if( g( n ) ) { if( g( 2 ) ) h( 1 ); else h( 0 ); } h( z ); } }
// a switch arm, not last: `if( c ) break; x; break;`
void jC18( int n ) { int x = g( 1 ); switch( g( n ) ) { case 1: if( g( 2 ) ) break; h( x ); break; default: h( 1 ); } }
// return in a non-void function at function level, then the rest
int jC19( int n ) { int x = g( 1 ); if( g( n ) ) return 0; h( x ); return 1; }
// the last statement of the function: a plain if holding an if/else, then return
void jC20( int k ) { int z = g( 3 ); if( g( k ) ) { h( z ); if( g( 5 ) ) h( 1 ); else h( 0 ); return; } h( k ); }
