#pragma option -O-S
struct B { int m; int n; B *p; char c; unsigned char uc; short s; int arr[4]; };
B *gb( int ); int g( int ); void *f2( void *a, int b ); void fi( int a, int b ); void use( void * );
void k_reg( int k ) { B *x = gb( k ); int y = g( k ); fi( y, 5 ); use( x ); fi( y, y ); }
void k_load( int k ) { B *x = gb( k ); int y = g( k ); fi( x->n, 5 ); use( x ); fi( y, y ); }
void k_load2( int k ) { B *x = gb( k ); int y = g( k ); fi( x->p->n, 5 ); use( x ); fi( y, y ); }
void k_lea( int k ) { B *x = gb( k ); int y = g( k ); f2( &x->n, 5 ); use( x ); fi( y, y ); }
void k_add( int k ) { B *x = gb( k ); int y = g( k ); fi( y + 1, 5 ); use( x ); fi( y, y ); }
void k_sub( int k ) { B *x = gb( k ); int y = g( k ); fi( y - x->n, 5 ); use( x ); fi( y, y ); }
void k_char( int k ) { B *x = gb( k ); int y = g( k ); fi( x->c, 5 ); use( x ); fi( y, y ); }
void k_uchar( int k ) { B *x = gb( k ); int y = g( k ); fi( x->uc, 5 ); use( x ); fi( y, y ); }
void k_short( int k ) { B *x = gb( k ); int y = g( k ); fi( x->s, 5 ); use( x ); fi( y, y ); }
void k_idx( int k ) { B *x = gb( k ); int y = g( k ); fi( x->arr[ y ], 5 ); use( x ); fi( y, y ); }
void k_ter( int k ) { B *x = gb( k ); int y = g( k ); fi( y ? 1 : 2, 5 ); use( x ); fi( y, y ); }
void k_not( int k ) { B *x = gb( k ); int y = g( k ); fi( !y, 5 ); use( x ); fi( y, y ); }
void k_cmp( int k ) { B *x = gb( k ); int y = g( k ); fi( y == 3, 5 ); use( x ); fi( y, y ); }
void k_mul( int k ) { B *x = gb( k ); int y = g( k ); fi( y * 12, 5 ); use( x ); fi( y, y ); }
void k_glob( int k ) { B *x = gb( k ); int y = g( k ); fi( y, x->n ); use( x ); fi( y, y ); }
void k_two( int k ) { B *x = gb( k ); int y = g( k ); fi( y + 1, y - 0x38 ); use( x ); fi( y, y ); }
void k_two2( int k ) { B *x = gb( k ); int y = g( k ); fi( x->n + 1, y - 0x38 ); use( x ); fi( y, y ); }
