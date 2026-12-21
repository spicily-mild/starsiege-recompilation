#!/bin/sh
# Gate for the bitfield layout: bitfield_test.cpp (the three bitfield structs of the 1.004 headers: itrgeometry.h
# Surface and BSPLeafEmpty, p_edge.h span_t) built by Borland C++ 5.02 (-a4) and by clang (-fpack-struct=4, the MinGW MS
# bitfield layout); sizes, offsets and the byte image of each field at its maximum, diffed.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_bitfield_test.sh OUTDIR    last line: bitfield_test: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/bitfield_test.cpp" .
"$BCC32" -WC -5 -O2 -a4 -ff -k- -x- -pr -Jg -V -P bitfield_test.cpp > bcc_bitfield.log 2>&1
"$LLVM/i686-w64-mingw32-clang++" -O2 -march=pentium -static -fpack-struct=4 bitfield_test.cpp -o bitfield_clang.exe
WINEDEBUG=-all timeout 60 wine bitfield_test.exe | tr -d '\r' > bitfield_borland.txt
WINEDEBUG=-all timeout 60 wine bitfield_clang.exe | tr -d '\r' > bitfield_clang.txt
echo "bitfield_test: $(wc -l < bitfield_borland.txt) lines Borland, $(wc -l < bitfield_clang.txt) lines clang"
if diff bitfield_borland.txt bitfield_clang.txt; then echo "bitfield_test: IDENTICAL"; else echo "bitfield_test: DIFFERENT"; exit 1; fi
