#!/bin/sh
# The whole gate of the clang port in one run: clang check/objs/link, the line rule, the Borland proof (the same src/
# must still build byte-identical to 1.004), the runtime tests and the float gate.  One line per step in OUTDIR/rc.txt,
# one log per step beside it.  About 10 minutes.
#
# usage: sh port/gate.sh OUTDIR
# environment (see port/README.md):
#   STARSIEGE_CLANG_CXX, STARSIEGE_CLANG_OUT, STARSIEGE_ASMBASE   for port/build.py
#   BCC32, LLVM, WINEPREFIX                                       for the runtime tests
#   UPSTREAM_REF    the upstream commit the line rule compares against (default ac373bc; fetch upstream first)
#   BORLAND_TREE    an ssm-ready copy of this repository for the Borland proof (reference/exe/, the rbobj objects,
#                   .tools/darkstar/ and an ssm config named by SSM_CONFIG); src/ is copied into it.  Unset: skipped.
set -u
T=$(cd "$(dirname "$0")/.." && pwd)
O=${1:?usage: gate.sh OUTDIR}
mkdir -p "$O/t"; O=$(cd "$O" && pwd); : > "$O/rc.txt"
REF=${UPSTREAM_REF:-ac373bc}
OUT=${STARSIEGE_CLANG_OUT:-$T/build/clang}
cd "$T" || exit 2
for s in check objs link; do python3 -I port/build.py $s > "$O/$s.log" 2>&1; echo "$s rc $?" >> "$O/rc.txt"; done
python3 -I port/linecheck.py "$REF" $(git diff --name-only "$REF" -- src) > "$O/linecheck.log" 2>&1; echo "linecheck rc $?" >> "$O/rc.txt"
if [ -n "${BORLAND_TREE:-}" ]; then
  rsync -a src/ "$BORLAND_TREE/src/"; echo "rsync rc $?" >> "$O/rc.txt"
  cd "$BORLAND_TREE" || exit 2
  for s in scan link image; do sh bin/ssm --build 1004 $s > "$O/bc_$s.log" 2>&1; echo "bc_$s rc $?" >> "$O/rc.txt"; done
  cd "$T" || exit 2
else
  echo "borland skipped (BORLAND_TREE not set)" >> "$O/rc.txt"
fi
for t in port/compat/tests/run_*.sh; do n=$(basename "$t" .sh); mkdir -p "$O/t/$n"; sh "$t" "$O/t/$n" > "$O/test_$n.log" 2>&1; echo "$n rc $?" >> "$O/rc.txt"; done
python3 -I port/compat/tests/float_gate.py "$O/float_gate_out" --n 100000 > "$O/float_gate.log" 2>&1; echo "float_gate rc $?" >> "$O/rc.txt"
sha256sum "$OUT/out/Starsiege_1004_clang.exe" "$OUT/out/Starsiege_1004_clang.map" >> "$O/rc.txt" 2>&1
echo DONE >> "$O/rc.txt"
