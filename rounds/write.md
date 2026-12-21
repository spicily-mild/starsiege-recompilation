# Task note: code with no source yet

The ranges the coordinator lists are original code that no function of ours covers. For each:
1. Find the functions in it: `grep -n` the range's addresses in `ghidra_functions.txt`; `bin/ssm
   map LO HI` shows what of ours already sits there; `python3
   <starsiege-rebuild>/tools/ghidra_live.py function-at 0xVA` / `decompile 0xVA` / `xrefs-to
   0xVA`. A start referred to from a vtable is a virtual member: the vtable's other entries
   (`state/symbols.tsv`, `state/functions.tsv`) give the class and the slot, and the base class
   gives the name. A start called from matched code is named by its callers.
2. Classify it before writing anything: a header-static series (about ten small functions at a
   unit's start: the fix is the unit's includes, `lessons/structure.md`); compiler-generated
   (template instances, `_STCON0_`/`_STDES0_`, thunks: note it and move on); a function of ours
   that is LOST and belongs here (put `//@ 0xVA` above it); or missing.
3. A missing function goes in the unit it sits in (the matched functions just below and above
   name it), at its place in address order, with `//@ 0xVA` above it, declared in its class.
   Write it as the studio would have: real classes, fields by name, the engine's inlines, a member
   rather than a free function over a `void *`; Tribes' counterpart first.
4. `bin/ssm tu FILE` and `bin/ssm diff FILE NAME` until it matches or you are out of ideas; leave
   an `// OPEN:` line on one that stays DIFF. After adding functions: `bin/ssm data FILE` (a new
   literal moves the pool) and check that what matched before still does.

A function you cannot make sense of in about fifteen calls: skip it and list it with its address,
size and what you learned.
