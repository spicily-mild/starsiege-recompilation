// count1.cpp: which mentions of a global object add to its count (rec3.py count1.cpp).
// The counting walk's case for IR opcode 0x16 (0x40e848) takes back the use of a record whose
// constant offset does not fit in a signed byte (0x40e86f..0x40e8b0: `sub [entry],w; or [entry],1`).
// Each function stores eight members of a global; the members sit at the offsets named.

typedef int Int32;
int h( int );

struct Near { Int32 a, b, c, d, e, f, g, k; };                         // 0x00..0x1c
struct Edge { char pad[ 0x70 ]; Int32 a, b, c, d, e, f, g, k; };      // 0x70..0x8c: four in, four out
struct Far  { char pad[ 0x80 ]; Int32 a, b, c, d, e, f, g, k; };      // 0x80..0x9c
struct Neg  { Int32 a, b, c, d, e, f, g, k; };

extern Near gNear;
extern Edge gEdge;
extern Far gFar;
Near gNearDef;
Far gFarDef;

void near8()
{
   int i = h( 1 );
   gNear.a = i; gNear.b = i; gNear.c = i; gNear.d = i; gNear.e = i; gNear.f = i; gNear.g = i; gNear.k = i;
   h( i );
}

void edge8()
{
   int i = h( 1 );
   gEdge.a = i; gEdge.b = i; gEdge.c = i; gEdge.d = i; gEdge.e = i; gEdge.f = i; gEdge.g = i; gEdge.k = i;
   h( i );
}

void far8()
{
   int i = h( 1 );
   gFar.a = i; gFar.b = i; gFar.c = i; gFar.d = i; gFar.e = i; gFar.f = i; gFar.g = i; gFar.k = i;
   h( i );
}

void farDef8()
{
   int i = h( 1 );
   gFarDef.a = i; gFarDef.b = i; gFarDef.c = i; gFarDef.d = i; gFarDef.e = i; gFarDef.f = i; gFarDef.g = i; gFarDef.k = i;
   h( i );
}

void farRead8()
{
   h( gFar.a + gFar.b + gFar.c + gFar.d + gFar.e + gFar.f + gFar.g + gFar.k );
}

void nearRead8()
{
   h( gNear.a + gNear.b + gNear.c + gNear.d + gNear.e + gNear.f + gNear.g + gNear.k );
}

void farAddr()
{
   h( (int) &gFar.a ); h( (int) &gFar.b ); h( (int) gFar.pad ); h( (int) &gFar.pad[ 0x7f ] );
}

void nearAddr()
{
   h( (int) &gNear.a ); h( (int) &gNear.b ); h( (int) &gNear ); h( (int) &gNear.k );
}
