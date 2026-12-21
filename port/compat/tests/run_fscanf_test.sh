#!/bin/sh
# Gate for port_fscanf/port_vfscanf (borland_float.c): fscanf_test.c built by Borland C++ 5.02 and by clang +
# borland_float.c (-include borland_float.h), both read the same files (LSMapper.cpp's formats and fgets loop, CR LF, LF,
# short file, bad token, EOF inside a token, lone CR, ^Z, 0xFF and 0 bytes, binary mode) under wine; outputs diffed.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_fscanf_test.sh OUTDIR    last line: fscanf_test: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT/fs"; cd "$OUT"
cp "$HERE/fscanf_test.c" .
"$BCC32" -WC -5 -O2 -a4 -ff fscanf_test.c > bcc_fscanf.log 2>&1
F="-O2 -march=pentium -static -fno-strict-aliasing -fwrapv -ffp-contract=off -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_float.c" -o borland_float.o
"$LLVM/i686-w64-mingw32-clang" $F -include borland_float.h fscanf_test.c borland_float.o -o fscanf_clang.exe
WINEDEBUG=-all timeout 60 wine fscanf_test.exe setup
WINEDEBUG=-all timeout 60 wine fscanf_test.exe run | tr -d '\r' > fscanf_borland.txt
WINEDEBUG=-all timeout 60 wine fscanf_clang.exe run | tr -d '\r' > fscanf_clang.txt
echo "fscanf_test: $(wc -l < fscanf_borland.txt) lines Borland, $(wc -l < fscanf_clang.txt) lines clang"
if diff fscanf_borland.txt fscanf_clang.txt; then echo "fscanf_test: IDENTICAL"; else echo "fscanf_test: DIFFERENT"; exit 1; fi
