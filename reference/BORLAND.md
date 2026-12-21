# Borland C++ 5.02 (`bcc32`, `ilink32`): what reimplementing Starsiege.exe established

This collects the compiler- and linker-specific facts found while rebuilding `Starsiege.exe`
(Dynamix, 1999) byte for byte. It is written for someone teaching a decompiler (Ghidra, Kuna) about
Borland output: each section says what the binary looks like and what source produced it.

**Scope and confidence.** Everything here was observed on one toolchain and one set of switches:

    bcc32 5.02   -5 -O2 -a4 -f- -ff -k- -x- -pr -Jg -V -P -tWE -v -vi      (plus -y for line records)
    ilink32      -c -Tpe -aa -V4.0, c0w32.obj first, import32.lib cw32mt.lib   (linker version 2.25)

A claim marked **measured** was reproduced by compiling (the project's matcher compares every
function with the original's bytes; 16,376 functions match). **Inferred** means it fits the
evidence and was not isolated. Other Borland versions and switches will differ. The detailed,
symptom-keyed notes are in `lessons/*.md` in this repository; this file is the general part.

Contents: 1 calling convention · 2 names and compiler-generated symbols · 3 what an object
contains and in what order · 4 the linker and the image · 5 frames and locals · 6 register
allocation · 7 instruction idioms and their source · 8 constants and the string pool ·
9 classes, constructors, vtables, RTTI · 10 templates · 11 runtime library · 12 seeing what the
compiler did · 13 recovering names and types from the image · 14 what a decompiler should do.

---

## 1. Calling convention (`-pr`, Borland fastcall / `__fastcall`, mangled `$qqr`)

- **Register arguments, in order: `EAX`, `EDX`, `ECX`.** The first three arguments that fit a
  register go there, left to right. For a member function `this` is the first, so it arrives in
  `EAX`. **Measured** throughout.
- A pointer argument takes the next free register wherever it stands in the parameter list;
  `float`/`double` arguments do not take a register and go on the stack. So `f( float, float,
  float, const char * )` receives the pointer in a register and the floats on the stack. **Measured.**
- **Stack arguments are pushed left to right** (the reverse of cdecl), and the callee pops them
  (`ret N`). A decompiler that assumes right-to-left recovers stack parameters in reverse order.
  **Measured.**
- Return values: integers and pointers in `EAX` (`AL` for `bool`), floating point in `ST(0)`.
  A struct returned by value is written through a hidden pointer the caller passes.
- Variadic functions are `__cdecl` (`$qp..e` in the name): arguments on the stack right to left,
  caller cleans up. A varargs member still exists (`this` on the stack).
- Callee-saved: `EBX`, `ESI`, `EDI`, `EBP`. With `-k-` there is no standard frame: `EBP` is a
  fourth general callee-saved register, pushed only when the function needs it (section 6), and
  locals are addressed from `ESP` or from `EBP` after `mov ebp,esp` only in functions that need a
  frame pointer (large frames, `alloca`-like cases).
- `WINAPI`/`CALLBACK` functions are `__stdcall` as usual; `extern "C"` assembly entry points keep
  their own conventions (the engine's rasterisers use `enter 0,0` and save every register).
- An unused parameter is written by the studio as a bare expression statement (`argc;`). It emits
  no code but is not free: see section 6.

## 2. Names and compiler-generated symbols

Mangled names (in objects, libraries and map files; the image itself has none):

| pattern | meaning |
|---|---|
| `@Class@member$q...` | a member; `$qqr` = fastcall, `$q` = cdecl; the rest encodes parameter types (`p` pointer, `r` reference, `x` const, `i` int, `l` long, `f` float, `uc` unsigned char, `v` void, `e` ellipsis, `t1` "same as parameter 1", `10SimManager` = length-prefixed class name) |
| `@Class@$bctr$...`, `@Class@$bdtr$...` | constructor, destructor |
| `@Class@$bnew`, `$bdele`, `$basg`, `$bsubs`, `$beql` ... | operators (`new`, `delete`, `=`, `[]`, `==`) |
| `@ns@Class@member` | namespaces and nested classes are further `@` levels |
| `%Vector$t11SSComponent%` | a template instance (`$t` + arguments); `$tpv` = `void *`, `$ti` int, `$tl` long (`Int32` here is `long`, a different instance from `int`) |
| `@Class@3` | the class's virtual table |
| `@Class@3$vsn` | the block of this-adjusting thunks for a secondary base's table |
| `@$xt$Class`, `__tpdsc__` | a type descriptor (RTTI; section 9) |
| `_STCON0_`, `_STDES0_` | the unit's static-constructor and static-destructor functions |
| `_INIT_`, `_EXIT_` | the linker-gathered tables of those functions (section 4) |
| `@_$EC..`, `@_$FC..` | compiler-generated 8-byte data items seen in a few units' `_DATA` (purpose not established) |
| `__vector_new_`, `__vector_delete_`, `_vector_new_ldtc_` | runtime helpers for arrays of objects with constructors |

Unnamed-namespace statics are qualified `__UNNS__<unit>::`.

## 3. What one translation unit contributes, and in what order

An object file (OMF) has these pieces; the linker keeps each unit's pieces contiguous, so a unit is
recognisable in the image. **Measured** unless marked.

**Code (`_TEXT`, class CODE), in this order:**
1. The unit's functions in source order. `static` functions *defined in a header* (not `inline`)
   are emitted in every unit that includes the header, at the unit's start in include order: the
   same run of small functions opening dozens of units is a header's statics, and marks unit
   boundaries.
2. `_STCON0_` then `_STDES0_`, if the unit has globals with constructors: they construct/destroy
   the unit's globals in definition order.
3. Out-of-line copies of inline functions the unit needed (inline virtuals defined in a class body,
   inline members whose address is taken), template instances (section 10), compiler-generated
   constructors/destructors, virtual-table thunks. Each is its own COMDAT-like virtual segment.
4. Type descriptors (`@$xt$`): **these live in the code segment**, not in data. Runs of non-code
   bytes between functions in `.text` that hold class-name strings are RTTI.
- **Floating-point and `long double` constants are in the code segment, right after the function
  that uses them** (after its last `ret`, 4-aligned), not in `.rdata`. Jump tables for `switch`
  (a byte index table and an address table) are also in the code segment after the function
  (seen throughout; their exact layout was not studied). A function's "extent" therefore includes a
  constant pool; a function start detected inside it is false.
- A macro that defines a function (`IMPLEMENT_PERSISTENT_TAG` here emits `getClass`) emits it where
  the macro stands.

**Initialised data (`_DATA`), in this order:**
1. Initialised statics and globals in definition order (function-level `static` tables in function
   order). *Any* initialiser, even `= 0` or `= { 0 }`, puts an object in `_DATA`; none puts it in
   `_BSS`. An unreferenced initialised static is kept. `char` arrays are 1-aligned, int/float/
   pointer data 4-aligned.
2. The string pool: literals in textual order of first appearance, *including literals in headers*
   (default arguments such as `const char *ext = ".dtb"` are emitted at parse time in include
   order, whether or not the function is called). So the first bytes of a unit's pool identify
   which engine headers it included and in what order.
3. Virtual tables (`@Class@3`) of classes whose constructor or destructor the unit defines
   (DATA-class virtual segments).
- A namespace-scope `const long double`/`static const float` object in a header lands in `_DATA`
  of every including unit; a `#define` or enumerator leaves nothing. `const` does not mean
  "no storage" here.
- A static object of a class with a constructor is in `_BSS` (built by `_STCON0_`), unless it has
  a constant initialiser.

**Uninitialised data (`_BSS`):** the unit's uninitialised statics and globals in definition order.

**Thread-local data (`_TLS`):** only the runtime's exception state uses it here. References to a
thread-local are *not* relocated in the image: the operand holds a small offset into the TLS block
(0x4, 0x28, ...), where an ordinary global reference holds a relocated address.

**Debug information** (`-v`): the object carries line records and, per register variable, the
register it was assigned. `-v -vi` also changes code generation: see section 5.

## 4. The linker (`ilink32`) and the image

All **measured** by linking the rebuilt objects and comparing with the original.

- **Sections, in order:** `.text`, `.data` (initialised data then BSS), `.tls`, `.rdata`, `.idata`,
  `.edata`, `.rsrc`, `.reloc`. Section alignment 0x1000, file alignment 0x200, image base
  0x400000, entry RVA 0x1000 (start of `c0w32.obj`), linker version 2.25, subsystem GUI 4.0.
  `.rsrc` before `.reloc` and the names `.text`/`.data` distinguish ilink32 from the older tlink32
  (`CODE`/`DATA`).
- **Module order = command-line order** of the objects, for code, data and BSS alike: startup
  object first, the program's objects, then library members as pulled, runtime last. (ilink32
  reorders objects by a function of the *length of their file names*; equal-length names keep the
  given order.) Within `.text` a module is: its code, then the instances and thunks it keeps.
- **COMDAT resolution:** for a virtual segment (template member, inline copy, vtable) defined by
  several objects, the copy in the *first object in link order* is kept, and a segment nothing
  refers to is dropped. So an instance sits in the first unit that emitted it, and only the members
  something calls survive (often just constructor, destructor, `resize`).
- **Unreached data segments are dropped** too: a header's default-argument literals vanish from a
  unit that never refers to its pool.
- Code is padded between modules with `0x90`; pieces are 4-aligned.
- **Head of `.data`:** the `_INIT_`/`_EXIT_` records, one per unit with a `_STCON0_`/`_STDES0_`
  (325 here), before any module's data.
- **Imports:** 11 DLLs here, in an order the same link line reproduces (what sets it was not
  isolated); each import gets a 6-byte
  `jmp dword ptr [IAT]` thunk; the thunks are grouped per DLL in IAT order, each group 4-aligned,
  and the whole block sits at the *end* of `.text` after the runtime. Calls go to the thunk.
- **Exports:** the export directory's module name is the *output file name* given to the linker.
- **Resources:** the directory is sorted (type id; within a type names alphabetically before
  numeric ids), data laid out in directory order; order of `.res` files does not matter except
  that icon ids are renumbered.
- **Relocations:** entries within a page are in the linker's own (unsorted) order.
- **Noise:** ilink32 leaves a time stamp in the COFF header and in every resource directory, and
  *uninitialised buffer contents* in: section headers' PointerToRelocations/Linenumbers and their
  counts, import descriptors' TimeDateStamp and ForwarderChain, the pad byte after odd-length
  import names, and the 2-byte pads after each DLL's thunk group. These contain fragments of symbol
  names from the link and are not data. Two links of the same input differ only in the time stamps.
- Identical literals in different modules are *not* generally merged; a literal seen at another
  module's address is usually a named `const char x[]` global that both refer to.

## 5. Frames and locals (`-k-`, `-a4`)

- **No frame pointer by default.** Prologue: pushes of the callee-saved registers the function
  uses (`EBX`, `ESI`, `EDI`, `EBP` in that order), then `add esp,-N`. Epilogue mirrors it. Locals
  are `[esp+k]`. **Measured.**
- **Slot order.** Scalars take the lowest slots and aggregates the ones above, each group in
  *declaration order*; inner-block locals follow the function-level ones; two locals of disjoint
  scopes share a slot. `char` arrays of up to 10 bytes are placed with the scalars; larger ones
  with the aggregates. (**Measured**, with exceptions: small 8-byte structs sometimes sit above the
  scalars. Map the frame before trusting the rule.)
- **An inline function's parameters and locals get slots in the caller**: a by-value parameter of
  an inline is a temporary in the caller's frame, allocated after its argument is evaluated; the
  inline's locals take slots in order of first use (a function's own take declaration order).
- **A never-read local keeps its slot**: `float x = expr;` never used drops the store and keeps
  the slot (and a constant initialiser still enters the constant pool). An unused aggregate
  (`Point3F temp;`) leaves an untouched hole. Unreferenced holes in a frame are dead locals.
- **`-v -vi` (debug info with inline expansion on) reserves a 100-byte area per inline-expansion
  temporary of class type.** Frames exactly 100 bytes too large for the code they hold are this
  switch, not source. **Measured.**
- A dead zero initialiser (`T *p = 0; p = f();`) costs a slot and a store.
- An initialised local array declared without a bound (`T t[] = {...}`) is placed differently from
  the same array with its bound.
- A local whose address is taken, or that is `volatile`, lives in memory; one `volatile` local
  also changes the argument evaluation order of *every* call in the function. **Measured.**

## 6. Register allocation

The single largest source of "same logic, different bytes". The model below comes from the
recovered source of Borland C++ 2.0's code generator (`borland-reborn`, `VARUSES.C`, `REGVARS.C`)
tested on 5.02 with small compiles. See `lessons/registers.md`, "The allocator", for the tables.

- **Candidates** are parameters, named locals, *and compiler temporaries*: the parameters and
  results of expanded inline functions, common subexpressions, induction pointers the optimiser
  makes for `p[i]` in a loop.
- **Weight.** Each textual mention adds the weight of its block: 1 outside loops, multiplied by 3
  per loop nesting level. A definition is a mention. A mention that emits no code still counts
  (`x;`, an unused `T *a = x;`). An argument passed to an inline counts for the argument.
  A common subexpression weighs 3 per occurrence it replaces in a loop. **Measured.**
- **Score** = weight, +2 if the variable's arrival register is free (parameters), -1 for a local,
  -2 for a parameter without one. (2.0's source; consistent with 5.02.)
- **Assignment.** Best score first, one at a time, each taking the next register of the pool
  **`EDX`, `ECX`, `EBX`, `ESI`, `EDI`** (`EAX` too when no parameter holds it), then `EBP`.
  Variables whose life crosses a call need a callee-saved register (`EBX`/`ESI`/`EDI`/`EBP`).
  **Measured.**
- **Ties** go to the candidate met first (first declared/used); a named local beats a temporary
  of equal weight. Scope nesting does not break ties in 5.02 (it did in 2.0). **Measured.**
- **Parameters hold their arrival register while locals are placed**, as long as their life does
  not cross a call: a local that outranks a live parameter still does not get that register.
- **A cut-off, not a fixed count.** Roughly the 28 to 31 heaviest candidates of a function get
  callee-saved registers; the rest live in memory. In a very large function (a 49 KB console
  command dispatcher) one cut-off governs every `case` arm, so a change anywhere moves spills
  everywhere. **Measured; the exact rule is not known.**
- **A candidate needs a minimum weight** to get a register at all, and the minimum depends on how
  many calls its life crosses; `EBP` is opened (pushed) only when a fourth callee-saved candidate
  clears it. **Measured, not fully modelled.**
- No index/address register preference survives from the 16-bit compiler.
- Consequences a decompiler can use in reverse: the register a value lives in tells its *rank*,
  i.e. roughly how often the source mentioned it relative to its neighbours; a parameter that is
  spilled at entry and never read (`push ecx; mov [esp],ecx`) was mentioned once somewhere in the
  body; a value kept in a stack slot though registers look free had too few mentions (a local
  used once after its definition).
- What changes weights without changing code: `if( a && b )` against nested `if`s (operands are
  loaded a different number of times); a `break` after the last `case`; a cached local against
  re-evaluating an accessor; a free function over an object against a member (one more candidate);
  a member's *type* elsewhere (an inline `operator=` of a `BitSet32` member adds temporaries that
  an `Int32` member does not).

## 7. Instruction idioms and the source behind them

Booleans (`bool` is a 1-byte type distinct from `unsigned char`):

| code | source |
|---|---|
| `movsx r,byte; cmp r,1; sbb r,r; neg r` | `!b` where `b` is a real `bool` (a `UInt8` gives `test; sete`) |
| `setne al; and eax,1` | a value converted to `bool` (`flags.test( m )`, an `Int32` passed to a `bool` parameter) |
| `test r,MASK; jne` with no `setne` | `if( x & MASK )` directly |
| the conversion twice in a row | `f() == false` / `(bool) x == true` written out |
| `xor eax,eax; mov al,[m]; mov [slot],al` | a byte field read through an accessor returning `int` |
| `mov al,1` / `xor eax,eax` then `ret` | `return true` / `return false`; bool results are tested with `test al,al` |

Arithmetic and floating point:

| code | source |
|---|---|
| `fld c; fsubr x` / `fdivr` | compound assignment `x -= c`, `x /= c` |
| `fld x; fsub c` | `x = x - c` |
| `fld tbyte ptr [pool]; fmulp` | division by a constant, folded to a multiply by a 10-byte reciprocal the compiler computed (`x / 30.0`); the constant sits after the function |
| `call __ftol` | `(int)` of a float; a project may replace `_ftol` (here a 19-byte version using a static control word) |
| `add [slot],0` | `y += K` with `K == 0`: not folded |
| `lea r,[r+r*2]`, or `add r,r` chains | the factor order and shifts as written (`a*3*2`, `(h+4)<<1`); not canonicalised |
| stores of one register to several places | `a = b = c = 0` |
| `mov r,imm32` float bit pattern stored | a float literal assigned (`x = 1.0f`), no FPU involved |
| `rep movsd` / unrolled dword copies | struct assignment; three dword copies through one register = a whole 12-byte struct copy |
| `lea r,[tmp]; ...; fld [r]` selecting between two addresses | `min()`/`max()` templates taking and returning references |

Control flow:

- `switch` arms are laid out in **source order**, not value order; dense switches use a jump
  table in the code segment after the function, preceded by `cmp r,N; ja default`. A one-case
  `switch` compiles to `sub r,imm; jne`, an `if( x == K )` to `cmp`.
- Code after a `return` is compiled (dead blocks survive).
- `if( !c ) return; body` and `if( c ) { body }` produce different load scheduling; so do
  `if( a ) continue; if( b ) continue;` and `if( a || b ) continue;`.
- An explicit `else return` re-reads a member at the join; a ternary and an `if`/`else` assigning
  one variable differ in which arm falls through.
- Strength reduction makes walking pointers from indexed loops (`rec[ i ].field` -> a pointer
  stepped by the element size, based at the field the loop reads first). A decompiler should not
  present these as source pointers.
- Inline `strcmp`/`strlen`/`strcpy`/`memcpy` are `repne scasb` / `rep movs` sequences.

Calls:

- A virtual call is `mov r,[obj]; call [r+slot*4]` with `obj` in `EAX`. A call through a secondary
  base's table adjusts `this` (`add eax,K`) first.
- This-adjusting thunks are 8 bytes: `add eax,-K; jmp target`, emitted in a block per class
  (`@Class@3$vsn`) after the unit's code. Runs of these are not functions.
- Two calls in one expression keep the receiver live across the first; a named local for the
  first result does not.

## 8. Constants and the string pool

- Float and double constants: after the function in the code segment, in order of first use,
  *including constants of dead initialisers* (`float x = 0.0f;` overwritten before use still puts
  `0.0f` first). 4 zero bytes before a double that look like alignment can be a dead `float = 0`.
- A constant expression in `long double` literals is folded in long double; mixed float
  expressions fold in float: `3.5f * 1.05f` is one bit off the decimal literal. Borland's own
  decimal parsing is imprecise for some literals; reciprocals (`1.0L / 49152.0L`) reproduce where a
  typed decimal does not.
- String pool order is textual order, not evaluation order. `char x[N] = "";` adds a one-byte `""`
  literal to the pool; `= { 0 }` does not. A literal ending in an explicit `\0` has two NULs.
- A literal in the pool that nothing refers to is a real statement the optimiser removed
  (`const char *name = "none"; name = lookup();`), or belongs to an uncalled function nearby.
- A writable string referred to through a register with offsets (`mov esi,lit; [esi+4]`) is
  `char *p = "..."` (a pointer to a pool literal), not an array.

## 9. Classes, constructors, vtables, RTTI

- **Constructor phases.** Base constructor call, vptr store(s), member constructors in declaration
  order (inline ones expanded), then the body. An inline member constructor that does nothing
  leaves nothing; one whose member is used later in the same constructor leaves a hoisted
  `lea r,[this+off]`. A `BitSet32`-like member's constructor stores its zero even when the body
  stores it again: **the dead first store of a member is kept** (two stores to one field back to
  back are source, not a decompiler artefact).
- **Destructors.** A user-written destructor (even empty, `~X() {}`) stores the vptr before
  calling the base destructor; a compiler-generated one does not. The scalar deleting destructor
  takes a flag argument and calls `operator delete`. `delete p` null-tests `p`.
- **Arrays of objects** are built with `__vector_new_` loops; a member array of constructed
  objects shows as a helper call with the element constructor's address, count and size.
- **Vtables** are in `_DATA` after the unit's strings, one per class per base with virtuals; slot
  order is declaration order, overrides in the base's slot. A class "missing" entries in a
  secondary table lacks declared overrides of that base. An override whose address equals the
  base's slot is not an override.
- **Where they are emitted:** vtable and thunks go to every unit that defines the class's
  constructor or destructor (inline ones included), so a class with inline constructors has its
  table in several objects and the linker keeps the first.
- **RTTI (`-x-` exceptions off, RTTI on):** a type descriptor per class in the *code* segment:
  size, flags, the class name as a string, and for a derived class pointers to its bases'
  descriptors. `dynamic_cast<T *>` passes the source and target descriptors to a runtime helper.
  **The descriptor strings are the original class names**, namespaces and template arguments
  included (`Vector<FormationDefinition> *`, `SaveGame::Inventory`), and survive in a stripped
  image: this is the best source of real names (section 13). A descriptor nothing refers to
  directly is usually a base class's, referred to from the derived class's descriptor.
- Static objects: `_STCON0_` calls constructors in definition order and registers nothing;
  `_STDES0_` destroys in reverse. A function-local `static` with a constructor has a guard byte in
  `_DATA` and is built on first call.

## 10. Templates (`-Jg`)

**Measured** with about seventy small compilations (`lessons/link.md`).

- A unit emits an instance **whole or not at all**: every member of `Vector<T>`, inline ones too,
  each as its own virtual segment.
- It emits when (a) the instance's constructor is generated or called in the unit (a global, a
  local, `new`, a member of a class whose constructor is defined there), or (b) the unit names the
  type *only* where it need not be complete (a pointer or reference parameter, a typedef, a
  pointer member).
- Any use that completes the type cancels (b), wherever it appears in the unit: an
  `extern Vector<T> x;`, a by-value member, `sizeof`, any member call or inline body. Then
  non-inline members are external references.
- Instances are emitted in the order each was first named in the unit.
- With the linker rule of section 4, an instance's members appear after the code of the first
  unit in link order that emitted them. One identical body exists per element *type*, so
  byte-identical copies of `Vector<A *>::resize` and `Vector<B *>::resize` sit in different units;
  which is which follows from the unit, not the bytes.
- `typedef long Int32` makes `Vector<Int32>` and `Vector<int>` different instances, and binding
  `const int &` to an `Int32` creates a converted temporary on the stack.

## 11. Runtime library (`cw32mt.lib`, `c0w32.obj`)

- The multithreaded static RTL is linked last; its members appear in library order. Exception
  handling (`XX.CPP`: `__ExceptionHandler`, `_CatchCleanup`, ...) refers to thread-local state
  through unrelocated TLS offsets (section 3).
- RTL functions are padded after `ret` with `xchg ebx,ebx` (`87 db`) in the shipped library;
  an image may show other pad bytes there if it was linked against a differently built RTL.
- A program can replace RTL members by defining them itself (here `_ftol` and `stricmp` come from
  the game's own assembly file, placed mid-image, not from the library).
- `min`/`max` are function templates on references; `atoi` is an inline over `atol`.
- `operator new`/`delete` may be replaced by the program's own allocator module.

## 12. Seeing what the compiler did

- `bcc32 -S` (with `-v`) writes assembly with a comment after every statement naming the occupant
  of each register, temporaries included: `?live1@480: ; EDX = i, ECX = e, EBX = @temp7`. This is
  the allocation itself. (`bin/ssm live FILE NAME` wraps it.)
- The same listing interleaves source lines, so statement-to-instruction mapping is exact.
- Objects built with `-v` carry line records and register-variable records in their debug info.
- `bcc32.exe` 5.02 is 700 KB, unpacked, one 558 KB code section; its register-variable chooser
  descends from 2.0's `ASSIGN_REGISTER_VARIABLES`/`REGISTER_VARIABLE_SCORE`. The string
  `gen register variable '%-12s' : register = %u` in it belongs to the debug-information writer
  (pushed at 0x0047acb0, guarded by a flag at 0x004e16d0), not to the allocator.
- `tdump`, `tlib` and `cpp32` (preprocessor with `#line` output) from the same installation give
  object dumps, library members and include chains.

## 13. Recovering names and types from a stripped Borland image

In rough order of yield:

1. **Type descriptor strings** in `.text` (section 9): class names, base lists, template
   arguments, nested and namespace qualification, object sizes.
2. **Assert-enabled sibling builds.** Tools built from the same engine with asserts on carry
   `Class::function: message` strings with source file and line (`reference/TexTable/` here).
3. **Persistence/registration tables**: class-name strings and tag ids next to `getClass` stubs.
4. **Console and script names**: command and variable name strings registered at start-up name
   the globals and callbacks they bind.
5. **Vtable shape**: slot counts and which slots a class overrides place it in a hierarchy; the
   thunk blocks give secondary bases and their offsets (`add eax,-0x6c`).
6. **Unit boundaries** (section 3) group functions into source files: a header-static series, a
   pool that restarts with header literals, `_STCON0_`/`_STDES0_`, a run of instances and thunks.
7. **Template instance placement** names element types: a `resize` whose multiply constant is
   `sizeof(T)` after unit U's code is `Vector<T>` for a `T` that U uses.
8. **A later source release of the same engine** (Tribes) gives the text of most engine functions;
   the bytes decide where the two differ.

## 14. What this suggests for a decompiler

- Implement Borland fastcall exactly: `EAX`, `EDX`, `ECX`, floats on the stack, **left-to-right
  stack arguments**, callee pops, `this` in `EAX`, varargs as cdecl, `AL` for `bool`.
- Treat post-function bytes in `.text` as that function's constant pool or jump table, and
  class-name-bearing records between functions as RTTI; do not create functions there. Recognise
  8-byte `add eax,imm; jmp` thunk runs and 6-byte import thunks as such.
- Parse type descriptors to create classes with names, sizes and bases before decompiling.
- Use unit structure: header-static series, `_STCON0_`/`_STDES0_`, pool starts and vtable runs
  partition the image into source files; present functions grouped that way.
- Recognise template instances by body and name them by element size and owning unit.
- Do not resolve TLS-offset operands as addresses.
- Map idioms back to source forms (section 7): the `sbb/neg` bool negation, `setne/and 1`
  conversions, `fsubr`/`fdivr` compound assignments, reciprocal multiplies as divisions,
  struct copies, `min`/`max` on references, `__vector_new_` loops as arrays of objects, strength-
  reduced pointers as indexed loops, dead first stores in constructors as member initialisation.
- Show register-rank evidence: the allocation order `EDX, ECX, EBX, ESI, EDI, EBP` by weight means
  a value's register bounds how often the source mentioned it; an unread spilled parameter was
  mentioned; an untouched frame hole is an unused local of that size.
- When emitting C++ meant to recompile to the same bytes, preserve what the compiler does not
  canonicalise: statement order, `&&` against nested `if`, compound against expanded assignment,
  factor order, declaration order of locals, `bool` against byte types, `int` against `long`.

---

*Sources: `lessons/` in this repository (symptom-keyed, with the function each entry was confirmed
on), `HANDOFF.md`, and `<borland-reborn>` for the 1991 code generator. Last updated
2026-11-25.*
