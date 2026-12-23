# Task note: the 1.004 build

The tree builds `Starsiege.exe` 1.003 byte for byte (`bin/ssm scan` reads 16531 MATCH, 0 open).
The same tree is now to build 1.004 as well (Aug 13 1999, two months later; `reference/exe/README.md`). You work
on that. Read `AGENTS.md` first: everything there holds, with what follows on top.

## Two builds, one tree

- `bin/ssm --build 1004 CMD ...` is every `ssm` command against 1.004's original: `scan --check`, `tu`, `diff`,
  `try`, `target`, `data`, `next`, `map`, `outline`. Its state is `builds/1004/state/`, its link order
  `builds/1004/link.order`, its scratch its own. Without `--build` every command is the 1.003 build's, as before.
- The 1.004 build compiles with `-DSTARSIEGE_VERSION=1004`; the 1.003 build does not define it. What 1.004
  changed is written as

      #if STARSIEGE_VERSION >= 1004
         float newMember;                   // what it is, and what in 1.004's code says so
      #endif

  (an undefined macro reads as 0). Keep the conditional as small as the change: a member in a class, a
  statement or an argument in a function, with `#else` for what 1.003 had instead. Never two copies of a whole
  function where a few lines differ: `ssm try`, `outline` and `move` read the text, not the preprocessed text.
  A whole function that 1.004 adds or drops is conditional as a whole.
- Our code IS 1.003's, so `bin/ssm --build 1004 diff FILE NAME` (ours against 1.004's original) is the diff
  between the two releases for that function, and `bin/ssm --build 1004 target 0xVA N` beside
  `bin/ssm target 0xVA N` is both originals. A difference there is the studio's change, not a compiler
  puzzle: the register and shape work is done. Write the change a programmer made (a member added, a test
  added, an argument added); if a function then differs only in registers, the change is written in another
  form than theirs, and AGENTS.md's loop applies.
- An address marker for 1.004 is `//@1004 0xVA`, on a line of its own beside the function's `//@ 0xVA` if it
  has one. `//@ 0xVA` is 1.003's and is not read by the 1.004 build; never change one.
- Names for what 1.004 adds: Tribes (`<tribes>`, a later version of the same engine and of the game code's
  relatives) often has the member or the call; the shipped scripts name data fields. Otherwise name it from
  what the code does with it, and say in the comment what the evidence is.
- **`<tribes>` is the only Tribes text to use**, for names and for how the studio wrote things.
- **Both gates, before every commit and at the end.** 1.003 must stay exactly what it is:

      bin/ssm scan --check --base START                  # +0 addresses matched, -0 regressed, 0 open
      bin/ssm --build 1004 scan --check --base START     # -0 regressed; the + is your work

  A change that costs 1.003 one function is wrong however much it gains in 1.004. Commit `src/` only.

## What the baseline says (`builds/1004/`, regenerated at each merge)

`changes.tsv`: every DIFF function of the 1.004 build, `layout` (the same instructions, only numbers differ:
member offsets, sizes, constants: a class changed, not the function) or `code` (instructions differ: `same` of
`original` instructions agree). `pairs.tsv`: for the layout ones, each number pair (ours -> 1.004's) with the
source line that produced the instruction and how many functions show it. A member's new offset is read off the
lines that name it; where a class's shift starts (the last member that did not move, the first that did) is
where the new member sits. A header-static function that no longer matches is LOST in every unit that includes
its header (six of them make 660 of the 792 LOST rows), so one header fixes a hundred rows.
