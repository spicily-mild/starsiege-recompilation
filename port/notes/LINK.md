# Clang port: the link

`python3 -I port/build.py link` (after `objs`) makes `OUT/out/Starsiege_1004_clang.exe`, its map
`Starsiege_1004_clang.map` and the response file `link.rsp` (OUT: `--out`, default `build/clang`). Log of every step: `OUT/logs/link.log`.
No `--unresolved-symbols`, `--allow-multiple-definition`, `/FORCE` or stub archive is used: lld ends with 0 errors.

## What goes in

| Input | How |
|---|---|
| 537 C/C++ objects | `build.py objs` (`OUT/obj/<path>.o`) |
| 24 assembly objects | `port/omf2coff.py` from prebuilt files (port/README.md "Requirements"; `--asmbase`; `.tools/darkstar/*.lib:member`, `src/engine/{Ml,Terrain,Core}/obj/rbobj/*.obj`) to `obj/asm/` |
| skipped lines of link.order | `c0w32.obj`, the `cw32mt.lib:` members (the MinGW CRT, ucrt and the port's compat replace them), `game/code/stdlib.asm` (`__ftol`, `@_stricmp`: nothing in the clang objects references either; clang converts float to int inline and `stricmp` is `port_stricmp`) |
| port runtime | `port/compat/borland_rtl.c`, `borland_float.c`, `port_rtti_name.cpp`, `port_exports.c` (own flags: `-O2 -march=pentium -mno-sse -fno-strict-aliasing -fwrapv -ffp-contract=off`), `port_dead_vtable.cpp`, `layout_asserts.cpp` (tree flags); all six with `-fmacro-prefix-map=<port>/= -ffile-reproducible` (`COMPAT_FILE`), so `__FILE__` reads `compat\port_dead_vtable.cpp`; the exe holds no build-machine path [M, strings] |
| 5 resource scripts of ssm.json | `i686-w64-mingw32-windres` on a copy in `OUT/res/` (below) |
| exports | `port/starsiege.def` |
| import libraries | `-lkernel32 -luser32 -lgdi32 -ladvapi32 -lole32 -lshell32 -lcomctl32 -lcomdlg32 -lwinmm -ldsound -lwsock32`, `-static` (libc++, libc++abi, libunwind, compiler-rt, mingw CRT linked in) |

Compile flags added for the link (`build.py`): force-include `port/compat/borland_float.h` (after `borland_rtl.h`), and in
CODEGEN `-mno-sse -frtti -fno-threadsafe-statics -ftrivial-auto-var-init=zero` (RUNTIME_DIFFERENCES item 11). Not added:
`-DNO_ASSERT_EXCEPTIONS`: it removes the `exceptionsEnabled` field from `Phoenix_Assert` (base.h:55), a layout change for
no gain; base.cpp's throw is already compiled out under `-fno-exceptions` (base.cpp:300).

## Order of objects = order of static constructors [M]

Objects are given to lld directly (no archive) in the **reverse** of `builds/1004/link.order`; the compat objects and
resources follow. MinGW's `__do_global_ctors` runs `__CTOR_LIST__` from the last entry to the first, so the constructors run in
link.order order, as Borland's `_init_exit_proc` ran them. Checked from the exe with
`python3 -I port/ctor_order.py OUT/out/Starsiege_1004_clang.exe OUT/out/Starsiege_1004_clang.map`: table of 146 entries;
145 from tree modules, run order equal to link.order (0 inversions); first `game/code/main.cpp`, last
`engine/common/AI/Code/BayWatch.cpp`; the one other entry is libc++'s `chrono.cpp` priority-100 initialiser (runs before
all of them).

## Link errors met, and their fixes

1. **Inline virtual functions defined only in one .cpp** (9: `Herc::getAnimationThread, getPreviewAnimationSequenceIndex,
   getContactNormal, isNotDestroyed, getHeading` in `game/code/ssHercInit.cpp`; `Flyer::getPreviewAnimationSequenceIndex,
   isNotDestroyed, scaleControlAxesBackToInput`, `Vehicle::getContactNormal` in `ssFlyerInit.cpp`). Borland emitted an
   out-of-line copy for the vtable in that module; clang emits an inline function only where it is used, and the vtables are
   emitted in other modules (ssSpawnState.cpp, ssVehicleModule.cpp, flyerMotion.cpp). Fix at the cause: the 9 lines say
   `SS_VINLINE` instead of `inline`; each file defines `SS_VINLINE` as `inline` under `#ifndef __clang__` on 3 former blank
   lines (ssHercInit.cpp 459-461, ssFlyerInit.cpp 58-60); `borland_compat.h` defines it empty for clang. Line count kept,
   Borland sees the same text after preprocessing.
2. **DirectX / DirectInput / A3D GUIDs** (19 undefined: `IID_IDirectSound*`, `IID_IDirectDraw2`, `GUID_XAxis`...,
   `IID_IA3d2`, `CLSID_A3d`). `esBasePlugin.cpp:23` `#define INITGUID` makes the following headers define them; under clang
   `guiddef.h` was already read through `borland_compat.h`, so `DEFINE_GUID` stayed the declaring form. Fix: under
   `#ifdef __clang__` the line also `#include <initguid.h>` (which re-reads the DEFINE_GUID part of guiddef.h), `#line 24`
   after `#endif` (made with `port/guard.py`). MinGW defines them `selectany`; Borland as plain data in this module.
3. **GFXSubSurface vtable** (4 undefined: `_lock`, `_unlock`, `drawSurface`, `getRGBFormat`). `g_sub.h` declares them and a
   constructor and `create()`; none of the six is defined anywhere, so no object of the class can exist. Borland (`-V`,
   smart vtables) emitted the vtable only where a constructor uses it: never. clang emits it with the key function
   (`_setPalette`, in g_sub.cpp). **This is the one place where the clang link has definitions 1.004 lacks:**
   `port/compat/port_dead_vtable.cpp` defines the four with an `AssertISV(0, ...)` body each (unreachable; if ever reached,
   it stops with a message instead of running anything).
4. Duplicate symbols: none (lld reports every duplicate as an error; 0 errors).
5. 68 lld warnings `LNK4217 locally defined symbol imported` (`gOGLDev.cpp`, `gOGLFn.cpp`, ... reach `glXxx`/`wglXxx`
   through `__imp_`, `glLoader.cpp` defines them): lld points the `__imp_` slot at the local definition, so the calls go to
   glLoader.cpp's functions, as in 1.004 [I: from the lld documentation of LNK4217; not run].

All three src/ edits are Borland-checked: `ssm --build 1004` scan 16694 MATCH 0 DIFF, link 0 unresolved, image
`file: identical (3615232 bytes, sha256 59f6d94e...)`.

## The exe beside the stock 1.004 exe [M, llvm-readobj]

| | stock `Starsiege_1004_ssp.exe` | clang |
|---|---|---|
| ImageBase | 0x400000 | 0x400000 |
| Subsystem | GUI 4.0, OS version 1.0 | GUI 4.0, OS version 1.0 |
| Stack reserve / commit | 1048576 / 8192 | 1048576 / 8192 |
| Heap reserve / commit | 1048576 / 4096 | 1048576 / 4096 |
| DllCharacteristics | 0x0 | 0x0 (`--disable-dynamicbase --disable-nxcompat -Xlink=-tsaware:no`) |
| File Characteristics | 0x818E | 0x102 (lld writes no BYTES_REVERSED / LINE_NUMS / LOCAL_SYMS flags; neither is large-address-aware) |
| Exports | 8 | the same 8 names, same spelling (`@__lockDebuggerData$qv`, `@__unlockDebuggerData$qv`, `__DebuggerHookData`, `__GetExceptDLLinfo`, `___CPPdebugHook`, `_m_Point3F_len`, `_m_Point3F_lenf`, `_m_Point3F_normalizef`) |
| Imports | ADVAPI32 KERNEL32 WSOCK32 COMCTL32 COMDLG32 GDI32 SHELL32 USER32 WINMM DSOUND OLE32 | the same 11, plus 12 `api-ms-win-crt-*` (ucrt: part of Windows 10+, a Microsoft redistributable before; no toolchain DLL: no libc++.dll, libunwind.dll or libgcc) |
| Size | 3,615,232 | 5,299,200 |

The five Borland exports: `port/compat/port_exports.c` defines them (zero data, functions that do nothing / return 0); only a
Borland debugger reads them, nothing in the tree calls them. The three `_m_Point3F_*` are the rbml asm functions themselves.

## Resources [M, `python3 -I port/rsrc_cmp.py STOCK CLANG`]

31 stock, 31 clang: the same types, names and languages; **22 equal byte for byte, 9 DIALOGs differ**. Rewrites made on the copy
of each script (`build.py rc_compile`): `\` -> `/` in `#include` lines; `#include <windows.h>` added to ted.rc (brcc32 knew
WS_EX_*/DS_* without it); `MENU MainMenu` in a DIALOG quoted (`"MainMenu"`, the case brcc32 kept); a GROUPBOX without a style
gets `BS_GROUPBOX | WS_TABSTOP` (brcc32's default; llvm-rc's lacks WS_TABSTOP).
The 9 left (BWABOUTBOX, EDITRULEBOX, IDD_ABOUTTED, IDD_EDIT2BOX, IDD_EDITBOX, IDD_LISTBOX, IDD_MULTIBOX,
IDD_TEDDISPLAYOPTIONS, LANDSCAPEBOX; editor and tool dialogs): brcc32 writes the predefined class of a `CONTROL` statement
(`"BUTTON"`, `"EDIT"`, `"STATIC"`, `"LISTBOX"`) as the ordinal `FFFF 0080..0083`, llvm-rc writes the name as text and refuses a
number there. Windows creates the same control from either form [I]. A fix would rewrite the DIALOG templates in the .res
after windres (not done).

## Not done / open

- 68 `LNK4217` warnings (item 5 above) remain in the link log.
- `port_matherr_report` (borland_float) is still NULL: 1.004 shows a message box for math errors, the clang exe stays silent (FLOAT_RTL.md).
- The 9 dialog class-name encodings above.
