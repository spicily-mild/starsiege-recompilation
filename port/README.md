# port/ - the Clang port of Starsiege 1.004

This folder is this project's own work: it builds the Starsiege 1.004 source of this repository with Clang (llvm-mingw,
target `i686-w64-mingw32`) into a Windows executable that aims to behave as the 1.004 game does. The source itself started
as that of [starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation), a separate project
([what comes from where](../README.md#where-this-comes-from)); "upstream" in the scripts here means that project's commit
`ac373bc`. Its aim, the same bytes as the 1999 exe from Borland C++ 5.02, is used here as a check:
on `main`, `src/` still builds byte-identical to `Starsiege_1004_ssp.exe` with that compiler, so every change made for
Clang is either neutral for Borland or inside `#ifdef __clang__ ... #else <original> #endif`. On this branch, `stable`, the
repairs come on top and the bytes are no longer the same.

The Clang exe is a different binary: other addresses, other code generation, a different C runtime (MinGW + ucrt, with
the Borland pieces the game relies on rebuilt in `compat/`). It is meant to read the data, saves and configuration of a
stock 1.004 install and to talk to stock 1.004 servers and clients. The known differences are listed at the end.

## Requirements

- **Clang:** llvm-mingw 20261202 (ucrt, Linux x86_64 host; clang 23.1.7), its `i686-w64-mingw32-*` tools. Other recent
  llvm-mingw releases may work but are not tested.
- **Python 3** (3.12 used; standard library only).
- **Prebuilt assembly code, not included here:** the six Darkstar libraries in `.tools/darkstar/` (`python3
  scripts/fetch_libs.py` downloads them and checks their hashes) and, from the starsiege-decompilation repository at commit
  `ac373bc` (the top-level README has the commands), three objects,
  `src/engine/Core/obj/rbobj/types.obj`, `src/engine/Ml/obj/rbobj/m_trig.obj` and
  `src/engine/Terrain/obj/rbobj/mipBlit.obj`. The Clang link converts their code (OMF to COFF, bytes unchanged,
  `omf2coff.py`).
- **Only for the Borland proof and the runtime tests:** Borland C++ 5.02 and Turbo Assembler 5.2 under wine (see "Setup" in
  [starsiege-decompilation's README](https://github.com/leechristensen/starsiege-decompilation/blob/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be/README.md)), wine (9.0 used).
- **To run the game:** your own Starsiege 1.004 install. No game files, executables or compilers are in this repository.

## Paths

Nothing here assumes a location outside the repository. Set these when the defaults do not fit:

| variable | used by | what | default |
|---|---|---|---|
| `STARSIEGE_CLANG_CXX` (`--cxx`) | `build.py`, `pp.py` | llvm-mingw's `i686-w64-mingw32-clang++` | the one on `PATH` |
| `STARSIEGE_CLANG_OUT` (`--out`) | `build.py`, `gate.sh` | build output folder | `build/clang` |
| `STARSIEGE_ASMBASE` (`--asmbase`) | `build.py link` | a folder holding `.tools/darkstar/*.lib` and the three `src/**/rbobj/*.obj` | the repository |
| `LLVM` | `compat/tests/` | llvm-mingw's `bin` folder | the folder of `i686-w64-mingw32-clang` on `PATH` |
| `BCC32` | `compat/tests/` | a command that runs Borland's `bcc32.exe` (a wine wrapper) | `bcc32` |
| `WINEPREFIX` | `compat/tests/` | the wine prefix Borland runs in | wine's default |
| `UPSTREAM_REF`, `BORLAND_TREE` | `gate.sh` | see `gate.sh`; set `UPSTREAM_REF=a8d22f2` (below) | `ac373bc`, unset |

## Build

```
export PATH=/path/to/llvm-mingw/bin:$PATH
python3 -I port/build.py objs     # the 537 C/C++ modules of builds/1004/link.order to COFF objects (parallel)
python3 -I port/build.py link     # compat objects, the asm objects, the resources, then the exe
```
The result is `build/clang/out/Starsiege_1004_clang.exe` with its map. Copy it into a Starsiege 1.004 install folder
and run it from there. Logs: `build/clang/logs/<mode>/` (one per file, and a `summary.txt`).

Other commands: `build.py check [FILES...]` (`-fsyntax-only` over all modules or the given ones; FILES are paths
relative to `src/`, any case, or a substring such as `engine/Ml/`), `build.py list`; options `--jobs N`, `--warn`.
`pp.py FILE [clang args]` runs one module with the port's flags (e.g. `-E`).

## The Borland proof

This holds on `main`, not on `stable`. The source, built with Borland C++ 5.02, is byte-identical to Starsiege 1.004 (SSP), the community's edit
of Dynamix's exe. The check uses `ssm`, starsiege-decompilation's tool. Set it up as
[that project's README](https://github.com/leechristensen/starsiege-decompilation/blob/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be/README.md)
describes (the original executables in `reference/exe/`, the three rbobj objects, `.tools/darkstar/`,
a config with your Borland and wine paths named by `SSM_CONFIG`), then:
```
bin/ssm --build 1004 scan
bin/ssm --build 1004 link
bin/ssm --build 1004 image      # last line: file: identical
```

## Tests

- `sh port/compat/tests/run_<name>_test.sh OUTDIR`: each builds a small program with Borland and with Clang plus the
  compat runtime, runs both under wine and compares the output (bit-fields, the RTL stand-ins, the x87 control word,
  findfirst, for-scope, fscanf, the heap, the math error box, RTTI names, the guarded block). Last line `IDENTICAL` or
  `AS EXPECTED`.
- `python3 -I port/compat/tests/float_gate.py OUTDIR --n 100000`: the math functions of the compat runtime against
  Borland's on random and edge inputs.
- `python3 -I port/test_omf2coff.py`: the OMF to COFF converter.
- `sh port/gate.sh OUTDIR`: all of the above plus the line rule and (with `BORLAND_TREE`) the Borland proof in one run.

## The rule for every source edit

The Borland build must stay byte-identical to 1.004. An edit is either neutral for Borland (`typename`, `this->`, a
cast, a comment) or guarded `#ifdef __clang__ ... #else original #endif`. Line numbers outside a guarded block must not
move (`AssertFatal` and friends expand `__LINE__`): `guard.py` and `lnedit.py` make line-neutral blocks, `linecheck.py
REF FILES` checks the rule against starsiege-decompilation's source, `linefix.py` repairs it. As REF give
`a8d22f2`, the first commit of branch `d3d5`: it holds the same source as `ac373bc`, which git cannot fetch into this
repository (its hashes are SHA-256). Files keep latin-1 and their own line endings. The port does not change what the game does and fixes no game bug.
On the `stable` branch the fixes listed in `notes/STABILITY_FIXES.md` are the one exception: they change both builds,
so there the Borland build is no longer byte-identical to 1.004 (`main` keeps the rule).

`__BORLANDC__` is renamed `SS_BORLANDC` throughout `src/` (clang cannot define the former, and the MinGW headers test
it); `SS_BORLANDC=0x520` is defined in `ssm.json`'s flags for Borland and by `build.py` for Clang, so both compilers
take the Borland branches.

## Flags (build.py)

- Language: `-std=gnu++98 -fno-gnu-keywords -fno-operator-names -fno-exceptions -fms-extensions
  -fdelayed-template-parsing -Wno-address-of-temporary -fpack-struct=4` (Borland `-a4`, `notes/packing.md`).
- Defines: `-DBORLAND -DSTRICT -DEXPORT= -DWIN32 -DSS_BORLANDC=0x520 -DSTARSIEGE_VERSION=1004`.
- Code generation: `-O2 -march=pentium -mno-sse` (x87 only, as Borland `-5 -ff`), `-fno-strict-aliasing -fwrapv
  -fno-delete-null-pointer-checks -fcheck-new -ffp-contract=off -frtti -fno-threadsafe-statics
  -ftrivial-auto-var-init=zero`.
- `compat/borland_compat.h` is force-included into every module (Borland RTL names, `min`/`max`, the system headers at
  packing 8, layout asserts). `#include` names keep their mixed case: `build.py` writes a case-insensitive clang VFS
  overlay of `src/`, `compat/` and the MinGW headers instead of renaming files.
- The link (`notes/LINK.md`): objects in the reverse of `link.order`, so that MinGW runs the static constructors in
  Borland's order; the stock exe's header values (subsystem 4.0, stack and heap sizes, base 0x400000, no ASLR or NX).

## What is here

| path | what |
|---|---|
| `build.py`, `pp.py` | the Clang driver; one module with the port's flags |
| `gate.sh` | every check in one run |
| `guard.py`, `lnedit.py`, `linecheck.py`, `linefix.py` | line-neutral guarded edits and the line rule |
| `omf2coff.py`, `test_omf2coff.py`, `test/mathtest.c` | converts the Borland OMF objects and library members the link needs |
| `rsrc_cmp.py` | compares the resources of two PE files |
| `ctor_order.py` | the static-constructor order of the linked exe against `link.order` |
| `layout_compare.py`, `layout_asserts_gen.py` | class layouts of the Borland build against the Clang build; writes `compat/layout_asserts.cpp` |
| `starsiege.def` | the exports of the stock exe |
| `compat/` | the Borland runtime pieces (`borland_rtl.c`, `borland_float.c`), header stand-ins, layout asserts, tests |
| `notes/` | why each kind of change was made |

Notes: `SOURCE_EDITS.md` (the edits that make the tree compile), `RUNTIME_FIXES.md` and `RUNTIME_DIFFERENCES.md` (what
runs differently and how it was fixed), `FLOAT_RTL.md` (x87 and the math runtime), `UNINIT.md` and
`SILENT_DIFFERENCES.md` (uninitialised reads, argument order and other silent differences), `ARGORDER.md`, `LAYOUT.md`
and `packing.md` (structure layout), `LINK.md`, `OMF2COFF.md`, `fixes_14files.md`, and `cockpit_fault.md` and
`join_drop.md` (two client faults and their fixes).

## Known differences from 1.004

[M] measured, [I] inferred from the code.

- **The exe:** other addresses and size (about 5.3 MB), more ucrt imports, dummy Borland debugger exports, editor
  dialogs that name their control classes as text. mem.dll and any patch that relies on 1.004 addresses do not work with
  it; the in-exe `Memory` allocator answers every call [M].
- **x87 control word:** 1.004's `__ftol` sets 0x0F7F (chop) at every float-to-int conversion; Clang converts inline. The
  port sets 0x0F7F at start, once per frame, after the renderer's device calls, and after the pow/exp sites that 1.004
  follows with a conversion. In a few functions (gOGLFn.cpp `HazeTriCache::flushCache`, `DrawPoint`, `DrawLine2d`,
  `DrawRect_f`, `SetFillColorI`; LS_Fill `fillNormal`, LS_Fltr `smooth`, `shaveArea`, LS_Math `LandScape::exp`,
  `normalProbability`) 1.004 stays in round-to-nearest after a pow until its next `__ftol` in a caller; the port reloads
  0x0F7F at the function's end, so it chops in that stretch where 1.004 rounds [M]. Static constructors run under
  MinGW's 0x037F (1.004: 0x1332, same rounding). Worker threads keep Windows' start word in both builds until their
  first conversion. After the software renderer's `fninit` the port chops again at the next frame, 1.004 at the next
  conversion (Software device only).
- **x87 code generation** (`notes/FLOAT_RTL.md`): Borland keeps 80-bit temporaries and multiplies by an 80-bit
  reciprocal for a division by a constant; Clang rounds on a store and divides. Last-bit differences are possible
  anywhere [I; one site M].
- **Math error box:** the same text, title and flags as Borland's `_ErrorMessage` [M], shown in every process as 1.004
  does. Borland's `_messagefile` branch is left out (unused in 1.004). **Branch `stable`: removed on purpose, in both
  builds** (a client with many AI froze on a modal "acos: DOMAIN error" box): `port_start_1004` points `port_matherr_log`
  (borland_float.c) at the game's rate-limited console logger `ssMathErrLog` (console.cpp) and leaves
  `port_matherr_report` NULL; the Borland build defines its own `_matherr`/`_matherrl` (console.cpp) with the same
  filter. Results and errno are unchanged [M: `run_matherr_test.sh`]; `port_error_message` stays and `float_gate.py`
  still compares it.
- **Stack reserve (branch `stable`):** 32 MB instead of 1.004's 1 MB (`build.py`; `ssm/link.py` for Borland): the
  script call-depth limit needs it. Only address space is reserved.
- **Uninitialised locals** (`notes/UNINIT.md`, `notes/SILENT_DIFFERENCES.md`): Clang reads 0 where 1.004 reads a
  leftover. Sites where it mattered were edited to 1.004's value; 11 rare cases are recorded, not edited (an unknown
  squad formation name, an odd `$Tell::Type`, an empty terrain mip area, HUD team masks outside 0/1/2/4/8 and more); a
  few saved files get zero padding where 1.004 wrote stack leftovers [I].
- **Argument order** (`notes/ARGORDER.md`, `notes/SILENT_DIFFERENCES.md`): Clang evaluates call arguments left to
  right; Borland does so only in part. The calls with two side-effecting arguments were read; none was found to interact.
- **Guarded block:** `ssCpuPreferences.cpp`'s `__try/__except` is a vectored handler plus `longjmp` that takes only
  error-severity exception codes [M]; unlike Borland's frame handler it runs before inner frames.
- **C runtime:** ucrt with a no-op invalid-parameter handler (a bad argument returns an error instead of ending the
  process) [I]; ucrt's `modf` differs from Borland's for negative integral values, -0, -inf and NaN, and is not called
  by `src/` [M].
- **Entry:** through MinGW's `WinMain` start-up, with 1.004's `nCmdShow` constant; unusual command lines may be split
  differently.
- **Tested so far:** a headless dedicated server prints the same console log as stock 1.004; the client reaches the
  menus, joins a stock 1.004 server and spawns. Not compared in full: AI behaviour over long runs, sound.
