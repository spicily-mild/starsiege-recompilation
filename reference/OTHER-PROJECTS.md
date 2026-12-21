# What other matching projects do, and what of it applies here

Read on 2026-12-01. A mechanism proved on another compiler is a hypothesis on Borland C++ 5.02 until
a function here matches from it: test it with `ssm try`, and move a line to `lessons/` when one does.

## Borland C++ 4.5, 32-bit (the closest relative): zbtools

`slippedandmissed/zbtools`, `docs/src/concepts/bcc32-quirks.md` and `near-misses.md`. About 2,100
functions; 1,915 match, 176 are left as near-misses "whose register choice no source form
reproduces". It uses `volatile` and dummy arrays as standard tools; this project does not.

Hypotheses to test here (none proved on 5.02 unless a lesson says so):

- **A pointer assigned inside a condition stays in its stack slot.** `if( ( p = find( id ) ) && p->x )`
  keeps `p` in memory; `p = find( id ); if( p && p->x )` keeps it in a register. Candidate for the
  functions where the original stores a pointer once and reloads it at every use (the `(void) &x;`
  locator hits). Consistent with `ssIrcCompareEntries`, where `( cmp = stricmp( ka, kb ) ) == 0 ? ..`
  gave the original's frame and slots.
- **An inline function called for nothing leaves its arguments' evaluation behind.** The body is
  dropped, the loads (and, for a reference parameter, the address-taking) stay. Candidate for the
  same signature where no assignment is involved (an unused parameter spilled to a dead slot).
- **Lifetimes share a register.** When one register holds unrelated values in the original, try one
  reused variable as well as separate ones (proved here: `GuiFancyList::dragFixedColumn`).
- **Block scope decides sharing.** A loop index declared inside the block that uses it can share a
  register with a flag used elsewhere.
- **A local that lives across no call** goes in EAX/EDX/ECX, not a callee-saved register.
- **A global written directly** (`heap.error`) can have its address hoisted into a register; through
  a local pointer it becomes a register variable in declaration order. Some functions need the pointer.
- **Several places addressed off one base register** are fields of one struct, not separate globals.
- **Comparison operand order follows the source** (`exclude != i` against `i != exclude`); between
  two register variables the right operand comes first.
- `x = x * -1` is `mov/neg/mov`, `x = -x` is `neg [x]`; `++x > N` works in a register, `x++; if( x > N )`
  in memory; `op & ~3` differs from `op & 0xfc`; `c < 1`, `c <= 0` and `c - 1 < 0` on a `char` all differ.
- Several variables initialised in a `for` header against in their declarations: another setup order.
  `while( p && !found ) p = p->next;` against a `for` with `break`: another layout.
- A structure copied through its address is the second half of a chained assignment (`a = b = c`).
- `switch`: case bodies in source order, the table numbered by the compiler: write the labels in the
  original's code order.

Its near-miss tool compares what the two versions COMPUTE (operations, branch conditions, calls and
constants, counted and normalised, plus which stack slots have their address taken) and sorts the
functions into "allocation only", "frame layout" and "needs a look" (with what each side computes that
the other does not). The last class found real mistakes.

## Borland C++ 3.1, 16-bit: AlienArcade (`docs/MATCHING.md`)

- A variable reused for two purposes adds both sets of uses and can take a register from the right
  one; splitting it into two variables in sibling blocks fixed a function (the reverse of the above:
  try both).
- Locals in sibling blocks share stack slots: two unrelated variables at one slot mean separate
  blocks in the original. The frame size is the largest set of blocks live together.
- Chained assignment `a = b = 0;` stores `b` first; `s = g = f();` stores into `g` before `s`.
- `x = t[ i ] << 8;` differs from `x = t[ i ]; x <<= 8;`.

## Method, from projects on other compilers

- **Classify before working** (lemiur's `wall-identifier` skill; the order matters, do not call a
  function class N while class N-1 still differs): (1) the multiset of out-of-line calls differs: an
  inline boundary or an incomplete body; (2) the counts of blocks, branches or returns differ: a
  source construct (exit style, loop form); (3) counts and branch sequence agree and operand order,
  spills or registers differ: the shape checklist, then machine search; (4) identical once masked:
  a wrong referent, not code generation.
- **Recover helpers as a pass of its own** (lemiur's `helper-recovery`): statements below the
  abstraction level of their neighbours (another class's array indexed in place, a repeated field
  path, a scoped block with its own locals, a clamp or range check) are an expanded inline or macro.
  Evidence is repetition across sites. Restore it in the owner's header, apply it at every site, and
  require every matched function to stay matched. A helper "called twice, not cached" is the original.
- **Similar-function lookup** (`ethteck/coddog`: `match`, `cluster`, `submatch`): rank the already
  matched functions by code similarity to an open one, and find shared runs of instructions, so the
  matched one's source shows the studio's form for the same code.
- **Machine search** (`simonlindholm/decomp-permuter`, lemiur's `permute`, NFSHS-PSX-decomp): a graded
  score (a register difference costs far less than a missing instruction); several independent starts;
  keep a frontier of the few best DISTINCT compiler outputs (different text giving the same code is one
  state); start from the simpler body, with stand-ins stripped; read what moved across the frontier and
  write the source a programmer would, never the machine's text. Only for class (3) above.
- **Solve the allocation in the compiler, then search the source** (`moozilla/boktai3-decomp` PR 214):
  an instrumented compiler reports priorities and takes pins; a solver finds which change gives the
  target bytes and says it in source terms; edits are then enumerated and ranked by what remains.
  Needs the compiler's internals: for bcc32 5.02 a debugger hook, or a lift of the compiler to C as
  `sp00nznet/bcc55-recomp` did for 5.5.1 (bcc32 and ilink32 to native C, identical objects on six
  programs; Windows host only, alpha).
- **Run the compiler without wine** (`decompals/wibo`): a minimal loader for 32-bit command-line
  Windows tools; decomp.me runs its Windows compilers through it. Not known to run bcc32 5.02.
- **Cooldown** (romdev's `plan`): a function drops in rank after repeated passes without progress and
  returns only with a stated new lever.
