// Probes of the induction temporaries' recycling (0x40d424), run with lsr.py (reference/BCC32-ALLOCATOR.md,
// "Recycling").  Each function: a few loops over two arrays; the entry count when each loop asks decides
// whether it makes a record or takes an earlier loop's.
struct Q { int a[ 64 ]; int b[ 64 ]; int c[ 64 ]; };
extern Q gq;
static const int kCount = 64;
int ext( int );
void use( int *, int * );

// few entries: every loop makes its own records
void few( Q *s, Q *t )
{
   int i;
   for( i = 0; i < 64; i++ )
      if( t->a[ i ] > s->a[ i ] ) s->a[ i ] = t->a[ i ];
   for( i = 0; i < 64; i++ )
      if( t->b[ i ] > s->b[ i ] ) s->b[ i ] = t->b[ i ];
}

// 30 locals first: the second loop asks at 32 entries and takes the first loop's records, newest first
void many( Q *s, Q *t )
{
   int u0 = ext( 0 ), u1 = ext( 1 ), u2 = ext( 2 ), u3 = ext( 3 ), u4 = ext( 4 ), u5 = ext( 5 ), u6 = ext( 6 ), u7 = ext( 7 );
   int u8 = ext( 8 ), u9 = ext( 9 ), u10 = ext( 10 ), u11 = ext( 11 ), u12 = ext( 12 ), u13 = ext( 13 ), u14 = ext( 14 );
   int u15 = ext( 15 ), u16 = ext( 16 ), u17 = ext( 17 ), u18 = ext( 18 ), u19 = ext( 19 ), u20 = ext( 20 ), u21 = ext( 21 );
   int u22 = ext( 22 ), u23 = ext( 23 ), u24 = ext( 24 ), u25 = ext( 25 );
   int i;
   for( i = 0; i < 64; i++ )
      if( t->a[ i ] > s->a[ i ] ) s->a[ i ] = t->a[ i ];
   for( i = 0; i < 64; i++ )
      if( s->b[ i ] < t->b[ i ] ) s->b[ i ] = t->b[ i ];
   for( i = 0; i < 64; i++ )
      s->c[ i ] = gq.c[ i ];
   ext( u0 + u1 + u2 + u3 + u4 + u5 + u6 + u7 + u8 + u9 + u10 + u11 + u12 + u13 + u14 + u15 + u16 + u17 + u18 + u19
        + u20 + u21 + u22 + u23 + u24 + u25 );
}

// a file-scope const bound: does it leave an entry?
void bound( Q *s, Q *t )
{
   for( int i = 0; i < kCount; i++ )
      if( t->a[ i ] > s->a[ i ] ) s->a[ i ] = t->a[ i ];
}
