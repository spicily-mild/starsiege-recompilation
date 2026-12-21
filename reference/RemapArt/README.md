# RemapArt.exe: a second 1999 tool build with asserts on

`RemapArt.exe` ("Starsiege Artwork Remapper"; 193,536 bytes, sha256 `18a99f758058...eff303f8`) is a studio
tool linked with the same Borland C++ 5.02 toolchain from the same engine tree (`D:\Phoenix\Inc\...`) as
`TexTable.exe` (`../TexTable/README.md`), and like it built with asserts on. It has no symbols and no debug
section; what it carries is each assert's source file, line and message. Its link time stamp is not a date
(2030). Its tree is a little OLDER than TexTable's: `g_bitmap.cpp` is 3 to 4 lines shorter towards its end
and `resManager.cpp` 8 lines shorter before `unlock`, and our text agrees with TexTable's at both.

Files here, written by `../TexTable/extract.py RemapArt.exe reference/RemapArt`:

- `asserts.tsv`: 209 assert sites (194 with a line), 90 distinct messages.
- `sources.txt`: the 26 source paths named. Beyond TexTable's: `volstrm`, `lzhrstrm`, `lzhwstrm`, `lzhuff`,
  `rlerstrm`, `rlewstrm`, `memstrm`, `filstrm`, `m_qsort`.
- `strings.txt`: every other printable string (418).

## What the two tools say about `src/` (2026-12-12; `python3 reference/TexTable/lines.py`)

The game compiles asserts out, so its bytes say nothing about an assert's text or the line it stands on.
These do:

- Every assert message of both tools is in our source, with the same text.
- In 12 of the 19 files every site stands on the 1999 line once our `//@` marker lines are left out:
  `blkstrm`, `filrstrm`, `filwstrm`, `g_barray`, `g_pal`, `lzhrstrm`, `lzhwstrm`, `memstrm`, `rlerstrm`,
  `rlewstrm`, `streamio`, `tVector.h` (and `g_bitmap` against TexTable).
- `filwstrm.cpp` was one line short of both tools, and that showed a contortion of ours. `AssertISV` is the one
  assert the game compiles in, with `__LINE__`, so the game's own bytes fix the line it stands on. Our
  `//@WRITTEN` marker above `FileWStream::open` had added a line, and a blank line had been deleted further
  down to keep that number. `filstrm.cpp` had the same done twice over: two markers in, a blank line out and
  a two-line string literal joined into one. Both are put right (the markers removed: nothing needs them to
  place the functions; the blank lines and the literal as Tribes' text has them): the game's `__LINE__`, the
  tools' lines and Tribes' text now agree, and both files' first 121 lines are Tribes' text exactly. The
  other files with a marker above an `AssertISV` (`LSMapper.cpp`, where each marker stands in a blank line's
  place, `volstrm.cpp`, `logfile.cpp`, `MDFmem.cpp`) keep the line count by a line whose original content
  is not known.
- Where ours is LONGER, the lines are code the game's bytes require and the tools' tree did not have at that
  place, with our comments on it: `g_font.cpp` +28 is `GFXFont::isValidChar` and its comment block, whole;
  `volstrm.cpp` (+1 to +44) the `" VOL"` volume format's empty block pairs; `persist.cpp` (+11) the
  three-argument `lookupClass` forms; `ts_material.cpp` (+10) the second renderer per material type;
  `resManager.cpp` (+6, +9 against RemapArt) comments.
- Where ours is SHORTER, the 1999 file had lines ours lacks, and nothing says what they were: `ts_material.h`
  6 lines before `MaterialList::getMaterial` (7 before a blank line Tribes has was restored), `ts_material.cpp`
  1 line before `Material::unload`, `resManager.cpp` 2 lines before `unlock` against TexTable (the studio added
  8 there between the two tool builds; ours has 6 of comment). These are in text that is Starsiege's own and
  not in Tribes, so the missing lines are most likely the studio's comments.

Not done, and the larger use of these files: both tools hold UNOPTIMISED engine code with the asserts'
conditions compiled in. Compiled with the tools' flags, our engine files could be matched against them
function by function, as a build of `ssm` (`ssm.json`, `builds`): that would check every assert condition and
every `#ifdef DEBUG` path, which no byte of the game can.
