# Measuring the linked image past the open functions

**2026-12-09: nothing is open any more** (16525 MATCH, `file: identical`); the five forms this file calls stand-ins
or measuring forms are in `src/` by the maintainer's ruling, and `measure-standins.patch` is gone. What follows is the
record of how the image was measured while functions were open.

While a module's size differs from the original's, every module after it sits off and `ssm image` can
only compare the modules before it.  To see what ELSE differs, the open functions were given their
original size with stand-ins, for the measurement only:

    git apply reference/image/measure-standins.patch
    bin/ssm link && bin/ssm image
    python3 scripts/image_ranges.py /dev/shm/ssm-$(id -u)/*/link/xrBStarsiege.exe .text 64
    git apply -R reference/image/measure-standins.patch

The patch holds the five open functions' matching diagnostic forms from their OPEN lines (2026-12-09: `&newGui;`,
`&newContent;`, the projectile's pointer parameter with `&point;`, two unused locals in
SPMainDelegate::onNewContentControl, a bare `manager;` in registerOrReplaceEntry).  With it the scan reads 16525
MATCH, 0 open, and the linked file equals the original in every byte except 903 of `.reloc` (20 of 796 blocks hold
the same entries in another order: "The relocation table's order" below).  It stops applying when one of those
functions changes: remake it then from the OPEN lines.  `scripts/image_ranges.py EXE [SECTION [GAP]]` lists
the differing bytes of a section in bins of 64 KB and its largest differing ranges.

2026-12-09, at db8e9dbe: 726 of 726 modules at the original's address, `.text` 168875 bytes differ,
`.data` 7481, `.reloc` 114702, headers 1 (the relocation directory's size, from the stand-in's extra
relocation).  The largest `.text` ranges are whole files whose functions are not in address order
in our source (`ssm outline FILE` marks them: 93 functions in 33 files): the scan is keyed by
content and does not see the order, the link does.

2026-12-09, after the ordering round (32 of the 33 files sorted with `bin/ssm move`): `.text` 47848
bytes differ, `.data` 6741, `.reloc` 103416.  What is left is in modules whose functions ARE in
address order in the source: a function defined in a header here and in the `.cpp` in the original
(`SimGui::GuiTabCtrl::onMessage`, 0x004f5420), and the place of template instances and generated
destructors inside a module (PlayerManager, ssVehicleModule, esNavMarker, ssChatEvent, ..):
"Functions inside their modules" below.

## Functions inside their modules (2026-12-09, at 9c8f8d86)

The rule is in reference/LINK.md, "Inside a module". `ssm image` now measures what the
stand-ins measured, with no stand-in. Every module is compared at its original address, and the
operands are taken back by their target's distance (`ssm/place.py`, `account`). `bin/ssm image
--functions --out FILE` writes the table for a tree: module, symbol, original address, our offset, the
original's offset, size, cause, fix.

How the rule was checked:

- **Our side.** For each module: the object's `_TEXT`, then the virtual CODE segments it owns, in object
  order, each at a multiple of 4. A segment is owned by the first module in link order that defines it and
  is reached. This reproduces the map's module extents. The map's own length field is not the extent;
  the next module's start is.
- **The order of instances** (scratch compiles, `bcc.compile_one`, prefix 40):
  - A class template's instances come out as one block per class, in the order of the class's first
    instantiation in the unit: a class member, a global's definition, a member access in a function.
  - Instances only `_STCON0_`/`_STDES0_` need (a global's constructor) come after those the functions
    need.
  - A class whose constructor or destructor the unit never needs has no instances at all: its members
    are left external. For example, `Vector<B>::reserve` was external when only a pointer was used.
  - main.cpp: our object's order is the order in which each `Vector<X>` is first mentioned in cpp32's
    output. In the original's order, GFXPalette, Box2F, SimCanvas* and DataBlockBase* come before
    MovementState and DebrisSLE. That is an include order with simworld.h, SimTerrain and simCanvas
    ahead of SimMovement.h and simdebris.h.
- **The two mechanical fixes, compiled from scratch copies** (src/ untouched):
  - `GuiTabCtrl::onMessage` taken out of the class body in guiTabCtrl.h and defined in ssGuiTabCtrl.cpp
    between setPanelDisplayMode and onPreRender. Before: 1 item (`inline`). After: every item at its place.
  - `PlayerManager::processQuery` defined in the class body of PlayerManager.h and taken out of the .cpp.
    Before: 3 `outline` items. After: 2 (the two event destructors, by the same fix).
- **Against the stand-ins** (`measure-standins.patch` applied, linked, then reversed).
  - Measured raw at the same offsets: 47848 bytes.
  - The account at the original addresses gave 47940 bytes with the stand-ins, and 48432 with the open
    functions given their room and no stand-in.
  - Every module agrees except ts_partInstance and ts_shapeInst, whose extents differ:
    `Vector<TS::Face>::resize`, which ours lays out in ts_template.cpp.

### The numbers (no stand-in)

There are 69 items out of their place, in 35 of the 521 modules with source:

| cause | items | bytes | modules |
|---|---|---|---|
| order | 8 | 48 | 7 |
| inline | 9 | 88 | 6 |
| outline | 24 | 453 | 18 |
| vorder | 22 | 1610 | 4 |
| elsewhere | 1 | 26 | 1 |
| missing | 1 | 156 | 1 |
| size (the 4 open functions) | 4 | 1731 | 4 |

Detail of the causes:

- **order:** `getClass` of ssCameraOrbit, ssShippedProjectile, ssDamageState, ssAreaDetach, esNavMarker (2),
  esPalette and ssShellScreens.
- **outline:** PlayerManager (two event destructors, processQuery), ssDatPlugin startFrame/endFrame,
  FearPlayerPSC's destructor, ssShapeObject, ssActionCoordinator, ssSplineUpdateEvent, ssDamageCtor,
  ssVehicleModule, ssBeam, esNavMarker, ssCameraPath, ssWeaponArray, GuiTextFormat, fearGuiShapeView
  (`becomeFirstResponder`, the one past `_STCON0_`), GuiFancyList, HudMtrCtrl, HudMtrAimReticle,
  HudMtrChatRecieve.
- **inline:** InputConfig::Plugin startFrame/endFrame, Vehicle recordDemoState/readDemoState,
  SimCameraPathRep inspectRead/inspectWrite, HudMtrIntDamage::Slot::Slot, GuiTabCtrl::onMessage and
  ChatScheduler's destructor.
- **vorder:** main.cpp (the include order), ssCpuPreferences (type descriptors), ssMissionBriefState and
  simInteriorShape.
  - In ssMissionBriefState, `Vector<CampaignDefinitionCount>` comes first in the original. This is not
    explained: ssMissionStatistics.h is already before the globals.

`.text` bytes that differ at the modules' original addresses:

| by cause | as linked | open functions at their room |
|---|---|---|
| total | 121059 | 48432 |
| size | 67067 | 609 |
| outline | 20224 | 19877 |
| inline | 14675 | 14685 |
| order | 15138 | 9504 |
| vorder | 2124 | 2124 |
| pointers into moved code | 1590 | 1392 |
| elsewhere | 147 | 147 |
| content | 94 | 94 |

`.data` (open functions at their room): 6751 bytes differ.

- 6212 bytes no OMF record writes: 4623 in p_scane.asm, 1578 in p_rastdc.asm, 11 in g_timer.asm.
  ilink32 leaves its buffer there, and the original holds that buffer's contents: a candidate for the stamp.
- 519 bytes of pointers into code that sits off: vtables and tables of functions out of their place.
- 14 bytes in the vtables of GuiChatController (0x006ed8a0), HudMapView (0x006f206c) and PlayDelegate
  (0x006f95b0). Their slots for onMessage and onKeyDown, on the Responder side, point at each other's
  function in the original. Not explained.
- 6 bytes of pad after the `_INIT_`/`_EXIT_` records at 0x006c779e. They hold buffer contents, two bytes
  off.

The 56374 `_DATA` bytes "in modules with no original address" are the asm libraries' data (rn_persp,
p_scane, p_txrc, p_rastdc, ..), cw32mt's members, and modules whose only data is their vtables, where no
code operand gives a base. Placed by inference from the module before them, they compare equal except
for the bytes above.

## The unwritten bytes (2026-12-09)

6212 bytes of `.data` in p_scane.asm (4623), p_rastdc.asm (1578) and g_timer.asm (11) are bytes no OMF
record writes (`dd ?`, `db N dup(?)`).  Ours holds zeros there; the original holds:

- p_scane +0x414 and p_rastdc +0x414 (0x0071c474 and 0x0072565c): the same 1908 bytes (1905 equal), which
  are another library member's `_DATA` as its object gives it, BEFORE relocation: `DDRAW.DLL`,
  `DirectDrawCreate`, a table of offsets (`c8 0d 00 00`, `58 0e 00 00`, .., where the linked copy at
  0x0071bff8 has relocated pointers), then the OpenGL entry names `glAccum glAlphaFunc ..` (linked at
  0x0071a719).  The offset into each module equals the offset into the member it was copied from.
- g_timer: `Noise` (linked at 0x00725e5a, 0x00725e6c) and six bytes `L.U..`.

These are ilink32's record buffer holding another object's raw data, repeated in two modules: case (ii),
not data our `.asm` sources lack (each module's code, at the original's address, refers to its `_DATA` at
the same base: 134, 453 and 6 relocated operands, all agreeing).  `ssm/stamp.py` (`buffer_pairs`) now
sets these runs to the original's after the link, under the stamp's rules; `scripts/test_link.py` checks
that each run is a byte no record of ours writes and that the three modules are paired.

The 6 bytes after the `_INIT_`/`_EXIT_` records (0x006c779e) are ilink32's buffer too: ours `83 b0 02 00
00 d9`, the original `02 00 00 d9 5c 24`, both a window onto `SimMovingInterior::updatePosition`'s code
(0x006a93b2 in the original), ours two bytes earlier.  With the open functions at their size
(`measure-standins.patch` applied, linked) they are the original's bytes: they follow the `.text` layout
and need no stamp.

## What is left (2026-12-09, end of the image-rest round)

Before the round, with the open functions at their size: `.text` 1635 bytes, `.data` 6238 bytes.

**Now, with no stand-in** (`ssm image`, with the open functions at their size): `.text` 906 bytes and
`.data` 6 bytes. As linked: `.text` 82628 bytes and `.data` 116 bytes.

| cause | `.text` bytes | what it is |
|---|---|---|
| size | 601 | the four open DIFF functions with a size difference, and what follows them in their modules |
| vorder | 238 | simInteriorShape: `Vector<ITRInstance::LightThread*>` (dtor, ctor, resize; 223 bytes) |
| pointer:vorder | 47 | pointers to code that the vorder above moves |
| content | 20 | the two open DIFF functions with no size difference: HudMtrRadar's constructor (2), MapViewDelegate::onNewContentControl (18) |

- **simInteriorShape:** the original makes `Vector<ITRInstance::LightThread*>` after
  `SimInteriorShapeDatabasePVS::scope`, before `Vector<ITRRender::PointM>`. Ours made it later.
  Solved 2026-12-09 (`probes/README.md`): Starsiege's tVector.h has the `#else` branch of VectorPtr's
  `begin`/`end` (`Vector<T>::iterator VectorPtr<T>::begin()`), so itrinstance.h's `LightThreadList :
  VectorPtr<LightThread*>` makes the class's record (and completes it) before itrrender.h; with it the
  link has no `vorder` item left: `.text` 510 bytes and `.data` 3 differ with the open functions at their
  size (from 744 and 6).
- **`.data` 6 bytes:** the pad after `_INIT_`/`_EXIT_`, a window on `.text`, which follows the layout
  (above).
- **Not counted here:** `missing 1` and `unknown 1` in ssSoundTrigger. They are the rename of
  `SimSoundTrigger` to `SimSoundCockpit`; state/ still has the old name, and the merge scan clears them.

**With the stand-ins** (`measure-standins.patch` applied, linked, reversed):
- The file differs in 2177 bytes: `.text` 465, `.reloc` 1712. The headers, `.data`, `.rdata`, `.idata`,
  `.edata` and `.rsrc` are equal.
- All 726 placed modules are at the original's address, and `.data` is equal byte for byte.
- `.text` 465 bytes:
  - vorder 238;
  - pointer:vorder 47;
  - content 180: the stand-ins' bodies, and the 20 bytes above.
- `.reloc` differs by one entry, which belongs to a stand-in.

**The first byte of the file that differs for a reason other than the open functions** is at file offset
0x58db0, VA 0x004597b0:
- It sits in a type descriptor in staticInterior's code segment: `Vector<SimInteriorShape::LightAnimParam>`.
- Its destructor pointer reads 0x006907e0 in ours and 0x006908c4 in the original, 0xe4 = 228 bytes apart.
- That is simInteriorShape's vorder: the 223 bytes of `Vector<ITRInstance::LightThread*>`, aligned. Every
  other difference outside the open functions is the same cause: the vorder runs and the pointers into them.

## The relocation table's order (2026-12-09)

With the stand-ins applied the file differed only in `.reloc`, 1703 bytes: all 796 blocks held the
original's entries, 28 in another order.  `ssm image` compared the blocks as sets; it now compares them as
sequences (`relocation order:`; `N relocation blocks in another order` in the `image:` line; `ssm image
--relocs [MODULE]`, `ssm/relocs.py`).

What is known of ilink32's order (measured on our own link, every entry placed from the objects' fixups
and the map: 74337 of 76194 entries, the rest `_INIT_`/`_EXIT_` and the runtime's):
- a block's entries are grouped by fixup target as the OBJECT names it: an external (EXTDEF or virtual
  segment) or one of the unit's own segments; a group per (contributing segment, target); a group's
  entries in record order.  Groups of different modules of one page interleave.
- NOT known: what orders the groups.  Ruled out by fitting our own table: the object's external index, the
  order of first appearance in link order (2435 of 4679 section runs), the target's address and its residue
  mod N (N < 600 and some primes and powers of two: at most 1251 of 3465 runs), the target's address
  descending.  It is consistent across modules for most externals (53 contradicting pairs of 9252), as a
  hash table iterated in bucket order with collisions in insertion order would be.  Nor the head rotation:
  a block often starts with its last two entries, a group sometimes with its last one.  So the rule does not
  predict our table; the tool reads the GROUPING, which it does predict.
- bcc32 refers to every variable its own unit defines through its own segment, declared `extern` first or
  not, before the definition as after it, a class with a constructor, a struct, a pointer, a static, a
  function-local static alike (`probes/reloc1.cpp`, `python3 reference/image/probes/fixups.py
  reference/image/probes/reloc1.cpp`).  So the place of a definition inside a unit does not show in the
  order; the unit does.

The readings (`ssm image --relocs`): sites of ours that the original's order interleaves with the unit's own
`_DATA` group are the unit's own variables there; two of our targets interleaved in one run of the
original's are one target there; one group of ours the original writes in two places is two targets there.

| step | `.reloc` bytes | blocks in another order |
|---|---|---|
| before (8b54022d, stand-ins applied) | 1703 | 28 |
| ssConnectAdmission.cpp's 18 settings defined at PlayerManager.cpp's head, the file and its link.order line removed | 987 | 21 |
| dxguid.cpp's 60 GUIDs (`#define INITGUID` and the four headers) at ssServerCommands.cpp's head, the file removed | 903 | 20 |

Every other byte stayed equal (the `_DATA` extents, `ssm data` of both files, every verdict).

Left (20 blocks), by kind:
- **The settings are ONE object in the original.**  ssShippedCSDelegate, ssServerInfo, ssWaitRoomDelegate,
  ssPlayerInfoController and ssMapViewSave refer to `g_ssServerName` .. `g_ssWorldBoundsY` (ds:0x006cac84 ..
  0x006cacf8, seventeen definitions) as one target: every site of every member stands in ONE run in site order
  (ssShippedCSDelegate's block 0x45e000, entries 43-81: the name, the limits, the caps, the five team bytes and
  both bounds, of two functions; ssServerInfo's 0x4fc000; ssMapViewSave's bounds with `teamsEnabled`).
  **Merged 2026-12-09**: `struct ServerSettings` / `gServerSettings` (src/game/inc/ssServerSettings.h, defined at
  PlayerManager.cpp's head, every use in 37 files).  `bin/ssm image --relocs --one` with the seventeen names
  predicted it before the merge: 0 blocks differing with them joined, 3 to 8 again with any one kept apart.
  One function stood in the way for three rounds, `ESCSDelegate::onConnectionAccepted` (0x0045e9cc): the object
  is one allocator entry above the cut (17.01 uses, priority 5.51) where seventeen globals each sat below it,
  one entry too many.  The answer was not the object, a temporary or a global: the function's two loop counters
  (`int k` for two of the fill loops, `Int32 i` for the rest, both EBX) are ONE variable in the original;
  `for( i = 0; ..)` six times gives 689 of 689 (reference/BCC32-ALLOCATOR.md, "Every site that counts a global").
- **Own data the original refers to through another target** (a split group): memplugin's `MemPlugin::Calloc`,
  `Realloc`, `dllInstance`, `skipPlugin`, `_Malloc` (_BSS); ssShippedCSDelegate's `ssGameTag`, `ssGameVersion`,
  `g_ssClientVehicleBlacklist`, its count, `_$XB`; ssVehCustController's `g_ssDepotAvailabilityRecord`;
  ssMapViewSave's `sMapRingBuilt`; ssWaitRoomDelegate's two function-local `controlTags`; ssMissionBriefState's
  `gSsCurrentMissionBrief` and the three Vectors at the head of its `_BSS`.  With the probe above, a variable
  the unit defines cannot be such a target: these are another unit's in the original or the reading is wrong
  (the head rotation can split a group: the tool takes a lower stretch right after a higher one of the same
  group as one, nothing else).  ssMissionBriefState's Vectors are constructed by its own `_STCON0_`, which
  matches: that one is more likely a misreading.  Not resolved.
- **Virtual tables in `.data`** (0x6ea000 .. 0x6f3000: ssGuiScrollCtrl, ssGuiListLabel, ssHudPalModCtrl,
  ssHudMeterCheckBox, ssHudCloseBox, ssHudBaseCtrl, ssGuiTitleWin, ..): the original's vtable entries stand
  closer to slot order, own functions and other units' interleaved.  Not explained.
- **The same groups in another order** (FearPlayerPSC-like neighbours on those pages): nothing found; the
  group order's rule is the open question (answered below: "The relocation order read out of ilink32").

## The relocation order read out of ilink32 (2026-12-09, later)

The rule is in reference/LINK.md, "The relocation table's order", with the addresses in `ilink32.exe` (read from its
disassembly: `objdump -d -M intel` of the Borland tree's `BIN/ilink32.exe`; no debugger was needed).  In short:
a segment's entries are its targets' groups in the order of each group's LAST fixup, each group in record order
(0x0040de0c chains a target's fixups through the symbol's +0x18; 0x0040de88 writes a group at each chain's
last; 0x00402c54 applies it); segments in address order; per page, chunks of 64 written newest chunk first
(0x00401fbc/0x00401ffc, 0x00403550).  It depends on nothing but the objects' fixup records and the layout:
no symbol name, hash or heap address.  So what the previous round called "ruled out" was right, and the "head
rotation" is the chunk list: a page of 64k + r entries starts with its last r.

Verified by running: `relocs.predict` on our own link gives all 796 blocks entry for entry (the test in
`scripts/test_link.py`), including the runtime library's members, the `_INIT_`/`_EXIT_` records, the import
thunks and the TLS directory.  Inferred from the bytes only: that the original was linked by the same rule
(every reading below reproduces the original's order exactly when applied, and every source change made
from one lowered the count).

| step (stand-ins applied) | `.reloc` bytes | blocks in another order |
|---|---|---|
| start (fe56a179) | 903 | 20 |
| GuiListLabel's `wantsTabListMembership`, `becomeFirstResponder` in the class body | 881 | 19 |
| the same for GuiComboBox::load, GuiScrollCtrl::onWake, HudCloseBox/HudMeterCheckBox/HudPalModCtrl's `becomeFirstResponder` and `setPositionFraction`, HudMtrSelectPopUp's `setInteractive`/`showHud`, HudMtrIntDamage::findHitControl | 776 | 17 |
| HudSimpleText::getMouseCursorTag in the class body (HudCloseBox lays it out) | 759 | 16 |
| ssMissionBriefState.cpp merged into ssMissionVolumes.cpp (grdFile.h and ssMissionStatistics.h first) | 564 | 15 |

Every other byte stayed equal; every function still matches (`scan --quick` with the stand-ins: 16525).

Then, the same day:

| step | .reloc bytes | blocks |
|---|---|---|
| memplugin.cpp merged into memory.cpp | 556 | 14 |
| ssControlAxis.cpp merged into ssOnAddInit.cpp | 542 | 13 |
| HudMtrIntDamage::Slot's constructor generated, not written (`push offset Slot::Slot` is its own target) | 533 | 12 |
| the seventeen server settings as one object, `gServerSettings` | 0 | 0 |

**Nothing is left.**  With the five forms in `src/` (the maintainer's ruling, 2026-12-09), `ssm link` and `ssm image`
end `relocation order: 796 blocks equal as sequences` and `file: identical (3545600 bytes, sha256 7dde1c9c...)`.
