# What compiles with clang + MinGW (ucrt) but runs differently from the Borland 5.02 build of 1.004

Written at the start of the clang port, after the tree parsed under clang; this note covers what the parse does not show:
runtime behaviour. Items marked "Remedy (not written)" were written later: see "Left to do" at the end and RUNTIME_FIXES.md.
Sources read: the port tree `src/`, the Borland C++ 5.02 RTL source and headers (`BC5/SOURCE/RTL`, `BC5/INCLUDE`), the stock
1.004 exe (`Starsiege_1004_ssp.exe`), and test programs run under wine.

**[M]** = measured (a program run, a byte search in the exe, or a grep count). **[I]** = inferred from reading. Line counts
are `grep -E` over `src/**/*.cpp|*.h|*.c` with comment lines dropped where it says so.

Tools and tests written for this note (all under `port/`, nothing in `src/` changed):

| File | What |
|---|---|
| `compat/borland_rtl.h`, `compat/borland_rtl.c` | Borland `rand/srand`, `qsort`, `stricmp` family, `heapcheck`, `findfirst/findnext` + `struct ffblk`, `port_fpu_set_1004()` |
| `compat/port_rtti_name.cpp` | Borland-style class name from clang's RTTI name (`6Player` -> `Player`) |
| `compat/tests/rtl_probe.c` | prints ~45 runtime cases; built with bcc32 and clang, outputs diffed; argument `mask` or `chop` sets the x87 control word |
| `compat/tests/compat_test.cpp` | gate for the compat code: Borland RTL output vs clang + compat output must be identical |
| `compat/tests/run_compat_test.sh OUTDIR` | builds and runs both, both ways; last line `compat_test: IDENTICAL` |

**Gate result [M]:** `sh port/compat/tests/run_compat_test.sh OUTDIR` -> `compat_test: 95 lines Borland, 95 lines
clang`, `IDENTICAL` (rand: 8 values + 5 seeds x 10,000 values; qsort: 90 arrays of 0..279 elements with 1, 4 or 7 distinct keys;
stricmp and strnicmp: all 65,025 byte pairs; 64 exact strnicmp values; typeid names of 5 class forms). `findfirst` and
`port_fpu_set_1004` compile but have no gate yet.

The compat header must be **force-included** (`-include port/compat/borland_rtl.h`): the mingw-w64 `string.h` declares
`_stricmp`, `_strnicmp`, `_strcmpi` as `dllimport`, so a definition of the same name in the exe is never called (clang warns
`-Winconsistent-dllimport`) [M]. The header therefore renames: `#define stricmp port_stricmp` etc.

---

## Ranked by how likely it stops the first start

### 1. The game loads `mem.dll` by name and replaces malloc/free/new/delete itself [M sites, I outcome]

`src/game/code/MDFmem.cpp` (in the 1.004 link order, position 45) defines the global `malloc`, `free`, `realloc`, `calloc`
(lines 645-720) and `operator new`, `new[]`, `delete`, `delete[]` (579-639). On the first allocation `MemPlugin::init()`
(line 455) does `LoadLibrary("mem.dll")` (`MEM_DLLNAME`, line 382) and, if it exports `MS_Malloc/MS_Free/MS_Realloc/MS_Calloc`,
sends every allocation there; otherwise it uses the in-exe `Memory` allocator (`game/inc/memory.h`, lazy `init()`, no
constructor, so it does not depend on start-up order).

- **The community mem.dll (memstar) cannot work on this build:** it patches 1.004 at fixed addresses
  and the clang exe has no code at those addresses. If a player
  folder holds it, the clang exe loads it on its first `malloc`, before `WinMain` [M: the measured test below shows the CRT
  calls the exe's `malloc` before `main`], and its patches overwrite unrelated bytes. In the tree only `MDFmem.cpp:382-467`
  names it.
  **Remedy:** in `MemPlugin::init()` under `#ifdef __clang__` set `skipPlugin = true` and return (the `#else` keeps the
  original). A later improvement could accept only a dll that exports a port marker.
- **ucrt allocations freed by the game's `free` [M]:** test program (exe defines `malloc/free`, linked
  `-static`): `strdup` and `_getcwd(NULL,0)` allocate on the ucrt heap (0 calls of the exe's malloc), and the later `free()`
  goes to the exe's `free` with a foreign pointer. In the game `Memory::free` reads a header at `ptr-4` and corrupts its lists.
  The tree has **0** calls of `strdup/_strdup/_tempnam/_fullpath/_getcwd/_getdcwd/_dupenv_s` [M], so this is a rule for new
  port code, not a site to fix: never `free()` memory that ucrt allocated.
- **libc++ must be linked statically [M]:** the same test built without `-static` does not start under wine (`libc++.dll`
  not found); with `-static`, `new int[4]` calls the exe's `malloc` once [M], so libc++ and libc++abi use the game's allocator.
- **`operator new` can return NULL [I]:** `Memory::alloc` returns 0 for size 0 and `MemoryError()` on exhaustion. Clang
  assumes a non-throwing `new T` never yields NULL and drops the check before the constructor; Borland's new-expression
  checks it. Flag `-fcheck-new` restores the check [M: flag accepted].

### 2. `typeid(T).name()` gives mangled names: every Persistent class registers under the wrong name [M]

`engine/Core/inc/PERSIST.H:228,264`: `TaggedClass<T>` calls `convertClassName(typeid(t).name(), name)`; `PERSIST.CPP`
copies the raw name (strips `"class "` only under `_MSC_VER`). Borland gives `Player`; clang gives `6Player`. 310
`IMPLEMENT_PERSISTENT*` lines in 71 files register this way; the console and the mission files create objects by class name
(`AbstractTaggedClass::create(char const*)`, `lookupClass(rawClassName,...)`), so a mission would not load [I].
Display-only uses: 14 more `typeid(...).name()` lines in 8 files (`simTreeView.cpp:252` matches the name against a list,
`simBase.cpp:830,1363`, `simGame.cpp:439-691`, `MissionEditor.cpp:510,1712`, `esBasePlugin.cpp:1600`).

**Remedy (written, gated):** `compat/port_rtti_name.cpp` demangles with `abi::__cxa_demangle` and drops the space in `> >`.
Measured identical to Borland for `Player`, `Outer::Inner`, a derived class through a base pointer, `Vec<int>`,
`Vec<Vec<char>>`. Use it in `AbstractClass::convertClassName` under `#ifdef __clang__`; the 14 display sites can call the
same function. Needs `-frtti` (also needed by 1,062 `typeid`/`dynamic_cast` lines in 187 files).

### 3. Static constructors run in the reverse order of the link [M]

Borland: `_init_exit_proc` (`SOURCE/STARTUP/COMMON32/INITEXIT.C`) calls `_INIT_` entries by priority, equal priorities in
table order = link order; exit runs the other way. MinGW + lld [M, test program, files linked `m a b c` and
`c b a m`]: constructors run in **reverse** command-line order across files, source order within a file; destructors
run in reverse construction order.

| Link order given to clang | Constructors ran | Destructors ran |
|---|---|---|
| m a b c | c c b b a a | a a b b c c |
| c b a m | a a b b c c | c c b b a a |

There is no `#pragma startup/exit` in the tree [M: 0]. Order-dependent globals found [M counts, I effect]: the
`AbstractTaggedClass::head` list (310 registrations; the pointers are zero-initialised so it is safe, but the list order
flips: `dumpClasses` and first-match lookups see a different order), `ResourceType` statics (21 lines, 10 files), the
`Memory` allocator (lazy, safe). **Remedy:** hand lld the objects in the reverse of `builds/1004/link.order`; then both
constructors and destructors run in the Borland order. Link the objects directly or with `--whole-archive`: an object in a
`.a` that is only reached through a static registration (the `IMPLEMENT_PERSISTENT` objects; `ForceLink`, `engine/Core/inc/link.h`,
is used only 3 times) would be dropped.

### 4. The x87 control word: 1.004 computes in round-toward-zero [M]

- Borland start-up: `_fpreset()` loads `_default87` = `RC_NEAR+PC_64+IC_AFFINE+EM_UNDERFLOW+EM_INEXACT+EM_DENORMAL`
  (`SOURCE/MATH/COMMON32/DEFLT87.C`) = **0x1332**: invalid, zero-divide and overflow **unmasked**. Confirmed in the 1.004 exe:
  `_fpreset` at 0x6d08b1 pushes `[0x7450f8]` = 0x1332 [M].
- **The game's own `__ftol`** (`src/game/code/stdlib.asm`, replaces the RTL one; 1.004 0x693f08, 871 direct calls [M]) does `fldcw 0x0F7F; fistp dword` and **never restores the control word**. From the first
  float-to-int conversion on, 1.004 runs with **0x0F7F: 64-bit precision, round toward zero, all exceptions masked**. Ten
  `m_fpuSetControlState(0x0f7f)` calls (`ssVehicleModule.cpp:8326-8405`, `ssVehCustController.cpp:679,871`,
  `ssGuiCompList.cpp:111`, `ssStatusDisp.cpp:109`) set the same word again; `esBasePlugin.cpp:3733` (console `FPU_setCW`)
  sets any. No `_control87/_controlfp` call is live in the tree (`gwMain.cpp:119` is a comment).
- MinGW start-up: **0x037F** (round to nearest, all masked) at static-constructor time and in `main` [M].
- Clang's own float-to-int code saves the control word, sets chop, converts and restores [I: standard LLVM x87 lowering], so a
  clang build stays in round-to-nearest for the whole run: every x87 add, multiply and divide can differ in the last bit from
  1.004, and so does everything below in items 5 and 6.
- Out-of-range conversion [M]: the game's `__ftol` stores a dword (0x80000000 for out of range), so does clang:
  `(int)3e9f`, `(int)1e20` give -2147483648 in both. (The stock Borland RTL `__ftol` would wrap, -1294967296; the game does
  not use it.)
- Unmasked exceptions [M]: the Borland probe with the start-up word 0x1332 stops at `(int)1e20` (an invalid-operation trap;
  under wine the process hangs in winedbg).

**Remedy (written, no gate yet):** `port_fpu_set_1004()` in `borland_rtl.h` (`fnclex; fldcw 0x0F7F`) as the first statement of
`WinMain` under `#ifdef __clang__`, and again after the renderer creates its device and once per frame [I: a GL/D3D driver may
change the word; 1.004 repairs it on its next `__ftol`, a clang build would not]. Do **not** reproduce the 0x1332 phase: clang
may evaluate a floating-point operation speculatively, which is harmless only with exceptions masked [I]; if a debug build
wants traps, add `-ffp-exception-behavior=maytrap` [M: accepted]. `m_fpuCW.asm` (TASM, `fclex; fldcw`) keeps working as is.

### 5. Text-to-number and number-to-text conversions depend on the control word in Borland, not in ucrt [M]

Probe `rtl_probe.c`, both builds run with the control word 0x0F7F (`chop`):

| Case | Borland 5.02 RTL | clang + ucrt |
|---|---|---|
| `atof("0.1")` | 3fb9999999999999 | 3fb999999999999a |
| `atof("3.14159265358979")` | 400921fb54442d10 | 400921fb54442d11 |
| `(float)atof("0.3")` | **3e999999** | **3e99999a** |
| `printf("%.0f", 3.5)` / `%5.1f` of 0.05 / `%e` of 12345.678 | `3` / `  0.0` / `1.234567e+04` | `4` / `  0.1` / `1.234568e+04` |

With round-to-nearest (`mask`) Borland and ucrt agree on all decimal `atof` cases [M]. So in 1.004 a float read from a
script or data file (`atof/strtod` 483 lines in 38 files, `sscanf` 76 lines in 33 files) can be one unit lower in the last
place than in a clang build, and numbers written back (`sprintf` family 1,951 lines in 176 files; e.g. exported preferences)
are truncated, not rounded. Further differences in any mode [M]:

| Case | Borland | ucrt |
|---|---|---|
| `atof("0x10")`, `atof("inf")`, `atof("nan")` | 0, 0, 0 | 16, inf, nan |
| `strtod("  -.5e")` rest | `""` | `"e"` |
| `atoi("4294967296")`, `atoi("-2147483649")`, `atoi("99999999999")` | 0, 2147483647, 1215752191 (wraps) | 2147483647, -2147483648, 2147483647 (saturates) |
| `printf("%f", -0.0)` | `0.000000` | `-0.000000` |
| `printf("%.40e")`-style huge `%f` of 1e301 | `1.000000000000000052500000000000000000000e+301` | 302 digits |
| `malloc(0)` / `realloc(p,0)` | NULL / NULL | non-NULL / non-NULL (moot: the game's own `malloc` in item 1 answers both) |
| `sizeof(long double)`, `sizeof(time_t)` | 10, 4 | 12, 8 |

Same in both [M]: `strtok`, `sscanf` (`%f%s`, `%x`, empty input), `itoa` (radix 10 and 16), `gmtime(0)`, `%g %x %#x %#o %c
%s(NULL) %.2s`, `RAND_MAX` 32767. Not found in the tree [M: 0]: `%n`, `%L`, `%I64`, `%S`, `%N/%F` pointer modifiers.

**Remedy (not written; next piece of compat):** `port_atof/port_strtod` (and the `%f/%e/%g` path of `sscanf`) following the
BC5 RTL algorithm (`SOURCE/MATH/COMMON32/SCANTOD.C`, `_POW10.C`, `QMUL10.ASM`: x87 arithmetic, so it inherits the control
word), routed by macro like `stricmp`; gate: `rtl_probe chop` identical. Formatting (`REALCVT.C`, `XCVT.C`) is a second,
lower step: only text output. `time_t`: one site, a local (`esBasePlugin.cpp:2791`) [M]: no remedy needed. `long double`: casts only
and no `%L` [M]: no remedy needed.

### 6. Math functions [M]

With round-to-nearest, Borland and ucrt agree to the bit on `cos tan atan2 pow exp log sqrt fmod acos asin floor log10 sinh`;
only `sin(1e6)` differs (...d975 vs ...d867). With 1.004's 0x0F7F, Borland's x87 routines follow the rounding mode and
ucrt's do not: `sin(1e6)`, `cos(0.5)` (...7d4f vs ...7d50), `tan(1.2)` (...164c vs ...164d) differ. **Remedy (not written):**
x87 versions of `sin/cos/tan` (and whatever else the chop probe shows) in compat, routed by macro; gate: `rtl_probe chop`.
`-march=pentium` keeps all game arithmetic on x87; the SSE question is only inside ucrt.

### 7. `qsort` order of equal elements [M] - remedy written, gated

Measured on 13 records with 3 keys: Borland `0:0 0:12 0:9 0:3 0:6 ...`, ucrt `0:0 0:9 0:6 0:3 0:12 ...`. `port_qsort` gives the
Borland order on all 90 gate arrays. Sites (8 lines, 7 files): `ssGuiProfilePack.cpp:127`, `gglidedev.cpp:77`,
`gdevice.cpp:45`, `gsdevice.cpp:143`, `gOGLDev.cpp:152` (resolution lists), `itrlightmapmanager.cpp:373,455` (light map
packing), `Core/code/m_qsort.cpp:28` (wrapper).

### 8. `rand/srand` [M] - remedy written, gated

Borland: `seed = seed*0x015A4E35 + 1; return (seed>>16) & 0x7FFF`, seed 1 per thread (`SOURCE/MATH/COMMON32/RAND.C`,
`THREADS/WIN32/THRDDATA.C:113`). First values without `srand`: Borland `346 130 10982 1090`, ucrt `41 18467 6334 26500`.
Sites: `ssCloakSubsystem.cpp:88`, `ssSensorNet.cpp:394` (gameplay chances), `esBasePlugin.cpp:3457-3460` (random pick),
`simStarField.cpp:348-370` (star field), `grdBlock.cpp:766-807`, `Dgfx/code/m_random.cpp:40` (`srand` inside
`Random::setSeed`; the game's `Random` class has its own generator).

### 9. `stricmp/strnicmp` fold to upper case in Borland, to lower case in ucrt [M] - remedy written, gated

`stricmp("_a","Aa")`: Borland +1, ucrt -1 (also `[ \ ] ^ _ \``). The game links its own `@_stricmp` (`game/code/stdlib.asm`:
ASCII a..z to upper, unsigned bytes); the RTL `strnicmp` folds to upper and treats byte 0xFF as -1 (EOF) [M: 64 exact values].
456 lines in 108 files; the effect is the order of anything sorted with them and any binary search over such an order [I].

### 10. Calling conventions, callbacks, asm, SEH [M sites]

Borland compiles with `-pr` (register convention is the default); clang's default is cdecl. Every pointer that crosses to
Windows is declared with an explicit convention, so nothing changes: `OGLWindowProc` `LONG WINAPI` (`gOGLDev.cpp:27,329`),
`ThreadBase::ThreadRoutine` `int CALLBACK` (`threadBase.cpp:36,58`; the only real thread), `WndTrap` `CALLBACK`
(`gwBase.cpp:231,244`, `SetWindowsHookEx`), `DlgProc` (`gwDialog.cpp:22`), `GenericDlg` (`WinTools.cpp:26`),
`SimInputManager::EnumDevicesProc` (`simInput.cpp:237`), the three `MissionEditor` dialog procs, the exception filter
`shutdownDeviceManagerAndSurfaces` `LONG WINAPI` (`main.cpp:337,351`), qsort comparators `__cdecl`/`_USERENTRY`. The asm
modules are `PROC C` and declared `__cdecl`. `__fastcall` (94 lines) differs in registers (Borland eax/edx/ecx,
clang ecx/edx) but only matters across compilers: no such crossing remains once all C++ is clang. No `__try/__except`,
`setjmp/longjmp`, `__thread` [M: 0]; inline asm only in two software-renderer files. One `throw`
(`Core/code/base.cpp:302`) is compiled only without `NO_ASSERT_EXCEPTIONS`: define it for the clang build (`-fno-exceptions`).
Not checked: the `GetProcAddress` typedefs for `smackW32.dll` (Smacker exports are `__stdcall`) and the other dlls loaded by
name (below): each typedef must carry its convention explicitly, as Borland's `-pr` default would have broken them too [I].

### 11. Optimiser assumptions: the flag line in use [M: build.py]

```
LANG     -std=gnu++98 -fno-gnu-keywords -fno-operator-names -fno-exceptions -fms-extensions -fdelayed-template-parsing
         -Wno-address-of-temporary -fpack-struct=4
DEFINES  -DBORLAND -DSTRICT -DEXPORT= -DWIN32 -DSS_BORLANDC=0x520 -DSTARSIEGE_VERSION=1004
CODEGEN  -O2 -march=pentium -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -fcheck-new -ffp-contract=off
         -mno-sse -frtti -fno-threadsafe-statics -ftrivial-auto-var-init=zero
per file -fmacro-prefix-map=<module's parent>/= -ffile-reproducible   (compat objects: -fmacro-prefix-map=<port>/=)
include  borland_compat.h, borland_rtl.h, borland_float.h (force-included)
```

Why each: strict aliasing (Borland never assumed it; the tree casts between `float`/`UInt32` and struct views),
signed overflow (`-fwrapv`: Borland wraps), NULL checks after a dereference and `this == NULL` (4 sites,
`-Wtautological-undefined-compare`), `-fcheck-new` (item 1), local statics without guards as in Borland,
`-ffp-contract=off` (no fusing). `-DNO_ASSERT_EXCEPTIONS` is **not** used: it changes the layout of `Phoenix_Assert`
(base.h:55) and base.cpp's throw is compiled out under `-fno-exceptions` anyway (LINK.md).

`-ftrivial-auto-var-init=zero`: an uninitialised local reads 0, where Borland read the register or the stack slot. The
warned sites were read against the 1.004 code (`UNINIT.md`): the two where 1.004's value can be worked out and is not 0 are
edited (`ssJoinDelegate.cpp:478 selected`, `terrRender.cpp mipLevel`); the others are never read, unreachable, or depend on a
caller's register or an older frame (recorded there). The 84 `-Wconditional-uninitialized` lines were read
(`SILENT_DIFFERENCES.md` section 3: 73 same, 11 differ and recorded); the struct/array locals are not triaged.

Done per site instead of by flag: unsequenced side effects (`itrinstance.cpp:1819-1821`, RUNTIME_FIXES item 8), the read of
`modeInverseRate[9]` (never used afterwards, item 10 there). The old `for` scope: no flag exists (`-fno-for-scope` refused
[M]), and none is needed: Borland 5.02 with the game flags uses the ISO scope too (`SILENT_DIFFERENCES.md` section 1,
`tests/run_forscope_test.sh`) [M].
`-fno-aggressive-loop-optimizations` does not exist in clang [M]. `-fpack-struct=4` also caps the alignment inside
Windows and CRT headers that do not set their own pack (`layout_asserts.cpp` holds the size asserts). Bitfields: clang-mingw
uses the MS bitfield layout; for the three bitfield structs of the tree it gives Borland's sizes, offsets and bits
(`SILENT_DIFFERENCES.md` section 2, `tests/run_bitfield_test.sh` IDENTICAL) [M].

### 12. Windows side [M unless marked]

- **Imports:** link `-lkernel32 -ladvapi32 -lwsock32 -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -luser32 -lwinmm -ldsound -lole32`
  (all are in llvm-mingw [I]). Loaded by name at run time [M, 17 names]: `KERNEL32.DLL`, `DDRAW.DLL` (2), `wsock32.dll`,
  `mem.dll` (item 1), `smackW32.dll`, `quartz.dll`, `opengl32.dll`, `glu32.dll`, `glide2x.dll`, `dSound.dll`, `dInput.dll`,
  `a3d.dll`, `RICHED32.DLL`, `MGAICD.DLL`, `WING32.DLL`, and a renderer dll by variable (`LoadLibrary(gfxDll)`).
- **Exports of the 1.004 exe [M, llvm-readobj]:** 8 names: Borland debugger hooks (`__DebuggerHookData`, `___CPPdebugHook`,
  `__GetExceptDLLinfo`, `@__lockDebuggerData$qv`, `@__unlockDebuggerData$qv`) and three Ml asm functions (`_m_Point3F_len`,
  `_m_Point3F_lenf`, `_m_Point3F_normalizef`). Nothing in the tree looks them up from the exe [I: the 176 `GetProcAddress`
  lines were not read one by one]. The clang exe needs no export table; mem.dll-style patchers are the only known outside
  users of fixed 1.004 addresses and cannot work (item 1).
- **Entry point:** Borland `c0w32.obj` + `-tWE` -> `WinMain`; clang: `-mwindows` (GUI subsystem, `WinMainCRTStartup` ->
  `WinMain`, `gwMain.cpp:116` `int PASCAL WinMain`). nCmdShow: c0w32 always passes SW_SHOWDEFAULT (10) [M: 1.004
  0x6d508e; STARTUP.C:287], crtexewin passes STARTUPINFO.wShowWindow when STARTF_USESHOWWINDOW is set [M: 0x70b07e];
  WinMain's clang block sets `nCmdShow = SW_SHOWDEFAULT`. Program-name skipping differs for unusual command
  lines (crtexewin: quote toggle, skips chars <= 0x20; c0w32: unquoted name ends at space/tab).
  Not large-address-aware, as 1.004 (`-Wl,--large-address-aware` would set it). Stack reserve and commit as 1.004 (LINK.md).
- **Resources:** `ssm.json` lists five `.rc` files (`game/res/starsiege.rc`, `Landscape/code/LSDlg.rc`,
  `common/AI/Code/BayWatch.rc`, `Ted/res/ted.rc`, `SimObjects/Code/toolPlugin.RC`). Built with windres since (LINK.md).
- **ucrt invalid-parameter handler [I, not tested]:** ucrt ends the process on e.g. `fclose(NULL)` or a bad format where
  Borland returns an error. Install a no-op handler (`_set_invalid_parameter_handler`) at the start of `WinMain` under
  `#ifdef __clang__`.

### 13. Small Borland-only RTL names [M sites] - remedies written and gated

`findfirst/findnext` with `struct ffblk` (`main.cpp:131-135`, `deleteStaleDataFiles`, runs at every start): borland_rtl.c
after BC5 FINDFRST.C (the __FLAT__ `ffblk` of 272 bytes, `(attr & SPECIAL_BITS)` filter, search record per `ffblk`
address); gate `tests/run_ff_test.sh` (Borland-built against clang-built, 9 searches): IDENTICAL [M]. `heapcheck()`
returns Borland's `_HEAPOK` (2), and `_HEAPCORRUPT` is -1 as in Borland (`stringTable.cpp:33-108` in asserts,
`esBasePlugin.cpp:4020`, whose clang branch keeps the original `heapcheck() != _HEAPCORRUPT`). The real Borland
`heapcheck` walks the RTL heap; the game's `malloc` bypasses it, so `_HEAPOK` is what 1.004 returns in practice [I]. Measured (`tests/run_heap_test.sh`): a Borland-built probe
gives 2 at start, with two blocks and after a free, and the `<alloc.h>` constants 1..5, -1..-3; the port (which now
replaces ucrt's `_HEAPOK` -2 etc. by Borland's values in `borland_rtl.h`) prints the same 12 lines [M].

---

## Left to do

Done, with where: (1) `port_atof`/`port_strtod`, x87 `sin/cos/tan` and the rest of the BC5 float RTL in `borland_float.c`,
gate `tests/float_gate.py` (116 rows, 0 differing) and `run_compat_test.sh` (`rtl_probe chop`); (2) `findfirst`:
`run_ff_test.sh`; the control word after `port_start_1004`/`port_fpu_set_1004`/`port_fpu_ftol_1004` and around pow/exp:
`run_cw_test.sh`; the no-op invalid-parameter handler: in `port_start_1004`; (3) the `src/` edits `MDFmem.cpp`, `PERSIST.CPP`,
`gwMain.cpp`: RUNTIME_FIXES items 3, 4, 5; (4) link stage: reverse link order (LINK.md, `ctor_order.py`, 0 inversions),
`-static`, the imports, the five resources through windres, stack 1 MB / 8 KB as 1.004: LINK.md; size asserts:
`compat/layout_asserts.cpp`. Also done: `fscanf`/`vfscanf` on the port's scanner (`run_fscanf_test.sh`, which
also found and fixed `%s` counting its field before the leading white space: `sscanf("  ", "%s", p)` gave 1, Borland -1);
the guarded block's filter run (`run_seh_test.sh`); `heapcheck` and the `<alloc.h>` constants (`run_heap_test.sh`; ucrt's
`_HEAPOK` -2 etc. replaced by Borland's values); `1.0f/gamma` divided after each pow as in 1.004 (port/README.md); `fgets` on Borland's text mode, `port_fgets`
(`run_fscanf_test.sh`, 42 fgets cases; ucrt's fgets differs in 8 lines); the relocation symbol under each call is `_port_pow` (3 calls in
`setupGLConstantIndexedColor`, each after its `fdiv`). Also done (`SILENT_DIFFERENCES.md`): bitfield layout and the old `for` scope proved equal (`run_bitfield_test.sh`,
`run_forscope_test.sh`), the 84 `-Wconditional-uninitialized` lines read, the argument order checked.

Open (the full list of known differences is port/README.md "Known differences from 1.004"):
1. Uninitialised locals: the struct/array locals, and a cdb run on 1.004 for the stack leftovers (UNINIT.md,
   SILENT_DIFFERENCES.md section 3: none edited).
2. Argument order in explicit `__cdecl`/`__stdcall` calls with two side-effecting arguments, and calls spanning several
   lines (SILENT_DIFFERENCES.md section 4, ARGORDER.md).
3. Done: `port_matherr_report` -> `port_error_message` in `port_start_1004` (port/README.md; `run_matherr_test.sh`).
4. `modf`, `fabs` gated (port/README.md: ucrt's `modf` differs, 0 calls in src/; `fabs` equal). Open: the control word
   after a driver call other than those reset (port/README.md).
5. The line rule (every `__LINE__` outside a guarded block as in 1.004): `port/linecheck.py ac373bc FILES` (ac373bc: the starsiege-decompilation tree as
   received) found lines shifted in 15 files guarded earlier, whose blocks have no `#line` after them (largest: simInteriorShape.cpp 1426 lines,
   FearMissionEditor.cpp 1105, GWTreeView.cpp 536, simGuiEditCtrl.cpp 511, MissionPlugin.cpp 407, esBasePlugin.cpp 135; 26
   of the shifted or changed lines hold an Assert or `__LINE__`). Repaired with `port/linefix.py`:
   a `#line` after each block (or before the first shifted line) and the deleted blank lines put back; `linecheck.py ac373bc`
   gives 0 shifted in all 202 changed files (linecheck now reads `#ifndef __clang__` blocks and nesting, and no longer counts
   a `#line` in the branch clang skips). Borland proof after the repair: 0 DIFF, 0 unresolved, `file: identical`. The gamma blocks in
   gOGLFn.cpp had a wrong `#line` (283 for 278, 2334 for 2317), now fixed; g_cds.cpp, g_ddraw.cpp 0.
