# Starsiege recompilation, branch `d3d5`

**This branch, `d3d5`, is the original 1.004 game, almost entirely as it was, with one thing added: Direct3D 5 drawing.** There is no
other feature, repair or balance change. It is built with Borland C++ 5.02, the compiler Dynamix used.

**It is the odd one of three branches.** The project as a whole builds *Starsiege* (Dynamix, 1999) from C++ code. The other two branches,
`main` and `stable`, move the game to a modern compiler (Clang). Nothing of that work is in this branch.

**It is not the decompilation.** The C++ code we start from, a reconstruction, comes from a separate project,
[starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation). That project rebuilds the exe of 1999 byte for byte;
this one takes its finished code and makes a game to play from it. [Where this comes from](#where-this-comes-from) says who did what.

**Does it run?** Yes, on the one PC it was tested on (Windows 11, an AMD card, dgVoodoo2): the menus and campaign missions were
played. **It has known faults:** the game crashes when text holds a character that the font does not have, and missions run at
640x480 until Nova, the add-on in that install, is changed for it. The full list is in [d3d5/README.md](d3d5/README.md).

**Is there an exe to download?** Not on this page. It holds source code, so for now you, or someone you know, must build it. The result is
for Windows.

**What do I need?** The SSPDEV 26-29 community install with its `Starsiege_4GB.exe` (3,615,232 bytes, sha256
`e1bf97e4e6d2a7645b81f6d634e921d2c3e94a9c3f72101f5622fa5424c26288`). The tool refuses any other exe. It was tested
only with dgVoodoo2, a separate program whose DLLs you put beside the exe; without it is not tried.

**Is it safe for my old install?** The tool only reads your exe and writes a new one, `Starsiege_4GB_D3D5.exe`, beside it. In the new
one 53 bytes of the original are changed and one section is added; nothing in the game moves, so `mem.dll` finds its addresses.
Before you go back to the old exe, choose another renderer in Options: the old exe does not know this one.

**Can I check that?** Yes. [d3d5/README.md](d3d5/README.md) lists every changed place and has commands that compare each step with
public sources.

## The three branches

| Branch | What it is | For whom |
|---|---|---|
| [main](https://github.com/spicily-mild/starsiege-recompilation/tree/main) | Starsiege 1.004 built with Clang, meant to behave as 1.004 does. No game bug is repaired on purpose. | you want the plain 1.004 game from a modern compiler, or a base for your own work |
| [stable](https://github.com/spicily-mild/starsiege-recompilation/tree/stable) | `main` with the bugs of 1.004 repaired: crashes, freezes, bad network packets, and ordinary bugs such as bans that do not hold. No new features. | you want to play or run a server with the Clang build |
| [d3d5](https://github.com/spicily-mild/starsiege-recompilation/tree/d3d5) | The original 1.004 game with one thing added: Direct3D 5 drawing. Built with Borland C++, nothing of the Clang work in it. | you have the SSPDEV 26-29 community install and want Direct3D |

## Build it

You need Borland C++ 5.02 (on Linux with Wine), Python 3 and your own `Starsiege_4GB.exe`:

```sh
python3 d3d5/d3d5.py compile --bcc "C:/BC5/BIN/bcc32.exe" --obj build/obj
python3 d3d5/d3d5.py link --base Starsiege_4GB.exe --obj build/obj --out Starsiege_4GB_D3D5.exe
```

The result must have the sha256 that the tool names as release 1. The Linux command, the settings and how to use the exe are in
[d3d5/README.md](d3d5/README.md).

## Where this comes from

**[starsiege-decompilation](https://github.com/leechristensen/starsiege-decompilation) is a separate project with its own aims.** It is the
work of [leechristensen](https://github.com/leechristensen): C++ that Borland's compiler turns into the same bytes as the 1999 game, and
`ssm`, the tool that proves it. This project does not do that work. It starts where theirs is finished: from their 1.004 source, commit
[`ac373bc`](https://github.com/leechristensen/starsiege-decompilation/tree/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be)
(tag `v1.004`). Without it there would be nothing here to build. **All credit for that source and for `ssm` goes to that project.**

- **Taken from them:** `src/`, `ssm/`, `bin/`, `scripts/`, `builds/`, `state/`, and the data files that `ssm` and its tests read.
- **Taken from others:** Dynamix wrote this Direct3D device and put it aside. Its files come from
  [AltimorTASDK/TribesRebirth](https://github.com/AltimorTASDK/TribesRebirth). The Starsiege Players / SSPDEV community made the
  4 GB exe and the install.
- **Changed or added here:** `d3d5/` is ours. In `src/`, Dynamix's device was finished, and four files of the game have 31 new lines. One
  line of `ssm.json` changed.
- **Their documents** are not copied here. Read them [in their repository](https://github.com/leechristensen/starsiege-decompilation/tree/ac373bccf153f176fa3d78e440ac4c4369e71e1f8e9da0feffe9a349e70949be).
  Comments in the code that name a file in `reference/`, `lessons/` or `rounds/` mean those.

## Copyright

*Starsiege* and its source code are the property of their rights holders (Dynamix, Inc. and its successors). Files that carry a
Dynamix copyright notice, and files made from them, remain theirs. **No game files are here:** no exe, no game data, no compiler and
no prebuilt objects. This repository has no licence file.
