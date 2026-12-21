#!/bin/sh
# Gate for the for-loop scope: forscope_test.cpp built by Borland C++ 5.02 with the game flags and by clang; both must
# print j=1, i=100, k=42 (ISO scope: after the loop the name means the outer local, the global, the member), and
# forscope_err.cpp (reads the for variable after its loop) must fail under Borland.
# usage: WINEPREFIX=<borland-wine-prefix> BCC32=<bcc32-command> sh run_forscope_test.sh OUTDIR    last line: forscope_test: AS EXPECTED
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?OUTDIR}
BCC32=${BCC32:-bcc32}   # a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper)
LLVM=${LLVM:-$(dirname "$(command -v i686-w64-mingw32-clang)")}   # llvm-mingw bin folder
FL="-5 -O2 -a4 -ff -k- -x- -pr -Jg -V -P"
mkdir -p "$OUT"; cd "$OUT"
cp "$HERE/forscope_test.cpp" "$HERE/forscope_err.cpp" .
rm -f forscope_test.exe forscope_err.exe
"$BCC32" -WC $FL forscope_test.cpp > bcc_forscope.log 2>&1
"$BCC32" -WC $FL forscope_err.cpp > bcc_forscope_err.log 2>&1 || true
"$LLVM/i686-w64-mingw32-clang++" -O2 -static forscope_test.cpp -o forscope_clang.exe
printf 'after-loop j=1\nafter-loop i=100\nmember k: 42\n' > expected.txt
WINEDEBUG=-all timeout 60 wine forscope_test.exe | tr -d '\r' > forscope_borland.txt
WINEDEBUG=-all timeout 60 wine forscope_clang.exe | tr -d '\r' > forscope_clang.txt
ok=1
diff expected.txt forscope_borland.txt || ok=0
diff expected.txt forscope_clang.txt || ok=0
if [ -f forscope_err.exe ] || ! grep -q "Undefined symbol 'q'" bcc_forscope_err.log; then echo "forscope_err compiled or no 'Undefined symbol q'"; ok=0; fi
if [ $ok = 1 ]; then echo "forscope_test: AS EXPECTED"; else echo "forscope_test: DIFFERENT"; exit 1; fi
