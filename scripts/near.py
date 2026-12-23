"""DIFF functions that are nearly there, from a score file written by scripts/score.py:

    PYTHONPATH=. python3 scripts/score.py /dev/shm/now.json && python3 scripts/near.py /dev/shm/now.json [N] [--max-pass K]

First the ones that differ in layout only (every instruction is right once stack offsets, labels
and addresses are ignored: the frame or a declaration order is wrong), then the ones within three
instructions of that, then 4 to 10 and 11 to 25 short.  Largest first.

Each line carries the function's pass count, read from the `// OPEN` line in its outline item (the
lines `ssm outline FILE` gives it: the comment block, marker and OPEN line above the definition,
and the definition): `// OPEN (pass N, <model>): ...` is N, a plain `// OPEN: ...` is 1, none is 0.
`--max-pass K` lists only the functions with at most K passes (0: the ones nobody has tried)."""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import asm, units                               # noqa: E402
from ssm.config import Config                             # noqa: E402

PASS = re.compile(r"//\s*OPEN\s*\(\s*pass\s+(\d+)", re.I)
PLAIN = re.compile(r"//\s*OPEN\b")

ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
ap.add_argument("score"); ap.add_argument("n", type=int, nargs="?", default=25)
ap.add_argument("--max-pass", type=int, metavar="K", help="only functions with at most K passes")
a = ap.parse_args()

cfg = Config()
src = {os.path.splitext(os.path.relpath(s, cfg.src))[0]: s for s in cfg.sources()}
_files = {}


def outline(label):
    """label -> (source lines, the outline's function items), read once."""
    if label not in _files:
        try:
            with open(src[label], newline="", encoding="latin-1") as f:
                text = f.read()
            _files[label] = (text.split("\n"), [it for it in units.items(text) if it.kind == "func"])
        except (KeyError, OSError, units.ParseError):
            _files[label] = ([], [])
    return _files[label]


def passes(k, v):
    """How many passes the function has had, from the `// OPEN` line in its outline item."""
    label, sym = k.split("|", 1)
    lines, its = outline(label)
    line = v[6] if len(v) > 6 else 0
    hit = [it for it in its if line and it.first <= line <= it.last]
    if not hit:                                           # an older score file, or no line record: by name
        name = asm.pretty(sym)
        hit = [it for it in its if it.name == name] or [it for it in its if it.name.split("::")[-1] == name.split("::")[-1]]
        if len(hit) != 1:
            return 0
    it = hit[0]
    # the item, and above it what is no code: comments, blank and preprocessor lines (an OPEN line
    # written above a function's `#define`s is outside its outline item), up to the code before it
    first = it.first
    while first > 1 and (lambda t: not t or t.startswith(("//", "#")))(lines[first - 2].strip()):
        first -= 1
    n = 0
    for l in lines[first - 1:it.last]:
        m = PASS.search(l)
        if m:
            n = max(n, int(m.group(1)))
        elif PLAIN.search(l):
            n = max(n, 1)
    return n


d = json.load(open(a.score))["diff"]
rows = [(v[5], k, v, passes(k, v)) for k, v in d.items() if len(v) > 5]
if a.max_pass is not None:
    rows = [r for r in rows if r[3] <= a.max_pass]
lay = sorted((r for r in rows if r[2][4] >= r[2][2] and r[2][1] < r[2][2]), reverse=True)
near = sorted((r for r in rows if 0 < r[2][2] - r[2][4] <= 3), reverse=True)
far = sorted((r for r in rows if 3 < r[2][2] - r[2][4] <= 10), reverse=True)
further = sorted((r for r in rows if 10 < r[2][2] - r[2][4] <= 25), reverse=True)

if a.max_pass is not None:
    print("functions with at most %d pass%s" % (a.max_pass, "" if a.max_pass == 1 else "es"))
for title, rs in (("layout only", lay), ("within 3 instructions, layout ignored", near),
                  ("4 to 10 instructions short, layout ignored", far),
                  ("11 to 25 instructions short, layout ignored", further)):
    print("%s: %d functions, %d bytes, %d already passed over (pass >= 1)" % (title, len(rs), sum(r[0] for r in rs), sum(1 for r in rs if r[3])))
    for size, k, v, p in rs[:a.n]:
        label, sym = k.split("|", 1)
        path = os.path.relpath(src[label], cfg.root) if label in src else "src/%s.cpp" % label
        print("  pass %d  0x%08x %5d B  exact %4d, layout-blind %4d of %-4d  %s  %s" % (p, v[0], size, v[1], v[4], v[2], path, sym))
