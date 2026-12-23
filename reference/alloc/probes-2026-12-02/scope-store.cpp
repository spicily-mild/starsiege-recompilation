struct C { int ext; virtual int v(); C *find( int ); void add( C * ); };
struct F : C { int f; };
C *gc( int ); void use( C * ); void usei( int );
struct M { C *t[ 9 ]; C *canvas; C *mgr; void load(); void load2(); void load3(); void load4(); void load5(); };
void M::load() {
   C *content = canvas->find( 1 ); C *holder = content->find( 2 );
   F *source = dynamic_cast<F *>( content->find( 3 ) );
   for( int i = 0; i < 9; i++ ) { t[ i ] = gc( i ); t[ i ]->ext = source->ext; mgr->add( t[ i ] ); holder->add( t[ i ] ); }
   use( content ); use( holder );
}
void M::load2() {
   C *content = canvas->find( 1 ); C *holder = content->find( 2 );
   F *source = dynamic_cast<F *>( content->find( 3 ) );
   int i;
   for( i = 0; i < 9; i++ ) { t[ i ] = gc( i ); t[ i ]->ext = source->ext; mgr->add( t[ i ] ); holder->add( t[ i ] ); }
   use( content ); use( holder );
}
void M::load3() {
   C *content = canvas->find( 1 ); C *holder = content->find( 2 );
   int i = 0;
   F *source = dynamic_cast<F *>( content->find( 3 ) );
   for( ; i < 9; i++ ) { t[ i ] = gc( i ); t[ i ]->ext = source->ext; mgr->add( t[ i ] ); holder->add( t[ i ] ); }
   use( content ); use( holder );
}
void M::load4() {
   C *content = canvas->find( 1 ); C *holder = content->find( 2 );
   F *source = (F *) content->find( 3 );
   for( int i = 0; i < 9; i++ ) { t[ i ] = gc( i ); t[ i ]->ext = source->ext; mgr->add( t[ i ] ); holder->add( t[ i ] ); }
   use( content ); use( holder );
}
void M::load5() {
   C *content = canvas->find( 1 ); C *holder = content->find( 2 );
   F *source = dynamic_cast<F *>( content->find( 3 ) );
   int i = 0;
   while( i < 9 ) { t[ i ] = gc( i ); t[ i ]->ext = source->ext; mgr->add( t[ i ] ); holder->add( t[ i ] ); i++; }
   use( content ); use( holder );
}
