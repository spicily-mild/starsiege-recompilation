int g( int );
void h( int );

// The weight of a statement after an early exit.  Each local is defined at the top (one use, 256) and mentioned
// once in the place tested; `probe.py jump1.cpp --uses` prints each use's block weight (256 at the top, 1024 in a
// loop, 4096 in a loop in a loop).
// loop body: after `if( c ) continue;`, `break;`, `return;`
void jA1( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); } }
void jA2( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) break; h( x ); } }
void jA3( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) return; h( x ); } }
// function level: after `if( c ) return;`, and after `if( c ) { ..; return; }`
void jA4( int n ) { int x = g( 1 ); if( g( n ) ) return; h( x ); }
void jA4b( int n ) { int x = g( 1 ); if( g( n ) ) { h( 0 ); return; } h( x ); }
// loop: after a block ending in continue / break
void jA5( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( 0 ); continue; } h( x ); } }
void jA5b( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( 0 ); break; } h( x ); } }
// loop: the rest as the else of the continue
void jA6( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; else { h( x ); } } }
// loop: `if( c ) { y } else continue; x`
void jA7( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( y ); } else continue; h( x ); } }
// loop: two tests in a row, y between them, x after both
void jA8( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( y ); if( g( i + 1 ) ) continue; h( x ); } }
// loop: a switch arm ending in continue; x after the switch, y in the arm, z in the other arm
void jA9( int n ) { int x = g( 1 ), y = g( 2 ), z = g( 3 ); for( int i = 0; i < n; i++ ) { switch( g( i ) ) { case 1: h( y ); continue; case 2: h( z ); break; } h( x ); } }
// depth 2: the inner loop's continue; x after it in the inner loop, y after the inner loop in the outer one
void jA10( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { for( int j = 0; j < n; j++ ) { if( g( j ) ) continue; h( x ); } h( y ); } }
// depth 2: the outer loop's continue before the inner loop; x in the inner loop
void jA11( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; for( int j = 0; j < n; j++ ) h( x ); } }
// the halving's extent: a second statement after it (y), and a statement after the block that holds it (y)
void jA12( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; h( x ); h( y ); } }
void jA13( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( n ) ) { if( g( i ) ) continue; h( x ); } h( y ); } }
// a plain if holding the continue: the if's own statement x, the rest after its block y
void jA14( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( n ) ) { h( x ); if( g( i ) ) continue; } h( y ); } }
// continue not at the end of the if's block
void jA15( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { if( g( n ) ) continue; h( 0 ); } h( x ); } }
// a while loop and a do loop
void jA16( int n ) { int x = g( 1 ); while( n-- ) { if( g( n ) ) continue; h( x ); } }
void jA17( int n ) { int x = g( 1 ); do { if( g( n ) ) continue; h( x ); } while( n-- ); }
// the test inverted: the rest inside the if (the plain form for comparison)
void jA18( int n ) { int x = g( 1 ); for( int i = 0; i < n; i++ ) { if( !g( i ) ) { h( x ); } } }
// function level: `if( c ) return; else { x }`, and two returns in a row
void jA19( int n ) { int x = g( 1 ); if( g( n ) ) return; else { h( x ); } }
void jA20( int n ) { int x = g( 1 ), y = g( 2 ); if( g( n ) ) return; h( y ); if( g( n + 1 ) ) return; h( x ); }
// an if/else whose then-arm continues and whose else-arm does not: x after it
void jA21( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) continue; else h( y ); h( x ); } }
// an if/else whose both arms jump; x after it is dead, y is the else
void jA22( int n ) { int x = g( 1 ), y = g( 2 ); for( int i = 0; i < n; i++ ) { if( g( i ) ) { h( 0 ); continue; } else { h( y ); } h( x ); } }
