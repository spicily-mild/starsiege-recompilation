// homedparam.cpp's shape under the register-variable options, one function each (`-rd`: only `register`
// declarations are register variables; `-r-`: none), and one after them with the project's flags.
struct Control { int tag; };
struct Console_ { void evaluate( const char *, bool, int, int ); };
extern Console_ *Console;

struct E {
   void a(); void b(); void c();
   virtual void rd( Control *oldGui, Control *newGui );
   virtual void rnone( Control *oldGui, Control *newGui );
   virtual void after( Control *oldGui, Control *newGui );
};

#pragma option -rd
void E::rd( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}
#pragma option -r

#pragma option -r-
void E::rnone( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}
#pragma option -r

void E::after( Control *oldGui, Control *newGui )
{
   Console->evaluate( "clientCursorOn();", false, 0, 0 );
   a(); b(); c();
}
