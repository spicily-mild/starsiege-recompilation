# Handoff

Written 2026-11-16, updated the same day after the first verification pass. Read `README.md`
first, then `PROCESS.md`.

The dated log below cites files that are not in this repository: the per-round task notes
(`rounds/*-2026-*.md`), the sweeps' outputs (`reference/shapes/sweep-*.tsv`, `.chains/`,
`exhausted.tsv`) and the batch runs' tables (`reference/alloc/*-2026-12-0*.tsv` and `.chains/` but
`solve-source-tables-2026-12-03.json`, a test's fixture; `reference/flow/`; `reference/rounds/`;
`reference/v1004/`; `reference/image/functions-2026-12-09.tsv`). They recorded work on functions that
all match now; what they found is in this
file, `lessons/` and `reference/shapes/kinds.tsv`.

## Where this came from

`<starsiege-rebuild>` is the earlier attempt. Its per-function compile was fast, but every
change went through a link, a name-keyed pairing against the linked image, and a multi-hour
"candidate" cycle. This project replaces that with a matcher that decides from object files alone.
The old repository is untouched and is still the place to look for history, notes on individual
functions (`fixes/queue/`), and Borland codegen findings (`docs/agents/borland-pitfalls.md`,
`docs/agents/codegen-idioms.tsv`).

`src/` here is a copy of the old repository's working tree `src/` taken 2026-11-16 (branch
`session/2026-10-27`, near commit `6fe38c6aa`). One file has been changed since:
`src/game/code/ssInitializeServer.cpp` (`SSTimerSet::addObject` now matches; two `//@` markers).
The two trees will drift; nothing syncs them.

This directory is a git repository since 2026-11-16; the first commit is the tree as handed over,
with `state/` committed so each commit shows what it gained or lost.

## State

    functions: 16531 MATCH  0 REF  0 DIFF  0 LOST  0 EXTRA  (0 open)   (180 COPY, 669 UNUSED)
    .text: 2908160 of 2908160 bytes are ours (100.00%): functions 2881734, padding 21378, import thunks 1900, section fill 3148
    image (the last link, current): .text 0 and .data 0 bytes differ; as linked .text 0, .data 0; the file is identical
    ssm image: file: identical (3545600 bytes, sha256 7dde1c9cfbdd71839d2b2fdd689b93c01fd8b1ce988c11a837f71ed33a6c185b)

**2026-12-15: the 1.004 build is its original, byte for byte, from the same tree** (`bin/ssm --build 1004 scan`:
16694 MATCH, 0 open; `link`, `image`: `file: identical (3615232 bytes, sha256 59f6d94e...2e37)`). "2026-12-15:
1.004 closed" below has what the last steps were. Both releases also come out as Dynamix's own with the
`dynamix` config (`scripts/ssm_config.py`; README.md, "Status").

The counts in the dated sections below are those the work was measured with, against other copies of the six
engine libraries: 16522 for 1.003 and 16844 for 1.004 there are 16531 and 16694 with the libraries this
repository links (`scripts/fetch_libs.py`).

**2026-12-09: the built and linked file is the original, byte for byte.** The last steps that day: two more unit
merges and a generated constructor read from the relocation table's order, the seventeen server settings as one
object `gServerSettings` (`reference/image/README.md`, "The relocation table's order"), and the maintainer's rulings on
the last five functions, each a statement proved necessary and written plainly with a comment above the function:

- `&newGui;` / `&newContent;` first in `InputConfigDelegate::` and `MapViewDelegate::onNewContentControl`, and
  `ssProjectilePointVisibleToLocalView`'s parameter as `const Point3F *point` with `&point;` after the offset: a
  pointer parameter whose address the original takes and drops (`reference/BCC32-ALLOCATOR.md`, "Every address node").
- `Canvas *root; HelpCtrl *hc;`, never used, in `SPMainDelegate::onNewContentControl`'s scramble block (an 8-byte
  home in the original's frame; the names are a guess).
- a bare `manager;` before the append in `registerOrReplaceEntry`.

These five are the only exceptions to the 2026-11-25 rule against statements that exist for the bytes alone.

**Open, by the maintainer's ruling of 2026-12-09:** the stamp (`ssm/stamp.py`: 294 fields, 40,731 bytes set from the
original after the link: 41 time stamps and the bytes ilink32 leaves holding its buffers' contents) "stands for now",
to be REVISITED once it is known whether the final image runs.

**The built exe runs (2026-12-09, wine 8.0, Xvfb, Mesa's software GL; `scripts/run_exe.py`).** Three images went
through one scripted scenario in a private copy of the game: the original, our stamped link (the same bytes: `cmp`),
and our `--no-stamp` link, the image as ilink32 writes it (6,578 bytes differ from the original, all inside the
stamped fields). The scenario: start, intro, `exec("server.cs")` with the training1 mission from the telnet console,
the client connected to that server (the waiting room), JOIN GAME clicked, the mission's world rendered (a free
camera over the terrain with the editor panel, as the original does in this setup), then `listObjects()` on server
and client. Result for both of ours against the original: the process alive at the end, no access violation in
wine's log, the console transcript identical (190 lines, both object lists), and every screenshot identical pixel
for pixel (waiting room, world). A control (the old project's `rebuilt.exe`) fails the same comparison. So the
stamp is not needed for the image to run; it is needed only for the file to be the original byte for byte. Whether
it stays is the maintainer's call. NOT covered by this run: sound (a null ALSA device), a herc spawned and driven,
combat, the campaign and its scripts, the shell's other screens, the mission editor's tools, Glide and Direct3D,
network play between two machines, real Windows. Two faults seen are the ORIGINAL's own in this environment, not
ours: without a wine virtual desktop it faults in `SimCanvas::surfaceChanged` (no surface on a bare X root), and
with `-s prefs.cs` in `SimWinConsolePlugin::endFrame`.

As handed over it read 13623 MATCH, 230 REF, 1080 LOST, 72.98%. No source changed since. 130
functions went from MATCH to REF as the matcher learned to check three things it did not (see
"What MATCH did not cover"); of the 1,080 LOST, 297 are now EXTRA and about 80 are DIFF with an
address found by resemblance or from a calling function. Every EXTRA function has since been removed
from `src/` or folded into its callers (below), and the first agent pilot added 37 matched
addresses.

## Removing the EXTRA functions (2026-11-17)

No function is EXTRA now. No matched address regressed at any step, and the matched byte count
did not change.
- 247 were deleted by script (commit `3258ad0`, about 7,100 lines in 52 files), and 19 more that
  became EXTRA once `PlayerManager.cpp`'s boundaries were exact.
- The old project's link-pull mechanism went as a whole: about 40 one-byte `ss_force_*` stubs,
  their declarations, their calls from `main.cpp` and the pull pointers in `ssJoinEvents.cpp`.
  The original has none of it, and this project links nothing yet.
- About 20 were removed by hand: engine functions of classes the image lacks, six `operator new`
  adapters and their declarations in eleven headers, two persistent-tag registrations.
- Five helpers were folded into their callers: `ssBeamSetSortValue`, `ssDamageNodeNameForKind`,
  `ssRunEndMission`, `ssConsoleEndMission`, and the shared body of `ssSSSetEnabledStateA`/`B`,
  which the original emits twice (each is now 95 bytes, the original's size, and DIFF at its
  address). Two callers score lower after the fold, because the helper happened to steer
  registers: `ESBeam::buildLitRenderImage` 318 to 290 of 511, `Damage::linkShapeNode` 60 to 57 of
  82. In both the original has no call where the helper was.
- Three kinds of row are no longer called EXTRA, because there is no function to delete:
  `_STCON0_`/`_STDES0_` (compiler-generated from the file's statics with constructors), an
  out-of-line copy of a header inline, and a function with no room that something still refers
  to (`PlayerManager::setCdAudioCycle`). They are LOST with that reason attached.

Measured before exact boundaries were added, by origin of the matched bytes: game source 21.2%,
engine source 47.8%, prebuilt libraries and Borland runtime 2.9%. Game layer
`0x410000-0x4b0000`: 38.5% matched. `state/gaps.tsv` lists the 1,033 uncovered ranges.

Timings on this machine (8 cores): one file 1.0 s; scan with nothing to compile 16 s when written,
27 s now (lining up DIFF callers runs `objdump` a few hundred times); everything from scratch
about 90 s.

## What has been verified, and how

- **Against the old project's table** (`scripts/xval_old_pairs.py`): where the old table says
  bytes-identical, `ssm` says MATCH at the same original address for 11,359 functions, REF for 107,
  DIFF for 17, and has no unit there for 553.
- **Wrong callees are caught**: `ssSSFindEntryById` is byte-identical to a thunk at `0x0047c674`
  whose original calls `Timer::reset`; it reports REF, not MATCH.
- **Line records (`-y`) do not change code**: 665 of 666 objects equal the old production objects.
  The exception is `main.cpp`; cause not investigated.
- **Debug records (`-v -vi`) change code in 3 files** (`PlayerManager`, `simVolumetric`,
  `toolPlugin`), so the twin's function list is carried over by its fixups, with the plain object's
  line records settling a boundary where the code changed length (`bcc._carry`). Every file has
  exact boundaries since 2026-11-17; which three files differ changes with the headers.
- **The loop works on a real function**: `SSTimerSet::addObject`, 5 of 24 instructions to MATCH in
  two edits.
- **The 269 functions `ssm` calls MATCH and the old table calls differing**: every one opened,
  one explained row each in `scripts/xval_269.tsv` (`scripts/xval_269.py` regenerates it; 267 rows
  now, two functions have since gone to REF under the data check). Each row was disassembled on
  both sides: 26,285 original instructions, and in 249 rows every one is reproduced. The other 18
  rows (15 functions) differ in 1 to 9 instructions, and every one of those is an operand into the
  file's own `_DATA`/`_BSS`: the function is consistent with itself, but implies a different base
  for the file's data than most of the file does. The code is the original's; the operand bytes
  will not be until the file's data layout is (open work 4). The rows were also compared with the
  old project's linked image `build/pin/rebuilt-preadopt-n9.exe`, the one its table was scored
  on. None is a false MATCH in the bytes:
  - 72 UNKNOWN rows (fewer functions; one function can carry several rows): "site anchor" rows
    for trace points, never a function comparison. For 66 the old image at the row's rebuilt
    address equals the original outside operands; the other 6 give a mid-function site or another
    function's start as the rebuilt address, so there is nothing to compare from there, and the
    function `ssm` matched is in the old image by content.
  - 148 STRUCTURAL with no byte score: never compared. 138 are statics (`static:<file>` in the
    table), which the old link map cannot locate; all 138 are in the old image by content. The
    other 10: four 6-byte runtime stubs, six whose source changed after the image was linked.
  - 25 STRUCTURAL and 13 ALIGNED with a byte score (D2 to D104): the old tool's own `s0.compare`
    was rerun on all 38 and gives the same scores today. Every byte it counts (68 sites) is a
    relocated address used as the immediate of an `add` or `sub` (`add eax, offset table`) or, in
    one row, a call inside a jump-table region. Its header says immediates of arithmetic are never
    masked, so these are that tool's blind spot, not differences. Five of the ALIGNED are Borland
    runtime members, which cannot differ from themselves.
  - 11 DIFFERS: ten had their source fixed after the n9 image was linked (the commits say "Match
    ..."). The eleventh, 0x006b4628, was paired by the old table with a different function
    (`ssAiEvaluateNetworkNodes`); `BayesNet::EvaluateNetwork` is what matches there.
- **References, through a real link**: for every MATCH function found in that linked image, each
  call and data operand was resolved by the linker and compared with the old table's pairing of
  original and rebuilt addresses. 54,518 references checked, 666 disagree. All but 6 are calls to
  `Vector<T>::resize` instantiations that match at one original address, 0x00402830 (below); the
  other 6 look like the same thing and were not all opened.
- **Mutation test** (`scripts/mutate.py`): 341 mutants that compile and change the function's
  object code (138 constants, 82 swapped callees, 121 reordered statements; two seeds). 340 left
  MATCH. The survivor changed a string literal, which nothing checked. After the fix below, 24 of
  24 string mutants that reach the object drop to REF (16 more sat in assert messages the release
  build compiles out). No mutant stayed MATCH under `ssm tu` that dropped under `ssm scan`.
  Rerun on the final tool (seeds 7 and 8, all four kinds): 220 and 212 effective mutants, none
  stays MATCH under `scan` or `tu`. A string mutant counts when the function refers to the changed
  literal; a literal passed to an empty inline (`CheckBounds` in `ts_shape.cpp`) is in the file's
  data but no code refers to it, so no function verdict can see it (data comparison, open work 4).
  The first of those runs showed a broken copy of a matched function reported as EXTRA
  (`mungeOutsideBits` in `itrportal.cpp`, whose twin in `interiorPlugin.cpp` keeps the address
  matched). A function that resembles code in the image is now DIFF at that code, never EXTRA.
  Two later runs found two more real holes, both fixed (below): a swapped call between two
  functions of one file, and an index changed on an uninitialised static. On the final matcher,
  seeds 10 and 11: 238 and 222 effective mutants, none stays MATCH and none becomes EXTRA.

## The first agent pilot (2026-11-17)

Three workers, each in its own worktree on one file, working only from `AGENTS.md` and
`PROCESS.md`, 45 minutes allowed, no Ghidra (the daemon was down).

| file | open before | moved to MATCH | minutes used | left |
|---|---|---|---|---|
| `engine/Dgfx/code/gOGLTx` (mostly REF) | 9 | 9 | 14 | 0 |
| `game/code/esNavMarker` (small DIFFs) | 8 | 6 | 24 | 2 DIFF at 253/258 and 52/53 |
| `game/code/ssWeaponArray` (mixed) | 24 attempted | 15 | 30 | 2 improved, 7 no gain |

- **Throughput**: 30 functions matched in 69 worker-minutes, about 26 per worker-hour, including
  14 minutes spent waiting for three concurrent first scans (4.5 minutes each instead of 90 s).
  All three stopped early because
  they had no untested idea left, not because time ran out: what remains in those files is
  register choice, and the rate on that will be far lower.
- **Merged result**, checked independently of the workers' reports: +37 addresses matched, none
  regressed, +10,424 matched bytes. Every DIFF function was scored (original instructions
  reproduced) before and after: 8 better, 1 worse by one instruction (`WeaponArray::inspectRead`,
  which its worker reported).
- **Does it read as human code**: yes, and better than before. The matches came from replacing
  hand-expanded field arithmetic, view casts and wrapper structs with the engine's own inlines and
  real types. Across the pilot's diff 16 `void *` uses and 3 unions went away and none was added.
  Judgement calls the workers flagged themselves, for review: an unused `const int maxTexUnit` in
  the inline `setTexUnit` (matches; name and use are a guess), two inline setters inferred from
  codegen alone (`Projectile::setDamageScale`, `Weapon::setAmmoCount`), and one cast
  (`*(const Point3F *) descriptor->positionOffset`) where retyping a field was left undone.
- **What the brief lacked** is now in `AGENTS.md` ("What usually works", "Scope"). The tool gaps
  all three hit are fixed: `ssm data` shows original data, `ssm scan --base HEAD` compares with
  the committed state instead of the last scan, `ssm next` no longer lists members of the prebuilt
  libraries as source work.
- **Not fixed, from their reports**: see open work 3.

## The second agent pilot (2026-11-17, Opus workers)

Same brief and setup as the first, changed in three ways: the workers ran on Opus, the files were
picked for having many DIFFs rather than near misses (mean instructions reproduced 42%, 68%, 71%),
and 90 minutes were allowed. No Ghidra again.

| file | open before | moved to MATCH | minutes used | left |
|---|---|---|---|---|
| `game/code/ssCameraOrbit` | 10 DIFF | 9 | 31 | constructor, 129 to 217 of 292 |
| `game/code/ssShippedProjectile` | 15 DIFF, 1 REF, 3 LOST | 16, plus 1 new function | 48 | 1 DIFF at 338/345, 2 new constructors at 66/71 and 69/74 |
| `game/code/ssSubsysSensor` | 20 DIFF, 1 REF, 3 LOST | 12, plus 1 in another file | 61 | 3 DIFF, improved; 7 forwarders deleted |

- **Merged result**, checked independently: +39 addresses matched, none regressed, +21,016 matched
  bytes (71.00% to 71.72%). Of the DIFF functions still DIFF, 20 score better and 3 worse.
- **Throughput**: 39 addresses in 140 worker-minutes, 17 per worker-hour. Per function that is below the first pilot's 26 per hour, but the functions were
  larger and further off: matched bytes per worker-hour are the same, about 9,000 in both rounds.
  Functions at 1 of N, 22 of 186 and 210 of 467 reached MATCH. All three workers again stopped
  early, with only register allocation left.
- **What the matches came from**: the same as before (engine inlines, real types), plus three new
  kinds. Forwarders that are not functions were deleted and their callers call the real function.
  Missing code was written (a missile loop, a constructor pair, a setter). Real logic errors were
  fixed (`Projectile::unpackMovementUpdate` did not add the correction to the position and
  cleared the wrong flag). 24 `void *` uses and 3 `volatile` went; none was added.
- **A side effect, fixed**: adding a member to `ssVehicleShipped.h` made the debug twin of
  `PlayerManager.cpp` differ from the plain compile, so its boundaries fell back to inferred. The
  two objects differed in 17 bytes of one function: debug flags keep a dead 12-byte local, so the
  frame size and the stack offsets after it change and nothing moves. `bcc._shape` now asks for
  equal section lengths and fixups, not equal bytes. `PlayerManager` and `toolPlugin` have exact
  boundaries again (only `simVolumetric` does not); two "matched addresses" in `toolPlugin` that
  were tail pieces of an inferred split, not function starts, went away with no byte lost.
- **Judgement calls flagged by the workers, for review**: `SimGui::HudManager::get()` and
  `setViewportFlags(bool, bool)` as static members (names invented; nine files changed);
  `BitStream::writeNormalVector` defined in `bitstream.cpp` (it was declared and never defined, and
  its address is in that file's range); two globals moved into `ssShippedProjectile.cpp` to give
  its data the original's order, and `#include <simTerrain.h>` put first for the string pool;
  six `projectile.h` fields retyped `bool`; `SSControlAxisMode::operator=` written by hand;
  `ground = ground + 1.0f` and `isLocallyOwned() == false` kept because the plainer form differs;
  one statement order found by trying all 24.
- **Acted on**: `AGENTS.md` has the new source-shape rules and the forwarder and missing-function
  rules. Its commit step said `scan --check`, which writes no state, so two workers committed stale
  `state/` once; it now says `scan --base HEAD`. `ssm target` and `ssm data` accept a hex size.
- **Not acted on**: workers share one scratchpad directory and one overwrote another's script;
  `ssm diff NAME --at` with an ambiguous name compares every candidate at that address; the "N of
  M" problems already listed under open work 3.

## How to run a round

Changed on 2026-11-17 after reading the traces of the first 24 workers (about 6,000 tool calls).
What they showed: 11 of 24 workers wrote their own variant-testing harness and 60 scratch scripts
re-implemented a layout-blind diff; 908 source edits went through inline scripts against 64
through the Edit tool, which caused most of the 87 harness refusals; a first scan cost 4.5 to 9
minutes per worker; there was one full scan per commit (290 in all); seven reports presented the
same lesson as new; every worker stopped at 30 to 60 of its 90 minutes with "register allocation
left", and nothing went back to those functions. What exists now, in answer:

- **Tool**: `ssm try` (variants, combinations, statement orders, scored from copies), `ssm diff
  --layout / --arms / --arm N / --summary / --hunks N`, `ssm scan --quick` (the changed files only,
  2 s), a content-keyed object cache that a new worktree seeds from the main checkout (first scan
  26 s), `ssm lesson` (an inbox all checkouts on the machine share). The source is LF throughout.
- **Brief**: `AGENTS.md` (the loop and the ten rules that pay most), `lessons/` (everything else,
  by topic, keyed by what the diff shows), `rounds/brief.md` (the task note; fill in FILE or JOB).

**The check round (7), two workers, against the mean of the earlier 24**: tool calls 103 and 200
(257); inline-script edits of source 4 and 10 (40); harness refusals 1 and 2 (3.6); full scans 2
and 2 (12); minutes to the first compile 0.8 and 0.0 (5.8); tool output read 186k and 190k
characters (403k); `ssm try` used 16 and 74 times, own scripts
run 0 and 2 (40). The file worker matched all 5 open functions in 9 minutes. The second pass
matched 5 of 8 functions that had been given up as "register allocation only"; in each the cause
was a source shape. Two workers are not a measurement, and the file may have been an easy one.
What the round showed is still wrong: both workers used the session's scratch directory, not a
directory in the checkout (the brief now says so); neither used `ssm scan --quick` (they committed
source and ran one full scan at the end, which is the saving that mattered); every `ssm diff` was
still piped through `head` or `sed`; the second pass still copied source files aside 21 times to
generate variants by script, so `ssm try` wants a way to generate variants from alternatives per
position (a grid), not only pairs and permutations.

Changed after the check round: `ssm try` has a grid (`--alt`, or `||||` in a variants file) and
`--within`; `ssm diff` prints six hunks unless asked for more; `ssm scan --quick` is out of the
worker brief (it stays for merges and header changes); the brief makes "register allocation" a
claim that needs a `ssm try` run behind it; second passes go from every third assignment to every
other. **Not yet measured**: whether the process or the file made the check round fast. The next
round should give the file slot something of known difficulty (a file whose functions an earlier
worker left far from matching, such as `ssBeam` after the helper fold, or `ssVehicleShipped`), and
its trace should be compared on the same measures as above.

**Round 8, the second check.** The file slot got `ssBeam`, picked for difficulty (7 DIFF at a mean
of 66% reproduced, one at 290 of 511): all 7 matched, plus 2 in `ssBeamRenderImage`, in 15
minutes. The second pass matched 6 of 9 listed functions and 2 more elsewhere from
the same causes; for 5 of the 9 the earlier "register" conclusion was wrong. Over both check
rounds that is 11 of 17 functions recovered. Traces: the grid was used (`--alt` 9 and 37 times,
`--within` 29); piped diffs fell from 82% of calls to 17% and 58%; the file worker made no
inline-script edit, no copy of a source file and no refused command. Not fixed: the second-pass
worker prefixed 210 commands with `cd <worktree>;` (the cause of its 2 refusals), ran 13 scripts of
its own and 7 full scans. The task note now puts the no-`cd` rule in its first step.
A technique worth keeping from that worker: the **probe**. When two registers are swapped, add
`(void) x;` for one of the variables; if that matches, the original uses `x` once more, and the job
is to find the natural use (it found a member function that way).

**After round 8** the tool gained `ssm sweep` (one rewrite, from `lessons/rules.tsv` or given as
REGEX REPL, tried at every site in every function that does not match yet), `ssm try --each` (the
same within one function) and `ssm try --probe` (`(void) x;` per variable). Workers now commit
`src/` only; `state/` is written at the merge. `scripts/trace.py ID ...` prints the
trace comparison; run it after every round. A PreToolUse hook (`.claude/settings.json`, which git
ignores, calling `rounds/no_cd_hook.py`) refuses a command that starts by `cd`-ing into a worktree.

The first sweep of the five starting rules: 720 sites tried in about 16 minutes, 19 rewrites kept,
13 DIFF functions better by 280 instructions in all (`Tank::unpackUpdate` 298 to 413 of 657,
`SimStarField::render` 381 to 448 of 675), none worse, no address regressed, none reached MATCH.
**The first version of `--apply` was wrong**: it wrote every site that helped alone, by the
layout-blind score, and 93 rewrites together left 8 functions worse by 654 instructions against
215 gained (73 "gains" sat in one 47 KB function). It was caught by re-scoring every DIFF function
and reverted. `--apply` now adds rewrites one at a time, best first, on top of those kept, and
keeps one only if its function scores no lower both ways. Keep the re-score as the check on any
bulk change: the address gate does not see a DIFF function getting worse (open work 3).
A sweep rule is worth adding whenever a worker reports a rewrite that is mechanical; the rule set
is small because regexes over C++ are crude, and that is the limit of this approach.

**Round 9.** File slot `ssVehicleShipped`: 6 of 11 open functions matched in 38 minutes, two more in
other files, persistence split into `ssVehiclePersist.cpp`; 3 DIFF left, each better. Second pass:
6 of 10 matched, 3 improved, in 32 minutes; the earlier conclusion was wrong for 6. Over three
second passes, 17 of 27 given-up functions matched. Every DIFF function was re-scored: 6 better by
196 instructions, none worse. Traces: no `cd` prefix in either (210 the round before; the hook
never had to fire), 6 and 2 scans, `--each` 8 and 1, `--probe` 4 and 1, `ssm sweep` unused by
workers (it is the coordinator's). Still there: the file worker edited source by inline script 28
times and never used the Edit tool; the second-pass worker ran 26 scripts of its own and copied
source aside 15 times, all for structural rewrites of a function that no substitution expresses
(vertex blocks to `v.set(...)`, moved declarations). Wanted next: `ssm try --with ALTFILE`, scoring
a whole alternative version of the file. A lesson recorded as fact was wrong (unused locals and
stack slots; corrected in `lessons/registers.md`): lessons are workers' conclusions, and a later
function can overturn one. Two rules from the round were swept (25 sites): no site helped.
Second passes need not be a separate kind of assignment any more: assign files by open bytes
whether or not they were worked before; the `// OPEN:` lines carry the notes.

**From round 10 the workers are Sonnet** (the maintainer's choice) and the loop is: merge, evaluate
(`rounds/merge.sh` re-scores every DIFF function and prints the trace column), make an improvement
only if the evaluation shows it is needed, close the round (`rounds/close.sh`), launch the next.
Sonnet workers so far: 14 to 33 minutes a file, about half the open
functions of a file matched, no function elsewhere made worse; they split and merge files to the
original's modules unprompted. Reviewed and not acted on: they still edit source by inline script
(the harm, refusals, is gone); three "rule candidates" that are not mechanical. Acted on:
`ssm data FILE` (workers were loading the tool's modules to dump their own object's data).
Open observations: workers skip the probe/permutation rule about one time in two; a probe that
hits (`(void) x;` gives MATCH) without a natural form has now happened three times
(`applyDamageMaterialOverride`, `ssAiComputeBearingToTarget`, `isVehicleDefAvailable`) and the
natural form is not known. For review: `updateVehicleStatsDisplay` matches with an assignment
inside a `min()` argument, which reads as a contortion.

**Rounds 12 and 13 (Sonnet).** ssCameraFly + ssTankLoco: +2, with large functions much closer
(`SimCameraFly` constructor 447 to 582 of 584). ssTriggerCommand again: +1. simGuiPersTags: see
below. Two findings changed the procedure. First, Sonnet workers stop on budget, not on ideas
(one said so: 35 minutes, untried ideas listed), so an assignment is now about five
functions, largest first, and a 9-function file is two assignments. Second, the "dead use"
signature keeps coming back: a function that matches only with a throwaway `(void) x;` at some
point, or with a declaration order that changes what the code does (`ssPostLoadoutActionEvents`,
`Vehicle::inspectWrite`, `colCollisionImpulse`, and the three listed earlier). **It is not the
compiler flags**: `scripts/flags.py` compiled `ssTriggerCommand.cpp` under 29 variants (-O1, -Od,
-Ox, -Oa, -Oi, -Z, -r-, -rd, -Os, -Ot, -3/-4/-6, -K, -b-, -d, -k, ...) and none matched one more
function or reproduced one more instruction than the flags in `ssm.json`; several are no-ops and
the rest are far worse. It is not asserts either (`AssertFatal` expands to `{}` in this build).
The best remaining guess is a call to an inline that is empty in the release build (a debug print
or trace taking the variable), which would count as a use and emit nothing; untested.

**Assignment by function size (from round 14).** At 79.94% the unmatched 583 KB is: DIFF 518 KB
in about 800 functions, LOST 91 KB, no source 72 KB under 1,362 starts (194 of them next to
`ssShellControls`, 96 next to `simGuiPersTags`, 59 next to `ssGuiCtrlSmall`), REF 56 KB. The 50
largest DIFF functions hold 209 KB (7.2% of the image) and the 150 largest 326 KB. File rounds had
drifted to small leftovers, at one to three addresses and under 0.1% each, so a worker now gets
two or three of the largest DIFF functions, whichever files they are in (list them with
`awk -F'\t' '$2=="DIFF"' state/functions.tsv | sort -t$'\t' -k3 -rn`). A structural lead waiting:
the four `GuiVehCustController` members at the end of `simGuiPersTags.cpp` (0x004f2978 to
0x004f3234) belong in `ssShellControls.cpp` between `updateVehicleStatsDisplay` and `onPreRender`;
moving them should turn `onMessage` (944 instructions, all equal) from REF to MATCH.

**Rounds 14 to 17 (Sonnet).** Assigning the largest DIFF functions paid at once where the function
had a plain error (`SimGuiConsolePlugin::handleInput`, `MissionPlugin::consoleCallback`,
`HudMtrWeapDisplay::onRender` and `GuiVehCustController::onMessage` matched: 80.37%), and then
ran into file layout: `Vehicle::explode` had 918 of 919 instructions and was REF because its
strings sat 0x400 bytes early. The cause is that our files are not the original's modules, so the
scan now writes `state/data.tsv` (where each file's data sits in the original), `ssm data FILE`
names the other files claiming the same data, and `scripts/modules.py` lists the groups (23 when
written). Done since: the Vehicle module (`ssVehicleModule.cpp`, code 0x004685a4 to 0x0047b758,
data from 0x006d9284, all 51 references on one base), `PlayerManager.cpp` with two files merged in
(252 references on one base; the 8 EXTRA helpers moved to the excluded harness or deleted),
`ssVehCustController.cpp`. A module's text also holds functions from other files of ours whose
strings sit in its pool; they have to come too. Module work fixes layout and gains few addresses
at once (1 or 2 a run); it is what lets the functions in it reach MATCH afterwards. One matcher
change came out of it: in the data check a string item ends at its NUL (three or more printable
bytes), since what follows in the pool is another literal; it changed one verdict in the tree.
For review, forms committed to make a pool come out right: `"\0"` for an empty string where the
original has two NULs, an unused `const char *unusedEmpty = "";`, and never-read locals in
`isVehicleDefAvailable` (`campaignOnlyCopy`), `ssAiComputeBearingToTarget`,
`ssAiComputeDistanceToContainerBounds`, `Vehicle::unpackUpdate` and `WaitRoomDelegate::load`.

**Rounds 18 to 24 (Sonnet), 80.79% to 81.48%.** What moved things:
- `PlayerManager::processEvent` (6.8 KB) matched once a `volatile` local was removed: one
  `volatile` in a function reverses the argument load order of every call in it. The old project
  used it to force spills; `bin/ssm sweep no-volatile` finds the uses left. Where the spill is
  needed, `(void) &x;` on the locals reproduces it without the side effect (two uses, for review).
- Files brought to the original's modules: `ssHercPlugin.cpp` split from `ssSquadOrder.cpp`,
  `ssServerCommands.cpp` reduced to the `ESBasePlugin` module (two files merged in, seven
  functions moved out), four shell-delegate modules. `scripts/modules.py` also lists the files
  that have another module's pool start (`.sae .dtb .dtf`) inside their data; its count is an
  upper bound.
- The two big callbacks: `HercPlugin::consoleCallback` at 4182 of 4286 layout-blind, 40 of 46 arms
  equal apart from layout; `ESBasePlugin::consoleCallback` frame now equal to the original's
  (wrong array sizes: 256 for 64, 64 for 12), 10377 of 12765 exact, 7 of 165 arms differ, three of
  them only in a call to the original's 0x0042488c.
- Large functions matched outright: `Flyer::unpackUpdate`, `TSControl::setupCamera`,
  `HostDelegate::buildHostScreenControls` (one declaration moved, found by `--permute`).
- `scripts/near.py` lists DIFF functions that differ in layout only or by at most three
  instructions (34 and 82 functions when written; the list is noisy, a third are not frame
  problems); one pass over it matched 6.
The dead-use form is settled as `(void) x;` with a comment, which the tree handed over already
has in fifteen places; never-read local copies committed before that are listed above for review.
Workers also introduce small static inlines to reproduce a by-value parameter copy (four in
`ssPartDestruction.cpp`, `Flyer::decodeAimPitch`/`Yaw`, `ChatPlugin::postEventTo`): names invented.

**The shipped image was built with debug records (`-v -vi`), found in round 25.** Four functions
of `simVolumetric.cpp` had every instruction right and a frame exactly 100 bytes short. Under
`-v -vi` an inline that yields a `BitSet16` temporary reserves a 100-byte area nothing reads;
Tribes' own makefile (`darkstar/makes/BORLAND.MAK`) has `-v`, and its release object of the same
file has the larger frame. So `-v -vi` is now in `ssm.json`'s flags for every file: the whole tree
gives the same verdicts except +1 in `toolPlugin` and +3 in `simVolumetric`, and nothing regressed.
This is the reason three files' "debug twin" differed from the plain compile all along: the twin
was the right object. With the flags in, an object carries its own function list, so `bcc` no
longer compiles a twin (`_own_procs`): a full rebuild is 40 s instead of 73 s, `ssm tu` 1.1 s.
The earlier flag test (`scripts/flags.py`, 29 variants) had not included `-v`; it does now.
A worker had matched `drawCube` with 25 unused `float` locals standing in for that area; that was
not kept, and the function is now 689 of 696 from the real cause.

**Rounds 25 to 31 (Sonnet), 81.65% to about 82.4%.** The near-miss lists (`scripts/near.py`, from
`scripts/score.py`: layout only, within 3, 4 to 10, 11 to 25 instructions short with layout
ignored) were the most productive assignment so far: three runs matched 28, 13 and 24 functions.
Almost none were register problems. The causes were wrong constants and strings, logic that
differed (a field from the wrong object, an extra store or event arm, a missing early return, a
null check the original lacks), assert line numbers, `switch` bodies out of order, members typed
`float[3]` that are `Point3F`, view structs in place of the real class, and helpers in place of
engine inlines. The 11-to-25 band gave 2 of a dozen tried; its largest entries are functions
already worked two or three times. A second measure then set the order of work: 77 files with open
functions had never been edited (61 KB open), against 352 KB open in files already worked; first
passes match about half of what is open, so those files go first (two batches so far).
Settled by test, so nobody repeats it: no form of `ShapeInstance::getNode` or the vectors'
`operator[]` gives the `shl; add` node address without regressing matched functions (up to 27
addresses); in a `ShapeInstance`-derived member the fix is to index `fNodeInstanceList` directly.
An inline getter that returns by value must be `const` for its temporary's slot to land right.
Waiting: unions pairing a float with its bits in shared headers (`turret.h`, `herc.h`,
`ssVehicleShipped.h`, `ssSubsystemRecords.h`); `ssDynamicDataCollections.cpp` is two original
modules (ScanX at 0x52e..., Encyclopedia at 0x554...) and needs splitting; `//@` markers have no
effect on template or inline members.

**Opus reviews (from round 33).** The maintainer's rule: when a Sonnet worker's output is questionable
(source that is not what a person writes, or repeated failure on one thing), an Opus agent reviews
that work and changes it. First review: about thirty stand-in forms committed to reach a match.
Standard applied: natural form first; keep only a plain idiom with direct evidence (`(void) x;` on
a clean probe hit, a reversed comparison, a local the original really stores to or has an empty
slot for, a small inline the bytes show and no header has); remove the rest and leave the function
DIFF. Outcome: a natural form was found for 8 (among them `Vehicle::unpackUpdate`, 5.7 KB, now
MATCH from `Sfx::Manager::Play` at two sites); 4 never-read locals became `(void) x;`; 3 invented
inlines were replaced by ones the headers already had; `(void) &x;` in `GuiCompList::setSelected`,
the assignment inside `min()` in `updateVehicleStatsDisplay` (MATCH back to DIFF, accepted), two
frame-slot locals and a pointer local were removed. Its findings are in `lessons/registers.md` and
`lessons/inlines.md`, and the task note now forbids the stand-ins. Still unexplained: a used `""`
followed by an unreferenced `""` in the pool before two calls to `ssPostReferencedChatMessage`.
Queue for the next review: `Point3F scratch` in `Flyer::applyMovementForces`; the functions three
workers have failed on (`ESBasePlugin::consoleCallback` arms 19, 62, 105; `HercPlugin::consoleCallback`;
`GuiCompList::setSelected`; `WaitRoomDelegate::load`; `Tank::unpackUpdate`).

**Second Opus review (repeatedly failed functions).** None of six reached MATCH; two real causes
were found (`GuiCompList::setSelected` 989 to 1110 of 1114: four label pointers share one
variable, as the three bars already did; `Tank::unpackUpdate`: one decode inline per width gives
each conversion its slot) and `Flyer::applyMovementForces` went from MATCH back to DIFF with its
never-read `Point3F scratch` removed (the original has 12 unused bytes just above `up`; nothing
natural found). For `ESBasePlugin::consoleCallback` it showed by deleting arms from a copy that
case 19 depends on the temporaries of another arm's `SSSetWalk` loop, an invented iterator struct
that `HercPlugin::consoleCallback` uses too: its real form is the open question for both big
callbacks. That is what led to pointing workers at the Tribes source
(`<tribes>/darkstar` and `program/code`, now in `AGENTS.md`): the same studio's next
game, with the engine and close relatives of most game classes, where the set loop is the plain
`for( SimSet::iterator itr = ...begin(); itr != ...end(); itr++ )`.

**Rounds 35 to 40 (Sonnet), module work, to 83.61%.** Files brought to the original's modules:
`main.cpp` (the whole module, code 0x00401218 to 0x004026b4, all 19 functions MATCH; the first
file that is an original module end to end), `ssScanXFile.cpp`, `ssEncyclopediaFile.cpp`,
`FearDynamicDataPlugin.cpp` (three files merged), `ssCampaignState.cpp` (five files merged and
functions from five more), `ssGuiCompList.cpp` (three files and part of a fourth), and
`ssShellControls.cpp` cut into about twenty module files (`ssPilotSummary`, `ssTextList`,
`ssServerInfo`, `ssPlayerInfoController`, ...). Typical gain 11 to 24 addresses a run, from REF
functions whose bytes were already right. Invented code removed along the way:
`EarthSiegeGame::consoleCallback` (the vtable shows no override), a duplicate resource-type class,
two plugin overrides. Missing code written: `ESMain::startGame`, eight
`GuiPlayerInfoController` members. Waiting: `WaitRoomDelegate::onMessage` is 1,100 bytes in the
original and 71 in ours, its arms hidden in invented helpers whose strings pollute the pool; the
`SSCdRomInfo` constructor's two reset inlines are guessed; `ESBasePlugin::consoleCallback` case
19 and `HercPlugin::consoleCallback` cases 23/24 each keep a temporary in a register that the
original spills (three passes, two by Opus: parked).

**Rounds 41 to 47, to 84.45%.** Module work thinned out (16 to 25 addresses a run fell to 2: four
overlap groups are left, `ssHercObject`/`ssHercPlugin`, `ssHudManager`/`ssHudLayout`, the three
`base.cpp` variants, and one that is only rounding); what pays now is DIFF functions nobody has
tried. `scripts/near.py` marks the ones that already carry an `// OPEN:` line: Sonnet on untried
functions matched 27 of 40, 10 of 20, 12 of 21 and 10 of 23; on already-tried ones 0 of 7, and
those go to Opus (3 of 8, each from a real cause: `postCurrentEvent( id, event )`, a `Point2I`
cursor, a font local). About 445 KB of the unmatched code is in the DIFF functions, most of it in
functions over 95% right; the two console callbacks are 64.5 KB of that, and
`ESBasePlugin::consoleCallback` hangs on case 19 alone (its spilled temporary is the missing frame
slot that puts 157 arms off by layout; five passes, parked). Dead mentions: workers took to keeping
`(void) x;` on a probe hit; an Opus review replaced seven of twelve by the real shape (`&&` against
nested `if`s, a trailing `break;`, a free function that is a member, an engine inline for a cached
local) and AGENTS.md now requires those checks first. A later pass rewrote 33 of the remaining 44,
but mostly as a bare `x;`, which is right for an unused parameter and still a stand-in for a
local: eleven `(void)` lines and those bare locals remain to be explained. Open tool items:
`ssm try --probe` only tries the end of the function (loop bodies and either side of a call are
done by hand), and one worker reported `--variants` blocks scoring +0 without applying (unchecked).
`rounds/usage.py` reads the usage meter (hooks refuse every Bash call and worker launch when the weekly figure is over the threshold, and when it cannot be read).

**Rounds 48 to 64, 84.5% to 89.0%.** What paid, in the order found:
- *Code nobody had written* (about 70 KB uncovered at the start; `state/gaps.tsv` minus the DIFF and
  REF functions gives the ranges): whole modules written from the vtables and Ghidra
  (`GuiEncyEntry`, `GuiScanxEntry`, `GuiAddrList`, `GuiServerInfoList`, `GuiActionList`,
  `GuiActiveArray`, `SimSoundTrigger`, `HudMtrIntDamage`), about 300 functions. What is left
  uncovered is small and mostly generated: 5 KB of import thunks (314 `jmp [IAT]` stubs after the
  runtime library: linker output, not source: how they count toward 100% is undecided), template
  instances, static constructors.
- *The header-static series*: four headers (`ssSubsystemQueries.h`, `ssControlAxisQueries.h`,
  `ssSensorQueries.h`, `ssRunTimer.h`, some modules add `ssChatFlood.h`) define `static` functions,
  so every original module that included them opens with the same ten functions (armor-first or
  axis-first include order). About 116 sites; adding the includes matched some 300 functions, and
  a series address is a reliable module start: files were cut and merged on it (`ssVehicleNet`,
  `ssSquadCommand`, `ssWeapon`, `ssPlayerList`/`ssServerList`/`ssPhoneList`, `ssHudElementTable`,
  ...). A series stayed LOST while the function after it was DIFF (then: `HudMtrRadar`'s
  constructor, `ssChooseUnoccupiedDropPoint`, `Tank::processCollisionImpacts`, and the tank and
  `ssVehicleModule` files, which still mix modules); since 2026-12-01 (night) a module's leading run is
  placed from a DIFF function after it when every function of the run has the original's bytes there.
- *REF functions* (bytes right, reference wrong): all data and structure: a static in the wrong
  module, initialised against uninitialised, a wrong initial value or literal text, include order.
- *Opus on what Sonnet had failed on twice* (the maintainer's rule): about 60 functions matched in six
  passes, each from a source shape, never from "register allocation". The shapes are in AGENTS.md
  "Lessons". The mechanism behind the stubborn rest: Borland gives ebx/esi/edi to about the 30
  heaviest candidates of the whole function, so one arm's spill is decided by another arm's
  weights; in `ESBasePlugin::consoleCallback` (49 KB) arms 19, 62 and 105 are one such cut-off,
  held by the GetLeader, fadeEvent, isGroupDestroyed and objectsWithinRadius arms (six passes;
  parked with that written above the function).
- Sonnet on DIFF functions is used up: untried ones matched about half, once-tried ones 3 of 22
  and then 0 of 16. Sonnet still pays on structure, references, missing code and clean-up.
- *Invented code removed*: EXTRA 41 to 1, LOST 543 to 311 (fixtures moved to `ssTest_model_*.cpp`
  and `src/harness/`, forwarders replaced by the real callee, `ss_probe` diagnostics deleted).
  Left LOST: helpers `PlayerManager.cpp` still calls, series waiting on a neighbour, and engine
  tool-side files that are studio code but not in the exe (`Interior/itrportal`, `Dgfx/gSGLFn`,
  `Window/gw*Proxy`, ...: not deleted on a guess).
Tool changes in these rounds (all under "fix ssm when a bug is found"): a template's copies count
as one witness when a symbol is placed; a reference landing on another copy of the same template
or type information is accepted (mutation test: 111 of 111 broken functions still caught);
`ssm try --probe` also tries after a variable's first and last mention; `ssm try` looks for its
text inside the named function; variants-file markers tolerate stray blanks; `ssm diff --arms`
ends the last arm at its last `ret`; `ssm diff` names the overloads it does not show; `ssm sweep
--apply` refuses a rewrite that moves the function's size away from the original's (it can still
be fooled inside a large switch: check `--arms` by hand; the `zero-then-find` rule made stand-ins
there and was removed). `rounds/merge.sh` exits 2 on a source conflict: chain the commit with `&&`.

**Rounds 65 to 71, 89.0% to 90.0%: the original's translation units.** A header-static series
address is a unit start, and a unit without one ends at its `_STCON0_`/`_STDES0_`; each unit has
one data block and one BSS block, and its static constructor builds exactly the globals defined
in it, in order. The game code was regrouped on that: Tank (five units), Vehicle
(`ssVehicleModule.cpp`: 168 functions from 35 files), sensor/AI, Herc (seven), Flyer (five),
Damage, shield, the AI task unit, seven small subsystem-record units, cloak, sensor net, weapon,
turret, dat plugin, team relation, and the GUI grab-bag `simGuiPersTags.cpp` (420 functions cut
into some thirty class files; it now holds only the registrations). 836 source files became about
600. The method that works is one source file folded at a time, `ssm tu` on both files, and
`bin/ssm scan --check --base HEAD` after any fold that moves a literal, a static, a global with a
constructor or a registration macro (`ssm tu` does not show a series or `_STCON0_` going wrong).
What bit, each a lesson now: a registration macro emits `getClass` where it stands; pool order is
include order (`<grdFile.h>` first for `.dtb .dtf .sae`); a header `const long double` or
`static const` object lands in every includer's `_DATA`; a foreign function between a series and
its unit shifts everything after; late inline virtuals are emitted after `_STCON0_`; implicit
destructors match only when the file's first users are the original's.
The regrouping matters most for what follows it: a function in its real unit sees the inlines
and declarations its original saw, and Opus passes over freshly regrouped units matched 9 (Tank
and Vehicle), 5 (Herc and Flyer), 15 (AI task and sensor) and 4 (Vehicle) functions. Still to
regroup: the stray single functions the interleaving listing names (`ssWeapon`, `ssSquadCommand`,
`ssShapeObject`, `ssDustPool`, ...), and the nine LOST helpers at the end of `PlayerManager.cpp`.
Open DIFF bytes: about 250 KB, of which the two console callbacks are 64.5 KB (parked: the
register cut-off), the Vehicle unit about 20 KB in 18 functions, `ssParseSquadOrder` 8 KB.
Rulings made: never-read locals are accepted only where the original's frame has the dead slots
and a twin shows what they were (`Herc::advanceMovementForElapsedTime`); a `(void) x;` does not
stay in a function that still does not match. Waiting on the user: the dead `"none"` default in
`Damage::printArmorAndShieldStatus` and `ESDamage::buildPartContainsDescription` (an edit a
worker was refused; both functions sit outside the Damage unit file until it is decided).
Gate change: an address counts as matched when a matched function covers it.

**After round 71: the process itself (2026-11-24).** A read-only analysis of the 32 workers of
rounds 52 to 71 (its report was kept in the session's scratch directory, not here; the findings
that changed something are in this section's rules) led to: `rounds/merge.sh` doing the
evaluation at every merge; `scripts/trace.py` counting each call once and reporting tokens by
model; the task note split by kind of job (`rounds/brief.md` plus `diff.md`, `write.md`, `ref.md`,
`structure.md`) with a call budget and a fixed report format; the lesson inbox (146 KB) and the
brief's long lesson list sorted into nine symptom-keyed topic files, `AGENTS.md` back to ten
items; and five tool changes: `ssm outline`, `ssm map`, `ssm move` (`ssm/units.py`,
`scripts/test_units.py`), `ssm data FILE --why` (`ssm/why.py`: each data item's source line and
include chain, from the compiler's own preprocessor), `ssm scan --check --out DIR`, and a fix to
one file checked alone (`ssm/xref.py`, `scripts/test_single.py`): `ssm tu` and `scan --quick` used
to trust the last scan's addresses for the checked file's own functions and so could not see a
header-static series or a static constructor that no longer places; a seed is now kept only for
a function another object refers to, and `tu` prints `GONE 0xVA NAME` for an address the file no
longer matches. Not yet measured: whether workers use the new commands in place of their own
scripts, and what a worker costs by model (`scripts/trace.py ID` after the next merges).

The coordinator's part (rewritten 2026-11-24 after an analysis of the 32 workers of rounds 52 to
71: about 9,600 tool calls; `scripts/trace.py` gives the same measures for any worker):

1. **Two workers at a time** (the maintainer's setting); refill a slot when a worker reports. The
   usage limit, not the two slots, is what limits a day. `rounds/usage.py` reads the meter and a
   launch hook refuses a worker over the weekly threshold.
2. **Route by kind of work.** Sonnet: code nobody has written (about 3 tool calls per matched
   address), REF and data work (10), regrouping files into the original's units, removing invented
   code. Opus: every DIFF function (Sonnet matched 10 of 24 untried ones, then 3 of 22 and 0 of 16
   once a pass had been made; Opus matched about half of what Sonnet had failed on). Do not give
   Sonnet a DIFF function that carries an `// OPEN:` line.
3. **Parked: no further pass without a new idea** (each has absorbed three to six passes): the
   two console callbacks (`ESBasePlugin::consoleCallback`, `HercPlugin::consoleCallback`),
   `Tank::processCollisionImpacts`, `Herc::processCollision`, `HudMtrRadar::HudMtrRadar`. They are
   whole-function register cut-offs; the notes above each say what was established.
   **Two Opus passes park a function** (rounds 73 to 77: first passes matched 17 of 37, second
   passes 0 of 4): the `// OPEN (pass N, model):` line carries the count, and a third pass needs a
   named new input (a lesson added since, a sweep hit, a newly matched twin, a regrouped unit).
   Build Opus lists from functions with no pass yet, 12 to 15 per worker, grouped by file.
4. **Regroup first, review after; never both in one unit at once.** All three merge conflicts of
   rounds 52 to 71 came from an Opus DIFF pass and a Sonnet structural pass in the same file, and
   the best Opus passes were the ones over freshly regrouped units.
5. **Short assignments.** A worker ends when its context is full (200 to 500 calls), not when its
   time is up, and every call re-reads the whole context: give five to eight functions or one unit
   and a budget of about 200 calls. The task notes are `rounds/brief.md` (common) plus one of
   `rounds/diff.md`, `rounds/write.md`, `rounds/ref.md`, `rounds/structure.md`; the prompt adds
   only the list and what is known about it. Check every path and address in a prompt against
   `state/functions.tsv` before sending it.
6. **Merge** with `rounds/merge.sh BRANCH [ASSIGNED-PATH-PATTERN...] && git add -A src state &&
   git commit ...` after the worker has reported. It gates, lists the DIFF functions that got
   worse, shows added lines that look like stand-ins and test files changed, and prints the
   worker's trace column and the usage meter: read all of it, and open the diff of anything it
   flags. It exits 2 on a conflict and 1 on a regression, so the chained commit does not run.
   Read a "regression" before refusing it: it has been a correction more than once.
7. **A send-back states the requirement and the fallback, nothing else**: "regression-free; if
   you cannot, reset to your last clean commit and say so". A diagnosis from the coordinator has
   cost more than it saved (round 67).
8. **At every merge**: sort the worker's lines from `lessons/inbox.md` into the topic files (`python3 rounds/triage_inbox.py` moves them; then read them)
   (one symptom-keyed line each, duplicates merged, contradicted ones deleted) and empty the
   inbox; add a mechanical rewrite to `lessons/rules.tsv` and try `bin/ssm sweep NAME` (check
   `--arms` by hand before applying anything inside a large `switch`). `AGENTS.md` keeps ten
   short lessons; everything else lives in the topic files, where `grep` finds it.
9. **Clean up only what has reported**: `rounds/close.sh ID` (it also stops shells the worker
   left running). Never by "branch is an ancestor of main": a worker that has not committed yet
   looks merged.
10. If the usage limit stops a worker, resume it with SendMessage when the limit resets; its work
   is intact.
11. **An edit a worker was refused is not made for it.** Surface it to the maintainer.

## Worker rounds after the pilots

The goal set on 2026-11-17 is to keep running rounds until the image is matched. Rounds use three
Opus workers (the maintainer's choice after a round of six), one file each, 90 minutes, Ghidra up
(read only, through the old repository's `tools/ghidra_live.py`; restarted 2026-11-17 under 12.1.4
after a backup, per the old `docs/agents/ghidra.md`). The brief is `AGENTS.md` plus a short task
note; each branch is merged on main with `state/` regenerated and gated against the commit before.

| round | files | addresses matched | .text after |
|---|---|---|---|
| 3 (six workers) | ssCameraEvents, aiManeuverFiring, ssShapeObject, ssMapViewSave, ssShellControls, ssTriggerCommand | +76, 1 correction | 72.67% |
| 4 | simGuiPersTags, ssDebriefDelegate, ssSquadOrder | +109 | 75.10% |
| 5 (rolling from here: a slot is refilled as a worker reports) | ssDatPlugin, PlayerManager, ssAiManeuver | +48 | 75.51% |
| 5-6 | ssServerCommands (47 KB callback: 149 of 165 arms now agree apart from frame layout; still DIFF), header statics, ssVehicleGhost | +602 | 76.16% |
| 6 | ssNavigation, template members (tagged-class registrations), ssHudMtrAimReticle + ssHudMtrRadar | +526 | 77.59% |
| 7 (check of the new process) | fearGuiShapeView; a second pass on 8 functions earlier workers stopped on | +10 | 77.99% |
| 8 (second check, after the grid mode) | ssBeam (chosen as a hard file); a second pass on 9 more functions | +16 | 78.62% |
| 9 (after sweep, probe, source-only commits, the cd hook) | ssVehicleShipped; a second pass on 10 functions of ssHudMtrRadar and one of ssHudMtrAimReticle | +14 | 78.87% |
| 10 (first on Sonnet; `ssm try --with`) | ssInputConfigDelegate (split: ssInputBindList), ssShippedCSDelegate (FearCSDelegate merged in) | +12 | 79.17% |
| 11 (Sonnet; `ssm data FILE` added after it started) | simPlanet + ssHudMtrDamage, ssShellControls again | +9 | 79.76% |

**Paused here on 2026-11-17 at the maintainer's request** (no worker running). To resume, see "How
to run a round" above. Waiting work, in the order I would take it:
- 9 EXTRA functions: eight `PlayerManager.cpp` helpers and `ssCreateActionCoordinator`. `main.cpp`
  or the excluded harness calls them, so fold them into their callers; do not just delete.
- `ESBasePlugin::consoleCallback` (47 KB, the largest open function): 149 of 165 arms agree apart
  from frame layout; our locals area is 0x10c bytes larger from about the 34th arm on.
- File boundaries. The header statics are unmatched in 59 modules and several static
  initialisers cannot be placed because our files are not the original's modules
  (`ssShellControls` spans 16; the Herc, Flyer, Tank and Vehicle modules are split into
  fragments; 17 global `Vector`s defined in `ssDatPlugin.cpp` each belong to a small unit of their
  own). Splitting and merging files to the original's module ranges is now the largest single
  lever, and it is also what open work 5 needs.
- `ssServerCommands.cpp` still lacks its header-statics includes and reordering (merge conflict).
- Three LOST codec helpers in `ssVehicleGhost.cpp` that only excluded test files call.

Round 6 notes: the 180 unmatched `TaggedClass<T>::dump` copies needed no template change. A
tagged class's `dump`/`initFields` are placed only through its vtable and that only through the
file's static initialiser, so the unit must hold the original's `IMPLEMENT_PERSISTENT_TAG` lines
exactly, in order, with the original tags; 14 units were rearranged.

Round 3 notes: `ssCameraEvents` matched everything by moving `SimCameraEasy` into its own file
(`simCameraEasy.cpp`), which the data layout required. A worker's uncommitted
`GuiActiveArray::onKeyDown` was applied although it "regresses" 0x004c7b1c: that stub is
`GuiTabCtrl::getClass` (its vtable at 0x6ed1c8 points there) and had been attributed to
`GuiFireChainController`. Workers found a debug twin can fail on a loaded machine and leave a file
with inferred boundaries; `bcc` now retries, and drops the cache record if the retry fails.

**Header statics.** About 127 original modules open with the same small functions: Borland emits
a `static` function defined in a header into every file that includes it. They are four headers
(`ssSubsystemQueries.h`, `ssControlAxisQueries.h`, `ssSensorQueries.h`, `ssRunTimer.h`) plus the
chat wrappers in `ssChatFlood.h`, matched in 68 modules so far (+594 addresses in one merge). The
other 59 need file-boundary work: one of our files spans several original modules
(`ssShellControls` spans 16) or is a fragment of one, and a copy is placed only next to a matched
first function. The worker's module list is in its report in the session log; `ssServerCommands`
was left out of that merge by a conflict and still needs its includes and reordering.

**Of the image with no source**, 314 starts (5 KB) are import thunks the linker generates and 21
(2.4 KB) are Borland runtime that `cw32mt.lib` did not match (exception handling, TLS); the rest
is ordinary code.

**What is left, by kind** (2026-11-17, at 72.67%): 876 DIFF functions hold 655 KB, 343 REF 96 KB,
682 LOST 111 KB of our code without an address, and about 128 KB of the image under 2,597 mostly
small original function starts has no source at all. The DIFF bytes have a long tail: two console
callbacks are 47 KB and 32 KB (`ESBasePlugin` in `ssServerCommands`, `DatPlugin` in `ssDatPlugin`).
Files are assigned by open bytes, not by function count.


### Rounds 72 to 77 (2026-11-24): the routing in use

Six rounds under the rules of "The coordinator's part": one Opus worker on DIFF functions and one
Sonnet worker on unwritten code, REF, structure and clean-up, in different units, about 200 calls
each. 90.03% to 90.61% over rounds 73 to 77 (MATCH 16209 to 16265, DIFF 471 to 448, REF 113 to
102), no regression at any merge.

| round | Opus on DIFF (matched of assigned) | Sonnet |
|---|---|---|
| 73 | 0 of 3 large Vehicle functions (three closer) | +6: five files put in address order, three functions written |
| 74 | 4 of 9 (Flyer, camera, AI) | +22: the unwritten ranges of 80 bytes and more |
| 75 | 4 of 9 (GUI, the two file loaders) | +14: second Tank unit split off (`ssTankImpacts.cpp`), thunks, REF, LOST helpers |
| 76 | 6 of 11 (loco twins, AI, player) | +8: the ranges of 40 to 79 bytes, a wrong vector element type |
| 77 | 2 of 13 (GUI, delegates, orders) | +4: two missing functions, eight files with no counterpart deleted |

What the rounds showed:

- **Template instances.** A round-74 worker claimed `Vector<T>::resize` addresses with hand-copied
  explicit specializations (two older files did the same). The cause was the resolver: every
  instance with generic bytes was placed on the first address holding those bytes (fourteen
  `resize`s on 0x00402830). Fixed in `ssm/match.py` (`_shared_bytes`, `_instances`): one instance
  per address, an unreferenced instance placed in the tail of the file that instantiates it, and
  the rest listed honestly as LOST "template instance" rows (68; `ssm next` groups them). All nine
  hand copies are gone. Never write a specialization to claim an address.
- **Stale `OPEN:` lines.** At least four matches in rounds 76 and 77 were forms an earlier `tried:`
  list named. A `tried:` entry is a hint, not a proof: the cheapest ones are worth one retry.
- **Twins in the tree.** A matched sibling (`HudMtrRadar::renderPercentBar` for the shields gauge,
  the Flyer for the Herc and Tank snapshot functions) settled functions at once; name the twin in
  the assignment when there is one.
- **Uncovered ranges are mostly not missing code.** Of 77 ranges handed out, about 25 held a
  missing function; the rest were type information in `.text`, template instances, thunks, or a
  function of ours that is DIFF there.
- **`bin/ssm lesson "..."` with backticks runs them in the shell.** Workers are told to use single
  quotes; the brief does not say so yet.
- **Excluded files rot.** Deleting stand-ins broke callers in `ssTest_*.cpp` and `src/harness`
  (`ssEventDynamicCastHud`, `ssConsumeInboundEvent`, `ssAllocEntryByteArray`, `ssRegionArmorCur`,
  `ssHercRegionViews`); the gate does not build them, the merge script only lists the changed ones.
- **Forms matched but left for review:** `Point3F bounced = velocity;` in `SimCameraFly::integrate`;
  six dead floats in `HudMtrShields::renderPercentGauge` (its matched radar twin has them); the
  parameter order of `GuiSlider::bindSliderToPreference`; a dead `selected = "";` in
  `IRCDelegate::preRender`; the inlines `HudBitmapCtrl::setDrawEnabled` and `StaticShape::getTeam`
  (names invented); `volatile int n` in `PlayerManager::buildScoreboardColumns` (still DIFF).
- **Engine files with nothing matched** (`itrSheetManager`, `terrData`, the `gw*Proxy` files,
  `itrbsp`, `itrlight`, `itrbasiclighting`, `itrmatrix`, `gOGLTCache`, `quat_test`, `m_reduce`,
  `c_draw`): a worker found no trace of any in the image (strings, names, bytes).

**The maintainer's rulings of 2026-11-25:**

- The engine files above are deleted (thirteen `.cpp` files; their headers stay while built files
  include them). LOST fell from 301 to 162; no address changed.
- `ssTest*.cpp`, `ssTestHarness.h`, `ssTestViews.h` and `src/harness/` are deleted: about 246 names
  they used had already gone, across 35 of 52 files. `ssm.json` still excludes `ssTest` because
  `scripts/test_units.py` writes temporary sources under that name.
- Routing: rounds run mostly on Opus now (two Opus workers in different units); a Sonnet worker
  only when clean-up, audit or unit-split work is waiting.
- 100% means the built and linked PE: the 5 KB of import thunks (0x006c5c47 on) and the dust
  unit's 34 KB of zeros between `sDustShapeByMaterial` (0x006ce908) and the dust `_DATA`
  (0x006d7018) must both be present in it. The thunks come from the link against the import
  libraries, so they are a link-step item, not source to write. The zeros have to come from a
  real object in some unit's data (not yet identified: nothing refers into the range).
- Later the same day: (1) one worker on the strongest model (Fable) is tried on the `SimCameraOrbit`
  constructor and the functions behind it, which had resisted three or four Opus passes; (2) bytes
  of the original's data that nothing refers to and no evidence explains (the dust unit's 34,424
  zeros, the 4-byte tails of five units, `RVecAlloc`'s float block) are added as plainly named
  initialised statics with a comment that their original form is unknown; (3) the unproven
  `extern Vector<const char *>` in `console.h` is to be tried and judged by its result; (4) the
  final PE is to be literally identical: the linker's noise fields and the output name are patched
  after the link, not masked; (5) comment-only scaffolding (dead `ss_probe` declarations,
  `layout-gate` markers, write-ups of deleted tests, references to old tooling and dated notes) is
  deleted; (6) `//@WRITTEN` and `// OPEN:` lines stay.
- A literal in the original's pool that no instruction refers to is reproduced by the natural
  dead statement: `const char *name = "none";` in `Damage::printArmorAndShieldStatus` and
  `ESDamage::buildPartContainsDescription` (both now MATCH inside `ssDamageCtor.cpp`), and
  `selected = "";` in `IRCDelegate::preRender`, kept with a comment that its exact form is unknown.

### Rounds 78 to 89 (2026-11-25): first passes exhausted, then the linked image

**Per function** (91.54%: 16341 MATCH, 90 REF, 184 DIFF, 27 LOST; 192 more rows are `COPY`, a
library member at an address our source matches, not counted):

- Rounds 78 to 81 gave every DIFF function in game and GUI source its first Opus pass: about 55
  matched. Second passes then matched 0 of 16 (round 82). More passes over the same functions do
  not pay; a third pass needs a named new input (the image's exact length for the function, a real
  type name from a descriptor, a new lesson).
- Layout assertions (`typedef char X[ .. ? 1 : -1 ]`, 944 of them), their helper macros, the test
  and harness files and seventeen engine files with no trace in the image were deleted: they are
  not code a person writes.
- Tool: `COPY` status; `ssm try --show N`; pass counts in `scripts/near.py`; thread-local fixups
  (the runtime's exception code now matches); no resemblance guesses for library members; `ssm
  move` across namespaces; the object cache now resolves a dependency's case on disk (a header
  spelled `simterrain.h` in an include was never seen to change: a cold rescan found no hidden
  regression).
- Open in the matcher: one mutant survives (`Glide::AddVertexV`, two stores swapped): a function
  whose three data references each imply a different base passes when the file's data is not yet on
  one base.

**The linked image** (the maintainer's ruling: 100% is the linked PE). `bin/ssm link` (4 s) links the
cached objects with ilink32 in `link.order`'s order; `bin/ssm image` compares the PE with the
original; `ssm image MODULE --why` itemises one module's size difference; `ssm outline FILE
--emitted` lists the instances an object emits; `--state DIR` measures uncommitted work. Not gated
yet. As of round 89: 0 unresolved, 0 duplicates, imports and the 314 thunks equal, 6 of 715 modules
at the original's address, `.text` -440 bytes, `.data` -34552, resources 5 of 31.

2026-12-09 (the image-functions round): `ssm image` compares every module at its ORIGINAL address
(operands taken back by their target's distance), so the measurement needs no stand-ins:

- `.text` 48432 bytes differ with the open functions at their room. They are the 69 functions and virtual
  segments that sit at another point inside their module than in the original.
- `ssm image --functions` lists them with cause and fix; `tu` and `outline` give one line per file.
- The rule and the evidence are in reference/LINK.md and `reference/image/README.md`.
- `.data` 6751 bytes differ: 6212 are bytes no record writes in three asm modules. The original holds
  ilink32's buffer there: a candidate for the stamp.
- Open:
  - the 14 bytes of three vtables' onMessage/onKeyDown slots;
  - why ssMissionBriefState's `Vector<CampaignDefinitionCount>` comes first;
  - the 9 modules whose no-link check lists items the link does not (they are left out of the one-line check).

- A module's size is its functions plus the template instances and `$vsn` thunks it emits.
  `lessons/link.md` has the rule (established by about 70 test compilations) for which unit emits
  an instance, and the header cuts that fixed `main.cpp`, the turbine/DatPlugin pair, the Tank
  pair, the HUD pairs. Type-descriptor strings in the image give the original's class names
  (`FormationDefinition`, `ComponentDefinition`, `Reactor`, `MountPoint`, ...).
- The layout first parts at `simCameraEasy.cpp`: the `SimCameraOrbit` constructor before it is 40
  bytes long (the original recomputes `&distanceAxis` for each configuration call).
- Open: `Vector<const char *>` (`editCamera.cpp` +228, `PlayerManager.cpp` -228: every unit before
  PlayerManager must complete the type; an `extern` in `console.h` fixes five units, nine subsystem
  units reach it only through `ts_shape.h`); the dust unit's 34,424 zero bytes (inside
  `ssDustPool.cpp`'s `_DATA` after `sDustShapeByMaterial`; the declaration is unknown);
  `ssServerCommands.cpp` +1024 in `_BSS`; five runtime members whose pad bytes no
  library here has; whether linker noise (232 bytes) and the output name are masked or patched.
- Resources (after round 91): all 31 from source, `.rsrc` the original's byte for byte. The scripts
  are the studio's from `darkstar` (`LSDlg.rc`, `ted.rc` with `Toolbar.bmp`, `toolPlugin.RC`,
  `BayWatch.rc` less Tribes' later `3 ICON "BayWatch.ico"`: the original has no third icon group)
  and `src/game/res/starsiege.rc` (two icons from the studio's `starsiege.ico`, as the autorun's
  `.rc` has them). `LSDlg.rc` includes a DevStudio `resource.h` that is lost; a stub stands in (the
  ids are in `ls_defs.h`). The prebuilt `LSDlg.res` is gone: the compiled one is identical.


### Rounds 90 to 96 and the Fable passes (2026-11-25)

State: 92.03% per function (16373 MATCH, 88 REF, 162 DIFF, 25 LOST). The linked PE has the
original's size (3,545,600 bytes), links clean, is named `xrBStarsiege.exe` and is stamped
(`ssm/stamp.py`: 276 time-stamp and uninitialised fields set to the original's; `ssm image` masks
nothing and ends with a `file:` line that reads "identical" when it is). `.data` and `_BSS` are the
original's size, `.rsrc` is equal byte for byte (31 resources from `.rc` sources), `.text` is 184
bytes short in 54 modules, 19 of 721 modules sit at the original's address. `rounds/merge.sh` links
and prints the image lines at every merge.

- **Data.** `ssm image MODULE --why` accounts for `_DATA` and `_BSS` too. A unit's initialised
  statics come before its string pool, so unreferenced bytes after a pool are the head of the next
  unit; the pool lead `.dtb .dtf .sae` comes from `grdFile.h`/`simAction.h` and its place from
  include order; several files were more than one unit (each unit restarts the pool). By the
  maintainer's ruling, bytes nothing refers to and no evidence explains are `sUnknownData_<unit>`
  statics with a comment (the dust unit's 34,424 zeros and four 4-byte heads).
- **`Vector<const char *>`**: the unproven `extern` in `console.h` plus `console.h` in
  `ssVehicleShipped.h` holds (editCamera and PlayerManager exact, nothing else moved).
- **The strongest model on multi-pass DIFF functions.** Two Fable workers matched 12 functions that
  had resisted three to five passes each (the `SimCameraOrbit` constructor among them). The causes
  were mostly outside the function's own text: a member's type in a shared header (`BitSet32` for an
  `Int32` flags word, `EulerF` for `Point3F` aim angles: an inline's temporaries count as register
  candidates and tip a tie), a free function that is a member (one candidate too many), compiler-made
  walking pointers written as locals. Use Fable, not more Opus passes, for functions with two or
  more passes behind them.
- **First parting of the layout**: `ssTeamRelation.cpp` (-4), caused by `registerOrReplaceEntry`
  0x0041a52c in `ssMountableTypes.cpp` (five passes; its `OPEN` line has the weight ordering). It
  decides every later address and deserves a session of its own.
- Open besides the 54 modules: `gdmanag.cpp`'s 204-byte table of graphics function pointers (the
  one `_DATA` row left); three unreferenced `xor eax,eax; ret` stubs in `ssShippedCSDelegate.cpp`;
  about 700 comment lines that still cite the old project's tooling; about a dozen names built from
  addresses without an underscore; the one surviving mutant in the matcher (`Glide::AddVertexV`).

### 2026-12-01: what a DIFF pass costs, and the method since

The rounds had become slow and costly; a better way was needed. Measured from the transcripts (`scripts/trace.py`, and calls attributed per function):

- A Fable DIFF session ran 93 to 226 tool calls, 23 to 47 minutes, and matched 1 to 6 functions (26 in seven
  sessions). Roughly 60% of the calls went to functions that ended DIFF. `ssProjectilePointVisibleToLocalView`
  took about 140 calls over six sessions and is DIFF. A matched function took about 20 calls.
- Opus given `ssm live --against` on sixteen multi-pass register-only functions matched one.
- Every match came from a source-shape fact, none from reasoning about registers.

What replaced it, each measured the same day:

- **`ssm try --shapes [--climb]` and `scripts/shapes_all.py`**: the equivalent source forms of a
  function, generated and compiled by machine. The first sweep (141 DIFF functions, 79 minutes,
  3,548 variants, no model tokens) found 8 matches and raised 40 functions
  (`reference/shapes/sweep-2026-12-01.tsv`). New candidate shapes are added as they arise:
  worker reports carry a "Candidate shapes" heading, and each new form goes into `ssm/shapes.py`
  as a kind, after which the sweep is run again. Run the sweep before assigning model passes and
  hand its matches and climbed bodies to the worker.
- **The rewrite brief with a call limit** (`rounds/diff.md`, top): describe the original from
  `ssm target` first, then rewrite ours; 15 to 20 calls per function, then an `OPEN` line and the
  next. Three Opus sessions matched 4, 4 and 9 functions (four of the nine from the sweep's forms)
  in 20 to 24 minutes each. Every match was a function with at most two earlier passes; functions
  with three or more gave nothing. So: first and second passes go to Opus with this brief; a
  function with three passes gets no further model pass until a tool or a lesson has changed.
- **Order**, by the maintainer: the LOST rows first (they turned out to be two header-static series that
  wait on their unit's first function, `ssChooseUnoccupiedDropPoint` and the `HudMtrRadar`
  constructor, and one template copy our own link drops), then the functions that differ most, then
  the shortest.
- **The address locator.** `(void) &x;` reproduces the original where it keeps a pointer local or
  parameter in a stack slot although it outweighs what is in registers (`MapViewDelegate::onNewContentControl`
  matches with `(void) &newContent;`; the drop-point function goes from 130 to 217 of 233). It is
  a locator, never source. The natural form is not known; candidates are in
  `reference/OTHER-PROJECTS.md` (an assignment inside a condition, which the studio writes and
  workers had avoided; an inline called for nothing). Early returns also put `this` and parameters
  in slots (`GuiCompList::reloadCellFrames`).
- **Other projects' methods** worth building, from `reference/OTHER-PROJECTS.md`: classify a stuck
  function before working on it (calls, then branch counts, then registers, then referents); a
  lookup of matched functions by code similarity; helper recovery as a pass of its own; a graded
  score, several starts and distinct outputs in the machine search; allocation solved in the
  compiler (needs a debugger hook on `bcc32.exe`); the compiler run without wine.
- **Built since, the same day.** The search (`ssm/search.py`: learned kind order, the differing lines
  first, beam of distinct outputs, graded distance, minimal chains, exhausted scopes remembered), the
  classes (`ssm diff --class`, `ssm next --classes`), precompiled headers and lanes. Sweeps c and d
  (`reference/shapes/sweep-2026-12-01c.tsv`, `d.tsv`; 108 functions, about three hours with another
  job beside it) gave 4 matches each and chain files for about 50 improved functions: apply a chain
  with `bin/ssm try FILE 0xVA --variants CHAIN --apply min`, check an `unsafe` one by hand. wibo runs
  bcc32 5.02 but is no faster than wine and lower-cases source paths: not adopted.
- **The compiler's own allocation** (`bin/ssm alloc`, `reference/BCC32-ALLOCATOR.md`): bcc32's
  candidate table read under `winedbg --gdb`. A use weighs 256, times 4 per loop level, half in a
  conditional arm; 31 candidates at most; `register` is ignored. `--solve` reorders the table in
  memory: of the 33 allocation-only functions 1 matches by priorities alone, 3 improve, 29 do not
  move (`reference/alloc/solve-2026-12-01.tsv`), so that class is mostly not an ordering problem.
  The constructs that make a variable a memory variable are listed there; none was found to fit the
  address-locator functions naturally.
- **The record of what closed functions**: `reference/MATCH-LOG.md` (`scripts/matchlog.py`, rerun by
  `rounds/close.sh`): the last 100 matches with the diff of each.
- **One worker at a time** (the maintainer, 2026-12-01); a sweep the coordinator runs is not a worker.
- **Waiting for the maintainer's ruling** (each matches, none committed): `Vehicle *s = self;` in
  `ssRunCallbackOverSetMembers`; `( y = offset.y ) +` inside an argument in `drawLinearGaugeBar`; a
  bare `char text[256];` in `ssApplyEnabledStateChange`.
### 2026-12-01: `--flow`, BSim's data-flow hashes (kuna `bsim-signatures`)

`ssm diff FILE NAME --flow`, `ssm next --flow`, `ssm similar --by flow` (`ssm/flow.py`) ask whether ours
computes what the original computes. kuna (`<kuna>`, branch `bsim-signatures`, since merged into
`borland-const-pools` of https://github.com/leechristensen/kuna; `kuna signatures`)
lifts a function, runs Ghidra's `normalize` action and hashes every value three steps up its expression
tree, every block and every root op; settings `0x09` (constants in). Ours is linked at the original's
address with every operand pointing at the original's address of its symbol (`flow.link`, a strict
`asm.linked`) and written into a scratch copy of the image; functions are batched so that no two patched
ranges overlap and none calls another (4 images for the 105 open functions).

Measured: 1,761 of 1,786 MATCH functions of 40 files link to the image's bytes exactly; the other 25 are the
folded template body at 0x00402800, whose per-type `resize` symbols have other addresses (not open work).
200 functions in one kuna process: 1.4 s. The whole open set (`reference/flow/flow-2026-12-01.tsv`): 59 s
cold (10 s collecting ours, 23 s signing originals, 26 s ours; one function, `ESBasePlugin::consoleCallback`,
has a 49 KB extent and takes 19 s), 10 s warm. Verdicts: same computation 58, same up to call arguments
8, same with other callees 1, differs 38. Of the 33 the effective-match classifier calls allocation-only,
26 are the same computation, 3 the same up to call arguments, 4 differ (a register swap that changes which
value is passed: `setupWaitRoomCallbacks`, `WeaponArray::processQuery`; and call-argument noise).
Of 16 bodies from `reference/MATCH-LOG.md` rebuilt as they were before their match, 14 said same computation
(the fix was a source shape), 2 named a re-read the fix changed (`reloadCellFrames`,
`scrollSelectionIntoView`), none was misleading. Noise found and handled: a local at another stack offset
(`same up to the frame`); Borland register arguments kuna passes to a callee whose prototype it guessed
(`same up to call arguments`); BSim does not hash call targets (callees compared apart). Vectors of matched
functions with different code collide: 46% under 32 bytes, 32% at 32 to 64, 9% at 64 to 128, 2% above 256.
`similar --by flow` indexes the 10,577 matched functions in 64 s (cached).

### 2026-12-01 (later): `--flow` under exact Borland prototypes

A worker's pass over 15 functions found where `--flow` was right (counts of member and array reads, every
time) and where it was noise. The noise is now removed where it starts, mostly in kuna (`bsim-signatures`):

- **Prototypes from Borland names.** `kuna signatures --symbols FILE` (also `decompile-all`, `functions`)
  takes lines of address and linker name, parses each name with borlandunmangler
  (https://github.com/leechristensen/borlandunmangler; calling
  convention and parameter list; `qqr` is EAX, EDX, ECX then the stack pushed first to last), and binds
  the prototype before analysis; ssm states what a name does not encode: the return kind, the implicit
  `this`, and a static's list (`ret=`, `this=`, `conv=`, `args=`), from each object's own -v records
  (`omf.Types.proc`), and the sizes of classes and enumerations passed by value (`type` lines).
  `flow.symbols_file` writes it from state/ and the objects (17,905 lines, 1 s, cached under the objects'
  stamps), and both sides are signed under it. The function itself is lifted under its own prototype (a
  `bool` result is AL, so a `mov al,K` path no longer brings EAX's stale upper bytes in), and a call to a
  declared callee passes exactly its arguments (no dead EAX/EDX/ECX: `CMDConsole::evaluate`, `$bnew( 0x27c )`,
  `__DynamicCast` with its five, `___org_memset` with its three). Found on the way: Borland passes a class
  or structure by value on the stack whatever its size (`FindButton(String)` reads it at `[ebp+8]`; the
  kuna Borland spec now says so), and returns one through a hidden pointer passed after the declared
  parameters (in EDX for a member with no others). The debug records agree with the names' parameter
  counts and conventions for all 53,437 decorated functions of the objects. Of 1,784 direct calls in 400
  sampled MATCH functions, 75.4% passed exactly the declared number of arguments before and at least
  97.4% now (none more).
- **Names of calls** come from each call's target, counted once per call (the callee note counted
  features, so a call paired with two predecessors counted twice).
- **Unresolved referents.** A feature over an operand whose symbol has no original address (ours gets a
  fake one) is set aside with everything that reads it, and so is the original's feature that is the same
  rendering with an address in that place; the line names that address as the symbol's probable one
  (`_g_ssDamageMaterials (the original's is probably 0x007372a8)`). The verdict says `unresolved set
  aside`, the table counts them (`set_aside`).
- **What is left of `call arguments`**: indirect calls only (a call through a vtable has no prototype; kuna
  passes the registers it finds, the vtable pointer among them), and only when the two lists differ as
  kuna's guesses do (a register one side passes and the other not, or a bare EAX/EDX/ECX): 0x7 against
  0x8 in one place is a real argument. Three functions land in `same up to indirect-call arguments`.
- **The frame**, over counts too: two locals' addresses computed 1 and 2 times against 2 and 1 is where
  they sit, not a re-read. A block's root op is shown with the op before it (`[after ..]`), which its hash
  covers.
- **Counts of arithmetic** (`EAX + 0x314`, no memory read) are marked: they say which address the source
  names once. Both re-reads the earlier pass found in the match log's before-bodies are of this kind.

What a worker can trust: counts of member and array reads (`LOAD`), `only` lines and block differences.
Set aside, said as such, not findings: `frame`, `indirect call arguments`, `unresolved referents`.

Measured (`reference/flow/flow-2026-12-01b.tsv` against `flow-2026-12-01.tsv`; 104 open functions, one
matched since): same computation 55 to 63, plus 3 the same once unresolved referents are set aside; same
up to call arguments 8 to 0; same up to indirect-call arguments 3; same up to the frame 3; differs 38 to
24, plus 5 that differ besides unresolved referents; `same computation, other callees` 1 to 0. Changed:
nine became the same computation because the prototypes took the dead registers and stale upper bytes
out (`WeaponArray::processQuery`, `applyWeaponLoadout`, `OrderGuard::execute`, `setOrderTarget`,
`setupWaitRoomCallbacks`, `ESNavMarker::onSimRenderQueryImage`, `loadPlaceholderSlotBitmaps`,
`WaitRoomDelegate::load`, `scheduleChatEvent`); three became the same up to unresolved referents
(`applyDamageMaterialOverride`, the `GuiActiveArray` and `HudMtrRadar` constructors); three became the
frame (`ssAreaRunPartDestructionWalk`, `GuiComboPopUp::onRender`, `loadTeamDisableSettings`); three became
indirect-call arguments (`onNewContentControl`, `drawWrappedText`, `loadVehicleDefWithInventory`). Three
went the other way, two of them right: `updateVehicleStatsDisplay` now differs where its `OPEN:` line says
it does (the original copies `maxMass` to a stack temporary), `ssChooseUnoccupiedDropPoint` passes 0x8
to a virtual call where the original passes 0x7, and `handleTargetedVehicleEvent` calls another function
than the original does (it was `other callees` before; its return now enters the features). The third,
`HudBaseCtrl::onAdd`, is kuna's guess of ECX at a virtual call (a value, not a bare register): noise.
The test set: `onNewContentControl`'s `evaluate` argument and `ssPostLoadoutActionEvents`'
`findRegistryEntryByKey` arguments are gone; `columnAtPoint`'s and `processQuery`'s stale upper bytes are
gone (`processQuery` is the same computation); `ssFormatChatEventLogLine` keeps real differences (a block
more in ours, and the original widening the byte mask to the word where ours narrows the word to its low
byte: a type in the source); `applyDamageMaterialOverride` is the
same computation once `_g_ssDamageMaterials` is set aside. Of the `spills` class 9 are the same
computation, 2 the frame and 3 indirect-call arguments, 14 still differ: in the four read
(`drawRoundedFrame`, `compareServerListEntries`, `Vehicle::colCollisionImpulse`,
`Navigation::buildNavigationGrid`) the first was the frame over counts (now set aside), the next is a
real re-read of a field through stack-passed `qsort` arguments, the last two count address arithmetic
(the source names an address once or not). `ssPostLoadoutActionEvents` and `drawMultiBitmapPanel`
differ where a value lives in a stack slot (`inRun` at `[ebp-0xd]`): kuna's view, suspected to be
upstream's alias rule for slots above an escaped local (kuna `docs/borland.md`, gap 8), not computation.
The 17 before-bodies of the match log: 15 the same computation (one with unresolved referents set aside),
2 naming the re-read the fix changed. 11 of 12 byte-identical pairs give one vector; the twelfth is a
constructor and an `operator=` our source declares `void`. The whole open set: 49 s cold (7 s collecting
ours, 20 s signing originals, 21 s ours; each kuna process loads in 0.33 to 0.40 s with the prototypes
against 0.2 s), 8.5 s warm.

Not done: kuna's rule that a register holding the vtable pointer of an indirect call (and any after it)
is not an argument (gap 7 there); x87 widths, struct copies as one copy, `movsx; cmp 1; sbb; neg` as one
comparison (gaps 3, 4, 6).

### 2026-12-01 (evening): open callees in `--flow`, three shape kinds from the round

- **`--flow` and open callees.** state/symbols.tsv lists only what matched code agrees on, so a call to a DIFF
  or REF function of another file (`ssVehicleStatsFitCaps`, DIFF at 0x00479eb4, from
  `handleTargetedVehicleEvent`) got a fake address and the features over its arguments were set aside on our
  side only (`only original: CALL loadPersistentFromMemory( .. )` lines). `flow.state_functions` gives every
  name state/functions.tsv places at exactly one address (MATCH, REF or DIFF); `flow.link` falls back to it,
  and the callee names in the report use it. Data symbols are unchanged. Over the open set
  (`reference/flow/flow-2026-12-01c.tsv`): three callees found this way (`ssVehicleStatsFitCaps`,
  `ssParseSquadOrder`, `PlayerManager::buildScoreboardColumns`); `handleTargetedVehicleEvent` is now the same
  computation. Not changed: `ssm diff`'s instruction listing still shows such a call as `call 0x479eb4`
  against `call <name>` (one instruction of the score; `ssm try` scores the same way, so the two agree).
- **Shape kinds** `boollocal` (an int read only as a truth value against `bool`; colCollisionImpulse with
  `earlyret`), `shadowdecl` (`x = e;` in a loop as a fresh `T x = e;`; buildDamageRegionNodeTables) and
  `guardpullunsafe` (in UNSAFE: the statements after `if( c ) x = k;` pulled into its arm; SimPlanet::load).
  On the pre-merge text (`--text 0f99618`): SimPlanet::load MATCH from guardpullunsafe alone;
  colCollisionImpulse MATCH from boollocal + earlyret at depth 2 (boollocal alone lowers it, 132 of 345);
  buildDamageRegionNodeTables 339/349 layout, the round's result. Over every function of src/ (no compile):
  292 boollocal, 93 shadowdecl, 487 guardpullunsafe variants, every one parses back.
- **Sweep f** (`reference/shapes/sweep-2026-12-01f.tsv`, only the three kinds, `--all`, 102 DIFF functions,
  381 s): 0 MATCH, 4 improved, all four from guardpullunsafe and none applied (each needs a person's
  reading): `WaitRoomDelegate::load` 631 to 694 exact (layout unchanged), `ESDamage::buildShapeNodeAndSequenceLists`
  78 to 80 layout (the pulled statements dereference `rec` after its null test: suspect),
  `HercPlugin::consoleCallback` 4182 to 4193, `ESBasePlugin::consoleCallback` 12522 to 12528; chains in
  `sweep-2026-12-01f.chains/`.

### 2026-12-01 (night): the series before a DIFF function, a data-base tie, four shape kinds, pool strings in `--flow`

- **A leading series placed from a DIFF function** (`Resolver._series_before_diff`, after `_callers_say` and
  `_lookalikes`, in `scan` and `tu` alike).  `_propagate` places a function only from a placed neighbour, so the
  ten header statics that open `ssHudMtrRadar.cpp` waited on the constructor after them (DIFF, 0x00516be4).  Now:
  for a module's leading functions that nothing matched, the last DIFF one among them (a DIFF from the usual
  evidence) is tried as the function after the run; the run is walked back from its address in our object's
  spacing, and placed only when every function of it passes `check` there (bytes outside relocated operands,
  relocation sites), its fixed bytes are UNIQUE_MIN or more together, no marker of the run disagrees, and no
  other module's MATCH/REF code (nor another run placed in the same step) overlaps the range.  Each is then judged
  by the ordinary rules (`Resolver._judge`, the loop `_settle` ran, factored out); a run function a weaker rule had
  pinned elsewhere (`_lookalikes` had put both `ssEcmEnabledAndPositive` and `ssThermalEnabledAndPositive` at
  0x00516b20) takes the walked address instead.  Full scan against d3556e5, every row that changed: the ten
  (`ssArmorQueryValue` 0x00516af0 .. `SSRunTimer::elapsed` 0x00516bc8) LOST/DIFF -> MATCH, two of them moved
  (`ssThermalEnabledAndPositive` 0x00516b20 -> 0x00516b64); nothing else, symbols.tsv and data.tsv unchanged.
  `scripts/test_series.py`: the radar series placed and MATCH, one byte changed in the first, a middle and the
  last function each leaves the whole run unplaced, a disagreeing marker too.
- **A tie between data bases** (fixed, found by the mutation test, seed 12): `ssFlushMissionBrief` with two
  `setSize( 0 )` statements swapped stayed MATCH.  The two blocks are byte-identical but for their `_BSS` offsets
  and the folded `Vector<T>::resize`; their operands imply two wrong bases three times each, beside the right one
  three times, and the rule flagged an operand only when its base was outvoted.  A tie is now broken by the bases
  the file's other placed functions imply (`segbase`), and every operand off the chosen base is REF.  Rerun of the
  seed: 215 effective mutants, none stays MATCH.  Rows changed: three prebuilt library members whose `src/` twin
  matches the same address, now COPY (`Glide::plugCallback` 0x00637030 and `_STCON0_` 0x0063a110 of glidesfc.cpp,
  `IRCClient::Channel::Channel` 0x0067a298).
- **Shape kinds** `callargs` (two or more once-used locals inlined together into the one call they are arguments
  of; onRender MATCH from it alone on `--text 1a9b5bd~1`), `condternary` (a flag set by if/else or ?: and read once
  in the next if, as `( c ? A : B )` there; scheduleChatEvent MATCH with `forwhile` at depth 2 on `--text
  823021e~1`), `namedtemp` (a value-class temporary argument against a local named before the statement, the name
  from the callee's parameter, and back; on `--text 2625869~1` the birth-date resize is the best of seven, +2
  layout), `retlocal` (a same-file inline's `return T( a );` against `T r( a ); return r;`: the first kind that
  edits outside the measured function; its reverse on today's esDropPointGroup.cpp drops the MATCH to 151/233, and
  its forward on that text gives the matched file back exactly).  A rewrite above the function moves its lines, so
  the climb now finds the function by its outline name when its first line moved (`Search.fname`).  Over every
  function of src/ (no compile): callargs 6, condternary 5, namedtemp 315, retlocal 5 variants, every one parses
  back.  Found on the way, in src/ (not fixed, src is not the tool's): `GuiPilotSummaryCtrl::load`'s
  `Point2I position( wrap->position.x, y );` (2625869) shadows the member `position`, so the later `resize(
  position, newExtent );` (0x004dc5bd) passes the local where the original passes the control's own position.
- **`--flow` and pool strings.** An operand into the file's own `_DATA` was linked to the base matched code
  implies plus our offset; where our string pool is laid out otherwise (a DIFF function in a file whose data
  differs), that is another literal (`buildMapObjectList`'s "Gui::MapCheat": ours 0x6f1c79, the original
  0x6f1c21), and a call both make read as two different calls.  `flow.link(.., ranges)`: an operand at a string
  literal whose bytes the original does not have there is linked to the one place in the module's data range
  (state/data.tsv) where the original has that string at a string start; none or several: left as it was.
  `reference/flow/flow-2026-12-01d.tsv` against the same table without it: one row changed, buildMapObjectList
  25/17 -> 20/12 features (still `differs`: a data table at 0x6f1bd0 against ours at 0x6f1bfc, not a string).
- Totals of the scan with all of it (`--check --base d3556e5`): 16454 MATCH 88 REF 102 DIFF 1 LOST 0 EXTRA (195
  COPY), +10 addresses, -0 regressed.  The one LOST left is the template instance `Resource<TS::MaterialList>::unlock`.
- Note for anyone measuring an older `ssm` copy: `python3 -m ssm.cli` puts the current directory first on the
  path, so run it from outside the checkout (with `SSM_CONFIG`) or the checkout's `ssm` is what runs.  And
  `scripts/mutate.py` leaves the object cache holding its last mutants: run a scan before anything that reads
  `cfg.obj` directly (`xval_old_pairs.py`).

### 2026-12-01 (late): `--solve` over every DIFF function, three shape kinds from the round

- **`scripts/solve_all.py OUT.tsv`**: `ssm alloc FILE 0xVA --solve --solve-budget 150` for each DIFF function under
  src/, smallest first (a name shared by two rows of one file at one address goes by its signature), one row each,
  appended and flushed: the score as it is, `solvable` (yes / improves / no / timeout / error), the best score,
  table entries, single changes, compiles, seconds, the lead (every change that beats the code as it is, as
  `--solve` prints it) and the candidates the best change names with their counted uses, priority, register and
  the original's.  `--resume`, `--module`, `--only`, `--limit`, `--timeout` (900 s; the run's process group is
  killed and `wineserver -k` run on its lane's prefixes: checked with `ps` after forced 75 s timeouts, nothing
  left), `--parallel N` (each run in its own lane from `--lane-base`, default 20, clear of shapes_all's 1..P: alloc
  already kept prefixes and scratch per SSM_LANE, and winedbg's port is whatever it offers on its own pty).
- **Where `--solve` spent its time** (onRender, populateDisplayModeLists): n live entries give about n^2 single
  changes (1,043 and 293), each a whole-file compile under the debugger, 400 compiles before the first output.
  `ssm alloc --solve-budget N`: the changes about candidates whose register differs from the original's (and
  their neighbours) first, N compiles at most, `best so far` printed as found, and `the candidates named:` after
  the verdict (reference/BCC32-ALLOCATOR.md, end, has the measurements).  On the five test functions: three MATCH
  (`playingAnimationsChanged` and `Damage::repair` in 9 compiles each, `HudDlgChat::onKeyDown` in 97), two leads
  (onRender 196 -> 236 of 390, populateDisplayModeLists 173 -> 198 of 229).  `score` now scores the unit of the
  table's own assembly name.
- **Shape kinds.** `sharedcounter` (loops' own counters as one `Int32 i;` above them, the later loops' renamed; a
  helper `T x = e;` in two loop bodies as one bare declaration above the first loop or after the leading
  declarations; the reverse, a shared counter per loop, is loopvar's, also offered under this name).  loopvar
  joined only counters of one name, and mergevar never sees a for-init's declaration (it is no statement node) and
  refuses `i`/`j` as different names.  `ifchain` also: a run of continue (or a void function's `return;`) tests
  nested one level, `if( !a ) { if( !b ) continue; if( c ) continue; } rest`, as `if( a || ( b && !c ) ) { rest }`
  (flat tests in the run join with `&&`), and back where the if ends the loop body; the truth tables are checked by
  enumeration in test_shapes.py.  `compound` also `x += e` -> `x = e + x` (+ and * only; the forward `x = e + x ->
  x += e` was there, labelled as `x = x + e`).  Over every function of src/ (no compile): sharedcounter 117 counter
  joins, 67 helper declarations, 145 counters split; nest gates 3, reverse 108; commuted compounds 2,294 new (`x += e` ->
  `x = e + x` 1,844, `*` 450: the bulk of the new variants; the forward, already there, 319); every one parses back.  On the pre-merge text of `buildShapeNodeAndSequenceLists`
  (`--text 105b649~1`, 55/78 of 176): sharedcounter alone 124/131, then compound 128/135 (from a seed: the
  function is under 70% layout-blind, so the climb takes single rewrites only); the nest gate is generated
  exactly as the matched source writes it but does not raise the score on its own: the rest of the match was
  `new Damage::Configuration`, which no kind writes.  On columnAtPoint's pre-fix text the two `right`s give the
  committed declaration (after the leading declarations) and one above the first loop.

### 2026-12-01 (after the solve round): alloc's defects, bcc32's arm weights, three forms

- **`ssm alloc` defects** (from the round that matched `populateDisplayModeLists`). Each run's scratch is now
  `alloc[-LANE]/PID/` (`alloc._run_dir`), removed at exit, and a killed run's by the next run in the lane: two
  `--solve` runs started together in one checkout both finish (before: `FileNotFoundError` on the other's `.gdb`,
  reproduced with HEAD's copy). `--sub OLD NEW --solve` compiles the variant in every solve compile (before: the
  table was the variant's, the scores the file's; `Reactor::capacity` with a plain `b` local: as it is 7 of 15 before,
  5 of 15 now, as `ssm try` gives). An address names a file-static function (`ssAddVehicleQuotaAtTier`, 0x004f0c48:
  state/ names it plainly, the listing mangled; `live.select` pairs them by `unit_named`, as the scan's units are).
  `scripts/test_alloc.py` checks all three (two solves at once as two processes).
- **The counting rule, measured** (`reference/BCC32-ALLOCATOR.md`, "Counting"; probe functions appended to a small
  file and `alloc.table` on the text): only the statement an `if` controls is halved. Its `else` (after a `break`
  arm or not), a `?:`'s arms and the right side of `&&`/`||` count at the weight around them; a `switch` arm counts
  `w/k + 1` for k arms (k one more without a `default`). The worker's reading of `Damage::repair` was right and is a
  special case: the model now gives `link` 30.01 as the compiler does, and every named candidate there but `this`
  (the implicit-use estimate) the compiler's count. `live.ELSE_HALVED`, `EXPR_ARMS_HALVED`, `SWITCH_AT_W` give the
  old rule back for measuring. Agreement of the model's order with the compiler's sorted table on the rows of
  `reference/alloc/solve-2026-12-01.tsv` (29 give a table today; pairs of named candidates with a positive priority
  in both): first 20, 79.5% of pairs and 2 of 20 full orders before, 85.1% and 2 of 20 after (else alone 80.6%, ?:/&&
  alone 79.6%, switch alone 83.0%); all 29, 81.2% / 5 to 86.5% / 5. The 89% / 9 of 20 recorded with 5fd79c5 was
  another set and count, not kept; this one is in the scratch of the session that did it, not the repository.
- **Shape kinds.** `casesink` (the work after a switch ending a loop body into the one arm that breaks, `default:
  continue;` dropped or kept, and back), `getterlocal` / `getterlocalunsafe` (a getter a `?:` calls twice as a pointer
  local typed from its declaration; unsafe unless the getter is an inline `return member;`, and the pair form, both
  locals then both uses, is unsafe when the second read moves past calls), and `earlyret` inside the function's last
  arm, before a closing `return;`/`return K;`, and with K&R braces (`body_lines` takes `if (c) {` .. `}` now: the
  onRender site was refused as "not on lines of its own", not for its nesting). On the pre-fix texts: populateDisplayModeLists
  (`--text c2bd8f6`) casesink alone 173 -> 198 of 229, getterlocal alone 175, the pair alone 161 (lower), onceuse
  174; `--shapes casesink,getterlocalunsafe,onceuse --climb --beam 3` MATCH in 3 steps (9 compiles: casesink first,
  after which the pair raises 198 -> 220, then onceuse), and `--shapes all,getterlocalunsafe --climb --beam 3` too
  (247 compiles, 37 s). `--depth 2` does not find it: it pairs only the singles that raise on their own. So the climb
  does compound a kind that loses alone, when another step first makes it pay; depth does not. onRender (`--text
  856b43e^`) earlyret 196 -> 290 of 390 (the worker's 298 adds `+= step`). Over every function of src/ (no compile):
  earlyret 6,970 -> 8,083 variants, casesink 14, getterlocal 0 (its one site is fixed), every one parses back.
- `scripts/test_live.py`'s one-to-one case is skipped since 2427795: `playingAnimationsChanged` keeps `changed` in
  EAX now, as the original, so there is no slot to pair (it failed at HEAD already). `scripts/test_sweep.py scores`
  fails when another `ssm try` runs in the same checkout at the same time; alone it passes.

### 2026-12-01 (after onRender matched): addrtemp, the cut in `--solve`, two batch defects

- **Shape kind `addrtemp`**: a value-class local (`T name( args );` or `T name = T( args );`) whose one later mention
  is `&name`, a whole argument of a call in the next statement -> `&T( args )` there, the declaration gone; and back
  (the local named as namedtemp names it: the callee's parameter, else the type, unique in the function).  It shares
  namedtemp's helpers (`Gen._temp_sites`, `_once_locals`, `_temp_name`; namedtemp's variants over src/ are the same
  316, byte for byte, before and after the refactor) and its refusals (another call in the statement, increments,
  nested assignments).  On the pre-fix text of onRender (`--text 127ce83~1`): addrtemp alone 298/387 layout (+1);
  `--shapes addrtemp,sharedcounter` generates no sharedcounter variant (both counters are `i`: same-named counters
  are loopvar's); `--shapes addrtemp,sharedcounter,loopvar --climb --beam 3` MATCH in 2 steps (7 compiles: loopvar
  381/389, then addrtemp).  Over every function of src/ (no compile): 146 variants (85 forward, 61 back), all parse
  back; refused 17 another call, 2 a call could change the arguments, 2 `&x` not a whole argument.
- **`--solve` at the 31-entry cut** (reference/BCC32-ALLOCATOR.md, "The cut"): when the best single change takes an
  entry above the cut out of a table over 31 entries, the solve compares the object (SHA-256 now kept per compile)
  with those of the other entries above the cut taken out so far, and takes out up to three more (nearest the cut,
  named first; three compiles of the budget kept for it) when fewer than two gave the same.  Two the same: the lead
  reads "the table has N entries and only 31 take part: one candidate fewer gives .. (removing X, Y or Z each does;
  W, #31, then enters at position 31): merge two variables .. or drop a local read once"; `the cut:` lists each.
  On onRender's pre-fix text (127ce83~1, given to `alloc` as one `--sub` of the differing span; `--solve-budget
  150`): 298 -> 351/390 from taking out surface; number, i, orders, last, the other i and pilot, each taken out
  instead, gave the same object (all already among the single changes: no extra compile), this, font, slot,
  title, first and bitmap another; the lead names the cut, `<temp>` #31 entering.  A first version that asked
  "none gives another" did not confirm it (pilot the same, bitmap and first another): entries with a register
  of their own change more than the count, so the rule is two others the same.
  `scripts/solve_all.py`: column `entries_cut` (the entries when over 31).  test_alloc.py: synthetic tables with the
  compile replaced (any one out the same; only one entry's; 31 entries; no budget left).
- **`KeyError: 'SORTED'`** (solve_all row of `ESCSDelegate::onConnectionError`, 10 s): not reproduced (two runs as the
  batch runs it, twelve table reads in three lanes at once: all dump SORTED; a function with no candidates gives an
  empty SORTED, not a missing one).  So the second, dumping, debugged compile returned no table, fast: most likely
  winedbg offering no connection (a lane's wineserver still exiting from the first run).  `table()` now runs it again
  once, then reports "the debugged compile gave no table .. twice: <winedbg/gdb's last lines>" (gdb's stderr is kept
  in the log now); an empty table says "no register candidates: nothing to solve" (solve_all: `no`, that note).
  Reproduced by making the dumping run fail (test_alloc.py, a replaced `alloc.run`): the old code raises KeyError.
- **`scripts/solve_all.py --retry`**: reruns OUT's `error` and `timeout` rows and puts each new row in its old place
  (the file rewritten whole through `OUT.retry` as each finishes; header, other rows and order kept; a file without
  `entries_cut` keeps its columns).  Checked on a copy of two rows of the running batch's file: the KeyError row
  became `no` (budget 10), the `yes` row byte for byte.

### 2026-12-01 (after the scratch round): `alloc --scratch`, readlocal, condassign, chainsplit, the size guard

- **`ssm alloc FILE NAME --scratch`** (reference/BCC32-ALLOCATOR.md, "The scratch registers", has how): the code
  generator's picker (0x412464) logged under winedbg's gdb with `-O-S`, each request with its round before and after,
  who asked, the instruction that uses it, its source line and the original's register there; then the first request
  where ours and the original part and what the round says ("the original's value here is requested as {EAX}: ..
  name it", one request more or fewer since the last restart at <instruction, line>, a restart, or not explained),
  the requests that only carry that shift on (inherited) and up to ten later independent divergences.  `--sub` gives
  a variant's.  `NAME` `*`: every request of the file against the rule (ssHudMtrRadar.cpp: 2,841, none off, as the
  research found).  `live.aligned` / `live.pairs` are `against`'s alignment, factored out for it (test_live.py passes).
  reference/alloc/scratch-probe/ is gone.  test_alloc.py: `section_verdict` (synthetic logs: candidate, one more, one
  fewer, inherited, unknown) and `section_scratch_log` (processEvent on its text before efab1e5, the three lines of
  the fix reversed: the first divergence is line 131, ours EDX, the original EAX, "candidate .. name it"; the matched
  text: none).  The open ones: `HudDlgPrefPopUp::onMessage` parts at the `&&`'s bool (#21, ours ECX, the original
  EAX: a candidate), `WaitRoomDelegate::preRender` at the team byte (#28, ours EAX, the original ECX: one request
  more since fillIdentity's `lea edx,[esp+0x8]`, line 442).  About 30 s a function (two debugged compiles, one plain).
- **Shape kinds `readlocal` and `chainsplit`** (the round's forms).  `readlocal`: a member, element or cast-member read
  (`o->m`, `a[ i ].y`, `static_cast<T *>( e )->m`, a bare member of the class) that is the right side of a store
  through another object, a whole call argument, both arguments of one call, or one side of an `if`'s one comparison
  -> `T v = <read>;` just before the statement, typed from the member's declaration (refused when not in view, or not
  a scalar or pointer), named after the member without `m_` or else its last word (`teamMask` -> `mask`), never a name
  the function uses bare; among case labels `T v; v = <read>;`; a local of that name and type declared earlier and
  not mentioned again is assigned again (onAdd's `size = ..[ 1 ].y;`).  Refused: another call in the statement
  (arguments run right to left), an increment, `&&`/`||`/`?`.  The first 24 sites of a function.  The reverse is
  onceuse's (it also names a read once as an argument or compare, but no element, cast or store; a body both
  generate is kept under the kind that ran first).  `chainsplit`: `X->a( .. )->b` split at `T *a = X->a( .. );`, T
  the callee's declared result (a type declared inside its class written with the class and namespace,
  `TS::ShapeInstance::NodeInstance`; a reference or object result refused), named after the callee without `get`,
  else after the type; and the join, a pointer local initialised from a call chain and used once, in the next
  statement, followed by `->`/`.`.  The inner chain of another chain's object is not split (the outer calls count as
  other calls).  **condassign's reverse already exists**: asgncond's merged form `T x; if( ( x = e ) .. ) -> T x =
  e; if( x )` (108 sites over src/); no new kind.  Over every function of src/ (10,212, no compile): readlocal 7,004
  variants (4,081 call arguments, 1,906 compared operands, 1,011 store right sides, 6 both arguments, 33 assigned
  again; refused 2,985 not a scalar or pointer, 2,249 the name taken, 1,524 type not in view, 1,504 another call,
  726 an increment or decision, 103 not on its own lines, 57 past 24), chainsplit 914 (777 splits, 137 joins; refused
  692 callee not in view, 374 another call, 314 not a pointer, 247 increment/decision, 56+23+3 joins), asgncond 3,315;
  every variant parses back.  Climbs from the pre-fix texts (`--shapes readlocal,chainsplit,asgncond --climb --beam
  3`): processEvent (`--text efab1e5^`) MATCH in 1 step (3 compiles), HudMtrSelectPopUp::onAdd (`d04468f^`) MATCH in 2
  (the pair, then `y` assigned again; 15 compiles), applySelectedResolution (`f6ae74c^`) MATCH in 1.  The turret
  (`3b03de6^`) does not: readlocal's mask is the one step (183 -> 185); after it the getNode split compiles to the
  same function (a neutral step with no lower distance, so not taken) and the declared `shape` alone is 182; the
  three together are MATCH (checked with `--with`), so the climb would need the neutral split as a step.
- **The climb's step rule** (`search.improves`, used by the step selection, the best so far and `--depth`'s raising
  singles): a MATCH, or a higher exact count with the layout-blind count not lower, is a step; a rise of the
  layout-blind count alone needs a lower graded distance and a length no further from the original's; where the
  length moves further away, an exact rise larger than the layout-blind one counts as layout alone (the excess is
  addresses and offsets that happen to agree).  A beam's neutral step (the same counts) needs one of distance and
  length nearer and the other no worse.  `asm.distance` charges a conditional jump paired with the inverse condition
  `DIST_FLIP` (8, two missing instructions) where it charged 3; the scored-diff cache is keyed by `trial.DIFF_VERSION`
  (3) so old distances are not reused.  On the refused chains (today's text, which is the pre-fix one): 
  `GuiPilotSummaryCtrl::load` 0x004dbd40 (splitvar `ctl` -> `controlWithTag`): 519/592, 2244 bytes, dist 78 ->
  542/598, 2258 bytes (the original 2241), dist 55: exact +23 against layout +6 with the length 3 -> 17 bytes off: no
  longer a step (before: a step).  `buildDamageRegionNodeTables` 0x00469ee4 (derefhoist then cacheunsafe): 339/349,
  1216 bytes, dist 282 -> 345/352, 1236 (the original's length), dist 283 -> 348/366, 1267, dist 196: both steps are
  still taken (the first brings the length to the original's; the second raises the exact count by 3, less than the
  layout-blind 14, and lowers the distance), so the rule as specified does not refuse that chain; refusing it would
  need "a length moving away is never a step short of MATCH".  No flipped jump was seen in either chain's hunks.
  test_sweep.py `guard`: the rule on these rows, the flip charge, and stub climbs (beam 1 and 3) that keep the body
  when the only rise moves the length away and take it when the length stays.

### 2026-12-02: `--scratch` follows the buffer, `--probe-accessor`, six shape kinds from the history

- **`alloc --scratch`'s three defects** (reference/BCC32-ALLOCATOR.md, "The scratch registers").  (a) The code buffer
  (0x4a090c: write pointer, +4 limit, +8 base, +0xc size) is a growable array: a write past the limit (0x4223c0 ->
  0x40c704) doubles and reallocates it.  The log kept absolute pointers, so after the first reallocation in a
  function past 0x400 bytes every request sat at a "negative" offset and paired nothing, and the next dump spanned
  another heap block (esNavMarker onSimRenderQueryImage: 5 of 93 requests with a known register, then the vacuous
  all-agree verdict; loadPlaceholderSlotBitmaps "291 of 32177 buffer instructions").  Every position is now an
  offset from the base; where the log still loses the buffer (an offset before the function's start, a jump of more
  than 0x4000 bytes, a smaller buffer, another function started first) it says so at that request and judges
  nothing after it.  After: onSimRenderQueryImage 89 of 93 known, first divergence #78 (line 304, a candidate);
  setSelected 466 of 475, first divergence #168 at line 809 (`stat->m_enabled = !oversize;`, ours ECX, the original
  EAX: a candidate; `--probe-accessor` there: none of 22 sites raises the score).  (b) The picker's breakpoints are
  armed only from the chosen proc's 0x418db3 to its 0x41984d (the body generated, before the prologue goes in
  front), disabled otherwise.  ssGuiEncyEntry 0x00502bac: 14 min 17 s, 37,108 lines before; 8 s, 145 lines after;
  ssHudMtrCommand 0x005293ac: over an hour before (reported), 11 s after (load 7 to 9 on 8 cores, the solve batch
  running).  `'*'` (every function) has its own script: ssHudMtrRadar 2,841 requests, none off, 50 s.  (c) A zero
  (`xor r,r` of a broad request) is read from the store that uses it, paired with the original's store at the same
  offset (the only one within 16 instructions), else no register and the line says why: loadPlaceholderSlotBitmaps'
  largeB/tag1 now give EAX/EDX as the bytes do.  (d) The candidate's advice names `bool v = p->inlinePredicate();
  if( v )` and the class's inline.  test_alloc.py: `section_lost` (synthetic logs: a reallocation followed, the four
  ways to lose the buffer, the verdict and its line), `section_zero_store`.  Also fixed: two runs setting up one wine
  prefix at once (bcc.prefix_up under a file lock; the second failed with FileExistsError on a fresh checkout).
- **`ssm try FILE NAME --probe-accessor`** (trial.accessor_probes): each read `p->m`, store `p->m = e;` and element
  read `p->v[ i ]` of another object's scalar or pointer member (not `this`'s, not a call, not `&p->m`, a compound
  store or an element store; `r.m` only through a reference), the first 30 in source order, through a one-line
  member inline of a class derived from the member's, injected above the function (`struct ssmProbe_m : C { T get()
  const { return m; } };`, `static_cast<const ssmProbe_m *>( p )->get()`).  A member inline, not a free function: a
  free `static inline` setter of two parameters gave addHudElement a stack slot more (419 bytes against 409); the
  member form gives the original's.  Reported as the other probes: the sites that raise the layout-blind (or exact)
  score, by how much, the byte size against the original's, and the class's own one-line accessor when it has one
  ("the class has `setWatchedVehicle()`: use it"), else "a new one is a judgement: look for it in Tribes"; never
  applied.  HudManager::addHudElement on 8c54938^: 3 sites, the m_watchedVehicle store MATCH (+6), first.
  test_shapes.py `section_accessor_probe` (no compile).
- **Shape kinds** (not generated before: commute does `2 * x` <-> `x * 2` only; elsereturn the else before a final
  return; readlocal reads, not calls; indexwalk only a plain start stepped in the increment or `*p++`): `ctorinit`,
  `deadreturn`, `zeroinit`, `pointerwalk`, `shiftmul`, `predlocal` (the shapes.py head says what each does).  Over
  every function of src/ (10,252, no compile): ctorinit 237, deadreturn 3,462, zeroinit 304, pointerwalk 298,
  shiftmul 508, predlocal 102; every variant parses back.  From pre-fix texts: pointerwalk alone takes
  readQuotedField (bc47e7d^) to MATCH; it also gives the indexed form of inspectRead (277ab8b^, the for header's
  pointer), updateAndReapEntries (bccd5f0^, a do loop) and ssAddVehicleQuotaAtTier (b6fec0c^, both header pointers);
  predlocal alone takes HudDlgPrefPopUp::onMessage (2385a68^) to MATCH.  Not generated: a `do { } while( ++p < end )`
  whose test is the pointer.  kinds.tsv does not list the new kinds yet (the climb tries them after the learned ones).

### 2026-12-02 (later): `alloc --frame`, the cut both ways, two `--scratch` verdicts, three shape kinds, destructors

- **`ssm alloc FILE NAME --frame`** (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)", has the breakpoints and
  the rules): the research session's frame.py/framelog.py folded into `alloc.py` (`frame_log`, `parse_frame`,
  `frame_slots`, `frame_pairs`, `frame_verdict`, `render_frame`); reference/alloc/frame-probe/ is gone.  Armed only
  from the chosen proc's counting walk to its body's end.  Every home in allocation order (offset, size, record or
  `<temp>` with the lines of ours that use it, why: a float, an aggregate, address-taken, volatile, over 4 bytes,
  `BELOW THE CUT (#k of N)` from the sorted table dumped before the cut, an evicted candidate, a parameter homed), the
  expression temporaries by offset (depth, trees, lines), homes + high-water mark = total, each beside the
  original's offset through `live.aligned` (each paired instruction's stack operands; "not safe" under two thirds
  agreement).  The verdict: the first home that parts ("the original has a 4-byte home before X", with the
  original's first instruction on the missing bytes and ours paired with it; "ours has one record more before Y: Z
  has no counterpart", Z marked when below the cut; "Y is an expression temporary in the original and a home in
  ours"), then the temporaries, else "the frames agree slot by slot" or the totals differ.  On the three open ones:
  ssVehicleStatsFitCaps "the original has a 4-byte home before `have`"; GuiComboPopUp::onRender "ours has one record
  more before `r`: `<temp>` (line 234, the last drawBitmap2d) .. BELOW THE CUT (#31 of 65)"; WaitRoomDelegate::load
  "the original has a 4-byte home between `<temp>` (line 613) and `<temp>` (line 616) .. the original's first use of
  [esp+0x14]: `mov [esp+0x14],ebx`, ours there `mov eax,ebx`".  About a minute each.  test_alloc.py:
  `section_frame_verdict` (synthetic layouts: a home more in the original, one more in ours below the cut, an ESP
  frame, a temporary in the original, all agree, totals differ; parse_frame/frame_slots on a synthetic log),
  `section_frame_open` (FitCaps under the debugger); `section_frame` kept.
- **The cut the other way** (`alloc.say_below_cut`): a best `--solve` change "X must not be a register candidate"
  for X inside the cut of ours, X a `<temp>` or a light named local (under two uses, or #15 on), the one-fewer reading
  not confirmed, adds `the cut, the other way: X is #k of N in ours and may fall below the cut in the original: ..
  at least 31 - k more candidates ranked above it .., or X weighs less there; ranked just below it ..`.
  test_alloc.py `section_cut` (synthetic: a `<temp>` at #28, a light local, a heavy one not said, below the cut or not
  a removal not said, an optimizer temporary not said).  Manual check: `bin/ssm alloc src/game/code/
  ssWaitRoomDelegate.cpp 0x0053f410 --solve --solve-budget 80` gave no change better than the code as it is (77
  compiles of 2,786 singles; 631/1012), so the line did not fire there; with a bigger budget, look for a `<temp>` of
  the chassis loop's `(*defs)[ i ]` (the index copy at the original's [esp+0x14]) taken out.
- **`--scratch`'s verdict, two refinements** (from the worker round's misleading verdicts).  (a) A "candidate" where
  one request fewer since the restart also gives the original's register adds "or the value requested just before it,
  #N at line L (`text`, `instruction`), is the candidate: a call's object or argument named as a local".
  applyWeaponLoadout on d6e22d9^ (the fix reversed with `--sub`): before, "#81, line 818 .. candidate .. name it";
  now the same plus "or the value requested just before it, #80 at line 810 (`( (Vehicle *) o2 )->clientRenderImage->
  clearMaterialOverrideActive();`, `mov eax,DWORD PTR [eax+0x598]`), is the candidate".  (b) A divergent `setcc` or
  `movzx/movsx` of a byte whose original register is EAX, which the round cannot give: "candidate" with "a
  comparison's result named as a local of the field's type (`UInt8 v = ( a == b ); obj->field = v;`)".
  OrderGuard::execute on ece5a97^: before "not explained by the round: ours EDX from the round {} .. the original
  EAX"; now that.  test_alloc.py `section_verdict` (synthetic logs for both, and the plain-load and byte-widened cases).
- **Shape kinds**: `readlocal` also names a call's object (`X->member->f( .. );`, X a member chain or `( (T *) e )`,
  in a block or an unbraced arm, then braced); new `resultlocal` (`p = (T *) f( p );` -> `T *r = ..; p = r;`) and
  `fieldlocal` (`obj->field = ( a == b );`, `!x`, `a && b`, `c ? 1 : 0` -> a local of the field's type; a byte field
  both `UInt8` and `bool`).  `ssm try FILE 0xVA --shapes KIND --text REV` on the pre-fix texts: applyWeaponLoadout
  (d6e22d9^, readlocal) MATCH (265 -> 277), setTrackedTarget (1cdddd8^, resultlocal) MATCH (351 -> 355),
  OrderGuard::execute (ece5a97^, fieldlocal) MATCH with `UInt8` (218 -> 232; `bool` 223).  For them the type lookup
  learned three things (shapes.Types): an anonymous union's or struct's members are the class's (`union { void *raw;
  VehicleRenderImage *clientRenderImage; }`), a class defined outside its outer class (`class Vehicle::OrderGuard :
  public Vehicle::Order`) is indexed by both names, and a comment between a class's name and its `{` no longer hides
  it (`_CLASS`, `_nested`).  Those widen what every typed kind sees.  test_shapes.py `section_match_round_kinds`
  (positives, refusals, the three pre-fix texts).  kinds.tsv does not list resultlocal/fieldlocal yet.
- **The destructor check** (`ssm outline FILE --emitted`, last section; `units.destructor_check`): each constructor
  or destructor the object emits as generated or header-inline code its own code reaches, placed (in this unit's
  range or another module's place) or not (then the unit's unclaimed original function starts, from state/ and
  ghidra_functions.txt); each destructor the source defines explicitly and empty, its verdict and the room its matched
  neighbours leave ("no room for its N bytes: the original has no explicit destructor here").  It says what it
  cannot tell (an explicit empty destructor and the generated one compile alike; which module lays out a generated
  one).  test_units.py `test_destructors` (FearGuiBitmapCtrl.cpp, and a synthetic unit with and without room).

### 2026-12-02 (night): import thunks named, overloads told apart, stepping pointers, induction in the model, folding kinds

- **Import thunks** (`pe.Image.import_thunks`, `thunk_names`; `omf.impdefs`).  Reproduced: `ssm diff
  ssServerCommands.cpp 0x004b16a4 --class` said "the original calls more: A x3; ours calls more: <SearchPathA>,
  <GetDiskFreeSpaceA>, <CreateMutexA>": the original's calls went to 0x006c5e28/0x006c5d2c/0x006c5ca2, the
  `jmp dword ptr [IAT slot]` thunks of those very APIs, which state/symbols.tsv did not name (no matched code
  calls them).  Now the image's import directory names its 314 thunks (each `FF 25` at a relocation site holding
  an IAT slot), by the names import32.lib's IMPDEF records give our objects (`SearchPathA`; `_wsprintfA` for
  USER32's cdecl wsprintfA) and the entry's own name: `load_symbols` adds them (and drops a name the matched code
  had put on another entry's thunk), so every `rev`, the instruction diffs, `--class` and `--flow`'s symbols file
  (flow.VERSION 3) name them; the resolver settles each thunk's names by the image (no vote), takes a thunk's
  address out of every other name's votes, and calls a reference landing on a thunk that is not its own symbol's
  REF.  Before, a file judged alone that called the wrong import was MATCH (the call voted the name onto the
  thunk): scripts/test_imports.py (the GetTickCount call of TheTeamDelegate::onNewContentControl renamed to
  GetVersion, then to a name no import has: REF, and MATCH with the old code).  `scan --check --base 9a8f119
  --out`: +0 / -0; four rows changed, MATCH -> COPY: cw32mt's WMKDIR.C `__wmkdir` (0x006bef90), _WACCESS.C
  `__waccess` (0x006bf08c), __WOPEN.C `___wopen` (0x006bf1f8), WUNLINK.C `__wunlink` (0x006bf3f8): the wide
  variants, byte for byte the narrow ones, had matched at the narrow ones' addresses with their CreateDirectoryW /
  GetFileAttributesW / CreateFileW / DeleteFileW calls voted onto the A thunks; the narrow members keep MATCH there.
  No REF row became MATCH: in a full scan the matched callers' votes had named every thunk some matched code calls.
  mutate.py 12 3: 214 valid mutants, none MATCH (string 55 REF; constant 66 DIFF; callee 25 DIFF 8 REF; reorder 59
  DIFF 1 REF).
- **Overloads in the diffs.**  `strstr` in that function: the runtime's `_strstr` is placed (STRSTR.C matched at
  0x006b9050) and so are the two C++ overloads (__strstr.ASM, `@strstr$qpxct1` 0x006b8efc, `@strstr$qpcpxc`
  0x006b8f01); ours calls the `char *` one, the original the `const char *` one, and both printed `<strstr>`, so
  the diff hid it (the bytes differ, the text did not).  `asm._sides` now prints two addresses that print alike
  with their address (`<strstr@0x6b8efc>`), and `asm.demangle` reads Borland's `t1` back-reference (`strstr(const
  char*,const char*)`).  For the source: `csd` there wants `const char *`.
- **Stepping pointers in `--class`** (`classify.stepping`, `stepping_report`; the lessons/control-flow.md
  checklist): each loop's loop-carried register or stack dword stepped and dereferenced, classified; ours listed
  when its classification differs.  On the research's functions: readQuotedField, WeaponArray::inspectRead
  (`[esp+0x10]` and ESI beside the memory counter `[esp+0x8]`), updateAndReapEntries, ssAddVehicleQuotaAtTier
  (constant counts: no guard), drawHeaderCell (`[ebp-0x20]`, step -1) the compiler's; ProfileDelegate::onMessage,
  GuiPilotSummaryCtrl::load, HudDlgChat::onKeyDown the programmer's (no counter).  test_sweep.py classify.
- **The induction model** (`live.induction`, behind `live.INDUCTION`, left **off**): in a for/while loop (no do)
  whose counter is a local stepped by a constant, `a[ i ]` / `a[ i + k ]` (a not assigned in the loop, not
  `&a[ i ]`, `o->ptr[ i ]` only with no call in the loop) is no use of a or i; one unnamed pointer per base,
  `init + accesses` at their block weights, priority doubled (rows `<ptr a[ i ]>`, kind temp).  It reproduces the
  probes (pointer 10 / i 9; `g2( p[ i ], i )` i 13; three fields 26: test_live.py `test_induction`).  Agreement with
  the compiler's sorted table (pairs of named candidates with a positive priority in both, the HANDOFF entry of
  "after the solve round"'s measure; scratch scripts, not kept) over the 93 rows of
  reference/alloc/solve-all-2026-12-01.tsv, all of which give a table today: off 7,804 of 9,966 pairs (78.3%), 23
  full orders of 92; on 7,795 of 9,949 (78.3%), 23.  The 28 of those that are rows of solve-2026-12-01.tsv: 84.3%
  / 5 full against 84.4% / 6.  26 functions' models change; no gain, so the flag stays off.  The named pairs barely
  move because the pointer is unnamed and the counter's lost uses rarely cross another named candidate.
- **Shape kinds.**  calllocal (new; drawHeaderCell on d242bcc^ MATCH only with the declaration taken into the for,
  which the kind also generates; drawWrappedText on ce664d0^ MATCH, through `Resource<GFXFont>`), floatrecip,
  floatassoc, decrcmpunsafe (UNSAFE), structcopy's corners and set() stores (GuiComboPopUp::onRender on 1836004^:
  `q3 = r.lowerR` 225 -> 283/285, `p1.set( .. )` alone 221; together MATCH, checked with `--variants --combine`).
  The climb does not find that pair: lowerR's rise is +58 exact against +11 layout-blind with the length 2 bytes
  further from the original's, which `search.improves` counts as layout alone and refuses.  INERT now: compoundint
  (compound on an integer destination) and mulfold (`x * 2` / `x << 1` / `2 * x`, a product's constant factors).
  Over every function of src/ (10,218, no compile): compound 6,499 -> 4,635 (1,864 now compoundint), shiftmul 508
  -> 144 (364 now mulfold): 2,228 variants fewer per sweep; calllocal 424, floatrecip 20, floatassoc 10,
  decrcmpunsafe 332, structcopy 1,553; every variant parses back.  No kind generated float-literal suffix variants.
- **rounds/diff.md** steps 5 and 6 rewritten in the order the week's tools have worked (bytes first, `--flow`,
  `--class`, the climb, the signs; then live, `--solve`, `--scratch`, `--frame`, the cut both ways with the
  locator method, the catalogue in lessons/registers.md and lessons/frames.md): 130 lines.

### 2026-12-02 (late): files compiled after a predecessor (`after`), two shape items

- **The finding.**  bcc32's scheduler never clears its decoded-instruction records; a window that does not end in
  a barrier reads the record one past its end, left by a longer window in an earlier function or an earlier FILE of
  the same bcc32 run (reference/BCC32-ALLOCATOR.md, "The state across windows, functions and files").
  `SimGui::GuiActiveArray::GuiActiveArray` (0x004f8490, ssActiveArray.cpp) is DIFF 33/36 compiled alone and MATCH
  compiled after ssGuiChatController.cpp (its link.order predecessor) in one run; no source form gives it.
- **The setting** (maintainer's decision): `ssm.json` `"after": {FILE: PRED}` (paths under src; chains allowed, cycles and
  two files of one name in a run refused).  `bcc.chain`/`bcc.command` build the one command line every compile of a
  listed file uses: the scan's object (`compile_one`), `tu`, `diff`, `data`, `try` (a variant after the unmodified
  predecessor, by absolute path; no precompiled header for a listed file), `live -S`, `alloc` (the predecessors'
  procs and allocator runs come first in the run's counts: `alloc._proc_offset`; table, `--solve`, `--frame`,
  `--scratch` checked on the constructor).  The run goes to a scratch directory and only FILE's object is kept.  The
  predecessor's directory is appended to the include path after FILE's own (first match wins, so FILE's headers
  resolve as alone).  Cache record: `"after": [[pred, its headers]]`, in the stamp; `fresh` also compares the chain;
  `seed` rewrites the paths; `after_key` goes into `ssm try`'s cache key.  `tu`/`try` of a predecessor print "N.cpp
  is compiled after this file: its verdicts are not re-judged by ..."; `scan --quick` gates the dependent because
  its stamp changed (it is recompiled, so it is in the pending set).  `ssm link` links the cache: test_link passes.
- **What else differs** between a file compiled alone and after another (scripts/test_after.py, OMF record by
  record): for the proven pair one LEDATA record of `_TEXT` (the constructor's tail, 8 bytes) and the LINNUM record
  placing it, nothing else; for engine/SimGui/code/ssGuiActiveTextEdit.cpp after game/code/ssInterp.cpp (another
  directory) and game/code/ssCameraOrbit.cpp after game/code/main.cpp, the object is byte for byte the one alone.
- **The evidence rule**: `bin/ssm after FILE PRED [--write]` (ssm/after.py) judges every function both ways as `tu`
  does; "accept" when at least one is better (verdict, then instructions agreeing) and none worse or unpaired.
  `ssm scan` (full) notes a listed pair that no longer changes anything, or no longer only improves.
- **Tree-wide** (scripts/after_all.py, 7 workers, ~10 minutes; `reference/alloc/sched-probe/after-all.tsv`): all 559
  `.cpp` modules of link.order with a `.cpp` above them, against that one (19 have library members or `.asm`
  between): **only the constructor changes**, in either direction; no MATCH function depends on being compiled
  alone; the rule accepts only the proven pair, which is the one listed.
- `scan --check --base 7d9f2db`: +2 / -0; rows changed: 0x004f8490 the constructor DIFF -> MATCH, and a new row
  0x004f908c `@SimGui@GuiActiveArray@3$vsn` MATCH (8 bytes, module `-`), placed now that the constructor is.
- **Shapes.**  readlocal copies a bare member's constness, looked up through the bases (setSelected's
  `const HardPointDefinition *m_hardPoint` gave a non-const local that did not compile).  elsereturn also: at a loop
  body's end `if( c ) break; S;` <-> `if( !c ) S; else break;` (both negation spellings); on 8fc2e96^
  sendScoreboardColumns goes DIFF 57/73 -> MATCH with either loop rewritten.
- Tests: test_after (new), mutate.py 12 3 (208 valid mutants, none MATCH: string 56 REF; constant 63 DIFF 1 LOST;
  callee 17 DIFF 7 REF; reorder 61 DIFF 3 REF), xval_old_pairs, test_units, test_series, test_imports, test_link,
  test_sweep, test_live, test_flow, test_shapes pass; test_alloc fails two checks on registerOrReplaceEntry, which
  has been DIFF since its `(void) manager;` was removed (a6fec27), not touched by this work: the test's premise
  ("a matched function") is stale.

### 2026-12-02 (night, later): `--frame`'s pairing guards, two stale tests, `--sub` spans, frame facts, namedtemp groups

- **`alloc --frame` mispairings** (four of eighteen verdicts a worker round checked by hand).  Reproduced from the
  debugged frames: HercPlugin::consoleCallback's `target` pairs with [ebp-0x228] x4 and [ebp-0x214] x3 and the verdict
  took the most common as one 540-byte home; ssPostLoadoutActionEvents' `run` had a tie ([ebp-0xd] x1, [ebp-0x4] x1:
  "a 9-byte home before run"); drawSensorRangeRings a `<temp>` tie ([ebp-0x10] x1, [ebp-0xc] x1); ESBasePlugin's `pm`
  and `reps` have each other's offsets and the first was read as a 12-byte home.  Now (`frame_verdict`,
  `frame_blocks`, `frame_pairs` returns each pairing's source lines): an unsafe home anchors nothing; several offsets
  each with two uses or more in separate line blocks -> "X pairs with 2 offsets in the original (.. in lines A-B, ..
  in lines C-D): one variable per block there" (with the others that do so); a stray pairing is set aside; homes whose
  original offsets are their own in another order -> "X and Y have each other's slots" / "N homes sit in another
  order"; a home on the original slot of a home that agreed (not the one just before it) -> "X pairs with Y's slot in
  the original: the original builds that value straight into Y"; a gap across unpaired slots -> "N bytes not accounted
  for between X and Y: K slots of ours pair with nothing there"; under half the homes paired safely -> "not judged".
  The original's first use is looked for past the last home that agrees (ssPostLoadoutActionEvents now names `mov
  BYTE PTR [ebp-0xd],0x0`, the original's inRun).  test_alloc.py `section_frame_pairing` (synthetic: per block,
  interleaved lines, a stray use, a swap, a rotation, built in place, the adjacent extra record, a gap across unpaired
  slots, not judged).
- **The table rerun** (`reference/alloc/frame-all-2026-12-02b.tsv`, the 70 DIFF functions of a `.cpp` under src/,
  4 lanes, about 25 minutes; old table 64 rows, 63 in both): frames agree 31 -> 36, the original has a home more 14
  -> 7, ours has records more 9 -> 10, nothing paired 9 -> 10, totals differ 1 -> 1; new kinds: two homes exchanged 2
  (ESBasePlugin, onConnectionAccepted: `teams`/`sb`, the record order an earlier pass had read by hand), one variable
  per block 1 (HercPlugin), built in place 1 (GuiPilotSummaryCtrl::load: the bio's `newExtent = Point2I( .. )`
  temporary on newExtent's slot, what pass 8 found), gap across unpaired slots 1 (Flyer::updateGroundNavigationState),
  not judged 1 (ssAiComputeDistanceToContainerBounds, 3 of 13).  Of the 18 functions the round checked by hand
  (OPEN lines `pass N, opus` of 2026-12-02), 18 now agree with the worker's reading: the four mispairings are fixed,
  buildScopeAndCameraInfo and PilotSummary changed with their source, the other twelve are unchanged and were
  confirmed by hand.
- **Stale tests.**  test_alloc.py's matched function is ssDescribeSingleMountedType (0x0041a5a4, MATCH: i EDX, slot
  EAX, matchingBitCount and descriptionTag EBX; the variant that breaks it declares descriptionTag at the top, DIFF
  9/46).  test_live.py failed seven cases at the start commit for the same reason (registerOrReplaceEntry lost its
  stand-in; simConnect's `transportAddress` is homed since its source changed) plus collisions when two `live` runs
  share lane 0: its registerOrReplaceEntry cases now compile a fixture copy with the mention put back where the OPEN
  line says it stood (`live --with`, `try --text`); simConnect's check reads `this`'s register.
- **`--sub` in `live`/`alloc`** looks for an OLD that occurs more than once in the file in the function's lines the way
  `try` does (`cli.function_span`, the first line record of the scan's compile), not from the listing's `?debug L`
  lines.  The exact failure was not reproduced (every multi-line OLD tried was accepted by both before the change);
  the message now says when the whole multi-line text is what was counted.  test_live.py `test_sub_multiline`.
- **Measured** (reference/BCC32-ALLOCATOR.md, lessons/frames.md): a one-member struct's member is homed but
  copy-propagated within a statement (`mov [n],ebx; mov [t],ebx; fild [t]`); `(void) &n;` gives `fild [n]`: the stat-cap
  family's memory `Int32` is address-taken, not an aggregate; an unused `Point2I` or two-int struct gets an 8-byte
  home with no code, an unused `Int32` none.
- **Shapes.**  namedtemp also names every constructor temporary of one call together (all pure, no other call), and
  the reverse for a call whose arguments the statements before it build (`T name( .. );` used once there, or `name =
  T( .. );` of a local whose next mention is a whole assignment), when in place (bcc32 evaluates right to left) no read
  moves across a call: on 0ebea6c^ GuiPilotSummaryCtrl::load 519/592 -> 575/598 (the worker's fix, less the +1 of the
  formatControlString arguments).  test_shapes.py `section_namedtemp_group`.  `defaultargs` not added: a probe
  (`formatControlString( .., ctl->extent.x )` against `.., false, TRUE )` and `.., false, true )`) compiles the three
  alike; the worker's +1 came from `true, false` -> the defaults, a change of values (the original passes the defaults).

### 2026-12-02 (structure of the linked image): the five pairs, gdmanag's 204 bytes, ilink32's unwritten bytes

- **ilink32 writes only LEDATA.**  A byte of a segment that no enumerated-data record gives (the runtime's `xchg
  bx,bx` pad after a function in a 16-bit LIDATA record; an assembled module's iterated tables and `dd ?`) is not
  the object's: the linked image holds whatever ilink32's buffer held (00 00 after `_srand`, 17 8b after
  `__setargv`, "Noise" inside g_timer.asm's `_DATA` in the original).  `omf.Section.unwritten` lists those bytes;
  `match._gaps` and `_data_same` leave them out.  Every byte of bcc32's own objects is LEDATA (test_link checks
  it), so only library members changed: 14 rows (5 runtime DIFF, 9 assembly REF) to MATCH.
- **Placement**: a library member's REF row places it (its bytes agree); where two members match one address
  (rn_nontx's `_GFXRenderSpanC/S` are rn_filln's first two; `__splitpath` is in four members) the run it
  continues has it.  rn_filln.asm, FNMERGE.C, _WACCESS.C are not in the original and are gone from link.order.
- **link.order by hand**: ts_template.cpp after ts_partInstance (its one reached instance, `Vector<TS::Face>::resize`,
  is 0x006336e0); fn_table.cpp after gdmanag (no code; `rclip_table` is the original's 204 bytes at 0x00719124);
  CVTFAK.C/CVTFAKW.C at 0x006c0d8c/0x006c0da4 (12-byte functions the search cannot place).  `_DATA` now has all 427
  placed modules at their address; `.text`'s list has only game functions' sizes.
- **The object cache**: `compile_one` does not stamp an object when a file it read changed while bcc32 ran.
  `scripts/mutate.py` beside an `ssm map` once left 328 objects built from mutants stamped as the restored files'.
- **`ssm image`**: the data account (each placed `_DATA` module against the original at its own address: pointers
  whose target moved, pointers elsewhere, relocation sites in one image, content); `--why` and `outline --emitted`
  pair an instance with no row in state/ (a `$vsn` thunk set, an out-of-line inline) with the one unclaimed start
  of the range that has its bytes (BYTES, a report only), and count a function-list start inside a DIFF function's
  constant pool with the function.
- Open: the content runs the data account lists (string order in simInputPlugin, ssSaveLoadDelegate,
  ssDebriefDelegate, simTerrain, ssMapViewSave; `.sae .dtb .dtf` order in ssHudDlgChat, ssSPMainDelegate,
  ssVehLabDelegate; virtual-table order in ssInitializeServer and ssHudCtrls); `Resource<TS::MaterialList>::unlock`
  (LOST: the original has no copy, our link lays none out); the three `xor eax,eax; ret` functions at 0x00461a34..3c
  (no name from any evidence); runtime members the original has differently (no perror or `__umask` code there).

### 2026-12-02 (the prototypes folded in): `alloc --table/--rewrite/--propose/--ranges`, `--frame` on giants, five shape kinds

- **"The debugged compile does not describe the judged object" (buildNavigationGrid, pass 9): not reproduced.**
  `ssm try .. --alt "y < 256" "256 > y" --show 1` (also with SSM_NO_PCH=1, compiled, not cached) and `ssm alloc ..
  --sub "y < 256" "256 > y" --against` agree: the variant changes the loop's test (`cmp edi,0x100; jge` at the top,
  8 bytes, the original's 1896), not the allocation; the table is the same in both, and in both objects the cell
  pointer `c` is in ESI and the counter `i` in [esp+0x14] (ours `xor edx,edx; mov [esp+0x14],edx; mov esi,[esp+0x14]`
  where the original has `xor esi,esi`).  The +55 exact is the labels lining up after the 8 bytes.  `alloc --sub`'s
  `against` line moves (488 -> 537 paired), so the text reaches the debugged compile.  What did not take a variant:
  reference/alloc/cut-probe/trial.py (it read `alloc.table` with no text at all).  Every `alloc` mode compiles with
  `bcc.command` (the scan's flags, `after` chains, the variant's copy by `trial.layout`), `--scratch` adding `-O-S` by
  design; `--against`/`--frame`/`--propose` pair with the object `live.aligned` compiles as the scan does.  Guards now:
  `--rewrite` says when a run's own sorted table is not the one the table run read (record addresses differ from run to
  run: compared by weight and name); test_alloc.py: a variant whose registers differ shows them, the model reads the
  variant's text.
- **`ssm alloc FILE NAME --table`** (`alloc.creation`, `render_creation`): every entry by creation index `cN` (loop
  pass / list / counting, order.py's rule), counted and sorted weight, rank, register, the original's, and the live
  model's weight chain per mention group (`2 x 0.08 (case arm of 46 /46+1, if /2+1, loop x4)`; a name several entries
  share gets every mention); the cut; the tie group the cut falls in, in creation order; "table full: N of M records
  have no entry" past 127.  **`--rewrite SPEC`** (several, each scored; `cN`/NAME head, `cN@P`, `-x` just below the cut,
  `pad@P` an address-taken entry from below the cut; `--show N`, `--layout`, `--hunks`): exact, layout-blind, bytes,
  distance, hunks.  HercPlugin::consoleCallback `--rewrite 'c13@25,c40@30,-c56,-con'`: **3986 of 4286** (the recorded
  trial; `c13,c40,..` as a head is 3426).  ssParseSquadOrder on 498a2ca^ (`--text 498a2ca^`): as it is distance
  **1619** (the recorded base); the research's exact SPEC was not written down: Speed's four at #27..#30 guessed as
  c36..c39 gives 1063, c41..c44 1063, c47..c50 1111 (the record: 1091).  **`--propose`**: homes of ours below the cut
  none of whose uses pairs with a stack operand of the original (in), registers of ours where the original's slot pairs
  with no home of ours (out, named occupants only) -> a SPEC, run once; on ssParseSquadOrder 498a2ca^ it proposes
  `c84@28,c15@29,c20@30` (1619 -> 1507).  **`--ranges`** (colour.py's breakpoints armed for the chosen run only,
  `_RANGES_GDB`; `colour_model` with the reason of each pick): buildNavigationGrid: the model gives 31 of 31; "the first
  whose register differs: #11 x, ours EDI, the original ESI; pick 8 (the largest demand left, 7): free
  EAX,EDX,ECX,EDI,EBP, refuses EAX,EDX,ECX: EDI; ESI is held by @temp2" (a name several entries share is not judged).
  `--text REV|ALTFILE` and `--with` for every alloc mode.  reference/alloc/cut-probe/ and colour-probe/ deleted.
- **The live model**: `IF_NESTED_FULL` (a plain if whose statement holds an if/else or switch, not inside a loop of
  it, not halved unless it ends in break/continue) and `TIE_CREATION` (ties: loop-assigned first, then declaration
  order); both on, the old rules behind them.  Agreement with the compiler's sorted table (pairs of named candidates,
  each name one entry, positive in both) over the 93 rows of solve-all-2026-12-01.tsv (scratch scripts, not kept; this measure leaves out names several
  entries share, so it is not the 78.3% one above): both off 4,335 of 4,800 pairs (90.3%), 31 full orders of 93; ties
  only 4,336 (90.3%), 31; nested-if only 4,353 of 4,804 (90.6%), 32; both on 4,354 of 4,804 (90.6%), 32.  A small gain
  both ways, so both stay on.
- **`--frame` on the giants**: the original's frame past a page (the probing loop `push eax; mov eax,N; add
  esp,-0xffc; push eax; dec eax; jne; .. add esp,-Y`: 4 + N pages + Y) and `enter` read: ESBasePlugin "0 bytes" ->
  10820.  Pairs across switch arms (`live.arm_of`: the cases that reach each instruction, by the jump tables) are left
  out of the pairing; over 40 homes, any home on several offsets (not one per block) withholds the verdict ("verdict
  withheld: N homes pair unsafely").  HercPlugin now: "ours has one record more before `v`: `<temp>` (line 408, `(
  *j )->getId()`) .. BELOW THE CUT (#44 of 127)": c13, the entry the table trial moves in.  ssParseSquadOrder on
  498a2ca^: withheld (4 homes).
- **Shapes.**  (a) the ProfileDelegate::onMessage site IS generated by sharedcounter (`const char *` counters); alone it
  is exact -1, layout +0, distance 31 -> 27, so neither the climb nor `--depth` took it.  The other half of the fix,
  `GuiComboBox *combo = static_cast<..>( .. ); combo->getContentTextList()->getSelectedText()`, was no kind:
  chainsplit now also moves a split back to a cast.  `--depth` also combines variants that lower the graded distance
  only: on 31b5628^ `--shapes chainsplit,sharedcounter --depth 2` is MATCH.  (b) **gatenest** (new: the last test of an
  && nested; ifchain split at the first only, so the site was not generated): f48454b^ ssAreaRunPartDestructionWalk
  856 -> 899 of 901.  (c) **earlyblock** (new: `if( c ) J; rest` with the rest ending in a jump -> `if( !c ) { rest }
  J`, where earlyret refused "the jump does not equal falling off the block's end"; and back): 498a2ca^ ssParseSquadOrder
  L287 + L349 together 798 -> 1708 of 1863, distance 1619 -> 50.  (d) **ctorargs**, (e) **declswap** (decl swaps the
  top run only, both pure), (f) **accessortemp**: new, with positives and refusals (test_shapes `section_week_kinds`);
  no pre-fix text was named for them.  kinds.tsv does not list the new kinds yet.
- **The data account** (`image.data_account`): a module is compared over its room in the original only (to the next
  placed module; listed as `compared to its extent`); pointers into one module that all differ by one displacement are
  `target moved` (`into a module that sits off as a whole`), not `points elsewhere`.  Today's link has 0 of either (the
  source was fixed), so test_link.py checks both on synthetic images.  **`ssm data FILE --why`** takes the module's
  placed address from state/data.tsv and does not align before it; a first difference that is an item of ours further
  on says "the same items in another order": ssHudDlgChat.cpp and ssVehLabDelegate.cpp on 8a4fe77^1 (test_link.py
  `test_why_base`).

### 2026-12-02 (after the cut round): an honest pad, `--propose` single uses, splitcounter, locators

- **`--rewrite -c41,-c42`** works as written (cli.join_dash_values joins a dash-leading value to `--rewrite`).
- **`pad@P`** is now one entry more at P and nothing else (alloc.pad_script, at 0x411bd4 after the cut: an entry of
  weight -1 on a synthetic record no statement mentions and no home pass sees; the real entries re-indexed, those
  pushed past 31 at the cut's index, the count, 0x4a0174 and EDI as the compiler leaves them; reference/
  BCC32-ALLOCATOR.md "One entry more").  Proof (test_alloc `section_pad`): GuiPilotSummaryCtrl::load on 172f013 with
  `.set( .. )`, `pad@20,pad@21`: 599/605 (603), 2241 bytes, the same diff as a9ffbe3's two named pointers.  The old
  borrowing gave the same numbers where it could borrow: Vehicle::updateArtilleryState `pad@20,pad@20` 505/642 (623),
  2396 bytes both ways (the 20 bytes are the two entries pushed out, homed), so that report was no side effect;
  loadVehicleDefWithInventory `pad@20,pad@20` now runs: 89/155 (134), 503 bytes, worse than as it is (112/136, 493).
  A full table (127) says it cannot simulate the last-made record losing its entry.
- **`--propose`** follows a slot the original writes once through each load to the instruction that uses the value
  (alloc.written_once, _counterpart_reg): read twice or more is strong, once is a single use (weaker); an occupant
  the listing does not name is found by --ranges' live lines (one more debugged compile, only then).  Two SPECs, both
  scored: the strong evidence, and with the single uses (when they add anything); outs that are exactly the last
  above the cut come as pads.
  buildMapObjectList: before "no record ..."; now three single-use temporaries #28..#30 -> `pad@28 x3`: 599/879
  distance 165 -> 620/911 distance 15 (3880 bytes against 3864).  ssAiUpdateMaintainRangeTask: before `c23@29,c37@30`
  (381/413, 1780 bytes, worse: the ins without the out); now `-c14,c23@29,c37@30` (ev out, followed through its two
  loads; 415/443, 1776 bytes, distance 153 -> 18; `-c14` alone 384/425).
- **Shapes**: splitcounter (new; from 172f013 with onceuse's `width` it gives WaitRoomDelegate::load's HEAD text,
  1011/1012); indexwalk and pointerwalk write `( *p )->` before a postfix operator (the WaitRoomDelegate variant
  compiles now: 930/1001); readlocal keeps `const` for an element of a const array (buildMapObjectList's failed
  compile).  structcopy's `newExtent = Point2I( a, ( (T *) c )->getHeight() )` -> `.set( .. )` was NOT reproduced: it
  is generated at 172f013 (`ssm try .. --text 172f013 --shapes structcopy`: L255, 573/594), and for Point2F, Point3F
  and RectI's four arguments; test_shapes keeps the case.
- **Locators in the search**: asm.diff's `ins` (our instructions in an inserted run or a replaced run's excess),
  trial rows' field 14 (their source lines), search.locator: a rise whose rewrite adds instructions at its own lines
  is labelled `locator: ..` in `ssm try`'s ranking, in the climb (chain step `[locator +N]`, a `locator:` line, the
  chain file's `#` header) and shapes_all's note; at an equal score a variant that is not one ranks first.  Flyer::
  updateGroundNavigationState `float z; z = delta.z;` (627 -> 774) and buildMapObjectList `float sensorRange`
  (599 -> 745) are labelled.

### 2026-12-02 (compiler research): phantom entries, argument order, scope labels; `forscope`

- **Phantom entries** (reference/BCC32-ALLOCATOR.md, "Phantom entries"): what a `pad@P` is in source.  Every definition
  is counted before the sort; a dead one is dropped only by the liveness walk after the cut (0x4115a3..0x4115e5, the
  node becomes opcode 0x87; bcc32's `-waus` warning comes from there).  So a local assigned and never read, a `const`
  integral local with a constant initialiser, an inline's local folded to a constant keep an entry with weight and
  leave no code, no live range, no home.  `ssm alloc --table` marks ours `PHANTOM` (alloc.phantoms: inside the cut,
  weight above 0, a register, no bit of its own in its conflict set).  `bcc32 -waus` over the tree: 113 dead stores
  (game and engine; darkstar's own `const int size = objectList.size();` read only by an `AssertFatal`).  Confirmed on
  matched ssNavHeapSiftDown (the dead `Int32 best = i;`: 29/46 without it), setClientConnectToFromSelection,
  applyDefaultServerRules, ESCSDelegate::simDisconnect.  Locators that reach the pads' scores: three `const Int32` in
  buildMapObjectList's contacts loop 911/914; two at Flyer::updateGroundNavigationState's top 784/785.
- **The order of register arguments** (0x41c450, insertion 0x41c3b4): sorted by the argument's demand key (node `+6`),
  equal keys last first (ECX, EDX, EAX) unless the later one's register is held.  Key 0: a variable, a constant,
  `p->m`, `p->a[ i ]`; 0x40: `p->q->m`, `&p->m`, arithmetic, a narrow member, `!`, a compare, `?:`, a member read
  through a reference local, an optimizer CSE temporary.  Explains ssAreaRunPartDestructionWalk's and
  GuiPilotSummaryCtrl::load's orders; no source found for either.
- **Scope labels** (0x40847c / 0x4084cc, IR opcode 0xa6): a declaring block (a `for( int i ..)` header too) puts labels
  at its start and end; the scheduler never crosses one.  WaitRoomDelegate::load: `int j; for( j = 0; j < 9; j++ )`
  MATCH; PlayerManager::destroyObjectArrayOfArrays matches only with the for-init declaration; 23 of 150 matched loops
  change when it is hoisted.  Shape kind `forscope` (both ways; a fresh name when the counter's is declared again).
- Not reached: onNewContentControl's `human` below the cut (by the code a named bool with uses is refused only by an
  address, volatile, the cut, demand or eviction: `-human,c16@30` means human ranks below the help temporary there);
  `point` (a rank question: ownerId must outrank point); the stat-cap `n` (an address taken, still no form).

### 2026-12-02 (scope labels): unwrapblock, wrapblock, bodydecl; `live --scope`; `diff --unscheduled`

- **Shape kinds** (ssm/shapes.py, after `forscope`): `unwrapblock` (a bare declaring block's contents in the enclosing
  scope, per block and all at once; a name declared earlier, by a block unwrapped before, or used after it for something
  else renames the block's, a later declaration of the name is renamed instead: `name2`, the label says the name is the
  tool's; refused for a class with a destructor (Gen._dtor: `~Name(` in the body, a base's or a data member's: a
  Vector), a type the headers do not show, a goto, label or enclosing case label inside, a block directly in a switch);
  `wrapblock` (a run of declarations and the statements to their last use as a bare block, nothing after using the
  names; scopeblock keeps moving declarations into existing blocks); `bodydecl` (every declaration of a braced if/else,
  loop body or case arm at the function's top, uninitialised, the initialisers as assignments; scalars and pointers
  only, Gen._ptr_like; one variant per body and one for every body) and its reverse (`T x;` used only in one body,
  assigned first at its top level -> `T x = e;` there), written by bodydecl and by movetouse.  `forscope`: also `for(
  T *p = a, *q = b; ..)` and pointer iterators (`X::iterator` followed through the class's typedefs and bases: Vector's
  `T*`, SimSet's through SimObjectList/VectorPtr), and now refuses a class type (MHashMap's nested `class iterator`):
  `T x; x = e;` is a default construction and an assignment, not a copy.  From 25d7316f `ssm try .. --text 25d7316f
  --shapes unwrapblock` gives MATCH for Herc::locoTestImage (294/294) and drawControlBorderBox (88/88; unwrapping the
  first block alone is enough); test_shapes `section_scope_label_kinds` checks the generated text of both against the
  commits that matched them (no compile).
- **`ssm live FILE NAME --scope`** (and the section `scope labels:` at the end of every `live` listing; set beside the
  original with --against or --scope): each label of our listing that no jump or table names, grouped by position, with
  its construct (the scope starts at a block's first DECLARATION, not its brace; a for header's end label precedes the
  loop's test); `!` where the original's order crosses the label; `*` where a window the label bounds is in another
  order than the original's (a candidate: WeaponArray::processQuery's is one, and every form without its labels
  compiles to the same code: emission) (live._order_pairs: an alignment, then each left-over instruction paired with the nearest of the
  same text); `?` (weak) where our scheduler swapped two instructions the original has in the emitted order (the `-O-S`
  listing).  On the three pre-match texts it flags exactly the cause (test_live `test_scope_labels`).  Why `live` and not
  `diff --class`: `live` already has the `-S` listing (the labels) and the per-instruction pairing with the original.
  On the nine open order functions: `*` for WeaponArray::processQuery (the window 32-43 ends at the for body's end
  label: `slot`; without that label and the for's the code is the same: emission), HudBaseCtrl::onAdd (the window after
  the second if body's start: `group`), DebriefDelegate::resolveVehicleDefsForLoadout (the window before `for( int j
  ..)`); `?` for GuiIRCListBox::onRender (L102); nothing for the other five.  No `!` (crossing) on any of them.
- **Sweep m** (`reference/shapes/sweep-2026-12-02m.tsv`, `.chains/`; kinds unwrapblock, wrapblock, bodydecl, forscope,
  movetouse; `--all`, budget 300, patience 150; 2506 s): 59 functions, 0 MATCH, 10 improved, 4185 variants.  The
  rises are small (1 to 7 layout instructions) and three are labelled locators; the largest,
  GuiCompList::loadPlaceholderSlotBitmaps 443 -> 489 layout (433 -> 436 exact), is two movetouse moves of plain field
  copies, not a scope label.  So no open function is held by a declaring block's label alone.
- **`ssm diff --unscheduled`**: ours with `#pragma option -O-S` above the function, diffed, and each hunk of the normal
  diff called emission / scheduler.  It cannot see a cut window: BCC32-ALLOCATOR's table had read both locoTestImage's
  and drawControlBorderBox's hunks as emission (corrected there).  `ssm try/live --sub` read `\n` in NEW (outside
  quotes) as a newline; `ssm live --text REV` exists now (the parser lacked it).

### 2026-12-02 (after loadPlaceholderSlotBitmaps matched): declmove, several --variants files, OLD hints, alloc stops

- **`declmove`** (shapes.py `declmoves`): one declaration of a run of consecutive local declarations (the top block's,
  two or more; any other block's, three or more; static/extern, a comment line or a statement ends a run) moved to
  each other place of the run, initialisers kept; a list `T a, b;` split into its declarators, those of one statement
  that stay together written as before (its comment goes with its last declarator).  Over 8: moves by up to 4 places,
  to the run's two ends, and beside a declaration of the same type.  Per crossing, declswap's refusals: an
  initialiser (or array bound) reading the other's name, both calling something, an object with a constructor.
  From ac5d9d09^ the three moves smallA to the start, largeA after smallB, tag2 after tag1 give the matched
  declarations (test_shapes `section_declmove`, generated text).  Compiled: smallA alone is the base's object (459/509),
  +largeA 472/515, +tag2 515/518 (distance 72 -> 35); with the two statement moves MATCH.  The climb does not get
  there: `--shapes declmove,swapstmt --climb --beam 3` 459 -> 480/518 (distance 40), with movetouse 479/518, beam 1
  (8 steps) 479/518: the first move toward the order compiles to the base's bytes, so neither the layout score nor
  the distance takes it, and the best single moves (a float moved down) lead elsewhere.  From the AB text the climb
  takes tag2 (515/518) and three swapstmt steps (519/520) and stops at the beam's 4-step limit: the two statement moves
  are 6 and 4 adjacent swaps.  kinds.tsv has the row.
- **`ssm try --variants A --variants B`** used only B (argparse `store`).  Now every block of every file
  (trial.read_variant_files); a label blocks of two files share is prefixed `file.txt:label`, and `--apply`/`live
  --pick` of the bare label says which names to give.  test_sweep `variantfiles`.
- **OLD "occurs 0 times"** across a line with a trailing `// 0x..` (ssPostLoadoutActionEvents L11795-6): reproduced
  three ways: `\n` written in --alt's OLD (never read as a newline: only --sub's NEW was), the comment left out
  (the text is not there), one blank where the file has 25.  Now --sub/--alt OLD reads `\n` as a line break when the
  file has no backslash-n there (cli.old_newlines), --alt's alternatives as NEW does; a missing OLD's message names the
  nearest text (the longest start of OLD the function has, line and column, the first differing characters, and why:
  a comment OLD leaves out, N blanks against M, `\n` in a variants file), and where OLD matches with blanks and `//`
  comments ignored; `--each` says where its pattern stops matching (trial.each_hint).  A zero-count OLD is looked for
  in the function's lines again (the hint then names the function's text).  test_sweep `oldtext`.
- **`alloc` stops**: each stop under winedbg's gdb stub costs about 4 ms and ssShippedProjectile.cpp runs the
  allocator 553 times; every debugged compile stopped three or four times per function.  Now the counting run stops
  at the proc writer and the sort only, a target run counts at the sort and arms the later breakpoints at the target's
  sort (`enable $b_..`), disarming all of them once it is coloured; `--rewrite`'s base and SPECs compile at once (4
  prefixes).  ssProjectilePointVisibleToLocalView: `--table` 24.9 -> 10.2 s, `--rewrite c1@13` 43.0 -> 13.5 s (the
  reported 3 minutes was not reproduced idle).  Objects compared byte for byte before and after: c1@13, pad@2,
  c1@13,pad@0 there; c2@0, c0@4,c5@0, pad@1 on ssDescribeSingleMountedType.  test_alloc `section_armed`.
  `--rewrite c1@13` gives MATCH for 0x0044d9ac (c1 `point` #3 -> #13): a lead for its source.  Not done: the
  --ranges/--scratch/--frame scripts still stop at every function.
- **Sweep n** (`reference/shapes/sweep-2026-12-02n.tsv`, `.chains/`; kinds declmove, declswap, swapstmt; `--all`,
  budget 300, patience 150; 1392 s): 58 functions, 0 MATCH, 2 improved, 1947 variants, neither a locator.
  ssPostLoadoutActionEvents 69/110 -> 71/112 (distance 62 -> 46): `inRun` declared first (declmove), what `--frame`'s
  "a 9-byte home before run" pointed at; ESBasePlugin::consoleCallback exact 11045 -> 11048, layout unchanged (one
  swapstmt).  loadPlaceholderSlotBitmaps is MATCH since ac5d9d09, so not in the sweep.

### 2026-12-02 (compiler research): the float store's request, a common subexpression's liveness, three tool items

- **Reactor::capacity: MATCH from the compiler** (reference/BCC32-ALLOCATOR.md, "What keeps a value live without code").
  A member read again where the optimizer reuses an earlier load emits nothing but keeps its base live there: `if(
  type ) { const SSBatteryTypeRow * const &b = battery.row; return type->baseCapacity + ( b ? b->capacity : 0.0f ); }`
  15/15 (`ssm try src/game/code/ssSubsystemState.cpp 0x0054f380 --variants ..`); `( b ? .. ) + type->baseCapacity`
  re-reads (the read past the `?:`'s join).  Not applied here (src/ is the workers'); lessons/registers.md has it.
- **HudMtrRadar's constructor: no ordinary source.**  0x41ba78 (IR opcode 0x1d through 0x48e958) asks the picker for
  any register whenever one is free for every constant floating store, before it looks at the value; 30 spellings
  probed (`reference/alloc/probes-2026-12-02/fstore1.cpp`..`3`, `fstore.py`): each asks or loads.  The only other way the
  original's picks differ there is a register held by a live value, which nothing in its bytes defines.  The OPEN line
  stands; nobody needs to try float spellings of the five stores again.
- **`ssm diff --class`**: an immediate is no referent; constants count as referents when a value is missing from the
  other side, immediates and non-stack displacements together (capacity's `add eax,0x1c` against `lea edx,[eax+0x1c]`
  is `order` now; test_sweep `classify`).  **`ssm alloc --variants F --pick LABEL`** (and `--within`) in every mode, as
  `live` has them (test_alloc `section_variants_pick`).  **bodydecl** also writes every body's declarations with a name
  of one type declared once (shared) and each body's adjacent independent assignments swapped: from f573dd8d^ the
  climb `--shapes bodydecl,swapstmt --climb --beam 3` is MATCH in one step (it stalled before: neither half alone
  changes the object); test_shapes `section_scope_label_kinds`.

### 2026-12-02 (after Reactor::capacity): `reread`, `--flow`'s reread line, sweep o

- **Shape kind `reread`** (shapes.py `rereads`): a scalar or pointer local defined once from a plain member read (`T x =
  p->m;`, `T x; x = m;`, `T x; if( ( x = this->a.b ) != 0 )`, `o->list[ K ]`), read twice or more (the test counts),
  never assigned again, of the member's own type -> the member read again at each use, the local gone; a condition
  keeps its test both ways (`if( type )`, `if( type != 0 )`); with the read put first in a `+`/`*` where a use was the
  right operand (before a `?:`'s join the read is still the dominating load); one variant per local, one for all.  A
  call between (other than a plain inline getter), a store through memory or to a member, an assignment to the base,
  a use passed bare to a call -> `rereadunsafe` (UNSAFE), its label naming what lies between.  From e96896eb^, `ssm try
  src/game/code/ssSubsystemState.cpp 0x0054f380 --text e96896eb^ --shapes reread` is MATCH (15/15, the combined
  variant; the plain reread alone 10 layout, dist 52 -> 15, and commute then gives MATCH: both paths exist);
  `--shapes reread,commute --climb --beam 3` MATCH in one step.  test_shapes `section_reread` (generated text).
- **`--flow`**: below a count where the original LOADs a member more often than ours, a `reread:` line names the local
  of ours defined on one of the lines of our loads (the `reread` sites), its other uses and `bin/ssm try FILE 0xVA
  --shapes reread[,rereadunsafe]`.  `next --flow` has columns `reread` (such members) and `reread_locals` (those a
  local holds) and prints the ranking last.  Today: 2 functions (buildDamageRegionNodeTables 1/2, `regions`, unsafe:
  `regions->increment()` between; compareServerListEntries 0/1).  Caveat: a reread that costs no code (capacity's
  kind) has ONE load on both sides, so `--flow` calls it "same computation" and cannot see it; the count finds only
  rereads that emit a load.  test_flow (offline part with a synthetic row, and the live check).
- **Sweep o** (`reference/shapes/sweep-2026-12-02o.tsv`, `.chains/`; kinds reread, rereadunsafe, commute, onceuse;
  `--all`, 56 functions, 39 min): 0 MATCH, 4 improved, all by commute/onceuse and three of them locators (+2/+1
  instructions at their own site): ssProjectilePointVisibleToLocalView 86 -> 87 (`ownerId == view->getId()` ->
  `view->getId() == ownerId`, not a locator), buildMapObjectList 883 -> 885, buildNavigationGrid 532 (exact 474 ->
  529), HercPlugin::consoleCallback 4201 (exact 2653 -> 3059).  No safe `reread` site exists in the open functions
  (16 in their files' matched functions); rereadunsafe 26 compiled, none raised (sites in HudMtrRadar::onRender,
  ESBasePlugin::consoleCallback, buildDamageRegionNodeTables, VehicleRenderImage::updateGroundMaterial).

### 2026-12-02 (after the two in-depth matches): reread of addresses, calllocal's compared calls, `--within`, sweep p

- **reread** also takes `T *x = &p->m;` (`&m`, `&p->a.b`; `x->f` -> `p->m.f`, `*x` -> `p->m`, bare `x` -> `&p->m`)
  and `T &x = p->m;`; a member's address does not move, so only the base assigned (or its address taken) between
  makes it `rereadunsafe`; the typedefs are followed in the type check (`SSVehicleESDamage` is `ESDamage`).  With it,
  two consecutive tests that read the local, `if( !A ) continue; if( B ) S;` (the jump equal to what follows) or
  `if( A ) { if( B ) S; }`, are also generated joined, `if( A && B ) S;`.  From 15af4de3^, `ssm try
  src/game/code/ssVehicleModule.cpp 0x004756b8 --text 15af4de3^ --shapes reread`: the joined variant MATCH (901/901),
  the plain reread 825/895: the address is shared only within one condition.  `--flow`'s reread line skips these
  forms (they load nothing themselves).
- **calllocal** also names a call compared in an if's first operand (in place; at the top and assigned before the
  if; ONE top local for every if comparing the same call) and a call statement's one calling argument (`{ T *m =
  g(); f( m, .. ); }` in braces of its own in a case arm).  Names are the tool's: a constant argument's
  (`SimGame::SERVER` -> `server`), else the callee's last word numbered past the class's members (`manager2`);
  `const` kept on a pointer result; `X::f()` static calls typed (`_call_result`).  From 15af4de3 it generates the
  `server` form for cases 8 and 21 and case 7's braced manager (with `manager2`), but updateArtilleryState's MATCH
  (dad9c1ad) needs five edits at once: those two, plain Play in cases 9 and 10, and the then unused `SimManager
  *mgr;` deleted (with it left: 469/621); each alone or in pairs lowers the score (622..618), so `--shapes
  calllocal,namedtemp,readlocal --climb --beam 3` stops at step 0 (39 compiled).  No kind deletes an unused local.
- **`ssm try --shapes --within FIRST-LAST`** keeps only the rewrites whose changed lines lie in the range (it was
  ignored); `--climb` follows the range through each step's moved lines (`shapes.within`, `map_span`).
- **Sweep p** (`reference/shapes/sweep-2026-12-02p.tsv`, `.chains/`; reread, rereadunsafe, calllocal, ifchain,
  namedtemp; `--all`, 54 functions, 1713 compiled): 0 MATCH, 1 rise: ssProjectilePointVisibleToLocalView 75/86 ->
  76/87 by `SimObjectId id = view->getId(); if( ownerId == id ..`, the rise its OPEN line already records (a new
  local, not kept).  The first run had 81 calllocal compile failures (getString's `const` dropped by `norm`, a
  `T *` from Vector<T>): fixed and run again.

### 2026-12-03: the fold (what bcc32 halves), alloc on file-static functions, zeroinit's hoist, sweep q

- **Which ifs bcc32 halves is decided by a pass, not by the source's shape** (reference/BCC32-ALLOCATOR.md, "Which
  ifs are halved: the fold"; probes `reference/alloc/probes-2026-12-02/jump1.cpp`..`jump6.cpp`).  The front end lowers
  every if to a conditional jump and labels; 0x407854 folds `if( c ) goto L; S..; L:` back into an if node (opcode
  0x8a, the only thing the counting walk halves) when no other label lies between, threads a jump whose label is
  followed by a jump (0x4077f4) when the fold fails, drops unused labels, and repeats each list while it changed.
  Consequences: the statements after `if( c ) continue;` in a `for`/`do` body are halved (playingAnimationsChanged's
  `playing` 5.01), `if( c ) continue; else { rest }` keeps them whole (8); `break` and `return` never fold what follows;
  a plain if or then-arm holding an if/else or switch not directly followed by a jump is not halved (the old
  "ends in break/continue" rule, made exact); nested ifs fold or not by the order of the pass (jF4, jF5).
  `ssm/live.py` `fold_analysis` lowers the function and runs the pass (FOLD; replaces IF_NESTED_FULL's
  approximation); `block_weights` halves what folded.  The listing's truncated long lines no longer swallow the
  following block (a header's paren match stops at a brace).  Over the 48 open DIFF functions under src/, the model
  now gives the compiler's weight for 317 of 715 named entries (287 without the fold), better in 10 functions and
  worse in none; `scripts/test_live.py` `test_fold` holds 79 probe functions.  **Not fixed** (measured on the way): a
  `do` body is counted at the weight around the loop, not x4 (jB1); the model still says x4.
- **`ssm alloc --solve` / `--rewrite` on a file-static function** scored nothing ("the debugged compile failed"): the
  table's proc name is `@name$q..`, the object's unit plain `name`; `alloc.unit_hit` tries the plain name.  On
  ssRunCallbackOverSetMembers: `--rewrite 'c11@7'` (self just above n) MATCH, `self@0` 91/105; `--solve` finds it in 17
  compiles ("n must rank below self: it is 1/256 too heavy": gaps under 0.01 print as /256 now).
- **zeroinit** spells pointers `NULL` where the file writes NULL, bools and byte flags `false`; and hoists a body's
  `T x = e;` to `T x = 0;` before an enclosing loop or at the function's top with `x = e;` in place (const dropped),
  also with the loop body's last `if( a ) { .. }` written `if( !a ) continue; else { .. }`: from 0abcc791^ that one
  variant is playingAnimationsChanged's MATCH; from 6ba53ff3^ `slot = NULL` is readObjectFields'.  **elsereturn**
  also does `if( c ) continue; rest` <-> `.. else { rest }` in a loop body and `if( a ) { body }` ending one <->
  `if( !a ) continue; else { body }`.  With zeroinit or bodydecl in `--climb`'s kinds, `alloc.near_misses` (one
  debugged compile) names the locals within one definition's weight of the entry holding their original register,
  and the variants naming them go first (`order:` line).
- **Sweep q** (`reference/shapes/sweep-2026-12-03q.tsv`, `.chains/`; zeroinit, elsereturn, earlyblock, bodydecl;
  `--all`, 48 functions, 2718 compiled): 0 MATCH, 4 layout-blind rises, none a locator, none applied:
  HercPlugin::consoleCallback 4201 -> 4210 (`SimObject *orbitCamera = NULL;` at the function's top, exact 2653 -> 3077,
  dist 370 -> 273), updateGroundMaterial 200 -> 203 (`Int32 materialIndex = 0;` at the top; dist 46 -> 51),
  buildMapObjectList 883 -> 885 (bodydecl `elapsed`; exact 601 -> 498), updateVehicleStatsDisplay 503 -> 504
  (bodydecl `shown, maximum`; exact 451 -> 448).  `bin/ssm try FILE 0xVA --variants
  reference/shapes/sweep-2026-12-03q.chains/0xVA.txt` reproduces each.

### 2026-12-03 (after three worker rounds): loop forms, variable identity, incuse, else-if; alloc by marker, propose, the model

- **forwhile** (extended rather than loopform: it already split a header into init, test and step and held the continue and
  scope refusals; loopform is about break placement in arbitrary bodies): every loop is read into its parts (shapes.py
  `_loop_canon`: the header's init or the declaration/assignment before the loop that sets a variable the test, the step
  or B uses; the header's step or B's last statement stepping a variable of the test) and written in each of nine forms,
  one variant per form: `for( init; c; step )`, `init; while( c ) { B step; }`, `init; do { B step; } while( c );`,
  `for( init; ; ) { B step; if( !c ) break; }`, `for( init; ; step ) { if( !c ) break; B }` and the `init; for( ;; )` /
  `init; while( true )` spellings of the last two, from any of them.  Between a first-tested and a last-tested form only
  when the first test is provably true (an integer init and a constant bound: literals, `#define`s and `const` integers
  of the file), else as **forwhileunsafe** (UNSAFE, label "assumes the loop runs at least once").  A `continue` in B: only
  forms whose continue does the same (the step then the test, the test only, or neither) are written.  A declaring init
  moved into a header stays `T x;` before it when x is read after the loop or declared again.  **The brace-less bug**:
  `for( gy ..) for( Int32 gx ..) s;` gave `for( gy ..) Int32 gx = 0; while( .. )` (buildNavigationGrid's "Undefined
  symbol 'gx'", and silently a different loop where the init was an assignment); a loop that is a brace-less body is now
  braced when its form is more than one statement.  **Combined**: every loop of one form in another at once, and, when
  each declares its own counter of one name and type before it, that counter declared once after the leading
  declarations: from ecb75233^ `ssm try src/game/code/PlayerManager.cpp 0x0041d32c --text ecb75233^ --shapes
  forwhile,mergevar,bodydecl --climb --beam 3` is MATCH in one step (before the combined variant: 0 steps; each loop's
  form alone scores below the text, and the climb takes no step that keeps the score).  From 694e7707^ the table loop's
  `for( i = 0; ; ) { ..; i++; if( i >= SS_HUD_MAP_RING_POINTS ) break; }` is generated in the safe kind (the bound is
  the file's `#define 31`); the climb with splitcounter reaches 360/372 (the commit's 380 also needs the loop's own
  function-level `k` beside i: `Int32 i, k;`, which no kind writes; `for( Int32 k ..)`, splitcounter's, is 365/379).
- **mergevar** also merges two locals of one type whose scopes do not hold each other's declaration (a loop body's and a
  later statement's, two sibling blocks'): ONE `T x;` after the leading declarations, uninitialised, each declaration an
  assignment (a bare `T x;` goes), the second renamed; names of one stem or two pointers to one class.  From fd99152e^ it
  writes ssPostLoadoutActionEvents' `MountPoint *slot;` (same object as the text alone); with the commit's `DWORD descTag =
  ssDescribeSingleMountedType( slot ); if( !descTag )` (no kind writes that local: calllocal generates nothing there) it
  is MATCH.  **sharedcounter** also joins a loop with a counter of its own to the function's counter that other loops
  assign in their headers (`T a;` moved above it when it stands below), and that join with every loop nested in another
  that counts with `a` given a counter of its own (a free name: i, j, k, n, m); **splitcounter** gives a nested loop a
  counter under a free name, and every nested loop at once.  From 221bc2d8^ `ssm try src/game/code/ssNavigation.cpp
  0x00488224 --text 221bc2d8^ --shapes splitcounter,sharedcounter --climb --beam 3` is MATCH in one step (the join alone
  525 layout, the two splits 513, against 532: the climb stalled at 0 steps before).
- **incuse** (new): `a * ( n + 1 )` (any single `n + 1` / `n - 1`: in parentheses, a call's argument, an index, a whole
  right side), n a local scalar or pointer not read after it nor around a loop -> `n++;` before the statement and `n` in
  place; and back.  From 80094779^ it writes the commit's text (177/181 -> 183/183 exact/layout, as the commit).
- **elsereturn** also writes `if( a ) { ..; return; } if( b ) {..}` -> `.. else if( b ) {..}` anywhere (return, break or
  continue ending the arm), and drops an else after a then-arm ending in `break`.  Inside an arm of an if/else it is also
  composed (shapes.py `_composed`) with that if/else's arms swapped (reversecond) and every top declaration moved to where
  it is first assigned (movetouse's new "every" variant; declare_in_body also moves a declaration to its first assignment
  in its own block): that one variant is ed941907's text, and `ssm try src/game/code/ssDamageCtor.cpp 0x00463ee8 --text
  ed941907^ --shapes elsereturn,reversecond,movetouse --climb --beam 3` is MATCH in one step (each of the three alone:
  139, 140, 155 against 155 layout; 0 steps before).
- **`ssm alloc FILE 0xVA` on an edited file**: `live.select` takes the function the source's `//@ 0xVA` / `//@WRITTEN 0xVA`
  marker stands above when state/ has no name for the address among the listing's procs (the text compiled: the
  variant's or the file's); test_alloc checks it offline.
- **`--propose` and orbitCamera** (HercPlugin::consoleCallback, c80): reproduced (the SPEC was `-c56,c13@29,c40@30`).
  Cause: neither the EBP frame nor a jump table: the register-blind alignment slid the original's `mov [ebp-0x1b8],eax;
  mov edx,[ebp-0x1b8]` onto ours' next arm's `mov [ebp-0x1c0],eax ..` (ours has `mov esi,eax; test esi,esi` there), so
  the slot counted as paired with a home of ours and was skipped, and its reads followed the slid pairs.  Now an original
  slot counts as paired only through a home of ours that pairs with no other original slot, and a slot written once whose
  reads give no occupant is traced from its definition: the instruction before the store found by a unique anchor (a text
  that occurs once on each side, `mov edx,<_DATA+0x6ef>`), ours' `mov esi,eax` after it, the listing's occupant of ESI.
  Now: `out: orbitCamera (c80, #8): the original stores it to a slot once and loads it 2 times`, SPEC
  `-c80,-c56,c13@29,c40@30` (3084/4159, as the OPEN line measured by hand).
- **The live model** (ssm/live.py), from HudMtrRadar::onRender (model/table before: target 5.54/7.52, teamColor 4.03/2.34,
  distance 1.51/3.00, azimuth 2.52/4.01): (1) bcc32 -S cuts long source lines in the listing; the cut `getString(
  manager, .. ? IDSTR_RADAR_ACTI` left a parenthesis open, so `if( target ) {..}` folded and its switches lost their arms:
  each cut line is now the source's line it starts (`untruncate`, UNTRUNCATE); (2) a scalar's or pointer's declaration
  without an initialiser counts nothing (`bare_declarator`, BARE_DECL_FREE: teamColor's 1.0; an object's declaration
  still counts, ssAiComputeBearingToTarget's `Point3F fwd;`); (3) a do body at the weight around it (DO_FLAT, jB1, jA17).
  All four onRender entries now equal the table (test_live `test_model_2026_12_03`, offline).  scripts/model_vs_table.py
  (new; the last pass's comparison was not kept) runs the comparison over the open DIFF functions:
  `reference/alloc/model-vs-table-2026-12-03b.tsv`: 45 functions, 734 named entries (a name one entry has, a positive
  count; within 1/128 of a use); the model as before (the three switches off) agrees on 288, as now on 390; better in 24
  functions, worse in none (HudMtrRadar::onRender 5 -> 18 of 41, ESBasePlugin::consoleCallback 0 -> 12 of 25,
  GuiCompList::setSelected 13 -> 21).  The last file (`model-vs-table-2026-12-03.tsv`, 317 of 715) was another script's
  measure on the text then; it is not comparable entry for entry.
- **Sweep r** (`reference/shapes/sweep-2026-12-03r.tsv`, `.chains/`; forwhile, forwhileunsafe, mergevar, splitcounter,
  sharedcounter, incuse, elsereturn; `--all`, budget 300, patience 150; 1626 s): 44 functions, 0 MATCH, 4 improved,
  1852 compiled, none a locator, none applied: HercPlugin::consoleCallback 3077/4210 -> 3365/4224 (dist 273 -> 233:
  mergevar, the setHercOwner and setTurretOwner arms' `slaveSet` as one function-top `SimSet *slaveSet;`),
  Flyer::updateGroundNavigationState 627/777 -> 630/780 (`else if( groundClearance > ..` after a returning arm),
  handleTargetedVehicleEvent 381/404 -> 372/409 (exact down; a head-break for and an UNSAFE do loop over
  `playerReps.size()`: assumes a non-empty list), drawSensorRangeRings 367/380 -> 373/381 (the ring loop over
  `m_icons.size()` as `for( i = 0; ; ) { ..; i++; if( i >= .. ) break; }`: UNSAFE, assumes an icon).  `bin/ssm try FILE
  0xVA --variants reference/shapes/sweep-2026-12-03r.chains/0xVA.txt` reproduces each.

### 2026-12-03 (later): `alloc --source --target`, the weight-only rewrites combined by the model

- **The gap**: a `--rewrite SPEC` proves the original's table; the source that gives it was found by hand, because each
  rewrite that changes weights without changing code compiles to the same object alone (no score change: the climb never
  takes it) and matches needed two to five together.  **`ssm/wsolve.py`** (new) searches the COMBINATIONS with the
  model instead of the compiler: `bin/ssm alloc FILE 0xVA --source --target T` (or `--target-from-rewrite SPEC`: every
  ordering the SPEC's table changes, nothing else; or `--solve --source`: --solve's answer as the target; the old
  one-rewrite search is `--source-rewrites`).  Grammar (the module doc, `--help`): `X>Y`, `X<Y`, `X>@P`, `X<@P`, `X@P`,
  `-X`, `+N@P` (N entries more at P: a pad's source), comma = all, `|` = any; X a name with one entry, cN or @tempK.
- **How**: the base is the compiler's table (alloc.table: counts, priorities, creation); a variant's table is the base
  with each named entry moved by the model's DIFFERENCE between the variant's text and the base's (`live.weigh`: the
  model over any text, a few ms; where model and table disagree on a named entry it is said up front), merged-away
  entries dropped, added ones entered at the model's weight in its creation order, temporaries scaled by the block
  weight of a call their creation neighbours bound (`Model.anchor`: a guess, the table does not say which inline made
  a temporary; judged with `TEMP_SLACK` 2, since their uses can multiply too: buildScoreboardColumns' strnew
  temporaries go 2.02 -> 16 where the call's loop says 8.06), sorted as bcc32 sorts (priority, then creation).
  Locals of one name in different scopes are split by the declaration in scope (`live.weigh`: `name`, `name#2`;
  ChatPlugin has 26 such entries: recipient, entry, event x3, channel x4, ..) and paired with the table's entries of
  that name through the record list (the dump's `R` rows, declaration order, records without an entry included: a
  full table's `i` has 17 entries of more records), else in creation order when the counts agree; a rename by a variant
  (bodydecl's `v2`, which renumbers the later instances) is paired back by declaration order, not counted as an entry
  more (HercPlugin's first run took bodydecl renames for the `+1@30` pad).  Each alternative of a target is judged
  with its own freeze (`-c56` asks nothing of c58; HercPlugin's first runs let any entry rise into c56's place).  `live.Fn.weights` (`ssm live`, `--table`'s
  chain column) still merges them.  Each variant of the family (`WEIGHT_KINDS`: elsebreak,
  elsereturn, earlyret, earlyblock, gatenest, ifchain, reversecond, forwhile, zeroinit, mergevar, splitvar,
  sharedcounter, splitcounter, bodydecl, movetouse, casesink) is weighed once; combinations to `--depth` (4) are scored
  by adding the members' changes (`joined`), the best confirmed by weighing the built text; kept while nothing the
  target does not name changes order (`frozen`; `--loose` off).  A combination is also a change when it reorders the
  declarations (the record list lays out the homes: Damage::repair's movetouse is in no weight).  The best `--compile`
  (12) are compiled as `ssm try` compiles (one per answer: a combination containing an earlier one is left to the
  rounds), then up to three ROUNDS add one rewrite of any kind to the four best compiled (near the lines whose code
  still differs first: a branch sense the model cannot see, ChatPlugin's flushChannel), while the score rises.
  `--chain-out F` writes the best as a variants file; "left:" says what no combination gives, in units.
- **elsebreak** (new kind): `if( c ) { ..; J } S..` -> `.. else { S.. }` / `else S` / `else { S.. } J` anywhere (a
  case arm: S.. up to the next label; the edit starts after the if, so a rewrite inside it combines), and `if( c ) { A }
  else { B } J` <-> the jump in both arms.  **earlyblock** also `if( c ) work; J` -> `if( !c ) J work; J`, the
  negation also in De Morgan's spelling (`shapes.demorgan_negation`).
- **The five known answers**, model part in `scripts/test_alloc.py` `section_wsolve_known` (offline: the base tables in
  `reference/alloc/solve-source-tables-2026-12-03.json`): from the text each PROOF ran on, all MATCH.  ChatPlugin
  (ca4a5e7c^ with killChannel's `<=` form, its OPEN pass 7; `this>argc`): the model's pair (Say's `if( !( !m || .. ) )
  break;` + flushChannel's `else { delete event; }`) 859/862, round 1 adds flushChannel's arms swapped: MATCH, 32 s.
  Damage::repair (ed941907^ with the self arm first, its OPEN pass 10; `remaining>link`): the else-if 167/190, round 1
  adds movetouse's every-local: MATCH, 11 s.  playingAnimationsChanged (0abcc791^, `playing>wasChanged`): zeroinit's
  composite, MATCH in the first compile.  buildScoreboardColumns (ecb75233^, `c4<c7,c8<c11`: the target held already):
  forwhile's combined loops, MATCH.  readObjectFields (6ba53ff3^, `slot>text`): `slot = NULL`, MATCH, 6 s.  From the
  commit before the match (no proof form), ChatPlugin's this>argc and Damage's remaining>link hold already in the base
  table and nothing tells the search which code change to make: start from the text the proof ran on.
- **The nine open targets**: `reference/alloc/solve-source-2026-12-03.tsv` (one row each, the five known answers'
  runs first; `.chains/0xVA.txt` the best combination as a variants file, the known ones against the text their run
  started from).  None matched; each "left:" names the units no rewrite of the family gives, and each run lists what
  the family's rewrites do to the target's entries (squad: every rewrite moves self and n alike or n more; projectile:
  the two gates take point to 1.51 against ownerId 1, and change psc against range; enabled: Say-like
  `if( !c ) break;` arms move clientId and message alike).  HercPlugin: no combination keeps every other ordering
  (c56 and c58 are temporaries tied to 1/256 that the model cannot tell apart); the rounds raised 3689/4203 to
  3961/4261 with `set = NULL` and `fov = 0.0f` hoisted to the function's top (zeroinit x2), not applied.
- **Not reached / next**: (1) temporaries: the table does not say which inline made one, `Model.anchor` guesses from
  its creation neighbours; HercPlugin's target is two temporaries tied to 1/256 (c56 cameraLockFocus's `end()` `this`,
  c58 the `new CameraLockFocusEvent`), which the model cannot tell apart; reading the record's first use (the counting
  walk's statement, under the debugger) would place each exactly.  (2) `shapes.overlap` calls two insertions at one
  place overlapping, so `--shapes --depth` and the climb never combine two declarations added at a function's top;
  `wsolve.overlap` lets them.  (3) `live.Fn.weights` (`ssm live`, `--table`'s chain column) still merges locals of one
  name; `live.weigh` splits them.  (4) The model's `this` stays 1 use under the table in Damage::repair (13.29/14.29),
  ChatPlugin (2.09/3.09) and loadTeamDisableSettings (6/7): one implicit use the members' list does not give.

### 2026-12-08: `alloc --cut`, samereg, sharedcounter's prefixes (after the one-local-fewer round)

- **`ssm alloc FILE 0xVA --cut`** (alloc.cut_specs, cmd_cut, merge_candidates): the round's hand method in one batch.
  On the table read once: `-cN` for every positive entry inside the cut, `pad@0/15/30` once and twice (twice at the
  cut's last place is `pad@29,pad@29`), the first six positive entries below the cut at #30 (`cN@30`); all compiled
  by cmd_rewrite (`-j`, up to 8 prefixes of the lane), about a minute for a 1.8 KB function.  Says ONE ENTRY FEWER /
  ONE ENTRY MORE / A TIE AT THE CUT by the groups that give MATCH, else the best three and `verdict: rise GROUP SPEC`
  or `nothing`; "the cut does not bind" when 31 or fewer entries have a positive priority.  Then one ranges log
  (`--ranges`' debugged -S run) for the candidates: samereg's pairs (below; the compiler's conflict bit drops a pair
  it has live together), registers by place, one register first; sibling loops' counter pairs; a first parameter
  (`void *` or an object pointer) cast once into a local used through `->`, as a member function candidate (no
  generator, by design).  The pairs go to `<work>/cut/Class-name.json`; `shapes.cut_hints` reads it, samereg takes
  those pairs first and the climb puts the variants naming them first (search.run, `order:` line).
- **samereg** (new kind, not mergevar extended: mergevar's contract is a natural name, one stem or two pointers to one
  class, and one declaration at the function's top; the round's pairs had unrelated names and needed the innermost
  common block): two one-declarator locals of one type (`norm` of the head; pointee const must agree; a reference
  `T &a = chain;` counts as `T *`), any names, the second declared after the first's statement.  The first's
  declaration stays (own const dropped; a reference becomes `T *a = &e;`), or, when the innermost block holding both
  is above it, `T a;` goes there and the first's declaration becomes an assignment; the second's declaration becomes
  `a = e;` (`a = &e;` for a reference); the uses renamed, a reference's `r.f` -> `a->f`, `&r` -> `a`, a bare `r` ->
  `*a`.  Refused: an address taken (shapes `_locals`), a name declared again where the other is in scope, a
  parameter of either name, a first-local use between the second's definition and its last use (unless in the other
  arm of an if/else, or only in the second's initialiser: `T *b = a->next;` -> `a = a->next;`), a first-local read
  after the second's definition not preceded by a plain re-assignment in a block holding it, a loop around the
  second's definition holding a read of the first but not its declaration.  At most SAMEREG_NEAR (6) first locals per
  second, SAMEREG_CAP (40) pairs a function beyond the hints.
- **sharedcounter**: another declaration of a counter's name no longer refuses the set when its scope holds none of
  the set's loops and it is not a statement of the block the shared counter goes to (another loop's own `for( Int32 i
  ..)` shadows legally); mentions inside such scopes are not "used outside its own loop"; the first three loops of a
  type are a set too (all pairs were already).  buildObjectiveControls' two objective loops, refused at 18a4c3d4^
  ("declared elsewhere": the drop-point loop's own i), are now generated.
- **`--rewrite 'c30@2.6'`** (and `pad@x`) is a usage message, no traceback; `pad@30,pad@30` (a pad below the cut,
  which crashed pad_script) is refused in words.
- **The round's four functions** (test_shapes `section_samereg`: each pre-match text generates the committed merge):
  from the text one merge before the match (the commit with only the merge undone, in scratch), `--cut` says ONE
  ENTRY FEWER and lists the pair (setSelected: name+warning EBX; buildObjectiveControls: the two i EDI, and also the
  two `heading`s and three `text`s, EBX; resolveVehicleDefsForLoadout: after+old EAX; renderAiDebugOverlay with set():
  half+radius EAX), and `try --shapes mergevar,sharedcounter,zeroinit,samereg --climb --beam 3` is MATCH in one step
  each (10..38 compiles).  buildObjectiveControls matched by merging the two `heading` locals, not the counters: with
  several same-register pairs any one gives the bytes, so which merge is the original's is a reading, not a proof.
  From the commits' parents (fa439140^, 18a4c3d4^, 83988617^, 1e9d737d^) nothing matches and the cut is "nothing":
  each also needed a non-merge edit first (setEnabled(), set() twice, and for resolveVehicleDefsForLoadout three of
  four edits are generated by asgncond, zeroinit's hoist and samereg; the `WeaponArray *array` local reused for
  `before` is no kind).
- **scripts/cut_all.py** (new): `--cut` over every DIFF row under src/, sequential in one lane, the giants last with a
  long timeout, then the merge climb (`mergevar,sharedcounter,samereg,zeroinit`) for one fewer or a fewer rise, the
  split climb (`splitcounter,splitvar,zeroinit`) for one more; `reference/alloc/cut-all-2026-12-08.tsv` and
  `.chains/`.  Run (2290 s, -j 6, nice 5): 37 functions; the cut does not bind in 22; nothing in 10 (ESBasePlugin
  included: its table is full, so pads are not honest there); a rise in 4 (buildDamageRegionNodeTables fewer -c17,
  climb no step; SPMainDelegate::onNewContentControl fewer -c4, climb 384/441 -> 427/445 by samereg `button` +
  `squadLogo` (both GuiButton *, both EAX), every instruction the same apart from the frame, which is 8 bytes short of
  the original's (the known `human` home question); Flyer::updateGroundNavigationState more pad@15 twice and
  buildMapObjectList more pad@0, the split climbs no step).  HercPlugin::consoleCallback: `-c56`, every pad and
  `c58@30` are each MATCH (4286/4286, 15560 bytes; checked again with `--rewrite -c56`): c56, the temporary at #30 (the
  last coloured: cameraLockFocus' `end()` `this`, pass 6's note), is not coloured in the original; one fewer, one more
  and a tie say the same thing there, so `--cut` now says so ("ONE AND THE SAME", verdict `#30 out`) instead of
  three verdicts; the merge climb rose 3689/4203 -> 3750/4258 (zeroinit `pm = NULL` hoisted), no MATCH.
- Not done: wsolve's WEIGHT_KINDS do not include samereg; sharedcounter does not read `--cut`'s counter pairs (only
  samereg's pairs are hints).

### 2026-12-08 (compiler research): recycled induction pointers, statement demand, the radar zero; --cut groups

- **Induction temporaries are recycled from the 32nd table entry on** (0x40d424; reference/BCC32-ALLOCATOR.md,
  "Recycling"): below 32 entries a loop's walking pointer is a new record; from 32 on it is the newest pointer record of
  the nearest earlier sibling loop (then their children's), one register for both loops.  `reference/alloc/probes-
  2026-12-02/lsr.py` traces every request (count, made or taken) and `--force N` opens the gate as a locator.
  loadVehicleDefWithInventory: on pass 13's body (the `oldPlanet;` mention, maintainer's ruling), the quota compares written
  `counted.X[ i ] > stash->X[ i ]`, a counter per quota loop and the weapon loop's value assigned in its compare
  (`if( ( have = counted.m_weaponQuota[ i ] ) > stash->m_weaponQuota[ i ] )`): MATCH (`--variants reference/alloc/
  probes-2026-12-02/loadVehicleDefWithInventory.variants.txt`; not applied: src/ is the workers', and the mention is the
  maintainer's ruling; without pass 13's two edits the loops' change alone is 104).
- **Statement demand is 0x40f2dc** (a Sethi-Ullman count, run after the cut; reference, "Where a statement's demand comes
  from").  buildDamageRegionNodeTables: three linking loops' `node = node->fpNextDetail = f()` as a named `next` each
  (three entries more: the first getNode parameter and the row's common subexpression go below the cut, as shipped),
  with no `aux` local in the link loop: 356 -> 372/407 (381 layout); demand 3 forced on two lines + `c12@1`: 404/407.
- **HudMtrRadar's zero**: no scratch value outlives its statement (0x41bbd3); probes `fstore4.cpp`: no ordinary source.
- **Tools**: `alloc --ranges` read the available registers before 0x418d60/0x418dac set them (the previous function's:
  EBP offered in an EBP-frame function; now read at 0x418db3); `alloc --cut` pairs `Int32`/`int`/`long` alike
  (`shapes.int_class`), prints each pair's weights and ranks a merge into the heaviest entry first, and lists GROUPS (three
  or more of one type whose lives are apart, the sum of their weights: loadTeamDisableSettings' four control pointers,
  12.02); samereg writes each group as one variable (test_shapes `section_samereg_groups`, from e562e730^ — the brief's
  176f2b1e~1 already holds the merge); `--rewrite pad@P` and `--cut`'s ONE ENTRY MORE print the hint of what an entry
  more has been (floats and by-value float parameters, a shared counter, a cast apart from its call).
- `alloc --table`'s "made" column called the optimizer's `@temp`s "list" (they join the record list when made, while
  counting): now "counting".  test_live's onRender weights and two test_alloc checks (FitCaps' frame, the file-static
  rewrite) read today's source, which has matched since: pinned to the texts before (feeb119e^, d34b0d56^, 0ea8ee05^).
- Not done: a natural source for the two remaining weights/demands above; `alloc --source` does not model the
  recycling gate.

### 2026-12-09: the scan against the linked image

The link differed from the original only in the five open functions; the scan still said 72 REF, 1 LOST, two
runtime DIFF rows, 16 uncovered ranges and 99.01%.  Each row, in the link:

- **67 `Vector<T>::increment` REF at 0x00402800, and 68 MATCH rows of the same kind** (other `increment`s and
  `push_back`s at 0x00402814, `SortableVector<..>::compare`, `TS::PointStack::~PointStack`, a TriFan `resize`):
  instances nothing reaches.  ilink32 does not lay them out (the map has only `Vector<void*>::increment` there);
  the scan put them on another instance's bytes by content (`_instances` step 3) and judged the call to their
  own `resize` REF.  The scan now applies the link's rule itself (`Resolver._linked_reach`: roots are the
  non-virtual segments of the modules link.order names; only the first definition in link order reaches
  further) and sets such units aside as `UNUSED` before placing anything (README, "Verdicts"): 676 rows,
  module `-`, no address, the reason in the last column.  The scan's own `_reachable` already knew they were
  not linked, but visited every copy and every library member.
- **`@SimGame@3$vsn` and four `@...Plugin@3$vsn` REF**: their thunk sets ARE laid out, each in its own
  module (simGame.cpp at 0x0059dcfc, ..), with the original's bytes.  A thunk set has no 5-byte fixed run, so
  only a referrer places it; SimGame's vtable was first placed on EarthSiegeGame's identical one (0x006c7f5c)
  and testified 0x00403684, then moved to its own (0x00705304) in `_settle` without retracting that vote.
  `Resolver._other_copy`: a virtual code unit judged REF that matched code refers to at another address where
  its bytes are and it MATCHes goes there.  (The stale testimony itself is left: retracting it on a move
  leaves a one-to-one tie between the vote and the unit's own placement.)
- **`Resource<TS::MaterialList>::unlock` LOST**: not laid out (only ts_partInstance's discarded copy of
  `~Resource` calls it, `link.emitted`'s note); UNUSED now.
- **`@_ftol$qv` (FTOL.ASM) and `___org_stricmp` (STRICMP.C) DIFF**: the wrong member of two.  The link takes
  `__ftol` and `_stricmp` from `src/game/code/stdlib.asm`, which the scan never read; their bytes are the
  original's.  The scan now reads what link.order links besides the sources (`link.order_objects`: the
  `.asm` sources, assembled when stale, and the prebuilt objects under src/; `scan.whole`), so stdlib.asm
  MATCHes and the two members are COPY.  The same brought `_MipBlt` (mipBlit.obj, 0x005f8250) and m_trig.obj's
  six functions in.
- **The 16 ranges of `state/gaps.tsv`**: five open functions; four `$vsn` sets (above); stdlib.asm (above);
  mipBlit.obj (above); CVTFAK.C, CVTFAKW.C, TZDATA.C, _tzset.ASM: runtime members of one or two 6- to 12-byte
  functions, too short for the search, which ilink32 lays out in link order
  (`Resolver._order_neighbours`; TZDATA.C and _tzset.ASM were pulled without a link.order line, now added by
  hand); the import thunks and the zeros after them.  Besides the ranges, 21371 bytes were alignment `nop`s of
  1 to 3 bytes between functions.  The `.text` count is now `match.claimed`: functions, padding between
  claimed bytes, thunks (with the two stamped bytes per DLL group), the section fill.  2004 bytes are not
  claimed: the five open functions and the pads beside them.
- **Totals**: `functions: ... (N open)`, an `unused:` line, the `.text` line by kind, and an `image` line:
  the last `ssm image` of the last `ssm link` (`image.json` beside it) when `link.json`'s object SHA-1s are the
  scanned objects'; `state/progress.json` carries `open`, `claimed`, `image`, `image_note`.  `rounds/merge.sh`
  links and runs `ssm image` before its scan.
- Checked by `scripts/test_link.py` (`test_scan_claims`): no UNUSED segment in the link and every segment
  the link lays out judged; the `$vsn` sets, `__ftol` and `_stricmp` MATCH where the link has them; the
  modules placed by link order where the map puts them; every claimed byte besides functions equal in the
  link (139 pad bytes inside the four modules whose open function is short are not compared as linked);
  no byte of an open function claimed.
- Tests: test_units, test_link (0 failed), test_single (0 match less alone), mutate.py 13 3 (217 valid mutants,
  none MATCH: string 51 REF; constant 70 DIFF; callee 27 DIFF 8 REF 1 LOST; reorder 60 DIFF; mutate.py and the
  xval scripts now scan through `scan.whole`).  xval_old_pairs: 11986 old byte-identical rows MATCH, 1 DIFF,
  49 with no ssm row (instances the old table paired that the link does not lay out are UNUSED now: no address).

### 2026-12-09 (f): two loop counters that are one variable

- **samereg** judges two bare counters by their loops (shapes `_counter_spans`): each declared without an initialiser,
  every mention in a loop that sets it on entry (a for-init `x = e`, or `x = e;` right before a while/do), no span of
  one meeting a span of the other -> one variable, `int k;` dropped, k -> i.  Interleaved loops (k, i, k, i, i, i) are
  apart; a nested pair is refused ("the counters' loops nest").  From 3dbcdb3a `try --shapes
  sharedcounter,samereg,mergevar,splitvar` now has 38 variants, 1 MATCH (689/689); the merge climb is MATCH in one step.
- **splitcounter** gives the reverse (`_counter_halves`): `T i;` counting loops apart -> `T i; T k;`, k counting one
  loop after the first, a run to the last, or two loops (at most SPLIT_PAIRS_MAX = 6 loops).  On HEAD's matched text it
  gives 24 variants, none MATCH (k on loops 2, 4 is 527: `int k;` sat two lines lower in 3dbcdb3a, 547).
- **`alloc --cut`**: such pairs are marked `counters of loops apart` and come first when both share a register and the
  verdict is ONE ENTRY FEWER (`merge_candidates(.., fewer=)`); the hint file feeds them to samereg first.
- The five open functions, `--shapes samereg,splitcounter --climb --beam 3`: no step in any (only SPMainDelegate::
  onNewContentControl generates variants, 5 samereg pairs, none a counter pair).

### 2026-12-12: a second build (1.004), and what its first round showed in the tool

The tree that builds 1.003 is being taken to 1.004 from the same sources (`rounds/build-1004.md`).
`ssm.json`'s `builds` names another original: `bin/ssm --build 1004 CMD` (or `SSM_BUILD=1004`) is every command
against `reference/exe/Starsiege_1004_ssp.exe`, compiled with `-DSTARSIEGE_VERSION=1004` (the build's `flags+`),
with its own state (`builds/1004/state/`), link order (`builds/1004/link.order`, a copy of 1.003's so far: nothing
derives or links it yet), scratch (`<checkout tag>-1004`) and address markers (`//@1004 0xVA`; a plain `//@ 0xVA`
is the default build's and is skipped: `match.mark_for`). It has no function-start list (`"functions": ""`):
one derived from call targets and relocated pointers put 1,154 starts inside known functions on 1.003 and was
dropped; a Ghidra analysis of the 1.004 image is the source to use. `scripts/build_changes.py` sorts a build's
DIFF functions into `layout` (only numbers differ: a class changed) and `code`, and lists the number pairs by
source line (`builds/1004/changes.tsv`, `pairs.tsv`). `rounds/merge.sh` gates every build and rewrites those
tables; it fails when ANY build regresses.

State of 1.004 after the layout round: 16428 MATCH, 23 REF, 109 DIFF, 27 LOST (159 open), 91.72% of `.text`
(from 15001 MATCH, 1567 open: nine classes' new members cleared 1,427 addresses). Open: 107 functions whose
code changed, `rbterr.lib` (1.004 links a rebuilt terrain library; ours is 1.003's), then the link order, the
data and the image.

Two defects the round met, fixed and reproduced the same day:

- **A function the whole scan placed had no address when its file was checked alone** (`diff`: "no address
  known"; `tu`: LOST; `try`: no score), unless another module matched there. The scan places some DIFF
  functions by a caller in another file or by resemblance. `state_copies` now also gives `.placed` (this file's
  DIFF and REF rows at an address nobody else matches): `tu` says where the scan had it, `diff` and `try`
  compare it there (`MERadio::onAdd`, `ssEcmEnabledAndPositive` under `--build 1004`).
- **`ssm data FILE` called the majority's base the data's start.** When the original has bytes more after the
  file's first static, every later reference implies a higher base: simTed.cpp against 1.004 read "base
  0x7370e4 by 174" with its head at (-4), "we have 4 bytes the original has not", when the data starts at
  0x7370e0 and a 4-byte static was missing at +0x10. The start is now the first run's base that two references
  share, the majority is named beside it when it differs, shifts are against the start, and the bytes are
  compared run by run, each at its own base.

### 2026-12-15: 1.004 closed

1.004 is 16844 MATCH, 0 open, and its linked file is the original (README.md, "The 1.004 build"). What it took
after the layout round: the functions whose code changed (worker rounds of five), the OpenGL light map manager
and the Interior's two renderers (`itrlightmapmanager.cpp`, `itrrender.cpp`), and the new terrain as source
(`src/engine/Terrain2/code/terrData.cpp`, `gridToTerr.cpp`, `terrRender.cpp`: 1.003's image has none of it, and
`rbterr.lib`'s members are a build close to 1.004's, read for names and types). `builds/1004/link.order` is
derived from the 1.004 state (`bin/ssm --build 1004 link --derive-order`). The last differences, each found by
`ssm --build 1004 image` after the scan read 0 open:

- **One unit where the tree had two.** 1.004's string pool has unpackVehicleState's literals between the header
  literals and `TaggedClass::dump`'s format, after `Vehicle::t`: `ssVehiclePersist.cpp` was part of
  `ssVehicleNet.cpp`'s unit. `image FILE --why` named it (a virtual table and a type descriptor "outside this
  module's range", literals "the original has no room for here"). The merged unit links 1.003 identically too.
- **An empty function the scan had no row for**: `TerrainRender::renderWaterBlock(bool)` is one `ret` at
  0x0060562c (`.text: 2973692 of 2973696 bytes`; `image --functions`: "the original's room 488").
- **A discarded copy's MATCH stood for the linked copy** (`HazeTriCache::emitFan`, `if (hazed == true)` against
  `if (hazed)`: 42 bytes): `rbgfx.lib`'s member of the same inline matched at the address, ours, the one linked,
  did not. A whole scan's row for a virtual segment is now the verdict of the copy the link lays out
  (`Resolver.kept`, `cli.rows`; `scripts/test_link.py`). With the wrong form back the scan reads 1 DIFF.
- `Vehicle::unpackUpdate`: 1.003's never-used `bool unusedFlag;` is not in 1.004 (one record fewer in a table full
  at 127 entries lets one more temporary in).

## What MATCH did not cover, found by the above

- **A file's own strings and statics** (fixed). A reference into the file's `_DATA` has no symbol
  to agree on and was not checked at all. `Resolver._data_same` now compares the item's content
  with what the original has where its operand points. That moved 68 functions from MATCH to REF.
  Most are real: `BaseShadowRenderImage::drawShadow` uses 0.1 and 100 where the original has 0.15
  and 500; many refer to the wrong string. Three (`Flyer::selectGaitFromGroundSlope`,
  `HudMtrCommand::buildDefaultActionMap`, `Inspect::writeFieldTemplateBlock`) differ only past the
  first 24 bytes of a table and were not opened. Uninitialised statics (`_BSS`) have no content, so
  swapping two of them is still not seen; that needs data layout (open work 4). 117 of 626 file
  data segments are referenced at offsets that do not agree on one base, which is the size of that
  job.
- **Calls inside one file** (fixed). Such a call has no symbol; its target is a position in the
  file. One caller's word could outvote the place where the target function itself had matched, so
  `addCommand` swapped for `addVariable` in `CMDConsole`'s constructor stayed MATCH. Where a
  function's bytes matched is now where it is, unless a `//@` marker says otherwise. Four
  functions went to REF.
- **Uninitialised statics, within one function** (fixed). `scratchBuffer[0]` changed to
  `scratchBuffer[1]` in `c_dbecho` stayed MATCH: the offset sits in a relocated operand and `_BSS`
  has no content to compare. A file's data segment has one base, so all of a function's operands
  into it must imply the same one; 58 functions did not, and are REF. A function with a single
  operand into its `_BSS` still cannot be checked without the file's data layout.
- **Several functions at one address** (not fixed). 1,716 addresses carry more than one row of
  `state/functions.tsv`. Some are legitimate (one original body serving many template
  instantiations: 114 rows at 0x00402800). Others are duplicate bodies in two files of the rebuild
  (`teamMaskToColorIndex` and `ssTeamColourCodeFromMask` at 0x0041a740), and a linked image would
  hold two copies where the original has one. Each row is MATCH on its own terms. The tool does not
  say which copy is the original's.

## Not verified

- The 553 "none" rows above: not broken down. Some are library members the old link pulled in.

## Open work, in suggested order

1. **The LOST functions.** `Resolver._extras` marks a LOST function EXTRA on one of five kinds of
   evidence, each recorded with the row: matched neighbours back to back; a file edge occupied by
   matched code; a file with no match and none of its strings in the image; a class whose type
   information our build emits and the image lacks; a room in which every original function
   (`ghidra_functions.txt`) already has an address. Except for the first and the two whole-file
   and whole-class rules, nothing may refer to the function. All 297 found this way have been
   removed (above). `Resolver._lookalikes` and `Resolver._callers_say` give a LOST function an
   address instead, where the evidence is there.

   Two rules were tried and withdrawn because a check contradicted them: "another file's first or
   last function is adjacent" (wrong for `ssAiGetOwnerSpeedAndClosingRate`, 0x00427a9c: our files
   are not the original's files) and "the class is in the image, so the member is real" (the
   rebuild adds invented members to real classes).

   Located, now DIFF: 21 by resemblance to unmatched code (`_lookalikes`), 59 from a DIFF function
   that calls them (`_callers_say`: the caller's instructions are lined up with the original's, and
   where our call sits on an original call with two agreeing instructions on each side, the
   original's target is the address). The old table knows an address for 11 of the 59 and agrees
   on all 11; with a looser alignment it disagreed on 2 of 14, hence the context rule. Pointers in
   data tables that matched code refers to are followed too (`_table`); that located only 2.

   The 697 still LOST, by what is known (`ssm next` prints the groups and the current counts):
   63 are real (the original has unclaimed functions where they would sit; addresses listed), 78
   share a room with fewer unclaimed original functions than candidates, about 190 have no room
   but something still refers to them, 108 have neighbours that are not adjacent in file order,
   256 are in files with nothing matched, and about 20 are static initialisers or inline copies.
   Apart from the 63, no evidence the tool can read says whether they are real; they settle as
   their callers and files get written.
2. **Duplicate bodies**: say which of several functions at one address is the original's (link
   order, or the file whose neighbours are adjacent there) and mark the others.
3. **From the pilot's reports**:
   - A DIFF function can get worse with no verdict changing. Record each DIFF function's score
     (instructions reproduced) in `state/functions.tsv` and gate on it. Scoring all 975 takes about
     15 s of `objdump`; it should be cached per object.
   - `ssm diff` on a MATCH function prints hunks for operands into the file's own data (an address
     on one side, `<_DATA+0x..>` on the other). Print both sides the same way.
   - A REF on own data says "not ours" without showing either side or naming the static.
   - `ssHercNewWeaponArray` is REF at 0x005eb5c4, placed there by content; the original inlines it.
     Small helpers placed by content at an unrelated address should not be placed at all.
   - Functions that sit in the wrong file (`Vehicle::loadHudPrefs` in `ssWeaponArray.cpp`,
     `Vehicle::requestNavMarkerDrop` in `esNavMarker.cpp`) cannot reach MATCH where they are: their
     statics belong to another file's data. Moving them is file-boundary work (5).
   - Old-process comments (`ROUND 38`, `fixes/queue/...`, per-line addresses) go stale on every
     edit; decide whether to strip them.
   - The next pilot should run with Ghidra up, on files without a near-miss bias, and for longer,
     to measure the rate on functions that are not almost done.
4. **Data comparison**: each file's `_DATA`/`_BSS` against the image (string pool order, statics).
   The resolver already collects each module's data base address (`Resolver.segbase`); nothing
   checks content yet. Vtables and type descriptors are already compared as virtual segments.
5. **File boundaries and link order** from matched addresses, then the `ilink32` whole-file check.
   The old repository has a working `ilink32` recipe (`tools/link_ilink32.sh`).
6. **Source-form search**: port the old `tools/cgs_search.py` rewrite rules onto `ssm tu`.
7. **Original function ends**: for a DIFF function the original's extent is "up to the next address
   known to start something" (`Resolver.extent`). Ghidra's function list would make it exact
   (`<ghidra-project>/Starsiege.gpr`, live daemon; see the old `docs/agents/ghidra.md`).

## Things that will bite

- **Never compile in the shared `<wine-prefix>` prefix.** Other sessions use it, and bcc32 runs that
  share a prefix fail silently. `ssm` copies it into private RAM prefixes; keep it that way.
- **The gate is per address.** `state/functions.tsv` is keyed by original address, so renames and
  moves are invisible to it (checked: a function rename and a file rename give no regression, a
  one-character break gives one). Where two functions match at one address, breaking one of them
  is not a regression while the other still matches.
- **A template or inline function exists in many objects.** The tool reports the best copy; which
  copy the linker takes is a link-order question.
- **Calls between functions of one file carry no fixup.** `split_units` in `match.py` finds them by
  encoding and treats them as implicit relative fixups. If a file's verdicts look wrong after a
  neighbour changes size, look there first.
- **`UNIQUE_MIN` (12 bytes)**: a unit with fewer fixed bytes is never placed by a content hit alone;
  it needs a caller, a neighbour or a marker.
- **Markers outvote callers** (`MARK_WEIGHT` in `match.py`). A wrong `//@ 0xVA` shows up as REF on
  the callers that disagree.
- **The object cache is keyed by content** (source, the headers the last compile read, the recipe).
  A git worktree seeds its cache from the main checkout's on its first scan (`bcc.seed`).
- **`harness/` and `ssTest*` are excluded** in `ssm.json`: they are the old project's test code,
  not part of the original.
- **`.cpp` files that another file textually `#include`s** are compiled on their own as well.
  Harmless (their functions just appear twice), but it inflates counts slightly.

## How the matcher decides (short version)

1. `omf.py` reads an object into sections and fixups. `bcc.py` attaches exact function boundaries
   from the debug twin.
2. `match.split_units` cuts each code segment into functions; each virtual segment is one unit.
3. `match.search` finds where each unit's fixed bytes occur in the image, checking relocation
   sites.
4. `match.Resolver.run` places units: unique content hits first, then repeatedly whatever the
   already-placed units imply (their fixups name callees' addresses; a file's code is contiguous).
5. `Resolver._settle` settles one address per symbol (references outvote duplicate definitions; a
   file-local function is where its bytes matched),
   re-checks every fixup of every placed unit against it, and assigns MATCH / REF / DIFF / LOST.
6. On a whole scan, `_lookalikes` gives a LOST function an address where unmatched code resembles
   it, and `_extras` marks the LOST functions the original has no room for.
