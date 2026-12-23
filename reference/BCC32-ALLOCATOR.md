# The register allocator of bcc32.exe 5.02

Found 2026-12-01 by reading `objdump -d` of a copy of `BC5/BIN/bcc32.exe` (700,416 bytes; CODE at
0x401000, DATA at 0x48a000) with the Borland C++ 2.0 source (`<borland-reborn>/bc20/bcc/src/codegen/`)
as a map, and by running the compiler under `winedbg --gdb --no-start` with gdb in batch mode (breakpoints
with `commands` that print the table, hardware watchpoints on its fields). Everything here was seen
in a debugged run unless it says "read". `ssm alloc` (`ssm/alloc.py`) is built on it.

5.02 is not 2.0's allocator. 2.0 picked the best-scoring variable of the scope tree repeatedly
(`REGVARS.C`); 5.02 builds a table of every value the optimized code uses, with interference sets,
sorts it once by weight and colours it. What survives from 2.0 is the idea of a loop-weighted use
count; the factor (4, not 3), the conditional halving, the doubling of temporaries, the address-taken
penalty and the 31-entry cut are 5.02's.

## Addresses

| address | what |
|---|---|
| 0x49f754 | number of entries in the candidate table (at most 127 while counting; cut to 31 at the sort) |
| 0x49f758 | the candidate table: 20-byte entries (below) |
| 0x49f6a8 | the current block weight while counting: 0x100 at the function's top (0x40f198) |
| 0x49f280 | the current function's record; `+4` heads the list of its variable records (linked by `rec+0x10`) |
| 0x40de98 | count one use of a record: find or add its entry (0x40de44), add 0x49f6a8 to its weight |
| 0x40dd48 | the counting walk over an expression tree, dispatched by IR opcode through the table at 0x48dec4 |
| 0x407854, 0x407838 | the fold: `if( c ) goto L; S..; L:` becomes an if node over S (the only node the walk halves, 0x40eb44, opcode 0x8a) when no other label lies between; jump threading 0x4077f4: "Which ifs are halved: the fold" |
| 0x40ecb3 etc. | a loop: block weight `<<= 2` (x4), capped at 0x1000000 (0x40ecb9, 0x40ed22, 0x40edb0, 0x40f067) |
| 0x40eb67, 0x40ebee, 0x40ec46 | read as a conditional's arms: block weight `w/2 + 1`; measured, only an `if`'s own statement is halved (an `else`, `?:` arms and `&&`/`\|\|` right sides are not; a `switch` arm is `w/k + 1`): "Counting" |
| 0x40f175 | one extra use (0x100) for the function's return-value record |
| 0x411a60 | counts to priorities, then a stable insertion sort, highest first; then indices (`rec+5`) and the cut to 31 |
| 0x410f6c | interference: ORs a set of entries into each entry's conflict set (`+8`) and constraint word (`+0x10`) |
| 0x418d30 | the colouring |
| 0x418bc0 | which entry the colouring takes next |
| 0x418aa8 | eviction: a lower-ranked conflicting entry gives its register up (`weight = -1`) |
| 0x414484 | registers held by a set of entries; 0x4a01d8 = registers available (0x3f, \|0x40 when EBP is free: 0x418d6a) |
| 0x41463c | the registers an entry's constraint word allows |
| 0x4a0200 | register-set bit -> register code; 0x48e490 register code -> set bit |
| 0x4019ec | the `?live` comment of `-S`: walks the table by a bit set of live entries; `[e+4]` is the record, `rec+4 & 7` the register, `rec+0x1c` the name, `@temp%d` the entry's index when it has none |
| 0x4099f0 | marks a record address-taken (`rec+1 \|= 0x20`); called only from 0x40be69, where the IR's address-of node (opcode 0x1a) is built from the front end's tree |
| 0x40b8bd, 0x409054, 0x40c34b | a record or node made from a front-end node with flag 2 (volatile) gets `rec+1 \|= 2` |
| 0x40618e | the `-S` writer's `proc near` line (once per function, before its code is generated) |
| 0x4115a3..0x4115e5 | a dead assignment to a candidate inside the cut becomes an expression statement (opcode 0x87), after it was counted: "Phantom entries" |
| 0x41c450, 0x41c3b4 | a call's register arguments, sorted by their demand key (node `+6`), ties last first: "The order of a call's register arguments" |
| 0x40847c, 0x4084cc | the scope nodes (opcode 0xa6) of a block that declares a local, each a label that ends a scheduling window: "Scope labels" |
| 0x48e958 | the code generator's table of routines by IR opcode (`[opcode*4+0x48e958]`): 0x1c (an integer store) 0x41ae78, 0x1d (a floating store: `float`, `double`, `__int64`) 0x41ba78 |
| 0x40d424 | the loop strength reduction's recycler: from the 32nd table entry on, a loop's induction temporary is an earlier sibling loop's record ("Loop strength reduction", "Recycling") |
| 0x41ba78, 0x41bab8..0x41bae1 | the floating store: a constant right side (node flag `+1 & 4`) asks the picker for any register whenever one is free (`cmp [0x4a01d0],0`), before it looks at the halves: "Which float constant store asks" |

Register codes and set bits: 0 EAX, 1 EDX, 2 ECX, 3 EBX, 4 ESI, 5 EDI, 6 EBP (the names table at
0x48a263 is in that order). The lowest free allowed bit is taken: EAX, EDX, ECX, EBX, ESI, EDI, EBP.

## Records

A variable record (`rec`) is made for each front-end symbol or temporary the IR names (0x40b88f; name
copied to `+0x1c`):

| offset | what |
|---|---|
| +0 | kind: 0 a local or temporary, 1 a parameter, 4 and 7 special (seen: 7 the function's return value record), 8, 0xb |
| +1 | flags: 0x01 used, 0x02 volatile (never a candidate), 0x08 has a register, 0x10 has a stack home (`+0xc` its offset), 0x20 address taken / lives in memory, 0x80 (a global, read) |
| +3 | the scope level: 1 a local or parameter of the function being compiled (0x409040, and 0x42314f for a temporary: the value of 0x4a09b0, which is the constant 1); 0 a variable the unit defines (global, `static`, function-local `static`, namespace member, ...); -1 (0xff) an external (0x40b964, 0x409171); 2 a pushed area (0x40c045). See "Priorities and the sort" |
| +4 | register code (`& 7`; `+8` for a byte or word value) |
| +5 | index of its entry in the table |
| +8 | type: `[type]` a kind byte (4 int, 5 pointer, 9/0xa floating: no register, 0xb a small struct), `[type+4]` the size |
| +0xc | stack offset once it has a home |
| +0x10 | next record of the function |
| +0x18 | the front-end symbol (0 for a temporary) |
| +0x1c | the name, inline (`<temp>`, `<typeinfo>`, or empty for an optimizer temporary) |

## The table entry (0x49f758 + 20 * k)

| offset | what |
|---|---|
| +0 | weight: the counted uses (0x100 = one use outside loops), then the priority after 0x411a60 |
| +4 | the record |
| +8 | conflict set: bit j = entry j is live at the same time (filled after the sort, by index) |
| +0xc | the register given, as a set bit (one bit) |
| +0x10 | constraint word: bits 10-12 a set of registers it should avoid (seen 7 = EAX/EDX/ECX for values live across a call), bits 6-9 a register demand class, used by 0x418bc0 and 0x41463c |
| +0x12 | a parameter's arrival register (0x418dfa) |

## Counting

Each use of a record in the optimized IR adds the current block weight. So the weight is not counted
from the source text: inline expansions count (their parameters are temporaries or are replaced by
the argument), a definition counts once (`T *x = f();` is one use), and dead code the optimizer removed
does not. The block weight is 256 at the function's top, x4 inside each loop (capped at 4^8), and in
the statement an `if` controls it is `w/2 + 1` (129/256, about half a use, in a top-level `if` arm; 513/256 in an
arm inside a loop: the `.01` fractions `ssm alloc` prints).

Which arms are divided (measured 2026-12-01: probe functions appended to a small file, `alloc.table` on the
text, each variable mentioned only in the place tested; `scripts/test_alloc.py` keeps four of them):

| place of the mention | weight | seen |
|---|---|---|
| the statement an `if` controls (whether it ends in `break`/`return`/`continue` or not), when the if folds (below) | `w/2 + 1` | 3 x 129 at the top |
| the `else` of that `if`, after an arm that leaves or not, and an `else if` chain's later tests | `w` | 3 x 1024 in a loop, after `{ ..; break; }` and after a plain arm alike |
| either arm of a `?:`; the right operand of `&&` or `\|\|`, in a condition or as a value | `w` | 2 x 256 |
| an arm of a `switch` (the statements after a run of labels) with k arms, one more when there is no `default` | `w/k + 1` | 513 (2 arms), 342 (3, or 2 and no default), 257 (4) in a loop |
| after an `if`/`else` or a `switch` | `w` | |
| **after `if( c ) continue;` (no else) at the top of a `for` or `do` body**, to the body's end, when the fold below allows it | `w/2 + 1` | 513 in a loop (`jump1.cpp` jA1, jA8, jA12) |

So `if( c ) { ..; break; } rest` and `if( c ) { ..; break; } else { rest }` count `rest` alike (at full weight),
and so does `if( c ) { a } else { rest }`: only the `if`'s own statement is halved; but `if( c ) continue; rest` in a
`for` body halves `rest` (the next section). `Damage::repair`'s `link`
(entry 1, 30.01 uses: the `else` arm after the self arm's `break`) is what the text gives once the `else` is
not halved; the model said 15 before. Work moved into a `switch` arm from after the switch (casesink) is
divided by the number of arms; that is what made `populateDisplayModeLists` match. The table at
0x40eb67, 0x40ebee, 0x40ec46 above was read, not traced: it is not the `?:` and `&&` arms. Measured: `int s = 0; for( int i = 0; i < n; i++ ) s += p[ i ]; return s;`
gives the induction pointer the optimizer makes for `p[ i ]` 5 (priority 10: it is a temporary), `i` 9,
`s` 6, `n` 4, `p` 1; registers: the pointer EAX (it shares it with `p`, whose life ends where its own
begins), `i` ECX, `s` EBX, `n` EDX (its arrival register).

### Which ifs are halved: the fold (0x407854)

Found 2026-12-03 from `StaticShape::playingAnimationsChanged` (the table weighs `playing` 5.01 after `if( !w ) continue;`
and 8 after `if( !w ) continue; else { .. }`), measured with the probes `reference/alloc/probes-2026-12-02/jump1.cpp`..
`jump4.cpp` (`probe.py FILE --uses`: every counted use with the block weight at that moment), then read in the code.

The counting walk halves exactly one thing: the body (`+0x10`) of an IR node of opcode 0x8a (0x40eb44: the condition at
`w`, the body at `w/2 + 1`).  There is no if/else node in practice (0x8b, 0x40ebb8, is never made: the code at 0x407977
that would make it is behind a constant `xor edx,edx`).  The front end lowers every `if` to jumps and labels: `if( c ) S`
is `if( !c ) goto Le; S; Le:` and `if( c ) A else B` is `if( !c ) goto L1; A; goto L2; L1: B; L2:` (0x4086f0 builds the
conditional jump: an 0x8a node whose body is one goto, 0x90, to a label node, 0x91).  The pass at 0x407854 (a walk of
each statement list, linked by `+0x18`/`+0x14`, recursing into if bodies, while and switch bodies and blocks; repeated
while anything changes) then, per opcode (`op - 0x89` through the byte table at 0x40788e):

- **0x8a whose body is one goto** (0x4078cc): 0x407838 walks forward from the next statement for a label; the first
  label met must be the goto's own target, else nothing is done.  When it is, the statements between are unlinked and
  become the 0x8a node's body, the condition is negated (0x40776c) and the label's use count drops (the label goes at 0).
  `if( c ) goto L; S1..Sn; L:` -> `if( !c ) { S1..Sn }`: S1..Sn are halved from then on.
- **0x90, a goto** (0x4079ba): its target is replaced by 0x4077f4's (a label followed, labels skipped, by another goto:
  jump threading), and a goto followed by its own target is removed.
- **0x91, a label** (0x407a12): dropped when no jump uses it.

The order matters (`jump5.cpp`, `jump6.cpp`): the pass visits each list front to back and repeats it while anything in
*that* list changed; an if whose fold fails is threaded at once (its jump retargeted past its end label when a jump
follows that label), and a threaded if can fold only to its new target.  So in `if( a ) { h( y ); if( b ) { h( z ); if( c )
h( x ); else h( 7 ); } } else ..` the `b` test fails on the inner if/else's labels in the first round, is threaded to the
outer if/else's end and never folds; `a`'s then-arm folds in the second round: y and z halved once, x twice (`jF4`).  In
`if( a ) { if( b ) { h( z ); } } else ..` both fold (`jF1`).  `ssm/live.py`'s `fold_analysis` runs this pass on the
lowered statements (it is not a rule over the source); what follows are its effects in source terms.

So **an if is halved when it folds**: when no label is left between its jump and its end label.  What leaves a label in a
statement list (blocks are flattened into the list; a declaration's scope node is no label):

| construct | leaves a label |
|---|---|
| an if/else | its end label, unless a `break;`/`continue;` directly follows the if/else (threaded and dropped); its `else` label when the then-arm itself does not fold |
| a plain if that does not fold | its end label |
| a `switch` | its end label when a `break` uses it, unless a `break;`/`continue;` directly follows the switch |
| a `for`/`while` loop | its break label when a `break` of its own uses it (a loop without one is self-contained) |
| a `do` loop | always: it is lowered to labels and jumps in the enclosing list (its body is NOT multiplied by 4: `jB1`, x at 256; `ssm live`'s model still says x4) |
| `break;`, `continue;`, `return`, expressions, nested plain ifs that fold, `?:`, `&&`, `\|\|` | none |

`continue` in a `for` or `do` body is a goto to a label that ends the body's statement list (the increment and the test
are outside it); in a `while` body it jumps outside the list; `break` always jumps outside (after the loop or switch,
even from a switch's last arm: `jB8`, `jD1`).  So `if( c ) continue;` (the then-statement the bare jump, braces allowed,
no else) at the top level of a for or do body folds the rest of the body into its if: **everything after it is halved
once** (a second `if( c2 ) continue;` after it is inside that body and folds nothing more: `jA8`), unless something
after it leaves a label; then a later `if( c ) continue;` after that label may fold its own rest (`jC14`).

| probe (in a `for` loop unless named) | measured | why |
|---|---|---|
| `if( c ) continue; h( x );` | x 513 | folded |
| `if( c ) break; h( x );`, `if( c ) return; h( x );` (also at function level) | x 1024 / 256 | the label is outside the list |
| `if( c ) { h( 0 ); continue; } h( x );` | x 1024 | the if's body is no single jump: a plain if (h( 0 ) halved) |
| `if( c ) continue; else { h( x ); }` | x 1024 | if/else: the else at w |
| `if( c ) { h( y ); } else continue; h( x );` | y 513, x 1024 | |
| `if( a ) continue; h( y ); if( b ) continue; h( x );` | y, b's test, x 513 | the first folds, once |
| `while( n-- ) { if( c ) continue; h( x ); }` | x 1024 | no label in the body list |
| `do { if( c ) continue; h( x ); } while( n-- );` | x 129 | folded, and a do body is not x4 |
| `if( c ) continue; h( x ); if( d ) h( y ); else h( 0 ); h( z );` | x, z 1024; y 513 | the if/else's end label |
| `.. h( x ); if( d ) h( 1 ); else h( 0 ); continue; }` | x 513 | threaded: the label is dropped |
| `if( c ) continue; h( x ); for( j .. ) { if( g ) break; } h( z );` | x, z 1024 | the inner loop's break label |
| `if( c ) continue; h( x ); while( j-- ) h( j ); h( z );` | x, z 513 | |
| `if( a ) { h( z ); if( b ) h( x ); else h( 0 ); h( w ); continue; }` | z, w 1024; x 513 | the if/else not directly followed by the jump |
| `if( a ) { h( z ); switch( .. ) { .. break; } continue; }` | z 513 | threaded |
| `if( k ) { h( z ); if( b ) h( 1 ); else h( 0 ); h( 7 ); } else h( y );` (function level) | z 256 | an if/else's then-arm folds like a plain if |
| `if( k ) { h( z ); if( b ) h( 1 ); else h( 0 ); } else h( y );` | z 129 | the inner if/else is followed by the `goto L2` |
| `switch( .. ) { case 1: if( c ) break; h( x ); break; .. }` | x at the arm's weight | break jumps outside the arm's list |
| `if( a ) { h( y ); if( b ) { if( c ) h( z ); } } else h( 8 );` (function level) | y 129, z 65 | b threaded to the else's end: never folds (`jF5`) |
| `if( g ) { h( y ); if( b ) { h( z ); if( c ) h( x ); else h( 7 ); } continue; }` | y, z 513, x 257 | b threaded to the continue label, outside g's folded body (`jF6`) |
| `if( b ) { h( z ); if( c ) h( x ); else h( 7 ); } continue;` | z 513, x 257 | b threaded to the continue label in the same list: folds there (`jF3`) |

This is also the rule the next section's "a plain `if` holding an if/else or a `switch` is not halved, unless it ends
in `break`/`continue`" approximated: precisely, the if/else or switch must be directly followed by the jump.
`ssm/live.py`'s `fold_analysis` implements the table (FOLD); `scripts/test_live.py` `test_fold` keeps the probes.
**Same code, other weights**: `if( c ) continue; rest` and `if( !c ) { rest }` both halve `rest`; `if( c ) continue;
else { rest }`, `if( c ) { ..; continue; } rest` and the same with an if/else after the test keep it whole.

## Priorities and the sort (0x411a60)

For each entry, `w` = its count, then:

1. if the record is address-taken (`rec+1 & 0x20`), or is a parameter or local (`kind <= 1`) of a type
   that cannot sit in a register whole (type kind above 0xa, except a struct of 1, 2 or 4 bytes):
   `w >>= 1`, and once more when `rec+3` equals the global at 0x4a09b0 (the constant 1: the function's own
   locals and parameters, never a global; see below), then `w -= 0x2ff` (three uses); 0 becomes -1; the record is marked 0x20;
2. otherwise, a record with no name (`rec+0x1c <= 1`: an optimizer temporary) gets `w <<= 1`;
3. a volatile record (`rec+1 & 2`) or one with `rec+3 == 2` gets -1.

**`rec+3` is the scope level, and no declaration of a global changes its priority (2026-12-09).**  The
second halving is `test al,al; jle; cmp al,[0x4a09b0]; jne` (0x411aac..0x411ab9): `rec+3` above 0 and equal to
0x4a09b0.  0x4a09b0 has ONE writer in the compiler, `mov byte [0x4a09b0],1` at 0x4097e5 (start of the unit); it
is read as "the function's level" at 0x40de4a, 0x40f336, 0x4115b2, 0x411ab3, 0x423020, and copied into a
temporary's `rec+3` at 0x42314f.  The writers of `rec+3`:

| writer | what | `rec+3` |
|---|---|---|
| 0x409000 (0x409040, 0x4090a0) | a function's parameter or local, from the symbol's storage class (0x44eb28): 5 auto, 6 parameter | 1; storage class 4: 0 |
| 0x40b836 (0x40b8cf, 0x40b964, 0x40b9de) | an IR symbol node (0x40b88f): a memory symbol of storage class 1 or 2 (external): flag 0x80, linked on 0x49f2a0 | -1; other memory symbols 0; a register-class node 1 |
| 0x4090f8 (0x409171, 0x409186) | a symbol the unit defines, made when its data is laid out | storage class 2: -1, else 0 |
| 0x40c045 | a pushed area `?tN` (a struct passed by value) | 2 |
| 0x40c62e | the runtime helpers named by string (`_ftol`, ...) | -1 |
| 0x42314f | an optimizer temporary | 1 (0x4a09b0) |

So the second halving and the `rec+3 == 2` rule are for the function's own variables and pushed areas only: a
global object is always halved ONCE, `count / 2 - 3`, whatever its declaration.  Measured with
`reference/alloc/probes-2026-12-09/rec3.py` over `rec3.cpp` (each object stored eight times: count 8, priority
1.00 every time): an `extern` struct, an `extern "C"` one and a static data member declared here (-1); a struct
defined before or after the function, `static`, in a namespace, in an unnamed namespace, through a typedef,
`const`, an element of a global array, a member of a global struct, a class with a constructor, one with a
virtual table, `_export`, `__declspec(dllexport)`, `__declspec(thread)`, a function-local `static` (0); and,
for contrast, an address-taken auto struct and a by-value struct parameter (1: count 9, priority -0.75).
`volatile` on a global (the definition, or a `volatile` cast at one store) changes nothing either: the
record's volatile bit comes from the IR node, not from the global's type (the function's bytes and table are
unchanged).

What a global's COUNT is (`rec3b.cpp`): one use per mention, at the mention's weight: a member store
directly, through a member inline (`gs.setE( v )`), through a static inline (`sSetE( v )`) or through a
static inline taking the object by reference all count the same (the inline's by-value parameter is a
`<temp>` entry of its own, 2 at top level); a whole-struct assignment to a member (`gs.bounds = copy;`, two
`mov` pairs) is ONE use where the two field stores are two.

**Every site that counts a global, read out of the walk (2026-12-09, d).**  The counting walk 0x40dd48 dispatches on
the first byte of what it is handed through the table at 0x48dec4; a record is handed to it directly (records have
kind bytes below 0x14, IR nodes opcodes 0x14 and up).  There are exactly three direct calls of the count routine
0x40de98 and three places that add the block weight in place; every other use is the walk reaching the record.
Traced with `reference/alloc/probes-2026-12-09/uses.py` (every `0x40de98` call with its case and weight, every
take-back, every common subexpression made a temporary) over `count1.cpp` and `ESCSDelegate::onConnectionAccepted`:

| site | tree shape | a global's record |
|---|---|---|
| 0x48dec4[kind] = 0x40de98 | a record of kind 0, 1, 2, 3, 7 reached by the walk | counted, `+w` (a global object is kind 0) |
| 0x48dec4[kind] = 0x40de1c | kind 4 (register pseudo-variables, the special symbols at 0x40b8f6..0x40b928), 8, 0xb | not counted (no ordinary global is one) |
| 0x40e848 (IR 0x16..0x18) | record + constant: `g.m`, `g.a[ 3 ]`, `g.inner.m` (the front end folds every constant selection into one offset) | counted; **for 0x16, taken back when the constant is outside -128..127** (0x40e86f: `sub [entry],w; or [entry],1`: net 1/256) |
| 0x40e710 (IR 0x1a) | an address constant: `&g`, `g.name` decaying, `push offset g+K` | counted, whatever the offset (the 0x16 under it is walked past its take-back) |
| 0x40e67c (IR 0x36..0x39, 0x51, 0x52, 0x5d, 0x66, 0x81, 0x88) | a load or other unary over the above | the child's count; nothing of its own |
| 0x40e224 (stores, 0x1c..0x1f, op=) | the destination | a local of the function's level (kind <= 3) in place at 0x40e2d4; anything else (a global, `g.m`) walked: counted as above |
| 0x40e2b2 | a block move (type size field < 0): the struct record of the copy | counted once (a `g.bounds = p;` copy is one use, rec3b.cpp) |
| 0x40e5a8 (IR 0x94), 0x40eff4 (IR 0x9e) | a record named by the node itself | counted; no probe here reached either |
| 0x40d88c | an expression met twice in one block (the list at 0x49f6d4, 32 places, cleared by 0x40dadc) | the TEMPORARY is counted (`@tempN`, flag 0 when nothing uses it); the record inside each occurrence is counted all the same |

The weight is the block weight at the mention (top 1, x4 per `for`/`while`, `w/2 + 1` in a folded `if`'s statement,
`w/k + 1` in a switch arm; an inline's body at its call's weight), the same for a global as for a local.  The priority is
`count / 2 - 3` for every global (rec3.py); a `volatile` cast at any mention, the first included, and a `volatile`
declaration change neither (the record's volatile bit is read from the front-end symbol node when the record is made,
0x40b8b7). Measured (`count1.cpp`, eight stores or loads of `int` members): members at 0x00..0x1c count 8; at
0x70..0x8c, 4 (the four past 0x7f are taken back); at 0x80..0x9c, 0, defined here or extern, stored or loaded; four
address constants count 4 at offsets 0x80 and over too.

So a global object's count is the number of member loads and stores of it at offsets -128..127 plus its address
constants, each at its block weight; nothing else adds or takes away.  `ESCSDelegate::onConnectionAccepted` (0x0045e9cc,
the server settings as one object, ds:0x006cac84..0x006cacf8): `uses.py` lists 16 stores at the top (each a 0x16 node,
offsets 0x40..0x70, all inside the byte range) and, inside `if( name[0] )`, the `strncpy` address (0x1a) and the
`serverName[63]` store at 0.504 each: 17.008, priority 5.504.  The object starts at 0x006cac84 (`_gSsCanvasEpoch` is
0x006cac80, a target of its own), so no member sits past 0x7f; the original has one store per member, unconditional
(an `if`/`else` per clamp halves the arm but stores twice: +4 bytes each); the bounds as one `Point2F` member copied
whole is one use fewer (16.008, priority 5.004).  The floor of the ordinary forms is above 4.00, the priority at which
it would fall behind c34/c67 at the cut: **no ordinary form of the object reaches it**.  What does: any one of six
code-neutral entries above the cut taken out (`ssm alloc --rewrite`): `-c78` (the object), `-c80`, `-c85`, `-c87` (the
three `@temp`s: `BitStream::readFlag`'s `bitNum` (bs+0x10) met twice in each permission loop, common subexpressions
nothing uses), `-c81` (`g_ssClientVehicleBlacklistCount`, 1 x 16 in the inner loop's test), `-c20` (`this`): each
MATCH, 689 of 689; the source forms tried for the `@temp`s (the component and weapon loops' locals inlined into
the store, `readFlagByByte`) change the code.  **What it was (2026-12-09): none of the six.  Two COLOURED entries of
ours are one variable in the original**: the function had `int k` for two of its three fill loops and `Int32 i` for
the other four loops, both in EBX; with `i` in all six the table has one entry fewer above the cut and the bytes are
the original's.  `alloc --cut` said "the original has one local fewer above the cut (two of ours are one variable
there)" and listed 36 pairs to merge, none of them this one: it takes two lives as apart only when one ends before
the other begins, and these two interleave (k, i, k, i, i, i), each loop setting its counter anew.  When a table has
one entry too many, look at the coloured entries that share a register before the uncoloured ones.  Since (the same
day) samereg judges two bare counters by the loops that set them, and `--cut --text 3dbcdb3a` lists `i (L600, EBX) + k
(L602, EBX): one register; counters of loops apart` first; the merge climb is MATCH in one step.

Then an insertion sort, descending, stable (`jl`): on equal priority the entry created first stays ahead.
Which entry is created first is NOT first use in code order: values assigned inside a loop first, then
declaration order (see "Large functions" below, which corrects the earlier reading). Entries get their index (`rec+5`). If there are 31 or more, entries
from 32 on get index 31 and the table is cut to 31 with entry 31 set to -1: **in a function with more
than 31 values, only the 31 heaviest are register candidates at all**, whatever the registers.

The quartering only places an address-taken variable in the table; under the project's `-5` it never gets a
register (0x418f2e: an address-taken record, or a global or other record of kind above 1, is -1 when the CPU option
0x494402 is 5). An earlier version of this file said a count above 12 uses gave it one back; that is the `-3`/`-4`
behaviour, not ours (see "The colouring" below).

## The expression list: common subexpressions as candidates

Read out of bcc32 2026-12-09 (e) and measured with `reference/alloc/probes-2026-12-09/cse.py` (breakpoints on every
clear, kill, full insert, CSE check and temporary made; `cse1.cpp` is the probe file, one function per case).  The
counting walk 0x40dd48 numbers values as it goes: a list of 32 slots (count 0x49f6d0, slots 0x49f6d4), each node's slot
written to its word `+6` (-1: none).

| address | what |
|---|---|
| 0x40d848 | **insert**: the first EMPTY slot from a start index (a killed slot is reused), else append while count < 32, else **no slot** (`+6 = -1`, 0x40d87f): such a node is never found again and never made a temporary |
| 0x40de98 / 0x40de1c / 0x40dd64 | records (and the special symbols) and constants take slots like expressions: a record its own (found by `+6`), a float constant by value (`fcompp`), an integer constant by `+0xc` |
| 0x40e848 (0x16..0x18), 0x40e96c (0x19), 0x40e374 (binary), 0x40e67c (unary) .. | an expression: its children walked first, then the list searched from the first child's slot + 1 for a node of the same opcode, the same child slots, the same constant and type; found: the node takes that slot and, **unless it is a store's destination** (the walk's second argument, 1 only from 0x40e313), the CSE check 0x40dbd0 runs; not found: inserted |
| 0x40dbd0 | **the CSE check**: opcode above 0x15 (not a leaf), not volatile (`+1 & 2`), a slot, the optimisation bytes 0x49441d = 1 and 0x49441f or 0x494422 set (`-O2`), a scalar type of 4 bytes or fewer (`[type] < 0xa`, size <= 4), the slot still holding an equal node (0x40dafc compares structurally); then: the slot already a `0x92` (a temporary made at an earlier meeting): that temporary; else a new one, 0x4230bc (name byte 2, `@tempN`) with an entry made at once (0x40dc82: so it is a **counting-made entry, created after every list record**) |
| 0x40d88c | each meeting (the first and the current; later ones once each): the node rewritten in place as `0x92 temp = copy`, **the block weight added to the temporary's entry**: two meetings in a loop weigh 8 |
| 0x40d988 | a store to a record (a local, a parameter, a global by name, or the base record of `rec.m`, `rec[ k ]`): that record's slot emptied, then 0x40d8ec |
| 0x40d8ec | the propagation: every slot from there on whose operand's slot is now empty is emptied (`rec.m` after a store to `rec`, `p->m` after a store to `p`) and the count trimmed to the last full slot |
| 0x40d9ec | **a call** (opcode 0x85, 0x40e83b) and a store whose base is not a record (`*p = `, `p->m = ` through a computed pointer, 0x40e34f): empties every slot of a record of kind 2..4 (statics), of kind 0/1/6/7 with the `+1 & 0x20` bit (a global, an address-taken local), every 0x17 node (a load through a pointer) and every 0x16/0x19 node whose base is not a record or has that bit; then the propagation.  Locals that are not address-taken, constants and arithmetic on them survive a call |
| 0x40da80 | a store to an address-taken record (0x40e2f2): also every node whose base is not a known record (aliases) |
| 0x40dadc | **cleared**: at the function's start and end (0x40f1ac, 0x40f1c3); at a label something jumps to (0x91 with references, 0x40ef39: **the join of an if/else**, a `goto` target); op 0x9a; between the operands of 0x9c/0x9d (0x40efc1; not `&&`: both sides of one kept the temporary in the probe); in a `?:` (op 0xa5, 0x40f0d0) after the condition and after each arm; a loop (op 0xa2, 0x40f048: before the body and after it; the weight x4 there); the statements 0x8c, 0x8d, 0x8f (0x40ecd6.., 0x40ed3f.., 0x40edd4..); each item of 0x9e (0x40efe6); op 0x64/0x65 when not folded (0x40eafb).  Which source constructs 0x8a..0x8f, 0x9a..0x9e are was not probed beyond the table below |
| 0x40dd08 | op 0x8a (0x40eb8f) and 0x8b (twice, 0x40ec68, 0x40ec7f): the list after it is the INTERSECTION of the paths (a slot kept only if every path left the same node in it); a plain `if` between two reads keeps the temporary (measured), so the plain `if` is one of these |

Measured on `cse1.cpp` (`p->x & 7` then `p->x >> 3`, something between): nothing, a global read, a global store, a
plain `if` between, both reads in one `?:` arm, both sides of `&&`, a local struct's member: **a temporary**; a call
between, a store through `p`, an `if`/`else` between (its join label clears), a loop between, 33 values before the
first read (the list full: `FULL`, no slot): **none**.

So **a value read twice in one straight stretch of code (no call, no store to its base, no referenced label between)
is a temporary**, with an entry weighing twice the block weight, and it is in the table whether or not anything uses it
(the CSE temporaries of a stack object's member, `bs.bitNum`, are addresses the code generator folds back into
`[ebp-K]`: no register, no instruction, a place in the table).  It is not a phantom: no register is given (the table
shows `-` inside the cut).

**`BitStream::readFlag`** (`bitstream.h`, the same text in Tribes' darkstar): inlined in an expression, its `if( bitNum >
maxReadBitNum ) { error = true; return false; } ..` becomes a `?:` (op 0xa5), whose else arm starts with the list
cleared; in it `bitNum & 0x7` and `bitNum >> 3` are two meetings of `bs + 0x10` with nothing between (the store to `mask`
empties only `mask`'s slot), so **every expansion of readFlag makes one temporary, whatever the caller writes before or
after it**.  `ESCSDelegate::onConnectionAccepted` (cse.py, run 19): in each of the three permission loops the arm
starts empty, the first meeting takes slot 2 (`1` in 0, `bs` in 1), the second finds it with 8 or 9 slots in use of 32
(`bs.dataPtr` 0x16 in slot 6, `7`, `3`, the shift and the `&`): @temp23, @temp24, @temp25, 8 each, `-`.  The list never
comes near full in any of the three (13 at most), and nothing of the caller lies between the two reads; a `volatile`
cast on one read does not stop it (the temporary is the ADDRESS node `bs + 0x10`, which is not volatile; measured, 3
temporaries).  The three expansions are alike (the original's code at 0x0045f036.., 0x0045f17e.., 0x0045f2a5.. is the
same each time, mask in EAX, ESI, ESI), so a change to readFlag's text moves the table by a multiple of three entries
of one weight, never by one: `--rewrite` with all three out (DIFF 340/689) or all three out and two pads (689) shows the
arithmetic, and no ordinary readFlag text makes no temporary and the same code.  **The original makes these three too;
the one entry too many of onConnectionAccepted is not one of them** (it was a second loop counter: "Every site that
counts a global", above).

## Large functions: the 127-entry table and ties at the cut

Found 2026-12-02 by reading 0x40de44, 0x40de98, 0x40dc82, 0x40f138, 0x40f18c, 0x40f1d8, 0x411a60..0x411bd4 and the home
passes 0x419088/0x4190f1, then proved under the debugger with probe files compiled alone (a breakpoint on 0x40de44
printing the caller, the count and the record; the table at 0x411a60, 0x411b43, 0x419044; every record's index, flags and
offset at 0x419145).  `scripts/test_alloc.py` `section_large` keeps five of the probes (one debugged compile, about 2 s).

| address | what |
|---|---|
| 0x407fad | the count (0x49f754) is 0 at the function's start |
| 0x40de44 | **make an entry** for a record: `rec+5 = count`; the entry at that index is written (record, zeros); `count++` **only while count < 127** (0x40de77 `cmp edx,0x7f; jge`).  So from the 128th on, every new record gets index 127 and overwrites entry 127 (0x4a0144, a spare slot nothing else reads) and the count stays 127 |
| 0x40dc82..0x40dce8 | the same for an optimizer temporary made during counting (0x4230bc, name byte 2) |
| 0x40de98 | count one use: `rec+5 < count` and the entry there holds the record, else 0x40de44 again (a record without an entry is re-entered at 127 at every use, its weight reset: entry 127 holds the last such use) |
| 0x40f1d8 | **the loop pass**: called while the IR is built (0x40895e, 0x40bf85, 0x40bf9f, 0x40c213) for an assignment inside a loop; makes the assigned variable's entry at once and sets its bit (index < 32 only) in the loop's sets: `x++`, `x--`, `x += k`, `x -= k`, `x = x + k` with a constant k (local or parameter: 0x40f247, the basic induction variables, `[loop+0x34]`), any other assignment (0x40f25d -> 0x40d9b0, 0x40f284, `[loop+0x38]`) |
| 0x40f18c | the counting entry: first 0x40f138, then the walk 0x40dd48 |
| 0x40f138 | **the list walk**: every record of kind <= 3 on the function's record list (`func+4`, the order the records were made: parameters, then each local at its declaration, an inline's records where it is expanded), in list order, that has no entry yet, gets one (0x40f165); the return-value record one use (0x40f175) |
| 0x411b8e..0x411bd4 | the cut: with 31 entries or more, entries 32.. get index 31, entry 31's weight -1, count 31 |
| 0x4190b0..0x4190d8 | a home (pass 1/2) for a record without a register unless its index is below 0x80 and its entry's weight is 0 |

**The order of the table before the sort**, which is the order the stable sort keeps among equal priorities:

1. **values assigned inside a loop**, in the order the IR builder meets those assignments: source order, a loop's body
   before its increment (`for( .. ; i++ ) d = g( i );`: d, then i), a `while` test's `n--` where the test is, an inline
   expanded in a loop (its parameter and result temporaries are assigned at each expansion) where it is expanded;
   a declaration with an initialiser inside a loop body is an assignment (`int id = o->getId();`);
2. **then every other record in declaration order** (parameters first; a block's locals where the block is; an inline's
   records after the variable whose initialiser expands it), **used or not**: a local declared and never used takes an
   entry of weight 0;
3. then what is first counted: the induction pointers of the strength reduction, the optimizer's temporaries, globals.

| probe | table order (creation) | result |
|---|---|---|
| `int p, q, r, s, t, u, v, w;` assigned w..p, used in pairs (one weight) | k, p, q, r, s, t, u, v, w | ties in declaration order: p first, not w (`lgTie`) |
| `int a, b, c, d` (initialised); `for( i .. ) d = g( i ); while( n-- ) b += 2;` | d, i, n, b, then k, a, c | d (6) ahead of b (6), though b is declared first (`lgLoop`) |
| `for( Obj *o = find( k ); o; o = o->next ) { int id = o->getId(); .. }` with before/after locals | id, o, then k, before, after | the body's declaration before the increment |
| a `switch` whose arm 2 has a loop `x2 += g( j )` | x2, j, then k, c, top, x1, x3 | an arm's loop variable ahead of the other arms' locals |
| an inline `twice( a )` with a local `t`: `int b = twice( a );` | k, a, b, `<temp>` (v), t, c | the inline's records after b |

**The 127 limit** (`lgFull`, `many140`): with 130 locals declared and never used, then `int x = g( k ); h( x ); h( x );
h( x );`, the entries are k and u000..u125; x is the 128th record: index 127, no entry, no candidate, homed (`mov
[esp+400],eax`, read back at each use).  With 140 used locals a126..a139 are the same.  So **a record that does not get
one of the first 127 entries never takes part**, whatever its weight.  It is treated as a cut entry: a home in record
order (pass 1/2), every use read from it, the statement's scratch registers as for any memory operand (it is in no live
set: its bit `1 << 127` is bit 31 on the x86, the bit of the cut entries).

**Dead records take entries and frame**: a never-used local (weight 0) uses one of the 127; inside the first 31 it gets no
home (0x4190cd), but below the cut its index is 31 and entry 31 weighs -1, so **it is homed: 4 bytes of frame with no
code** (`lgFull`: u030..u125 and the four without an entry, 400 bytes before x).

**What this does in the open functions** (`ESBasePlugin::consoleCallback`: 881 records, 127 entries; `HercPlugin::
consoleCallback` 279 / 127; `ssParseSquadOrder` 195 / 127): the loop pass alone made 126 of ESBasePlugin's entries
(every value assigned in any arm's loop, in arm order), so the list walk had room for one record: `this`, `argv`, `argc`
and every arm's locals not assigned in a loop have no entry; in HercPlugin 75 loop-pass entries, then `this`, `con`,
`id`, `argc`, `argv`, `clientManager`, .. up to the 52nd record of the list; in ssParseSquadOrder 62.  So in a giant
`switch`, **an extra value assigned inside a loop in an early arm pushes the last loop-pass entry (or a list record) out
of the table**, and moves every later loop-pass entry one place back in the tie order.

**The strength reduction's gate** (0x40d574, "the base must be a record whose index is below 32"): the index is the
creation index at counting time.  `lgLsrLate` (40 locals declared before `int *p`, then `for( .. ) s += p[ i ]`): p is
entry 44, `add ebx,[edx+4*eax]`; `lgLsrEarly` (p declared first: entry 4): `@temp0` stepped by 4, `add ebx,[eax]`.  This
explains the "33 locals before the loop still reduced" probe (its base was a parameter, index 0..3) and ESBasePlugin's
"a loop or locals added before arm 19 lose case 26's strength reduction": the base's entry moved past 31.

**Weights in large `switch` arms and `if` chains** (measured, `p2`, `p5`..`p10`; all integer arithmetic on the 256 unit):

| place | weight |
|---|---|
| a `switch` arm (statements after a run of labels), k arms counting `default`, one more when there is none | `w/k + 1`: 48 arms 6 (0.023 a use), 21 arms 13 (0.051), 7 arms 37 |
| a loop inside the arm | x4 (6 -> 24) |
| the statement a plain `if` controls inside the arm | `/2 + 1` (6 -> 4, 4 -> 3, 3 -> 2, 2 -> 2) |
| the then-statement of an if/else, at any depth | `/2 + 1` of the weight around the if/else; its `else` at that weight |
| an `else if` chain of `strcmp` tests (`chain8`: eight arms, each `int v = g( k ); h( v );`) | every arm `w/2 + 1` (1.008 each): **the position in the chain does not matter**; each test at w |
| **a plain `if` (no `else`) whose statement holds an if/else or a `switch`** (at any depth, not inside a loop of it) | **w: not halved**, the whole statement (`if( a ) { h( z ); if( b ) h( x ); else h( y ); }`: z 1, x 129/256, y 1), unless the statement **ends in `break;` or `continue;`** (then halved as usual); `return;` at its end does not restore the halving; a `break` elsewhere in it does not either.  (2026-12-03: the fold, "Which ifs are halved" above; the jump must directly follow the if/else or switch) |
| a plain `if` holding only plain ifs, loops, `?:`, `&&`, an `if (..) return;` | halved, nested ones compounding (`if( a ) { if( b ) x; }`: x 65/256) |

So in an arm of a 48-arm switch a use weighs 0.023, 0.09 in a loop, 0.37 in a loop in a loop; whole groups of inline
temporaries tie (HercPlugin: eight at 0.234, eleven at 0.188; ssParseSquadOrder: thirty at 0.406), and which of a tie
group make the 31 is decided by the creation order above.  **Same code, other weights**: `if( x == 0 ) return;` followed
by the work, and `if( x != 0 ) { work }` followed by `return;`, compile to the same jumps, but the second halves every
weight in the work (ssParseSquadOrder's Attack and Guard arms: MATCH, below).

**How a tie group is split** (ssParseSquadOrder, 0x004ab52c, 127 entries): the ssPostSquadOrder parameter temporaries
of every in-loop post (four or three per post, 0.406 each) are loop-pass entries c0..c60 in arm order; ours had Clear's,
Attack's two and Guard's object loop inside the 31 and Speed's below; the original homes Attack's and keeps Speed's in
registers.  A table rewrite under the debugger (Speed's four up to #27..#30, Guard's and three evicted ones out;
`alloc.compile_scored` with a permutation, as `--solve` does) took the distance from 1619 to 1091; the source that gives it is two arms' work inside their target
tests (`if( target != 0 || none ) { .. }`, `if( target != 0 ) { .. }`): Attack's and Guard's in-loop posts weigh 0.21,
Speed's make the 31, and with two more forms of the arms (a declared `char c` and an assignment in a condition, which
the old table had hidden) the function matched.

**Reading a cut difference with these rules** (the method used above; `ssm alloc` does not print it yet, see the tool
proposal in the report): list the table in creation order (the loop-pass prefix, then the list, `NONE` for a record with
no entry) beside the sorted rank; take from `--frame` the records the original homes and ours does not (and the reverse);
rewrite the sorted table in the debugger to the original's picture (`compile_scored` with a permutation: the candidates
the original keeps in registers in, the ones it homes out) and score it.  When the rewritten table gives the original's
code, the remaining question is only which source changes those weights or that order: a halving more or less around
the work (an early `return`/`break` against a wrapping `if`), an if/else inside a plain if, a value assigned in a loop
earlier or later, a declaration earlier or later, a local more or fewer.

**One entry more, and nothing else (`--rewrite pad@P`, 2026-12-02).**  After the sort the compiler gives each entry
its index (0x411b4e: `rec+5 = k`, and EDI collects `1 << k` of each kind-0 record, the shift taken mod 32), sets the
all-entries mask 0x4a0174, and cuts (0x411b8e..0x411bd4).  Nothing after 0x411bd4 reads an entry by anything but
its index: the return value's extra use (0x411c08), the flag loop over entries 0-1 and 0-2 (0x411c88, 0x411cc6), the
liveness walk (bits by `rec+5`), the colouring (entries 0-2 by priority, then demand, ties by index), the homes (by
record, through `rec+5`).  So `alloc.pad_script`, at 0x411bd4, writes the table that one entry more at P would have
given: an entry of weight -1 (never picked; at P < 3 it takes one of the three by-priority places, as a real
address-taken entry would) on a synthetic record (kind 1, size 0, named `<pad>`, in table entries 110..126, unused
after the cut) that is on no record list, so no statement mentions it and no home pass sees it; the real entries at
their new indices, those pushed past 31 at the cut's index 31, the count, 0x4a0174 and EDI as the compiler's own code
leaves them for that table.  Proved on GuiPilotSummaryCtrl::load: 172f013's text with `newExtent.set( .. )` and
`pad@20,pad@21` compiles to the object a9ffbe3's source (two control pointers named early) gives, instruction for
instruction (scripts/test_alloc.py `section_pad`).  What a pad does not stand for: a record more in a full table
(127 entries) would also leave the last-made record without an entry (`--rewrite` says so), and a record made
earlier also moves the creation indices the strength reduction's gate reads (0x40d574, index below 32).  The pads
before this borrowed an address-taken entry from below the cut and gave the same score where one was there
(Vehicle::updateArtilleryState 505/642 at 2396 bytes both ways: two entries pushed past the cut are homed, the frame
grows by what they need, not by a side effect).

## Phantom entries: definitions counted, then dropped (2026-12-02)

Found by reading the liveness walk (0x4112e8, the assignment case 0x411576..0x411604) and proved with probe files
under the debugger (the table, the listing's `?live` comments) and on matched functions of the tree.  This is what a
pad stands for in source.

| address | what |
|---|---|
| 0x40dd48 (from 0x40f18c, before the sort) | the counting walk counts **every definition and every read in the IR as the optimizer left it**: a store whose value is never read is still a definition, and the reads in its right side are still reads |
| 0x4115a3..0x4115e5 | the liveness walk (after the sort and the cut), at an assignment node (`[node+0xc]` the target record): when the target is a local or parameter (kind <= 1), **not in the node's live-out set**, of entry index below 31 (`cmp [rec+5],0x1f; jae`: inside the cut), of the function's level (`rec+3`), not volatile (`+1 & 2`), not address-taken or global (`+1 & 0xa0`), and 0x4a0180 is 0: the node becomes **opcode 0x87** (an expression statement: `[node+0xc] = [node+0x10]`, the right side kept for its effects, the store gone), and its interference call (0x4115fa) no longer names the record |
| 0x410fe4 -> 0x44ed6c | on the way, for a named record with a front-end symbol: bcc32's warning **"'x' is assigned a value that is never used"** (`-waus`; the project's `-w-` hides it) |

So a record whose every definition is dead keeps its **entry and its weight** (each definition at its block's weight,
made by the loop pass when it is assigned in a loop), but has **no live range**: it conflicts with nothing, takes the
lowest register its constraint allows (EAX), no instruction names it, and it gets no home (it has a register).  It
takes one of the 31 places, ranks by its weight among the others (and by its creation index on a tie: a definition in
a loop is made first), and the reads in its dead right side raise their records' weights.  Below the cut (index 31)
the test fails: the dead store is kept and writes the home (code: 34 locals of 3 uses, then `int dead = g( 99 );`
at #34, gives `call g; mov [esp+16],eax`).

What leaves a phantom entry (probes `reference/alloc/probes-2026-12-02/phantom1.cpp`, `phantom2.cpp`, run with its
`probe.py`; `scripts/test_alloc.py` `section_phantom` keeps two):

| construct | entry | code |
|---|---|---|
| `int x = k + 1;` never read; `int x; x = 5;`; `int x = g( k );` never read | x, 1 use | none for x (the call stays) |
| `int d = p->b;` never read, in a loop | d, 4 (loop pass, made first); p 4 more | none |
| `const int n = 5;` used three times (`o->a & n`) | n, 1 use: the front end replaces each use by 5, the initialisation is a dead store | `and eax,5`: the same as the literal |
| `const int m = 7;` in a loop body; in a loop in a loop | m, 4; 16 | none |
| an inline's local folded to a constant: `int sq( int v ) { int r = v * v; return r; }` called `sq( 3 )` | r, 2 | `mov eax,9` |
| a parameter copied to a local used in its place (`Obj *v = p;`) | p 1 more entry (the copy's read) | the same `mov ebx,eax` as using p (p must leave EAX anyway) |
| an inline call whose value is discarded (`p->get();`) | p, 1 (no new entry) | none |

What does not: a non-const local initialised with a constant (`unsigned mask = 1 \| 4;`: kept in ESI, no
propagation); a float (`float f = 2.0f;` is a float record: no register, a home: frame); an inline parameter given
a constant or a plain variable (it is substituted: no record); a compiled-out `AssertFatal`/`AssertWarn` (base.h
makes them `{}` without DEBUG: the argument is never parsed, so it counts nothing; but a local initialised **for** an
assert is a dead store, the studio's own form: darkstar's `SimDefaultContainerDatabase::render` has `const int size =
objectList.size();` read only in an `AssertFatal`, MATCH at 0x0058a978); `if( 0 ) h( x );` (the arm is still compiled
and x is read).

Seen in the tree (`bcc32 -waus` over every source module, 2026-12-02: 113 dead stores, in matched and open functions,
engine and game; `reference/alloc/probes-2026-12-02/dead-stores.tsv`; the warning comes only inside the cut): **`ssNavHeapSiftDown`** (0x00485bb0, MATCH): `Int32 best = i;` is dead (best is assigned again before
it is read); without it best weighs 5.52 and i 5.01, with it 6.52 and 6.01, and the registers change (29/46 without it):
the dead initialiser's weight is in the original.  **`JoinDelegate::setClientConnectToFromSelection`** (0x00538fa0,
MATCH): `int scanned = sscanf( .. );` never read; without the assignment 158/159 (the statement is an expression
statement from the start, the `add esp,0x10` scheduled elsewhere).  **`applyDefaultServerRules`**, **`ESCSDelegate::
simDisconnect`** (MATCH): `serverCSDelegate`, `canvas` assigned a cast of a lookup and never read; without them 182/202,
27/36.

The open functions this explains (`ssm try`, nothing applied; the text a worker should look for is in the report of
this session and in lessons/registers.md):

- **`HudMapView::buildMapObjectList`** (0x00510c04): with `distance` inlined into the compare, three `const Int32`
  locals declared at the top of the contacts loop body (each 8.02, made by the loop pass before the list loop's
  `getType()` temporaries) give 911/914 at 3864 bytes, exactly what `--rewrite 'pad@28,pad@28,pad@28'` gives.  So the
  original has three phantom entries of weight above 8 there (a dead definition in the contacts loop's body, or two in
  the squad loop's).  Which three values the programmer named is not in the bytes.
- **`Flyer::updateGroundNavigationState`** (0x0043ec90): two `const Int32` locals at the function's top (weight 1
  each, made in the list before c39) give 784/785 at 3224 bytes, the `--rewrite c5@29,c2@30,-c39,-c40` target, and
  the original's frame is ours plus c39's home, as phantoms require (a float would add a home).

`ssm alloc --table` marks such an entry of ours `PHANTOM` (an entry inside the cut, weight above 0, given a register,
whose conflict set lacks its own bit: no statement node mentions it or has it live; an inline's local that lives
inside one statement, as getMinYExtent's `numLines`, has its bit though no `?live` comment names it) and lists them
under the table.

## The order of a call's register arguments (0x41c450, 2026-12-02)

Read from the disassembly and proved with a breakpoint on the insertion (0x41c3b4: the key, the register, the
argument's node and opcode, 0x4a01d0) and on the emission loop (0x41c6e2) over probe calls, under `-O-S`.

| address | what |
|---|---|
| 0x41e450 | code for a call node; at 0x41e541 it calls 0x41c450 for the argument list (`[node+0x10]`), then emits `call` (0x41e557) |
| 0x41c450 | the arguments: walks the list (`+0x10` links, in the order the parameters are declared); a register argument takes the lowest register left of {EAX, EDX, ECX} (`ebp & -ebp`, 0x41c510), a stack argument is pushed at once (0x41c57c); the register arguments go into an array at `[esp+0x38]` through 0x41c3b4 |
| 0x41c3b4 | **insertion, sorted by key descending**: the key is the argument node's word `+6` (its register demand: 0 for a value one instruction loads, 0x40 for one that needs a scratch register on the way, more for more); a later argument goes **before** an earlier one of a smaller key, and of an **equal** key only when its own register is **free** in 0x4a01d0 at that moment (`test [0x4a01d0],esi`) |
| 0x41c6d8..0x41c86f | the array is emitted in order; an argument whose register is held is computed into another and moved after (0x41c875) |

So with equal keys (two variables, a variable and a constant, a member load and a variable) the arguments are
loaded **last first**: ECX, EDX, EAX (every `f( a, b )` of the tree: `mov edx,..; mov eax,..`); an argument of a
higher key is evaluated before all of a lower key, whatever its position.  `this` of a plain member call is no special
case: it is the first argument (EAX) and follows the same rule (a member call loads its arguments first because they
are later); a virtual call is no exception (a probe: `mov ecx,esi; mov edx,ebx; mov eax,edi; mov ebp,[eax]; call
[ebp]` under `-O-S`).  In scheduled code the scheduler may still move a plain `mov` among the loads of one window (no
call or branch between them): compare with `-O-S` before reading an order as the code generator's.

Matched confirmation: `DebriefDelegate::createTextFormatControl` (0x00545b30, MATCH) calls the same
`formatControlString( text && *text ? text : " ", extent->x )` as GuiPilotSummaryCtrl::load: there the `?:` (EDX, key
0x40) is evaluated first, then `mov ecx,[esi]` (the width, key 0), then `mov eax,ebx` (the `?:`'s branches end the
scheduler's windows, so that order is the emitted one).

| argument (probes `argkey1.cpp`, `argkey2.cpp` there, run with its `argkey.py`) | key |
|---|---|
| a variable in a register or a home, a parameter, a constant, `x->m`, `x->a[ i ]`, `( (B *) x )->m`, `(*x).m`, `x->getRef().m` (an inline returning a reference), a member at offset 0 by address | 0 |
| `x->p->m` (two loads), `&x->m` (lea), `y + 1`, `y - x->n`, `y * 12`, a `char`/`short` member (movsx/movzx), `!y`, `y == 3`, `c ? a : b` | 0x40 |
| `r.m` through a **reference local** (`B &r = *x;` or `const P &e = x->ext;`): one load, key 0x40 | 0x40 |
| a member of an inline's by-value struct result (`x->getExtV().x`) | 0x11c0 |
| a CSE temporary of the optimizer (`&v->sub` written at each use: `lea edi,[esi+564]` once, then `mov eax,edi`) | 0x40 |

What changes the order without changing the code: an argument written through a reference local, or as an
expression the optimizer turns into a common subexpression, or any register held by a value of the statement when the
call is set up (then an equal-keyed later argument stays after).  `ssAreaRunPartDestructionWalk`'s
`ssPdFindEntryByCode( damage, code )` (the original `mov eax,ebp; mov edx,edi`, ours EDX first) therefore has a
first argument of key 0x40 in the original, or EDX held there; and `damage->isKeyMapped( code )` just before it has
`this` of key 0 (EDX first in both).  `GuiPilotSummaryCtrl::load`'s `formatControlString( p ? p : empty,
ctl->extent.x )`: the `?:` is key 0x40, the width (a member load) 0, so ours evaluates the `?:` first; the original
loads the width first, so its width argument is of key 0x40 (a reference local's member gives that, but a reference is
one entry more and moves this function's cut: 572-573/605 tried).  Not found for either.

## Colouring (0x418d30)

1. Parameters with an arrival register (the list at `[function+0x20]`) keep it if the register is
   allowed by their constraint and their index is below 31 (0x418dd9).
2. Repeatedly (0x418e84): take the next entry (0x418bc0): the first of entries 0, 1, 2 with a positive
   weight and no register; when those are done, of the rest with positive weight and no register the
   one with the largest demand class (`+0x10 & 0x3c0`), the lowest index on a tie.
3. Its allowed registers are the available ones not held by entries it conflicts with, restricted by
   its constraint word; a byte value is limited to EAX/EDX/ECX/EBX. If none is free, 0x418aa8 looks for
   a lower-ranked conflicting entry to evict; failing that the entry gets -1 (memory).
4. It takes the lowest allowed register (EAX first).

The whole of it, with the live ranges that fill the conflict sets, is the next section.

## The colouring (live ranges, order, eviction)

Found 2026-12-02 by reading 0x4111d0..0x411d89 (the liveness walk, inside the sort routine 0x411a60, after the cut),
0x410f6c, 0x41463c, 0x414484, 0x418aa8, 0x418bc0 and 0x418d30, then proved under the debugger with breakpoints on
every routine below printing its operands (the probe driver is now `ssm alloc FILE NAME --ranges`, ssm/alloc.py `_RANGES_GDB`; it logs each IR
statement node the walk visits with its line, live-out set and the sets given to the interference, the table at the
colouring's start, every pick, try, eviction and register).  An offline model of 0x418d30 fed the table as it stands
at 0x418d30 (weights, conflict sets, constraint words, flags, type kind, size), the arrival list (`[function+0x20]`)
and 0x4a01d8 reproduces **every register of every entry of all 373 allocator runs of `ssHudMtrRadar.cpp`**, of the
31 probe functions below, and of the twelve open functions of the table at the end.  So what is left to explain in
any function is the input: which entries conflict and what constraint word each carries.

| address | what |
|---|---|
| 0x4112e8 | **the liveness walk** over one statement list (IR statement nodes linked by `+0x14`, last statement first: a backward walk); `+0x20` the entries the node reads (gen), `+0x24` those it writes (kill), `+0x28` those it mentions otherwise (its own temporaries), `+0x2c`/`+0x30` live-in/live-out, `+6` the node's constraint word, `+0x1c & 0xfffff` its source line (`0x10xxxx`) |
| 0x411cf8..0x411d40 | the walk is repeated while a label's live set changed (0x41183e sets 0x4a017c): the fixed point for loops and `goto` |
| 0x410f6c | **the interference**: `(set, word)`: every entry of `set` gets `set` ORed into its conflict set (`+8`) and `word` ORed into its constraint word (`+0x10`); skipped when both are contained in the previous call's |
| 0x411204 / 0x411260 | a condition (`&&`, `\|\|`, a comparison): its own interference call |
| 0x41463c | **allowed(word, free)**: below |
| 0x414484 | the registers left when the entries of a set hold theirs: `0x4a01d8 - (their registers)` |
| 0x418bc0 | **the next entry to colour** |
| 0x418aa8 | **eviction** |
| 0x411c08 | after the cut, the return-value record gets one use (0x100) more |
| 0x4a0300 / 0x4a0200 | tables built at 0x411dbc: bit count of a byte / its lowest set bit |

**What is live where.**  An entry is live from each definition to each use reached from it, over the IR statement
list, backwards, with loops iterated to a fixed point.  So:

- the range is the IR's, not the scope's: a pointer declared in an inner block or at the function's top, or
  declared first and assigned later, gives the same conflicts and the same register (probes `pr1`, `pr3`, `pr4`);
  the closing brace of its block ends nothing;
- a value defined before a loop and used in it is live through the whole loop (the back edge): it conflicts with
  everything else live anywhere in the loop (`pr8`: `p` conflicts with `i` and `s`); a value declared and dead inside
  one pass is live only from its definition to its last use in the body, but still conflicts with everything live
  across the loop (`pr9`: `q` EAX, conflicting with `i`, `s`, `k`);
- assigned in both arms of an `if` then used after it: live from each assignment to the use (`pr7`);
- a parameter is live from the entry to its last use; a never-read parameter is live nowhere: no conflicts, weight
  0, it keeps its arrival register and that register is free for anything else (`pr10`; `registerOrReplaceEntry`'s
  `manager` shares ECX with `e`);
- the granularity is the statement node: at each node the set given to 0x410f6c is (live-in | mentioned), so
  **everything a statement mentions conflicts with everything live into it**, except the variable the statement
  defines, which is left out of its own defining node: `t = p->get()` lets `t` and `p` share EAX (`pr1`), and an
  induction pointer shares the register of the base it starts from.

**The call constraint (0x1c00).**  A statement node whose code calls has the call's clobber in its constraint word,
bits 10-12 = {EAX, EDX, ECX}.  Who gets it:

| statement | values that die in it | values live after it |
|---|---|---|
| a call alone (`p->get();`, `ext( k );`), `x = f( .. )` / `T x = f( .. )` with the call the whole right side and of `x`'s type, `return f( .. );`, `if( f( .. ) )`, `if( f( .. ) != 0 )`, `if( f( .. ) > 5 )` (0x411626, 0x4114fc, 0x41196b, 0x411260) | the call's operands' constraint only: **EAX..ECX allowed** | 0x1c00 |
| the call inside a larger expression: an argument of another call (`m->open( p->get() )`), an operand (`t = p->get() + 1`, `bool b = p->get() != 0`), an assignment in a condition (`if( ( t = p->get() ) != 0 )`), a store to memory (`m->f = p->get()`), **a conversion of its result**, even one with no code: `unsigned t = p->get();` (int to unsigned), `int t = p->getu();`, `int t = p->getch();`, `Int32 x = (UInt32) f();` (not `long t = int`, not `char c = char`) | **0x1c00: EBX, ESI, EDI, EBP only** | 0x1c00 |

(probes `qa`..`qi`, `r1`..`r10`; `scripts/test_alloc.py` `section_colouring` keeps four.)  So a variable "kept alive past
a call nothing reads it after" is, as often as not, not live past it at all: it dies in a statement whose call is
wrapped in a conversion or an expression.  `showScanMovie`'s `scan` (EBX) and HudMtrWeapDisplay::onAdd's `slot`
(EBP) were exactly that: `DWORD movieTag = scan->getActionRowResourceTag();` and `DWORD descTag =
ssDescribeSingleMountedType( slot ); if( !descTag )` (each function returns `Int32`) give MATCH; the `(void) x;`
after the call that matched before did it by making the value live after the call.

**The constraint word** (`+0x10`, ORed from every node the entry is live in or mentioned by):

| bits | meaning | read by |
|---|---|---|
| 10-15 | registers refused (bit 10 + r = register r): 0x1c00 a call, 0x0400 EAX alone (seen on a float compare's `fnstsw ax`), 0xfc00 every register (an SEH label) | allowed() |
| 6-9 | **demand**: a set whose bit count is the scratch registers a statement in the range needs at once: 0x40 (1, nearly every statement), 0xc0 (2: an indexed store, a call with several arguments), 0x1c0 (3: `button->active = !Console->getBoolVariable( .., false );`, a `dynamic_cast` with its five pushes), 0x3c0 (4) | allowed(), the order |
| 2-5 | byte demand: a set whose bit count is the byte registers a statement needs (0x04, one, nearly everywhere) | allowed() |
| 0-1 | seen set (0x47, 0xc7), not read by the colouring | - |

**allowed(word, free)** (0x41463c), `free` = the registers not held by already coloured entries this one conflicts
with: no register at all when `popcount(free) <= popcount(demand)`; none when every free register is refused; when
the byte demand is at least the free byte registers (`popcount(free & {EAX,EDX,ECX,EBX})`) only ESI, EDI, EBP (the last
byte register is kept for the statement); otherwise every register not refused.  **So a candidate live through a
statement that needs N scratch registers gets a register only while more than N are free** (counting EAX..ECX even
when it may not take them).

**The colouring** (0x418d30), with 0x4a01d8 = EAX..EDI, and EBP when the frame rule allows it (0x418d6a):

1. The arrival list in order: a parameter arriving on the stack (code above 7) with a weight of at most 0x100 gets -1;
   one not addr/homed/assigned (`+1 & 0x38`), of index below 31, whose arrival register allowed() admits keeps it.
2. Repeatedly take the next entry (0x418bc0): the first of entries 0, 1, 2 with a positive weight and no register;
   then, of the rest, the one with **the largest demand bits** (`+0x10 & 0x3c0`, compared as a number), the lowest
   index on a tie.  So entries 0-2 go in priority order, and then **every entry live across a 3-register statement
   is coloured before any entry that is not, whatever their priorities**.
3. The entry's mask: an address-taken record or one of kind above 1 (a global): **-1 under `-5`** (0x418f2e); a
   `float`/`double`/`__int64`, a scalar over 4 bytes, a 3-byte or over-4-byte struct: -1; a 1-byte scalar: EAX..EBX.
   A parameter that did not keep its arrival register is limited to registers numbered at or above its arrival
   register (0x418f66: one that arrived in EDX can never take EAX, in ECX never EAX or EDX).
4. Its register: the lowest of mask & allowed(word, free).  If there is none, **eviction** (0x418aa8): from the last
   entry of the table up, the first coloured entry it conflicts with whose register, freed, would give it one: if the
   entry is a byte value wanting a byte register and that entry is a wider value holding one which can move to
   another register, that entry is uncoloured and will be coloured again (it keeps its weight); otherwise, if that
   entry is ranked below (a higher index), it is evicted for good (weight -1: memory, homed).  An entry ranked above
   is never evicted.  If nothing is evicted the entry gets -1.
5. After the loop, every entry with a register writes it to its record (`rec+4`, `rec+1 |= 8`); then the homes
   (0x4190da, 0x419135) for every record left without one.

**Sharing**: two entries share a register exactly when they do not conflict (no node has both live or mentioned).
`Reactor::capacity`'s `b` shared `this`'s EAX in ours because `this` was dead after `battery.row` is read; the original
has `b` in EDX because there `this` is still live: the source reads `type` again after b's definition and the optimizer
replaced that read by the test's load (below, "What keeps a value live without code").

**Why a higher-priority entry has no register while a lower one has**, in the order seen:
- *demand*: it is live through a statement that needs N scratch registers and when its turn comes no more than N
  registers are free; a lower one not live there needs only one free.  `HostDelegate::loadTeamDisableSettings`:
  `teams` (6) is live across the four `button->active = !Console->getBoolVariable( .. )` statements (demand 3, class
  0x1c0); when it is coloured, button EDI, i ESI, teamGame EBX and the loop's `<temp>` EAX (entry 2, coloured among
  the first three) leave EDX, ECX, EBP: three, not more than three: no register, and nothing below it frees one.
  `nameCtrl` (3), live only where demand is 2, takes EBP.  The same for `ssProjectilePointVisibleToLocalView`'s
  `ownerId` (EBP free, demand 3, three free) and `Damage::repair`'s `this` (demand 4, four free: no register).
- *eviction*: an entry ranked above evicts a lower one that holds the only register it may take
  (`ssPostLoadoutActionEvents`: the byte `inRun` takes EBX from `i`, which moves to EDI).
- *order*: after the first three, a lower entry with a larger demand class is coloured first and takes the register.

**Checked**: the model over `ssHudMtrRadar.cpp` (373 runs: every function, template instance and compiler-generated
function of the file), every entry's register equal; over the open functions below, likewise.  Not explained: the
meaning of bits 0-1.

### Where a statement's demand comes from (0x40f2dc, 2026-12-08)

The writers 0x40d85c..0x40e92e named before are the counting walk's value numbering (the same `+6` field, used as a
common-subexpression number while counting).  The demand is written by a second bottom-up walk, **0x40f2dc**
(dispatched by opcode through the table at 0x48e170), called once per function at 0x411cc1, after the sort and the
cut and before the liveness walk, which ORs each statement node's `+6` into every entry live through it (0x411604 and
its neighbours: `mov dx,[stmt+6]; call 0x410f6c`).  Bits 6-9 count registers as a thermometer (0x40 one, 0xc0 two,
0x1c0 three, 0x3c0 four); `inc(x) = x | ((x + 0x40) & 0x3c0)` (0x40f2b8).  Read from the routines:

| node | demand | routine |
|---|---|---|
| a variable of the function's level (`rec+3` = 0x4a09b0: locals, parameters), whether or not it will get a register | 0 | 0x40f310 |
| a variable of another level with `rec+3` > 0, a global (kinds 2, 3) | 0x40 | 0x40f310, 0x40f374 |
| a constant | 0 | 0x40f2ec |
| a load `*e` (0x16) | e's, and 0x40 when it reads through an address computation | 0x40f428 |
| an address `base + index*k + c` (0x19) | base \| index \| inc(base & index), and 0x80 more when the base needs a register (or is itself an address) and the index is not a constant | 0x40f5e8 |
| a binary operator (`+ - * & \| ^` ..., 0x20..0x27, 0x67..0x6c) | L \| R \| inc(the smaller): Sethi-Ullman | 0x40faa8 |
| a call (0x85) | 0x1c03 (EAX..ECX clobbered) \| one register per register argument, up to three (`(0x40 << n) - 0x40`) \| the arguments' and the callee's | 0x40f4b8 |
| an assignment (0x1c, 0x1d) | the right side's; to memory also the target's, then 0xc0 when the target's address needs a register, else 0x40; to a variable of this level nothing more; a float store 0x1c0 when both sides need one | 0x40f66c |

So a statement's demand is a property of its expression tree, fixed before any register is given; `x = ( *v )[ i ]`,
`x = v->address()[ i ]` and `x = *( v->address() + i )` are all 0xc0 (same tree after the inlines).  Three registers
come from a call with three register arguments, a binary operator whose two sides each need two, an address whose base
and index each need two, a float store of two loaded operands.

**`Vehicle::buildDamageRegionNodeTables`** (0x00469ee4), read with it (`ssm alloc --ranges` and a locator that ORs a
word into the statement nodes of chosen lines at 0x4112f3, scored like `--rewrite`): the original's link loop has four
values of ours without a register, for two reasons.
- `ids` and the inner counter: **demand**.  With 0x1c0 on the inner `id = ( *ids )[ i ];` (and on the first
  `node = shapeInstance->getNode( id );`, which gives `id` the same class so it is coloured before the counter and keeps
  EDI) the colouring takes them in the 3-register class, finds EAX..ECX free (EBX `this`, ESI `node`, EDI `id`): three,
  not more than three: no register; the inner getNode parameter (`<temp>`, live only in its own statement, 0xc0) then
  gets EAX.
- the first getNode parameter and `@temp29` (the test's `auxiliaryNodeIndices` load reused in the row): **the cut**.
  Three entries more above them push both below #30: the parameter is homed (`mov [ebp-0x48],edi .. mov ecx,[ebp-0x48]`),
  the common subexpression has no register and is recomputed in the row (a temporary is never homed).  The source has
  them: each linking loop's `node = node->fpNextDetail = f( .. );` as `NodeInstance *next = f( .. ); node->fpNextDetail
  = next; node = next;` (three locals), which also gives the region and detail loops their tails (the chained form
  requests the stored value as `{EAX}` at 0x41b379 before `mov esi,eax`; the named one requests ESI: a full round).
  On the body without the link loop's `aux` local: **356 -> 372/407 (381 layout), 1226 bytes**, every instruction of
  the region, detail and outer link loop the original's; left the inner loop (counter EAX, parameter homed) and the
  push_back hunk.  The locator with 0x1c0 on those two lines plus `--rewrite c12@1`: 404/407 at 1236 bytes (the
  original's size); left two instructions of the inner id statement in another order (the original loads the counter
  before `ids->data`: another tree for that statement).  Not found: a spelling of the inner id statement or the first
  getNode with demand 3 (`ids->address()[ i ]`, `*( ids->address() + i )`, `getNode( id = ( *ids )[ 0 ] )`: the same
  objects or worse).

The 32-record limit does not reach this function's link loop (it has no strength reduction: `ids->data` is a load, not
a record); what the 32nd entry changes elsewhere is in "Loop strength reduction": a base record made at index 32 or
later is never reduced (0x40d64f, `cmp [rec+5],0x20; jae`), and a loop asking for a pointer when the table already
holds 32 entries takes an earlier loop's record (0x40d424).

### The open functions read with the colouring

| function | what the model says | verdict |
|---|---|---|
| `OmniwebDelegate::showScanMovie` | `scan` dies at `Int32 movieTag = scan->get..()`: a plain call init, no 0x1c00, EAX | `DWORD movieTag`: the conversion gives scan 0x1c00, EBX: MATCH |
| `HudMtrWeapDisplay::onAdd` | `slot` dies at `if( !ssDescribeSingleMountedType( slot ) )`: a compared call, no 0x1c00 | `DWORD descTag = ..; if( !descTag )`: EBP: MATCH |
| `ssPostLoadoutActionEvents` | the same `descTag` gives `slot` 0x1c00 (69 -> 76/128 exact, 108 layout, 368 bytes); then slot (8) and the byte inRun (8.01) both want EBX, the only free byte-capable callee-saved register; inRun ranks above and takes it, slot is evicted | the original needs slot above inRun as well: one use more of slot, or one fewer of inRun; not found |
| `ssAiComputeBearingToTarget` | op ECX, dies at the copy into d; the original's ECX busy there means op (or bearingSub3's `p`) conflicts with the copy's statements | the inline written out in place 53/79: not it |
| `registerOrReplaceEntry` | `manager` is live nowhere (weight 0) and keeps ECX; `e` shares it | the original has manager live in the loop (no code): not found |
| `onNewContentControl` | `newContent`, weight 0, conflicts with nothing, keeps ECX | the original's store at entry needs it live with weight > 0 and evicted |
| `ssProjectilePointVisibleToLocalView` | `point` EDI (a candidate, not memory); `ownerId` none by demand 3 (EDX, ECX, EBP free: three) | the original's ownerId sees four free: one entry fewer holding EAX..ECX across it |
| `loadTeamDisableSettings` | teams none by demand 3 (above) | the original's loop `<temp>` (EAX, entry 2) is not among the first three, or does not conflict with teams |
| `Damage::repair` | `this` none by demand 4; `filter` (a byte) displaces `entry` from EBX and is then evicted by it | - |
| `Reactor::capacity` | b and this disjoint: b coalesces with this (EAX) | the original reads `type` again in the return (a common subexpression of the test's load): `this` live, b EDX: MATCH (below) |
| `ssRecordPacketEvent` | `object` (through a local `o`) dies at `const Int32 tag = p->classifyRecordingConnection( o );`: a plain call init, EAX | `const DWORD tag = p->classifyRecordingConnection( (SimObject *) object );`: object gets 0x1c00, ESI: MATCH |
| `Navigation::buildNavigationGrid` | three `c`s: the clearing loop's `c` EBP | the cut (see "Loop strength reduction") |

## What makes a variable a memory variable (Stage 3, measured on 5.02 with the project's flags)

Five-line functions, each `T *x = find( k ); <construct>; use( x ); return x->a + x->b;`, compiled
under the debugger; the table after the sort (scratch `t/c1.cpp`, `t/c2.cpp`). `addr` = the record got
0x20 and its priority dropped to count/4 - 3.

| construct | result |
|---|---|
| plain (4 uses) | candidate, 4 |
| `(void) &x;` | addr |
| `T *&r = x;` (a local reference) | addr |
| `useRef( x )`, an out-of-line function taking `T *&` | addr |
| `useCRef( x )`, an out-of-line function taking `T * const &` | addr |
| an inline taking `T *&` that bcc32 expands (`p = p->next`) | candidate (no address) |
| an inline taking `T * const &`, expanded, or returning it | candidate |
| an inline swap of two `T *&` | candidate |
| a header inline taking `T *&` that bcc32 does not expand (it has a loop: `while( p && p->a ) p = p->next;`) | addr: it is called out of line |
| an inline taking `T *&` that passes it on to an out-of-line function | addr |
| `( k ? x : y ) = 0;` (a conditional as an lvalue) | addr, both x and y |
| `T * volatile x` | never a candidate (-1) |
| `asm mov eax, x` | addr |
| `x->set( x )` where `set( T *&r )` is an expanded inline member | candidate |
| `if( ( x = find( k ) ) != 0 )`, assignment in the condition | candidate (not addr) |
| a local declared in a `switch` arm | candidate |
| `use( y = x )`, `x = y = f()`, `x++` | candidates |
| `register T *x` | candidate (no change: the keyword is ignored) |
| a local struct whose (out-of-line or inline) member function is called, a struct with `operator->` | addr (the struct itself) |
| `static T *x` | not a local: a global record |

More constructs, measured 2026-12-01 the same way (probe files compiled under the debugger with a breakpoint on
every writer below printing the record's name and flags, and the sorted and coloured tables; the probe driver is in
that session's scratch, `scripts/test_alloc.py` keeps the type rule and the EBP rule):

| construct | result | writer |
|---|---|---|
| an expanded inline taking `T *` / `T *&` / `T * const &` with an empty body, `Base::f( o, x )` to an empty inline, a template `unused( const X & )`, an inline returning its `T *&` argument, an inline doing `if( c ) c = 0;` on its `T *&` | candidate (an unused parameter passed so keeps its arrival register, weight 0) | - |
| `x = 0;` (dead), `(void) x;`, a bare `x;` | candidate, one counted use each (the bare mention extends the life: ESI across the calls) | - |
| `&x == &y` | addr, both | 0x409a0e |
| `T *z = c ? x : y;`, `( c ? x : y )->b` (conditional rvalues) | candidates | - |
| `T *t = m;` with `M` deriving from two bases (a `this`-adjusting cast), `dynamic_cast<M *>( a )` | candidates | - |
| `vlog( "%p", x )` (an `...` argument), `Holder h = { x, k };` (aggregate initialiser), `delete x`, `while( x && x->a != k ) x = x->next;` | x a candidate (h: addr, a struct) | - |
| `setjmp( env )` with x live across it, `goto` over a use | candidate (x keeps EBX) | - |
| `sizeof( x )` | no use at all | - |
| a reference *parameter* `const P3 &p`: `const P3 &q = p;`, `ext( &p )`, `extRef( p )`, `p - g` (member `operator-`, its `this`), `diff( p, g )` (an inline taking `const P3 &`: the inline's copy takes the uses, p counts 1), `P3 o = p; o -= g;` | p a candidate in every one: a reference parameter is a pointer whose value these use; nothing in C++ takes its own address | - |
| any member access to a local or parameter of struct, class or union type (`s.v = k`, `u.f`), `*(float *) &i` (folded to a view of `i`, not an address) | addr | 0x40bc81 |
| a part of a local: a member at a non-zero offset, an array element, a member-pointer's parts | addr | 0x40bafc |
| a local struct with a constructor or a member function called (`this` is its address) | addr | 0x409a0e |
| a struct, class or member-pointer parameter (by value) | addr; on the stack (0x417f53), or of 4 bytes or less in a register (0x417f74) | 0x417f53/74 |
| any local or parameter of a struct, class, union or member-pointer type, whatever its size, used whole only | addr at the sort (the type rule) | 0x411ad6 |
| `float`, `double`, `long double` (type kind 0xa), `__int64` (9) | counted and sorted as usual, then -1 in the colouring (no integer register); not addr | - |
| `try`/`__except`/`__finally` | refused: "Exception handling not enabled" under `-x-` (with `-x` every value live at the handler's label goes to memory: 0x41191f) | 0x407bab, 0x410fd9 |

Every writer of `rec+1 |= 0x20` in bcc32.exe (the `or` with 0x20 or 0x30 at offset 1, and the one `mov` of 0x20):

| writer | what reaches it | proved by |
|---|---|---|
| 0x405be2 | the static-data writer, emitting an initialiser that holds a symbol's address (a global or static, the EH tables of `-x`); never a local | hit for the `_$ECTB$` table record with `-x` |
| 0x4060c9 | the function's own (global) symbol record when its code is written (kind 8) | hit once per function |
| 0x407bab | a label record made by 0x407b74 with an argument of 1: only from the code-generator callback 0x408f74 (vtable 0x49282c, slot 7), which also sets the function's flags `+0x44 \|= 9`: the `__except` handler of SEH. Not reachable from this project's code (`-x-` refuses `try`) | hit with `-x` on `try { } __except( 1 ) { }`; ordinary and `goto` labels go through slot 13 (0x408674) with 0, no flag |
| 0x408d81 | an `asm` statement naming the variable (operand scan of the asm text, marker 0x1a) | the earlier `asm mov eax, x` row; an `asm jmp` to a C label makes bcc32 restart the compile through TASM (the debugged process exits) |
| 0x4096fe | a new record of kind 0xd, made in memory (a pool keyed by type, list 0x49f640): not a variable | read |
| 0x409a0e | the IR's address-of node (0x40be69): `&x`, a reference bound to x, x passed to `T *&`/`T * const &` out of line, a conditional lvalue, `&x == &y`, `this` of a local object's constructor or member call; follows kind-0x16 sub-records (members) to their base | hits above |
| 0x40b8cb | an external symbol's record (kind 8, flags 0x30): globals and functions called | hit for each callee |
| 0x40bafc | a variable read or written at an offset, or as a type of another class or a wider rank than its own (0x40b728 converting a front-end variable node into an IR operand, `[esi+0x14]` the offset): struct members at offset != 0, array elements, member pointers | `pLoc.y`, `arr[ i ]`, `h = { x, k }`, `vKmf` |
| 0x40bc81 | a member sub-record (kind 0x16) whose base is a local or parameter (kind <= 1), unless it is the whole of the base at the base's own type: member access on a local aggregate, a union's other member, a folded type pun | `sLoc.v`, `pLoc.x`, `uLoc.f`, `*(float *) &iPun`, `sPar.v` |
| 0x410fd9 | via 0x41191f, the liveness walk at an IR label node (opcode 0x91) whose label record has 0x20: every entry live there gets the constraint 0xfc00 and 0x20. Only the SEH handler label of 0x407bab, so not reachable under `-x-` | read (jump table 0x4113c2, opcode 0x8e + 3) |
| 0x411ad6 | the sort: an address-taken record, or a local/parameter whose type kind is above 0xa (struct, class, union, member pointer: kind 0xe, every size; the exception in the code for kind 0xb of 1, 2 or 4 bytes never met a C++ type) | `vS1`..`vS8`, `vKmf`, `sw`: all addr at the sort |
| 0x414ca2 | code generation: a record given a stack home whose level byte (`+3`) is not the function's (a spill temporary), with register code 0x60 | hit for `_env` (a global); internal |
| 0x417f53 | the parameter layout (0x417dd8, once per function): a struct/class/member-pointer parameter (type kinds 0xb, 0xd-0xf) larger than 4 bytes or of 3, or one the front end does not allow in a register (a class with a copy constructor), laid out on the stack | `s8Par`, `mfPar`, `mpPar`, `pC4` |
| 0x417f74 | the same, a struct parameter of 1, 2 or 4 bytes given an arrival register: still memory | `sPar` (`struct { int v; }` by value) |
| 0x417f8f | the same, a parameter of type kind 0xc: memory, arriving in a register, `+0x12 = 1` | read; no C++ type tried gave kind 0xc |
| 0x418f28 | the colouring: a record of type kind above 0xb (already addr by the sort; this repeats it) | read |
| 0x422fc8 | after the colouring: every record left without a register (a consequence, not a cause) | hit for every `-1` |

So a pointer or integer variable becomes a memory variable from the source only through 0x409a0e (an address), 0x408d81
(`asm`), or by being, or being a member of, an aggregate (0x40bafc, 0x40bc81, 0x411ad6).

**An aggregate's member is homed but not reloaded** (measured 2026-12-02; probe functions appended to
ssMountableTypes.cpp through `ssm live FILE NAME --code --sub` and `ssm alloc FILE NAME --frame --sub`, nothing kept):

| probe (`n = ( x + 0.05f ) * 10.0f; have = n * 0.1L;`, twice) | code of the first statement pair |
|---|---|
| `struct ProbeOneInt { Int32 v; }; ProbeOneInt n;` (`n.v` for n) | `call __ftol; mov ebx,eax; mov [ebp-4],ebx; mov [ebp-12],ebx; fild [ebp-12]`: n homed at [ebp-4], the stored value copy-propagated in EBX, the `fild` from an expression temporary |
| `Int32 n; (void) &n;` (address-taken) | `call __ftol; mov [ebp-4],eax; fild [ebp-4]`: reloaded from its own home |
| `Int32 n;` (a candidate) | `call __ftol; mov [ebp-8],eax; fild [ebp-8]`: n in EAX, the `fild` from the expression temporary below `have` |

So a function whose original reloads a scalar from its own home at each use has taken that variable's ADDRESS; a
one-member struct never reproduces it.  Tried and ruled out for the stat-cap family's memory `Int32` (below, "The open
functions read with the log"): a rounding inline with an out-parameter, `ssStatTenths( x, &n )` by pointer and by
reference (53/86 at 272 bytes in ssVehicleStatsFitCaps, the same object either way): the expanded inline's parameter is
copied and n is not reloaded.

**Kept out without the flag.** What else leaves a candidate without a register (measured):

- **The cut**: entries from 32 on (after the sort) are no candidates. `ssm alloc` prints them `cut`. A `(void) &x;` on
  any candidate above the cut lets the 32nd in: HudMtrCommand::onRender (65 entries), where `(void) &surface;`,
  `(void) &pilot;` and `(void) &number;` gave one identical object, was one named candidate too many above the cut
  (two loops' counters; one shared `Int32 i;` made the rest match).  `ssm alloc --solve` checks this itself: when its
  best single change takes an entry above the cut out of a table of more than 31, it compares the object (its
  SHA-256) with those of the other entries above the cut taken out among the single changes, and takes up to three
  more out (a positive priority, nearest the cut, named first; three compiles of the budget are kept for it) when
  fewer than two match.  Two others the same (others may differ: an entry with a register of its own changes more
  than the count; on onRender six gave surface's object, six another): the lead says "the
  table has N entries and only 31 take part: one candidate fewer gives the original (removing X, Y or Z each does;
  W, #31, then enters at position 31): merge two variables .. or drop a local read once" in place of "X must not
  be a register candidate"; a line `the cut: ..` lists each one tried.  Up to 31 entries the words are as before.
  **The other way**: when the best change is "X must not be a register candidate" for an X at position k inside
  the cut of ours (#k counts from 0) and X is an inline's `<temp>` or a named local of low priority (under two uses,
  or k >= 15), and the one-fewer reading above is not confirmed, `--solve` adds a line `the cut, the other way: X is
  #k of N in ours and may fall below the cut in the original: the original has at least 31 - k more candidates
  ranked above it (a value ours inlines or re-reads is a named local or an inline's parameter there), or X weighs
  less there; ranked just below it in ours ..: ..` (`alloc.say_below_cut`).  Seven open functions were reported
  "downstream of the 31-entry cut, where the original homes one more inline parameter or temporary"
  (`WaitRoomDelegate::load` is one: `--frame` shows the original's extra home at [esp+0x14], an index copy ours keeps
  in EAX).
- **The type**: kind 0xa (`float`, `double`, `long double`) and kind 9 (`__int64`) are counted and sorted, then -1
  in the colouring (0x418ee5, 0x418ef2); a value of kind <= 8 larger than 4 bytes likewise (0x418ed7). Integer kinds:
  2 (`char`, `unsigned char`, `bool`; byte registers EAX/EDX/ECX/EBX only), 4 (`short`, `unsigned short`, `wchar_t`,
  `int`, `long`, `unsigned`, an `enum`), 5 (a pointer, a reference). Struct, class, union, member pointer: 0xe.
- **A stack parameter used once** (0x418e05): a parameter whose arrival code is above 7 (it arrives on the stack:
  `__cdecl`, the fourth argument, after a by-value struct, a `float`) with a weight of at most 0x100 gets -1 and is
  read from its incoming slot. Measured: `__cdecl` `pOnce` (1 use) -1, `pTwice` (2) ESI, the fourth `int` of a
  register-convention function (1 use) -1. A stack parameter with more uses is an ordinary candidate (loaded once).
- **No register free**: EBP is offered only when the function's flags `+0x44` and `+0x24` are 0, its incoming stack
  area `+0x28` is 8 (no parameter on the stack) and the optimisation options allow (0x418d6a). Measured: five pointers
  live across calls with two `int` parameters get EBX ESI EDI EBP; with four parameters, or `__cdecl`, the fifth gets
  none. Locals in the frame, address-taken or arrays, do not close it. ssProjectilePointVisibleToLocalView has
  `+0x28` = 8 and EBP free; HudMtrCommand::onRender and ssPostLoadoutActionEvents have stack parameters (`Point2I
  offset`, `float sample`): three callee-saved registers.
- **A register parameter** keeps its arrival register only if it is not addr/homed/assigned (`+1 & 0x38`), its index
  is below 31 and its constraint allows it (not across a call); otherwise it competes like a local, and with a weight
  of 0 (never read) it keeps its register and is never stored.
- Not causes: an address-taken local elsewhere in the function (a register parameter keeps its register beside `int n;
  useI( &n );` and a stack `Point2I` copy), `setjmp`, labels and `goto`.

### A register parameter with a home and a store at entry (2026-12-09)

The shape `push ecx; mov [esp],ecx` (or `mov [ebp-4],ecx`) at entry: a register parameter given a stack home. Read
from the disassembly: the parameter layout (0x417dd8) is a jump table on the type kind; kinds 1-7 get an arrival
register, kinds 0xb and 0xd-0xf (aggregates) addr (0x417f53/0x417f74), kind 0xc addr with `+0x12 = 1` (0x417f8f).
Then the colouring's first pass (0x419088) gives a register parameter a home, with the store at entry, when

| path | condition at 0x419088 | natural C++ that reaches it | on the two delegates |
|---|---|---|---|
| 1. address | flags `+1` hold 0x08 with 0x20 | `&p` anywhere (`Control **q = &p;`), a local reference `T *&r = p;`, `p` passed to an out-of-line function taking `T *&` or `T * const &`, or to a header inline bcc32 does not expand, a conditional lvalue `( c ? p : q ) = ..`, `asm` naming it; with NO code of its own: a dropped address or reference (`&p;`, `(void) &p;`, `(T *&) p;`, an expanded inline that names and drops its reference parameter or returns it to a caller that drops it), or one stored to a local nothing reads | MATCH on both (and on ssProjectilePointVisibleToLocalView with a pointer parameter), only through such a dropped or dead address: the front end has no other path (below, "Every address node") |
| 2. no table entry | the record's index is 0x80 or more (the 127-entry table is full) | a function with more than 127 counted variables and temporaries | no: 3 and 9 entries |
| 3. a weight and no register | the entry's weight is non-zero and the colouring grants no register (the cut at 31, the statement demand of 0x40f2dc, an eviction) | any read of `p` that counts (`p;` bare, `p->inlineGetter();` with the result dropped, `p = 0;`, a use in a condition) in a function whose callee-saved registers are taken where `p` is live | MapView: `oldContent;` first with `newContent;` last MATCH (palette holds ESI, the demand refuses EDI and EBP); InputConfig: the same count gives newGui ESI (16/19), ESI is free there |
| 4. register variables off | 0x49442f == 0 (`-r-`, `#pragma option -r-`) | the option | no: `-r-` homes `this` too, the originals keep `this` in EBX |
| 5. the type | an aggregate (0x417f53/74) or kind 0xc | a struct or class by value | no: the mangled names are `$qqrp14SimGui@Controlt1`, a plain `Control *` |

A weight-0 parameter (never read) is homed only by paths 1 and 4: it keeps its arrival register otherwise and is never
stored. The type is fixed by the mangling: bcc32 mangles a top-level `const` as `x` and `volatile` as `w` (probe:
`$qqrp7Controlxt1` for `Control *const`), so neither qualifier is in the originals (both also leave weight 0, ECX).

Probes (`reference/alloc/probes-2026-12-02/homedparam.cpp`, `homedparam2.cpp`, `probe.py FILE --asm`), the shape of
InputConfigDelegate::onNewContentControl (a call, three member calls, newGui never read):

| form | result |
|---|---|
| as written | newGui weight 0, ECX, no store |
| `Control **keep = &newGui;` / `Control *&keep = newGui;` (never read) | addr, homed, `push ecx; mov [esp],ecx`: the original |
| `oldGui;` first, `newGui;` last | weight 1, ESI: a register, not a home |
| `Control *const newGui`, `volatile` | weight 0, ECX (and another mangled name) |
| both parameters unnamed, `#pragma argsused` | no records / no change |
| an empty template taking `const T &`, empty inlines taking `T *&` or `T * const &` | weight 0, ECX |
| `newGui = 0;` last | weight 1, ECX, no code |
| `if( newGui == 0 ) return;` last | ESI, with code |
| `sizeof( newGui )` | no use |
| `#pragma option -rd` | the same as plain |
| `#pragma option -r-` | everything homed, `this` included |

`ssm try` on the two functions (exact/of the original's instructions, bytes):

| form | InputConfigDelegate (0x0054c7fc, 19, 52 B) | MapViewDelegate (0x00549bf0, 43, 115 B) |
|---|---|---|
| as written | 16, 47 B | 38, 110 B |
| `#pragma argsused` | the same object | the same object |
| first parameter unnamed (Tribes' spelling), or both | the same object | the same object |
| `oldX; newX;` at the top (the studio's unused-parameter idiom) | the same object | the same object |
| `oldX;` first, `newX;` last | 16, 51 B | MATCH |
| `Control *curGui = newGui;` first (Tribes' delegates open with `curGui = newGui;`), never read | the same object | - |
| `Control *&keep = newX;` first (a stand-in) | MATCH | MATCH |

So the one source both originals agree with takes newGui's ADDRESS and emits nothing for it; MapView alone also
admits path 3.

Round h and the probes of 2026-12-09 (`reference/alloc/probes-2026-12-09/`, `addrsites.py FILE --asm`: each 0x37
node made, each one converted to the IR and the record it marks, the code) measured what takes the address with no
code of its own (`MARK newGui` and only `push ecx; mov [esp],ecx` added):

| form | marks | code of its own |
|---|---|---|
| an empty inline (or template) taking `T *&`, `T * const &`, `const T &`; an unnamed parameter | no | - |
| an expanded inline that NAMES its reference parameter and drops it: `inline void f( Control *const &g ) { g; }`, `f( newGui );` (`known.cpp` inlDrop) | yes | none |
| the same inline taking `Control **g` with `f( &newGui );`, or returning `const Control *const &` to a caller that drops the result | yes | none |
| the same with a base-converting bind, `( SimObject *const &o ) { o; }` (a temporary is bound, not newGui) | no | - |
| a const-qualifying bind, `const Control *const &` from `Control *` | yes | none |
| `template<class T> inline void unused( const T &t ) { t; }`, `unused( newGui );` | yes | none: MATCH on InputConfigDelegate (`ssm try --with`) |
| `&newGui;`, `(void) &newGui;`, `(Control *&) newGui;`, `static_cast`/`const_cast`/`reinterpret_cast` to a reference, a never-read `T *&r = newGui;` or `T **k = &newGui;` | yes | none |
| `(void) (Control *&) newGui;` (the `void` cast drops the binding before the tree) | no | - |
| `va_start( ap, newGui );` in a function that is not variadic (stdarg.h stores `&newGui + 4` to `ap`, a dead store) | yes | none |
| `if( false ) useP( &newGui );`, `useP( &newGui )` after `return;` | yes | the dead call and a `jmp` over it are emitted |
| `if( false ) f( newGui );` with the naming inline above | yes | none |
| `1 ? (void) 0 : useP( &newGui );` | no: folded before the tree | - |
| `if( &newGui )`, `&newGui != 0` | yes | `mov edx,esp; test edx,edx; je`: not folded |
| `flag ? newGui : oldGui;` dropped, `newGui = oldGui;`, `newGui, a();`, `!newGui;`, `sizeof( &newGui )`, `typeid( newGui )`, `_ECX` | no | - |

Not re-measured here, from round h's `ssm try` on the open functions: a never-read `T *x = p->inlineGetter();` emits
its load and store when x falls below the cut and nothing above it does; a weight-0 register parameter at table index
31 or more is homed and stored at entry like an address-taken one (SPMainDelegate::onNewContentControl's oldGui).

### Every address node: the front end's 0x37 sites (2026-12-09)

The question was whether some ordinary statement marks a pointer parameter and emits nothing.  Read out of bcc32.exe
(`objdump -d -M intel`, and `addrsites.py`'s breakpoints):

- **One writer.** 0x409a0e (`or byte [rec+1],0x20`) is in 0x4099f0, whose ONLY caller is 0x40be69, the case of the
  tree-to-IR converter 0x40b728 (byte index 0x40b786, jump table 0x40b7c7) for front-end opcode **0x37**, the address
  node (IR node 0x1a).  No other front-end opcode reaches it (the table maps 0x37 alone to 0x40be43).  Every other
  writer of the bit (the table "Every writer" above) is an aggregate, a member, `asm`, SEH or a global; so a pointer
  or integer variable is marked only when a 0x37 node over it is still in the tree when the function is converted.
- **Folding.** A 0x37 node under an indirection (0x36) is never converted: `*&x` is x (the builders fold it, e.g.
  0x469877 `cmp word [ebx],0x36` takes the child instead of making `&*p`).  So a reference used for a READ or a WRITE
  leaves no address; only a reference or address whose VALUE is consumed reaches the IR: stored, passed, compared,
  or dropped.  Stored, passed or compared emits code unless the consumer is itself dead (a never-read local, `ap`
  of `va_start`).  Dropped emits nothing.
- **The sites.** Every 0x37 node is made by `mov ax,0x37` and a call of the node builder 0x441600 (or of 0x43b1ac /
  0x43cc94, which wrap it): 35 sites, no other store of 0x37 into a node.  An expanded inline's body is a COPY of the
  tree its definition built (`IR .. copy (no site)` in the probes): its 0x37 nodes are the definition's 0x43b0e4 ones,
  with the caller's argument substituted.  The lexer's `0x37` constants (0x427ab8, 0x427cd1, 0x446ca5, 0x446cf5) are
  token codes, not nodes.

| site (`mov ax,0x37`) | in | operand | construct (probe that reaches it) | code for the construct |
|---|---|---|---|---|
| 0x43970e | 0x439414, the unary-expression parser (through 0x43b1ac) | the user's expression | explicit `&x` (`known.cpp` addrStmt, keepLocal; `candidates.cpp` ifAddr, forInit; `risky.cpp` vaStart) | none when the result is dropped or stored to a dead local; else the use |
| 0x43b0e4 | 0x43b08c, an lvalue converted to an address (19 callers) | the user's expression | a reference bound to x (a reference local, a cast to a reference, an argument to a `T &` parameter, a reference return), an array or function decaying to a pointer, a string literal, `this` of a member call on a local object, a conditional lvalue | none when the reference is dropped or dead (`refCast`, `refInit`, `staticCastRef`); a call or load otherwise |
| copy | the inline expander's tree copy | the caller's argument substituted for a reference parameter | an expanded inline whose body names its `T &`/`T *const &` parameter or `&` of it (`inlDrop`, `inlPP`, `inlRet`, `selfDrop`, `holder`, `unused`) without dereferencing it | none when the inline drops it |
| 0x43b769, 0x43b7ad | 0x43b1ac (the unary builder) | an aggregate | a whole-struct copy (`broad2.cpp` bigReturn, bigTernary): `&` of source and target for the block move | the copy |
| 0x44050c | 0x440450 | a returned struct's temporary | the hidden return slot of a call returning a struct (`broad.cpp` retStruct, refArgRet; `broad2.cpp` dtorTemp) | the call |
| 0x431f46 | 0x431ee8 | a virtual function's record | a virtual call through a member-function pointer (`broad3.cpp` virtPmf: `<vcall` thunk) | the call |
| 0x462d84, 0x462fe5 | 0x462d6c, 0x462eb4 | the object of `->*` | `( p->*pmf )()`, `p->*pm` (`broad.cpp` memberFnPtr, memberPtr): p's value, not marked | the access |
| 0x452bcb, 0x46a2f1 | 0x452b90, 0x46a1fc | a compiler symbol (the typeinfo object, `__$A`) | `typeid( .. )` (`risky.cpp`) | the descriptors |
| 0x46988b | 0x469844 (3 callers, 0x441334..) | an lvalue that is not simple (0x4695cc) | `lvalue op= e` on a complex lvalue: `T *t = &lv; *t = *t op e` (one evaluation); a plain variable is simple and takes the other path | the operation |
| 0x43abf0, 0x4433cb | 0x43aaac, 0x4433a4 | an expression rebuilt by 0x42d0cc | the conversion helpers: an argument copied to a by-value class parameter / an object's constructor `this` (not reached by any scalar probe) | the constructor call |
| 0x4404c1 | 0x440450 | an expression rebuilt by 0x43d928 | with 0x44050c: a struct-returning call's temporary | the call |
| 0x468e49 | 0x468c54 | 0x468aa8's result | the class machinery (constructors and vector constructors of members and bases) | the call |
| 0x47280e | 0x4727ec (through 0x43cc94; one caller, 0x44196b) | 0x43d268's result when it is a variable node whose symbol byte `+0x32` is not 0x13 | not reached by any probe, a plain parameter included | - |
| 0x42d947, 0x42dacf, 0x42dbde, 0x42dc54 | 0x42d844, 0x42d9d8, 0x42dae4 | a compiler symbol (`ds:0x4dd0c8`, the symbol given, a 0x44c300 result) beside the data writers 0x405850/0x405a68 | generated tables and start-up code (`_STCON0_`/`_STDES0_` registration, EH and RTTI tables) | the table |
| 0x435fc4, 0x436360, 0x43643c, 0x437611, 0x438468, 0x4384c0, 0x4384f5 | 0x435f4c, 0x436424, 0x436730, 0x438148 | a compiler symbol (`ds:0x4e1568`, `ds:0x4bbc28`, a symbol list's entries) | generated code for declarations: statics with dynamic initialisers, objects with destructors | the registration |
| 0x465fa4, 0x466235, 0x46a5c2, 0x46aaef, 0x46a356, 0x46a394, 0x46abc3, 0x46abfe | 0x465860, 0x466180, 0x46a48c, 0x46a60c, 0x46a1fc | a class's symbol (`[ebx+0x3c]`, 0x435acc, 0x469fc8) | constructors', destructors' and RTTI's generated code (vtable pointers, base descriptors) | the generated code |

The rows that name a probe were reached by it under the debugger (`addrsites.py` over `known.cpp`, `candidates.cpp`,
`risky.cpp`, `broad.cpp`, `broad2.cpp`, `broad3.cpp`, `deadcode.cpp`, `refparam.cpp`: about 120 functions).  The
others (0x43abf0, 0x4433cb, 0x4404c1, 0x468e49, 0x47280e, the 0x42d..., 0x435...-0x438... and 0x465...-0x46a... groups)
no probe reached: their OPERAND's origin is read from the instructions before the call and is certain; the construct
named is inferred from it.

Every site whose operand is a compiler symbol or an aggregate cannot be a pointer parameter.  The sites whose operand is
the user's expression and can be a scalar variable are 0x43970e (`&x`), 0x43b0e4 (a reference bound to x) and the
inline copy of either; 0x46988b and the conversion sites take a scalar only through an operation that writes it or a
by-value class argument, which emit code.  So a pointer parameter is homed with no code of its own exactly when its
address or a reference to it is DROPPED (an expression statement, `(void) &x`, a cast to a reference, an expanded
inline that names its reference parameter and does nothing with it, an inline returning it to a caller that drops the
result) or stored to a local nothing reads (`T **k = &x;`, `T *&r = x;`, `va_start`'s `ap`), or in dead code (`if(
false )` with such an inline).  Nothing else in the front end reaches the mark: the originals of InputConfigDelegate
and MapViewDelegate::onNewContentControl and of ssProjectilePointVisibleToLocalView had such a statement.

**A reference parameter cannot be marked.** A reference variable's mention is `*ref` in the tree; `&` of it folds
to ref's value, and a reference bound to it binds that value: no 0x37 node over the reference's OWN record is ever
built (`refparam.cpp`: `&point;`, `(const P3 &) point;`, inlines naming `p` or `&p`, `passOn( point )`, a second
reference: no `IR` line at all, `point` in EDX).  Only `asm` (0x408d81) reaches it.  With the parameter a pointer,
`(const P3 *&) point;` homes it and reloads it for each component (`mov eax,[esp]; mov edx,[esp]; mov ecx,[esp]`),
the original's code.  So ssProjectilePointVisibleToLocalView's original took `const Point3F *point`.

### Tried on the open functions (`ssm try --alt`, nothing applied)

The seven functions the solve batch of 2026-12-01 named with "X must not be a register candidate", read against the
writers above (one commit: onRender):

- `HudMtrCommand::onRender` (0x00529634, `surface`): the cut, not memory. 65 entries; ours had one named candidate
  more above the cut than the original. Both loops' counters as one `Int32 i;` 298 -> 381/390 (1272 bytes, the
  original's); with the pilot's name drawn at `&Point2I( .. )` in the call (darkstar writes `drawLine2d( &Point2I( .. ),
  .. )`): MATCH. `surface` has no register in the matched code either; it never needed an address.
- `ssProjectilePointVisibleToLocalView` (0x0044d9ac, `point`, a `const Point3F &` register parameter): 14 entries,
  no stack parameter, EBP free. None of the readings applies: a reference parameter is marked by nothing but `asm`,
  and every reference-parameter form (a second reference, `&p`, passing it by reference, its `operator-`, an inline
  taking it) leaves it a candidate (probe r0..r9). Locator only.
- `MapViewDelegate::onNewContentControl` (0x00549bf0, `newContent`, never read): every inline and call form tried as
  a probe (a0..a11: empty inlines by value, `T *&`, `T * const &`, `const T &` on `*n`, `Base::onNew( o, n )`, a
  template `unused`, `n = 0;`, `(void) n`) leaves it weight 0 in ECX with no store; only a local reference marks it.
  The bare-mention MATCH noted above the function (`oldContent;` first, `newContent;` last) is a count (path 3 of
  "A register parameter with a home", above), and so is an address (path 1): both match here. Its twin
  InputConfigDelegate::onNewContentControl (0x0054c7fc) decides: there the count gives newGui ESI (16/19) and only the
  address matches, so the original takes the address. No natural source for it is found yet.
- `HudMtrChatRecieve::processEvent` (0x005275f4, `event`): the original has `event` in ESI; 35 -> 40 from removing it
  is a ranking of the temporaries, not a memory variable. Nothing.
- `ssPostLoadoutActionEvents` (0x0047b21c, `rec`): `float sample` arrives on the stack, so three callee-saved
  registers; the original's `inRun` is the one in memory ([ebp-0xd]). Not a memory construct. Nothing new.
- `ESDamage::destroyEntry` (0x00464f10, a `<temp>`): the setMaterial inline's `&mat` (a global's address) held in
  a register where the original materialises it at the call: a shape of the inline. Nothing new.
- `Damage::repair` (0x00463ee8, `link`): the solve's MATCH is `link` ranked below `remaining` (30.01 against 25.04),
  a weight; `(void) &link;` reaches it by quartering. Nothing new.

- `Damage::repair` (`ssDamageCtor.cpp`): `link` is entry 1 of the table (30 uses, EDX). With `(void) &link;` its
  record gets 0x20 (address taken), its priority drops to 34/4 - 3 = 5.5, it sits at entry 9 and gets no register
  (178 of 190 by layout, from 140). `Damage::Configuration *&link = entry->attached[ slot - 1 ];` (a reference to
  the element) gives 131; `* const &` the same. No natural form found.
- `MapViewDelegate::onNewContentControl`: the original's `push ecx; mov [esp],ecx` is the never-read
  `newContent` given a stack home. `(void) &newContent;` matches; a bare `newContent;` at the top changes nothing;
  after the last call 38 -> 41 of 43 (exact), with `oldContent;` too 40; a local reference `Control *&c =
  newContent;` matches (it is the same address-of). In `registerOrReplaceEntry` the same spill came from a
  candidate that has a count but gets no register, so a mention placed where its life crosses calls is the form
  to look for, not an address.
- `ssAiUpdateMaintainRangeTask` (`ev`), `ssChooseUnoccupiedDropPoint` (`root`, `terrain`): `--probe-address`
  hits (ev +10); the constructs above that apply (a reference binding, a by-reference out-of-line call) were not
  found in a plausible place. Tribes writes `SimContainer *root = findObject( manager, SimRootContainerId, root );`
  (simBase.h's template, which passes `root` by value: a use, not an address, and a dynamic_cast).

## The scratch registers (code generation)

Found 2026-12-01 by reading the disassembly around the per-register reference counts (0x4a01e0) and proved
under the debugger (a breakpoint on the picker printing its caller, its argument, the free set, the round and
the code buffer's pointer, on every request of probe files and of whole project files).

The colouring above decides the registers of the candidates (named variables, optimizer temporaries) for their
whole life. Everything else the code generator needs a register for (a loaded member on its way to a store or a
compare, a zero, an argument being built, a vtable pointer, the copy a switch subtracts from, a `x++` value, a
`bool` made from a condition) is asked for, one value at a time, in code order, from one routine.

| address | what |
|---|---|
| 0x412464 | **the picker**: `EAX` = the set of registers the request allows (set bits as in the table: 1 EAX, 2 EDX, 4 ECX, 8 EBX, 0x10 ESI, 0x20 EDI, 0x40 EBP; 0xff = any); returns the register code in AL |
| 0x412430 | the EAX:EDX pair (a 64-bit value, a divide): both taken, both removed from the round |
| 0x4a01d0 | the registers free now (a value or a register variable holds the others) |
| 0x4a01dc | **the round**: the scratch registers (EAX, EDX, ECX) not yet handed out since the round began |
| 0x4a01bc | every register handed out in the function (the callee-saved ones are pushed in the prologue) |
| 0x4a01e0 | a use count per register; 0x4124ec adds a use, 0x41252c drops one and frees the register at 0 (`or [0x4a01d0]`) |
| 0x418db3 | `round = {EAX, EDX, ECX}`: in the colouring's set-up, once per function, always reached |
| 0x4130a0, 0x4130f0 | get an operand into a register of a set (callers return to 0x4130dc, 0x413124): when the value already sits in an allowed register **no request is made**; otherwise one request with that set |
| 0x41ba78 | a store of a `float`/`double` constant (the request returns to 0x41bae1) |
| 0x41b0bc, 0x41b4c2, 0x41c1ef, 0x415718, 0x41e76a, 0x421675 | requests seen for: an integer zero (`xor r,r`), a vtable load, a value to push (EAX..EBX), a byte zero-extended for an `Int32` argument, a `bool` made from a condition, the copy `x++` returns |

**The rule** (0x412464, nine instructions):

    c = round & allowed & free
    if c:  pick = lowest of c;              round -= pick
    else:  pick = lowest of (allowed & free);   round = {EAX, EDX, ECX} - pick      (a new round)
    free -= pick;  used |= pick

So the scratch registers go out EAX, EDX, ECX, each once, lowest first among the free ones, and a request that
finds none of the round's registers free and allowed starts a new round with the lowest it can have. Nothing else
writes the round: not a call, a label, a statement, a loop head, a switch arm, a block's end. It runs through the
whole function in code order, arms and loop bodies included, and is reset only at the function's start.

What follows from it, each seen in the probes (`void z3( T *p ) { p->a = 0; p->b = 0; p->c = 0; }` and its
relatives, scratch `q1/q1.cpp`, `q2/q2.cpp`):

| construct | requests and picks | output |
|---|---|---|
| three zero stores, `p` in EAX | EDX, ECX, then none of {EAX} free: new round, EDX | `xor edx; xor ecx; .. xor edx` |
| the same after `ext();` (`p` in EBX) | EAX, EDX, ECX | |
| the same after `int r = ret();` with `p->b = r` between | EDX (EAX holds r), then EAX (free again, still in the round), ECX | |
| `p->a = 0; ext(); p->b = 0; p->c = 0;` | EAX, then EDX, ECX: **the call does not reset the round** | |
| `p->a = 0; q->m(); p->b = 0; ..` | EAX; `this` for m wants {EAX}: not in the round, new round {EDX,ECX}; then EDX, ECX | "after a member call the pick starts at EDX" |
| `q->m2( 0, 0 )` | ECX (y), EAX (this: new round {EDX}), EDX (x): fixed argument registers are requests like any other | |
| `p->a = 0; p->f = 1.0f; p->b = 0; ..` | the float store asks for a register (any) whenever one is free and uses it only for a zero 4-byte half: **a nonzero float constant store advances the round with no register in its code** | zeros EDX, EDX, EDX: the float stores took ECX |
| `p->a = 1; p->b = 2;` | none: integer constants are stored as immediates without a request | |
| `p->a = q->b; p->c = q->d;` (`p` EAX, `q` EDX) | ECX, then a new round (ECX is the only free one) ECX, then EDX (q's last use frees it) | |
| a register variable in ECX inside a loop, EAX and EDX holding `p` and `k` | the zero's request finds no scratch register free: EBX (new round), pushed in the prologue | |
| a load into a candidate's register (`allowed {ESI}`, a call's result copied to EDI) | ESI/EDI/EBP is never in the round: **a new round of all three** | the next free choices are EAX, EDX, ECX |
| `p->ch = q->ch` (a byte) or a value pushed | allowed {EAX,EDX,ECX,EBX}; the same rule | |

Checked: every one of the 2,841 requests compiling `ssHudMtrRadar.cpp` (all its functions) gives the register
the rule predicts from (allowed, free, round), and the round at each request is the one the previous pick left
(nothing else moved it); the same 2,841 requests, in the same order with the same results, with `-O-S` (the
Pentium scheduler off). The scheduler (on in `-O2`) runs after the picks and reorders the code buffer in place
(it hoists the `xor r,r` of later stores, as in `z3`); it never renames a register. Matched functions read with the
log: `HudMtrRadar::setHudDisplayMode` (the switch copy ECX, then each arm's vtable load EDX: the round carries
across the arms), `memcall2` above.

**Reading a register that is one place off.** The registers a candidate gets come from the table; the next free
choice after it comes from the round. Where ours takes the register after the original's (EDX for EAX, ECX for
EDX), the original made one more request since the round began, or one fewer (mod 3); or the value is requested
differently:

- *The original's value is a candidate, ours a statement temporary.* A named local or an expanded inline's
  parameter or result that the colouring gives the lowest free register (EAX, for a short life) is requested as
  `{EAX}`; when EAX is not in the round that starts a new round `{EDX, ECX}`. Ours, reading the member straight
  into the statement, takes the next of the round. `HudMtrChatRecieve::processEvent`: `Int32 message; message =
  static_cast<const SimMessageEvent *>( event )->message;` (darkstar's netCSDelegate.cpp writes it so) gave the
  original's EAX and moved every later scratch register back: 35 -> MATCH. `HudManager::addHudElement`:
  `meter->setWatchedVehicle( m_watchedVehicle )`, an inline setter (its parameter a temporary in EAX), 134 -> MATCH.
  `Turret::initVehicleComponentsAndNodes`: a `NodeInstance *head` local for `getNode( .. )` and `UInt8 mask =
  teamMask;` (setTeamMask's own form) gave the original's EAX twice, 183 -> MATCH with the next item.
  `HudMtrSelectPopUp::onAdd`: `Int32 size = m_preferenceRowExtent[ i ].y; ..extent.set( size, size );` 63 -> MATCH.
- *A request for a callee-saved candidate* (`mov esi,eax` after a call, a load into EDI) starts a full round: the
  three free choices after it are EAX, EDX, ECX whatever came before. **An initialised declaration requests the
  register; an assignment inside a condition does not**: `ESShapeInstance *shape = shapeInstance; if( shape )`
  logs `EDI NEW {EDI}` at `mov edi,[ebx+0x5fc]` (the round restarts full), `if( ( shape = shapeInstance ) != 0 )`
  stores into EDI with no request (the round goes on). In the turret that was the third of the three changes.
- *A value already in an allowed register is not requested* (a call's result used as the next call's `this`, in
  EAX): writing it through another register or a local that the colouring places elsewhere adds a request.
- *Every float constant store is a request*, even a nonzero one stored as an immediate.

**`ssm alloc FILE NAME --scratch`** (`alloc.scratch_log`, `verdict`) makes the log: a first `-S` run with
`-O-S` added names the procs, a second puts breakpoints at 0x418db3 (the function's start: the code buffer's
offset taken there), 0x412464 (caller, allowed, free, round, the buffer's offset; the bytes emitted since the
previous request dumped), 0x412492 / 0x4124ba (the register, a new round or not), 0x412430 (the pair) and
0x41984d (the body generated, before the prologue goes in front: the last bytes dumped).  Those five are armed
only from the chosen proc's 0x418db3 to its 0x41984d (or the next function's start) and disabled otherwise, so a
large file costs two stops a function outside it (`ssGuiEncyEntry.cpp` 0x00502bac: 14 min 17 s, 37,108 lines and
30,781 "buffer instructions" before (12 min of it Python decoding another buffer's bytes), 8 s and 145 lines
after; `ssHudMtrCommand.cpp` 0x005293ac: over an hour before (a worker's report), 11 s after; load 7 to 9 on 8
cores both times).  **The code buffer moves**: 0x4a090c is a growable array (+0 the write pointer, +4 the limit, +8 the base,
+0xc the size); a write past the limit calls 0x4223c0 -> 0x40c704, which doubles the size and reallocates it, so
every position is logged as an offset from the base (as bcc32 keeps them).  The absolute pointer the first
version logged went "negative" at the first reallocation in a function larger than the buffer's 0x400 bytes, and
everything after it was unpaired (esNavMarker's onSimRenderQueryImage: 5 of 93 requests with a known register,
then 89).  Where the log still loses the buffer (an offset before the function's start, a jump of more than
0x4000 bytes between requests, a smaller buffer, another function started before the body's end) the output
says so at that request ("the log lost the code buffer at request #N: nothing after it is judged") and the
verdict covers only the requests before it.  The buffer is decoded from the first byte each stretch was written with (the
branches are still runs of zero bytes there, shown as "a branch or label, filled in later"; decoding restarts
after each run and at each request's pointer).  Each request is paired with the first instruction from its
pointer, before the next request's, that names its register; its source line comes from lining the buffer's
instructions up with the `-O-S` listing's statements.  The original's register: the buffer's instruction is found
in our scheduled object (the same text nearby: the scheduler reorders, never renames), the object's is paired with
the original's by `ssm live --against`'s register-blind alignment, and the register at the same operand place is
read there.  A zero (`xor r,r` of a broad request) is read from the instruction that uses it, its store: the
scheduler hoists the `xor`s away from their stores and the alignment pairs one `xor` with any other
(loadPlaceholderSlotBitmaps's head gave "orig EDX" for largeB where the bytes give `[esp+0x8]` EAX); the store
is paired with the original's store at the same place (the same offset), the only one within 16 instructions of
where the alignment puts it, else no register is given and the line says why.  Not read (and said on the line): no instruction names the register (a float constant store), the
object's instruction not found, no paired instruction or another operation, and a fixed request (`{EDX}`, an
argument) paired with another register (the alignment took another value's instruction).  The verdict runs the
rule on a model of the original's round beside ours: a request whose original register the model gives is
"inherited" when it differs from ours; one it does not give is a divergence, explained, in this order, as a
restart (a load into a callee-saved register in the original just before, which ours does not request), a
candidate (the original EAX where ours, a temporary, takes the round's next), one request more or one fewer since
the last restart, a restart without that load, or not explained; the model then takes the original's register
and goes on.  Two refinements from the worker round that matched from these verdicts (2026-12-02): (a) a "candidate"
verdict where one request fewer since the restart would also give the original's register (the request just before
it, a fixed `{EAX}` load, is what the original does not make) adds "or the value requested just before it, #N at
line L (`<text>`, `<instruction>`), is the candidate: a call's object or argument named as a local": a candidate
takes its register from the colouring without using up the round, so the divergence shows one request later
(`WeaponArray::applyWeaponLoadout` before d6e22d9: the verdict sat at #81, line 818's test; the cause was #80, line
810, `( (Vehicle *) o2 )->clientRenderImage->clear..()`, which the original writes `VehicleRenderImage *image =
..->clientRenderImage; image->clear..();`).  (b) A divergent `setcc` or `movzx`/`movsx` of a byte whose original
register is EAX, which the round cannot give (EAX not free), is a "candidate": a comparison's result named as a local
of the field's type (`Vehicle::OrderGuard::execute` before ece5a97: `sete dl` against `sete al`, "not explained" before;
`UInt8 active = ( group == 0 ); owner->..flags.active = active;` matched).  `NAME` `*` checks every request of the file against the rule (`ssHudMtrRadar.cpp`: 373 code
generator runs, 2,841 requests, none off; `--sched`: with the scheduler on).  The probe scripts of the research
session (`reference/alloc/scratch-probe/`) are gone: `--scratch` does what `scratch.py` did, and `ssm live FILE
NAME --code` (`--with PROBE.cpp` for a probe text) what `sasm.py` did.  Measured: HudMtrChatRecieve::processEvent
on its text before efab1e5 parts at the message's request (line 131, ours EDX, the original EAX: a candidate, two
later requests inherited), the matched text nowhere; HudDlgPrefPopUp::onMessage at the `&&`'s bool (ours ECX, the
original EAX: a candidate); WaitRoomDelegate::preRender at the team byte (ours EAX, the original ECX: one request
more since the last restart at fillIdentity's `lea edx,[esp+0x8]`).

Not explained yet (what the log shows for each open function is under "Scratch registers: the round" in
`lessons/registers.md`): no source form was found that adds a request with no code other than a float constant
store, none that makes a float constant store without its request (below), and none that removes the request of a
candidate's load (`mov edi,eax` of a call's result in
setupWaitRoomCallbacks's IPX block: the round after it must be one place further than ours).

### Which float constant store asks (2026-12-02)

Read from 0x41ba78 and proved with `reference/alloc/probes-2026-12-02/fstore.py` (a breakpoint on 0x41ba78 printing the
store node, its type and its right side, and on the picker), probes `fstore1.cpp`..`fstore3.cpp`.

| address | what |
|---|---|
| 0x48e958 | the code generator's routine per IR opcode; an assignment to a `float`, `double`, `long double` or `__int64` is opcode 0x1d -> **0x41ba78**, an integer or pointer assignment 0x1c -> 0x41ae78 |
| 0x41ba88..0x41ba94 | `[node+8]` the assignment's own type: a kind other than 0 (the value is used: `a = b = k`) goes to 0x4169c0 (the FPU: `fld; fst; fstp`) |
| 0x41bab8 | the right side is a constant (`[rhs+1] & 4`): |
| 0x41bace..0x41bae1 | **`if any register is free (0x4a01d0 != 0): ask the picker for any register (0xff)`**, unconditionally, before the value is looked at |
| 0x41baf7 | the constant converted to the store's bytes (0x414f20) |
| 0x41bb06..0x41bbc8 | per 4-byte half (and a 2-byte tail): a zero half with a register gets `xor r,r` (once) and `mov [m],r`; any other half `mov dword [m],imm` |
| 0x41bbd3 | the register given back |

So the request is a property of the IR opcode 0x1d with a constant right side, not of the source spelling, and it
is skipped only when no register at all is free (all seven held by live values).  Measured, each one
request at 0x41bae1 and the same `mov dword ptr [m],imm32` (`fstore1.cpp`): `= 5.4f`, `= 5` (an int, folded), `= 5.4`,
`= 5.4L`, `(float) 5.4`, `27.0f / 5.0f`, `-5.4f`, `2 * 2.7f`, `4.3f + 1.1f`, a `#define`, an enum, `const int ci = 5`,
`const float k = 5.4f` / `float k = 5.4f` locals (a stack store and a load: two requests), an inline setter `setf(
g.f, 5.4f )`, an inline returning the constant, `p.set( 1.0f, 5.4f )` (two), `float &c = g.f; c = 5.4f;` and a `float
*` (one more, for `mov eax,offset`), an array element, a constructor's initialiser list and its body alike, a `double`
member (one request for both halves).  Other code: a file-static or class-static `const float` (`mov eax,[k]; mov
[m],eax`: a load, no fold), a one-float struct copied from a `static const` object (a load), `g.f = 0; g.f += 5.4f;`
(a zero store, then `fld; fstp`: no fold), `a = b = 5.4f` (`fld; fst; fstp`), `const double kd = 5.4; g.f = kd;` (the
double on the stack, `fld qword; fstp`), `P2F( 1.0f, 5.4f )` assigned (the temporary on the stack).  A dead float
local (`float t = 5.4f;` never read) leaves nothing, not even the request; a store that is overwritten, a store under
`if( 0 )`, a store to an unread static: code and a request each (`fstore2.cpp`).  The only `mov dword [m],imm32` to a
float's place without a request is an integer-typed assignment (opcode 0x1c: `fIntConst`).

What does change the picks around float stores without code: **a register held by a live value** (`cHeld` in
`fstore3.cpp`: `int v = val();` kept in EAX across two stores until `g.a = v + k;`: the float stores pick EDX, ECX
where they picked EAX, EDX), and that is the only other way the original's round can differ there.

**`HudMtrRadar::HudMtrRadar`** (0x00516be4, MATCH since 86f7ef4f, 2026-12-09).  It stood at 201/205 with the zero at
#37 one register off, and the reading below was that it needs one request fewer among the five float stores #32..#36
(each alone as an integer store of its bits gave MATCH, a locator), on the premise of pass 7 that the chord's
callee-saved copies leave a full round so that "#31 always leaves {EDX,ECX} whatever the chord's text".  That premise
was wrong: the chord's TEXT decides the order of its requests.  `Int32 t = radius * radius; t -= ( width >> 1 ) *
( width >> 1 );` asks for t's register first and the subtrahend's scratch EAX last, which leaves the round at {EDX,
ECX} for the float stores; `Int32 t = radius * radius - ( width >> 1 ) * ( width >> 1 );` evaluates the subtrahend
first (EAX) and then radius * radius straight into t's register, so t's request is the last before the call and the
float stores after it start on a full round: the [1] frame's zero lands in ECX, the original's.  The same requests,
in another order before the last callee-saved restart: `alloc --scratch` now offers that reading beside "one request
fewer" (`T t = a; t -= b;` against `T t = a - b;` is the shape kind `splitasgn`, which also rewrites inside a same-file
inline the function calls).  The five values (3.009f, 0.84f, 4.3f, 5.4f, 300.0f) and the float spellings played no
part.

**Requested before, stored after? (2026-12-08.)**  The zero is `[1].frame.c10` (0x73ea68), the frame's last field,
`float` (8.0f in [0]; read as a float by onRender's extent: `(float) ( width + c8 ) + c10`); no other store of the
constructor writes zero with that register.  A scratch register cannot be picked at one statement and used at a
later one: the store routine asks (0x41bae1) and gives the register back at its own end (0x41bbd3, 0x41bbdb: 0x4124d4),
every routine of the code generator does the same for its operands, and a value that lives from one statement to
another is a register candidate, whose register comes from the colouring (its definition asks for that one register:
a restart, `{ESI}`), never from the round.  So the zero's `xor` belongs to the c10 store's own request, and the only
two inputs are the five stores' requests (0x41bace: each asks while any register is free) and the free set at them.
Probed (`fstore4.cpp`, `fstore.py`): the zero as an inline's by-value parameter bound before the frame's stores (the
constant is substituted: it asks at its store, EAX as now), through a `Fr &` parameter (the same), a chained float
store (`fld; fst; fstp`: code), a chained integer zero before it (two integer stores and an `{EAX}` request for the
chain's value at 0x41b379: code, and the float zero then EDX), a float local (a home and a load), the frame copied from
an aggregate (code).  None is the original's.  The reading then listed what would give ECX with the original's bytes
(an integer-typed store of one of the five floats, or EAX held by a live candidate) and ended "no ordinary source";
it had left out the requests BEFORE the five stores, whose order the chord's text sets.  The ordinary source is the
chord's difference written as one expression (above): the account of the store routine in this section stands, the
conclusion did not.

### What keeps a value live without code: a common subexpression (2026-12-02)

Found on `Reactor::capacity` (0x0054f380) with the probes `reference/alloc/probes-2026-12-02/live1.cpp`..`live3.cpp`
(run with `probe.py FILE --asm`) and `ssm alloc FILE NAME --ranges`.

The optimizer keeps a member load for a later read of the same member when nothing between can change it and the
later read lies in code the first one dominates with no join between (the test of an `if` and its arm; not past the
label where a `?:`'s arms meet).  The later read then emits nothing (its value is the optimizer's temporary, `@tempN`
in `--ranges`, weight doubled), **but its base still counts as read where the source reads it**: the base stays live
to that point and conflicts with everything live there.  So "a mention with no code" is ordinary source: the member
read again where a programmer would read it again.

| probe (`live3.cpp`; this EAX, the test's load, then the battery reference) | registers |
|---|---|
| `const TRow *t; if( ( t = type ) != 0 ) { const BRow * const &b = battery.row; return ( b ? .. : 0.0f ) + t->base; }` | t EDX, b EAX (`add eax,28`: `this` dead at b's definition, b coalesces with it) |
| `if( type ) { ..b..; return type->base + ( b ? b->capacity : 0.0f ); }` (R32) | `type`'s second read is the test's load (ECX, `@temp`), `this` live to it: b EDX (`lea edx,[eax+28]`): **the original** |
| `if( type ) { ..b..; return ( b ? b->capacity : 0.0f ) + type->base; }` (R31) | re-read after the `?:`'s join: `mov eax,[eax]; fadd [eax+184]` |
| the whole body as an inline (member or static, called from the out-of-line function): `live2.cpp` | the right registers, but `mov eax,[edx]; test eax,eax` for `cmp [edx],0` |

The x87 order is the same in R32 and the original (the `?:` first, then `fadd [ecx+0xb8]`): the `+` evaluates its
heavier operand first whatever the source order, so the source order only decides where the read sits.  `ssm try
src/game/code/ssSubsystemState.cpp 0x0054f380 --variants ..` with that body: **MATCH 15/15** (48 bytes; the file 28
matched, +1).  Matched code with the same temporaries: GuiCompList::setNotifiedObject (0x004ea2c0) `if(
m_notifiedObject ) clearNotify( m_notifiedObject );` (`@temp2`, 1.01, lines 77-78: one load for the test and the
argument) and getSlotIconIndex (0x004ea7ec, `@temp4` for `m_availability` read in the test and the arm).

## The frame (stack slots)

Found 2026-12-02 from the writers of the record's stack-home flag (`rec+1 |= 0x10`) and offset (`rec+0xc`), then
proved under the debugger with a breakpoint on each routine below printing the record, its size and the offset given,
on probe files and whole project files (the driver of that session is now `ssm alloc FILE NAME --frame`; the
probes `scripts/test_alloc.py` keeps are `section_frame`).  A frame is three things, laid out in this order from the
frame's top: **the homes** (records that live in memory), **the expression temporaries** (reused by every
statement), and, outside the frame, **pushed argument areas**.

| address | what |
|---|---|
| 0x422fc4 | **home(rec)**: give a record its slot (below); called by the two passes, and by 0x40de59 (an entry made for a global: no offset), 0x414b90 (code generation, a record of another level) and 0x405c1a (the writer, a stack record not yet homed): the last two never reached in `ssVehicleModule.cpp` (624 + 174 homes, all from the passes) |
| 0x419088 | **pass 1** (in the colouring's tail, after the registers are given): the function's record list (`func+4`, linked by `rec+0x10`) in order; homes each record of kind <= 3, not yet homed, not holding a register (`rec+1 & 0x28` == 8 skips), whose name's first byte is not 2 (the optimizer's `@temp`s never get one), and **of 10 bytes or less** (a local or parameter; kinds 2 and 3 always) |
| 0x4190f1 | **pass 2**: the same walk, without the size test: the records over 10 bytes |
| 0x419145 | the homes' total rounded to 4 (`func+0x24 &= ~3`) |
| 0x4132f0 | **an expression temporary** of EAX bytes: a bump allocator, depth 0x4a01c4, high-water mark 0x4a01c8 |
| 0x41e1f0 | code for one expression tree; at its end (0x41e230) the depth goes back to 0: every statement reuses the same area |
| 0x42202e | depth and high-water mark 0 at the function's start |
| 0x4194dc | the frame: `func+0x24` (negative) less the high-water mark, rounded to 4; 0 bytes: no adjustment, 4: `push ecx`, else `add esp,-N` (over 0x1000: a page-probing loop, 0x4197a6) |
| 0x418d58 | `func+0x48` = 1 (and 0x4a0198 = 1): an **ESP frame**, exactly when EBP is offered to the colouring (the EBP rule above: `func+0x44` and `+0x24` 0, no stack parameter, the options) |
| 0x414bc0 | a pushed area (`?tN`, records with `rec+3` = 2: a struct passed by value): space pushed below ESP, counted in 0x4a01cc (the push depth), not in the frame |

**home(rec)** (0x422fc4): the size is the type's (`[type+4]`; a parameter of size 3 or unknown takes 4; kinds 2
and 3 take 4); the alignment is the type's own (`type+1`, 0 for a byte) under 4 bytes and 4 from 4 bytes up (a
`double` and an 8-byte struct are 4-aligned).  In an EBP frame the running total goes down: `f24 -= size; f24 &=
~align; rec+0xc = f24` (the first home of 4 bytes is `[ebp-4]`, of 12 bytes `[ebp-0xc]`); in an ESP frame it goes up
from the frame's bottom: `rec+0xc = aligned total; total += size` (the first home is `[esp]`, after the prologue).
So **the first record homed is nearest EBP in an EBP frame and at `[esp]` in an ESP frame**; either way the order of
the homes is the order of the record list, pass 1 then pass 2.

**The record list's order** is the order the records are made (0x40b9c9 appends to `func+8`): the parameters first,
then each local **at its declaration**, in source order (a block's local where the block is, between the outer
locals declared before and after it), and an inline's records (its by-value parameters and its result, `<temp>`, and
its own locals) where the inline is expanded, after the variable whose initialiser expands it.  Measured:

| probe | homes |
|---|---|
| `int a; int b; float c;` declared, first used c, a, b (all address-taken) | a `[esp]`, b `[esp+4]`, c `[esp+8]`: declaration order, not first use |
| `bool b1; int a; bool b2; char c;` | b1 `[esp]`, a `[esp+4]`, b2 `[esp+8]`, c `[esp+9]`: bytes packed, an int realigned |
| `char ten[10]; double d; char eleven[11]; int a;` | ten `[esp]`, d `[esp+0xc]`, a `[esp+0x14]`, then (pass 2) eleven `[esp+0x18]`; frame 0x24 |
| `int a; float d = scaleIt( f * 2 ); int b;` (an inline taking `float` by value; EBP frame) | a `[ebp-4]`, d `[ebp-8]`, the inline's parameter `[ebp-0xc]`, b `[ebp-0x10]` |
| `int a; if( k ) { int inner; } int b;` | a, inner, b in that order |
| `if( k ) { int a; .. } else { int b; .. }` (both address-taken), and two block-level `float have` in sibling blocks | **separate slots**: no two named records ever share one |
| `useP2( P2( a, k ) )` (a struct by value) / `useP2P( &P2( k, a ) )` | the first is pushed (`?t1`, 0x414bc0); the second is a `<temp>` home of 8 bytes, pass 1 |

**Who gets a home**: every record left without a register: an address-taken local or parameter, an aggregate (the type
rule), a `float`/`double` (the colouring gives them none), a candidate evicted or below the 31-entry cut, and a
register parameter that lost its register (`Vehicle::maybePostRandomChatMessage`'s `baseIndex`, a parameter, is its
first home, `[ebp-4]`).  A record whose table entry has weight 0 (never used after optimisation) gets none (0x4190cf,
read; 0x49442f is "register variables on": the colouring is skipped without it, 0x418dbd).  A never-used local
aggregate is the exception: measured 2026-12-02 (`ssm alloc --frame --sub` on probes), `Point2I dead;` and `struct {
Int32 x, y; } dead;` each get an 8-byte home ([ebp-0x8], pass 1) with no code, the function otherwise identical, while
`Int32 dead;` gets none; so a dead 8-byte gap in the original's frame can be an unused point or rect.  So a float initialised and never read keeps its slot (the store is a use),
and **every inline `<temp>` past the cut costs 4 bytes of frame** (`GuiComboPopUp::onRender`: 55 entries, 24 cut
`<temp>`s, each homed).

**Expression temporaries** (0x4132f0) are below every home: in an EBP frame `depth = align4( depth + size )`, the
temporary at `[ebp + f24 - depth]`; in an ESP frame the temporary at `[esp + homes + align4( depth )]`, then `depth
+= size`.  Within one expression tree they stack (never reused); after it the depth is 0 again, so all statements
share the same bytes and the area is the largest tree's.  Seen: an int stored for `fild` (0x419ced, from the
int-to-float conversion: 4), an x87 value spilled across a call in the other operand (0x41335c from 0x41ac9d: the
size of the node's type, so a `long double` takes 10 bytes rounded to 12 and is stored `fstp tbyte`; with `-ff`
every float cast is dropped first, so no spelling tried gives a 4-byte spill: `(float)`, `float( )`, a float
inline's result or parameter, both sides cast, an assignment in the comparison), a 64-bit `fild qword` operand (8).
Read, not seen: an unsigned int for `fild` takes 8 with the high half zeroed (0x419e90); a register or pushed value
saved to a 4-byte temporary (0x413648, 0x4135ec: `mov [t],reg` or `pop [t]`).

**Sharing**, then, happens in one place only: the expression temporaries.  Two named locals in sibling blocks, in
disjoint lifetimes, or two evicted candidates never share (`PlayerManager::buildScoreboardColumns`: the two loops'
`int n`, both evicted, take `[esp]` and `[esp+4]`).

**The two matched functions read with the log** (every stack operand paired with the original's by `ssm live`'s
alignment, all agree): `Vehicle::maybePostRandomChatMessage` (EBP, 0x24): baseIndex `[ebp-4]` (a register parameter
homed), draw `[ebp-8]`, the first ssScaleRandomDraw's `scale` `[ebp-0xc]` (made after draw, whose initialiser expands
it), index `[ebp-0x10]`, loudness `[ebp-0x14]`, the second expansion's `scale` `[ebp-0x18]`; then the temporaries:
an int for `fild` `[ebp-0x1c]` (depth 4, in every tree that converts one), the 64-bit `fild qword` operand
`[ebp-0x24]` (depth 4 to 12 in the tree that has both) and `[ebp-0x20]` (depth 0 to 8 in the other).
`DustManager::collectNearbyFxImages` (ESP, 0x74): radius, lights, firstLight, three inline `<temp>`s, i, six more
`<temp>`s and an unnamed record in pass 1 at `[esp]`..`[esp+0x34]`, then the 12-byte ambient, intensity,
cameraPosition, distance and a `<temp>` in pass 2 at `[esp+0x38]`..`[esp+0x68]`.

### The open functions read with the log

- **The stat-cap family** (`ssVehicleStatsFitCaps`, `..AddWarningTag`, `..WarningTag`, `updateVehicleStatValue`):
  ours homes `have` (one per block in FitCaps: `[ebp-4]`, `[ebp-8]`) and puts every fild int in one expression
  temporary below (`[ebp-0xc]`, depth 0 in each tree).  The original's `[ebp-4]` (the vehicle side's int) and
  `[ebp-0xc]` (the cap side's) are distinct, its float `[ebp-8]` is one slot for every block.  By the rules above
  only two layouts give int, float, int with the float shared: (a) two homes made in the order int, float, both
  function-level (or one 8-byte record, float at +0, int at +4) and the cap side's int an expression temporary; or
  (b) no home at all and one expression tree per block holding int (depth 4), a 4-byte float spill (depth 8), int
  (depth 12).  (b) needs a float-typed spill, which `-ff` does not leave (every form tried spills a 10-byte `long
  double`); (a) needs an `Int32` that gets no register although it is not address-taken (a function-level `Int32 n;
  float have;` gives n EAX: priority 1.01, nothing holds EAX).  It is (a): `volatile Int32 n; float have;` with `n
  = ( x + 0.05f ) * 10.0f; have = n * 0.1L;` in every block gives MATCH in all four (a locator; volatile is ruled out
  as source).  What kept the original's n in memory with no code for it is not explained: by the writers of
  `rec+1 |= 0x20` it takes an address, an `asm` mention or an aggregate, or the front end's volatile flag.
  `PlayerManager::buildScoreboardColumns` below is the same shape (a `volatile int n` gave 183/184 there).
- **`PlayerManager::buildScoreboardColumns`**: ours has two `int n` (one per loop), both evicted by the colouring
  (`this`, `s`, the vector and strnew's copy hold EBX, ESI, EDI, EBP): two homes, `[esp]` and `[esp+4]`, `buf` at
  `[esp+8]` (pass 2), 0x108.  The original has one n home (`[esp]`, both loops) and buf at `[esp+4]`: one record,
  evicted.  One function-level `int n` is not evicted (its weight doubles and it outranks another).  A register
  question, not a frame one.
- **`SimGui::GuiComboPopUp::onRender`**: the 4 bytes are the last drawBitmap2d's `<temp>` (the bitmap pointer the
  inline converts), past the 31-entry cut and so homed (`[ebp-0x84]`); the original keeps it in EDX: it has one entry
  fewer above the cut, or this `<temp>` ranks inside it.  The cut, not the frame (see "Kept out without the flag").
- **`SimGui::WaitRoomDelegate::load`** (ESP, ours 0x118, the original 0x11c): homes agree up to the fifth `<temp>`
  (`[esp+0x10]`, getString's index copy in the chassis loop); the original has one 4-byte home more next: the index
  copy of `row.allowed = (*defs)[ i ]->allowed` (`mov [esp+0x14],ebx; mov ecx,[esp+0x14]`), which ours keeps in
  EAX (`mov eax,ebx`).  Each `(*defs)[ i ]` expands operator[] with its index as a `<temp>`; those above the cut get
  a register, those below a home.  So the original has this one below the cut: one candidate more ranked ahead of it
  than ours.  The cut again (the opposite way from onRender).
- **`Herc::locoTestImage`**: every paired slot agrees with `savedZ` as now (0x1a8); the one instruction left is a
  schedule.  **`ssApplyEnabledStateChange`**: the frame agrees (a 4-byte `<temp>` home, then `text[256]` in pass 2,
  0x104): the buffer is consistent with the layout, whatever its source.

A frame 4 bytes off in a function of more than 31 table entries is first a question of the cut: which inline
`<temp>`s fall below it and are homed.  `ssm alloc` shows the entries and `cut`.

**`ssm alloc FILE NAME --frame`** (`alloc.frame_log`, `frame_slots`, `frame_verdict`) is the log of this section as
a command.  A first `-S` run names the procs; a second sets breakpoints at 0x40618e (the proc count), 0x40f18c (the
counting walk: the window opens for the chosen proc, and closes at the next function's walk or at 0x41984d), and,
armed only in that window, 0x411b43 (the sorted table before the cut: each home's place in it and the entry count),
0x422fc4 (home(): the record, its kind, flags, type kind and size, and who called it), 0x423079 (the size and
alignment taken; `func+0x48`, the ESP frame flag), 0x4230b5 (`rec+0xc`), 0x414bc0 (a pushed area), 0x4132f0 (an
expression temporary: size, depth) and 0x419145 (the homes' total).  Each home is printed in allocation order with
why it is in memory (a float or 64-bit integer, an aggregate, address-taken, volatile, over 4 bytes, `BELOW THE CUT
(#k of N)`, an evicted candidate, a parameter homed), the expression temporaries grouped by offset (depth, the trees,
the lines of our object that use them), the total as homes + high-water mark; beside each, the original's offset
from `ssm live --against`'s register-blind alignment (each paired instruction's stack operands; "not safe" where
fewer than two thirds of the uses agree), and the source lines of ours that use it.  The verdict walks the homes in
order and names the first that parts: the original's offset further in ("the original has a 4-byte home before
X": a variable that lives in memory there; with the original's first instruction on the missing bytes and ours
paired with it), nearer ("ours has one record more before Y: Z has no counterpart", Z marked when it is below the
cut), a home where the original has an expression temporary ours has elsewhere; then the temporaries; else "the
frames agree slot by slot" (the difference is not the frame) or the totals differ past every paired slot.
**The pairing guards** (2026-12-02, after four of eighteen verdicts a worker round checked by hand were mispairings:
HercPlugin::consoleCallback's "540-byte home", ESBasePlugin::consoleCallback's "12-byte home", ssPostLoadoutActionEvents'
"9-byte home", drawSensorRangeRings' "4-byte home"): a home whose paired uses fall on several offsets anchors no claim.
When each offset has two uses or more and its uses lie in lines apart from the others' (`frame_blocks`), the verdict is
"X pairs with 2 offsets in the original ([ebp-0x214] in lines 999-1003, [ebp-0x228] in lines 1051-1058): one variable
per block there" (and the others that do the same); otherwise (one stray use, or interleaved lines) the home is set
aside like an unpaired one.  A run of up to eight homes whose original offsets are their own in another order is "X and
Y have each other's slots: their declaration order (or the order their inlines are expanded) is the other way round"
(or "N homes sit in another order").  A home that pairs with the original slot of a home that already agreed is "X
pairs with Y's slot in the original: the original builds that value straight into Y" (GuiPilotSummaryCtrl::load's bio
`newExtent = Point2I( .. )` temporary).  A gap whose span crosses homes of ours that pair with nothing is "N bytes not
accounted for between X and Y: K slots of ours pair with nothing there", never one home.  Under half of the homes
paired safely (one offset): "not judged".
Measured: `ssVehicleStatsFitCaps` (0x00479eb4): "the original has a 4-byte home before `have`"; `GuiComboPopUp::
onRender`: "ours has one record more before `r`: `<temp>` (line 234, the last drawBitmap2d) ([ebp-0x84], BELOW
THE CUT (#31 of 65))"; `WaitRoomDelegate::load`: "the original has a 4-byte home between `<temp>` (line 613) and
`<temp>` (line 616) .. the original's first use of [esp+0x14]: `mov [esp+0x14],ebx`, ours there `mov eax,ebx`".
About a minute a function (two debugged compiles and the scan's compile).  The research session's scripts
(`reference/alloc/frame-probe/`) are gone.

## Loop strength reduction (`-Ov`, the induction pointers)

Found 2026-12-02.  The project's `-O2` includes `-Ov` ("induction variables"); `-O-v` added to the flags turns it off
(`a[ i ]` then compiles to `[eax+4*ecx]`).  Dumping DATA at the first allocator run with and without `-O-v` and
comparing gives one option byte, 0x494426; its one reader is 0x40d5b5, inside 0x40d574.  Everything below the table
was seen in `-S` listings of probe functions compiled with the project's flags (`scripts/test_alloc.py`,
`section_codegen`, keeps eleven of them); the routine was read, not traced.

| address | what |
|---|---|
| 0x494426 | the `-Ov` option byte (1 under `-O2`) |
| 0x49f6cc | the innermost loop's record (0x49f6ac when outside every loop); pushed at 0x40cfc6 for an IR loop node (opcode 0x8f; `+0x18`/`+0x1c` the counter's range, from `+0x40`/`+0x44` of the node), popped at 0x40d39a |
| 0x40d574 | **the address rewriter**: for an address node (opcode 0x19, a list of terms) inside a loop: the gates (in a loop; the loop node's `+2 & 4` clear (set by 0x4085c1, 0x408f10 from labels reached from outside); 0x49441d == 1; 0x494426 set; 0x4944f1 == 0); the base must be a record whose index is below 32 and that the loop does not assign (`[block+0x34] \| [block+0x38]`), not address-taken and not of kind 2/3 when the loop node has `+2 & 3`; each term `v`, `v * k` (opcode 0x22) or `v << k` (0x28) of a record that is invariant or a basic induction variable (not in `+0x38`) adds `k << scale` to that record's coefficient (a 32-entry vector at `[esp+8]`) and leaves the address |
| 0x40d478 | a new induction temporary for (base, coefficient vector, displacement) when the loop's list (`[loop+0xc]`, searched with 0x40e0a8 for the base and a 0x80-byte compare for the vector) has none; new ones go to the head of the list.  It first asks 0x40d424 for an EARLIER loop's temporary (below, "Recycling"); only when there is none does it make a node (0x94 bytes) and a record (0x4230bc) and an entry (0x40de44) |
| 0x40d424 | **the recycler**: returns 0 while the table holds fewer than 32 entries (`cmp [0x49f754],0x20; jl`); otherwise the head of the first non-empty temporary list among the loop's earlier siblings, nearest first, then among those siblings' children, unlinked from it |
| 0x40cf44 / 0x40cfc6 | a loop record (0x20 bytes): `+0` the sibling made before it, `+4` its children (newest first), `+8` the parent, `+0xc` its temporaries (newest first), `+0x10` its basic induction variables, `+0x14` the IR node; pushed as the new head of the parent's `+4` |
| 0x40d388 | the loop's end: pops it; for each temporary of its list (head first) the initialisation (0x40d214) and, per basic induction variable whose coefficient it has, the step (0x40d318) |
| 0x40d510 | rewrites the address to `[temporary + displacement - the temporary's own displacement]` (opcode 0x17) |

**When it fires** (probes; ✓ = a stepping pointer, ✗ = the index stays):

| construct | |
|---|---|
| `for( i = 0; i < n; i++ ) .. a[ i ] ..`, `while( i < n ) { .. a[ i ]; i++; }`, `for( ;; ) { if( i >= n ) break; .. }` | ✓ |
| `do { .. a[ i ]; i++; } while( i < n );` (with or without statements before it) | ✗ `[esi+4*eax]`: **never in a `do` loop** |
| element of 1, 2, 4, 8, 12, 0x1c, 100, 5004 bytes; `a[ i ].field`; `a[ i + 1 ]`; `*( p + i )`; `a[ i ][ j ]` (each loop its own pointer, the inner one reset from the outer's) | ✓ for every size: the step is an `add r,size`, never a multiply |
| counter `unsigned char`, `short`, `int`; stepping by 2 (`add ecx,2; add eax,8`); downward (`dec edx; add eax,-4`, started with `lea eax,[eax+4*edx]`); `i <= n`; a second counter incremented under an `if` (`pilots[ count ]`: `inc count; add eax,4` in the arm) | ✓ |
| the counter also used as a value (`* i`, passed to a call), or after the loop | ✓ (the counter is kept as well) |
| base a parameter, a pointer local, `this`'s member array (`o->v[ i ]`), a global array, a local array (`mov esi,esp`), a member pointer `o->ptr[ i ]` with no call in the loop (hoisted: `mov edx,[eax+4]`) | ✓ |
| `o->ptr[ i ]` with a call in the loop (the base is re-read each pass) | ✗ |
| `&a[ i ]` used as a value (passed to a call, `C *c = &cells[ i ];`) | ✗ `lea eax,[esi+4*ebx]`, or `shl; sub; shl; add` for 0x1c |
| step not a constant (`i += k`), `a[ i * w + 3 ]`, `a[ k ]` with `k = ( y >> 2 ) * 64 + ( x >> 2 )` | ✗ |
| the counter a member (`for( k = 0; k < 8; k++ ) .. v[ k ]` in a member function) | ✗ `[eax+4*edx+4]`, the counter re-read |
| 32 or more other locals used before the loop | ✓ when the base is a parameter or declared before them; ✗ when the base is declared after 32 other records (its entry index is then 32 or more: "Large functions") |

**What it emits**:

- **The counter is never removed** (no test against an end address in any probe): `inc i; add p,k; cmp n,i; jg`.
- **One pointer per base and coefficient**: `p[ i ]` and `p[ i + 1 ]` share one (`[eax]`, `[eax+4]`); two arrays, or
  two element sizes, get one each.  The pointer points at **the first accessed element field** (the displacement of
  the first access is folded into its start: `add eax,24` for `.x` at +0x18, `lea edi,[eax+0x410]`), and later
  accesses are relative to it (`[ebx]`, `[ebx-0x4]`).
- **Initialised in the loop's pre-header**, after the counter's own initialisation and before the guard test (`xor
  ecx,ecx; add eax,24; cmp edx,ecx; jle`); when the base dies there it is stepped in place (no copy: `p` and the
  pointer share EAX); `mov r,offset g`, `lea r,[esp+k]` or `mov r,esp` for a global or local array.
- **Stepped right after each increment of its counter**, in the counter's place: `inc i` then one `add` per pointer
  (the last created first: `d[ i ] = s[ i ]` steps d, then s); a counter incremented in two places gets two `add`s.
  The Pentium scheduler may interleave these with nearby stores (ssCompactCampaignSquadSlots: `add esi,8; inc
  [esp+4]; add eax,4`).
- **Its weight** (`ssm alloc` on probes): an unnamed optimizer temporary counted `1 + 4a` at a loop level (the
  initialisation, and the `a` accesses through it per pass; its `add` is not counted), so its priority is
  `2 (1 + 4a)`; the counter counts `1 + 4 (2 + u)` (initialisation, test, increment, u other uses).  One access and a
  counter used only to count: pointer 10, counter 9: the pointer is ranked first.  Measured: `g( p[ i ] )` pointer 10
  EBX, i 9 ESI; `g2( p[ i ], i )` i 13 EBX, pointer 10 ESI; three fields of `p[ i ]` pointer 26, i 9; two arrays
  10, 10, i 9.  `ssm alloc`'s model column counts `p[ i ]` as uses of `p` and `i` (13 for i where the compiler
  has 9): it knows nothing of the pointer (`live.INDUCTION` models it; measured 2026-12-02 over 93 functions it
  did not change the model's agreement with the compiler's order, 78.3% of named pairs either way, so it is off).  Like any candidate it goes to a stack slot below the cut or when evicted
  (DustManager::updateAndReapEntries: counter `[esp+0x4]`, pointer `[esp+0x8]`, `inc [esp+4]; add [esp+8],4`).

**Telling the compiler's pointer from the programmer's** (`lessons/control-flow.md` has it as a checklist).  A
programmer's `p++` in the body is emitted where it is written: `add eax,4; inc ecx` (before the counter's increment);
`for( ..; i++, p++ )` gives the compiler's order and bytes exactly (only where `int *p = a;` is initialised differs:
before the counter's `xor`).  A pointer compared against an end, a pointer with no counter beside it, a pointer that
lives on after the loop or into the next loop, one stepped in a `do` loop, one whose base is re-read after a call, or one
passed as a value is the programmer's.  Verified: the four the indexed form matched (`readQuotedField`, `inspectRead`,
`updateAndReapEntries`, `ssAddVehicleQuotaAtTier`; and `drawHeaderCell`'s `[ebp-0x20]`, `i` in EDI kept) all keep a
counter, start the pointer after it at the first field read, and step it after `inc`; the three whose pointers are the
programmer's (`ProfileDelegate::onMessage`: `for( const char *c = squad; *c; )`, `GuiPilotSummaryCtrl::load`: `p <
end()` with `[0x764260]*4 + [0x76426c]` re-read each pass, `HudDlgChat::onKeyDown`: one pointer through two `while`
loops) have no counter at all.

### Recycling: one record for two loops' pointers (0x40d424, 2026-12-08)

Read from 0x40d424, 0x40d478, 0x40cf44 and 0x40d388, then traced with `reference/alloc/probes-2026-12-02/lsr.py`
(breakpoints on the loop push 0x40cfc6, the pop 0x40d39a, the request 0x40d478, the recycler's answer 0x40d48f and the
result 0x40d506: every loop, every request with its base, displacement and the table's entry count, and whether a record
was made or taken).

**The rule.**  A loop asks for a temporary per (base, coefficient) the first time it meets an address of that shape
(the counting walk's order: in `a < b` the left operand first, in `a -= b` and `a = b` the right side first, a value
already in the loop's own list is matched there).  Then:

1. **While the table holds fewer than 32 entries** (0x49f754 at the moment of the request; every record of the list
   walk, every global and temporary made so far, at most 127), a NEW record is made: a new entry, a register of its own.
2. **From the 32nd entry on**, the request takes an existing temporary: the head (the newest) of the temporary list of
   the nearest EARLIER sibling loop that still has one, else of the next earlier sibling, ..; failing all of them, the
   same over those siblings' children (one level).  The node is unlinked from the donor and becomes the head of the
   asking loop's list.  **The record is shared**: one entry, one weight (the sum), one register, live in both loops.
3. A loop's temporaries are stepped in list order, head first: the last one asked for (made or taken) is stepped first.

So which loop's pointer shares a record with which is decided by (a) the entry count when each loop asks (the
temporaries made before, every named local, every global the function names), (b) the order each loop asks in (the
spelling of its first statement), (c) the order of the earlier loops.  Nothing about the type or the base matters:
`planet`'s pointer can take `stash`'s or the first loop's `pilots` pointer.

**`SPMainDelegate::loadVehicleDefWithInventory`** (0x005426f0, 112/155).  Loops: L1 (the pilots), L2 (the vehicles,
with L3 and L4 inside), then the quota loops L5 (components), L6 (weapons), L7 (chassis).  The original steps L5 `stash,
counted`, L6 `stash, counted`, L7 `planet, counted, stash`, with {counted3, stash4, stash5} in EDX, {stash3, counted4,
counted5} in EAX and planet5 in EBX (the L1 `pilots` pointer's register).  By the rule only one history gives that:
L5 asks counted then stash and makes two records (count below 32); L6 asks counted then stash with the table at 32 or
more, so it takes L5's two (stash3's record for counted4, counted3's for stash4); L7 asks stash, counted, planet: L6's
head (stash4) for stash5, then counted4 for counted5, then, L6 and L5 being empty, L1's `pilots` pointer for planet5.
Ours (the committed text) reaches 32 entries only inside L7 (L5 asks at 25 and 26, L6 at 28 and 29, L7 at 31: one new
record, then L6's two crossed: stash5 = counted4, counted5 = stash4, planet = L5's), which is the "planet and stash
swapped" no weight changes.  Proved with `lsr.py FILE 0x005426f0 --text ALT --force N` (a locator: opens the gate for
the function's requests made at N entries or more and scores the object):

| text | L6 asks at | real | gate forced at L6 |
|---|---|---|---|
| committed, L5 and L6 written `counted.X[ i ] > stash->X[ i ]` | 28 | 105/155 | 108 (146 layout): the three quota loops the original's; the rest the entry and L1 as now, and the frame 4 short (two records fewer: newPlanet comes inside the cut) |
| the same with `for( Int32 i ..)` in each quota loop | 30 | 85 | 131 (150 layout): the quota loops; left the entry homes and L1 (the pass-13 form below) |
| pass 13's body (`oldPlanet;` + L1's `continue; else if`) with the two compares | 29 | 123 | 110 (149 layout): the quota loops; the frame 4 short |
| the same with `for( Int32 i ..)` in each quota loop | 31 | 88/120 | **MATCH** (155/155, 492 bytes) |

So the original has its own counter in each quota loop (two entries more, each ranked above the cut, where the two
records L6 takes instead of making leave two places: the cut stays where pass 13 has it), both compares with
`counted` first, AND one entry more made before L6 asks (at 31 the gate is shut; the force stands for it) that leaves
the cut where it is (ranked below `newPlanet` with no home, or replacing an entry ranked above, made after L6 asks).
**From source alone**: pass 13's body, both compares `counted` first, `for( Int32 i ..)` in each quota loop and the
weapon loop's value named (`Int32 have = counted.m_weaponQuota[ i ]; if( have > stash->m_weaponQuota[ i ] )
stash->m_weaponQuota[ i ] = have;`: a loop-pass entry, made before everything, that replaces L6's own common
subexpression temporary, made after L6 asks) gives L6 its first request at 32 and the recycling the original's:
**149/155 at 492 bytes**, one hunk: L6's counter and `have` in each other's registers (`have` weighs 10.00, the counter
9: the original's value is the lighter); `alloc --rewrite 'c14@16'` (have below the counter) on it is MATCH.  **And
from source: the value assigned in the compare**, `Int32 have;` before the loop and `if( ( have = counted.m_weaponQuota[
i ] ) > stash->m_weaponQuota[ i ] ) stash->m_weaponQuota[ i ] = have;`: the compare reads the assignment's value, not
`have`, so have weighs 4 + 2.00 (its definition and the store) under the counter's 9, and is still one loop-pass entry:
**MATCH, 155/155** (`ssm try src/game/code/ssSPMainDelegate.cpp 0x005426f0 --variants reference/alloc/probes-2026-12-02/
loadVehicleDefWithInventory.variants.txt`; the file 24 -> 25; `lsr.py` on it: L5 makes two records at 29 and 30, L6
asks at 32 and takes them, L7 takes L6's and L1's).  The same
loops on the committed body (L1 without pass 13's `else if`, whose common subexpression is one entry more) ask at 31:
no recycling in L6 (102/155).  Not found: a value local that weighs less than the counter with the same code (`have`
read only in the compare reloads for the store, 106; named in L5 too swaps L5 as well, 143; in L7 its load moves ahead
of planet's, 146; L7's stash value or planet value named 110), nor another entry made before L6 that leaves the code
(`WeaponArray *array`, `Int32 key`, `Int32 chassis`, `Int32 code` in the vehicle loop: 113..86).  Without the bare
`oldPlanet;` mention (maintainer's ruling) the entry homes stay wrong whatever the loops do.

**What does not move the pairing**: the operand order of a compare once both pointers exist (the compare is emitted
candidate first either way), a value local in the loop that REPLACES an earlier temporary (in L5, `Int32 have =
counted.X[ i ];` is one entry earlier but removes L5's common subexpression, made before L6 asks: L6 still at 31,
measured), the declaration place of the shared counter, a file-scope `static const int` bound (no entry: `lsr1.cpp`
`bound`).  `ssm alloc --source` does not model the gate: its best combinations share the quota counters (one entry
fewer) and lose the recycling (120/155).

Probe (`lsr1.cpp`, `lsr.py reference/alloc/probes-2026-12-02/lsr1.cpp`): `few` (two loops, 6..8 entries) makes four
records; `many` (26 locals first) makes the first loop's two at 29 and 30, the second loop (asking s first, as `s->b[ i ]
< t->b[ i ]`) takes the first loop's newest (s's, asked second there: `t->a[ i ] > s->a[ i ]`) then t's, and a third loop
over a global takes them from the second.

**`Navigation::buildNavigationGrid`** (0x00488224): no reduction on either side.  The clearing loop's `GridCell *c =
&cells[ i ];` is an address used as a value: the original computes `i*7*4 + this + 0x70068` (`shl 3; sub; shl 2; add;
add`) every pass, as ours does; it stores it to `[esp+0x14]`.  The difference is which of `i` (6.55: the loop sits in
`if( terrain )`, 2.02 a use) and `c` (12.60) the colouring sees: ours has `i` at #33 of 64, below the cut, and `c` in
ESI; the original has `i` in ESI and `c` in memory, so there `c` ranks below `i` or below the cut.  A question of the
cut (see "Kept out without the flag"), not of strength reduction.

## Expression folding and instruction selection

Found 2026-12-02 from `-S` listings of one-construct probe functions compiled with the project's flags (`-5 -O2 -a4
-f- -ff -k- ..`: no `-Ox` extras; `-ff` fast floating point, so float casts are dropped).  `x` below is an `int`
parameter that stays live unless the row says it is dead (a dead operand is changed in place).

| construct | code |
|---|---|
| `x * 2`, `x << 1` | `mov r,x; add r,r` (identical) |
| `x + x` | `lea r,[x+x]` |
| `x * 2 + z`, `( x << 1 ) + z` | `lea r,[z+2*x]`; `x + x + z`: `lea r,[x+x]; add r,z` |
| `x * 3`, `* 5`, `* 9` | `lea r,[x+2*x]` / `[x+4*x]` / `[x+8*x]` |
| `x * 4` | `mov; shl r,2` |
| `x * 6`, `* 10`, `* 12`, `* 24`, `* 100`, `* 192`, `* 1000` | a power-of-two shift (`add r,r` for 2) then one `lea` per factor 3, 5, 9: `add; lea*3`; `shl 2; lea*5; lea*5`; `shl 3; lea*5 x3` |
| `x * 7`, `* 28` | `mov t,x; shl x,3; sub x,t` (`; shl 2`): never `imul` for a constant (`imul` only for a variable) |
| `2 * p * 3`, `p * 3 * 2`, `6 * p`, `2 * ( p * 3 )` | all `p * 6`; with `p` a loaded member, `2 * p * 3` takes one scratch register more (`lea ecx,[edx+2*edx]` where the others give `lea edx,..`) |
| `x + 3 + 4`, `3 + x + 4`, `x + 3 + y + 4` | folded: `add 7`; `lea r,[y+x+7]` |
| `( h + 4 ) * 2 + 6`, `2 * h + 14` | `add r,r; add r,14` (the product distributes over the constant) |
| `( ( h + 4 ) << 1 ) + 6` | `add 4; add r,r; add 6`: **a shift does not distribute**: three instructions |
| `h + 4 + h + 4 + 6` | `lea r,[h+h+14]` |
| `x - 1`, `x + -5`, `x + 5`, `a + b` into another register | `lea r,[x-1]`, `lea r,[x-5]`, `lea r,[b+a]` when `x` is a register candidate (a parameter, a named local); **`f() - 1`** (a call's result, a loaded value): `mov r,eax; dec r` |
| `n = f(); i = n - 1;` | `lea ebx,[eax-1]`: the named result is a candidate in EAX (drawHeaderCell's `lea edi,[eax-1]`: `Int32 length = strlen( buf ); for( Int32 i = length - 1; ..`) |
| `x - z` | `mov r,x; sub r,z` (no `lea` for a register difference) |
| `x + z` and `z + x` | `lea [z+x]` against `[x+z]` (register order in the encoding); written twice, `x + z` is computed once (integer CSE), `z + x` beside `x + z` twice |
| `a = b + c` into memory / `a = b; a += c;` | `add ecx,edx; mov [m],ecx` / `mov [m],edx; add [m],ecx` |
| `int a = b + c;` / `int a = b; a += c;` | `lea eax,[edx+ebx]` / `mov eax,ebx; add eax,edx` |
| `index = a * 9; index += c;` / `index = a * 9 + c;` | `lea eax,[eax+8*eax]; add eax,edx` / `..; add edx,eax; mov eax,edx` |
| `x++`, `x += 1`, `x = x + 1` (int member, register, byte member) | identical: `inc` |
| `m->a = m->a + d`, `m->a += d`, `m->a = d + m->a` | identical: `add [m],d` |
| `x -= 1`, `x = -x` on a member | `dec [m]`, `neg [m]` |
| `x += 0` | `add [m],0`: not removed |
| `x / 2` signed / unsigned | `sar 1; jns; adc 0` / `shr 1`; `x / 8`: `test; jns; add 7; sar 3`; `x >> 3`: `sar 3` |
| `x % 8` signed / unsigned | `and 0x80000007; jns; dec; or -8; inc` / `and 7` |
| `x / 10`, `x / 3` | `mov ecx,k; cdq; idiv ecx` (no reciprocal multiply) |
| `x < 1` with x dead after / live | `dec x; jge` / `cmp x,1; jge` |
| `x <= 0`, `x < 0`, `x == 0` | `test x,x; jg` / `jge` / `jne` |
| `x - 1 < 0` | `dec; test; jge`; `--x < 0`: `dec; jns`; `x - z < 0`: `mov; sub; jns`; `x < z`: `cmp` |
| `5 < x`, `y < x` | `cmp x,5; jle`, `cmp x,y` (the compare is commuted: the constant always second) |
| `f() < 1` | `call; dec eax; jge` |

Floating point (`x` a `float` parameter):

| construct | code |
|---|---|
| `x * 0.5f`, `x * 0.5`, `x * 0.5L`; `x / 2.0f`, `x / 4.0`; `double * 0.5` | all `fmul dword [c]`: **a constant is pooled in the narrowest of float, double, long double that holds its value exactly** |
| `x * 0.1f` / `x * 0.1` / `x * 0.1L` | `fmul dword` / `fmul qword` / `fld tbyte [c]; fmul x`: three constants, three widths |
| `x / 180.0f`, `x / 180.0` | `fld tbyte [1/180]; fmul x`: **a division by a constant becomes a long double reciprocal, loaded first** (inexact: 10 bytes) |
| `x * ( 1.0 / 180.0 )` | `fld x; fmul qword [1/180]`: the literal quotient folded in double, then narrowed by the rule above |
| `x * ( 1.0f / k )` (k a variable), `x / k` | `fld 1; fdiv k; fmul x` / `fld x; fdiv k` |
| `x * ( 3.14159f * 2.0f )`, `3.14159f * 2.0f * x` | one constant (`fmul [6.28]`; `fld [6.28]; fmul x`) |
| `x * 3.14159f * 2.0f`, `2.0f * x * 3.14159f`, `x * 3.0 * 2.0` | **not folded**: two `fmul`s in source order (left to right); the pool holds both constants |
| `8.0L / (long double) 3.1415927f` | folded in long double: `4c a3 cd 37 22 83 f9 a2 00 40`, not the `e9 a3 ..` of `2.546479018608091L`; `8.0 / 3.14159265358979` folds to a double |
| `x * 1.0f`, `x + 0.0f`, `x * -1.0f`, `0.0f - x` | kept as written (`fmul [1.0]`, `fadd [0]`, `fmul [-1]`, `fld [0]; fsub x`); only `-x` is `fchs` |
| `x * 2.0f` / `x + x` | `fmul [2.0]` / `fld x; fadd x` |
| `a + b * c`, `b * c + a` | identical: `fld b; fmul c; fadd a` (the product first) |
| `a * i`, `i * a` (i an `int`) | identical: `mov [t],i; fild [t]; fmul a` (the integer first) |
| `( a - b ) * ( a - b )` | computed twice: **no common subexpressions in floating point** |
| `m->f += 1.0f`, `m->f = 1.0f + m->f` / `m->f = m->f + 1.0f` | `fld [1.0]; fadd [f]` / `fld [f]; fadd [1.0]`: **a compound assignment evaluates its right side first** |
| `a < b`, `a < 0.0f`, `a > 1.0f`, `a == b`, `a != 0.0f` | `fld a; fcomp b; fnstsw ax; sahf; setb/seta/sete/setne` (no `ftst`, the constant compared from the pool) |

So the source spelling **shows** in the bytes for: `x + x` against `x * 2`/`x << 1` (operand live); `( h + c ) << 1`
against `( h + c ) * 2`; operand order of `+` between registers (lea encoding) and of `a = b + c` against `a = b; a +=
c`; `x < 1` against `x <= 0` (x dead); `x - 1 < 0` against `x < 1`; a call's result used directly against a named
local (`lea` against `mov; dec`); every float literal whose value is not exact in float (its width); `x / K` against
`x * ( 1.0 / K )`; the association of a float product (`x * a * b` against `x * ( a * b )`); a float compound
assignment against the expanded one; a repeated float subexpression; `x += 0`, `x * 1.0f`.  It **does not show**
for: `x * 2` against `x << 1`; the order of constant factors in an integer product (`2 * p * 3`, `p * 3 * 2`, `p *
6`), except one scratch register when `p` is a load; `x + c1 + c2`; integer `++`, `+= 1`, `= x + 1`; integer `x =
x + d`, `x += d`, `x = d + x`; `a + b * c` against `b * c + a` in float; `a * i` against `i * a`; `0.5` against
`0.5f` and `0.5L` (an exact literal); `x / 2.0f` against `x * 0.5f`.

The base's table index below 32 is its creation index at counting time (values assigned in loops first, then
declaration order): explained under "Large functions" (`lgLsrLate`/`lgLsrEarly`).  Not explained: what the loop node's
`+2 & 3` is.

## The instruction scheduler (`-O-S` turns it off)

Found 2026-12-02.  Dumping DATA at the first allocator run with and without `-O-S` differs in one option byte,
0x49442a (1 under `-O2`); its reader at 0x4081f1 (the end of a function's code generation) calls **0x425fa8**, the
scheduler, once per function.  Everything below was read from the disassembly and then reimplemented in Python
(the research scripts, `sched.py` and friends, were in that session's scratch) and checked against a debugged run that
logged every window the pass sees (a breakpoint at 0x4259e4, at 0x425a3f after decoding: every record, and at 0x425bf1
after scheduling: both costs, the changed flag, the order and every height): **all 883 scheduled windows of
`ssHudMtrRadar.cpp` (1,888 windows, 382 functions) give the compiler's order, both costs and the changed flag exactly**;
applying them to the `-O-S` listing reproduces the scheduled listing of 381 of the 382 functions (onRender: the
listing could not be lined up with the windows by position; every window of it agrees).

| address | what |
|---|---|
| 0x49442a | the option byte (`-O-S` clears it) |
| 0x425fa8 | the driver: walks the function's code buffer (0x4a0914 + offset) beside its annotation stream (0x4b72dc, 24-byte records: labels, branches, fixups) and calls 0x4259e4 on each stretch between two annotations, again and again from where the last call stopped |
| 0x4a0dcc | 1 when EBP is the frame pointer (the driver's third argument): `[ebp+k]` is then frame memory (0x4240dc, 0x424129) |
| 0x4a0dd0 | when set, every memory access is one chain (never seen set) |
| 0x4259e4 | **one window**: decode, build the graph, schedule, keep the new order only if it is cheaper, rewrite the bytes |
| 0x424800 | the decoder: one instruction into a record (opcode tables at 0x4903f8, 0x4917f8, 0x491898, 0x491938); returns 1 for a barrier (`F & 0x4000`), -1 for an instruction it does not know (the window is left alone) |
| 0x4a0dd4 | the records, 0x164 bytes each (below); **never cleared** |
| 0x425298 | the dependence graph and each record's height, built from the last instruction up |
| 0x42567c, 0x4256e8 | the ready list: instructions with no unscheduled predecessor; a newly ready one goes to the FRONT |
| 0x425874 | the choice: the ready instruction with the highest priority (0x42576c), the first in the list on a tie |
| 0x4251c0, 0x4258bc | the pairing model: issue one instruction, count cycles and cost |

**A record**: `+0` R (resources read), `+2` W (written), `+4` F, `+8` cycles, `+9` the x87 result latency, `+0xa` the
bytes, `+0x30`/`+0x38` successors, `+0x34` predecessors, `+0x160` height.  Resources: bits 0-7 EAX ECX EDX EBX ESP EBP
ESI EDI, 0x100 the flags, 0x200 frame memory, 0x400 global memory, 0x800 the x87 unit; 0x1000 (ESP implied: push, pop,
`[esp+k]`, `add esp`) and 0x2000 (a flags reader: jcc, setcc) take part in pairing only.  A memory operand is classed
by its address (0x4240dc..0x4241c5): no base register (an absolute address) 0x400; base ESP, or EBP in an EBP frame,
0x200; any other base or an index 0x600 (both).  F: the low byte the address registers; 0x800 an x87 instruction; 0x4000
a barrier; 0x8000 pairs in the U pipe; 0x10000 in the V pipe.  Seen (`ssHudMtrRadar.cpp`): `mov r,[m]` and `mov [m],r`,
`lea`, `mov r,r`, `mov r,imm`, `xor r,r`, `add/sub/and/cmp r,imm|r`, `inc/dec r`, `push`, `pop` pair in both pipes and
take 1 cycle; `shl/sar r,k` pair in U only; `test r,imm`, `imul`, `movzx`, `setcc`, `cdq` not at all; `inc [m]`,
`add [m],r` pair, 3 cycles; `imul` 10 or 11, `idiv` 46, `movzx`/
`movsx` 4, `fdiv` 39; x87 loads and stores 1 or 2 cycles with a result latency of 2 (fmul, fadd), 3 (fcomp).
**Barriers**: `call` (direct or indirect), `ret`, `jmp`, every `jcc`, an indirect `jmp [table]`, and an x87 instruction
whose operand is an absolute address (`fld [constant]`, `fcomp [constant]`, `fmul qword [constant]`).

**The window** (0x4259e4): from where the last one stopped, decode up to and including the first barrier, the end of
the stretch (the next label or branch annotation), or 255 instructions.  A barrier stays last; nothing moves across it,
a label or a branch.  A window ending in a short `jcc` back into itself is left alone.  So **a call ends a window**:
nothing moves from one side of a call to the other, and the arguments' pushes and loads are scheduled among
themselves only.

**The graph** (0x425298, from the last instruction up; 0x4251dc adds an edge once).  For each register and the flags,
a later reader depends on the nearest earlier writer (RAW), a later writer on the earlier readers since the last write
(WAR), and consecutive writers with no reader between them all precede the next writer that has readers (WAW).  For
each memory class (0x200, 0x400) a write follows every read since the previous write, or that write; reads follow the
previous write and may pass each other.  There is **no alias analysis beyond the classes**: two stores through
different pointers keep their order; a frame store and a global store can swap; a pointer access is ordered with both.
Every x87 instruction is one chain (0x800).  An instruction that touches nothing (R and W 0) precedes the end.
**Heights**: the end (a barrier, or one past the window) is 0; an instruction's is the largest of its successors' (+2
when it writes a register a successor addresses through: an AGI) plus its cycles, plus its cycles again unless it pairs
in both pipes, plus its x87 latency.

**The choice** (0x42576c, compared unsigned):
`((256 * useful / elapsed) << 23) + (height << 8) + successors`.  `useful / elapsed` is how well it issues now in the
pairing model: alone `cycles / cycles`; as the V partner of a waiting U instruction (it pairs in V, reads nothing the U
instruction writes in 0x3eef, writes nothing it writes in 0x38ef) `(both) / (2 * max)`, or `/ 2 * (both - 1)` when the U
instruction writes memory and it reads memory; not pairable `(both) / (its + 2 * U's)`; plus 2 for an AGI against the
last issued writes, plus the cycles it would wait for the x87 result, plus its cycles again when it pairs only in V.
So the first key is "issues without a stall and pairs", the second the critical path, the third the fan-out; on a full
tie the instruction that became ready last (it is at the front of the list) wins.

**Kept or not** (0x425bf1..0x425c3a): the pairing model (0x4258bc) issues the emitted order and the new one and adds
up a cost (twice the cycles a pipe idles); a window is scheduled at all only when it has 2 instructions or more besides
the barrier and the emitted order costs more than 0, and **the new order replaces the emitted one only when it costs
strictly less**.  An order that already pairs well is left exactly as the code generator emitted it.

What this gives, read with the model on the radar file's windows:

- `xor r,r` (writes r and the flags, reads nothing else) is ready as soon as r's last reader is out; with the highest
  efficiency and a height above the stores beside it, it is taken as soon as it pairs: **the zero is hoisted to just
  after the last use of its register** (the radar constructor's `xor eax,eax` 35 instructions up, beside the `fild`).
- `lea r,[b+k]` and `mov r,r` copies move up the same way when their register is free (`lea eax,[ebx+756]` above
  six pushes: pushes write frame memory and read ESP, the `lea` neither).
- `add esp,N` after a call moves down past loads and stores (it writes ESP and the flags only).
- Stores of constants keep their order among themselves (one memory class) but loads and register work interleave.
- x87 instructions never pass each other; integer work fills their latency (`mov esi,ebx` between `fmul` and `fstp`).
- A long chain of `shl/sub/lea` index arithmetic is interleaved with independent loads (the critical path first).

**The state across windows, functions and files.**  The records at 0x4a0dd4 are written by each decode and never
cleared.  A window that does not end in a barrier (it ends at a label, a branch annotation or 255 instructions) has its
end at record n, one past its last instruction, and 0x4251dc reads that record's F (`[rec_n+4]`, the address
registers) for the AGI term: **an instruction of the window that writes a register the stale record n addresses
through gets 2 more height**.  Record n holds whatever the last window of more than n instructions left there: in an
earlier function, or in an earlier file of the same bcc32 run.  Proved on the `SimGui::GuiActiveArray` constructor
(0x004f8490, the first function of `ssActiveArray.cpp`): its tail window (9 instructions, ending at the epilogue's
label) reads record 9, which is 0 when the file is compiled alone; any record 9 addressing through EAX makes `mov eax,ebx`
(the return value) outrank the flag store, and that is the original's order.  Compiled after `ssGuiChatController.cpp`
(its predecessor in `link.order`) **in one bcc32 run**, the constructor matches and no other function of the file
changes.  So the shipped objects were compiled several files to a bcc32 run (a make batch), and a function whose
window ends at a label can depend on the files compiled before it.  `scripts/test_alloc.py` `section_sched` keeps a
two-file probe of it.  Tree-wide: each of the 41 source modules with an open function, compiled after its `link.order`
predecessor in one run against alone, every verdict of the file compared: only this constructor changes (to MATCH),
and nothing gets worse.

**How the tool reproduces it (2026-12-02).**  Not by setting the records: by compiling the file the way the studio did.
`ssm.json`'s `after` lists `game/code/ssActiveArray.cpp` -> `game/code/ssGuiChatController.cpp`, and every compile of
the file (the scan's object, `tu`, `diff`, `try`'s variants, `live`'s `-S`, `alloc`'s debugged runs) is one bcc32 run
of both, the predecessor first, keeping the file's own output (`bcc.chain`, `bcc.command`; "The `after` key"
below).  The records the file's windows read are then whatever the predecessor's last long windows left,
exactly as in the shipped build.  Checked (scripts/test_after.py): compiled after its predecessor the file's object
differs from the one compiled alone in one LEDATA record of `_TEXT` (the constructor's tail) and the LINNUM record that
places those instructions, nothing else; two control pairs (one across directories, so the predecessor's directory is
on the include path) give the object compiled alone byte for byte.  `ssm after FILE PRED` is the evidence for a pair
(at least one function better, none worse).  Tree-wide (scripts/after_all.py, every one of the 559 source modules of
link.order with a `.cpp` before it, against that predecessor; `reference/alloc/sched-probe/after-all.tsv`): only this
constructor changes, in any direction; no matched function depends on being compiled alone.  So the carried state
reaches a function only rarely (a window ending at a label, reading a record index the file's own earlier windows
did not reach, where the extra AGI height changes the choice); which other files the studio's make put in one run
cannot be told from the bytes, since no other pair changes anything.

**The `after` key (`ssm.json`; moved from README.md).** Every file is compiled alone, in a bcc32
run of its own, except those `after` lists: `"after": {"game/code/ssActiveArray.cpp":
"game/code/ssGuiChatController.cpp"}` (paths under `src`) compiles the first in one run after the
second, `bcc32 <flags> code\ssGuiChatController.cpp code\ssActiveArray.cpp`, as the studio's make
batch did, and keeps only the listed file's object (the predecessor's goes to a scratch directory; its
cached object is its own rule's). A chain a -> b -> c runs `bcc32 a b c`; cycles and two files of one
name in a run are refused. Why: bcc32's instruction scheduler never clears its decoded-instruction
records, so a window that does not end in a barrier reads what the previous file left there
("The state across windows, functions and files" above). Every compile of a
listed file goes this way: the scan's, `tu`, `diff`, `try` (a variant after the unmodified predecessor;
no precompiled header for such a file), `live`, `alloc` (the predecessors' allocator runs come first in
its count). The predecessor's directory joins the include path after the file's own, so the file finds
every header where it finds it alone. The cache record names the predecessor and the headers it read;
editing either recompiles the dependent (`scan --quick` then gates it). `ssm tu`/`try` of a predecessor
say which file is compiled after it and is not re-judged there. A pair goes in only on evidence: `ssm
after FILE PRED` judges every function both ways and accepts when one gets better and none worse; `ssm
scan` notes a listed pair that no longer changes anything. Workers do not add pairs.

**Telling emission from scheduling** (the open functions, each window of ours set beside the original's code; the
emitted orders tried are every move of one instruction and every pair of moves, scheduled by the model):

| function | window | what the original implies |
|---|---|---|
| `GuiActiveArray::GuiActiveArray` 0x004f8490 | the tail (9) | the state: record 9 addressing through EAX (the previous file in the run); no emitted order gives it |
| `WeaponArray::processQuery` 0x00497b04 | 12 after the `rep movs` | emitted `add esi,0xd0` (`&slot->image`, in slot's register) before the load of `cq->count`: the right side first; the scheduler leaves both orders alone (cost 4 either way) |
| `Herc::locoTestImage` 0x0049f8fc | 8 at the top | read as emission (`lea eax,[esi+0xbc]` before the store of `groundZ`'s constant); **wrong**: the window ends at the start label of `{ CollisionSurface surface; .. }`, and without that block (MATCH, 0b13641a) the original's window runs on to the call |
| `GuiMisBriefController::buildObjectiveControls` 0x004ff550 | 14 before `resize` | emitted the load of `y` (97 emitted orders do it, all with `y` loaded before `x = 10` is stored) |
| `HudMtrAimReticle::renderAiDebugOverlay` 0x0051ed68 | 4 before a `test` | emitted the store of `at.x` before that of `at.y` (the scheduler keeps either: cost 1) |
| `GuiIRCListBox::onRender` 0x004c6b88 | 15 before a `jne` | only the original's own order, emitted as is, gives it (cost 5: the scheduler keeps it); not two moves from ours |
| `GuiEncyEntry::drawControlBorderBox` 0x00502bac | 19 at the top | read as emission (the original's order costs 0, so "emitted that way"); **wrong**: the window was cut by the start label of the first `{ Point2I from( .. ); Point2I to( .. ); .. }` block; unwrapped (MATCH, 872e3ef4) the window reaches the call and the scheduler gives the original's order |
| `ssRecordPacketEvent` 0x0041b720 | the top | not the scheduler: the original holds the second parameter in ESI (`mov esi,edx .. mov edx,esi`) |

**What the `-O-S` comparison cannot show.**  It compares orders inside the windows ours has; a window cut short by a
label ours has and the original lacks gives the same emitted order with the scheduler on or off in the part that is
cut, so the hunk reads as "emission" (the two rows above).  The check for that is `ssm live FILE NAME --scope`: every
label of our listing that no jump targets (a declaring block's or a for header's edge), its construct, `!` where
the original's order crosses it, and `*` where a window it bounds is in another order (a candidate only: an emitted
order that differs looks the same, as WeaponArray::processQuery's does; compiling the form without the label decides).  `ssm diff --unscheduled` gives the `-O-S`
reading per hunk.

Not explained: the driver's annotation kinds one by one (0x426123's table of 16), and the decoder's tables entry by
entry (the records above were read from the debugged run, not from the tables).

### Scope labels: where a declaration stops the scheduler (2026-12-02)

A block that declares a local is a scope, and **a `for` whose init declares the counter is a block**.  The IR
builder's callbacks (the vtable at 0x49282c) make a scope node at its start (slot 2, **0x40847c**) and at its end
(slot 5, **0x4084cc**), both IR opcode 0xa6; each becomes a label in the code (`@N:` in `-S`, with or without `-v`),
and a label ends a scheduling window (0x425fa8), so **nothing is scheduled across the start or the end of a
declaring block**.  Counted with a breakpoint on every slot of the vtable over `reference/alloc/probes-2026-12-02/scope.cpp`: `C *a = f(); int z = 0;
for( ; z < 9; z++ ) ..` one scope pair (the function's), `for( int z = 0; ..)` two, `{ int z = 0; for( ..) }` two,
`if( a ) { int w = g(); .. }` two, `int w; if( a ) { w = g(); .. }` one.  The start label sits at the block's first
DECLARATION, not at its brace (locoTestImage's `if( !hit ) { nextMovementMode = ..; float savedZ = pos.z; .. }`: the
label follows the first statement's code), and the end label of a `for` header's scope precedes the loop's test, which
is emitted at the bottom with the header's line.  Labels no declaring block of the text explains (`ssm live --scope` lists them so) sit where an
inline that declares is expanded (`buf.push_back( nul )`) or a temporary with a destructor is passed (a `Resource<T>`
by value): seen in listings, not traced in the compiler.  The instructions are the same either way;
only their order around the block's edges can differ: `for( int i = 0; ..)` keeps `xor r,r` (the `i = 0`) after
everything before the loop, `int i; for( i = 0; ..)` lets the scheduler hoist it (the "zero hoisted to just after the
last use of its register" rule) above the stores before it.

Proved both ways:
- `WaitRoomDelegate::load` (0x0053f410, 1011/1012): the original emits `xor ebx,ebx` before the home store of
  `source` (`mov [esp+0x8],eax`).  The emission order is the same in both (store, then `i = 0`: the store belongs to
  the dynamic_cast's statement); ours has the for-scope's label between them.  `int j; for( j = 0; j < 9; j++ )`
  (the counter hoisted out of the header, renamed because the function declares `int i;` later) gives **MATCH**
  (shape kind `forscope`).
- `PlayerManager::destroyObjectArrayOfArrays` (0x0041d00c, MATCH with `for( int i = 0; ..)`): with `int i; for( i =
  0; ..)` the `xor ebx,ebx` is hoisted above `mov BYTE PTR [esi+0x51],0` (50/51).  Over 150 matched functions of
  `src/game/code` with such a loop, hoisting the declaration changes 23 (one or two instructions each, a few more).

The "store of an evicted candidate" is not special: it is the last instruction of its statement and is emitted there;
what follows it moves above it only by the scheduler, inside one window.  Measured on `scope-store.cpp` (a
`dynamic_cast` result stored to its home, then the loop), scheduler on: `for( int i = 0; ..)`: store, label, `xor`;
`int i; for( i = 0; ..)` and `int i = 0; while( i < 9 ) { ..; i++; }` (declared after the store, at the same level):
`xor` hoisted above the store; `int i = 0;` written before the assignment: the `xor` where it is written, before the
lookup's call.

## The three checks of `ssm alloc`

- A matched function, `registerOrReplaceEntry` (0x0041a52c): `i` 14 EDX, `e` 10 EBX, the shared `array` load
  (`<temp>`, 8) EBX, `entry` 4 ESI, `_g_ssComponentEntries` (a global, addr) none, `key` 4 EAX, `@temp7` 2 ECX,
  `manager` 1 none (the spill at entry the lessons describe). Every register is the code's and the original's
  (`scripts/test_alloc.py`).
- `ssRunCallbackOverSetMembers` (`ssSquadCommand.cpp`): `self` has 3 uses (entry 13), `n` 5.01 (entry 4, ESI);
  the original has `n` in EDI. With `(void) self;` twice after `n++` (each mention after the `continue` tests is in
  a conditional arm inside the loop: 2 uses) `self` has 7.01 and comes before `n`: ESI for `self`, EDI for `n`,
  MATCH. `--solve` finds it alone (85 compiles): "self must outrank n: it is 2.00 short".
- `Damage::repair`: above. The flag is 0x20 at `rec+1`, set by the address-of node.

## Running it

`ssm/alloc.py`: `winedbg --gdb --no-start C:\BC5\BIN\bcc32.exe <the project's flags> -S|-c FILE` in a
private prefix (`wine-32`.. in the checkout's scratch), its port read from a pty (winedbg buffers
its stdout otherwise), then `gdb -batch -nx -ex "target remote localhost:PORT" -x script`. The script
counts the allocator's runs at 0x411a60 (one per function; the `-S` writer's proc count at 0x40618e
says which function a run is: the run count is the same in `-c`, where there is no listing), and for
the chosen run prints the table counted (0x411a60), sorted (0x411b43) and coloured (0x419044). With
`--solve`, at 0x411b43 the sorted table's record pointers are permuted (the weight column kept, so it
stays descending) before the indices are given out; the compile finishes and the object is scored.
A `-S` run with dumps takes about 2 s on a toy, 8 s on a 3,000-line file. A run's listings, objects and gdb
scripts live in `alloc[-LANE]/PID/` of the checkout's scratch, its own (two runs at once, in one lane or two,
do not meet); with `--sub`/`--variants`/`--with` every compile of `--solve` is of the variant's copy.

`--solve` on a large table: every single change of a named candidate to any place, a temporary's within four
places, and each out of the colouring, so a table of n live entries gives about n^2 changes (`HudMtrCommand::onRender`:
65 entries, 47 live, 1,043 single changes; `OptionsDelegate::populateDisplayModeLists`: 23 entries, 293), and each
is a whole-file compile under the debugger (about 10 s for a 600-line file, about 2.5 s a compile with four at once).
The old cap of 400 compiles in table order is 15 to 20 minutes, and nothing was printed until the end.
`--solve-budget N` pairs the original's registers first (as `--against`), tries first the changes that move a
candidate whose register differs from the original's or one next to it in priority order, or move another to its
place, stops after N compiles (a quarter left for pairs once a single change has improved the score), and prints
each better change as `best so far` when it is found.  Measured with N = 150 (`scripts/solve_all.py`, two at a
time, beside another job): `playingAnimationsChanged` MATCH in 9 compiles (49 s), `Damage::repair` MATCH in 9 (33 s),
`HudDlgChat::onKeyDown` MATCH in 97 (139 s: no register differs there, so the table order), `populateDisplayModeLists`
173 -> 198 of 229 (`this` must outrank `@temp1` and `canvas` must outrank `this`; 121 compiles, 174 s), `onRender`
196 -> 236 of 390 (`surface` must rank below `font`, found at the 9th compile; 150 compiles, 257 s).
