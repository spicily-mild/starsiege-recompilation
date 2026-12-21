# -fpack-struct=4 and the MinGW headers

The game is built by Borland with `-a4`, and the Borland branch of many headers says `#pragma option -a4` (clang ignores it).
`build.py` passes `-fpack-struct=4` for the same effect. Question: does that flag also change the Windows and C runtime structs?

**Measured:** `notes/packtest.cpp` (windows.h, mmsystem, mmreg, commdlg, winsock, sys/stat, io, direct, time, GL, vfw, shlobj,
process) compiled twice with llvm-mingw 20261202 (clang 23, i686-w64-mingw32), `-std=gnu++98 -fms-extensions -fsyntax-only
-Xclang -fdump-record-layouts-complete -Xclang -fdump-record-layouts-simple`, once without and once with `-fpack-struct=4`;
3390 records each, **100 records change size or field offsets** with the flag. The MinGW headers' own pragmas do not protect them.
Examples (bytes, natural -> pack 4): `struct _stat64` 56 -> 52, `struct _stat32i64` 48 -> 40, `__finddata64_t` 304 -> 296,
`_finddata64i32_t` 296 -> 292, `timespec` 16 -> 12, `FILE_BASIC_INFO` 40 -> 36, `QUOTA_LIMITS` 32 -> 28, `tagGESTUREINFO`
48 -> 40, `JOBOBJECT_*`, `DISK_*`/`PARTITION_*`/`DRIVE_LAYOUT_*` (winioctl), `RPC_EXTENDED_ERROR_INFO`.
Unchanged by the flag (sizes as measured): `WIN32_FIND_DATAA` 320, `MSG` 28, `WAVEFORMATEX` 18, `OPENFILENAMEA` 88,
`struct stat` 48 (UCRT, 64-bit time_t), `LARGE_INTEGER` 8 (its alignment drops from 8 to 4).

**What the compat header does:** `compat/borland_compat.h` (force-included first) includes `windows.h` (full, not lean),
`mmsystem.h` and the CRT headers the game uses inside `#pragma pack(push, 8)` / `#pragma pack(pop)`; their include guards keep
them from being parsed again at 4 later. Static asserts at its end check `LARGE_INTEGER` (size 8, alignment 8),
`WIN32_FIND_DATAA`, `MSG`, `WAVEFORMATEX`, `OPENFILENAMEA`, `struct stat`, `struct _stat64` (56), `_finddata64i32_t` (296),
`timespec` (16), `FILE_BASIC_INFO` (40), `QUOTA_LIMITS` (32). All pass in every file that compiles (measured: 493 of 537).

**Not covered:** a system header that the compat header does not pre-include and that holds 8-byte members (e.g. a header a
.cpp includes on its own: ole2, winsock2, dbghelp). A colleague who adds such an include adds it to the pre-include list.
The in-tree DirectX headers (`engine/DirectX/inc`: ddraw, dsound, dinput, d3dtypes) are compiled at pack 4, as Borland did.

Reproduce: `clang++ ... packtest.cpp` twice as above, then compare the `Type:` blocks' `Size:` and `FieldOffsets:` lines.
