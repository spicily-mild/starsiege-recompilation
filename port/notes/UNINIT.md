# Uninitialised locals: what 1.004 reads, what the clang build reads

The clang build compiles with `-ftrivial-auto-var-init=zero` (build.py `CODEGEN`): a local that is read before it is written
reads 0. Borland reads whatever the register or the stack slot held. This file lists the sites the compiler warned about
and what 1.004 reads at each. [M] = measured (1.004 disassembly, `objdump -d -M intel` on `Starsiege_1004_ssp.exe`, addresses
from the map of the byte-equal Borland link of this tree), [I] = inferred.

How the sites were found [M]: `CCC_OVERRIDE_OPTIONS="+-Wuninitialized +-Wsometimes-uninitialized +-Wconditional-uninitialized"`
with `build.py check --warn` over all 537 modules: 13 `-Wuninitialized`, 12 `-Wsometimes-uninitialized`, 84
`-Wconditional-uninitialized` lines. (A `--cxx` wrapper outside the toolchain folder breaks the VFS overlay; the environment
variable does not.)

## Edited (the 1.004 value can be worked out and differs from 0)

| Site | 1.004 | clang now |
|---|---|---|
| `game/code/ssJoinDelegate.cpp:478` `JoinDelegate::refreshPhoneList` (1.004 0x53aed4), `selected` | `bl`, the low byte of `ebx`. The function saves `ebx` and does not write it before the read; both callers (0x53bd40, 0x53c21d) do `mov eax,ebx; call 0x53aed4`, and `eax` is `this`, so `bl` = low byte of `this` [M]. Read when `$Gui::NoAutoCreate` is true (0x53af76 jumps past the switch) or `m_browseMode` is not 0-3 [M]. Stored to `button->active` as a raw byte [M: 0x53afec] | `bool selected = (unsigned char)(unsigned long)this != 0;`: true unless the object sits on a 256-byte boundary, as in 1.004. Left: 1.004 stores the raw byte (any of 1-255) in a `bool` field; clang stores 1 |
| `engine/Terrain2/code/terrRender.cpp:1475` `TerrainRender::processCurrentBlock` (1.004 0x601764), `mipLevel` | One frame slot `[ebp-0x74]`, written only at 0x601c46/0x601c51/0x601c63 (the emit path) [M]. A square emitted with `squareDistance <= 0.001` (only when the edge or point limit stops a subdivision near the camera) reuses the previous emitted square's value; the function is called in a loop from `TerrainFile::render` with the same `esp` (`ret 0x4`) [M], so the value also carries from the previous block [I] | `static int mipLevelCarry` (declared on line 1381's guard) and `int &mipLevel = mipLevelCarry;`: the same carry. The value before the first write of a run is unknown: 0 here |

## Recorded, not edited

| Site | Why no edit |
|---|---|
| `findObject(manager, SimRootContainerId, root)` type tag, 10 lines (simMarker.cpp:127, simTrigger.cpp:196, simTerrain.cpp:2031, FearMissionEditor.cpp:654/713/817/1325, editCamera.cpp:191, ssFootprints.cpp:53, turret.cpp:1328) | `simBase.h:575` never reads its third argument [M] |
| `engine/Ted/Inc/simTed.h:58` `InfoArray` ctor `growSize(growSize)` | A member, not a local: the flag does not touch it. Editor only |
| `game/code/ssNavigation.cpp:1139` `Navigation::createNavGridCells` (0x48abc4), `y` | 1.004 indexes with `ebx` (= `this`) and writes far outside the frame [M: 0x48ac32-0x48ac39]. Reached only by message 0x443, which src/ never sends [M grep]. Copying a wild write is not advised |
| `engine/SimObjects/Code/soundFXBuffer.cpp:310` `SoundBuffer::getFillSize` (0x5c2a60), `size` | 1.004 returns `esi` of handleFill's caller when `GetCurrentPosition` fails [M]; not static. Clang skips that tick's fill, 1.004 fills a junk length |
| `engine/Dgfx/code/g_cds.cpp:99` `PaletteManager::select` (0x658ef8), `htemp` | 1.004 returns the caller's `edi` when `hPalette` is NULL [M]; per caller. `SelectPalette` fails with either [I] |
| `engine/Dgfx/code/gOGLTx.cpp:526/598` `TextureCache::cacheBitmap` (0x64d81c), `magFilter`/`minFilter` | Stack slots `[ebp-4]`/`[ebp-8]` left by an earlier call, passed to `glTexParameteri` when `isFromCurrentRound` [M]. 0 gives `GL_INVALID_ENUM` and no change; equal to 1.004 unless the leftover is a valid filter enum [I] |
| `engine/Terrain2/code/terrRender.cpp:2016` `renderLevelZeroSP` (0x6039c8), `lightScale` | Stack leftover `[esp+0x10]`, never written in the function [M]. On this path `gPointArrayHack` is false; the coordinates are probably unused [I] |
| `engine/Sim/code/simTerrain.cpp:1870` `LightInfoStrip::hiresStrip` (0x5825a0), `skipHires` | Byte `[esp+0x81]`, written only at 0x582a29/0x582a53, both inside the `RemoveSolids` test [M]. With `RemoveSolids` on it is always written before the read; with it off (a flag fixed for the whole call) it is never written in the call, so the value is a stack leftover from before the call [M for the writes, I for "before the call"]. Lighting tool only |
| `game/code/ssFlyerMovement.cpp:1672` `Flyer::computeGroundOrientation` (0x441478), `requestA/B` | The default case is unreachable: `turnState` only takes the three handled values [M grep] |
| `engine/Ts3/Code/ts_PointArray.cpp:183` `TS::clipIntersect` (0x62dcb8), `t` | Needs `planeIndex > 6` (custom planes, "nothing for now") [M source]; callers' range not checked |

## Not covered

- The 84 `-Wconditional-uninitialized` lines: read, `SILENT_DIFFERENCES.md` section 3:
  73 same, 11 differ and recorded there (among them terrRender.cpp:2148 `lightScale` and ts_PointArray.cpp:345 `t`, the
  same kind as the renderLevelZeroSP and clipIntersect rows above).
- Struct and array locals: triaged in part (2883 declarations; 50 writer sinks read, 3 differ:
  SILENT_DIFFERENCES.md section 5). The `-Rpass-missed` remark lines (2516) do not fall on the declarations and are not a key.
- Values that depend on the stack or the caller need a cdb run on 1.004: getFillSize `esi`, select `edi`, the cacheBitmap
  slots, renderLevelZeroSP `[esp+0x10]`, the first `mipLevel` and `skipHires` with RemoveSolids off.
