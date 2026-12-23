int g( int );
void h( int );

// `if( c ) break;` inside switch arms (see jump3.cpp's jC18; `probe.py jump4.cpp --uses`): x after the test, y and z in
// the later arms.
void jD1( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); switch( g( n ) ) { case 1: if( g( 2 ) ) break; h( x ); break; case 2: h( y ); break; default: h( z ); } }
void jD2( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); switch( g( n ) ) { case 1: if( g( 2 ) ) break; h( x ); case 2: h( y ); break; default: h( z ); } }
void jD3( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); switch( g( n ) ) { case 1: if( g( 2 ) ) break; h( x ); break; case 2: h( y ); break; case 3: h( z ); break; } }
// a plain if in an arm (no jump): halved as usual, and the arm after
void jD4( int n ) { int x = g( 1 ), y = g( 2 ); switch( g( n ) ) { case 1: if( g( 2 ) ) h( x ); break; case 2: h( y ); break; } }
// a continue in a switch arm inside a for loop: the rest of the arm
void jD5( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { switch( g( i ) ) { case 1: if( g( 2 ) ) continue; h( x ); break; case 2: h( y ); break; } } }
// the loop's break in a for body: `if( c ) break; x` where the loop body ends with an if/else
void jD6( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) break; h( x ); if( g( 2 ) ) h( 1 ); else h( 0 ); } }
