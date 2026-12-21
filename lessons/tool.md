# The tool

Headings: Scores · try and sweep · Markers and placement · What tu does not show · ssm data --why · move

## Scores

- "N of M" falls on a correct change that moves a stack slot or a jump target. Steer a large
  function by the second number, and read `ssm diff --layout` (the diff with layout taken out).
- `ssm diff` prints six hunks; `--hunks N` or `--full` for more. No need to pipe it.
- `ssm diff --arms` compares a `switch` arm by arm and reports arms out of order.
- `ssm diff NAME --at` with an ambiguous name compares every candidate at that address: read the
  name on each result line. Two overloads share a name: give `ssm try` and `ssm diff` the function's
  address (`0xVA`) in place of the name.
- On a loaded machine a compile can fail once; `ssm` retries. If a file is still listed under
  "boundaries inferred", rescan before believing its rows.

## try and sweep

- `ssm try` compiles variants from copies; do not edit, compile and `git checkout` by hand.
- `ssm try --alt OLD A B --alt OLD2 C` tries every combination; `--within FIRST-LAST` when OLD
  occurs elsewhere in the file. A variants file does the same for multi-line text (`||||`).
- `ssm try --with ALT.cpp` scores a whole alternative version of the file; use it for a structural
  rewrite (a block turned into a call, declarations moved, arms deleted to bisect), and `--apply
  ALT.cpp` to adopt it.
- `ssm try --probe` puts `(void) x;` at the function's end and after each variable's first and last
  mention, so it probes parameters and locals in scope there; a mention inside a loop or one branch
  must be placed by hand.
- `ssm try --each REGEX REPL` and `ssm sweep` try each site alone. Sites that help alone can differ
  together: after `--apply`, check with a scan. `sweep --apply` refuses a rewrite that moves the
  size away from the original's, but can still be fooled inside a large switch: check `--arms`.

## Markers and placement

- A `//@ 0xVA` marker binds to the next definition below it, including a macro's `getClass`.
- A compiler-generated `_STCON0_` has no source line, so no marker can place it.
- A static or unnamed-namespace function is placed only by adjacency to a matched neighbour.
- A `//@` marker in a header on a template claims the address for every instantiation: write a
  non-template definition in the .cpp instead (`structure.md`).
- Fixing a vtable can move a 6-byte `getClass` stub to another address; the gate reports that as a
  regression even when it is a correction. Say so in the report; do not hide it.

## What tu does not show

- `GONE 0xVA NAME` in `ssm tu` (`REGRESSED ... nothing at this address` in `scan --quick`) after a
  move -> the last scan matched NAME there and nothing of the file places there now: a header-static
  series cut off from the unit's first function (a registration macro, a helper or another unit's
  function emitted between them), or a `_STCON0_` that lost a global and matches a few bytes later.
  A file checked alone believes the last scan's address only for a function another file refers to;
  its own statics, unnamed-namespace members and uncalled functions are placed afresh, as the full
  scan places them. (ssSoundTrigger: the tag macro above the series; ssDamageCtor: its `Random` moved out)
- A fold leaves the source's series addresses with a file that is deleted or has no functions left.
  `tu` on the file that took the functions in counts those rows as its own when it has functions
  of those names (`GONE ... for game/code/X, deleted or left with no functions`). `scan --quick`
  counts a deleted file's addresses as owed by the changed files. `ssm move` runs both checks over
  SRC and DEST. A row for a function the file no longer has (moved out) is a `note:`, not a GONE.
  (ssBeamRenderImage into ssBeam: the tag macro between the series and `render`, 10 regressed)
- What a file checked alone still cannot see: a function in an untouched file that now refers to
  something that moved. The full `bin/ssm scan --check --base HEAD` before you commit a fold.
- To see why a series will not place: compile the file and print each unit's offset in the object
  against the image's gaps; the unit whose gap to the next function differs holds the cause.
  (ssSoundTrigger)

## ssm data --why

- `ssm data FILE --why` lists each item of `_DATA` (statics, then the pool) with the line that
  emitted it and, for a header, the `#include` chain that first reached it (from cpp32's
  line-marked output), lines the items up with the original's data and says why the first
  difference is: a header literal the original's unit lacks (drop that include), header literals in
  another order (which include must come first), a header object in `_DATA`, a literal first used
  earlier or later, bytes the original has that ours lacks. `--why ALTFILE` asks the same of a
  candidate version of the file, compiled from a copy. A string's origin is the first literal of
  that text after the previous item's: one that occurs many times (`""`, `"%s"`) can be credited to
  an unused inline's copy.

## move

- A comment block with a `//@` marker, an `// OPEN:` line or the function's name, separated from
  its function by a helper (static inline, `#define`, struct, static table), goes with the
  function; the helper stays unless `--with` names it. `--dry-run` prints both.
- `--with NAME...` takes outline names (static helpers, macros, types, statics), puts each before
  the first moved function that uses it, and copies instead of moving when SRC still uses it. The
  "uses ... not in DEST" hint ends with the `--with` list to paste.
- The "SRC has what DEST has not" lines are a guide, not a list to add wholesale: a header named
  there declares an identifier the moved text uses; a series header or a leading `#define`
  (`SS_TS_CAMERA_GETTOS_REV1`) changes the code without any name in the moved text using it.
  (ssBeamRenderImage into ssBeam: `render` DIFF until the define came first)
- A static table's line gives its range in the original and whose data it is by the last scan: a
  range inside another unit's data says the table belongs to that unit.
- `ssm move FILE FILE NAME` reorders. A reorder can change the string pool's first-use order:
  `move` prints the pool from the first string that moved, before and after.
