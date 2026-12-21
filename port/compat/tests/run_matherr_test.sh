#!/bin/sh
# Math error reports: matherr_test.c built by bcc32 (cw32mt, Borland's __matherr and _ErrorMessage) and by clang +
# borland_float.c + borland_rtl.c (port_start_1004 -> port_error_message, its box branch captured, no window), both run
# under wine.  Checks: (1) return values, errno and the report text of 18 calls IDENTICAL; (2) every box of the clang
# build has hwnd NULL, the exe's own name as title and flags 0x12010 (MB_TASKMODAL | MB_ICONSTOP | MB_SETFOREGROUND,
# 1.004 0x6d4294-0x6d42a5 with mbModalFlag 0x6d41f0 on NT): AS EXPECTED.
# Stable branch (math-error freeze fix): both builds use the game's logger (Borland: its own _matherr, clang:
# ssMathErrLog through port_matherr_log), so (1) also compares the LOG lines, standard error is empty in both, and
# (2) expects NO box (the port_error_message box replica is still compared with Borland's by float_gate.py).
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_matherr_test.sh OUTDIR
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/matherr_test.c" .
"$BCC32" -WC -5 -O2 -a4 -ff matherr_test.c > bcc_matherr.log 2>&1
F="-O2 -march=pentium -static -fno-strict-aliasing -fwrapv -ffp-contract=off -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_float.c" -o borland_float.o
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang" $F -include borland_float.h matherr_test.c borland_float.o borland_rtl.o -o matherr_clang.exe
WINEDEBUG=-all timeout 60 wine matherr_test.exe > b_out.txt 2> b_err.txt
# the box title is the exe name from an 80-byte GetModuleFileNameA: run the clang exe from a short path
SH=$(mktemp -d /tmp/mt.XXXXXX); cp matherr_clang.exe "$SH/"
(cd "$SH" && WINEDEBUG=-all timeout 60 wine matherr_clang.exe) > c_raw.txt 2> c_err.txt
rm -f "$SH/matherr_clang.exe"; rmdir "$SH"
tr -d '\r' < b_out.txt > b.txt
tr -d '\r' < c_raw.txt | grep -v '^BOX ' > c.txt
tr -d '\r' < c_raw.txt | grep '^BOX ' > c_box.txt || true
echo "matherr_test: $(grep -c errno b.txt) calls, $(tr -s '\r\n' '\n\n' < b_err.txt | grep -c .) Borland reports, $(wc -l < c_box.txt) boxes"
if diff b.txt c.txt && cmp b_err.txt c_err.txt; then echo "matherr_test values and text: IDENTICAL"; else echo "matherr_test values and text: DIFFERENT"; fail=1; fi
nb=$(wc -l < c_box.txt); ok=$(grep -c '^BOX 00000000|matherr_clang.exe|0x12010$' c_box.txt || true)
if [ "$nb" = 0 ] && [ "$ok" = 0 ]; then echo "matherr_test box: AS EXPECTED"; else echo "matherr_test box: DIFFERENT"; cat c_box.txt; fail=1; fi
nl=$(grep -c '^LOG ' b.txt || true); echo "matherr_test logger lines: $nl (Borland _matherr)"; [ "$nl" -gt 0 ] || fail=1
exit ${fail:-0}
