#!/bin/sh
# Builds compat_test.cpp with Borland C++ 5.02 ($BCC32) and with clang + the compat
# objects, runs both under wine and diffs.  Also builds rtl_probe.c both ways (the measurement behind the notes).
# usage: sh run_compat_test.sh OUTDIR   (OUTDIR: a scratch folder)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/compat_test.cpp" "$HERE/rtl_probe.c" .
"$BCC32" -WC -5 -O2 -ff compat_test.cpp > bcc_compat.log 2>&1
"$BCC32" -WC -5 -O2 -ff rtl_probe.c > bcc_probe.log 2>&1
F="-O2 -march=pentium -static -fno-strict-aliasing -fwrapv -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang++" $F -c "$HERE/../port_rtti_name.cpp" -o port_rtti_name.o
"$LLVM/i686-w64-mingw32-clang++" $F compat_test.cpp borland_rtl.o port_rtti_name.o -o compat_clang.exe
"$LLVM/i686-w64-mingw32-clang" $F rtl_probe.c -o probe_clang.exe
WINEDEBUG=-all timeout 60 wine compat_test.exe | tr -d '\r' > compat_borland.txt
WINEDEBUG=-all timeout 60 wine compat_clang.exe | tr -d '\r' > compat_clang.txt
for m in mask chop; do
  WINEDEBUG=-all timeout 60 wine rtl_probe.exe $m | tr -d '\r' > probe_borland_$m.txt
  WINEDEBUG=-all timeout 60 wine probe_clang.exe $m | tr -d '\r' > probe_clang_$m.txt
done
echo "compat_test: $(wc -l < compat_borland.txt) lines Borland, $(wc -l < compat_clang.txt) lines clang"
if diff compat_borland.txt compat_clang.txt; then echo "compat_test: IDENTICAL"; else echo "compat_test: DIFFERENT"; exit 1; fi
