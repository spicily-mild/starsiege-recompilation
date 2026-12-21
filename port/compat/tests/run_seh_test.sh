#!/bin/sh
# Test of the guarded block (borland_rtl.c port_seh_begin/port_seh_end, ssCpuPreferences.cpp) with the handler filter as
# it is: seh_test.c built by clang + borland_rtl.c, run under wine, output compared with the expected text below.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_seh_test.sh OUTDIR    last line: seh_test: AS EXPECTED
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
mkdir -p "$OUT"; cd "$OUT"
F="-O2 -march=pentium -static -I$HERE/.."
"$LLVM/i686-w64-mingw32-clang" $F -c "$HERE/../borland_rtl.c" -o borland_rtl.o
"$LLVM/i686-w64-mingw32-clang" $F "$HERE/seh_test.c" borland_rtl.o -o seh_test.exe
WINEDEBUG=-all timeout 60 wine seh_test.exe | tr -d '\r' > seh_out.txt
cat > seh_expected.txt <<'X'
no fault: not taken ok=1 owner saw
access violation: taken ok=0 owner saw
access violation: taken ok=0 owner saw
no fault: not taken ok=1 owner saw
OutputDebugString: not taken ok=1 owner saw 40010006
0xE06D7363 throw: not taken ok=1 owner saw e06d7363
0x80000003 breakpoint: not taken ok=1 owner saw 80000003
0x80000001 guard page: not taken ok=1 owner saw 80000001
divide by zero: taken ok=0 owner saw
no fault: not taken ok=1 owner saw
0xC0000005 raised outside a block: owner saw c0000005
X
if diff seh_expected.txt seh_out.txt; then echo "seh_test: AS EXPECTED"; else echo "seh_test: DIFFERENT"; exit 1; fi
