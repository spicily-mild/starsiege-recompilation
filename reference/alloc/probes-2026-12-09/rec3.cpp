// rec3.py's probe: one function per kind of declaration of a global object, each storing into it
// eight times beside a few locals, so the object has a table entry; rec3.py prints rec+3 of every entry.

struct S { int a, b, c, d; float e, f; unsigned char g, h; };
struct C { C(); int a, b, c, d; float e, f; unsigned char g, h; };
struct V { virtual void v(); int a, b, c, d; float e, f; unsigned char g, h; };
struct Outer { int x; S in; };
struct Holder { static S s; };
namespace NS { S s; }
namespace { S anon; }
typedef S ST;

extern S externS;
S definedBefore;
static S staticS;
S arrayS[ 4 ];
Outer outer;
C classC;
V classV;
extern "C" S externCS;
ST typedefS;
const S constS = { 1, 2, 3, 4, 5.0f, 6.0f, 7, 8 };
S _export exportS;
__declspec( dllexport ) S dllexportS;
__declspec( thread ) S threadS;
S definedAfter;
extern S definedAfter;

int h( int );

#define BODY( o ) \
   int i = h( 1 ); int j = h( 2 ); \
   o.a = i; o.b = j; o.c = i + j; o.d = i - j; o.e = (float) i; o.f = (float) j; o.g = (unsigned char) i; o.h = (unsigned char) j; \
   h( i + j );

void fExtern()        { BODY( externS ) }
void fBefore()        { BODY( definedBefore ) }
void fStatic()        { BODY( staticS ) }
void fMember()        { BODY( Holder::s ) }
void fNamespace()     { BODY( NS::s ) }
void fAnon()          { BODY( anon ) }
void fArray()         { BODY( arrayS[ 2 ] ) }
void fInner()         { BODY( outer.in ) }
void fCtor()          { BODY( classC ) }
void fVirtual()       { BODY( classV ) }
void fExternC()       { BODY( externCS ) }
void fTypedef()       { BODY( typedefS ) }
int  fConst()         { return constS.a + constS.b + constS.c + constS.d + constS.g + constS.h + h( constS.a ) + h( constS.b ); }
void fExport()        { BODY( exportS ) }
void fDllexport()     { BODY( dllexportS ) }
void fThread()        { BODY( threadS ) }
void fAfter()         { BODY( definedAfter ) }
void fStaticLocal()   { static S local; BODY( local ) }
void fAutoLocal()     { S local; BODY( local ) h( (int) &local ); }
void fRef( S &r )     { BODY( r ) }
void fPtr( S *p )     { BODY( (*p) ) }
void fByValue( S v )  { BODY( v ) h( (int) &v ); }
