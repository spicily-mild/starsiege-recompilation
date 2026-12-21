# Task note: DIFF functions

Your functions (the coordinator's list follows this note) compile to code that differs from the
original's. Done means MATCH; a better layout-blind score is worth keeping when the source reads
no worse.

**Budget per function** (measured over the DIFF sessions of 2026-11-25 to 12-01: a matched function
took about 20 tool calls on average; of the functions that passed 35 calls in one session one matched;
`ssProjectilePointVisibleToLocalView` took about 140 calls over six sessions and is still DIFF). At 20 calls on one function,
if the layout-blind score has not risen in the last 8, write its `OPEN` line and go to the next; if it
is still rising, 30. The coordinator's list may set other numbers.

**Far from the original, or small: write it again from the bytes.** A function under about 70% layout-blind,
or one short enough to read whole (`bin/ssm target 0xVA N`), is wrong in structure, not in registers:
describe the original in words first (loops, branches, what is read once into a local and what is
re-read, call order, frame), then rewrite ours to that. Six functions at 38% to 66% matched this way
in two sessions on 2026-12-01, at 5 to 19 calls each.

For each function, in the order given:
1. Read its `// OPEN:` line if it has one. A `tried:` entry is a hint, not a proof: it was measured
   alone, often against an older body, and several matches came from forms such a list named. Put
   the cheap ones (an early return, a setter or accessor inline, a one-line reshaping) into your
   first `ssm try` grid together with your own ideas; do not re-run the expensive ones.
2. Look for the studio's own text before changing anything: the matched twin in this tree
   (Tank/Herc/Flyer, read/write, pack/unpack, inspectRead/inspectWrite pairs) and Tribes
   (`<tribes>/program/code/`, `<tribes>/darkstar/`; grep by class and method
   and by the function's string literals and constants). Diff the two texts line by line.
   `bin/ssm similar FILE NAME` finds the matched relatives by the original's code itself: the most
   similar matched functions (a twin, a sibling class's override) with their file and lines, and
   each run of 8+ instructions the open function shares with matched code, with the source lines
   that made it there (often an inline's expansion: write the same call). Its second ranking
   (`features`: callees, field offsets, constants, blind to registers and order) finds twins whose
   allocation or statement order differs (`Turret::setTarget` for `Vehicle::setTrackedTarget`);
   about a third of what it lists is only the same class's fields: read before trusting it.
3. `bin/ssm diff FILE NAME --layout --hunks 40` (an overloaded name by its address) beside
   `bin/ssm target 0xVA N`. Take the hunks one at a time. `grep -rn "<what the hunk shows>" lessons/`
   before working on a difference: the topic files are keyed by what the diff shows.
4. Test with `bin/ssm try` (grids with `--alt`, statement orders with `--permute`), not by
   edit-and-compile. Keep a change when the layout-blind score rises and the frame (`add esp,` at
   entry; the exact score) does not move away from the original's.
5. What kind of difference, in this order (each is seconds; read what it says before the next):
   a. **Bytes first** for a function under about 90% layout-blind, or one nobody has read that way:
      `bin/ssm target 0xVA N` beside ours, and describe the original in words (loops and which side
      tests, what is read once into a local and what is re-read, call order, the frame) before any
      `try`. Most matches of the last week came from that description, not from a grid.
   b. `bin/ssm diff FILE NAME --flow`: does ours COMPUTE what the original does (BSim's data-flow hashes,
      blind to registers and order). `same computation` (or `same up to the frame`) means the logic is
      right; otherwise it names each value one side computes and the other not, with the original's
      address and our line, first those computed a different number of times (`original 2 x LOAD(
      (EAX + 0x200) ); ours 1`: the original re-reads the member where ours keeps a local). Start with
      the lines not marked `[inherits a difference below]`. Set aside, not findings: indirect-call
      arguments, the frame, unresolved referents.
   c. `bin/ssm diff FILE NAME --class`: the wall (`calls` or `branches` is logic; `registers`, or an
      effective match "renaming only / operand swaps / moved instructions", is allocation and
      schedule), what each side computes alone, a switch's case-to-arm mapping, and each loop's
      stepping pointers: "the compiler's" means the source indexes `a[ i ]` with a plain counter and
      the pointer is the compiler's induction pointer; "the programmer's" means a `p++` in the source
      (`lessons/control-flow.md`, the stepping-pointer checklist).
   d. If the coordinator's sweep left a chain file, apply it first (`bin/ssm try FILE 0xVA --variants
      CHAIN.txt --apply min`) and read what it changed. Then `bin/ssm try FILE NAME --shapes --climb
      --beam 3` (an overloaded name by its address): the function's equivalent forms, generated,
      compiled and compounded (`bin/ssm try --shapes x` lists the kinds; the head of `ssm/shapes.py`
      says what each does; this week's: calllocal, a call's result in arithmetic named, `Int32 length
      = strlen( buf ); .. length - 1`; floatrecip, floatassoc; structcopy's RectI corners, `q =
      r.lowerR;`; then gatenest, the last test of an `&&` nested; earlyblock, `if( c ) return; rest` ->
      `if( !c ) { rest } return;` in a case arm; chainsplit's split moved back to a cast; ctorargs;
      declswap; accessortemp; splitcounter, a function's `int i;` given to one loop as `for( int i = 0 ..)`;
      unwrapblock, wrapblock, bodydecl: a declaring block's scope labels taken away or made, step 5f;
      declmove, one declaration moved within its run: the frame's slots and the scratch round follow it;
      reread, a local holding a member read put back as the member read again at each use, `T *t; if( ( t
      = type ) != 0 ) .. t->x` -> `if( type ) .. type->x`: the second read costs no code but keeps its base
      live, Reactor::capacity; `--flow`'s "original 2 x LOAD(..); ours 1" names the local and the command;
      also a member's address or a reference, `ESDamage *damage = &vehicle->esDamageRecord;`, with two tests
      reading it joined, `if( !A ) continue; if( B )` -> `if( A && B )`: the address is shared only inside one
      condition, ssAreaRunPartDestructionWalk; calllocal also names a call compared in an if, with ONE top
      local for every if comparing it, and a call passed as an argument, `{ T *m = getManager(); Play( m, ..
      ); }` in a case arm, updateArtilleryState, which needed both together and two plain Play and an
      unused local gone: one climb step does not reach it; `--within FIRST-LAST` keeps a climb to those lines).
      A rise labelled `locator: the rewrite adds N instructions at its own site` is the cut moving, not the
      rewrite: read it as "one more entry" and find the natural one (step 6e). A MATCH is the answer; a rise is the body to work on (`--apply climb`, then read it:
      keep only what reads as the studio's code). `shapes.UNSAFE` kinds (`cacheunsafe`, `swapunsafe`,
      `guardpullunsafe`, `getterlocalunsafe`, `decrcmpunsafe`, `rereadunsafe`, `forwhileunsafe`: a do or tail-break
      loop form that assumes the loop runs once) are asked for by name and their labels
      say what to check; locators and `shapes.INERT` kinds by name only, and a locator is never kept.
   e. The signs that are not registers: three `mov r,[..]; mov [..],r` through one register is a
      struct assignment; a value copied to a temporary before a call is a by-value cast or an inline's
      parameter; slot order is declaration order; a member loaded afresh for each test is one `||`;
      re-shape every `if` chain whose jumps go to one label (one `--variants` block of its shapes).
      `bin/ssm try FILE NAME --probe-accessor` routes each read or store of another object's member
      through an injected member inline: a rise says the original used the class's accessor there
      (it names the class's own; never kept). A form an `OPEN` line calls "tried, worse" can be half
      the answer: apply what the signs support, then probe again on that body.
   f. When only order differs (`--class`: moved instructions; every register and slot right, one or two
      instructions in another place): `bin/ssm diff FILE NAME --unscheduled` (ours with the scheduler off,
      and per hunk `emission` or `scheduler`) and `bin/ssm live FILE NAME --scope` (each label of a block
      that declares, a for header that declares; the scheduler crosses none). A `!` line names the block
      whose label the original's order crosses, a `*` line one whose label bounds a window in another
      order (a candidate: an emitted order looks the same): try `--shapes unwrapblock,bodydecl,forscope
      --climb` first (Herc::locoTestImage, GuiEncyEntry::drawControlBorderBox, WaitRoomDelegate::load
      matched so); a `?` line (weak) says the original may have a label ours lacks (wrapblock, the
      declaring forms). `--unscheduled` cannot show a cut window: a hunk it calls emission can still be
      a label's (lessons/registers.md, "One instruction out of place").
6. When only allocation is left, by what the tools say (`lessons/registers.md`, "The allocator", has
   the counting rule; `reference/BCC32-ALLOCATOR.md` has how each tool reads bcc32):
   a. `bin/ssm live FILE NAME --against`: each register's occupant after every statement with the
      original's beside it, the model's weights at the top. Where they disagree is where to look;
      `ssm live --sub OLD NEW` (or `ssm try --live N`) shows a variant's without editing.
      `bin/ssm alloc FILE NAME --against` gives the compiler's own counts.
   b. `bin/ssm alloc FILE NAME --solve` ranks the priority changes that give the original's bytes
      ("self must outrank n: it is 2.00 short"); `--solve --source` compiles the shape rewrites that
      move those counts. After a `--rewrite SPEC` proof (MATCH), run `bin/ssm alloc FILE NAME --source
      --target-from-rewrite 'SPEC'` (or `--target 'x>y'`) before looking for source by hand: it combines
      the weight-only rewrites the model says give that table, and its "left:" line is the OPEN line's
      units. Then `bin/ssm try FILE NAME --probe`: a hit names the variable the original
      weighs more, a locator, not a fix; work the checklist in `AGENTS.md` ("Scope", (a) to (g)).
      `--probe-address` (`(void) &x;` per local): a rise says the original keeps x in its stack slot
      because its address is taken (an assignment in a condition, a `&x` argument, a reference).
   c. When every named candidate has the original's register and a scratch register is one place off
      (ours EDX where the original has EAX: a loaded member, a zero, a vtable pointer, a `bool`), run
      `bin/ssm alloc FILE NAME --scratch`: the first request where the round parts, and why (a
      candidate the original names: `T v = <expr>;` just before its use, `predlocal`, `fieldlocal`,
      `readlocal`, or the value requested just before it; one request more or fewer since the last
      restart: `chainsplit`; a restart: `condassign`).
   d. When the layout-blind score is complete (only stack offsets differ) or the frame is 4 bytes off,
      run `bin/ssm alloc FILE NAME --frame`: each home with why it is in memory, beside the original's
      offset, and the first slot where they part. A frame verdict names where the layouts part by
      pairing uses; when it says a record "pairs with several offsets" the original has one variable
      per block (declare it in each arm). Treat a claimed large home with suspicion and check the
      original's use of that offset (`ssm target`) before believing it: four of eighteen verdicts were
      mispairings before the 2026-12-02 fix.
   e. When the table has more than 31 entries, the cut decides who is a candidate at all, both ways:
      `--solve` says "the table has N entries and only 31 take part: one candidate fewer gives .." or
      "the cut, the other way: X is #k of N and may fall below the cut in the original". The locator
      method: a machine one-use local (`(void) &x;`, an extra copy) that matches marks where the
      original has a named value ours lacks, or lacks one ours has; find the natural value there (a
      call's result, a dimension, a looked-up object) and write that, never the locator.  For a large table:
      `ssm alloc FILE NAME --cut` FIRST (about a minute): every entry inside the cut out, pads at three places,
      the entries just below it in, all scored in one batch.  "ONE ENTRY FEWER" (any `-cN` is MATCH): the original
      has one local fewer; its candidate pairs (two locals of one type, lives apart, one register first) are what to
      merge: `ssm try FILE NAME --shapes samereg,sharedcounter --climb --beam 3` takes them first (a free
      function's cast `task` local listed as a member candidate: make it a member, by hand).  "ONE ENTRY MORE":
      a phantom or a split variable (below).  "A TIE": an entry below the cut outranks #30.  "the cut does not
      bind": skip this step.  Then `ssm alloc FILE NAME --table` (creation order cN, the tie group at the cut, each weight chain); decide the
      original's picture (`--propose` drafts it from `--frame` and the pairing, once from two paired uses and
      once adding the single-use homes, both scored; outs that are exactly the last above the cut come as pads);
      PROVE it with `--rewrite 'c13@25,-c56,-con'` (the table written in the compiler, the object scored;
      `pad@P` is one entry more at P and nothing else: the source then needs a record made there, e.g. a named
      control pointer or a loop's own counter, or one with NO code at all: a local assigned and never read, a
      `const` integral local, an inline's local folded to a constant (a PHANTOM entry, which `--table` marks in
      ours; reference/BCC32-ALLOCATOR.md "Phantom entries")); only then look for the source that gives those weights.  `--ranges` says why a candidate inside the cut got the register it got.
   f. What the verdicts have meant in source, case by case: `lessons/registers.md` ("Probe hits",
      "Locals that should not exist", "Locals that should", "Scratch registers: the round") and
      `lessons/frames.md` ("How bcc32 lays a frame out", "Where each local goes"). Grep them for the
      verdict's words before inventing a form. A `(void) x;` is never left in a function that still
      does not match.
7. Stopping on a function: leave `// OPEN (pass N, <model>): <what differs>; tried: <what you ran>`
   above it (N is one more than the line you found, 1 if there was none). Write the text you tried,
   not a category (`if( !a || !b ) return 0;` before the loop, not "early returns"), and whether
   it was tried alone or together with another change.

Do not commit a stand-in to get a match: no never-read local (unless the original's frame has the
dead slot and a twin shows what it was: say so in a comment), no `(void) &x;`, no `volatile`, no
assignment inside an argument, no comma expression, no pointer local that only reorders
instructions, no helper inline before you have searched the headers and the unit's matched
functions for one that does the same. A new inline you believe in goes under "Forms I am unsure
of" in your report.

A new local must not take the name of a member, a parameter or an outer local that later lines use:
the later use then means the new local (`Point2I position( .. );` in a control's method made the
final `resize( position, .. )` pass the local, and the score still rose). Read every later mention
of a name before you declare it.

An assignment inside a CONDITION is not a stand-in: `if( ( obj = findObject( name ) ) == 0 )`,
`else if( ( x = findDirective( .. ) ) != -1 )`, `return ( cmp = stricmp( a, b ) ) == 0 ? .. : ..;` are
the studio's own idiom (54 sites in Tribes' game code, 77 already here). Try it where the original
keeps the assigned variable in a stack slot and reloads it: in Borland C++ 4.5 that form keeps the
variable in memory where assign-then-test keeps it in a register (`reference/OTHER-PROJECTS.md`
lists this and the other hypotheses taken from projects on related compilers; each is unproved on
5.02 until a function here matches from it).
