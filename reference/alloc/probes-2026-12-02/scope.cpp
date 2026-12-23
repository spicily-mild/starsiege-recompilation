struct C { int ext; C *find( int ); void add( C * ); };
C *gc( int ); void use( C * ); int g( int );
void s1( C *c ) { C *a = c->find( 1 ); int z = 0; for( ; z < 9; z++ ) a->add( gc( z ) ); use( a ); }
void s2( C *c ) { C *a = c->find( 1 ); for( int z = 0; z < 9; z++ ) a->add( gc( z ) ); use( a ); }
void s3( C *c ) { C *a = c->find( 1 ); { int z = 0; for( ; z < 9; z++ ) a->add( gc( z ) ); } use( a ); }
void s4( C *c ) { C *a = c->find( 1 ); if( a ) { int w = g( 2 ); a->ext = w; a->add( a ); } use( a ); }
void s5( C *c ) { C *a = c->find( 1 ); int w; if( a ) { w = g( 2 ); a->ext = w; a->add( a ); } use( a ); }
