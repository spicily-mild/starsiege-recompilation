#!/bin/sh
# heapcheck() and the <alloc.h> constants: heap_test.c built by bcc32 and by clang + borland_rtl.c, run under wine, diffed.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_heap_test.sh OUTDIR    last line: heap_test: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/heap_test.c" .
"$BCC32" -WC -5 -O2 heap_test.c > bcc_heap.log 2>&1
F="-O2 -march=pentium -static -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang" $F -include malloc.h heap_test.c borland_rtl.o -o heap_clang.exe
WINEDEBUG=-all timeout 60 wine heap_test.exe | tr -d '\r' > heap_borland.txt
WINEDEBUG=-all timeout 60 wine heap_clang.exe | tr -d '\r' > heap_clang.txt
echo "heap_test: $(wc -l < heap_borland.txt) lines Borland, $(wc -l < heap_clang.txt) lines clang"
if diff heap_borland.txt heap_clang.txt; then echo "heap_test: IDENTICAL"; else echo "heap_test: DIFFERENT"; exit 1; fi
