int g( int );
void h( int );

// Nested folds (handleTargetedVehicleEvent's second loop; `probe.py jump5.cpp --uses`): x in the innermost then-arm.
// the replica: a plain if holding an if/else whose then-arm holds a plain if ending in an if/else
void jE1( int n, int a, int m ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) == n ) { h( 0 ); if( a ) { if( g( 3 ) ) { h( 1 ); if( g( 4 ) && g( 5 ) ) { h( x ); } else h( 7 ); } } else if( g( 6 ) && m ) { if( g( 8 ) ) h( 9 ); else h( 10 ); } } if( !g( 11 ) ) h( 12 ); } }
// without the else-if arm
void jE2( int n, int a ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( a ) { if( g( 3 ) ) { h( 1 ); if( g( 4 ) ) h( x ); else h( 7 ); } } else h( 8 ); } }
// the plain if alone, ending in an if/else, as an if/else's then-arm (z before the inner if/else)
void jE3( int n, int a ) { int x = g( 1 ), z = g( 2 ); for( int i = 0; i < n; i++ ) { if( a ) { if( g( 3 ) ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } } else h( 8 ); h( 9 ); } }
// one level less: an if/else's then-arm ending in an if/else (jump3.cpp jC12 in a loop)
void jE4( int n, int a ) { int x = g( 1 ), z = g( 2 ); for( int i = 0; i < n; i++ ) { if( a ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } else h( 8 ); h( 9 ); } }
// a plain if ending in an if/else, at the end of a plain if's body that ends the loop body
void jE5( int n, int a ) { int x = g( 1 ), z = g( 2 ); for( int i = 0; i < n; i++ ) { if( a ) { if( g( 3 ) ) { h( z ); if( g( 4 ) ) h( x ); else h( 7 ); } } } }
// && in the inner if/else's condition
void jE6( int n, int a ) { int x = g( 1 ), z = g( 2 ); for( int i = 0; i < n; i++ ) { if( a ) { h( z ); if( g( 4 ) && g( 5 ) ) h( x ); else h( 7 ); } else h( 8 ); h( 9 ); } }
