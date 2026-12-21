# Techniques from other matching projects for the shape sweep

Read on 2026-12-01 for `ssm try --shapes [--climb]` and `scripts/shapes_all.py`. It goes deeper than
`reference/OTHER-PROJECTS.md` and does not repeat what that file already took. Kinds that exist or are
being added (ifchain, earlyret, ternary, structcopy, compound, loopvar, decl, cache, inttype,
multi-declaration hoist, retternary, loopform, emptysize, indexwalk, cacheunsafe, andnest,
asgncond, the `(void) &x;` probe, the graded score and the beam) are not proposed again. Where an
entry extends one of them, it says so.

A mechanism proved on another compiler is a hypothesis on Borland C++ 5.02 until a function here
matches from it. Each kind below should come with a measurement on the sweep before it stays.

**How the site counts were made.** The source of 110 of the 121 DIFF rows of `state/functions.tsv`
(those `ssm outline --json` places in a file under `src/`) was cut out and searched with regular
expressions. The counts are rough (no parser, comments stripped). "fn" is how many of the 110
functions have at least one site, "sites" the total. They are an upper bound for what a careful
generator would accept.

## Ranked table

Sorted by expected value: matches per compile, given how many open functions have a site and how
often the mechanism has closed functions here or in the source project. Kind: A rewrite, B search
method, C scoring or classification, D refusal, E throughput, F Borland fact. "Meaning": yes
(meaning-preserving under the stated precondition), no, or locator (never source; shows where to
look). Effort: S small (a generator of under about 100 lines in `ssm/shapes.py` or one change in
`ssm/trial.py`), M medium, L large.

| # | name | kind | source | sites or effect | effort | meaning |
|---|---|---|---|---|---|---|
| 1 | onceuse: inline a local read once; and the reverse, name a call result used once | A | permuter `perm_expand_expr`/`perm_temp_for_expr`; racers #700/#691; isle #1744; lessons/registers.md "Locals that should not exist" | 59 fn, 142 locals read once after their initialiser | S | yes |
| 2 | swapstmt: swap two adjacent independent statements | A | boktai fork `perm_swap_stmts`; snowboardkids "statement order across independent sibling assignments"; lsw1 `order_search.py` | 68 fn, 560 adjacent simple-statement pairs | S | yes |
| 3 | lazy enumerated search: (state, kind) pairs in learned order, compile in chunks, stop at the first MATCH | B | boktai `translate.py --lazy`, notes/depin-search-2026-10-23 | 1.9x matches per CPU-hour there; one-edit matches 17-20 s -> 4 s | M | - |
| 4 | register-occupancy slope: score a variant by how many named values sit in the original's register | C | boktai residual/gap idea; computed here from `ssm live --against` | gives a gradient where bytes do not move | M | - |
| 5 | keep neutral steps: random walks of geometric length from the base, a variant's score cached by its text | B | permuter `keep_prob` 0.6, `_score_for_source` | crosses plateaus a greedy climb stops on | S | - |
| 6 | splitasgn: `x = a op b;` <-> `x = a; x op= b;` | A | permuter `perm_split_assignment`; AlienArcade; lessons/control-flow.md (`index = a * 9; index += choice;`) | 42 fn, 193 forward; 6 fn, 15 reverse | S | yes |
| 7 | commute: operand order of `==`, `!=`, `<`..`>=` (mirrored) and of `+ * & | ^` | A | permuter `perm_commutative`; zbtools; lessons (compare swap rules, factor order) | 42 fn, 152 compares; 40 fn, 191 sums/products | S | yes |
| 8 | wibo instead of wine for bcc32 | E | decompals/wibo; issues #106/#107 (bcc32 5.2 ran after `GlobalMemoryStatus` was added); scarface #84 | 0.4 s per cl.exe compile there; process start under wine is most of our second | M | - |
| 9 | no debug twin for variants | E | ssm's own `bcc.compile_pair`; a variant's boundaries come from the base | about half the bcc32 processes per variant | S | - |
| 10 | chainasgn: `a = k; b = k;` <-> `a = b = k;` | A | permuter `perm_chain_assignment`, `perm_long_chain_assignment`; AlienArcade; BORLAND.md (`a = b = c = 0`) | 30 fn, 67 adjacent pairs; 5 fn, 8 chains to split | S | yes |
| 11 | splitvar / mergevar: one reused local -> two; two locals with disjoint lives -> one | A | boktai `perm_split_var`, permuter `perm_remove_var`; AlienArcade; lessons "One variable or two" | 68 fn have a local assigned twice or more | M | yes, with the lifetime check |
| 12 | movetouse: move `x = e;` down to just before its first use or up to just after what it reads | A | boktai `perm_move_to_use` | about the same sites as swapstmt, at distance | S | yes |
| 13 | focus: generate sites only in and before the first differing statement | B | boktai `--focus auto`; lessons (allocation carries forward from the earliest differing arm) | fewer compiles per climb step | M | - |
| 14 | callternary: `f( a, c ? x : y );` <-> `if( c ) f( a, x ); else f( a, y );` | A | NFSHS technique 7; AlienArcade tail merging; lessons (`m_array->getBitmap( focus ? .. : .. )`) | 20 fn, 60 forward; 10 fn, 22 reverse | S | yes |
| 15 | retvar: several returns <-> one result variable and one return | A | lemiur levers 6 "result carriers"; zbtools `compareEntries`; NFSHS technique 11; racers #691 | 28 fn with two or more value returns | M | yes |
| 16 | elsereturn: `if( c ) return a; return b;` <-> `if( c ) return a; else return b;` | A | AlienArcade "Reading jump shapes"; lessons/control-flow.md (`HudMapView::getCurrentOrderType`) | 2 fn, 11 sites by regex (more with braces) | S | yes |
| 17 | minimise the winning chain: drop each climb step in turn, keep only load-bearing ones | B | boktai `pinfarm.py apply`; snowboardkids "verify a fake is load-bearing" | shorter, more natural diffs to review | S | - |
| 18 | effective-match classifier: renaming, operand swap, reorder only | C | isledecomp/reccmp `compare/asm/fixes.py`, `swap.py`; agluszak/reccmp verifier | triage and a beam key | M | - |
| 19 | computations classifier: allocation only / frame layout / needs a look | C | zbtools `near_misses.py` | finds wrong logic among "register" functions | S | - |
| 20 | shape distance: count differing instructions with registers masked; triage allocation-only first | C | boktai notes 2026-10-23 (25% of shape-0 functions matched against 6%) | ordering for `shapes_all.py` | S | - |
| 21 | paramcopy: `T x = param;` never written -> use the parameter; and the reverse | A | boktai `perm_param_copy` ("the most common pin"); lessons/registers.md | 4 fn, 5 sites | S | yes |
| 22 | derefhoist: `( *list )[ i ]` -> a named reference or pointer to `*list` | A | NFSHS "hoist `*ptr` into its own pseudo" (the winning permuter mutation) | 12 fn, 61 sites | S | yes |
| 23 | scopeblock: move a declaration into the innermost block that holds all its uses | A | AlienArcade, zbtools "block scope decides sharing"; permuter `perm_reorder_decls` targets | not counted (needs the parser) | M | yes |
| 24 | constlocal: a literal used twice or more held in a `const` local | A | boktai `perm_const_var`; NFSHS technique 12; lessons (`float t = 20.0f; x -= t;`) | 61 fn, 240 repeated literals | M | yes |
| 25 | inlineapply: replace written-out code by an inline from the headers whose body it is | A | lemiur levers 3; lessons/inlines.md; boktai edits inline helpers too | many; lesson 2 and (f) of AGENTS.md | L | yes |
| 26 | reversecond: swap the arms of an `if`/`else` or `?:` with the condition negated | A | permuter `perm_reverse_cond`; NFSHS technique 6; lemiur "guard polarity" | 59 fn, 271 `else`; 37 fn, 116 `?:` | S | yes |
| 27 | caseblock: `case K: { ...; } break;` <-> `case K: { ...; break; }` | A | AlienArcade `switch` (two jumps against one) | 17 fn, 93 braced arms | S | yes |
| 28 | tailjoin: `if( c ) { A; X; } else { B; X; }` <-> `if( c ) { A; } else { B; } X;` | A | borland-reborn CROSSJMP.C, FINDINGS.md; AlienArcade; lemiur levers 5 | 1 fn by regex; the parser will find more | M | yes |
| 29 | precompiled headers for variant compiles | E | boktai fork server (declarations parsed once); bcc32 `-H` | unmeasured; headers dominate a variant's compile | M | - |
| 30 | do not repeat an exhausted scope: remember (function text hash, kinds version) -> result | B | romdev `repeatSearch`, `plan` cooldown | saves a whole re-sweep of unchanged functions | S | - |
| 31 | dedupe by compiled code before scoring and before expanding | E/B | permuter (objdump hash), boktai `seen_code` | many variants give one object | S | - |
| 32 | budgets in counts, triage by distance | B | boktai `--fast`: skip > 64 halfwords off, 5,000 compiles, 2 steps x beam 2 | stable under load | S | - |
| 33 | learned kind order from sweep logs | B | boktai `LEARNED_ORDER` | order of trying kinds | S | - |
| 34 | seed from the simpler base, several bases | B | NFSHS "seed from the simpler base"; boktai unpinned drafts | climbs out of a probe-shaped minimum | S | - |
| 35 | reduced translation unit for variant compiles | E | boktai `chunk.py` (negative when the region is cut out; positive in place) | fewer lines per compile | M | - |
| 36 | inequality: `x < k` <-> `x <= k - 1` and kin, integer literals only | A | permuter `perm_inequalities`; zbtools (`c < 1`, `c <= 0` differ) | 32 fn, 223 sites | S | yes |
| 37 | expandpartial: replace some, not all, uses of a local by its initialiser | A | permuter `perm_expand_expr` (subranges) | extends cache/onceuse | S | yes, straight-line only |
| 38 | corpus retrieval: matched functions' source lines by register-masked instruction n-grams | C | boktai `bigcode.py` | 30% of differing windows found in clean code there; trial matched none | L | - |
| 39 | returnbreak: add or drop a dead `break;` after `return` in a `case` | A | AlienArcade (`return 0; break;`); lessons (break after last case) | 3 fn, 5 sites; every arm ending in return | S | yes |
| 40 | boolset: `b = false; if( c ) b = true;` <-> `bool b = c;` | A | racers #700 (`haveSound`) | 3 fn, 3 sites | S | yes |
| 41 | addrindex: `&p[ i ]` <-> `p + i`; `p = &p[ i ]` <-> `p += i` | A | permuter `perm_struct_ref`; AlienArcade | 13 fn, 30 sites | S | yes |
| 42 | preinc: `x++; if( x > n )` <-> `if( ++x > n )` | A | zbtools (in OTHER-PROJECTS as a fact, not a kind) | 1 fn | S | yes |
| 43 | incdec spellings: `x++;` / `++x;` / `x += 1;` | A | permuter `perm_add_sub`, `perm_compound_assignment` | 26 fn, 99 statements | S | yes |
| 44 | negate: `x = -x;` <-> `x *= -1;` | A | zbtools; snowboardkids | 2 fn, 3 sites | S | yes |
| 45 | demorgan: `!( a && b )` <-> `!a || !b` | A | permuter `perm_condition` family; AlienArcade | 3 fn, 4 sites (ifchain's `spell` may already cover) | S | yes |
| 46 | condzero: `if( p )` <-> `if( p != NULL )`, `if( !n )` <-> `if( n == 0 )` | A | permuter `perm_condition`; racers #700 | 73 fn, 500 sites; probably byte-identical on Borland | S | yes |
| 47 | structref spellings: `( *p ).x`, `p[ 0 ].x`, `p->x` | A | permuter `perm_struct_ref` | rare in this tree | S | yes |
| 48 | jump-table check: case-to-arm mapping compared before scoring | C | lemiur wall-identifier; zbtools `match` (self-relative addresses) | guards against a near-perfect wrong switch | S | - |
| 49 | Metropolis acceptance of worse states | B | boktai notes (idea 3, not built); STOKE | speculative | S | - |
| 50 | junk-pass list as refusals | D | thug-decomp #420 `CLEAN_WEIGHTS`; boktai `UNSAFE_PASSES`; lemiur rules.md F | keeps the sweep's output reviewable | S | - |
| 51 | stale-capture refusal | D | snowboardkids; tenchu `docs/permuter.md`; boktai A4FC | cacheunsafe should cover; check | S | - |
| 52 | call-order wrapper (arguments through a reordering inline) | A | boktai `perm_call_order` | locator: shows argument order matters | M | locator |
| 53 | empty block forms: `do { } while( 0 )`, `if( 1 ) { }`, `{ }` | A | permuter `perm_ins_block`, `perm_empty_stmt` | locator for a missing scope or macro | S | locator |
| 54 | `*&x` | A | boktai `perm_addr_deref` | the `(void) &x;` probe's twin | S | locator |
| 55 | reset a constant local inside a loop | A | boktai `perm_reset_const` | a dead store | S | no |
| 56 | literal address of a global | A | boktai `perm_literal_address` | not applicable to a relocated PE | - | no |
| 57 | redundant parentheses | A | racers #700/#691 (MSVC 6 schedules differently) | Borland builds the same tree; one test to confirm | S | yes |
| 58 | count a loop down instead of up | A | isle #1817; racers #700 | changes iteration order | - | no |
| 59 | type, cast and literal randomisation | A | permuter `perm_randomize_*_type`, `perm_cast_simple`, `perm_float_literal` | only through inttype's known alternatives | - | no |
| 60 | parallelism and nice | E | romdev (two workers: 30% less wall time); boktai (`nice -n 10`, four workers on 16 GB) | already 4 slots | - | - |
| 61 | cross-jumping runs after register allocation | F | borland-reborn CROSSJMP.C | explains tailjoin and elsereturn | - | - |
| 62 | 16- and 32-bit Borland shapes not in BORLAND.md | F | zbtools, AlienArcade, borland-reborn | each a lesson to test | - | - |

Low-value rows, one reason each: 36 (Borland may canonicalise `<= k - 1`; cheap to test once), 39
to 47 (few sites or likely byte-identical; worth one measurement each and dropping if inert), 48
(our MATCH already checks relocated operands into the function), 49 (no project has shown it
pays), 52 to 59 (locators or not meaning-preserving; never source here), 60 (done), 61/62 (facts,
not sweep code).

## A. Rewrite kinds

Each kind: before -> after in this tree's style, precondition, how a token-level parser finds the
site, the source, and the count. "Pure" below means `shapes.pure()` holds (no call, no `++`/`--`,
no assignment). "Writes between" means `Gen._writes()` finds no store to an operand, no store
through memory when the expression reads memory, and no call when it reads memory.

### A1. onceuse (rank 1)

    UInt32 r = random.getInt();                ->    if( random.getInt() % 3 == 0 )
    if( r % 3 == 0 )

    Int32 key = list[ i ].key;                 ->    f( list[ i ].key, x );
    f( key, x );

Precondition: a declaration with one declarator and an initialiser, not a class type (a class
temporary changes construction), not a reference, not an array; the name is mentioned
exactly once after the declaration; between the declaration and the use there are no writes to the
initialiser's operands (writes between); if the initialiser is not pure, nothing with a side
effect may sit between the two (no statement at all in between, and within the using statement
the initialiser must be evaluated where the name was: refuse when the using expression contains a
call evaluated before the name's position, a `&&`, `||` or `?:` before it, or the use sits in a
loop body that the declaration is outside of). The using statement may not be the declaration of
another local whose type differs from the initialiser's (an implicit conversion would move).

Reverse (name a value): an argument of a call, or the operand of a comparison, that is itself a
call or member chain, becomes a local declared on the line before: `T x = e;`. T must be known
(`fn.type_of`); refuse when the statement is a loop or `if` condition whose expression is
evaluated more than once (the `while` test), or when `e` sits right of `&&`, `||` or `?:`.

Site: `fn.decls()` with init, `fn.mentions(name)` count 2 (definition plus one). The existing
`cache` kind handles only pointer and reference locals with 2 or 3 uses; this is the scalar and
one-use case. Source: permuter `src/randomizer.py` `perm_expand_expr` (lines 822-898,
`PROB_EXPAND_REPLACE_ALL` 0.3) and `perm_temp_for_expr` (613-820, the assignment placed nearer the
use with probability 1/distance); racers #700 and #691 ("IDA-style staged locals replaced with
direct expressions"; `RaceSession`, `CarPartCarousel::Destroy`: "no result local"); isle #1744
(`GetBuildMovieId` moved into the argument list gave 100%). Here: the first five entries of
lessons/registers.md "Locals that should not exist" and three of "Locals that should". Count: 59
of 110 DIFF functions, 142 locals.

### A2. swapstmt (rank 2)

    pos.x = base.x;                            ->    flags |= Moved;
    flags |= Moved;                                  pos.x = base.x;

Precondition, from boktai's `perm_swap_stmts` (patch lines 818-846): two adjacent statements of
one block, neither a declaration, label, `case`, `return`, `break`, `continue` or `goto`, neither
containing one; the names one writes are not read or written by the other; at most one of them
touches memory with a write (a store through `->`, `[]`, `*` or to a global, or a call), and if one
writes memory the other does not read it. In C++ a member store `m_x = ..` is a memory write. A
declaration may move down past a statement that does not mention it (that is the existing `decl`
kind's job when it moves to the top; here it is one step).

Site: consecutive `simple` nodes in `blk.kids`. Use `idents()` for read sets; the written name is
the left side of a top-level `=`/`op=` or the operand of `++`/`--`. Calls: an identifier before `(`
that is not a keyword; treat every call as reading and writing memory. Generate all adjacent pairs;
at depth 2, also any pair within a run of mutually independent statements (lsw1's
`order_search.py` permutes a marked run exhaustively up to 7! = 5,040; snowboardkids measured
24 orders of four independent assignments: 271 to 397 of 422 words differing, while 65 declaration
orders and 183 layouts changed nothing). Count: 68 of 110 functions, 560 adjacent pairs of simple
statements (before the independence check). This is `ssm try --permute` made automatic.

### A3. splitasgn (rank 6)

    index = row * 9 + choice;                  ->    index = row * 9;
                                                     index += choice;
    x = t[ i ] << 8;                           ->    x = t[ i ];
                                                     x <<= 8;

And the reverse (two statements -> one). Precondition: the left side is a local or parameter
whose address is not taken (`&x` nowhere), of the type of the split-off operand (`fn.type_of` of
`a` equal to the declared type of `x`, both integer or both `float`: `Int32 x = f * 2.0f` cannot
split); `x` does not appear in the remaining operand (`b`); the operator is the top-level operator
of the right side (`top_ops`), one of `+ - * / % << >> & | ^`, and for `-`, `/`, `%`, `<<`, `>>`
only the left operand may be split off. With mixed precedence (`a * b + c`) split at the
lowest-precedence operator. Reverse: `x = a; x op= b;` adjacent, `x` not in `b`.

Source: permuter `perm_split_assignment` (randomizer.py 2031-2093; picks any binop in the tree and
either side, both checked by `same_type`); AlienArcade MATCHING.md "Expressions" (`v =
g_anR5Count[i] + n` against `v = g_anR5Count[i]; v += n;` moved which variable got SI; `x = t[i] <<
8` against `x = t[i]; x <<= 8`); here lessons/control-flow.md "A swapped `cmp` and `add` order ->
two statements: `index = a * 9; index += choice;`" (HudMtrCommand::handleCommandMenuTarget).
Count: 42 functions, 193 forward sites; 6 functions, 15 reverse sites.

### A4. commute (rank 7)

    if( exclude != i )                         ->    if( i != exclude )
    if( dist < range )                         ->    if( range > dist )
    pad * 3 * 2 + x                            ->    x + pad * 3 * 2
    a & mask                                   ->    mask & a

Precondition: both operands pure, or only one contains a call (C++ leaves the order unspecified,
but Borland evaluates as written, so two calls must keep their order: refuse when both sides call).
Relational operators are mirrored (`<` <-> `>`, `<=` <-> `>=`). For `+` and `*` on floats the
order changes the FPU operand order and can change rounding only through reassociation, which this
does not do (one operator's two operands). For a chain `a + b + c` offer each adjacent swap at the
top level, not reassociation (`( a + b ) + c` -> `a + ( c + b )` changes the tree).

Site: any binary operator from `top_ops()` at statement or condition level, and recursively in
parenthesised subexpressions. Source: permuter `perm_commutative` (randomizer.py 1205-1225:
`+ * | & ^ < > <= >= == !=`); zbtools bcc32-quirks.md ("a comparison's operand order follows the
source ... between two register variables BCC32 puts the right operand first"); here lessons
`manager-compare-swap` rules, "the factors in another order: `pad * 3 * 2 + x`", "`x = a + x`
against `x += a`", and the clamp operand order (Flyer::computeGroundSlope, MATCH). The two rules
in `lessons/rules.tsv` are this kind for one expression; the kind generalises them. Count: 42
functions with 152 comparisons between two names, 40 functions with 191 sums or products of
names.

### A5. chainasgn (rank 10)

    m_left = 0;                                ->    m_left = m_right = 0;
    m_right = 0;

    a = b = 0;                                 ->    b = 0;
                                                     a = 0;

Precondition: two assignments of the same pure right side, adjacent or separated only by
statements that neither read nor write either destination nor change the right side (permuter
allows up to 4 statements apart, `perm_chain_assignment` randomizer.py 2166-2214, without that
check: add it); both destinations of one type (`a = b = k` assigns `a` from `b`'s converted value:
an `UInt8 b` truncates); the destination written first in the chain (`b`, innermost) does not alias
the other. Both orders: `a = b = k` and `b = a = k`. Three or more: `perm_long_chain_assignment`
(2217-2279). Source also: AlienArcade (`a = b = 0;` stores `b` first through AX; "`SetSpriteMove`
needs the separate stores"; `s = g = f();` stores `g` first); zbtools ("a structure copied through
its address is the second half of a chained assignment"); BORLAND.md ("stores of one register to
several places: `a = b = c = 0`"). Count: 30 functions with 67 adjacent pairs of one value; 5
functions with 8 chains to split.

### A6. splitvar / mergevar (rank 11)

    Weapon *w = first();                       ->    Weapon *w = first();
    use( w );                                        use( w );
    w = second();                                    Weapon *peer = second();
    use2( w );                                       use2( peer );

Precondition (boktai `perm_split_var`, patch 571-681): `x` a scalar or pointer local, not
address-taken, assigned at least twice; split at an assignment `x = e;` in block B up to the next
assignment `x = ..` in the same block (the new name replaces every mention in between and in that
next assignment's right side); no jump, `case` or label in the range; if there is no later
assignment in the block, the range runs to the block's end and every later mention of `x` must be
inside it, and no `goto` may jump back. The new variable's name: the project's naming, not `x_2`:
reuse a name the function already lacks (`peer`, `next`) or derive from the right side's callee.
Mergevar (permuter `perm_remove_var`, 2577-2660, which merges at random and is unsafe): two locals
of one type whose live ranges do not overlap (the last mention of one precedes the first mention
of the other, both in straight-line code of one block or sibling blocks) become one, declared at
the earlier one's place. Source also: AlienArcade "one local reused for two purposes adds up both
sets of uses" (`ParamTextProc`); lessons/registers.md "One variable or two" (both directions
proved here). Count: 68 functions have a local assigned two or more times.

Two loop counters (`samereg`, 2026-12-09). First-and-last-line overlap misses one case: two bare
function-scope counters whose loops interleave.

    Int32 i;                                   ->    Int32 i;
    int k;                                           for( i = 0; i < defs->size(); i++ ) ..
    for( k = 0; k < defs->size(); k++ ) ..           for( i = 0; i < count; i++ ) ..
    for( i = 0; i < count; i++ ) ..                  for( i = 0; i < comps->size(); i++ ) ..
    for( k = 0; k < comps->size(); k++ ) ..

Precondition: both declared without an initialiser, one type (Int32/int/long alike), no address
taken; every mention of each lies in a loop that sets it on entry (its for-init `x = e`, e not
reading x, or `x = e;` as the statement right before a while/do, which then starts the loop's
span); no span of one meets a span of the other (one loop nested in a loop of the other is
refused). Inside its span a counter holds nothing from before, and outside every span it is never
read, so the two are one variable however the loops interleave. The first declared keeps its name
and declaration; the other's declaration goes. ESCSDelegate::onConnectionAccepted (k, i, k, i, i,
i) went 547 -> 689 of 689 this way; `alloc --cut` lists such pairs (`counters of loops apart`)
first when the colouring gives both one register and the verdict is one entry fewer. Put in
samereg, not sharedcounter: these are the function's bare counters, not loops' own declarations,
and the pair is `--cut`'s. The reverse is splitcounter's: `T i;` counting loops apart as `T i; T
k;` (k declared after i), k counting one loop after the first, a run to the last, or two loops
(pairs while there are at most six loops).

### A7. movetouse (rank 12)

    T *obj = list->first;                      ->    count = 0;
    count = 0;                                       T *obj = list->first;
    obj->touch();                                    obj->touch();

Precondition (boktai `perm_move_to_use`, patch 509-568): an assignment `x = e;` to a local whose
address is not taken; moved down to just before the first statement that mentions `x`, or up to
just after the last statement that writes something `e` reads; the statements passed over must not
be labels, `case`, jumps, must not mention `x`, must not write what `e` reads, and when `e` reads
memory or calls, must not write memory; when `e` has a side effect, must not read memory. This
generalises `decl` (which moves declarations to the top and back) to plain assignments and to the
nearest legal place. Source comment: "lifetime is the divisor in both allocators' priority" (gcc);
for Borland the weight is mention count times loop depth, so the effect is on live range across
calls (callee-saved or not) and on order of first use (ties).

### A8. callternary (rank 14)

    m_array->getBitmap( focus ? hi : lo );     <->   if( focus )
                                                         m_array->getBitmap( hi );
                                                     else
                                                         m_array->getBitmap( lo );

Precondition: the call is a whole expression statement (or the right side of an assignment to a
pure destination: `x = f( c ? a : b );` <-> `if( c ) x = f( a ); else x = f( b );`); every other
argument and the receiver are pure (they are evaluated once in either form, but their order
relative to `c` changes); the ternary is a top-level argument. Reverse: an `if`/`else` whose two
arms are single calls to the same callee with the same receiver, differing in exactly one argument.
Source: NFSHS METHODOLOGY.md technique 7 ("two calls collapsed into one with a conditional arg:
write it as the explicit branch; gcc cross-jumps the two calls into one"); AlienArcade "Identical
branch tails are merged" (`GetDeviceCaps` in each arm against a ternary: the then-branch jumps into
the else-branch's shared call); here lessons/registers.md `GuiButton::drawCheckBoxBitmap` (the
choice as one `?:` in the argument). Borland 5.02 cross-jumps (F1), so the two forms give different
code. Count: 20 functions, 60 ternaries inside call arguments; 10 functions, 22 if/else pairs
calling one callee.

### A9. retvar (rank 15)

    if( !obj )                                 <->   Int32 result = 0;
        return 0;                                    if( obj )
    return obj->count;                                   result = obj->count;
                                                     return result;

Precondition: every `return` in the function returns a value of one type; turning N returns into
one needs the returns to be at the end of if-arms whose rest of the function is skipped (the
earlyret machinery knows this shape); the reverse turns `T result = k; if( c ) result = e; return
result;` (result written only there) into `if( c ) return e; return k;`. Name: `result` only if
the function lacks it, else the studio's own (`ret`, `found`). Source: lemiur levers.md 6 "Result
carriers: a state/result carrier with one shared exit differs from duplicated returns"; zbtools
`decomp/resourcefile.cpp` ("the original keeps `order` in ecx to a single exit ... BCC32 4.5
returns from each branch in eax"); NFSHS technique 11 (`tmp = 0; if( c ) tmp = X; return tmp;` ->
early return); racers #691 (`CarPartCarousel::Destroy`: no result local). Count: 28 functions with
two or more value returns.

### A10. elsereturn (rank 16)

    if( c )                                    <->   if( c )
        return 0;                                        return 0;
    return 1;                                        else
                                                         return 1;

Also `if( c ) { ...; return x; } rest` <-> `if( c ) { ...; return x; } else { rest }` when rest
is the function's tail. Precondition: none beyond the shape (the `else` after a returning arm is
dead structure). Source: AlienArcade "Reading jump shapes" (`return x;` then unreachable `break;`
or `else` gives two `jmp`s; `GetGamePalette`); here lessons/control-flow.md ("the inner return pair
is `if( c ) return 0; else return 1;`: the explicit else drops what the compiler knows of registers
at the join", HudMapView::getCurrentOrderType). Check `earlyret`'s `ret_pair` first: it may
already produce one direction. Count: 2 functions, 11 sites without braces; braced forms not
counted.

### A11. paramcopy (rank 21)

    void Foo::bar( Int32 count )               ->    void Foo::bar( Int32 count )
    {                                                {
        Int32 n = count;                                 while( count-- > 0 ) ...
        while( n-- > 0 ) ...

Precondition (boktai `perm_param_copy`, patch 873-906): `T x = p;` where `p` is a parameter,
neither `x` nor `p` written anywhere else (count assignments, `++`, `--`, `&`); replace every use of
`x` by `p` and drop the declaration, or only a prefix or suffix of the uses. Reverse: a parameter
read at least twice gets a copy, declared first. If `x` is written but `p` is not, replacing is
still correct when `p` is never read after the declaration (the parameter takes over). Source
note: "the most common pin in the Boktai 3 depins only kept such a copy in the register the
original code gave the parameter itself". Here lessons/registers.md ("A new local for a derived
value where the original reuses the parameter's slot -> reuse the parameter"). Count: 4 functions,
5 sites (the reverse applies to most functions with parameters).

### A12. derefhoist (rank 22)

    for( Int32 i = 0; i < n; i++ )             ->    Vector<T *> &items = *list;
        ( *list )[ i ]->update();                    for( Int32 i = 0; i < n; i++ )
                                                         items[ i ]->update();

Precondition: `list` not written between the new declaration and the last use; `*list` is an
lvalue of known type (reference) or a pointer field (`T *rows = *table;`). Reverse: a reference or
pointer local initialised from `*p` used only as `x[ .. ]` -> `( *p )[ .. ]` (the cache kind may
cover the pointer case). Source: NFSHS METHODOLOGY.md "WINNING MUTATION CLASS — hoist `*ptr`
into its own pseudo ... `T *p2 = *scriptData;` and routing the table reads through `p2[i]`";
the RestartAICar win ("`T *new_var = carObj;` and route ONE store through it") is the same family
but a locator (an alias used for one field is not natural). Here lessons/registers.md
`Vehicle::findRegionNode` and `ESShapeInstance::loadSkinMaterials` show both directions. Count: 12
functions, 61 `( *p )[` or `( *p ).` sites.

### A13. scopeblock (rank 23)

    Int32 i;                                   ->    if( list )
    if( list )                                       {
    {                                                    Int32 i;
        for( i = 0; ...                                  for( i = 0; ...

Precondition: every mention of the local lies inside one nested block (or inside one `case` arm
that already has braces); the declaration has no initialiser with side effects, or it moves with
its initialiser as the block's first statement and nothing in between writes what it reads. Also
the reverse (hoist a block's declaration to the enclosing block, refusing name clashes). Do not
create a new `{ }` block: that is the empty-block locator. Source: permuter `perm_reorder_decls`
(1479-1545: targets block starts, refuses moves past the next use); AlienArcade ("declared inside
the `if` block that holds the loop they live in registers", `TickRound5`; `RECT rc` declared in the
enclosing loop body, `TickScene`); zbtools "Block scope decides sharing" (in OTHER-PROJECTS as a
fact; here as a kind). Count: needs the parser (`fn.decls()` against the blocks of all mentions).

### A14. constlocal (rank 24)

    x -= 20.0f;                                ->    const float step = 20.0f;
    y -= 20.0f;                                      x -= step;
                                                     y -= step;

Precondition: the same literal of one type at two or more places, or once where the original
loads it from a stack slot (`mov [esp+N],imm` just before the use: lessons "a local initialised by
the literal, not a constant: `float t = 20.0f; x -= t;`", Tank::processCollisionImpacts). Forms:
declared at the top, just before the first use, or inside the expression (boktai's mode 2, `f( x,
zero = 0 )`, is an assignment inside an argument: do not generate). Name: never `k`/`tmp`; derive
from the use (`step`, `limit`) or leave the kind as a locator and let the worker name it. Source:
boktai `perm_const_var` (patch 684-743: `-256 <= v <= 0xFFFF`, a random integer type, three
placements; matched `Kuro_Create` unattended); NFSHS technique 12 ("reuse the existing named const
var in the compare: `if (x == one)`"). Count: 61 functions, 240 literals used twice or more (most
of them inert; restrict to float literals and to literals in a loop).

### A15. inlineapply (rank 25)

    Point3F d = b - a;                         ->    float dist = m_dist( a, b );
    float dist = sqrt( d.x * d.x + d.y * d.y
                       + d.z * d.z );

Precondition: an inline function (header, `inline` or defined in the class) whose body is a single
`return expr;` (or a single statement) over its parameters; the site's text matches that
expression with parameters bound to pure argument expressions (token-level unification, each
parameter bound consistently); types agree (`fn.type_of`). Generate the call in place of the
matched text. The reverse (expand an inline) is not wanted. Source: lemiur levers.md 3 ("Restore
tiny helpers ... A pure register-colour difference may still be one missing inline IL tuple");
boktai `translate.py` also edits "the static inline helpers the function calls (their code is
compiled into it)". Here lessons/inlines.md and AGENTS.md lesson 2 and (f). Effort large: an index
of the headers' one-expression inlines (the `Types` class already reads headers for members).

### A16. reversecond (rank 26)

    if( c )                                    <->   if( !c )
    {                                                {
        A;                                               B;
    }                                                }
    else                                             else
    {                                                {
        B;                                               A;
    }                                                }

and `c ? a : b` <-> `!c ? b : a`. Precondition: none (negate with `negations()`, which the ifchain
kind already has: flip a comparison, `!` a name, `== 0`). Source: permuter `perm_reverse_cond`
(randomizer.py 1318-1350); NFSHS technique 6 ("invert the `if/else` so the jumped-to case is the
`else`"); lemiur levers 6 "check guard polarity"; here lessons/control-flow.md (`ssAiComputeThrottle`:
one if/else with the condition inverted). Count: 59 functions, 271 `else`; 37 functions, 116
ternaries.

### A17. caseblock (rank 27)

    case Fire:                                 <->   case Fire:
    {                                                {
        Int32 n = count();                               Int32 n = count();
        fire( n );                                       fire( n );
    }                                                    break;
    break;                                           }

Precondition: the arm is a braced block followed directly by `break;` (or ends in `break;`).
Source: AlienArcade `switch` ("`case WM_PAINT: { ... } break;` gives `jmp end; jmp end`, while `{
...; break; }` gives one `jmp`"). Borland 3.1 behaviour; test once on 5.02 before adding. Count: 17
functions, 93 braced case arms.

### A18. tailjoin (rank 28)

    if( c )                                    <->   if( c )
    {                                                    a = f();
        a = f();                                     else
        m_dirty = true;                                  a = g();
    }                                                m_dirty = true;
    else
    {
        a = g();
        m_dirty = true;
    }

Precondition: the last statement(s) of both arms are textually equal (token sequences) and the
if/else is not followed by a label; neither arm ends in a jump. Reverse: duplicate the statement(s)
after an if/else into both arms (only when the if/else has an else; refuse when what follows is
more than three statements). Source: borland-reborn `bc20/bcc/src/codegen/CROSSJMP.C` ("When
several code blocks continue at the same place ... and end with the same instructions, those
instructions are kept once") and FINDINGS.md ("Matching the last functions needed the original's
early returns, repeated statements and separate `return` statements"); AlienArcade "Identical
branch tails are merged"; lemiur levers 5 "Order stores the same way in both symmetric arms".
Count: 1 function by regex; the parser will find more.

### A19. inequality (rank 36)

    if( n < 4 )                                <->   if( n <= 3 )
    if( n >= 1 )                               <->   if( n > 0 )

Precondition: one operand an integer literal, the other of integer type (never float), the literal
not at the type's limit; write the adjusted literal, not `k - 1` (permuter writes `b - 1` and even
`a + 1 > b + 1`, which "can produce fake matches": refuse the both-sides form). Source: permuter
`perm_inequalities` (1580-1626); zbtools ("`if (c < 1)` on a `char`, `c <= 0` and `c - 1 < 0` all
differ"). Count: 32 functions, 223 sites.

### A20. expandpartial (rank 37)

    Int32 n = list.size();                     ->    Int32 n = list.size();
    a = n;                                           a = list.size();
    b = n;                                           b = n;

Precondition: as onceuse, per use; the initialiser pure; no writes between the declaration and
each replaced use (writes between); never across a loop boundary or a backward `goto` (tenchu
`docs/permuter.md`: `perm_expand_expr` "substituted an advancing cursor's pre-loop initializer at
reads inside the loop"). Source: permuter `perm_expand_expr` (subrange replacement:
`PROB_EXPAND_REPLACE_ALL` 0.3, keep the variable for "a bit in the middle"). Extends `cache`
(pointer locals, all uses) to scalars and subsets.

### A21. returnbreak (rank 39)

    case Load:                                 <->   case Load:
        return load( argv );                             return load( argv );
                                                         break;

Precondition: a `case` arm ending in `return`. Source: AlienArcade ("`MainWndProc`,
`WM_QUERYNEWPALETTE`: `return 0; break;`" gives two `jmp`s); BORLAND.md "Code after a `return` is
compiled (dead blocks survive)". Count: 3 functions already have 5; every switch arm ending in
`return` is a site.

### A22. boolset (rank 40)

    bool found = false;                        <->   bool found = list.contains( x );
    if( list.contains( x ) )
        found = true;

Precondition: the two statements adjacent, the condition pure or the only side effect, `found` not
read in the condition. Source: racers #700 (`DirectSoundManager::Update`: "`haveSound` is
initialised from `IsValidLastLink` instead of a `FALSE`/`TRUE` pair"). Count: 3 functions.

### A23. addrindex (rank 41)

    p = &p[ i ];          <->   p += i;
    T *q = &rows[ k ];    <->   T *q = rows + k;

Precondition: `p` a pointer, `i` integer. Source: permuter `perm_struct_ref` (1892-2028, also `(a
+ b)->c` <-> `a[b].c` <-> `(&a[b])->c`); AlienArcade ("`p = &p[i]` for a struct pointer adds
through `DX` ... `p += i` is `add si,ax`"). Count: 13 functions, 30 `&x[` sites.

### A24 to A28. Small spellings (ranks 42 to 47)

- preinc: `x++; if( x > n )` <-> `if( ++x > n )`; also `n--; if( n )` <-> `if( --n )`. Precondition:
  adjacent, `x` a local. zbtools ("`++x > N` loads, increments and compares in a register; `x++; if
  (x > N)` works in memory"). 1 function.
- incdec: `x++;` <-> `++x;` <-> `x += 1;` (statements only). permuter `perm_add_sub`,
  `perm_compound_assignment`. 26 functions, 99 statements. Probably inert on Borland for `int`;
  test one function first.
- negate: `x = -x;` <-> `x *= -1;` (and `x = x * -1;`, which `compound` covers). zbtools, snowboardkids
  ("`value *= -1;` ... changing SSA lifetimes"). 2 functions.
- demorgan: `!( a && b )` <-> `!a || !b`; `if( n != a && n != b ) break;` <-> `if( !( n == a || n == b
  ) ) break;`. AlienArcade (`PlayWndProc`). 3 functions. Check ifchain's `spell` first.
- condzero: `if( p )` <-> `if( p != NULL )`; `if( !n )` <-> `if( n == 0 )`; for `bool`, never add
  `== true` (BORLAND.md: converts twice). permuter `perm_condition` (1257-1315); racers #700
  ("pointer tests drop `!= NULL`", MSVC). 73 functions, 500 sites: a single test on five functions
  will show whether Borland builds the same tree; if so, drop the kind.
- structref: `( *p ).x` <-> `p->x`, `p[ 0 ].x` <-> `p->x`. permuter `perm_struct_ref`. Rare here.

### A29 to A36. Locators and refusals (ranks 52 to 59)

- callorder (locator): boktai `perm_call_order` (patch 746-815) passes side-effect-free arguments
  through a new `static inline` wrapper whose parameters come in another order, so they load in
  that order. A new helper is invented source. Use: when it helps, look for the real inline or
  macro of the studio's whose parameter order differs, or for an argument that is a named local.
- empty blocks (locator): `do { } while( 0 )` around statements (permuter `perm_ins_block`, the
  `sub_08010514` and `fn_8000A64C` matches), `if( 1 ) { }`, `;`, labels (`perm_empty_stmt`). lemiur's
  table: "a macro the original called". A hit means a missing scope (A13) or macro.
- `*&x` (locator): boktai `perm_addr_deref`: the twin of the `(void) &x;` probe.
- reset a constant in a loop (refuse): boktai `perm_reset_const` (a dead store; lemiur: fakematch).
- literal address (not applicable): boktai `perm_literal_address`, `(*(T *)0x0203B400)` for a RAM
  global; a relocated PE global has no fixed literal here.
- parentheses (one test): racers #700/#691 matched MSVC 6 functions by "parentheses around
  `m_velocity.m_x`"; Borland's parser builds the same tree for redundant parentheses (expected
  inert; confirm on one function).
- count down (refuse): isle #1817 (`i` from 640 down), racers `EmitPieceGeometry` (`remaining`
  counting down): iteration order changes; only a worker who knows the body is order-independent
  may write it.
- types, casts, float literals (refuse except through `inttype`): permuter
  `perm_randomize_internal_type`, `perm_randomize_external_type`, `perm_cast_simple`,
  `perm_float_literal`. A type is a fact to find, not a variant to sample.

## B. Search method

What ours does now: `--shapes` compiles every single-edit variant of the base; `--climb` takes the
best and repeats (greedy), with `combine()` trying the 10 best singles in pairs and the 7 best in
threes, capped at 60 compiles per depth; a graded score and a beam are being added.

### B1. Lazy enumerated search in a learned order (rank 3)

boktai `tools/translate.py` (lines 636-745) and notes/depin-search-2026-10-23.md:

- Neighbours are enumerated, not sampled: each permuter pass runs under a recording random source
  (`class Enumerate`) that walks every choice sequence like an odometer, `CAP_CHOICES = 48` options
  per choice point, `CAP_RUNS = 400` runs per pass per state. Ours already enumerates.
- `--lazy`: generate neighbours one (state, pass) pair at a time, pairs sorted by the pass's place
  in `LEARNED_ORDER` first and the state's rank second; compile in chunks of 16; stop at the first
  exact match or when time is up. Measured: 1.9x matches per CPU-hour on two samples of 48
  functions; one-edit matches from 17-20 s to about 4 s; a 300 s run had rarely got past step 2.
- `LEARNED_ORDER` is "which passes' edits ended in natfarm's best states on sample A":
  `expand_expr, ins_block, cast_simple, randomize_internal_type, const_var, split_assignment,
  reorder_stmts, move_to_use, split_var, commutative`.

For ours: order the kinds by their hit rate (`reference/shapes/kinds.tsv`, B9), compile the
single variants of the best kinds first in chunks of the worker count (4), and stop at a MATCH
instead of compiling the rest. In `--climb`, expand the best state's best kinds before any other
state's worst kinds.

### B2. Keep neutral and worse steps (rank 5)

permuter `src/permuter.py` `_eval_candidate`: with probability `keep_prob` (default 0.6,
`DEFAULT_RAND_KEEP_PROB` in main.py) the next candidate is the current one with one more random
edit, whatever its score; otherwise it starts again from the base. So each candidate is the base
plus a geometric number of edits (mean 2.5), and the walk is not a climb: it never restarts from
the best. A candidate is output when its score is at most the base's and its objdump hash is new
(`should_output`); `--best-only` outputs only ties or new bests; `--better-only` only improvements.
Scores are cached by source hash (`_score_for_source`, up to 100,000). A zero-score candidate is
never kept as the walk's state ("we'll only create new, worse, zeroes").

For ours: after the greedy climb stalls, run walks from the base: depth drawn from a geometric
distribution (p = 0.4), each step a random single variant valid on the current text, scored by the
graded score; keep the best distinct objects. boktai's notes suggest Metropolis acceptance (accept
a worse state with probability exp(-delta / T)) as "shape-then-allocation with MCMC"; not built
there (rank 49).

### B3. Focus on the first differing statement (rank 13)

boktai `--focus auto|LINES` restricts every pass to source lines; for a differing reload it adds
"the lines from two agreeing reloads before it, because a reload register is set by earlier
reloads". translate.py recomputes the focus per state from that state's dump ("the focus follows
the code as it changes").

For ours: the plain compile has `-y` line records; map the first differing instruction of `ssm
diff --layout` to a source line, and generate sites only in statements from two statements before
that line to the end of that statement's block (allocation carries forward: lessons/registers.md
"fix the earliest differing arm in source order"). Recompute per climb step. Keep an unfocused
fallback when the first difference is in the prologue (the frame: then all declarations).

### B4. Minimise the winning chain (rank 17)

boktai `pinfarm.py apply` "undoes every hunk of the translation the match does not need (the
permuter re-spells lines as it goes)"; snowboardkids "Verify a fake is load-bearing before keeping
it"; permuter README FAQ ("it's up to you to pick out the ones that look sensible").

For ours: when the climb ends in MATCH (or its best), try the chain with each step removed (n
compiles), drop every step whose removal keeps the result, repeat until none can go. Report the
minimal chain; `--apply climb` applies that.

### B5. Remember exhausted scopes (rank 30)

romdev `decomp-throughput.md`: a search needs a stated `purpose`; "Repeating an identical scope
that already ended without progress needs `repeatSearch:true`"; `plan` lowers a target's rank
after `cooldownBatches` no-progress batches until `cooldownMinutes` pass or a `proposedLever` is
given; `noImprovementS` stops a run with no improvement for that long.

For ours: `shapes_all.py` keys each row by (address, sha1 of the function's text, `KINDS` and
the generator's version) and skips rows whose key is unchanged since the last sweep that found
nothing. A function whose text, headers and kinds are unchanged cannot give a new result.

### B6. Budgets in counts, triage by distance (rank 32)

boktai `--fast`: one compile first; skip a function more than 64 halfwords away ("in the sample
those never reached the C search"); `rasolve` stops after 5,000 compiles, `translate` after 2
steps with beam 2 ("Time budgets lost matches whenever other jobs loaded the machine"; "every
sample match came from the top beam states within two steps"); the next pass on the leftovers is
`--steps 4 --beam 4`. permuter's `--stop-on-zero`. romdev: `timeLimitS`, `noImprovementS`.

For ours: `shapes_all.py --timeout` is seconds; add a compile budget per function and an order:
allocation-only functions (C3 shape distance 0) first, then fewest differing instructions; the
far ones (under about 70% layout-blind: `rounds/diff.md` says these are structural) get the single
variants only, no climb.

### B7. Seed bases (rank 34)

NFSHS METHODOLOGY.md: "SEED FROM THE SIMPLER BASE, NOT THE HIGHEST-% ONE" (a pinned 99.67% body
plateaued; the 99.2% unpinned one reached 0 in about 1,656 iterations), and "try the permuter from
MULTIPLE seed bases". boktai: "Register pins can be the problem rather than the fix" (`sub_0802D44C`
matched with its pin and barrier removed; `depin.py` to a fixed point).

For ours: a function carrying a `(void) x;` or other kept probe is climbed both with and without it;
a function whose `OPEN:` line names alternative bodies is climbed from each.

### B8. Dedupe by compiled code (rank 31)

permuter: `self.hashes` of objdump output, an output only for a new hash; translate.py: `seen_code`
("same code as a state already tried") before a state enters the beam; lemiur permute: "Different
source text producing the same state is one solution". Ours dedupes by text before compiling and
the beam keeps distinct outputs; also skip expanding a state whose function bytes equal a state
already expanded, and cache (function text hash -> score) across `--climb` steps and across runs.

### B9. Learned kind ranking (rank 33)

boktai `LEARNED_ORDER` (B1) and the notes' idea 2 ("Every farm run labels thousands of (edit,
context) pairs with a byte delta. A small model ... can rank neighbors before compiling them").
For ours: from the sweep tsv (`chain` column) and per-variant logs, count per kind: variants
compiled, raised the layout-blind score, ended in a MATCH chain. Order kinds by that in B1; print
the table at the end of each sweep.

### B10. Beam composition (for the beam being added)

translate.py keeps `by_path[:beam] + by_gap[:beam // 2] + by_bytes[:beam // 3]` (default beam 6):
the states with the lowest residual then gap, the best gap closers ("a later edit may repair
them"), and the fewest differing bytes; with `--shape`, `by_bytes[:beam // 2] + by_shape[:beam]`
("a state with the ROM's instructions in other registers is one allocation decision away, even
when its byte count is not the lowest"). For ours the three keys are: graded score, register
occupancy (C1), and shape distance (C3).

### B11. Region extraction (negative)

boktai `chunk.py`: extracting statements into a function of their own and searching it "started 13
instructions worse than in place (CSE across the region boundary is lost) and the search's result
made the whole function worse when spliced back (10 -> 34 differing shapes)". Mutate in place. Do
not search a fragment alone.

## C. Scoring and classification

### C1. Register-occupancy slope (rank 4)

boktai's residual: compile each candidate twice, once as written and once with the instrumented
compiler told to close what remains of the target gap; "0 means the edit broke nothing on the way",
and the gap (the labelled value's priority) gives a slope "even while the bytes stay the same".
That needs compiler internals. The part available here: `ssm live FILE NAME --against` already
lists, per statement, each occupant's register beside the original's (`EBX = e [ours ECX]`).

Score per variant: the number of (statement, named occupant) pairs whose register equals the
original's, and the number of named locals and parameters whose home (register or slot) equals the
original's. Use it as the second key after the graded score, so a variant that moves one variable
into the original's register without changing the byte count is kept. Cost: one `bcc32 -S` per
variant (the `live` machinery), so use it only on the beam's states, not on every variant.

### C2. The permuter's score, exactly

`src/scorer.py`: both objects disassembled; lines aligned by `difflib.SequenceMatcher(autojunk=False)`
on mnemonics only (or Levenshtein on mnemonics); then:

- equal mnemonic lines: compare operand fields in order; each differing field +5
  (`PENALTY_REGALLOC`), a field count difference +5 each; a field that is a symbol where the
  target's line has a relocation is excused; with `--stack-diffs`, a stack-relative operand costs
  |offset difference| x 1 (`PENALTY_STACKDIFF`) instead; a branch with a different target +1
  (`PENALTY_BRANCHDIFF`) unless `--ign-branch-targets`;
- inserted and deleted lines are collected, and a text present in both lists counts as a
  reordering, +60 each (`PENALTY_REORDERING`); the rest +100 per insertion and per deletion;
- 0 is a match; the score's hash is of the candidate's objdump text.

The FAQ: "It's far from a perfect system, and should probably be tweaked to look at e.g. the
register diff graph". The graded score being added should at least count a reordered instruction
(same text, other place) at about half an insertion, and a register field at a twentieth.

### C3. Shape distance (rank 20)

boktai notes: "halfwords that differ from the ROM once Thumb register fields are masked. 20 of 87
unmatched sample functions differ only in allocation (shape 0). The natural search matched 5 of
those 20 (25%), against 4 of the 67 with shape differences (6%)." Of 118 near-miss drafts: 10%
differ only in registers, 6% in registers and constants, 18% in one to three instructions, 66% more.
For ours: the layout-blind comparison with every register name replaced by its width class
(`r32`, `r8`), counted as differing instructions. Shape 0 means allocation only: those go first in
`shapes_all.py` and get the long climb.

### C4. Effective-match normalisations (rank 18)

isledecomp/reccmp `reccmp/compare/asm/fixes.py`, `find_effective_match()`: requires the same
instruction count; a disputed line is excused when one of these explains it:

- `naive_register_replacement`: every register of one width replaced by one placeholder (`~reg4`,
  `~reg2`, `~reg1`) and the line then equal; `bad_register_swaps` rejects an excused `push reg`
  unless that register pair also appears in another excused swap;
- `patch_cmp_jmp` / `patch_test_jmp`: `cmp a, b; ja` against `cmp b, a; jb` (the jump mirrored);
- `patch_mov_cmp_jmp`: `mov r, A; cmp r, B; jcc` against `mov r, B; cmp r, A; jcc'`;
- `patch_mov_commutative`: `mov r, A; add r, B` against `mov r, B; add r, A` for `add and or xor
  imul`;
- `patch_fld_fmul`: `fld A; fmul B` against `fld B; fmul A` (also `fadd`);
- `relocate_instructions`: an identical line deleted in one place and inserted in another, when no
  instruction between writes the registers it uses (not for `call`, jump-table or data lines).

Older `swap.py` (deleted upstream in agluszak #45): a consistent bijection, swapping registers in
all later lines from the first difference. agluszak/reccmp grew this into a verifier (PRs #3, #5,
#16, #19, #33, #43, #45): lockstep and product-CFG symbolic comparison, reassociated integer adds
proved equal (#3), z3 for differing values (#33), differential execution witnesses (#19); on WIZ8
2,684 exact and 284 effective proofs. (Pull request 13 of that fork, named in the task, is a Ghidra
type-import merge, not the verifier.)

For ours, as a classifier printed by `ssm diff --summary` and used by the sweep: "renaming only"
(a consistent register bijection), "renaming and operand swaps", "renaming, swaps and moved
instructions", "different computation". The first three are allocation and scheduling: the sweep
works on them; the last goes to a worker. The instruction diff with relocations by name that `ssm`
already has is the input; nothing new is compiled. The operand-swap cases also say which source
kind to try: a mirrored `cmp` -> commute (A4) on that comparison; `mov`/`add` swapped -> commute on
that sum; `fld`/`fmul` swapped -> commute on that product; a moved instruction -> swapstmt (A2) or
movetouse (A7) on its statement.

### C5. Computations classifier (rank 19)

zbtools `src/zbtools/near_misses.py`: per side, counters of

- operations: every instruction except moves (`mov movsx movzx xchg push pop lea nop cdq cwde
  cbw`), `jmp`, `ret`, `leave`, `xor r,r`, and those whose first operand is `esp`/`ebp`;
  conditions folded into families (`je jne` -> eq; `jl jge jg jle` -> signed; `jb jae ja jbe` ->
  unsigned; `js jns`, `jo jno`, `jp jnp`); `test`/`cmp` -> compare; `inc` -> `add 1`, `dec` ->
  `sub 1`; `add -n` -> `sub n`; a relocated `add`/`sub` keeps its mnemonic;
- constants: immediates and displacements other than stack offsets, scales, relocated operands and
  branch targets, absolute value, only those above 1 ("0 and 1 come and go with the form");
- address-taken stack slots: `lea r, [ebp - n]`.

Verdict: "needs a look" if either side has operations or constants the other lacks (listed);
else "frame layout" if the address-taken slots differ; else "allocation only". "The review pays
off in real bugs" (a wrong field, a 1-byte local that should be 2 and overwrote the saved frame
pointer, swapped switch bodies). For ours (no frame pointer): address-taken slots are `lea r,
[esp + n]` with `n` corrected by the push depth at that point, which the layout-blind comparison
already normalises; or compare the frame size and the count of `lea` of stack slots only.

### C6. Corpus retrieval (rank 38)

boktai `tools/bigcode.py`: compile every unit with `-g`, record each instruction as a
register-masked shape token with its source line (845k instructions); index 4-grams of clean
functions; for a differing window of a near miss, print the source lines that produced that shape
elsewhere. "30% of the differing ROM windows of farm failures appear verbatim in clean code"; in a
controlled trial with Sonnet agents neither arm matched any function, the retrieval arm shrank 8 of
10 (132 -> 85 bytes) against 3 of 10. "A useful hint for a person or agent working by hand, but it
is not a step change." Ours has `-y` line records and 16,302 matched functions; coddog's
`submatch` (window hashes, runs of consecutive hits; README example window 30) is the matching
half. Similar-function lookup is already in OTHER-PROJECTS; new here: index by masked shape and
return source lines, not functions.

### C7. Switch tables (rank 48)

lemiur wall-identifier: "Switches: jump-table case-to-arm mapping against retail (a permuted table
scores near-exact)"; zbtools `match` requires every absolute address into the function to point
where the original's does. Our MATCH checks relocated operands; the graded score should weigh a
jump-table entry that points to another arm as a real difference, not as a relocation.

### C8. Scorer blind spots to guard against

- snowboardkids: a score read from objects with debug sections gave "a 43% apparent improvement
  ... on a candidate whose `.text` was instruction-words-identical to the base".
- tenchu `docs/permuter.md`: the default objdump compares every function in the object; isolate the
  target or the score is meaningless.
- NFSHS `tools/PERMUTER.md`: "ALWAYS re-check a 'found match!' against verify_asm".
- romdev: "A backend score of zero is never an integration verdict." Its diagnosis "checks small
  instruction permutations before register mappings ... does not cross branch or jump boundaries".
- lsw1 #27: the permuter's objdump command replaced by the strict verifier's output, with a sentinel
  line unless the verdict is MATCH, so score 0 means the gate's MATCH.

Ours scores with the gate's own comparison; keep it that way when adding the graded score.

## D. What they refuse

### D1. Passes turned off as junk (rank 50)

thug-decomp #420 `CLEAN_WEIGHTS` (default in its `tools/permute.py`): self-assignment, `if (x) {}`
(refer_to_var), `^0` (xor_zero), dummy comma, pad declarations, `if (1)` blocks (ins_block), empty
statements, remove_ast, add_mask, sameline, mult_zero, duplicate_assignment. The permuter's own
`[gcc]` weights drop add_mask, xor_zero, refer_to_var, float_literal, sameline, empty_stmt,
condition, mult_zero, dummy_comma_expr, add_self_assignment, duplicate_assignment, pad_var_decl to
0.5 ("written with IDO in mind and are not beneficial for GCC").

boktai `translate.py`: `UNSAFE_PASSES` (meaning can change) = temp_for_expr, expand_expr,
reorder_stmts, remove_var, cast_simple, randomize_internal_type, inline ("A4FC's best result with
them read an uninitialized pointer"). `NATURAL_PASSES` ("Edits a programmer plausibly wrote (no
`*(&x)` re-reads, no literal addresses; a do/while(0) block stands for a statement macro)") =
param_copy, early_return, reset_const, move_to_use, split_var, const_var, call_order, swap_stmts,
reorder_decls, struct_ref, compound_assignment, commutative, add_sub, inequalities, condition,
reverse_cond, chain_assignment, split_assignment, loop_form, ins_block. Of these, this project
would not accept reset_const (a dead store), call_order (an invented wrapper) or ins_block (an
empty `do { } while( 0 )` outside a macro).

lemiur `decomp-code-rules/references/rules.md` section F, rows with the human form: `volatile`; a
dummy local; an empty block or bare `;`; `do { } while ( 0 )` in a body; `if ( x ) { }`, `if ( 0 )`,
`x = x;`, `x + 0`, `x * 1`, `!!x`; one variable reused for unrelated values; `(char *)p + N`; a cast
to the same type; a comma chain or an assignment hidden in an argument "that only reorders
evaluation"; a temporary with no meaning (`tmp`, `t1`); `register` on a few locals; padding
members; `goto` into a loop. Its R35 lists the dense forms that are human: `*dst++ = *src++`,
`while ( --count )`, `p = p->next` in a loop header, `if ( !( ent = G_Find( ... ) ) )` and `while ( (
ent = G_Find( ent, ... ) ) != NULL )`. Its R17 checker flags, mechanically: `volatile` on locals,
unused locals, empty `if`/`else` blocks and bare `;` (empty loop bodies and `case X: ;` allowed),
`do { } while ( 0 )` outside a macro, self-assignment, `+ 0` and `* 1`, padding members.

For ours: the sweep never generates any of these as a variant to keep; the probes (`(void) x;`,
`(void) &x;`) and the locators of A29 to A36 are labelled "locator" and never applied by `--apply
climb`. A rule check over the climbed body (the R17 list plus this project's: comma expressions
outside `for` headers, `goto`, `asm`, register pins, `volatile`) before a chain is reported as a
MATCH would catch a combination of kinds that produces one. Note that mergevar (A6) produces "one
variable reused": generate it only where the two values mean the same thing (same name stem, same
role), or mark it a locator.

### D2. Meaning-changing edits seen in practice (rank 51)

- snowboardkids: "hoisting a read of a variable into a new local *before* code that still writes to
  it ... the permuter's top three candidates all captured a rectangle edge before the clipping code
  clamped it". Our `cacheunsafe` addresses this; every kind that introduces a local (A1 reverse,
  A12, A14) must run the writes-between check from the new declaration to the last use, including
  stores through pointers and calls.
- tenchu: `perm_expand_expr` substituted a cursor's pre-loop initialiser inside the loop.
- boktai A4FC: a statement move read an uninitialised pointer.
- permuter itself: `perm_chain_assignment` checks only that the second right side is effect-free,
  not that nothing between the two statements writes it; `perm_reorder_stmts` ("Move a statement to
  another random place") checks no dependence; `perm_remove_var` merges variables with overlapping
  lives; `perm_inequalities` (both sides ±1) "can produce fake matches sometimes".

### D3. Not natural for 1999 code

NFSHS `register T x asm("$N")` pins ("A CRUTCH — strip them, then RE-PERMUTE"); AlienArcade's
`_SI`/`_CX` pseudo-registers and `asm`; zbtools' `volatile` and dummy arrays for frame gaps;
boktai's literal addresses. All excluded here already.

## E. Throughput

| project | compiler | per candidate | how |
|---|---|---|---|
| boktai | agbcc (gcc 2.95), native | 3.2-13 ms compile; translate 200 candidates/s on 9 workers; rasolve 355 compiles in 4 s; permuter 130/s at -j6 | agbcc built -O2 (1.8x); fork server after the shared declarations ("identical assembly for 140 variants"); no `ld`/objdump: the object resolved in Python; one Python process, not one per candidate (2.5x); neighbour generation copies only the edited function (15-30x) |
| scarface #84 | MSVC 7.1 `cl.exe` | about 0.4 s | wibo instead of wine; 16,096 matches rechecked in 17 minutes |
| fzgx #15 | MWCC through wibo | 184k iterations on 4 threads (one function) | wibo |
| lsw1 #22 | ProDG | 12 variants in 0.4 s wall | `-j` |
| romdev | IDO (WASM) | two workers cut wall time by 30% | "one worker on a busy machine" |
| ours | bcc32 5.02 under wine | about 1 variant/s on 4 slots | plain compile plus debug twin, each in its own RAM wine prefix |

### E1. wibo for bcc32 (rank 8)

`decompals/wibo` is a loader for "simple command-line 32-bit Windows binaries on Linux and macOS
... to run Windows compilers faster than Wine". It implements kernel32 (file, heap, memory, TLS,
threads, sync, console, NLS), advapi32 (including `winreg`), user32, ntdll, ole32, oleaut32,
version, shlwapi and several msvcrt versions. Borland evidence: issue #106 (closed as completed,
2026-01-25) "Applications compiled by Borland C++ require `GlobalMemoryStatus`" (now in
`dll/kernel32/winbase.cpp`); issue #107 (closed 2026-03-04): with that fix "I can execute
`bcc32.exe` (the compiler itself)" (Borland C++ 5.2, a later release than ours) while `tlink32`
crashed in the Borland RTL's `GetTls` (`FS:[0x2c]` NULL: a small TLS directory), the subject of PR
#108 "Support small TLS directories & implement GlobalMemoryStatus". bcc55-recomp's notes: Borland
5.5.1's `bcc32.exe` imports only kernel32, user32, advapi32 and ole32, with the RTL linked
statically and a `.tls` section (threadvars). bcc32 5.02 is of the same kind.

What to do: pin a wibo release, run `wibo BC5/BIN/bcc32.exe` on one file with the project's flags,
compare the object byte for byte with the wine compile over the whole tree (a scan into a scratch
`--out`), then time a variant. Paths: wibo maps host paths; `bcc32.cfg` and `-I` with Windows-style
paths may need `wibo path` or relative paths. If it works, the per-worker wine prefix and
wineserver go away.

### E2. No debug twin for variants (rank 9)

`ssm/trial.py` compiles each variant with `bcc.compile_pair` (plain and `-v -vi` twin). The twin
exists to give function boundaries. For a variant of one function whose base was already located,
the function's start is the plain object's line record for its first line (`-y`, which `bcc.py`
already uses as a fallback) and its end the next function's start: no twin needed. Halves the
bcc32 processes per variant; keep the twin for the base compile.

### E3. Precompiled headers (rank 29)

boktai's fork server parses "the shared declarations once"; for bcc32 the native form is a
precompiled header (`-H`, `-H=file`, `#pragma hdrstop` after the includes). Every variant of a file
differs from the base only in one function, so all could share one `.csm`. Verify first that
objects compiled with `-H` are byte-identical to those without over the whole tree.

### E4. Reduced translation unit (rank 35)

Compile a variant as: the file's includes and declarations, the inline and static helpers the
function uses, the function itself, and nothing else. The function's bytes are compared with
relocations by name, so offsets into a smaller `_DATA` do not matter, but the string pool order,
template instances and `_STCON0_` might: check on the sweep's matches that the reduced compile gives
the same function bytes as the full one before using it, and fall back per file. boktai's `chunk.py`
shows what not to do (cutting the function itself apart).

### E5. Other

- Cache by text: the permuter keeps up to 100,000 (source hash -> score) entries; boktai keeps
  `seen` (text) and `seen_code` (object). Keep ours across runs on disk, keyed by the function text
  plus a hash of the rest of the file and its headers.
- `nice -n 10` and a worker count fitted to the machine (boktai: four workers on 16 GB; one
  crashed at `-j10`).
- Generation is cheap next to a compile: generate all single variants, but compile lazily (B1).

## F. Borland facts not in BORLAND.md or lessons/

Each is a hypothesis for 5.02 until a function here matches from it.

### F1. Cross-jumping runs after register allocation (borland-reborn)

`bc20/bcc/src/codegen/CROSSJMP.C`: "When several code blocks continue at the same place (by
falling through or by an unconditional jump) and end with the same instructions, those instructions
are kept once ... Two ops are 'equal' when opcode, COP_FLAGS, register and operands match ...
because registers are already assigned, the register history entries ... must match too. The pass
repeats while CROSS_JUMP_CHANGED says a block was emptied." It runs after register allocation, when
optimising. FINDINGS.md: "BC 2.0 removes unreachable jumps before its tail merging, so jumps left by
tail merging survive. Matching the last functions needed the original's early returns, repeated
statements and separate `return` statements." So whether two arms share a tail depends on the
registers chosen, and tailjoin (A18), elsereturn (A10), callternary (A8) and returnbreak (A21) are
the source forms that decide it. Also (FINDINGS.md, `CGEXPR.C`, "likely"): `(x & 2^n) != 0` for
n = 0, 2, 6, 7, 11 becomes a jump on a flag (16-bit).

### F2. From zbtools (BCC32 4.5, 32-bit)

- "Arrays indexed from 1. The original's `[array - size + i*size]` is `a[i - 1]` ... BCC32 folds
  the `- 1` into the displacement. Declare the array where the data starts."
- "A function with several literals addresses them from the pool's start (`lea eax,
  [edi+offset]`)"; with few literals it pushes each address. Named strings (`char msg[]`) are
  pushed by address.
- "An initialised local array is copied from a hidden copy in `DATA` (`rep movsd`) where it's
  declared." (BORLAND.md has the unbounded-array placement, not the copy at the declaration.)
- "A one-case `switch` on an `unsigned short` compiles to 16-bit compares, on a `short` to
  `movsx`. `x + 200` on a register variable adds in the full register, `x += 200` on a `short`
  adds `bx`."
- "A `switch` on a `char` whose cases start above 0 compiles as byte decrements; the original's
  table from 0 needs explicit empty `case 0:`/`case 1:` labels."
- `compiler.md`: compiling the engine with 5.02 "matches far fewer functions: it builds frames for
  leaf functions and picks other scratch registers". So 4.5's allocation facts may not hold on 5.02.
- The "Not exact" notes (79 hits) are almost all "the original keeps X in eax (no call intervenes
  where it is used); BCC32 4.5 gives it ebx", attributed to the engine having been built by another
  compiler build. A 5.02 near-miss of that shape here is more likely a source form.

### F3. From AlienArcade (Borland C++ 3.1, 16-bit)

- Identical tails of two branches are merged "even without `-O`"; a then-block that has its own
  locals keeps its jump to the end after the merge, so an unreachable `jmp` follows ("the `RECT rc`
  ... has to be declared in the enclosing loop body, not in the then-block"). Kind A13 in reverse.
- "A `for` loop whose initialiser is the same as its increment shares that code too: the loop starts
  with a `jmp` to the increment" (`for (p = p->pPrev; p; p = p->pPrev)` against `while ((p =
  p->pPrev) != 0)`, which goes through AX). A loopform variant.
- "`if ((s = f()) != 0)` keeps the test on `AX` ... `s = f(); if (s)` retests `SI`." (asgncond.)
- "`y = (i == 1) ? 0 : 6;` shares one store ... An if/else stores the immediate in each branch."
- "`return n == 0 ? 1 : 0;` keeps both jumps"; `if (n == 0) return 1; return 0;` sends the first
  jump straight to the epilogue.
- A compare-chain `switch` copies its value to a stack temporary; `if (n == 2 || n == 101)`
  compares memory directly.
- "`abs` from `stdlib.h` inlines: `cwd; xor ax,dx; sub ax,dx`. A local `int abs(int);` calls the
  library."
- "The `register` keyword puts a local ahead of the parameters"; "How a value is computed also
  counts as uses" (`v = g[i] + n` through AX against `v = g[i]; v += n;`).
- "Unreachable statements give an 'Unreachable code' warning. The original was built with the same
  warnings; keep the statements."

### F4. From bcc55-recomp (5.5.1)

"Nothing in a Borland `.obj` comes from the clock: the dependency records hold the source and
header files' own time stamps"; an object cache keyed by content must ignore those records (or copy
sources with their mtime) to compare objects as bytes. ilink32 5.5.1 hangs in a large-address-aware
process (it searches free memory below 0xFFFF0000 and a power of two wraps to 0).

## What was read and had nothing new for the sweep

- `simonlindholm/decomp-permuter`: `PERM_*` macros (our `--alt`, `--variants`, `--permute` cover
  them); `perm_add_mask`, `perm_xor_zero`, `perm_mult_zero`, `perm_factor_mult`,
  `perm_factor_shift`, `perm_sameline`, `perm_pad_var_decl`, `perm_alias_array`,
  `perm_var_cond_block`, `perm_dummy_comma_expr`, `perm_add_self_assignment`,
  `perm_duplicate_assignment`, `perm_inline` (an invented inline), `perm_remove_ast`: compiler
  steering or not meaning-preserving.
- `moozilla/boktai3-decomp`: `rasolve.py`, `regsolve.py` (an instrumented agbcc; for bcc32 5.02
  this needs a debugger hook, as OTHER-PROJECTS says); the CSE-flip journal (negative: "No flip of 1
  or 2 choices solved any of 14 sample functions"); steering by rasolve's targets (negative: matched
  none of 4).
- `lemiur/Game-Decompilation-Skill-For-Claude`: `matcher/SKILL.md`, `permute/SKILL.md` (islands
  16-32 and a frontier of about 4 distinct states: already in OTHER-PROJECTS), `wall-identifier`,
  `helper-recovery` (both in OTHER-PROJECTS).
- `Caesar0007/NFSHS-PSX-decomp` `tools/permuter_sanitize.py`, `patch_permuter.py`; thug-decomp
  #420's C++-to-C conversion; `itsgrimetime/melee-decomp`'s decomp-permuter skill: ways to get C++
  through pycparser (strip methods, `::` -> `__`, members to `self->x`, a drift check that the
  converted C compiles to the same `.text`). Our generator parses one function at token level and
  needs none of it.
- `ethteck/coddog`: `diff_symbols` (bounded Levenshtein on opcode sequences, normalised by the sum
  of lengths, 0.9999 for equal opcodes with different bytes), `get_clusters` (greedy, first member
  as representative), `submatch` (window hashes): the lookup is in OTHER-PROJECTS; the retrieval
  use is C6.
- `monteslu/romdev`: cooldown is in OTHER-PROJECTS; the rest is B5 and the throughput table.
- `Fuuzetsu/tenchu-decomp` `docs/permuter.md`: D2 and C8 only.
- `kira-502/decomp-kit` (a PS1/PS2 kit wrapping the permuter, coddog and objdiff; `dk protos`
  finds calls passing fewer arguments than the callee reads), `Neemo07/decomp.anything` (a general
  workbench with a relocation-aware PE matcher): nothing for the sweep.
- `cdlewis/snowboardkids-decomp` DECOMPILATION_LEARNINGS.md: IDO-specific allocation (uopt colouring
  by web number, `save = totalsave / nocs`); the general items are in A2, A14, C8, D2.
- `isledecomp/isle` and `isledecomp/racers` merged pull requests: the causes named are in A1, A16,
  A22, A29 to A36 (parentheses, counting down); `nkhoit/fzgx` #15, `ellierocks/lsw1-decomp` #27:
  wiring only.
- `sp00nznet/bcc55-recomp`: a lift of 5.5.1 to C, Windows only, alpha; doing the same for 5.02
  would mean cataloguing and lifting its `bcc32.exe` with pcrecomp and fixing its jump tables, a
  project of its own, and gives speed only on a Windows host.
- `abedegno/borland-reborn` `docs/HOW-IT-WORKS.md`: the method (identify the toolchain, map, match
  file by file, verify what matching cannot see, link, make readable) is this project's.


## Measured after this was written (2026-12-01, the coordinator)

**wibo (row 8): it runs bcc32 5.02, and it is not faster here.** `wibo-x86_64` 1.2.0 (checksum
verified against the release's) in a `busybox` container with no network, the repository and the
compiler mounted read-only at their host paths, the same command line as `ssm.bcc.compile_one`,
forty sources spread over `src/`:

- all forty compile; every object has the wine object's size; code and data records are the same
  except that bcc32 under wibo sees the source path in lower case (`code\m_plane.cpp` for
  `Code\m_plane.cpp`), which changes the `THEADR` and dependency names and every symbol built from
  the file name (`@__UNNS__sscamerafly@..` for `@__UNNS__ssCameraFly@..`, seven of forty files), and
  that dependency time stamps come out in another zone (a `TZ` in the container shifts them twice);
- one compile takes 0.53 s under wibo and 0.46 s under wine with ssm's persistent wineserver; eight
  at a time, wibo ran 7.6 compiles a second and wine 7.1 and 12.3 in two runs on the same loaded
  machine.

So the launcher is not the cost: a compile is about half a second of parsing headers either way.
Not adopted. What the measurement does show: eight wine prefixes compile 7 to 12 files a second,
and the first sweep ran 1.5 (3,548 variants, each compiled twice, in 79 minutes). The sweep loses
five to eight times its capacity to its own orchestration (one function at a time, four slots, the
debug twin), which is where rows 9, 29, 31, 35 and running several functions at once pay.
