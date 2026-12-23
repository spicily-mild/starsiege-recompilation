# TexTable.exe: what a 1999 tool build says about the engine's source

`<game>/TexTable.exe` ships with the original game: 125,952 bytes, linked
1999-05-06 (a month before `Starsiege.exe`, 1999-06-07) with the same Borland C++ 5.02 toolchain,
from the same engine tree (`D:\Phoenix\Inc\...`). Unlike the game it was built with asserts on, so
it names things the game's image does not.

Files here (written by `extract.py`; rerun it to regenerate):

- `asserts.tsv`: 69 assert sites: the address of the code that raises it in TexTable.exe, the
  source file and line number the assert stood on, and its message (`Class::function: text`).
  46 distinct messages. Eight sites have no line (the constant was not found near the call).
- `sources.txt`: the 20 source paths named in the image: `blkstrm`, `filrstrm`, `filwstrm`,
  `g_barray`, `g_bitmap`, `g_font`, `g_pal`, `PERSIST`, `resManager`, `streamio`, `stringTable`,
  `ts_material`, `TexTable` and the headers `tvector.h`, `ts_Material.h`, `persist.h`.
- `strings.txt`: every other printable string (337).

What it is good for:

- **Line numbers of the 1999 source.** `BlockStream::write: Stream not open` stood on line 129 of
  `blkstrm.cpp`; in our file it is on line 131. A function whose asserts sit at the same distances
  as ours has the same statements between them; a different distance says lines were added or
  removed there.
- **Names and assert texts** of the stream, bitmap, font, palette, persistence, resource-manager
  and material code as it was in 1999, where the game image has only compiled-out asserts.
- **Which `Vector<T>` members the tool instantiated** (`tvector.h` asserts appear once per
  instance).

Limits: engine modules only (no game code); the code is not optimised as the game's is (standard
stack frames throughout), so its bytes are not a model for matching, only its text and layout.
Three sibling tools (`VT.EXE`, `mpMerger.exe`, `zedLight.exe`) exist only in the Tribes source
trees on this machine (1998-11 to 1999-02 builds of the Tribes-era engine), not in the original
game folder; `extract.py` works on them unchanged.

`lines.py` checks our source against these line numbers and `../RemapArt`'s (a second tool build with
asserts on, 209 sites): `python3 reference/TexTable/lines.py [FILE ...]`; `../RemapArt/README.md` has what it showed.
