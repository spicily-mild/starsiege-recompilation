Probes of reference/LINK.md's "Inside a module" (2026-12-09): where bcc32 5.02 makes a class template's instance
block, and whether it makes one.  Run from the checkout:

    python3 reference/image/probes/blocks.py reference/image/probes/tplN.cpp [-DNAME ..] [--all]

(the project's flags and include path, a private prefix; prints the object's virtual CODE segments in object
order, one `BLOCK` line per run of one class's members).

- `tpl1.cpp`: a typedef in a class, a member of a class never made, a member of a class whose constructor is
  defined, a file-scope typedef, a member call through a pointer, a local.  Blocks: the typedef'd classes, the
  constructed member's, the local's; not the unmade member's, not the pointer's (completed by `p->size()`).
- `tpl2.cpp`: typedef then member, member then typedef (no block), a typedef of a nested struct, a private
  typedef, a pointer element (blocks).  A typedef gives a block only while nothing completes the class.
- `tpl3.cpp`: fourteen kinds of mention, alone and (`-DNEED`) followed by a function constructing every class in
  the reverse order.  With NEED the blocks keep the MENTIONS' order: every mention makes the record.  Alone, a
  block for the mentions that do not complete the class (a reference or pointer parameter or member, a prototype's
  result or by-value parameter, a static member declaration), none for those that do (a data member, an `extern`
  object, a base, `sizeof`, an array member).
- `tpl4.cpp`: `P<T> : V<void*>` with `begin()` defined as `V<T>::iterator P<T>::begin()` (`-DELSE`, tVector.h's
  `#else` branch of VectorPtr) or `P<T>::iterator P<T>::begin()`; a class deriving from `P<X*>`; `-DLATE`: a later
  class constructing `V<X*>`.  With ELSE, `V<X*>`'s block comes where the class deriving from `P<X*>` is declared
  (first), and alone it gets none (the qualified name completes it); without, it comes at the late class.
- `tpl5.cpp`: a complete class gets a block only for a constructor call (`new V<T5>`); a destructor call alone
  (`delete p`), an out-of-line member call (`p->resize( 3 )`, then an external), an inline member's use: none.  A
  pointer never dereferenced in a definition: a block.
- `tpl6.cpp`: a global's block comes after every block the functions need, though its record is first; a class
  first named by a prototype and constructed last comes first.

What it explains: simInteriorShape.cpp's `Vector<ITRInstance::LightThread*>` (0x00690614) first among its blocks
in the original, with Starsiege's tVector.h (VectorPtr's `begin`/`end` as `Vector<T>::iterator
VectorPtr<T>::begin()`): itrinstance.h's `LightThreadList : VectorPtr<LightThread*>` makes and completes the
record before itrrender.h's `Vector<PointM>`; simInteriorShape's constructor gives it its block; main.cpp and
itrinstance.cpp complete it and construct none, so emit none.  998be1ca's typedef (with Tribes' tVector.h) named it
without completing it in every unit including itrinstance.h: main.cpp, first in link order, emitted the block.
