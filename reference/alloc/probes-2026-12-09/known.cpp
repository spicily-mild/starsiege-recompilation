// The forms round h found to mark newGui (and some that do not), to see which 0x37 site each goes through.
// python3 reference/alloc/probes-2026-12-09/addrsites.py reference/alloc/probes-2026-12-09/known.cpp
struct SimObject { int id; };
struct Control : SimObject { int tag; };
void useP( Control ** );
static inline void dropRef( Control *const &gui ) { gui; }
static inline void emptyRef( Control *const & ) { }
static inline void dropPP( Control **gui ) { gui; }
static inline const Control *retRef( const Control *const &gui ) { return gui; }
static inline void dropBase( SimObject *const &obj ) { obj; }

struct D {
   void a();
   void plain( Control *oldGui, Control *newGui );
   void addrStmt( Control *oldGui, Control *newGui );
   void refCast( Control *oldGui, Control *newGui );
   void keepLocal( Control *oldGui, Control *newGui );
   void callOut( Control *oldGui, Control *newGui );
   void inlDrop( Control *oldGui, Control *newGui );
   void inlEmpty( Control *oldGui, Control *newGui );
   void inlPP( Control *oldGui, Control *newGui );
   void inlRet( Control *oldGui, Control *newGui );
   void inlBase( Control *oldGui, Control *newGui );
   void bare( Control *oldGui, Control *newGui );
};

void D::plain( Control *oldGui, Control *newGui ) { a(); }
void D::addrStmt( Control *oldGui, Control *newGui ) { &newGui; a(); }
void D::refCast( Control *oldGui, Control *newGui ) { (SimObject *&) newGui; a(); }
void D::keepLocal( Control *oldGui, Control *newGui ) { Control **keep = &newGui; a(); }
void D::callOut( Control *oldGui, Control *newGui ) { useP( &newGui ); a(); }
void D::inlDrop( Control *oldGui, Control *newGui ) { dropRef( newGui ); a(); }
void D::inlEmpty( Control *oldGui, Control *newGui ) { emptyRef( newGui ); a(); }
void D::inlPP( Control *oldGui, Control *newGui ) { dropPP( &newGui ); a(); }
void D::inlRet( Control *oldGui, Control *newGui ) { retRef( newGui ); a(); }
void D::inlBase( Control *oldGui, Control *newGui ) { dropBase( newGui ); a(); }
void D::bare( Control *oldGui, Control *newGui ) { newGui; a(); }
