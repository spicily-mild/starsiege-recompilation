# Starsiege recompilation, branch `stable`

**This project builds the game *Starsiege* (Dynamix, 1999) from C++ code, so that it can be repaired and kept running.** It starts from
version 1.004, moves it from Borland's old compiler to a modern one (Clang), and repairs what breaks. The game must stay compatible
with old installs, servers and players. Later it should also run on systems other than Windows; that is an aim, not done yet.

**It is not the decompilation.** The C++ code we start from, a reconstruction, comes from a separate project,
[starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation). That project rebuilds the exe of 1999 byte for byte;
this one takes its finished code and makes a game to play from it. [Where this comes from](#where-this-comes-from) says who did what.

**You are on the branch `stable`:** the Clang build of 1.004 with repairs of crashes, freezes, hangs, memory leaks and bad or hostile
network packets. Stock 1.004 has all of these faults. The gameplay is not changed.
[port/notes/STABILITY_FIXES.md](port/notes/STABILITY_FIXES.md) lists every kind of repair and the few deliberate changes.

**Does it run?** The Clang build does: the game reaches its menus, joins a stock 1.004 server and spawns, and a dedicated server
without a window prints the same console log as stock 1.004. Not compared in full: the computer pilots over long games, and sound.
The list of repairs does not say for each one whether it was tried in play.

**Is there an exe to download?** Not on this page. It holds source code, so for now you, or someone you know, must build it. That
is done on Linux; the game it makes is for Windows.

**What do I need?** Your own installed Starsiege 1.004 on Windows. No game files are here.

**Is it safe for my old install?** The build makes a new file, `Starsiege_1004_clang.exe`. You put it beside your old exe and replace
nothing. It uses the same settings and saved games as the old exe, so make a copy of the game folder first. To go back, start the
old exe.

**Does it play with others?** It is made to talk to stock 1.004 servers and players. It has joined a stock 1.004 server.

**What does not work?** Nova's `mem.dll` (memstar) and other patches made for the addresses inside the 1.004 exe do not work with it.

## The three branches

| Branch | What it is | For whom |
|---|---|---|
| [main](https://github.com/spicily-mild/starsiege-recompilation/tree/main) | Starsiege 1.004 built with Clang, meant to behave as 1.004 does. No game bug is repaired on purpose. | you want the plain 1.004 game from a modern compiler, or a base for your own work |
| [stable](https://github.com/spicily-mild/starsiege-recompilation/tree/stable) | `main` plus repairs of crashes, freezes, leaks and bad network packets. No gameplay change. | you want to play or run a server with the Clang build |
| [d3d5](https://github.com/spicily-mild/starsiege-recompilation/tree/d3d5) | The original 1.004 game with one thing added: Direct3D 5 drawing. Built with Borland C++, nothing of the Clang work in it. | you have the SSPDEV 26-29 community install and want Direct3D |

## Build it

You need Linux (x86_64), Python 3, and [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) 20261202 (ucrt). No Borland
compiler is needed. A few parts of the game are old assembly code; they are fetched ready-made in the first step:

```sh
git clone -b stable https://github.com/spicily-mild/starsiege-recompilation.git
git clone -b v1.004 https://github.com/leechristensen/starsiege-decompilation.git decomp
cd starsiege-recompilation
for f in Core/obj/rbobj/types.obj Ml/obj/rbobj/m_trig.obj Terrain/obj/rbobj/mipBlit.obj; do
  mkdir -p src/engine/$(dirname $f) && cp ../decomp/src/engine/$f src/engine/$f
done
python3 scripts/fetch_libs.py          # six engine libraries, checked by their hashes

export PATH=/path/to/llvm-mingw/bin:$PATH
python3 -I port/build.py objs          # compile
python3 -I port/build.py link          # link
```

The result is `build/clang/out/Starsiege_1004_clang.exe`. [port/README.md](port/README.md) has the options, the tests, the rules for
a change, and every known difference from 1.004.

## Where this comes from

**[starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation) is a separate project with its own aims.** It is the
work of [leechristensen](https://github.com/leechristensen): C++ that Borland's compiler turns into the same bytes as the 1999 game, and
`ssm`, the tool that proves it. This project does not do that work. It starts where theirs is finished: from their 1.004 source, commit
[`ac373bc`](https://github.com/leechristensen/starsiege-decompilation/tree/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be)
(tag `v1.004`). Without it there would be nothing here to build. **All credit for that source and for `ssm` goes to that project.**

- **Taken from them:** `src/`, `ssm/`, `bin/`, `scripts/`, `builds/`, `state/`, and the data files that `ssm` and its tests read.
- **Changed or added here:** `port/` is ours. In `src/`, about 270 files were changed for
  Clang and for the repairs; also one line of `ssm.json` and a few of `ssm/link.py`. Because of the repairs a
  Borland build of this branch is no longer the community's 1.004 exe (`Starsiege_1004_ssp.exe`) byte for byte; on `main` it is.
- **Downloaded by the build:** six engine libraries, which leechristensen compiled from
  [TribesRebirth](https://github.com/leechristensen/TribesRebirth) and published there. Three small objects come from
  starsiege-decompilation.
- **Their documents** are not copied here. Read them [in their repository](https://github.com/leechristensen/starsiege-decompilation/tree/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be).
  Comments in the code that name a file in `reference/`, `lessons/` or `rounds/` mean those.

## Copyright

*Starsiege* and its source code are the property of their rights holders (Dynamix, Inc. and its successors). Files that carry a
Dynamix copyright notice, and files made from them, remain theirs. **No game files are here:** no exe, no game data, no compiler and
no prebuilt objects. This repository has no licence file.
