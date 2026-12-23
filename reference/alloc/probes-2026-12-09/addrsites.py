#!/usr/bin/env python3
"""Which front-end site built each address-of node that reaches the IR and marks a variable address-taken.

bcc32's front end has one tree opcode for an address, 0x37.  The tree-to-IR converter (0x40b728, jump table
0x40b7c7) turns a 0x37 node into IR node 0x1a at 0x40be43 and calls 0x4099f0, which follows member sub-records
to their base and sets `rec+1 |= 0x20` at 0x409a0e: the one writer of the address-taken bit a pointer or
integer variable reaches from C++ (reference/BCC32-ALLOCATOR.md, "Every writer").  Every 0x37 node is made by
`mov ax,0x37` and a call of the node builder 0x441600 (or 0x43b1ac / 0x43cc94, which wrap it), at the sites in
SITES.  This script compiles a probe under the debugger and prints, per function, each 0x37 node made (the
site), each one converted to the IR (`IR`, with the site that made it, or `copy` when no site in SITES made
that node: a tree copy), and each record marked (`MARK name`).

usage: addrsites.py FILE.cpp [FUNCSUBSTR...] [--asm]
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv]
os.chdir(ROOT)
from ssm import alloc, config, live  # noqa

# (the `mov ax,0x37`, the address after the builder call that returns the node in EAX)
SITES = [
    (0x42d947, 0x42d950), (0x42dacf, 0x42dad8), (0x42dbde, 0x42dbe7), (0x42dc54, 0x42dc5d), (0x431f46, 0x431f4f),
    (0x435fc4, 0x435fcd), (0x436360, 0x436369), (0x43643c, 0x436445), (0x437611, 0x43761a), (0x438468, 0x438471),
    (0x4384c0, 0x4384c9), (0x4384f5, 0x4384fe), (0x43970e, 0x439717), (0x43abf0, 0x43abf9), (0x43b0e4, 0x43b0ed),
    (0x43b769, 0x43b772), (0x43b7ad, 0x43b7bc), (0x4404c1, 0x4404ca), (0x44050c, 0x440515), (0x4433cb, 0x4433d4),
    (0x452bcb, 0x452bd4), (0x462d84, 0x462d8d), (0x462fe5, 0x462fee), (0x465fa4, 0x465fad), (0x466235, 0x46623e),
    (0x468e49, 0x468e52), (0x46988b, 0x469894), (0x46a2f1, 0x46a2fa), (0x46a356, 0x46a35f), (0x46a394, 0x46a39d),
    (0x46a5c2, 0x46a5cb), (0x46aaef, 0x46aaf8), (0x46abc3, 0x46abcc), (0x46abfe, 0x46ac07), (0x47280e, 0x472817),
]


def gdb_text():
    g = []
    for site, ret in SITES:
        g.append("break *0x%x\ncommands\nsilent\nprintf \"MK %x %%x\\n\", $eax\ncontinue\nend\n" % (ret, site))
    g.append(r"""break *0x40be43
commands
silent
printf "IR %x\n", $esi
continue
end
break *0x409a0e
commands
silent
printf "MARK %s\n", (((unsigned char*)$eax)[0x1c] > 0x20 && ((unsigned char*)$eax)[0x1c] < 0x7f ? (char*)($eax+0x1c) : "-")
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
    return "".join(g)


def main():
    cfg = config.Config()
    src = os.path.abspath(sys.argv[1])
    want = [a for a in sys.argv[2:] if not a.startswith("--")]
    out = os.path.join(cfg.work, "probe-out", os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, gdb_text())
    msgs = [x for x in log.split("\n") if re.search(r"\b(Error|Warning) ", x)]
    for x in msgs:
        print(x.strip())
    if not produced:
        if not msgs:
            print(log[-2000:])
        return
    asm = open(produced, errors="replace").read()
    procs = live.procs(asm)
    made = {}
    blocks, cur = [], []
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "MK":
            made[f[2]] = f[1]
            cur.append("  made  0x37 at 0x%s" % f[1])
        elif f[0] == "IR":
            cur.append("  IR    0x37 node from %s" % ("0x" + made[f[1]] if f[1] in made else "copy (no site)"))
        elif f[0] == "MARK":
            cur.append("  MARK  %s" % f[1])
        elif f[0] == "FN":
            blocks.append(cur)
            cur = []
    for k, (name, body, _) in enumerate(procs):
        if want and not any(w in name for w in want):
            continue
        print("=" * 80)
        print(name)
        for x in (blocks[k] if k < len(blocks) else ["  (no allocator run)"]):
            print(x)
        if "--asm" in sys.argv:
            for x in (body.split("\n") if isinstance(body, str) else body):
                x = x.rstrip()
                if x.strip() and not x.strip().startswith(";"):
                    print("     ", x)


main()
