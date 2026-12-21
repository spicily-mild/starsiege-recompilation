#!/usr/bin/env python3
"""Every counted use of named records, with the block weight and the counting walk's case that made it.

The counting walk (0x40dd48) dispatches by the first byte of what it is given through the table at 0x48dec4:
a record (kind 0, 1, 2, 3, 7) goes to 0x40de98, which adds the block weight 0x49f6a8 to the record's entry.
So every counted use of a variable is a call of 0x40de98; the case that reached it is the dispatcher's caller
(`[esp+8]` at 0x40de98's entry: the dispatcher pushed ebx), or 0x40de98's own caller when called directly
(0x40e2b2, 0x40e5a8, 0x40eff4).  A local's store destination is added in place (0x40e2d4), and the
case for IR opcode 0x16 (a record plus a constant, 0x40e848) takes a use BACK at 0x40e8a9 when the constant
does not fit in a signed byte.  Both are traced too.

usage: uses.py FILE.cpp NAME[,NAME..] [FUNCSUBSTR] [--cse]  (--cse: also each common subexpression made a temporary, 0x40d88c)
   prints, per allocator run whose uses name one of NAMES: each event in walk order:
   USE  weight caller   (counted)
   LOC  weight          (a local's store destination, 0x40e2d4)
   BACK weight          (taken back, 0x40e8a9)
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv]
os.chdir(ROOT)
from ssm import alloc, config  # noqa

NAME = r'(((unsigned char*)%s)[0x1c] > 0x20 && ((unsigned char*)%s)[0x1c] < 0x7f ? (char*)(%s+0x1c) : "-")'

CASES = {
    0x40e693: "unary (0x36..0x39 load/indirection, 0x51, 0x52, 0x5d, 0x66, 0x81, 0x88: 0x40e67c)",
    0x40e861: "record + constant (0x16..0x18: 0x40e848), the record",
    0x40e2ec: "store destination, not a local (0x1c..0x1f, op=: 0x40e224)",
    0x40e2a1: "store source (0x40e224)",
    0x40e2a8: "store source (0x40e224)",
    0x40e2b7: "store: struct size < 0 (0x40e2b2)",
    0x40e5ad: "0x94 (0x40e58c), direct",
    0x40eff9: "0x9e (0x40efdc), direct",
}


def gdb_text():
    rec = "$eax"
    return (r"""break *0x40de98
commands
silent
printf "USE %d %x %x %s\n", *(int*)0x49f6a8, *(int*)($esp+8), *(int*)$esp, """ + NAME % (rec, rec, rec) + r"""
continue
end
break *0x40e8a9
commands
silent
set $r = *(int*)($edx*4+0x49f75c)
printf "BACK %d %s\n", *(int*)0x49f6a8, """ + NAME % ("$r", "$r", "$r") + r"""
continue
end
break *0x40d88c
commands
silent
set $n = (unsigned char*)$edx
set $a = *(unsigned char**)($edx+0xc)
set $b = *(unsigned char**)($edx+0x10)
printf "CSE %d op=%x a=%x/%x b=%x/%x %s\n", *(int*)0x49f6a8, $n[0], $a, ($a > 0x10000 ? $a[0] : 0), $b, ($b > 0x10000 ? $b[0] : 0), ($b > 0x10000 && $b[0] < 0x14 ? """ + NAME % ("$b", "$b", "$b") + r""" : "-")
continue
end
break *0x411a60
commands
silent
printf "FN\n"
continue
end
continue
""")


def main():
    cfg = config.Config()
    src = os.path.abspath(sys.argv[1])
    names = sys.argv[2].split(",")
    want = sys.argv[3] if len(sys.argv) > 3 else None
    out = os.path.join(cfg.work, "probe-out", "uses-" + os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, gdb_text())
    for x in log.split("\n"):
        if re.search(r"\b(Error) ", x):
            print(x.strip())
    blocks, cur = [], []
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "FN":
            blocks.append(cur)
            cur = []
        elif f[0] in ("USE", "BACK"):
            cur.append(f)
        elif f[0] == "CSE" and "--cse" in sys.argv:
            cur.append(f)
    for k, b in enumerate(blocks):
        allnames = {f[-1] for f in b}
        if want and want not in allnames:
            continue
        ev = [f for f in b if f[-1] in names or f[0] == "CSE"]
        if not [f for f in ev if f[0] != "CSE"]:
            continue
        print("== allocator run %d" % (k + 1))
        tot = {}
        for f in ev:
            w = int(f[1])
            if f[0] == "CSE":
                print("  CSE  %7.3f  %s" % (w / 256, " ".join(f[2:])))
            elif f[0] == "USE":
                caller = int(f[2], 16) if int(f[3], 16) == 0x40dd56 else int(f[3], 16)
                print("  USE  %7.3f  %-8x %s  %s" % (w / 256, caller, f[-1], CASES.get(caller, "")))
                tot[f[-1]] = tot.get(f[-1], 0) + w
            else:
                print("  BACK %7.3f  %s" % (w / 256, f[-1]))
                tot[f[-1]] = tot.get(f[-1], 0) - w + 0
        for n, w in tot.items():
            print("  total %s %.3f (before the takeback's `or 1`)" % (n, w / 256))


main()
