# Direct3D 5 for Starsiege 1.004

**This is Starsiege 1.004 almost entirely as it was, with one thing added: Direct3D 5 drawing.** There is no other feature,
fix or balance change. Nothing of the Clang port (branches `main` and `stable`) is in it.

**It is made for `Starsiege_4GB.exe` of the SSPDEV 26-29 community install:** 3,615,232 bytes, sha256
`e1bf97e4e6d2a7645b81f6d634e921d2c3e94a9c3f72101f5622fa5424c26288`. That file is Dynamix's 1.004 with the 4 GB flag set; it
differs from Dynamix's own in 4 bytes, the flag and the checksum. The tool refuses any other exe.

**"Almost" means exactly this table.** These are all the places where the released exe differs from `Starsiege_4GB.exe`, 53
bytes in all:

| Address | Bytes | What | Why |
|---|---|---|---|
| file header | 23 | number of sections, image size, header size, checksum, the entry of the new section | Windows must load the new section |
| `53E5B1`, `53E5B6` | 1 + 1 | `OptionsDelegate::populateDisplayModeLists` | the options screen lists Direct3D among the full-screen devices |
| `645394` | 5 | `GetDeviceManager` | jump to the new copy, which also starts Direct3D |
| `6453BC` | 5 | `FreeDeviceManager` | jump: also shuts Direct3D down |
| `6453D0` | 5 | `GFXDeviceManager::enumerateDevices` | jump: also lists Direct3D |
| `64542C` | 5 | `GFXDeviceManager::allocateDevice` | jump: can also make the Direct3D device |
| `6B41CC` | 6 | `LensFlare::render` | on a Direct3D picture wider than 4:3 the lens flare reaches as far as on a 4:3 one, and stays round; every other renderer gets the game's own value |
| `8A0A63`, `8A0A69` | 1 + 1 | two relocation entries under the first two jumps | switched off, so that Windows can never write into a jump |

The new code is one section, `.d3d5`, 68,096 bytes at the end of the file, at address `8B6000`. No code or data of the game
moves, so the addresses that Nova's `mem.dll` (memstar) uses stay right.

**Changed in the source files, but not in the released exe:** `src/engine/Window/Code/gwBase.cpp` (a window hook for one thread
instead of all). Nova's `mem.dll` does that already.
**In the released exe, but not in the source files:** the lens flare, which `d3d5.py` writes, and the two numbers for the options
screen, which stand for the changed line in `src/game/code/dlgOptions.cpp`.

## What it is, and whose work

- **Dynamix** wrote most of a Direct3D 5 device and put it aside. It is in the Tribes source, in `darkstar/Dgfx/obs`. It
  is finished here: made to fit the later engine, its missing parts written, its drawing corrected after the game's OpenGL device.
- **[leechristensen/starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation)** is a separate project. The
  1.004 source tree this is built from is its work, and its table of addresses is what the new code is linked with.
- **[AltimorTASDK/TribesRebirth](https://github.com/AltimorTASDK/TribesRebirth)** is where Dynamix's device files come from.
- **The Starsiege Players / SSPDEV community** made the 4 GB exe and the install that this is added to.

The branch starts with three commits, so that each step can be checked by itself:

1. the 1.004 source tree of starsiege-decompilation, unchanged;
2. Dynamix's Direct3D files, unchanged;
3. everything written for this release.

Later commits write the READMEs anew and take that project's own documents out of this branch. They change no source file and
nothing that a build reads.

## Check it yourself

You do not have to trust us. The commands are for a Linux shell or Git Bash, with git, Python 3 and diff. Start in an empty folder:

```sh
git -c core.autocrlf=false clone -b d3d5 https://github.com/spicily-mild/starsiege-recompilation.git d3d5
cd d3d5
FIRST=$(git rev-list --reverse HEAD | sed -n 1p)
SECOND=$(git rev-list --reverse HEAD | sed -n 2p)
THIRD=$(git rev-list --reverse HEAD | sed -n 3p)
```

**1. The first commit is the decompilation.**

```sh
git -c core.autocrlf=false clone https://github.com/leechristensen/starsiege-decompilation.git ../decomp
git -C ../decomp -c core.autocrlf=false checkout -q v1.004
git -C ../decomp rev-parse HEAD
git -c core.autocrlf=false worktree add -q ../first $FIRST
LC_ALL=C diff -r --exclude=.git ../first ../decomp
```

This must come out: the commit `ac373bcc...`, then the nine files that are left out here (exes and prebuilt objects), and no line
that says `differ` or `Only in ../first`:

```
ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be
Only in ../decomp/reference/exe: Starsiege_1000_dynamix.exe
Only in ../decomp/reference/exe: Starsiege_1002_dynamix.exe
Only in ../decomp/reference/exe: Starsiege_1003_dynamix.exe
Only in ../decomp/reference/exe: Starsiege_1003_ssp.exe
Only in ../decomp/reference/exe: Starsiege_1004_dynamix.exe
Only in ../decomp/reference/exe: Starsiege_1004_ssp.exe
Only in ../decomp/src/engine/Core: obj
Only in ../decomp/src/engine/Ml: obj
Only in ../decomp/src/engine/Terrain: obj
```

**2. The second commit is Dynamix's files.**

```sh
git -c core.autocrlf=false clone https://github.com/AltimorTASDK/TribesRebirth.git ../tribes
git -C ../tribes -c core.autocrlf=false checkout -q 1105fd0890c19c13f816b91e51b9cf0658ffc63c
git -c core.autocrlf=false worktree add -q ../second $SECOND
git diff --shortstat $FIRST $SECOND
O=../tribes/darkstar
for f in $(git diff --name-only $FIRST $SECOND); do
  case $f in
    */DirectX/inc/*) t=$O/DirectX/inc ;;
    */Dgfx/code/*)   t=$O/Dgfx/obs/code ;;
    */Dgfx/inc/*)    t=$O/Dgfx/obs/inc ;;
  esac
  cmp ../second/$f $t/$(basename $f) && echo same
done | sort | uniq -c
```

This must come out:

```
 18 files changed, 11053 insertions(+)
     18 same
```

**3. What is ours.** This is the one diff to read:

```sh
git diff --stat $SECOND $THIRD
git diff $SECOND $THIRD
```

After it only documents changed. This lists every later change that is not a README or a removed file, and must print nothing:

```sh
git diff --name-status --diff-filter=d $THIRD HEAD -- . ':!*README.md'
```

And this lists what was removed: papers, test pieces, the build check and the Dockerfile of starsiege-decompilation, nothing under
`src`, `ssm` or `d3d5`:

```sh
git diff --name-only --diff-filter=D $THIRD HEAD
```

Of the game's source: 17 files changed, 1471 insertions(+), 73 deletions(-) (`git diff --shortstat $SECOND HEAD -- src`). In
the game's own four files that is 31 lines added and none taken out; the rest is in Dynamix's device files. Besides `src` there are
only the two READMEs, the tool `d3d5/d3d5.py`, `ssm.json` (one line) and `.gitignore`.

The changed lines in the game's own files (`gdmanag.cpp`, `gwBase.cpp`, `dlgOptions.cpp`) are compiled only with
`-DSTARSIEGE_D3D5`. `fn_table.h` has one new declaration. `ssm.json` keeps the nine device files out of the plain build. Comments
that start with `D3D5:` mark what was changed in Dynamix's device files; their old lines often stand beside it under `#if 0`.

**4. Build the exe and compare its sha256** with the released one: see "Build" below.

**5. Compare the released exe with your own `Starsiege_4GB.exe`.** This needs no compiler:

```sh
python3 d3d5/d3d5.py compare --base Starsiege_4GB.exe --exe Starsiege_4GB_D3D5.exe
```

This must come out (add `--bytes` to see the bytes too):

```
Starsiege_4GB_D3D5.exe
  sha256 1f2620e872d2d576b40d56375121b7c6446a1366bf2a286b133f3dff69828849  (release 3)
changed bytes in the part of the file that is Starsiege_4GB.exe: 53 of 3615232
  header  000206   1 changed  header: number of sections
  header  000250   2 changed  header: size of the image
  header  000254   1 changed  header: size of the headers
  header  000258   3 changed  header: checksum
  header  000438  16 changed  header: the entry of the section .d3d5
  .text   53e5b1   1 changed  OptionsDelegate::populateDisplayModeLists: lists Direct3D
  .text   53e5b6   1 changed  OptionsDelegate::populateDisplayModeLists: the same
  .text   645394   5 changed  GetDeviceManager: jump to .d3d5
  .text   6453bc   5 changed  FreeDeviceManager: jump to .d3d5
  .text   6453d0   5 changed  GFXDeviceManager::enumerateDevices: jump to .d3d5
  .text   64542c   5 changed  GFXDeviceManager::allocateDevice: jump to .d3d5
  .text   6b41cc   6 changed  LensFlare::render: jump to .d3d5
  .reloc  8a0a63   1 changed  relocation entry under the jump at 645394, switched off
  .reloc  8a0a69   1 changed  relocation entry under the jump at 6453bc, switched off
changed bytes at any other place: 0
table of imported DLLs and functions: the same
added at the end: 72704 bytes, the section .d3d5
```

### What the added code can reach

`d3d5.py link` with `--calls` prints every function and variable of the game that the new section uses, 68 names. By that list and
by reading the source:

- **Network:** nothing. No network function is in the list, and the exe's table of imported DLLs is unchanged.
- **Files:** one, `d3d5.log` in the game's current folder, and only while `$pref::D3D::Log` is true. It is off by default; then the
  file is neither made nor opened.
- **DLLs:** `DDRAW.DLL`, by `LoadLibrary`, at every start, whichever renderer is chosen, to ask it for the graphics drivers and
  their screen modes. Windows takes a `DDraw.dll` that lies in the game folder first; that is how dgVoodoo2 works. What such a DLL
  does is its own matter. `user32.dll`, already loaded, is asked for `SetProcessDPIAware`, `MonitorFromWindow` and
  `GetMonitorInfoA`.
- **Windows functions called directly:** `LoadLibraryA`, `FreeLibrary`, `GetModuleHandleA`, `GetProcAddress`, `GetTickCount`,
  `GetSystemMetrics`, `SetRect`. DirectDraw and Direct3D are called through the objects that `DDRAW.DLL` returns, so those calls
  are in the source, not in the list.
- **Registry, other programs, start-up entries:** nothing.

## Build

You need:

- Borland C++ 5.02 (`bcc32` 5.2), installed in `C:\BC5`. On Linux it runs under Wine.
- Python 3.
- Your own `Starsiege_4GB.exe` (size and sha256 above). It is only read, never changed.

From the top folder of this branch:

```sh
# 1. compile the ten files into build/obj. On Windows:
python3 d3d5/d3d5.py compile --bcc "C:/BC5/BIN/bcc32.exe" --obj build/obj
#    on Linux, with WINEPREFIX set to the prefix that has Borland in it:
python3 d3d5/d3d5.py compile --bcc "wine C:/BC5/BIN/bcc32.exe" --obj build/obj

# 2. add them to a copy of the exe
python3 d3d5/d3d5.py link --base Starsiege_4GB.exe --obj build/obj --out Starsiege_4GB_D3D5.exe
```

This must come out:

```
section .d3d5 at 008b6000: 72704 bytes in the file, 74040 in memory
Starsiege_4GB_D3D5.exe: 3687936 bytes
sha256 1f2620e872d2d576b40d56375121b7c6446a1366bf2a286b133f3dff69828849
this is release 3, byte for byte
```

It has been built this way on Linux under Wine. The Windows command is the same call without Wine; nobody has run it yet.

To check the linker itself: `compile --selftest`, then `d3d5.py selftest --base Starsiege_4GB.exe --obj build/obj`. It lays out
five of the game's own modules at their place, and 0 bytes may differ from the exe.

**This is not part of the byte-equal build.** It is left out of the plain 1.004 build, which still gives `Starsiege_1004_ssp.exe` byte
for byte, sha256 `59f6d94e...`: `bin/ssm --build 1004 scan`, then `link`, then `image` in place of `scan`. That build needs the
nine files that are left out here: copy them from the clone of the decompilation (step 1 above), and set it up as the [README of
starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation/blob/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be/README.md) says.

## Use

1. Copy `Starsiege_4GB_D3D5.exe` into the SSPDEV 26-29 folder, beside `Starsiege_4GB.exe`.
2. Move `dinput.dll`, `dxwrapper.dll` and `dxwrapper.ini` out of the folder: with dxwrapper the picture was bad.
3. Put the 32-bit `DDraw.dll` and `D3DImm.dll` of dgVoodoo2, or something like it, beside the exe.
4. In Options choose the device whose name starts with `D3D`.

Before you start `Starsiege_4GB.exe` again, choose another renderer: it does not know this one.

Settings, for example in `defaultPrefs.cs`:

| Setting | Default | |
|---|---|---|
| `$pref::D3D::DesktopSize` | true | use the desktop's resolution; false: the one chosen in Options |
| `$pref::D3D::ScaleShell` | true | enlarge the 640x480 menus to the height of the screen |
| `$pref::D3D::ShellFullRes` | true | draw the 3D views of the menus (vehicles) at the full resolution; false: enlarge them with the menu |
| `$pref::D3D::MipMaps` | false | smaller textures far away; not tested |
| `$pref::D3D::Log` | false | write `d3d5.log` in the game folder |

## Tested, and what is known not to work

**Tested on AMD only:** one PC, Windows 11, Radeon RX 7900 GRE, a 3440x1440 screen, dgVoodoo2 2.87.8, SSPDEV 26-29 with Nova Beta
v0.6. The menus, the vehicle bay, a multiplayer game and campaign missions were played there, with release 3 too. The repairs for a refused or
lost picture were tested with a stand-in for Direct3D, not on a real card.

**Releases.** Release 1: 2026-12-22. Release 3 (2026-12-24, this source) holds release 2, which was never given out: a character that the
font does not have is a white box and no longer ends the game (a player reported it); Alt-Tab gives its textures back; a screen or
surface that the card refuses or loses is asked for again; vehicles in the menus are drawn at the screen's full resolution.

- **Missions run at 640x480** until Nova locks the window size for this renderer. The missions above were played with a Nova changed in
  that way. The change is one line in the last `else` of `Nova::gotosimres()` in Nova Beta v0.6's `Nova_OpenGL.cs`:
  `if(String::findSubStr($pref::GWC::SIM_FS_DEVICE,"D3D")==0) lockWindowSize(simcanvas);`
- **The campaign screen can be black** with Nova's "Upscaled" mode and its scripted menus: `Nova_OpenGL.cs` line 855 does not ask whether
  OpenGL is the renderer. `if($pref::shellScriptGL && $Opengl::Active)` cures it.
- A loose copy of `Nova_OpenGL.cs` with both changes, beside the exe, is used in place of the one in `Nova.vol`. The release zip holds one.
- With dxwrapper the picture was bad.
- After a change from Direct3D to another renderer, Windows' display scaling stays off for the game until it is started again.
- Not tested: other graphics cards, other Windows versions, Direct3D without dgVoodoo2 on this install, online play with other
  people, long sessions.
