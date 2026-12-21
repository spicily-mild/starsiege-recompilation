// Which dead code still reaches the IR (and so marks newGui): an `if( false )` body, code after `return;`,
// a folded `1 ? (void) 0 : ..`, and the void casts.  addrsites.py FILE --asm.
struct Control { int tag; };
void useP( Control ** );
static inline void dropRef( Control *const &gui ) { gui; }
struct D {
   void a();
   void ifFalse( Control *oldGui, Control *newGui );
   void afterReturn( Control *oldGui, Control *newGui );
   void foldedCond( Control *oldGui, Control *newGui );
   void voidAddr( Control *oldGui, Control *newGui );
   void voidRefCast( Control *oldGui, Control *newGui );
   void voidInline( Control *oldGui, Control *newGui );
   void ifFalseInline( Control *oldGui, Control *newGui );
};
void D::ifFalse( Control *oldGui, Control *newGui ) { a(); if( false ) useP( &newGui ); }
void D::afterReturn( Control *oldGui, Control *newGui ) { a(); return; useP( &newGui ); }
void D::foldedCond( Control *oldGui, Control *newGui ) { a(); 1 ? (void) 0 : useP( &newGui ); }
void D::voidAddr( Control *oldGui, Control *newGui ) { (void) &newGui; a(); }
void D::voidRefCast( Control *oldGui, Control *newGui ) { (void) (Control *&) newGui; a(); }
void D::voidInline( Control *oldGui, Control *newGui ) { (void) dropRef; dropRef( newGui ); a(); }
void D::ifFalseInline( Control *oldGui, Control *newGui ) { a(); if( false ) dropRef( newGui ); }
