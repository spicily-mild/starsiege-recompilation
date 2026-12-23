# The linked image

How `ssm link` links and stamps, how `ssm image` measures, and the linker's rules they rest on: the
relocation table's order, where each function and template instance sits inside a module. Moved here
from `README.md`.

100% means the built and linked PE, so `ssm link` links what the scan judges: the cached objects
(stale ones compiled first), the `.asm` sources assembled with TASM32 into the same cache, the
prebuilt objects under `src/`, and the members of the prebuilt libraries that `link.order` names
(the engine's six from `.tools/darkstar/`, `scripts/fetch_libs.py`),
with `ilink32 -c -Tpe -aa -V4.0` (no `.def`), `c0w32.obj` first, then `import32.lib cw32mt.lib`.
Objects are staged under fixed-width names (ilink32's object order depends on the length of the
names it is given) in a private wine prefix, and the exe (`xrBStarsiege.exe`), map and log go to the
checkout's scratch. The output is named `xrBStarsiege.exe` because ilink32 writes the output file
name as the export directory's module name, and the original's is that: the string, the export
directory's size and what follows it come out as the original's without patching. It reports the
unresolved externals and duplicate publics (ilink32 still writes the exe), library members pulled
that `link.order` does not name, and whether the staged order held.

**The stamp.** The final file is to be the original, byte for byte, so nothing is masked: the fields
ilink32 does not take from its input are set to the original's values after the link (`ssm/stamp.py`;
`--no-stamp` leaves them as linked). They are the time stamps (the COFF header's, the export
directory's, each resource directory's) and the bytes ilink32 leaves holding whatever its buffers
held: the four unused fields of each section header (PointerToRelocations, PointerToLinenumbers,
NumberOfRelocations, NumberOfLinenumbers), each import descriptor's TimeDateStamp and ForwarderChain,
the pad byte that takes a hint/name entry to an even length, and the two bytes that take a DLL's group
of import thunks to a multiple of 4 (ilink32 pads code between modules with 0x90; there it does not),
and the bytes of an assembled module's `_DATA` that no record writes (`dd ?`, `db N dup(?)`: ours zeros,
the original's raw copies of other library members' data, `reference/image/README.md`, "The unwritten
bytes"). Today: 294 fields, 40731 bytes (41 time stamps, 253 uninitialised; 18 unwritten runs, one,
g_contxt.asm's, with no counterpart). Two `--no-stamp` links of the same
input differ in the time stamps and nowhere else; a stamped link and a `--no-stamp` one differ only
inside these fields (`scripts/test_link.py` checks both).

Why it cannot hide a difference: each field is found by parsing our own file's headers and tables
(never at an offset read from the original's layout), checked to lie where its structure says (inside
its section header, its import descriptor, its resource directory; a pad byte outside every import
structure; a thunk pad with no relocated operand in it and the next thunk right after), and paired
with the original's field of the same identity (section index and name, DLL, resource directory path,
imported name). An unwritten run is found from our own link (the objects' records and the map's place
of the module), checked to lie in its module's `_DATA` with no relocated operand in it, and paired with
the same run of the same module in the original, whose place the original's own code gives: every
relocated operand of the module's code that points into its `_DATA` must imply one base. The value
written is that field's value in the original. A field without a
counterpart is left as linked and listed; a field not where its structure says stops the step before
anything is written. No other byte is touched, and `ssm image` compares every other byte as ilink32
wrote it.

The resources come from the `.rc` scripts that `ssm.json`'s `resources` list names (paths under
`src/`; an entry may be `{"rc": path, "include": [dirs]}`, or a prebuilt `.res`): each is compiled
by brcc32 in the link's prefix into the object cache, keyed by its content and that of the headers
under `src/` it includes and the icons and bitmaps it names, and the `.res` files go to ilink32 in
that order. The order does not matter for the result: ilink32 sorts the directory (by type; names,
alphabetically, before ids) and lays the data out in directory order; it renumbers icon images whose
ids collide between files. The game's own (`src/game/res/starsiege.rc`: two icons from the studio's
`starsiege.ico`) and the engine's (`LSDlg.rc`, `BayWatch.rc`, `ted.rc`, `toolPlugin.RC`, from
`darkstar`) give the original's `.rsrc` byte for byte.

`ssm image` measures that PE against the original, every header field and every byte. What differs
is reported in three groups: (a) the stamped fields (none differ in a stamped PE; a `--no-stamp` one
is named as such), (b) what follows from layout (header sizes and addresses, the RVAs and addresses
in the import, export, resource and TLS tables, the relocation table, and all of `.text` or `.data`
while the module layout there differs from the original's: until then a call's displacement to code
that moved differs in a module that has not), (c) anything else. Then the section table, imports and
the 314 import thunks, exports, resources, relocation blocks; from the map against `state/`, each
module's address and size in `_TEXT`, `_DATA` and `_BSS`, where the layouts part, the size
differences and order inversions; and the bytes of the modules that sit at the original's
address, outside relocated operands (a `call` into code that moved still differs there). Its
summary line reads, e.g., `image: 4 of 725 modules at the original's address, 0 order inversions, .text
+20904 bytes, .data -34532 bytes, _DATA: 58 modules differ in size (6 bases set aside), _BSS: 2
modules differ in size (0 bases set aside), 26 unresolved, 31 resources (31 present, 31 equal; order
equal, .rsrc equal)`: the modules of each data segment whose extent differs from the original's once
the set-aside bases are out (the number to drive down), resources present, those whose data bytes are the original's, whether the directory
lists them in the original's order, and whether `.rsrc` is the original's byte for byte with RVAs
taken relative to the section (else whether its size is); `--full` lists every resource in the
original's directory order beside ours. The last line is the whole file, byte for byte at the same
offsets: both sizes, the differing bytes in the headers and in each section, both SHA-256s; at the
end it reads `file: identical (3545600 bytes, sha256 7dde1c9c...)`. What it does not yet do: gate anything (the numbers are
reported, `scan` and `state/` are unchanged); place modules that have no code (data-only runtime
members, `types.obj`) or no derivable address (`link.order` lists them last); supply the DirectX
GUID data the repository lacks.

**The relocation table's order.** ilink32 does not sort a page's base-relocation entries by address. Read
out of the linker (2026-12-09; addresses in `ilink32.exe`): the object reader keeps each segment's fixups in
record order (FIXUPP, 0x0040a6d8); 0x0040de0c chains each fixup to the previous one of the SAME TARGET
SYMBOL (an external, a virtual segment, or one of the unit's own segments; a fixup of the other kind,
self-relative against segment-relative, closes the chain) and at the segment's end marks each chain's LAST
fixup; 0x0040de88 writes one group per chain at that last fixup's place; 0x00402c54 applies a group's
fixups in record order. So a segment's entries are its targets' groups IN THE ORDER OF EACH GROUP'S LAST
FIXUP, each group in record order. The segments are applied in address order (code, the import thunks,
data; the TLS directory's four pointers last: 0x00403354). Entries go to a per-page list of chunks of 64
(0x00401ffc); a full chunk gets a new one put at the list's HEAD (0x00401fbc), and the block is written from
the head (0x00403550): a page of 64k + r entries starts with its last r (the "last two first" of a page of
66, 130, ..). No name, hash or heap address takes part. `ssm/relocs.py`'s `predict` applies this to our
objects and the map and gives our own table entry for entry, all 796 blocks (`scripts/test_link.py`).

bcc32 refers to every variable and function its own unit defines through its own segment, before the
definition as after it (`reference/image/probes/fixups.py reloc1.cpp`), so a block in another order says
which targets the ORIGINAL's objects named. `ssm image --relocs` undoes the chunking, cuts the original's
order of each segment into the groups the rule allows, and puts in words what differs, checking that the
rule on the grouping found gives the original's order (`[reproduces the original's order]`):
"X are another target than its own segment": the original refers to those functions or variables through
a symbol of their own (in a virtual table: overrides defined in the class body, emitted as virtual segments
after the unit's `_TEXT`: GuiListLabel, HudCloseBox, ..); "X and Y are one target": one object or one unit's
data there; "_TEXT merged with M": a later module's entry before an earlier one's (ilink32 applies a
segment at once), reproduced by the two modules' fixups as ONE unit's (memory.cpp with memplugin.cpp).
`ssm image --relocs MODULE` lists its blocks side by side. Blocks whose entries differ (a module off its
address while the open functions have other sizes) are counted apart.

**Inside a module: where each function sits.** A module is laid out as its object's `_TEXT` (the
functions defined in the `.cpp`, in source order, `_STCON0_`/`_STDES0_` after the last), then the
virtual code segments the module owns, each at a multiple of 4, in the object's section order. A
virtual segment is code bcc32 makes once per object and ilink32 keeps once per link: a template
instance, a function defined in a class body (or `inline` in a header) that is not inlined, a
generated constructor or destructor, a type descriptor `@$xt$`, a thunk set `$vsn`. The module that
owns one is the first in link order that defines it, if a module's own code or a kept instance reaches
it: a reference from a copy the link discards reaches nothing (ts_partInstance's `~Resource<MaterialList>`
calls an out-of-line `unlock` the link leaves out; `link.emitted`; the map agrees).

bcc32 emits a class template's instances as one block per class (every member function, at the end
of the unit), in the order of the class's FIRST MENTION in the translation unit: any mention makes
the class's record there, a typedef, a pointer or reference, a prototype's parameter or result, a
member, a base, `sizeof`, an `extern` object, and also a mention inside another template's member
declarators when that template is instantiated (`Vector<T>::iterator VectorPtr<T>::begin()`
names `Vector<T>` wherever `VectorPtr<T>` is). Blocks that only `_STCON0_`/`_STDES0_` need (a
global's constructor) come after the others. Whether a class gets a block at all
(`reference/image/probes/`, `tpl1`..`tpl6`, measured 2026-12-09):

- a class the unit never COMPLETES gets its block: named only through typedefs, pointers,
  references, prototypes, static member declarations. So a header `typedef Vector<X> ..;` or a
  prototype taking `Vector<X> &` makes every unit that includes it and does not complete the class
  emit all of `Vector<X>`'s members, and the link lays them out in the first such unit in link order;
- a class the unit completes (a data member, a base, an array, `sizeof`, an `extern` object, a
  qualified name such as `V<T>::iterator`, a member call) gets a block only when the unit calls its
  CONSTRUCTOR (a local, `new`, a member or base of a class whose constructor the unit defines or
  generates); a destructor call alone (`delete p`) or other members leave them externals.

simInteriorShape.cpp: Starsiege's tVector.h has the `#else` branch of VectorPtr's
`begin`/`end` (`Vector<T>::iterator VectorPtr<T>::begin()`), Tribes' the `#if 1` one; so
itrinstance.h's `LightThreadList : VectorPtr<LightThread*>` makes `Vector<LightThread*>`'s record
before itrrender.h's `Vector<PointM>`, completed (no block in main.cpp or itrinstance.cpp), and the
unit's constructor call (SimInteriorShape's member) gives the block its first place. So what moves
one:

- `order`: a `.cpp` function at another point than the original's: `ssm move FILE FILE X --after Y`.
- `outline`: ours defines it in the `.cpp`, the original has it among the virtual segments: an inline
  in the class body (or `inline` in a header). Define it there (`PlayerManager::processQuery`).
- `inline`: ours makes it a virtual segment, the original has it in the `.cpp` text: take it out of
  the class body and define it at the place named (`GuiTabCtrl::onMessage`). A function the original
  has past `_STCON0_`/`_STDES0_` is one of these two: no source order puts it there
  (`ssm outline --order` says so).
- `vorder`: virtual segments in another order: the template class's first mention comes
  elsewhere in the unit, through the include order (`main.cpp`) or a declaration (a global, a member,
  a template's member declarator) before the one that comes first now. A mention that does not
  complete the class also gives a block to every other unit that sees it: `taken`.
- `taken` (`tu`/`outline`, no link): this unit defines an instance the original lays out in a module
  LATER in link order (the link takes it here), or a unit EARLIER in link order defines (in its last
  built object) one the original has here. Stale earlier objects are named: `ssm scan --quick`
  rebuilds them.
- `elsewhere`, `missing`: the instance is laid out by another module (another link order, or a
  module that reaches it first).
- `size`: an open function's room differs (it is still `DIFF`).

`ssm image --functions [FILE]` lists every function and virtual segment of each module with our
offset beside the original's, and each one out of the original's order with its cause and fix. Tree-wide it
prints the totals per cause and writes a TSV (`--out FILE`).
`ssm tu FILE` and `ssm outline FILE` print the same per file in one line with no link, the
source-order causes only (`order`, `inline`, `outline`, `vorder`, `taken`). `outline` then lists the items.
`ssm image` compares each module's `.text` and `.data` at the module's ORIGINAL address, even when
ours sits off: a relocated operand is taken back by its target module's distance, a module with no
address by its neighbour's. The bytes that still differ are given per cause, as linked and with each
open function given its original room (the stand-ins' measurement, with no stand-in; the two
agree to 92 bytes at 2026-12-09). `.data` names what no record writes: ilink32 leaves its buffer
there, and the original holds that buffer's contents (6212 bytes in `p_scane.asm`, `p_rastdc.asm`,
`g_timer.asm`); the stamp sets them to the original's ("The stamp").

For `_DATA` and `_BSS` ours is what the link lays out (`link.data_layout`, which gives every
module's extent in the map: its object's segment if anything reaches it, an unused header-literal
pool leaves no bytes; then the virtual tables it owns, the first module in link order that defines
one; each piece to a multiple of 4; the `_INIT_`/`_EXIT_` records sit at the head of `.data`, in
no module).  The original's start of a module is the end of the module before it where that end
is exact (its virtual tables, which come last, are placed by `state/symbols.tsv`), else the base
its matched functions' operands imply, read from the original at their relocation sites.  A base
in the other segment (a `_BSS` row among initialised data: the original initialises it) or inside
another module's virtual table or reference span is set aside and listed (`--full`), never used
as a distance.  Each size line says, with `--full`, what the evidence shows: the module fits our
bytes at its start (the difference follows its last referred item), its references imply a base
off by N (its head differs), its tables sit N bytes off, or the original has bytes between two
modules that no module of ours accounts for.

`ssm image FILE --why` itemises one module's `.text` difference: the original's range (from the
module's place to the next placed module's; a header-static series that opens the unit and that
nothing claims counts as the module's), ours from the map, then one line per item, ours minus the
original's: a function of another extent at its address, an original start nothing of this module
claims (with who has it: another file, a template instance and the module our link lays it out in,
or nobody), a function or template instance of ours the original has elsewhere or not at all,
modules linked in between with no address. Which module holds a template instance is ilink32's
rule: the first module in link order that defines it, if anything reaches it (this reproduces 526
of 530 modules' extents; the rest shows as "not attributed").

For `_DATA` and `_BSS` (all three accounts unless `--seg` names one) the range is the one the size
list uses.  `_DATA`: each literal and static of the object (`ssm data --why`'s items, with the
line and include chain that emitted it) lined up with the original's bytes in the range; an item
with no copy there (with where the image has its bytes, if anywhere), one whose room holds other
bytes, one the original has elsewhere in the range (another order); the virtual tables by name,
ours and the original's offset; padding; and the original's bytes nothing of ours accounts for,
with how many relocation sites of the image point into them.  `_BSS`: our variables in order with
their sizes beside where the operands of the module's matched functions put each one, and each
placed variable's room in the original against ours.  Each account ends `SEG total N over K items`
and names the bytes it could not attribute.
