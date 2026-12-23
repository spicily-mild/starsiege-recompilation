// The expression list (0x49f6d4, 32 slots): when a value read twice becomes a common-subexpression temporary.
// Run: python3 reference/alloc/probes-2026-12-09/cse.py reference/alloc/probes-2026-12-09/cse1.cpp
// Each function reads `x` twice (the second read is the candidate); what lies between is the variable.
struct S { int x, y, a[ 40 ]; };
void g();
int k, h;

int c1_plain( S *p )   { int a = p->x & 7; int b = p->x >> 3; return a + b; }                 // CSE
int c2_call( S *p )    { int a = p->x & 7; g(); int b = p->x >> 3; return a + b; }            // a call: killed
int c3_local( S *p )   { int a = p->x & 7; int c = k; int b = p->x >> 3; return a + b + c; }  // a global read: kept
int c4_store( S *p )   { int a = p->x & 7; p->y = 1; int b = p->x >> 3; return a + b; }       // a store through p
int c5_gstore( S *p )  { int a = p->x & 7; h = 1; int b = p->x >> 3; return a + b; }          // a global store
int c6_if( S *p )      { int a = p->x & 7; if( k ) h = 2; int b = p->x >> 3; return a + b; }  // a plain if between
int c7_ifelse( S *p )  { int a = p->x & 7; if( k ) h = 2; else h = 3; int b = p->x >> 3; return a + b; }
int c8_loop( S *p )    { int a = p->x & 7; for( int i = 0; i < k; i++ ) h++; int b = p->x >> 3; return a + b; }
int c9_cond( S *p )    { return k ? ( p->x & 7 ) + ( p->x >> 3 ) : 0; }                        // both in one ?: arm
int c10_and( S *p )    { return ( p->x & 7 ) && ( p->x >> 3 ); }                               // either side of &&
int c11_local( S *p )
{
   S s = *p;                                                                                   // a local struct
   int a = s.x & 7; int b = s.x >> 3; g( );
   return a + b;
}
int c12_full( S *p )   // 33 distinct values before the first read: the list is full, the read gets no slot
{
   int t = p->a[ 0 ] + p->a[ 1 ] + p->a[ 2 ] + p->a[ 3 ] + p->a[ 4 ] + p->a[ 5 ] + p->a[ 6 ] + p->a[ 7 ]
         + p->a[ 8 ] + p->a[ 9 ] + p->a[ 10 ] + p->a[ 11 ] + p->a[ 12 ] + p->a[ 13 ] + p->a[ 14 ] + p->a[ 15 ]
         + p->a[ 16 ] + p->a[ 17 ] + p->a[ 18 ] + p->a[ 19 ];
   int a = p->x & 7; int b = p->x >> 3;
   return t + a + b;
}
