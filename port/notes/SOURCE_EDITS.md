# Clang port: both compilers accept the same tree

Clang: llvm-mingw 20261202 `i686-w64-mingw32-clang++` (clang 23). Borland: BC++ 5.02 under Wine through ssm.

## Commands (from the repo root)

| step | command |
|---|---|
| clang syntax, all modules | `python3 -I port/build.py check` |
| clang objects, all modules | `python3 -I port/build.py objs` |
| sync to a Borland copy of the tree | `rsync -rc src/ BORLAND_COPY/src/` (no `--delete`: the copy holds 3 prebuilt `.obj` the tree lacks) |
| Borland | in BORLAND_COPY: `sh bin/ssm --build 1004 scan`, `link`, `image` |

`ssm.json` in the tree and in the Borland copy carry the same `flags` (both with `-DSS_BORLANDC=0x520`); they differ only in the local
paths (wine_template, lib paths, tasm), which the tree keeps as placeholders.

Outside src/: `port/build.py` flags() force-includes `port/compat/borland_rtl.h` after
`borland_compat.h` (needed by game/code/main.cpp for `struct ffblk`; it also #defines rand, srand, qsort, stricmp, strnicmp for every file).

## Final counts (measured)

- clang check: `passing: 537 of 537`, 0 unique header errors, exit 0 (run before and again after the Borland run; no src/ edit in between).
- clang objs (`-O2 -march=pentium` and the rest of CODEGEN in build.py): `passing: 537 of 537`, 537 `.o` files written, exit 0.
- Borland scan: `compiled 537 of 537 files in 52.5s (0 failed)`; `functions: 16694 MATCH  0 REF  0 DIFF  0 LOST  0 EXTRA  (0 open)`.
- Borland link: `unresolved externals: 0`.
- Borland image: `image: 730 of 730 modules at the original's address, 0 order inversions, .text +0 bytes, .data +0 bytes, ...
  31 resources (31 present, 31 equal; order equal, .rsrc equal)` and
  `file: identical (3615232 bytes, sha256 59f6d94e38d3e8a98598bea2714aec06127aa253635613d1001dcd18a69b2e37)`.
- sha256sum of the linked exe and of the stock `Starsiege_1004_ssp.exe`: both `59f6d94e38d3e8a98598bea2714aec06127aa253635613d1001dcd18a69b2e37`.

## Kinds of edits in src/ (183 files, 120 of them headers; +699 / -577 lines against the 1.004 tree as received)

Counted per `git diff -U0` hunk (heuristic).

| kind | hunks | files | Borland-neutral because |
|---|---:|---:|---|
| `#ifdef __BORLANDC__` -> `#ifdef SS_BORLANDC` (branch switch; ssm.json defines `SS_BORLANDC=0x520`) | 268 | 140 | same branch taken |
| backslash -> slash in `#include` / `#line` paths (GRAM.CPP's `#line "code\gram.y"`, gl\gl.h, ...) | 166 | 4 | Borland takes both |
| `typename` added (tVector.h, tRVector.h, tsorted.h, ...) | 49 | 13 | no code change |
| guarded block `#ifdef __clang__` / `#else` original / `#endif` | 30 | 23 | Borland sees the original text |
| end of a guard put on a former blank line (keeps `__LINE__` for AssertISV) | 26 | 15 | line numbers kept |
| other (scope qualification `Sfx::Base::`, `SimGui::GuiHiddenButton::`, `Persistent::AbstractTaggedClass::Field`; typedefs of iterator in tsorted.h; a commented-out undefined ctor in tMHashMap.h; `int CMDparse()`) | 20 | 8 | names the same entity |
| cast / expression (`(char*)""` in ternaries, `const_cast` of this in FearPlayerPSC.h, `(BYTE *)` arg, `\\ //` at the end of ssTags.h comments that ended in a backslash, ssVehicleModule `areaRunPartDestructionWalk((SimDamageEvent*)0)` for the `ssTickBigVehicleWalk(this,0)` macro) | 19 | 7 | same code |
| temporary bound to a non-const reference (`SS_TEMP_REF`, defined locally in 6 .cpp) | 16 | 6 | `(x)` on Borland |
| cast that made an lvalue dropped (`insp->read(ID, (float)x)` -> `x`; grdBlock `src += size`) | 8 | 7 | Borland image identical |
| `this->` added | 4 | 1 | no code change |
| implicit int made explicit (`static int x_offset[]`, `static int _USERENTRY idCompare`) | 2 | 2 | int was implied |
| `const` added | 2 | 1 | no code change |

The 23 files with a `__clang__` guard: base.cpp, tVector.h, servcmd.cpp (iostream.h), gOGLTx.h, LSMapper.cpp, LS_Math.cpp, WinTools.cpp,
simGuiConsolePlugin.cpp, simTerrain.cpp, chunkedBitmap.cpp, simGuiEditCtrl.cpp (5), MissionEditor.cpp, MissionPlugin.cpp, simTreePlugin.cpp,
GWTreeView.cpp, gwCanvas.cpp, BWEditNode.cpp, simInteriorShape.cpp (2), FearMissionEditor.cpp, MDFmem.cpp, esBasePlugin.cpp (2),
ssCpuPreferences.cpp (2), ssFlyerMovement.cpp, ssNavigation.cpp, FearDynamicDataPlugin.h.

## Dangers for the link and run stages (written before them; what was done: RUNTIME_FIXES.md, LINK.md)

1. **No SEH on i686-mingw clang.** `-fms-extensions` accepts `__try/__except` and it catches nothing (measured under Wine; fixed since: RUNTIME_FIXES.md item 9).
   ssCpuPreferences.cpp writePreferenceGuarded: where Borland falls back to `SS_CPU_FALLBACK_ESTIMATE_MHZ` on a fault in the RDTSC
   timing, the clang exe would crash. Needs a vectored handler or another test. `grep -rlw __try src` finds only this file (measured).
2. **`__LINE__` is in the release code** (AssertISV active in release, base.h:88). Any later guard that adds lines to a .cpp must keep the
   line count (`#line N` after `#endif`, or put `#endif` on a former blank line). The Borland image check catches a miss; clang does not.
3. **borland_rtl.h is force-included in every module**: rand, srand, qsort, stricmp/_stricmp/strcmpi, strnicmp go to `port_*`
   functions; `heapcheck`, `findfirst/findnext` and `struct ffblk` are declared. The link must include `port/compat/borland_rtl.c`.
   main.cpp's deleteStaleDataFiles runs at every start and uses the compat findfirst/findnext, which RUNTIME_DIFFERENCES.md lists with no gate.
4. **MDFmem.cpp** (the memory plugin that replaces malloc/free in 1.004) has a clang guard around its AssertISV; at run time it loads a
   memory DLL: check its behaviour with the ucrt heap at the run stage.
5. **heapCheck console command** (esBasePlugin) checks the ucrt heap in the clang build, not the Borland RTL heap. stringTable.cpp also
   uses `heapcheck()/_HEAPCORRUPT` in an AssertFatal (now covered by borland_rtl.h's declaration; the definition is in borland_rtl.c).
6. **base.cpp**: with `-fno-exceptions` the AssertException throw is compiled out (dead in 1.004: nothing calls enableExceptions);
   turning exceptions on switches it back via `__cpp_exceptions`.
7. **Reference binding of a `char*` to a `const char*&`**: Borland makes a hidden temporary in simInteriorShape (different asm); do not
   assume either behaviour for clang elsewhere.
8. **Struct layout**: build.py uses `-fpack-struct=4` for Borland `-a4`; LAYOUT.md holds the layout comparison. Any
   structure written to disk or the network (recordings, .veh, packets) must be checked at the run stage.
9. **Floating point**: CODEGEN is x87 (`-march=pentium`, `-ffp-contract=off`); the x87 control word Borland's start-up sets (0x1332) is
   in borland_rtl.h and must be applied by the start-up of the clang exe, or float results (and network sync with 1.004) differ.
10. **ssTags.h**: comments that ended in `\` were line-spliced into the next `#define` by the preprocessor; the edit (`\\ //`) ends the
    splice. The Borland image is identical, so those defines were not used in a way that changed code; under clang they now exist.
11. **`SS_TEMP_REF`** is defined locally in 6 .cpp files: a later global definition of the same name collides. Move it once to
    borland_compat.h (Borland then still needs `#define SS_TEMP_REF(x) (x)` where it sees it).
12. **Delayed templates**: `-fdelayed-template-parsing` is on; template bodies never instantiated in a module are not checked. The link
    may show missing instances that Borland emitted in other modules (Borland instantiates per module; `-Jg`).
13. **Libraries**: link.order also names `.asm`, prebuilt `.obj` and `LIB:` members that build.py does not compile (TASM sources,
    the 3 prebuilt rbobj objects types.obj, m_trig.obj, mipBlit.obj in the Borland copy): the link stage needs clang/COFF versions of them
    (OMF2COFF.md describes the converter).
