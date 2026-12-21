#!/bin/sh
# Gate for port_rtti_name.cpp: rtti_test.cpp built by Borland C++ 5.02 and by clang + port_rtti_name.cpp, run under
# wine (console), outputs diffed.  usage: sh run_rtti_test.sh OUTDIR    last line: rtti_test: IDENTICAL
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/rtti_test.cpp" .
"$BCC32" -WC -5 -O2 rtti_test.cpp > bcc_rtti.log 2>&1
F="-O2 -march=pentium -static -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang++" $F -c "$HERE/../port_rtti_name.cpp" -o port_rtti_name.o
"$LLVM/i686-w64-mingw32-clang++" $F -Wno-everything rtti_test.cpp port_rtti_name.o -o rtti_clang.exe
WINEDEBUG=-all timeout 60 wine rtti_test.exe | tr -d '\r' > rtti_borland.txt
WINEDEBUG=-all timeout 60 wine rtti_clang.exe | tr -d '\r' > rtti_clang.txt
echo "rtti_test: $(wc -l < rtti_borland.txt) lines Borland, $(wc -l < rtti_clang.txt) lines clang"
if diff rtti_borland.txt rtti_clang.txt; then echo "rtti_test: IDENTICAL"; else echo "rtti_test: DIFFERENT"; exit 1; fi
