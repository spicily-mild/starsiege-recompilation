int g( int );
void h( int );

// What decides the halving after an early exit (see jump1.cpp; `probe.py jump2.cpp --uses`).
// a do loop and an endless loop: is the body x4?
void jB1( int n ) { int x = g( 1 ); do { h( x ); } while( n-- ); }
void jB2( int n ) { int x = g( 1 ); for( ;; ) { if( g( n ) ) break; h( x ); } }
void jB3( int n ) { int x = g( 1 ); while( 1 ) { if( g( n ) ) break; h( x ); } }
// the rest after the continue holds an if/else (x before it, y in its then-arm, z after it)
void jB4( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); if( g( n ) ) h( y ); else h( 0 ); h( z ); } }
// the rest holds a switch
void jB5( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); switch( g( n ) ) { case 1: h( 1 ); break; case 2: h( 2 ); break; } h( z ); } }
// the rest holds a plain if, a loop, a ?:
void jB6( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); if( g( n ) ) h( y ); for( int j = 0; j < n; j++ ) h( j ); h( z ? 1 : 2 ); } }
// the rest holds an if/else whose arms end in continue: the goto to the continue label is threaded
void jB7( int n ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); if( g( n ) ) { h( 1 ); continue; } else h( 0 ); h( z ); } }
// the last arm of a switch: `if( c ) break; x` with nothing after the switch, and with a statement after it
void jB8( int n ) { int x = g( 1 ); switch( g( n ) ) { case 1: h( 1 ); break; default: if( g( 2 ) ) break; h( x ); } }
void jB9( int n ) { int x = g( 1 ); switch( g( n ) ) { case 1: h( 1 ); break; default: if( g( 2 ) ) break; h( x ); } h( n ); }
// the continue inside an if/else arm, with the rest of that arm after it
void jB10( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( n ) ) h( 0 ); else { if( g( i ) ) continue; h( x ); } } }
// continue inside a block: `{ if( c ) continue; x }` as the loop body's only statement
void jB11( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { { if( g( i ) ) continue; h( x ); } } }
// a while loop whose test comes first: `while( g( n ) )` with continue; and a while with a counter
void jB12( int n ) { int x = g( 1 ); int i = 0; while( i < n ) { i++; if( g( i ) ) continue; h( x ); } }
// a plain if holding an if/else with a statement after the if/else: z first, w after
void jB13( int k ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ), w = g( 4 ); if( g( k ) ) { h( z ); if( g( 5 ) ) h( x ); else h( y ); h( w ); } }
// the same ending in an explicit `goto`-free `return;` and in a call
void jB14( int k ) { int x = g( 1 ), z = g( 3 ); for( int i = 0; i < k; i++ ) { if( g( k ) ) { h( z ); if( g( 5 ) ) h( x ); else h( 0 ); continue; } h( i ); } }
// break as the then-statement inside a while(1) body's last statement position
void jB15( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { if( g( n ) ) continue; h( x ); } } }
// `if( c ) continue;` then a nested block holding x: the label follows the block
void jB16( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; { int t = g( x ); h( t ); } } }
// `if( c ) continue; else { x }` and `if( !c ) { x }`: compare with jA1 / jA6
void jB17( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( !g( i ) ) { h( x ); } else continue; } }
