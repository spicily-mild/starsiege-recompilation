# Differences a compile does not show

Four kinds were checked: the old `for` scope, bitfield layout, uninitialised locals read on some path, and the order in
which arguments are evaluated. [M] measured, [I] inferred.

How: the tree was run through `build.py check --warn` over all 537 modules (537 pass) with
`CCC_OVERRIDE_OPTIONS="+-Wshadow-all +-Wunsequenced +-Wconditional-uninitialized +-Wsometimes-uninitialized
+-Wuninitialized"`: 222 unique `-Wshadow` lines, 84 `-Wconditional-uninitialized`, the `-Wuninitialized`/
`-Wsometimes-uninitialized` lines, and 11 lines with two stream or random reads in one call (found by hand).
The probes are tests: `compat/tests/run_forscope_test.sh` and `run_bitfield_test.sh`.

No site needed an edit. Counts: for scope 222 lines, all same; bitfields 3 structs, all same; conditional uninitialised 84
lines: 73 same, 11 differ (recorded below, not edited); evaluation order: 0 `-Wunsequenced`, 11 hand-found
lines, all same.

## 1. The old `for` scope: same [M]

Borland 5.02 with the game's flags (`-5 -O2 -a4 -ff -k- -x- -pr -Jg -V -P`) uses the ISO scope, as clang does.
`run_forscope_test.sh`: after a loop the name means the outer local (j=1), the global (i=100) and the member (k=42) under
both compilers, and a read of the loop variable after its loop fails under Borland with "Undefined symbol 'q'" [M: AS
EXPECTED]. So none of the 222 `-Wshadow` lines (99 local, 71 field, 44 static member, 8 global)
resolves differently. A suspected for-scope case in `FearDynamicDataPlugin.cpp` was the type name `Field`.

## 2. Bitfield layout: same [M]

Ten bitfield members in three structs: `ITRGeometry::Surface` (itrgeometry.h:72-76, five `UInt8`), `BSPLeafEmpty`
(itrgeometry.h:104-105, two `UInt16`) and `span_t` (p_edge.h:46-48, three `unsigned int` in a union with `DWORD`).
`run_bitfield_test.sh` (bcc32 with the game flags against clang `-fpack-struct=4`, MinGW's MS bitfield layout): sizes 20,
44, 4, every offset and the byte image of each field at its maximum are IDENTICAL [M].

## 3. Locals read uninitialised on some path (`-Wconditional-uninitialized`, 84 lines)

The clang build reads 0 there (`-ftrivial-auto-var-init=zero`); 1.004 reads a stack slot or a register.

**Same, 71 lines [I unless marked]:** the read sits under the condition that sets the variable, behind `&&`, after a switch
that covers every value, or after a loop that always runs. VCProtocol (3), netGhostManager, flyerMotion, ts_camera (14),
grdcollision (7), projectile (4; `targetNotifyRegistered` = 1 only with a target, projectile.cpp:567-571),
ssVehicleModule (2), ssVehicleRenderImage (2), ssShapeObject, ssMapViewSave (`haveTarget` set with `lineColor`),
simInputDevice (`old` read only in buildEvent's POV branch, line 558), LS_Fltr (2; needs `delta < 0` after the sign fold,
which only a NaN gives), p_edge (3), g_cds, b_draw, itrinstance (2), ts_shapeInst (3) and the rest of the list.

**Differs, recorded, not edited, 6 lines:** in each, 1.004's value depends on the stack or the caller, so no source edit
can give it.

| Site | Reached when | 1.004 reads | clang reads |
|---|---|---|---|
| `game/code/ssSquadCommand.cpp:358` parseSquadOrder `index` (1.004 0x4ad848) | a squad formation command with an unknown formation name (console, script, key bind) | frame slot `[ebp-0x12c]`, written only at 0x4ae978 (the stricmp match), read at 0x4ae9e0 and 0x4aeaa2 [M, objdump]: a leftover | 0 (formation 0) |
| `game/code/ssHudDlgChat.cpp:153` HudDlgChat::onKeyDown `recipient` (0x52cd60) | `$Tell::Type` holds none of the four IDSTR_TELL tags (a script can set it) | the caller's `esi`, passed to ssPostChatMessage (0x52cdde jumps to 0x52ce3f; 0x52ce5e `mov edx,esi`) [M] | 0 |
| `engine/Terrain/Code/grdMipMake.cpp:150` gridCreateMipMap `paletteIndex` (0x5f6778) | every square of the area has material 0xff; grdRender.cpp:2209 stores it to `bitmap->paletteIndex`, terrRender's two calls ignore it | `[ebp-0x14]`, written only at 0x5f6833 when a square is drawn, returned at 0x5f6983 [M, objdump] | 0 |
| `engine/SimObjects/Code/soundFX.cpp:428` `result` | `$pref::useAureal3D` true and no DirectSound object; console text only | a leftover [I, not disassembled] | `dsToStr(0)` |
| `engine/Terrain2/code/terrRender.cpp:2148` `lightScale` | `lightPass` false (as UNINIT.md's renderLevelZeroSP row) | a leftover [I] | 0 |
| `engine/Ts3/Code/ts_PointArray.cpp:345` `t` | `planeIndex > 6` (as UNINIT.md's clipIntersect row) | a leftover [I] | 0 |

A cdb run on 1.004 would show the usual leftover of the first three; not run.

**7 more lines, read against the 1.004 disassembly; no edit, as 1.004 has no single value in any:**

| Site | Verdict | Why |
|---|---|---|
| `ssHudMtrAimReticle.cpp:582` renderAiDebugOverlay `color` (1.004 0x521208) | differs, recorded | a team mask not 0/1/2/4/8: 1.004's slot `[esp+0x74]` holds the previous blip's colour, or on the first blip `ebx+8` stored at 0x521562 [M, objdump]; clang 0 |
| `ssHudMtrAimReticle.cpp:968` drawHudElementForMode `color` (0x523898) | differs, recorded | `m_targetTeam` not 0/1/2/4/8: `[ebp-0x10]`, written only in the switch (0x5238ec-0x523910) [M]: a stack leftover |
| `ssHudMtrRadar.cpp:947` mapWorldOffsetToHudPixels `color` (0x51b984) | differs, recorded | `[ebp-0x3c]`, written only at 0x51bb46 etc. in the switch, read at 0x51bb5f [M]: a leftover |
| `ssHudMtrRadar.cpp:1185` onRender `teamColor` (0x51c028) | differs, recorded | `[ebp-0x78]`, written only in the switch (0x51c6ce), read at 0x51c6f8 and 0x51c752 in the loop [M]: the previous contact's colour or a leftover |
| `simLight.cpp:255` inspectWrite `currType` (0x5bbbec) | differs, recorded | `fType` not 1/2/6 (a type 3/4 from a saved mission or the network, line 135/337): 1.004 passes `edi`, never set in the function (pushed at 0x5bbbee) = the caller's register [M]; editor only |
| `MissionEditor.cpp:2457` addButton `hBM` (reported line; read at 2470) | same | with no button yet a NULL `bmp` returns at 2449, so the read at 2470 always follows the `CreateDIBitmap` of 2422 [I: source] |
| `simInteriorShape.cpp:1800` renderLinks `correctedOutsideBits` (read at 1802) | same | the read needs `isLinked() == false`, which is the first condition of the `if` that sets it at 1749 [I: source] |

The HUD team masks come from sensor replies (`ssSensorNet.cpp:452`; vehicles `(UInt8) team`, shapes from the mission file):
whether a mission can give a mask outside 0/1/2/4/8 was not checked.

Not read: the run's `-Wuninitialized`/`-Wsometimes-uninitialized` lines line by line against
UNINIT.md's 13 + 12; the 2516 struct and array locals.

## 4. Argument evaluation order: differs in rule, no site found that needs an edit

`-Wunsequenced` gives 0 lines over all modules [M]; the itrinstance case was fixed earlier (RUNTIME_FIXES item 8).

**The rule [M, probe]:** Borland 5.02 with the game flags (`-5 -O2 -a4 -ff -k- -x- -pr -Jg -V -P`), two
probe programs built by both compilers:
- out-of-line register-convention calls (free, member, through a function pointer, virtual): the STACK arguments (the 4th
  integer argument and later, floats, doubles, structs) first, left to right, then the REGISTER arguments right to left
  (ecx, edx, eax). `f2(t1,t2)` gives 2 1; `f3` 3 2 1; `f5` 4 5 3 2 1; `fmix(int,dbl,int,dbl,int)` 2 4 5 3 1; a struct by
  value 1 3 2; a member with 4 arguments 3 4 2 1;
- `__cdecl`, `__stdcall`, varargs, `sprintf`: right to left; `__pascal`: left to right;
- calls Borland expands inline (inline free functions, members, constructors): left to right. An inline function holding a
  `for` is not expanded and then follows the out-of-line rule;
- binary operators: left to right in both.
Clang evaluates every call left to right. ("With `-pr` Borland pushes stack arguments left to right" holds only for stack
arguments and inline expansions.)

**In 1.004 [M]:** ssSensorAiModule.cpp:249-255 `timer.set(f * rand(0.9,1.1), true, rand(0,1))` (0x47cdf0): the float (a
stack argument) is drawn first, as in clang. Inline sites, left to right as in clang: `Vehicle::explode`
`Point3F(getFloat x3)` ssVehicleModule.cpp:6178 (0x4764dc-0x47666b), `OrderRetreat::execute` `point.set(getInt x3)`
ssSquadCommand.cpp:1558 (0x4b1150-0x4b11ad). No out-of-line register site was disassembled: that part rests on the probe.

**The search [M]:** clang-tidy custom checks over all 537 modules: 328 calls with two or more side-effecting arguments. All 166 out-of-line "other-calls" and the 6
"one read plus other" lines were read by hand: no two arguments touch the same state, so same [I]. Borderline, same [I]:
simTed.cpp:3012 `drawLine(addPoint(a), addPoint(b))` (indices swap, each names its own point; editor only),
ssNavigation.cpp:442-632 `openList.push(..., navOctileDistance(), costFn())` (assumed pure, not read), gwBase.cpp:91
`sprintf(..., getHInstance(), uniqueId++)`.

**Not decided here [I]** (settled since: ARGORDER.md): gOGLTx.cpp:561 and :763 (two reads in one inline call; left to right if Borland expanded it);
simdebris.cpp:361-406 and :1566, SimPartDebris.cpp:314, ssVehicleModule.cpp:6219 (EulerF/Point3F constructors with 2-3
random draws; the sibling 6178 is left to right in 1.004; one disassembly of the `randomRotations` static initialiser would
settle the group). Not read: the 89 inline and 29 constructor "other-calls" rows, 3 unparsed operator rows; side effects
inside an object expression (`getObj()->f(x)`), const methods that change state, one side-effecting argument plus a plain
read of the state it changes.

## 5. Struct and array locals (`-ftrivial-auto-var-init=zero` also zeroes before a user constructor) [M: LLVM IR, a memset before `P::P()`]

2883 declarations (AST check): filled first 917, out-parameter 886 (not
proven per callee), one field first 781, read 265, unused 29. Of these, 50 reach a writer and 164 a Win32/DirectX/GL call. The 50 writer lines were read; 3 differ, recorded, no edit (1.004 writes stack leftovers, which no
source edit can give):

| Site | clang writes | 1.004 writes | Reached |
|---|---|---|---|
| simNetObject.cpp:192-198 `SimNetObject::write`, `SimAddress tempAddress` | 12 zero bytes [M source] | 12 bytes of stack leftover [I, not disassembled] | every persist write of a SimNetObject (mission save) [I] |
| simGuiBitmapCtrl.cpp:162-168, simGuiPaletteCtrl.cpp:48-49 `write`, `Inspect_Str temp` | MAX_STRING_LEN+1 zero bytes | leftover [I] | saving a .gui with these controls |
| simGuiSimpleText.cpp:175-177 `write` after `strncpy(temp, text, MAX_STRING_LEN)` | last byte 0: always NUL-ended | leftover: a text of 80+ characters written without a NUL [I] | saving a .gui with a SimpleText |

Not read: the 164 API sinks (e.g. UDPNet.cpp:304 `addr_in`, ipxnet.cpp:502 `addr_ipx` before `sendto`), the 265 "read" and
781 "partial" rows beyond the writer sinks.
