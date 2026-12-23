# Task note: regrouping files into the original's translation units

An original translation unit is one contiguous run of code (functions in source order, which is
address order), one data block (initialised statics in definition order, then its string pool in
order of first use), one BSS block, and a `_STCON0_`/`_STDES0_` pair that builds exactly the
globals with constructors defined in it, in definition order. Units that included the
header-static headers open with their "series" of small static functions
(`lessons/structure.md`), so a series address marks a unit start; a unit without one ends at its
`_STCON0_`/`_STDES0_`. Finished examples: `ssVehicleModule.cpp`, `tank.cpp`, `ssCloakSubsystem.cpp`,
`ssWeapon.cpp`, `turret.cpp`.

**Map first.** `bin/ssm map LO HI` (what of ours sits in a range, by file, with series and unit
ends), `bin/ssm outline FILE` (a file's items with address and verdict), `bin/ssm data FILE`,
`bin/ssm data 0xVA N`. `state/functions.tsv` in your worktree is as of your starting commit:
`bin/ssm scan --check --out DIR` writes a current one to your scratch directory.

**One fold at a time, verified each time.** Record the head of the target file's pool
(`bin/ssm data FILE`) before folding anything in. Then, smallest contributors first:
1. `bin/ssm move SRC DEST NAME... --dry-run`, then without `--dry-run` (NAME as `ssm tu` prints
   it, or `0xVA`, or an inclusive `LO-HI`; an overloaded name is refused: use its address). It
   moves whole functions with their comments, markers and `// OPEN:` lines, byte for byte, to
   before the first function of DEST with a higher address, and compiles and judges both files.
   That placement is right when DEST is already in address order; where it is not, say `--after
   NAME`. A comment block that a helper separates from its function goes with the function. It
   lists what the moved text uses that DEST lacks (helpers, macros, types, statics) as a `--with`
   list: add `--with NAME...` and they travel too, each before its first user (copied when SRC
   still uses one). It names SRC's include lines and leading `#define`s that DEST lacks and the
   moved text may need (series headers among them), and where a static table sits in the
   original; add only what is needed (an extra header adds literals to the pool). It does not move
   registration macros: move those by hand (`ssm outline` gives their lines). `ssm move FILE FILE
   NAME` reorders within a file; `ssm outline FILE --order` gives the commands. The undo of a move
   is `git checkout`, not a move back.
2. Read what `ssm move` printed for both files: a `GONE 0xVA NAME` line is an address the last
   scan matched for either file that neither matches now (a series or `_STCON0_` that no longer
   places), including a SRC left with no functions. `bin/ssm scan --quick` gives the same for
   every file you changed or deleted, in seconds.
   Neither sees a file you did not touch whose calls now point at something that moved: run
   `bin/ssm scan --check --base HEAD` (about 25 s) before each commit.
3. Commit. If a fold makes a matched function or a `_STCON0_` stop matching and you cannot see
   why within a few tries, undo that one fold, note it, and go on.

No change inside any function body, except a renamed file-local helper or a call switched to the
header's series function. A DIFF function moves with its `// OPEN:` line untouched.

What bites (each is a line in `lessons/structure.md` or `lessons/data.md`): a registration macro
(`IMPLEMENT_PERSISTENT_TAG(S)`) emits `getClass` and the tag object where it stands; a `static
inline` helper must be defined before its first user; a header's `const long double` or `static
const` object lands in every includer's `_DATA`; a unit with no strings has no `_DATA`; a foreign
function between a unit's series (or its last function) and the rest shifts every later address;
a helper that duplicates a series function under another name is deleted in favour of the
header's; a `static` helper needed on both sides of a cut loses its `static` and gets a header
declaration; two globals at one address are one global; a global belongs to the unit whose data
or BSS range holds its address, at its place in that unit's order.
