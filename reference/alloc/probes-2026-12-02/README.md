Probes of reference/BCC32-ALLOCATOR.md's "Phantom entries", "The order of a call's register arguments" and "Scope labels"
(2026-12-02).  Run from the checkout: `python3 reference/alloc/probes-2026-12-02/probe.py reference/alloc/probes-2026-12-02/phantom1.cpp [FUNC] [--asm] [--uses]`
(each function's table counted/sorted/coloured, who made each entry, the `-S` body), `argkey.py FILE.cpp [FUNC] [--sub OLD NEW]`
(every register argument's insertion at 0x41c3b4: key, register, node opcode, free set; and the emission order; FILE may be a
tree file), `warn.py OUT.tsv [PATH-FILTER]` (every source module compiled with `-waus -wuse`: dead stores and unused locals).
`dead-stores.tsv`: warn.py's "is assigned a value that is never used" rows over the tree at 2026-12-02 (file, line, message): each is a definition counted and then dropped (the warning comes only inside the cut, 0x410fe4): a phantom entry when it is the record's only definition, weight without code otherwise.
`fstore.py FILE.cpp [FUNC] [--noasm]`: every scratch request (who asked, allowed, free, round, the register) and every entry to the
floating store 0x41ba78 (its type, the right side's opcode and constant flag), then the code; `fstore1.cpp` (30 spellings of
"float field = constant": every one asks, or loads), `fstore2.cpp` (stores that might be dropped, copies of a stored constant),
`fstore3.cpp` (a held register: the picks move without code).  `live1.cpp`..`live3.cpp` (run with `probe.py FILE --asm`):
Reactor::capacity's shape, what keeps `this` live through its return expression (R32 in `live3.cpp`: the member read again,
a common subexpression of the test's load, is the original).
`jump1.cpp`..`jump6.cpp` (2026-12-03; jump5/jump6: nested folds and the order of fold and threading; run with `probe.py FILE --uses`: each counted use and its block weight): what is halved
after `if( c ) continue;` / `break;` / `return;`, in for, while and do bodies, with if/else, switch and loops after the test,
and plain ifs and if/else arms holding an if/else: reference/BCC32-ALLOCATOR.md "Which ifs are halved: the fold" (0x407854).
`scripts/test_live.py` `test_fold` holds the measured weights against `ssm live`'s model.
`lsr.py FILE.cpp [FUNC|0xVA] [--text ALT.cpp] [--force N [--show]]` (2026-12-08): the loop strength reduction's induction
temporaries (0x40d574 / 0x40d478 / the recycler 0x40d424): every loop pushed and ended, every request with its base,
displacement and the table's entry count, whether a record was made or an earlier loop's taken; with a tree file and a
function, that function only (`--text`: a whole alternative text compiled in the file's place); `--force N` opens the
recycling gate for the function's requests made at N entries or more (a locator) and scores the object.  `lsr1.cpp`:
`few` (no recycling), `many` (26 locals first: the second loop takes the first loop's records, newest first, the third
the second's), `bound` (a file-scope `static const int` bound leaves no entry): reference/BCC32-ALLOCATOR.md, "Recycling".
`demand1.cpp` (2026-12-08): the link loop of Vehicle::buildDamageRegionNodeTables in two forms (in the function; the inner
part an inline member, which bcc32 calls out of line because it loops): each statement's demand word (0x40f2dc) as the
liveness walk ORs it into the entries (`ssm alloc --ranges` on a tree file; on a probe, alloc._RANGES_GDB per allocator
run): `id = ( *ids )[ i ];` and `node = si->getNode( id );` are 0xc0, a call with three register arguments 0x1c0.
`fstore4.cpp` (2026-12-08, run with `fstore.py`): a float zero after five float constant stores bound early in every way
the radar constructor's could be (an inline's by-value parameter, through a reference, a chained float store, a chained
integer zero, a float local, an aggregate copy): each zero is requested at its own store or loaded; none moves the round.
`loadVehicleDefWithInventory.variants.txt` (MATCH) and `buildDamageRegionNodeTables.variants.txt` (356 -> 372/407): the
source forms the 2026-12-08 research gives for those two open functions, for `ssm try FILE 0xVA --variants F` (not applied:
src/ is the workers'; the first needs the bare `oldPlanet;` mention, the maintainer's ruling).
