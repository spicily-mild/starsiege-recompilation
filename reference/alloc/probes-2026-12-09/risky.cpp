// va_start, typeid and pseudo-registers on the parameter (addrsites.py).
#include <stdarg.h>
#include <typeinfo.h>
struct Control { int tag; virtual ~Control(); };
int flag;
struct D {
   void a();
   void vaStart( Control *oldGui, Control *newGui );
   void typeidPtr( Control *oldGui, Control *newGui );
   void typeidObj( Control *oldGui, Control *newGui );
   void pseudoReg( Control *oldGui, Control *newGui );
   void sizeofRef( Control *oldGui, Control *newGui );
};
void D::vaStart( Control *oldGui, Control *newGui ) { va_list ap; va_start( ap, newGui ); a(); }
void D::typeidPtr( Control *oldGui, Control *newGui ) { typeid( newGui ); a(); }
void D::typeidObj( Control *oldGui, Control *newGui ) { flag = typeid( newGui ) == typeid( oldGui ); a(); }
void D::pseudoReg( Control *oldGui, Control *newGui ) { a(); flag = _ECX; }
void D::sizeofRef( Control *oldGui, Control *newGui ) { flag = sizeof( (Control *&) newGui ); a(); }
