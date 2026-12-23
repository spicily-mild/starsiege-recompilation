# starsiege-recompilation, branch `d3d5`

**This is Starsiege 1.004 almost entirely as it was, with one thing added: Direct3D 5 drawing.** No other feature, fix or
balance change, and nothing of the Clang port.

**It is made for `Starsiege_4GB.exe` of the SSPDEV 26-29 community install** (Dynamix's 1.004 with the 4 GB flag; 3,615,232 bytes,
sha256 `e1bf97e4e6d2a7645b81f6d634e921d2c3e94a9c3f72101f5622fa5424c26288`). The tool refuses any other exe.

**Every place where the original code is changed.** 53 bytes in all, and one added section, `.d3d5`:

| Where | Bytes | What | Why |
|---|---|---|---|
| file header | 23 | sections, sizes, checksum | Windows must load the new section |
| `645394`, `6453BC`, `6453D0`, `64542C` | 20 | the four device manager functions | jumps to copies that know Direct3D |
| `53E5B1`, `53E5B6` | 2 | the options screen | lists Direct3D as a full-screen device |
| `6B41CC` | 6 | the lens flare | full reach on wide Direct3D pictures; other renderers as before |
| `8A0A63`, `8A0A69` | 2 | two relocation entries | switched off, because they lie under two of the jumps |

- **[d3d5/README.md](d3d5/README.md)** has the build steps, the settings, what does not work, and commands with which you can check
  every step against public sources yourself.
- **Whose work this stands on:** Dynamix, who made the game and wrote and shelved this Direct3D device;
  [leechristensen/starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation) (tag `v1.004`, commit
  `ac373bc`), whose source tree this is, with its README below, unchanged;
  [AltimorTASDK/TribesRebirth](https://github.com/AltimorTASDK/TribesRebirth), where the device files come from; and the Starsiege
  Players / SSPDEV community for the 4 GB exe.
- **The Clang port is elsewhere:** branches [main](https://github.com/spicily-mild/starsiege-recompilation/tree/main) and
  [stable](https://github.com/spicily-mild/starsiege-recompilation/tree/stable). This branch is built with Borland C++ 5.02 only.
- No game files, executables, prebuilt objects or compilers are included. The README below mentions `reference/exe/` and prebuilt
  objects: they are in the upstream repository.

---

# starsiege-decompilation

A byte-for-byte reimplementation of `Starsiege.exe` (Dynamix, 1999; Borland C++ 5.02) in C++, and
`ssm`, the tool that says in about a second whether a compiled function is the original's.

- `PROCESS.md`: how the work is done and why it is built this way.
- `AGENTS.md`: the brief for someone writing game code (the `src/` loop).
- `HANDOFF.md`: current state, what is verified, what is open, where to go next.
- `reference/COMMANDS.md`: every `ssm` command and option.
- `reference/LINK.md`: how the link and the image check work, and the linker's rules behind them.

## Status

Every released `Starsiege.exe` is in `reference/exe/` (`reference/exe/README.md` says where each
came from). As of 2026-12-15:

| version | executable | status |
|---|---|---|
| 1.003, Starsiege Players' edit (the target) | `Starsiege_1003_ssp.exe` | **identical**, byte for byte: 16,531 of 16,531 functions match; CI checks it |
| 1.003, Dynamix | `Starsiege_1003_dynamix.exe` | **identical**, byte for byte: the same source with `-DSTARSIEGE_DYNAMIX`; CI checks it |
| 1.004, Starsiege Players' edit | `Starsiege_1004_ssp.exe` | **identical**, byte for byte: the same source with `-DSTARSIEGE_VERSION=1004` (`bin/ssm --build 1004`), 16,694 of 16,694 functions match; CI checks it |
| 1.004, Dynamix | `Starsiege_1004_dynamix.exe` | **identical**, byte for byte: that build with `-DSTARSIEGE_DYNAMIX`; CI checks it |
| 1.002, Dynamix | `Starsiege_1002_dynamix.exe` | not started |
| 1.000, Dynamix (retail) | `Starsiege_1000_dynamix.exe` | not started |

## Quick start

With Docker, one command builds the game and checks it is the original:

    docker build --output out .

`out/xrBStarsiege.exe` is the result. The build fails if it differs from the original by one byte.
`--build-arg VERSION=1004` builds 1.004 instead, `--build-arg VARIANT=dynamix` Dynamix's own release.

Without Docker, on Debian 12:

    sudo dpkg --add-architecture i386 && sudo apt-get update
    sudo apt-get install wine wine32:i386 binutils python3
    git clone https://github.com/leechristensen/tribes-build-image ../tools
    WINEPREFIX=~/.wine-ssm WINEARCH=win32 wineboot -i

Write a config with those paths and point ssm at it:

    python3 scripts/ssm_config.py ssp --bc ../tools/BC5 --wine-template ~/.wine-ssm
    export SSM_CONFIG=$PWD/ssm.ssp.json

Then:

    bin/ssm scan     # compile and compare every function; ends "0 open"
    bin/ssm link     # link the executable
    bin/ssm image    # compare it with the original; ends "file: identical"

The same three with `bin/ssm --build 1004` build and check 1.004 ("The 1.004 build" below). "Setup"
below has the details.

## Setup

Two ways: a container that has everything, or the same steps by hand on Linux.

**In a container.** The `Dockerfile` installs wine and binutils on Debian 12, fetches Borland C++
5.02 and Turbo Assembler 5.2, checks their hashes, makes the wine prefix and writes its own config
(`ssm.docker.json`, found through `SSM_CONFIG`):

    docker build --output out .                  # build, link, and fail unless the result is the original
    docker build --target tools -t ssm-tools .   # or only the environment, for the other commands:
    docker run --rm -it -v "$PWD":/src ssm-tools # then, inside: ssm-config, then bin/ssm scan ...

`--build-arg VARIANT=dynamix` (or `ssm-config dynamix`) targets Dynamix's own release instead
(`reference/exe/README.md`), `--build-arg VERSION=1004` (inside: `bin/ssm --build 1004 ...`) 1.004.

**By hand** (Debian 12, as the container; other distributions: the same packages by their names):

1. The packages: wine with its 32-bit half, binutils and Python 3.

       sudo dpkg --add-architecture i386
       sudo apt-get update
       sudo apt-get install wine wine32:i386 binutils python3

2. The Borland tools. [tribes-build-image](https://github.com/leechristensen/tribes-build-image)
   has Borland C++ 5.02 (`BC5/`) and Turbo Assembler 5.2 (`TASM/`) side by side; the container uses
   commit `ac1b3e66`. Check them against "The build tools' hashes" below before anything else: the
   bytes come out the original's only with those exact files.

       git clone https://github.com/leechristensen/tribes-build-image <tools>
       git -C <tools> checkout ac1b3e664d3461c836f0073d769b9a21376c2c1a

3. A wine prefix for ssm to copy from (`wine_template`). ssm never runs in it or writes to it: each
   compile worker gets its own prefix built from its registry files and `drive_c`.

       WINEPREFIX=<wine-prefix> WINEARCH=win32 WINEDLLOVERRIDES=mscoree,mshtml= wineboot -i
       WINEPREFIX=<wine-prefix> wineserver -w

4. The config. `ssm.json` ships with `/path/to/...` placeholders; `scripts/ssm_config.py` writes a
   copy with your paths beside it (`ssm.ssp.json`, ignored by git), as CI and the container do:

       python3 scripts/ssm_config.py ssp --bc <tools>/BC5 --wine-template <wine-prefix>
       export SSM_CONFIG=$PWD/ssm.ssp.json

   `dynamix` instead of `ssp` targets Dynamix's own releases; either config serves 1.003 and, with
   `--build 1004`, 1.004. `tasm` defaults to `TASM` beside `bc`,
   which is where tribes-build-image has it. Or edit `ssm.json` itself: `bc`, `wine_template` and
   the two `libs` entries under `/path/to/BC5` (`exe` already names the target in `reference/exe/`;
   relative paths are taken from the config's directory), then run `python3 scripts/fetch_libs.py`
   for the engine libraries (`ssm_config.py` does that itself). `kuna` is optional (`--flow` only;
   "kuna" below): add it to either.

5. Check: `python3 reference/exe/verify.py` (the original executables' hashes), then the three
   commands below. A first `bin/ssm scan` that ends `0 open` says the tools are right.

**The scratch directory.** ssm keeps its working files in `/dev/shm/ssm-<uid>/<checkout>`, a RAM
disk, unless the config sets `work` (another build's are beside it: `<checkout>-1004`, `<work>-1004`). Each compile worker has a private wine prefix there with a
wineserver that stays up between compiles (it exits ten minutes after the last; `bin/ssm stop` ends it
at once), so starting bcc32 costs tens of milliseconds and a scan's hundreds of compiles run in
parallel. The prefixes must be private: bcc32 fails silently when two compiles share
one. The object cache, precompiled headers and the link's output sit beside them. One directory per
checkout keeps worktrees apart (a new worktree starts from a copy of the main checkout's objects).
Expect 0.5 to 2 GB per checkout; all of it is rebuilt when deleted. Where `/dev/shm` is small (64 MB
in a container by default) set `work` to a directory on disk: it works, more slowly.

## Build, link and check the image

Three commands, run from the repository's root, take the sources to a `Starsiege.exe` and say whether
it is the original. There is no makefile: `ssm` drives the compiler and the linker.

**0. Once: set up the machine** ("Setup" below). Borland C++ 5.02, Turbo Assembler 5.2, wine,
binutils' `objdump` and Python 3, and `ssm.json` pointing at them and at the original executable
(`reference/exe/Starsiege_1003_ssp.exe`). Nothing is installed and nothing outside the repository is
written to; the tool's scratch is `/dev/shm/ssm-<uid>/<checkout>`, in RAM, and may be deleted at any
time ("The scratch directory" below).

**1. Build and verify: `bin/ssm scan`.** Compiles every `.cpp` under `src/` with bcc32 (only the files
that changed since the last run), compares every function with the original's bytes and writes the
result to `state/`. About a minute the first time, 30 to 40 seconds after that. It should end:

    functions: 16531 MATCH  0 REF  0 DIFF  0 LOST  0 EXTRA  (0 open)
    ...
    .text: 2908160 of 2908160 bytes are ours (100.00%): ...

Anything other than `0 open` is listed by `bin/ssm next`; a file that fails to compile is named with
bcc32's message. To check without writing `state/` (after editing, before a commit): `bin/ssm scan
--check`, which ends `since last scan: +0 addresses matched, -0 regressed`.

**2. Link: `bin/ssm link`.** Links the objects the scan built (and the assembly sources, the prebuilt
libraries and the resources) with ilink32, about 12 seconds. The lines to read:

    link: 563 objects (...); ilink32 exit 0; PE written: /dev/shm/ssm-<uid>/<checkout>/link/xrBStarsiege.exe
    stamp: 293 fields, 40063 bytes set to the original's (41 time stamp, 252 uninitialised); ...
    unresolved externals: 0
    duplicate publics: 0 symbols in 0 groups of modules
    staged order: held (the map's .text follows link.order)

The executable is `xrBStarsiege.exe` in the directory the `PE written:` line names, with `Starsiege.map`
and `ilink32.log` beside it; `--out DIR` puts them in a directory of your choice. The name is the
original's internal module name; copy it as `Starsiege.exe` to use it. After the link the time stamps
and the bytes ilink32 leaves uninitialised are set to the original's values (`stamp:`; `reference/LINK.md`, "The stamp",
says which and why this hides nothing). `bin/ssm link --no-stamp` leaves the file as ilink32
wrote it: the same program, 6,537 bytes different from the original, all inside those fields.

**3. Check the image: `bin/ssm image`.** Compares the executable just linked with the original, every
header field and every byte, about 45 seconds. The last line is the verdict:

    file: identical (3545600 bytes, sha256 7dde1c9cfbdd71839d2b2fdd689b93c01fd8b1ce988c11a837f71ed33a6c185b)

When it is not identical, that line gives the differing bytes per section and the lines above it say
where they come from (a module off its address, a function of another size). `bin/ssm image EXE`
checks any other linked file, a `--no-stamp` one for instance. To see it without trusting the tool:

    BUILT=/dev/shm/ssm-<uid>/<checkout>/link/xrBStarsiege.exe      # the path from your `PE written:` line
    cmp $BUILT reference/exe/Starsiege_1003_ssp.exe && echo same
    sha256sum $BUILT                                            # 7dde1c9c...c185b

**Then, if you like.** `PYTHONPATH=. python3 scripts/test_link.py` checks what the link must keep
(imports, resources, two links giving the same bytes, a `--no-stamp` link differing only inside the
stamped fields). `scripts/run_exe.py setup`, `images`, `run`, `compare` start the built executable
and the original under wine in a private copy of the game, through the same scripted scenario, and
compare what they print and draw (`scripts/run_exe.py --help`). The tool keeps a wineserver per compile
worker for speed; each exits on its own ten minutes after its last compile, and `bin/ssm stop` stops
them at once.

After changing a source file the same three steps apply; `bin/ssm tu FILE` gives one file's verdicts
in a second while you work.

## The 1.004 build

The same tree builds 1.004 (Aug 13 1999) byte for byte as well: Starsiege Players' edit of it,
`reference/exe/Starsiege_1004_ssp.exe` (sha256 `59f6d94e...2e37`, 3,615,232 bytes). Every command
takes `--build 1004` first (or `SSM_BUILD=1004` in the environment); the build compiles with
`-DSTARSIEGE_VERSION=1004`, and what the studio changed between the releases is written under `#if
STARSIEGE_VERSION >= 1004` (`rounds/build-1004.md`). Its state is `builds/1004/state/`, its link
order `builds/1004/link.order`, its scratch its own:

    bin/ssm --build 1004 scan --check      # functions: 16694 MATCH  0 REF  0 DIFF  0 LOST  0 EXTRA  (0 open)
    bin/ssm --build 1004 link
    bin/ssm --build 1004 image             # file: identical (3615232 bytes, sha256 59f6d94e38d3e8a98598bea2714aec06127aa253635613d1001dcd18a69b2e37)

Without `--build` every command is the 1.003 build's, as above. A change must leave both as they are.
Dynamix's own 1.004 (`Starsiege_1004_dynamix.exe`, sha256 `a77e83e2...52c1`) comes out byte for byte
from the `dynamix` config (`scripts/ssm_config.py dynamix`), as its 1.003 does: each config names
the variant's original of every release.

## Commands

    bin/ssm scan                       # build everything, verify, write state/  (~60 s cold, ~25 s warm)
    bin/ssm scan --check               # the same without writing state/
    bin/ssm next -n 20                 # what is open
    bin/ssm tu FILE                    # one file: verdict per function  (~1 s)
    bin/ssm diff FILE NAME             # original vs ours, by instruction
    bin/ssm target 0xVA [bytes]        # the original's code at an address
    bin/ssm data 0xVA [bytes]          # the original's data at an address
    bin/ssm link [--out DIR]           # link the executable  (~12 s)
    bin/ssm image [EXE]                # the linked executable beside the original, every byte  (~45 s)
    bin/ssm stop                       # stop the background wineservers
    bin/ssm --build 1004 CMD ...       # any command against the 1.004 build

`reference/COMMANDS.md` lists every command and option (`try`, `live`, `alloc`, `similar`, `outline`,
`move`, `sweep`, ...).

## What it needs

The original executable is in this repository (`reference/exe/`, with every other released
version); the rest is not ("Setup" above says where to get it). Paths are set in `ssm.json`, which
names that executable and ships with `/path/to/...` placeholders for the rest: replace them with yours. The documents write locations outside the repository as
placeholders too: `<game>` is the directory of an installed copy of the game (`Starsiege.exe`,
`TexTable.exe`; `scripts/run_exe.py` runs the built executable in a copy of it), `<bc5>` and `<tasm>` Borland C++ 5.02's and Turbo Assembler's directories,
`<wine-prefix>` the wine prefix, `<kuna>` a checkout of [kuna](https://github.com/leechristensen/kuna)
(below), `<tribes>` the source of the studio's
next game (`darkstar/`, `program/code/`), `<starsiege-rebuild>` the earlier attempt's checkout (its
`tools/` has the Ghidra and tag helpers), `<ghidra-project>` the Ghidra project, `<borland-reborn>`
the Borland code generator's source, and `<borlandunmangler>` a checkout of
[borlandunmangler](https://github.com/leechristensen/borlandunmangler), the Borland name unmangler
(reference only: ssm does not run it; kuna's build pulls it in).

| what | `ssm.json` key | where |
|---|---|---|
| the original executable (sha256 `7dde1c9c...c185b`, 3,545,600 bytes) | `exe` | `reference/exe/Starsiege_1003_ssp.exe` |
| Borland C++ 5.02 (`BIN/bcc32.exe`, `LIB/cw32mt.lib`, `INCLUDE/`) | `bc` | `<bc5>`: tribes-build-image's `BC5/` |
| an initialised wine prefix to copy registry files from (read only) | `wine_template` | `<wine-prefix>` |
| Turbo Assembler 5.2 (`BIN/TASM32.EXE`), for `ssm link` only | `tasm` (default: `TASM` beside `bc`) | `<tasm>`: tribes-build-image's `TASM/` |
| wine, `objdump` (binutils), Python 3 (standard library only) | - | wine 8.0, binutils 2.40, Python 3.12 |
| six prebuilt Darkstar engine libraries (`rbgfx.lib`, `rbgfxio.lib`, `rbml.lib`, `rbterr.lib`, `rbts3.lib`, `rbCommon.lib`), compiled from [TribesRebirth](https://github.com/leechristensen/TribesRebirth)'s `darkstar/` and published there ([darkstar-libs-v1](https://github.com/leechristensen/TribesRebirth/releases/tag/darkstar-libs-v1)) | `libs` | `.tools/darkstar/`: `scripts/fetch_libs.py` downloads them and checks their hashes |
| [kuna](https://github.com/leechristensen/kuna) (`kuna signatures`, branch `borland-const-pools`), for `--flow` only | `kuna` | `<kuna>/decompiler/target/release/kuna` |

**kuna.** Only `--flow` (`ssm diff --flow`, `ssm next --flow`, `ssm similar --by flow`) needs it; ssm
runs it itself, so nothing else calls it, and without the `kuna` key those commands say so and the rest
works. Build it from source on the `borland-const-pools` branch: kuna's release binaries and install
script are upstream's, which has no `kuna signatures` and no Borland prototypes. It needs a Rust
toolchain and fetches [borlandunmangler](https://github.com/leechristensen/borlandunmangler) (pinned
in `decompiler/crates/kuna-cli/Cargo.toml`):

    git clone -b borland-const-pools https://github.com/leechristensen/kuna <kuna>
    cd <kuna>
    make                                   # the binaries and the SLEIGH specs
    cd decompiler && cargo build --release -p kuna-cli --features embed-specs

then set `kuna` in `ssm.json` to `<kuna>/decompiler/target/release/kuna`.

`ghidra_functions.txt` (the original's function starts, `functions` in `ssm.json`) is in the
repository; without it `scan` still works and marks fewer functions `EXTRA`.

**The build tools' hashes.** The result is byte-exact only with these exact tools, so check yours
first. These are the files the build runs or links, with their SHA-256 (measured 2026-12-10). Under the `bc` directory (the tree is mapped into the wine prefix as `C:\BC5`):

    69c0ac63d34cdf9c73566d81e92189c68ca17923bd890197c8a80bdd7b6f197f  BIN/bcc32.exe       the compiler (700,416 bytes)
    bc21abbfcba3a2e40986eded1d838a399faa34341c9db2ec59d118f27c2a67fb  BIN/cpp32.exe       its preprocessor (`ssm data --why` only)
    9b0556fc500618edb3cf8c5d5358211195556b5d0219d3579df9548631d42216  BIN/BCC32.CFG       two lines: -IC:\BC5\INCLUDE, -LC:\BC5\LIB
    d4e397072feca8db7cd90fd4179452b01925f7c224f97ffdbb889cda1e20511f  BIN/ilink32.exe     the linker (233,472 bytes)
    71647c96fd462206239267a843f714cb3053dae3133ec3c8ca99c9c7565c7680  BIN/rlink32.dll     the linker's resource binder
    f6fadbb160018e07c2e1d8a42b2f9976dc37e775cbe16ed29d81cb64ec8fc940  BIN/brcc32.exe      the resource compiler
    0314cede0e92ff87461f6212a975f344750846252900788ed729a0aeec71feae  BIN/rw32core.dll    brcc32 loads it
    bbd45df30531b0ca0d43f6123dbe2f44b6e1f84e8b6295eb9717da9a76a48304  BIN/cw3220mt.dll    brcc32 loads it
    92db24c843f09bc02dd9b5dce2be7798393088ba2cb16ee4a40fdf648c3681fc  LIB/c0w32.obj       the startup object, linked first
    52e8e79adb7076d5a740225b2fc1ac947102556705c56ab94104248527404a8b  LIB/cw32mt.lib      the runtime library
    4450063685ac8df621cb913cecc9ebed1f12fc33d68a490ba3c92cfdadaa61ff  LIB/import32.lib    the import library

under the `tasm` directory:

    efcd055cddf59043de396f6be7880713bd68077c9782ca8acd732f9731959f99  BIN/TASM32.EXE      the assembler (188,416 bytes)

and the compiler's headers, `INCLUDE/` under `bc`, 1037 files, as one digest over every file's hash
and path:

    cd <bc>; find INCLUDE -type f | LC_ALL=C sort | xargs -d '\n' sha256sum | sha256sum
    548a67d6a574da59ace8af9a12f5c9096cc03b0cd75f5e2de7c26f10b628ff06  -

To check: `cd <bc>; sha256sum BIN/bcc32.exe BIN/ilink32.exe ..` and compare, or paste the lines'
first two columns into a file and run `sha256sum -c` on it there. The original executable's is
`7dde1c9cfbdd71839d2b2fdd689b93c01fd8b1ce988c11a837f71ed33a6c185b`. wine, objdump and Python only run
and read these; their versions (wine 8.0, binutils 2.40, Python 3.12) do not enter the bytes.

`ssm` never writes to any of them. Its own scratch (private wine prefixes, the object cache) lives
in `/dev/shm/ssm-<uid>/<checkout>` (one directory per checkout, so worktrees do not collide) and
can be deleted at any time; the next `scan` rebuilds it. The cache is keyed by file content, and a
new git worktree starts from a copy of the main checkout's objects, so its first scan is a warm one.

**Flags for one file (`file_flags` in `ssm.json`).** `"file_flags": {"engine/Dgfx/code/glLoader.cpp":
"-DSTARSIEGE_DYNAMIX"}` (paths under `src`) adds flags after `flags` for those files only; only their
objects' cache keys change. It is how the Dynamix build differs from the target
(`scripts/ssm_config.py` writes both configs; `reference/exe/README.md`), so one object cache serves
both.

**Files compiled after another (`after` in `ssm.json`).** One file (`ssActiveArray.cpp`) is compiled in one bcc32 run after
another (`ssGuiChatController.cpp`), as the studio's make batch did, because bcc32's scheduler carries state from one file to
the next (`reference/BCC32-ALLOCATOR.md`, "The `after` key"). Workers do not add pairs.

## Layout

    bin/ssm        launcher
    ssm/           the tool (about 4,500 lines of Python, no dependencies)
      pe.py          the original image by address, and its relocation sites
      omf.py         Borland object/library reader: sections, symbols, fixups, line and debug records
      match.py       units, content search, the resolver (addresses and verdicts), source markers
      scan.py        parallel load + search over many objects
      bcc.py         compile driver: private RAM wine prefixes, object cache, the debug twin, precompiled headers
                     for variants, lanes (concurrent searches in one checkout: SSM_LANE, else claimed), the files compiled
                     after a predecessor in one run (`after`: chain, command)
      after.py       `ssm after FILE PRED`: a file judged alone and after a predecessor, the evidence rule
      asm.py         instruction diffs with references shown by name; layout-blind and per-arm comparison
      trial.py       `ssm try`: variants of a function compiled from copies, in a pool of processes (one wine
                     prefix each), once per distinct text, scored once per distinct output, cached across runs
      search.py      `ssm try --shapes --climb`: seeds, lazy steps in the learned kind order with the differing
                     lines first, walks, occupancy, bounds, the minimal chain (reference/shapes/kinds.tsv)
      classify.py    `ssm diff --class`, `ssm next --classes`: walls, effective match, computations, jump tables
      flow.py        `--flow`: ours linked at the original's address into a scratch copy of the image, both sides
                     signed by `kuna signatures --symbols` (every address of state/ with its linker name, and the
                     return, `this` and parameter list of ours from the objects' -v records), the feature multisets
                     compared and put in words; `similar --by flow`
      shapes.py      `ssm try --shapes`: one function's statements and blocks, and the meaning-preserving
                     rewrites of them (refused, and counted, where the meaning could change)
      similar.py     `ssm similar`: the matched functions' original code, normalised and indexed by runs (cached
                     under state/functions.tsv's content), ranked against an open function's; shared runs
      alloc.py       `ssm alloc`: bcc32 run under `winedbg --gdb`, the allocator's table dumped at its breakpoints,
                     and rewritten in memory for --solve; --scratch: the scratch-register picker's requests and
                     code buffer; --frame: home() and the expression temporaries (reference/BCC32-ALLOCATOR.md);
                     never used by the scan or gate
      live.py        `ssm live`: bcc32 -S's register occupants per statement, its symbol records (stack homes,
                     arrival registers), the model's weights, the original's registers beside ours
      units.py       `ssm outline`, `map`, `move`: a file's top-level items, a range of the image by file,
                     moving whole functions between files
      why.py         `ssm data FILE --why`: each _DATA item's origin (cpp32's line-marked output) beside the original's
      xref.py        who refers to whom across the cached objects: which seeds a file checked alone may trust
      link.py        `ssm link`: TASM32 for the .asm sources, link.order, staging, ilink32, its log and map
      stamp.py       the post-link stamp: the fields ilink32 fills with the time or buffer contents, set to the original's
      image.py       `ssm image`: a linked PE beside the original
      imgdata.py     its data segments: what each module lays out, where the original has it, the accounts
      cli.py         the commands
      config.py      ssm.json
    ssm.json       paths, include order, compiler flags, libraries, the files compiled after a predecessor (`after`),
                   the other builds of the same sources (`builds`)
    link.order     the original's module order for `ssm link` (`ssm link --derive-order` rewrites it from state/)
    builds/1004/   the 1.004 build's own state/ and link.order (`ssm.json`'s `builds`; `bin/ssm --build 1004`)
    src/           the reimplementation (engine/, game/)
    state/         written by `ssm scan`; never edited by hand
      functions.tsv  address, status, size, module, symbol[, why EXTRA or what is known of a LOST one] -- one row per function, keyed by address
      symbols.tsv    address, symbol -- every symbol address the matched code agrees on
      gaps.tsv       address, length -- ranges of .text no matched function covers
      data.tsv       base, size, file, segment -- where each file's data sits in the original, by its references
      progress.json  the totals
    lessons/       what workers found, by topic, keyed by what the diff shows (see AGENTS.md);
                   rules.tsv: the mechanical ones, as rewrites `ssm sweep` can try everywhere
    rounds/        the task note for a worker and the merge script (see HANDOFF.md, "How to run a round")
    scripts/       checks (cross-validation against the old project, the mutation test, test_units.py
                   for outline/map/move, test_link.py for link/image, test_shapes.py for --shapes, test_sweep.py for the
                   search, the classifiers, the precompiled header and the scores),
                   trace.py, which measures how workers spent their tool calls, and shapes_all.py, which
                   runs `try --shapes --climb` over every DIFF function unattended into one TSV (several
                   at once, in class order, skipping functions whose scope is exhausted; each improved
                   function's minimal chain as a variants file `--apply min` writes), and solve_all.py, which
                   runs `alloc --solve --solve-budget` over every DIFF function into one TSV (the leads in words);
                   run_exe.py, which runs an image under wine in a private copy of the game through a scripted
                   scenario (a local server, the training mission, the client joined, the world rendered) and
                   compares two runs' console transcripts and screenshots (`setup`, `images`, `run`, `compare`)
    reference/shapes/  kinds.tsv: per-kind counts from every sweep, which order the search
      xval_269.tsv   every function the old table calls differing and ssm calls MATCH, explained

## The linked image

100% means the built and linked PE: `ssm link` links the objects the scan judged (with the assembled
sources, the prebuilt objects and the library members `link.order` names) in the original's module
order, then sets the time stamps and the bytes ilink32 leaves uninitialised to the original's ("the
stamp": each field found from our own file's structures, nothing else touched, so it hides no
difference). `ssm image` then compares every header field and byte with the original.
`reference/LINK.md` has the details: the stamp, the relocation table's order, where each function and
template instance sits inside a module, and what `ssm image` reports.

## Verdicts

- `MATCH`: every byte outside relocated operands equals the original, the relocated operands sit
  exactly on the original's relocation sites, each one points at the address its symbol has, and
  each string or initialised static of the file it refers to has the original's content. All of
  a function's operands into its file's data agree on where that data starts.
- `REF`: bytes agree, but a call or data reference goes somewhere else than the original's, or to
  data that is not the original's.
- `DIFF`: the address is known and the code there differs. The address comes from a marker, a
  matched caller, a matched neighbour, a differing caller whose call lines up with the original's,
  or (in `scan`) unmatched code that resembles the function.
- `LOST`: no address known. Nobody has located it yet; `//@ 0xVA` above the definition fixes that.
  `ssm next` says what is known: unmatched room where it would sit (likely real, look there), no
  room but still referred to, or nothing matched in its file.
- `EXTRA`: not in the original. The matched code around it leaves no room: its matched neighbours
  in the file sit back to back in the image, or the file's edge meets other matched code and
  nothing refers to the function. A whole file is `EXTRA` when nothing in it matches or has an
  address and none of its string literals occurs in the image; so is a member of a class whose
  type information our build emits and the image lacks, and a function whose room holds no
  original function without an address (`ghidra_functions.txt`). Remove it, or fold it into its
  callers. `ssm tu` sees one file, so it reports only the first kind; `scan` and `next` report all.
  `EXTRA` is evidence, not proof: check before deleting.
- `COPY` (in `state/` only): a `DIFF` or `REF` function at an address a different module
  `MATCH`es: a prebuilt library's member that our `src/` reimplements, or a stand-in file. Not
  open work and not counted in the totals; the scan prints how many there are. For one under
  `src/`, `ssm tu`, `diff` and `next` say "address already matched by <module>": delete it or fold it.
- `UNUSED` (a whole scan only): a virtual code segment (a template instance, an out-of-line copy of
  an inline, a `$vsn` thunk set) that nothing the link lays out refers to. ilink32 keeps a virtual
  segment only when a segment it lays out refers to it, and of several definitions only the first
  module's in `link.order` counts, so only that copy's references reach further; the roots are the
  non-virtual segments of the modules `link.order` names (`Resolver._linked_reach`, the rule
  `link.emitted` applies to a link and checks against its map). Borland emits every member of a class
  template whether it is called or not, and many have one body (every `Vector<T>::increment` is
  `inc; cmp; jle; call resize`), so their bytes occur in the original at another function's address:
  until 2026-12-09 67 such instances were REF at 0x00402800, `Vector<void*>::increment`'s. An UNUSED
  unit is not placed and says nothing; the row has no address, module `-`, and its last column says
  where its bytes occur and who MATCHes there. Listed only when its bytes occur in the original.
  Not open work, not counted in the totals; `scripts/test_link.py` checks that no UNUSED segment is
  in the link and that every segment the link lays out is judged. Of the copies of a virtual segment
  the link does lay out, a whole scan's row is the verdict of the copy linked (the first definition
  in link order, `Resolver.kept`), not the best of them: a library member's copy of an inline that
  our source replaces can MATCH where the linked one does not (`HazeTriCache::emitFan`, 1.004).

A whole scan judges what the link links: the sources' objects, the assembled and prebuilt objects
`link.order` names (`stdlib.asm`, assembled when stale; `mipBlit.obj`, `m_trig.obj`, `types.obj`)
and the libraries. A module of one code segment none of whose functions has an address is placed
where `link.order` puts it, after the module before it or before the one after it, where all its
functions' bytes are the original's (`Resolver._order_neighbours`: the runtime's CVTFAK.C, CVTFAKW.C,
TZDATA.C, _tzset.ASM, too short for the content search). A virtual code segment judged REF that
matched code refers to at another address where its bytes are and it MATCHes is there
(`Resolver._other_copy`: the image keeps two `$vsn` sets of one shape, `@SimGame@3$vsn` at
0x0059dcfc beside EarthSiegeGame's at 0x00403684).

The `.text` line counts the bytes the scan claims (`match.claimed`): the MATCH functions, a run of
fewer than four `nop`s between two claimed bytes (alignment), the import thunks with the two bytes
that end each DLL's group (stamped), and the zeros after the last thunk. `scripts/test_link.py`
checks that every claimed byte besides the functions is the original's in the linked image, taken
back by its module's distance, and that no byte of an open function is claimed: the percentage is
the share of `.text` that is the original's in the linked image, layout aside, and what is left
is the open functions (`state/gaps.tsv`). The `image` line, and `image` in `state/progress.json`,
is the last `ssm image` of the last `ssm link` when that link linked the very objects scanned
(`link.json` records each object's SHA-1): the bytes of `.text` and `.data` that differ at the
modules' original addresses with the open functions at their original size, and as linked, and the
whole file's differing bytes; otherwise the line says why it is not measured. `rounds/merge.sh`
links and measures before its scan.

`state/functions.tsv` is keyed by original address, so renaming or moving a function changes
nothing the gate sees. A function with no address (`LOST`, `EXTRA`) is keyed by module and symbol.
Several functions can share one address (a template instantiated for many types, a duplicate
body); the gate asks only that an address that was matched is still matched by something.
