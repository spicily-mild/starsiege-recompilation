#!/bin/sh
# Gate for findfirst/findnext/struct ffblk of borland_rtl.c: ff_test.c built by Borland C++ 5.02 and by clang + borland_rtl.c,
# both list one folder (long, hidden, system, read-only, archive files, a hidden folder) under wine; outputs diffed.
# usage: sh run_ff_test.sh OUTDIR    last line: ff_test: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT/dir"; cd "$OUT"
cp "$HERE/ff_test.c" .
"$BCC32" -WC -5 -O2 ff_test.c > bcc_ff.log 2>&1
F="-O2 -march=pentium -static -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang" $F -include "$HERE/../borland_rtl.h" ff_test.c borland_rtl.o -o ff_clang.exe
W=$(winepath -w "$OUT/dir" 2>/dev/null)
WINEDEBUG=-all timeout 60 wine ff_test.exe setup "$W"
WINEDEBUG=-all timeout 60 wine ff_test.exe list "$W" | tr -d '\r' > ff_borland.txt
WINEDEBUG=-all timeout 60 wine ff_clang.exe list "$W" | tr -d '\r' > ff_clang.txt
echo "ff_test: $(wc -l < ff_borland.txt) lines Borland, $(wc -l < ff_clang.txt) lines clang"
if diff ff_borland.txt ff_clang.txt; then echo "ff_test: IDENTICAL"; else echo "ff_test: DIFFERENT"; exit 1; fi
