// A register parameter nothing reads, given a home with a store at entry (`push ecx; mov [esp],ecx`):
// InputConfigDelegate::onNewContentControl's shape (0x0054c7fc), one function per construct.  Run with
// `python3 reference/alloc/probes-2026-12-02/probe.py reference/alloc/probes-2026-12-02/homedparam.cpp FUNC --asm`.
struct Control { int tag; int getTag() const { return tag; } };
struct Console_ { void evaluate( const char *, bool, int, int ); };
extern Console_ *Console;
template<class T> inline void unusedRef( const T & ) { }
inline void keepRef( Control *& ) { }
inline void keepCRef( Control * const & ) { }

struct D {
   int m;
   void a(); void b(); void c();
   virtual void plain( Control *oldGui, Control *newGui );          // the body as shipped
   virtual void addr( Control *oldGui, Control *newGui );           // `Control **keep = &newGui;` (the stand-in)
   virtual void mentionLast( Control *oldGui, Control *newGui );    // `oldGui;` first, `newGui;` last (a count)
   virtual void constParam( Control *oldGui, Control *const newGui );
   virtual void volatileParam( Control *oldGui, Control *volatile newGui );
   virtual void unnamed( Control *, Control * );
   virtual void argsused( Control *oldGui, Control *newGui );       // `#pragma argsused` above it
   virtual void tmplRef( Control *oldGui, Control *newGui );        // an empty template taking `const T &`
   virtual void refInline( Control *oldGui, Control *newGui );      // an empty inline taking `Control *&`
   virtual void crefInline( Control *oldGui, Control *newGui );     // an empty inline taking `Control * const &`
   virtual void assigned( Control *oldGui, Control *newGui );       // `newGui = 0;` last (a dead store)
   virtual void compareLast( Control *oldGui, Control *newGui );    // `if( newGui == oldGui ) return;` first
   virtual void sizeofIt( Control *oldGui, Control *newGui );       // `sizeof( newGui )`
};

void D::plain( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::addr( Control *oldGui, Control *newGui )
{
   Control **keep = &newGui;
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::mentionLast( Control *oldGui, Control *newGui )
{
   oldGui;
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
   newGui;
}

void D::constParam( Control *oldGui, Control *const newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::volatileParam( Control *oldGui, Control *volatile newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::unnamed( Control *, Control * )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

#pragma argsused
void D::argsused( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::tmplRef( Control *oldGui, Control *newGui )
{
   unusedRef( newGui );
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::refInline( Control *oldGui, Control *newGui )
{
   keepRef( newGui );
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::crefInline( Control *oldGui, Control *newGui )
{
   keepCRef( newGui );
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}

void D::assigned( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
   newGui = 0;
}

void D::compareLast( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
   if( newGui == 0 ) return;
}

void D::sizeofIt( Control *oldGui, Control *newGui )
{
   int k = sizeof( newGui );
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}
