#pragma option -O-S
struct P { int x; int y; };
struct B { int m; P ext; P pos; const P &getExt() const { return ext; } P getExtV() const { return ext; } int w() const { return ext.x; } };
B *gb( int ); int g( int ); void fi( int a, int b ); void use( void * );
void m_plain( int k ) { B *x = gb( k ); int y = g( k ); fi( y, x->ext.x ); use( x ); fi( y, y ); }
void m_ref( int k ) { B *x = gb( k ); B &r = *x; int y = g( k ); fi( y, r.ext.x ); use( x ); fi( y, y ); }
void m_getref( int k ) { B *x = gb( k ); int y = g( k ); fi( y, x->getExt().x ); use( x ); fi( y, y ); }
void m_getval( int k ) { B *x = gb( k ); int y = g( k ); fi( y, x->getExtV().x ); use( x ); fi( y, y ); }
void m_w( int k ) { B *x = gb( k ); int y = g( k ); fi( y, x->w() ); use( x ); fi( y, y ); }
void m_cast( int k ) { void *x = gb( k ); int y = g( k ); fi( y, ( (B *) x )->ext.x ); use( x ); fi( y, y ); }
void m_star( int k ) { B *x = gb( k ); int y = g( k ); fi( y, ( *x ).ext.x ); use( x ); fi( y, y ); }
void m_pref( int k ) { B *x = gb( k ); const P &e = x->ext; int y = g( k ); fi( y, e.x ); use( x ); fi( y, y ); }
