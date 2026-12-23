# Task note for a worker: the common part

The coordinator sends this with one of `rounds/diff.md`, `rounds/write.md`, `rounds/ref.md`,
`rounds/structure.md` (the kind of job) and a list. `AGENTS.md` is the brief; these are the
assignment.

You are a worker on a decompilation project: a byte-for-byte reimplementation of Starsiege.exe
compiled with Borland C++ 5.02. You are in your own git worktree of the repository.

**Start.** Run `pwd`, `git rev-parse --show-toplevel` (both must be your own worktree; every
command stays in it) and `date`. Read `AGENTS.md` and `PROCESS.md`, run `bin/ssm lesson`, then
`bin/ssm scan --check` (about 30 s). Do not read `HANDOFF.md`.

**Budget.** About 200 tool calls. A worker ends when its context is full, not when a clock runs
out, so do not spread thin: finish what you start, in the order given, and say what you did not
reach. Stopping with an untested idea is fine if you write the idea down.

**Rules that are easy to break** (all in `AGENTS.md`, "Limits"):
- One plain command per call, from your checkout's root: no `cd <anything>;` prefix, no `git`
  inside a compound command, no `git stash`.
- Scratch files go in `<the scratch directory your session gives you>/<the name of your worktree
  directory>` (`basename "$(pwd)"`: it is unique to you; other workers share the parent). Write
  them with the Write tool, not a heredoc.
- A command that will take more than ten minutes: run it in the background and wait for the
  notification. Never a `sleep` or `pgrep` loop.
- Commit `src/` only, never `state/`; plain `bin/ssm scan` writes `state/` and is refused: use
  `bin/ssm scan --check` (add `--out DIR` for a fresh function table in your scratch directory).
- Commit messages: one succinct sentence, about 72 characters, no Co-Authored-By line.
- The old test and harness files (`ssTest_*.cpp`, `src/harness/`) were deleted on 2026-11-25: a
  helper that only they called is not the original's. Do not recreate them.
- Other workers are editing other files now: keep to the files your job names, and keep header
  changes to what the job needs.

**Finish.** Commit, then run `bin/ssm scan --check --base <your starting commit>` (after the last
commit, not before), `bin/ssm stop`, and `date`.

**Report**, in this order. The first block is pasted output, not your words:

    start commit, branch name
    the last line of the final `scan --check` ("since ...: +N addresses matched, -M regressed")
    `git log --oneline <start>..HEAD | wc -l`  and  `git status --short | wc -l`
    `date` at start and at end

Then a table: every function or unit you were given, verdict and scores before and after, one
line each. Then these headings, each with content or "none":
- **Causes found** (one line per function that matched or improved).
- **Still open** (what differs, what you ran: the same text as the `// OPEN:` line you left).
- **Forms I am unsure of** (a new inline, a named local kept for a register, anything a reviewer
  should rule on).
- **Files touched outside the assignment**, and **test files I broke or changed**.
- **What I did not try or did not reach.**
- **Lessons**: lines added with `bin/ssm lesson`; a rewrite mechanical enough for `lessons/rules.tsv`.
- **Candidate shapes**: each cause above that is a rewrite of one form into an equivalent one (the
  same meaning, other code), written as `before -> after` with the function it matched, so that it
  can be added to `ssm try --shapes` (`ssm/shapes.py`, `KINDS`) and tried on every open function
  by machine. Say when the kind is already there and did not generate this site.
