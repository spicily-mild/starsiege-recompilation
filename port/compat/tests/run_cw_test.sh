#!/bin/sh
# The x87 control word: (1) after port_start_1004, port_fpu_set_1004, port_fpu_ftol_1004 it is 0x0f7f (clang build,
# expected text below); (2) the word after pow/exp, Borland's (cw32mt) against the port's: cw_test.c built by bcc32 and by
# clang + borland_float.c + borland_rtl.c, both run under wine, diffed.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_cw_test.sh OUTDIR    last lines: cw_test port: AS EXPECTED / cw_test math: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/cw_test.c" .
"$BCC32" -WC -5 -O2 -a4 -ff cw_test.c > bcc_cw.log 2>&1
F="-O2 -march=pentium -static -fno-strict-aliasing -fwrapv -ffp-contract=off -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_float.c" -o borland_float.o
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang" $F -include borland_float.h cw_test.c borland_float.o borland_rtl.o -o cw_clang.exe
WINEDEBUG=-all timeout 60 wine cw_clang.exe port | tr -d '\r' > cw_port.txt
printf 'port_start_1004: 0x0f7f\nport_fpu_set_1004: 0x0f7f\nport_fpu_ftol_1004: 0x0f7f\n' > cw_port_expected.txt
if diff cw_port_expected.txt cw_port.txt; then echo "cw_test port: AS EXPECTED"; else echo "cw_test port: DIFFERENT"; fail=1; fi
WINEDEBUG=-all timeout 60 wine cw_test.exe math 2>/dev/null | tr -d '\r' > cw_borland.txt
WINEDEBUG=-all timeout 60 wine cw_clang.exe math 2>/dev/null | tr -d '\r' > cw_clang.txt
echo "cw_test math: $(wc -l < cw_borland.txt) lines Borland, $(wc -l < cw_clang.txt) lines clang"
if diff cw_borland.txt cw_clang.txt; then echo "cw_test math: IDENTICAL"; else echo "cw_test math: DIFFERENT"; fail=1; fi
exit ${fail:-0}
