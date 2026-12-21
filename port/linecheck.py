"""linecheck.py REF FILE...: the line rule of guard.py, checked. For every line OUTSIDE an
#ifdef __clang__ ... #else ... #endif block, its effective __LINE__ (honouring #line) must equal the line
number the same text has in git REF (effective there too) (the upstream tree, e.g. ac373bc). Run from the repository root.
Prints one row per file and exits 1 if any line is shifted. Blank lines are skipped; a non-blank line whose text is not found within 60 lines
of its number counts as edited in place (not a shift). Lines inside a block (either branch) are not
compared: their numbers move by design. Gate: it found the +5 and +17 shifts in gOGLFn.cpp (1492 lines incl. blank
ones) and 0 after the fix. It reads blocks as port/linefix.py does: `#ifndef __clang__` blocks and nested #if counted,
a `#line` in the branch clang skips not counted (an earlier reading took MDFmem.cpp's #else `#line 539` as clang's)."""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from linefix import parse, branches, LINE
def outside(lines):
    """effective number -> text of every line outside a block, as clang numbers it: '#ifdef __clang__' and
    '#ifndef __clang__' blocks with nesting counted, a '#line' inside the branch clang skips not counted."""
    out = {}; cur = 1
    for t in parse(lines):
        if t[0] == 'out':
            l = lines[t[1]]; m = LINE.match(l)
            if m: cur = int(m.group(1)); continue
            out[cur] = l.rstrip(b'\r'); cur += 1
        else:
            _, (ca, cb) = branches(t)
            for x in range(t[1], t[3] + 1):
                m = LINE.match(lines[x])
                cur = int(m.group(1)) if (m and ca <= x < cb) else cur + 1
    return out
ref = sys.argv[1]; bad_total = 0
for f in sys.argv[2:]:
    new = open(f, 'rb').read().split(b'\n')
    old = subprocess.run(['git', 'show', ref + ':' + f], capture_output=True, check=True).stdout.split(b'\n')
    o = outside(old)   # the as-received tree has #line directives of its own
    n = outside(new)
    diff = [k for k, t in n.items() if o.get(k) != t and t.strip()]
    # shifted: the same text sits within 60 lines of where it should be (a moved line);
    # otherwise the line was edited in place, which keeps every number (no line rule issue).
    bad = sorted(k for k in diff if any(o.get(k + d) == n[k] for d in range(-60, 61) if d))
    bad_total += len(bad)
    print(f'{f}: {len(n)} lines outside blocks, {len(bad)} shifted, {len(diff) - len(bad)} edited in place'
          + (f', first shifted {bad[:6]}' if bad else ''))
sys.exit(1 if bad_total else 0)
