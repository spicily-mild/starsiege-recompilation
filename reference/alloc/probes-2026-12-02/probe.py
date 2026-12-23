#!/usr/bin/env python3
"""Probe harness: compile a standalone .cpp under the debugger, print per function the table (counted, sorted,
coloured), each record's flags/home, the creator of each entry, and the -S body.
usage: probe.py FILE.cpp [FUNCSUBSTR] [--asm] [--uses]"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith((".cpp", ".tsv")) else a for a in sys.argv]
os.chdir(ROOT)
from ssm import alloc, config, live  # noqa

GDB = alloc._DEFS + r"""
define dumprecs3
  set $r = *(unsigned char**)(*(int*)0x49f280 + 4)
  while $r != 0
    set $t = *(unsigned char**)($r+8)
    printf "R %x %02x %02x %02x %02x %d %d %02x/%d %s\n", $r, $r[0], $r[1], $r[3], $r[4], $r[5], *(int*)($r+12), $t[0], *(int*)($t+4), ($r[0x1c] > 0x20 && $r[0x1c] < 0x7f ? (char*)($r+0x1c) : "-")
    set $r = *(unsigned char**)($r+16)
  end
end
break *0x40de44
commands
silent
printf "ADD %x %x %d %s\n", *(int*)$esp, $eax, *(int*)0x49f754, (((unsigned char*)$eax)[0x1c] > 0x20 && ((unsigned char*)$eax)[0x1c] < 0x7f ? (char*)($eax+0x1c) : "-")
continue
end
""" + ("""
break *0x40de98
commands
silent
printf "USE %x %x %d %s\\n", *(int*)$esp, $eax, *(int*)0x49f6a8, (((unsigned char*)$eax)[0x1c] > 0x20 && ((unsigned char*)$eax)[0x1c] < 0x7f ? (char*)($eax+0x1c) : "-")
continue
end
""" if "--uses" in sys.argv else "") + r"""
break *0x411a60
commands
silent
printf "COUNTED\n"
dumptab
continue
end
break *0x411b43
commands
silent
printf "SORTED\n"
dumptab
continue
end
break *0x419044
commands
silent
printf "COLOURED\n"
dumptab
continue
end
break *0x419145
commands
silent
printf "HOMED\n"
dumprecs3
continue
end
continue
"""


def main():
    cfg = config.Config()
    src = os.path.abspath(sys.argv[1])
    want = [a for a in sys.argv[2:] if not a.startswith("--")]
    out = os.path.join(cfg.work, "probe-out", os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, GDB)
    if not produced:
        print(log[-2000:])
        return
    asm = open(produced, errors="replace").read()
    ps = live.procs(asm)
    names = [p[0] for p in ps]
    bodies = {p[0]: p[1] for p in ps}
    cur, proc, blocks = None, 0, []
    pending, upending = [], []
    sec = None
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "P":
            proc = int(f[1])
            continue
        if f[0] == "COUNTED":
            cur = {"proc": names[proc - 1] if 0 < proc <= len(names) else "?", "adds": pending, "uses": upending}
            blocks.append(cur)
            pending, upending = [], []
        if f[0] in ("COUNTED", "SORTED", "COLOURED", "HOMED"):
            sec = f[0]
            cur[sec] = []
            continue
        if f[0] == "ADD":
            pending.append(f[1:])
            continue
        if f[0] == "USE":
            upending.append(f[1:])
            continue
        if f[0] in ("T", "R") and cur is not None:
            cur[sec].append(l)
    for b in blocks:
        if want and not any(w in b["proc"] for w in want):
            continue
        print("=" * 100)
        print("PROC", b["proc"])
        col = {}
        for l in b.get("COLOURED", []):
            e = alloc.Entry(l.split())
            col[e.rec] = e
        homes = {}
        for l in b.get("HOMED", []):
            f = l.split()
            homes[int(f[1], 16)] = f
        cnt = {alloc.Entry(l.split()).rec: alloc.Entry(l.split()) for l in b.get("COUNTED", [])}
        print("  sorted: k  prio   count  name            reg   kind flags r3  type  home")
        for l in b.get("SORTED", []):
            e = alloc.Entry(l.split())
            c = col.get(e.rec)
            h = homes.get(e.rec)
            home = (h[7] if h and int(h[2], 16) & 0x10 else "-") if h else "?"
            cc = cnt.get(e.rec)
            print("   %3d %7.2f %7.2f  %-15s %-5s %02x  %02x  %02x  %x/%d  %s" % (
                e.k, e.w / 256, (cc.w / 256 if cc else -9), e.name[:15], (c.reg() if c else None) or "-", e.kind, e.flags,
                e.r3, 0, e.size, home))
        print("  records (list order): name flags home")
        print("   " + "  ".join("%s:%s%s" % (f[-1], f[2], ("@" + f[7]) if int(f[2], 16) & 0x10 else "") for f in
                                (l.split() for l in b.get("HOMED", []))))
        print("  creation:", " ".join("%s(%s)" % (a[3] if len(a) > 3 else "-", a[0]) for a in b["adds"]))
        if "--uses" in sys.argv:
            print("  uses:", " ".join("%s(%s,%s)" % (a[3] if len(a) > 3 else "-", a[0], a[2]) for a in b["uses"]))
        if "--asm" in sys.argv:
            body = bodies.get(b["proc"], "")
            for x in body.split("\n") if isinstance(body, str) else body:
                x = x.rstrip()
                if x.strip() and not x.strip().startswith(";") or "?live" in x:
                    print("     ", x)


main()
