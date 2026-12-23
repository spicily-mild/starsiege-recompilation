# Starsiege byte-for-byte reimplementation: the process

Goal: C++ that a Dynamix programmer could have written, which Borland C++ 5.02 compiles to the
bytes in the shipped `Starsiege.exe`.

## The idea

A function is right when its bytes equal the original's. That can be decided from one object file,
without linking and without running the game:

1. compile the file with the original compiler (`bcc32`, the shipped flags);
2. find each compiled function in the original image;
3. compare every byte outside the relocated operands, and require the relocated operands to sit
   exactly where the original's `.reloc` table says they are;
4. read each relocated operand back out of the original and require that it points at the address
   the referenced symbol really has. Every matched function testifies where its callees and globals
   live, and a symbol has one address.

Step 4 is what a link and a call-graph comparison used to establish. Here it falls out of the
objects, so there is no pairing table, no rename bookkeeping and no candidate image.

A byte-identical function behaves identically, so matched code needs no behavioural test.

## The loop

| step | command | measured |
|---|---|---|
| edit one file, get a verdict per function | `ssm tu FILE.cpp` (`--watch` to rerun on save) | 0.8-1.0 s |
| see why a function differs | `ssm diff FILE.cpp NAME` | about 1 s |
| look at the original | `ssm target 0xVA` | instant |
| rebuild what changed, verify everything, update `state/` | `ssm scan` | 16 s (75 s from scratch, 666 files) |
| gate a merge | `ssm scan --check` | 16 s, exit 1 if any matched address stopped matching |
| pick work | `ssm next [--module M]` | instant |

Verdicts:

- `MATCH`: bytes, relocation sites and every referenced address agree.
- `REF`: bytes agree, but a call or data reference goes somewhere other than the original's, or a
  string or static of the file does not have the original's content. The reference is named.
- `DIFF`: the address is known and the code differs. `ssm diff` shows the instructions.
- `LOST`: no address known. Write `//@ 0xVA` in the comment above the definition.
- `EXTRA`: not in the original: the matched code around it leaves no room for it.

How a function's address is found, in order: a `//@ 0xVA` marker above it (legacy `//@WRITTEN 0xVA
name` markers work too), what its matched callers reference, a unique content hit in the image, its
matched neighbour in the same file. Whichever source proposes the address, the bytes decide.

## Rules of work

1. One unit of work is one function or one file. Done means `MATCH`.
2. Write the code the way the original was written. The compiler output is evidence of the source
   shape: an accessor call, a by-value temporary, a member function, a `for` loop each leave their
   own trace. When a natural form and a contorted form both match, keep the natural one. When only a
   contorted form matches, the understanding is incomplete: keep looking, or leave it `DIFF`.
3. No casts-for-bytes, offset arithmetic, `void *` receivers, unions or `asm` to force a match.
4. Names come from meaning. Renaming, moving and retyping are free: nothing is keyed by name.
5. Commit when `ssm scan` reports no regression. `state/functions.tsv` is committed and keyed by
   original address, so every commit's diff shows exactly which addresses it gained or lost, and a
   rename shows as one changed line, never as a regression.
6. A regression blocks a merge unless the commit says why and was recorded with `scan --accept`.

There are no rounds, pins, review rows, owner-proof packets, alias tables, hand-back files or
worktree preflights. The matcher recomputes the whole truth from source in under a minute, so
nothing has to be carried between images.

## Running many agents

Work is independent per file, and the verdict is objective, so agents need no coordination beyond
git:

- each agent takes one file (or one class) from `ssm next`, in its own clone or worktree;
- its loop is `ssm tu` / `ssm diff` / `ssm target`, plus the Ghidra decompile for understanding;
- it commits source only; the integrator merges and runs `ssm scan --check` (16 s);
- conflicts are ordinary source conflicts. There are no tables to re-key.

The agent brief is `AGENTS.md`, about 40 lines. Each agent's compile workers live in a private RAM
prefix, so agents do not contend for a link lock or a shared wine prefix.

## What "human-like" rests on

The old loop reached matches by searching rewrites and then policed the result with lints. Here the
order is reversed: the fast verdict makes it cheap to try the *natural* form first and see how far
it gets. Example from this tree, `SSTimerSet::addObject` (0x00462e70):

    before  SimSet *sub = ssEnsureSubSet( (UInt32) object->type );     5 of 24 instructions
            return sub->addObject( object );
    after   return ssEnsureSubSet( object->getType() )->addObject( object );     24 of 24, MATCH

The original copies the mask to a stack temporary before the call. That is what the engine's own
by-value accessor produces, and a cast on the member cannot. Two edits, one second each.

Refactoring is safe for the same reason: rename, extract a member, replace a view struct with the
real class, and the next `ssm tu` says whether a single byte moved.

## From matched functions to the identical executable

Function matching is most of the work but not all of it. In order:

1. **Code** (this tool, today): every function `MATCH`, the uncovered ranges in `state/gaps.tsv`
   written.
2. **Data**: the same comparison for each file's `_DATA`/`_BSS` (string pool order, statics,
   initialiser tables). Vtables and type descriptors are already compared, as virtual segments.
3. **File boundaries and order**: a file's functions are contiguous in the image in source order, so
   matched addresses give the original file boundaries and link order directly.
4. **Link**: `ilink32` over the objects in that order; compare the whole file. With 1-3 done this is
   a layout check, not a debugging session.

Steps 2-4 are not built yet. They do not slow step 1 down, which is the point of separating them.

## Known limits of the tool today

- Function boundaries are the compiler's own. Each file is compiled twice: the plain compile is
  judged, and a debug twin (`-v -vi`) supplies every function's start and name, statics included.
  The twin is trusted only when its code is byte-identical to the plain compile. On three files
  (`PlayerManager`, `simVolumetric`, `toolPlugin`) debug flags change the code, so their boundaries
  are inferred from symbols, calls and data references instead; `ssm` says so when it happens. The
  prebuilt libraries have no debug records and are inferred the same way.
- A template or inline function exists in many objects; the tool reports the best copy. Which copy
  the linker takes is a link-order question (step 3).
- `main.cpp` is the one file whose object differs from the old production compile; cause not yet
  investigated.
- The search for a matching source form is still manual. The old tree's `cgs_search` rewrite rules
  are the natural thing to port on top of `ssm tu`.
