# Assert sites of every studio binary built with asserts on

`asserts.tsv`: 6,824 assert sites of 21 Dynamix binaries (the tools of `../TexTable/` and `../RemapArt/`
and nineteen more: `dBdgfx.dll`, the zed tools, `Map2Zvl`, `mpMerger`, `picaNew`, `VMerge`, three `vt`
builds, `VTList`, and the MSVC debug builds `Zed`, `matilda2`, `bmpconv`, the DTS exporter, `autorun`), one
row per site: binary (`<sha256[:12]>_<name>`), address, `__FILE__`, line, type (1 Message, 2 Warn, 3 ISV,
4 Fatal: `base.h`), message (`avar:` before a format string). None of the binaries is in this repository.

`asserts.py` wrote it (`python3 -I asserts.py OUT.tsv EXE...`; it reads the files, it runs nothing). A site
is `push msg; push line; push file; push type; push &Assert; call`, the line a `68 imm32` or a `6a imm8`;
it gives every row of the two older tables and the eight TexTable sites they have no line for. The macros
do not keep the asserted expression.

## What the trees are (the `__FILE__` paths)

Three binaries are of Starsiege's own engine tree, `Phoenix`: `texTable.exe` (May 1999), `RemapArt.exe`
(before May 1999), `VT.EXE` (Nov 1998). The others are of the Tribes line (`darkstar`, `tribes2`,
`tribes1`; 1998 to Jan 2000): a site of theirs says what Tribes' text says, at a known date.

## What they said about `src/` (2026-12-15)

- No site's macro differs from ours; the 31 asserts of ours that no build covers are all in Tribes' text.
- Restored from them: `StreamIO::writeString`'s `AssertWarn` (12 builds, two of Phoenix, line 149); the
  second heap check of `~DataChunker` and `~StringTable` ("Heap corrupt", TexTable, lines 25/27 and 97/99;
  its code is `call heapcheck; inc eax; setne`, the call inside the assert, which is why the game has no
  call); `writeHuffBuffer`'s two `AssertWarn`s (Zed, zedLight, Tribes); `HuffWrap`'s constructor in the
  class body; `itrlighting.cpp` without `console.h` (every site was one line low).
- `persist.h`: the three Phoenix builds have its asserts on lines 221/224, ours now too (a `dumpAll`
  declaration that was no part of the studio's text is gone).
- `bitstream.h`: Zed, zedLight and Tribes have 86/96. Ours has a one-line stand-in the 1.003 build needs
  (`hasError`, under `#if STARSIEGE_VERSION < 1004`): five frames of `simVolumetric.cpp` are 4 bytes
  larger with one member more declared in `BitStream`, and 1.003's are the larger ones, 1.004's the
  smaller. What 1.003's class declared there is not known.
- Still off, the cause forced by the bytes or not known: `stringTable.cpp`'s head (7 lines longer than
  TexTable's before `~DataChunker`), `ts_camera`, `bitstream.cpp` from line 338 on, and the files
  `../RemapArt/README.md` lists.
- Class sizes: the type descriptors of TexTable and RemapArt give every class they share with the game the
  size the 1.003 game's own descriptors give: no debug-only data members.
