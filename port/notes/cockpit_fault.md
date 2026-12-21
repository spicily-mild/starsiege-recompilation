# Clang client fault in Herc spawn: the cause and the fix

Addresses are those of the clang exe before the fix unless said otherwise.

## Cause (read from the code; not reproduced in a client)

`Vehicle::initializeCockpitNodes` (src/game/code/ssVehicleModule.cpp, 1.004 behaviour, retail 1.000 0x471520) edits two string
literals in place through a `char *`: `"cockpit_"` (byte 7 set to 0, '1', then ++) and `"head0"` (byte 4 set to '0', then ++),
and loops `while( shapeHandle->findNode( name ) != -1 )`. Borland keeps literals in writable data, so the name changes each pass
and the loop ends. Writing to a literal is undefined in C++; clang put both literals in `.rdata` (0x762fe8 "cockpit_",
0x762ff1 "head0"; `.rdata` flags 0x40000040, read-only) and **deleted every store to them**: the clang function
(0x6809e0..) has no store to either string; each loop pass pushes the same constant 0x762fe8 / 0x762ff1 to `TS::Shape::findNode`
(`objdump -d -M intel --start-address=0x6809e0 --stop-address=0x680d90`, e.g. 0x680ae3 and 0x680c96).

Effect on a client (a Herc has a render image, `Herc::onAdd`, ssHercInit.cpp:569, only when the manager is not the server):
`findNode("head0")` finds the same node every pass, so the loop never ends and
`clientRenderImage->additionalAnimationNodeIndicesByDetail.push_back` grows the Vector without bound (the realloc call at
0x680cf5, return 0x680cfa = the fault frame `+0x31a`). When `allocChunk`'s VirtualAlloc commit fails (MDFmem.cpp:192-199, 125-126: the request is too large, or the address space is used up; here the vector kept growing), `Memory::alloc` finds no bucket
(eax = 0x19 = BucketCount at the fault: the path 0x6a6ddb `mov eax,0x19`), reads `buckets[25]` (0) into edi and faults at
0x6a6dfd `mov ecx,[edi+10h]`. That is exactly the cdb record (eax=00000019, edi=0). MDFmem itself is not at fault; no
layout, packing, calling-convention or CRT mismatch is involved.

Retail 1.000 for comparison (disassembly at 0x471520): `mov esi,0x6c5fd9` then
`mov byte ptr [esi+7],0` / `mov byte ptr [esi+7],0x31` / `inc byte ptr [esi+7]`; `mov edi,0x6c5fe8`, `mov byte ptr [edi+4],0x30`,
`inc byte ptr [edi+4]`. The `"head0"` of the else branch is a separate literal there (0x6c5fe2), so the edited copy is not shared.

Also on the server (no render image, so no endless loop): clang searched `"cockpit_"` instead of `"cockpit"`, so `aimNodeIndex`
fell back to `findNode("head0")` for every vehicle: a silent behaviour difference from 1.004, removed by the fix.

## All sites of the same kind

A scan of src/ for a `char *x = "..."` later written through `x[...]` (and for a literal assigned later) found six game sites
(two netCSDelegate.cpp hits point to `new` buffers and are fine):
ssVehicleModule.cpp 998 `"Aux_**"` (buildDamageRegionNodeTables), 5180 `"cockpit_"`, 5211 `"head0"`;
ssTankPhysics.cpp 265 `"head "` (Tank::initializeCockpitNodes); ssShapeObject.cpp 590 `"hulk*"`, 1129 `"debris*"`.

## Fix

Under `#ifdef __clang__` each becomes `static char name[] = "...";` (writable, keeps its contents between calls as the Borland
literal did; every site sets the edited byte before its first use, so a local array would behave the same). The Borland
branch is unchanged and a `#line` after each `#endif` restores the line numbers. New clang code: stores to .data, e.g.
`mov BYTE PTR ds:0x78883e,0x0`, `inc BYTE PTR ds:0x788844`, `push 0x788840` (new exe, map `Vehicle::initializeCockpitNodes()`).

## Gate (`sh port/gate.sh`)

All steps rc 0: check, objs, link, linecheck, rsync, bc_scan, bc_link, bc_image, nine runtime tests, float_gate.
Borland proof: `file: identical (3615232 bytes, sha256 59f6d94e38d3e8a98598bea2714aec06127aa253635613d1001dcd18a69b2e37)`.

## Not tested

- The fix's proof is static: the disassembly of both builds and port/gate.sh (Borland proof identical).
- A headless dedicated server does reach Herc::onAdd -> initializeCockpitNodes for AI
  Hercs, but not the faulting head loop (it runs only with a render image), so no server run can show the old fault; none was run.
- Not checked: other undefined behaviour clang may exploit in the same way (writes through casts that drop const, etc.); the scan
  covered only the declaration and later-assignment forms of an edited literal.
