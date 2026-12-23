#!/usr/bin/env python3
"""Probe harness for the float constant store (reference/BCC32-ALLOCATOR.md, "Which float constant store asks"):
compile a standalone .cpp (-S, the project's flags) under the debugger and print, per function, every scratch request
(who asked, allowed, free, round, the register) and every entry to the floating store routine 0x41ba78 (the store
node's opcode, the type kind of the store and of its right side, the right side's opcode and its constant flag), then
the function's code.
usage: fstore.py FILE.cpp [FUNCSUBSTR ...] [--noasm]"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv]
os.chdir(ROOT)
from ssm import alloc, config, live  # noqa

GDB = r"""
set $proc = 0
break *0x40618e
commands
silent
set $proc = $proc + 1
continue
end
break *0x418db3
commands
silent
printf "FUNC %d\n", $proc
continue
end
break *0x412464
commands
silent
printf "REQ %x %x %x %x\n", *(int*)$esp, $eax, *(int*)0x4a01d0, *(int*)0x4a01dc
continue
end
break *0x412492
commands
silent
printf "GOT %d 0\n", $al
continue
end
break *0x4124ba
commands
silent
printf "GOT %d 1\n", *(unsigned char*)($eax+0x4a0200)
continue
end
break *0x41ba78
commands
silent
printf "FST %x op=%02x tkind=%02x lkind=%02x rop=%02x rflags=%02x free=%x\n", *(int*)$esp, *(unsigned char*)$eax, **(unsigned char**)($eax+8), **(unsigned char**)(*(int*)($eax+0xc)+8), **(unsigned char**)($eax+0x10), *(unsigned char*)(*(int*)($eax+0x10)+1), *(int*)0x4a01d0
continue
end
continue
"""

REGS = ["EAX", "EDX", "ECX", "EBX", "ESI", "EDI", "EBP"]


def sset(m):
    return "{" + ",".join(REGS[i] for i in range(7) if m >> i & 1) + "}"


def main():
    cfg = config.Config()
    src = sys.argv[1]
    want = [a for a in sys.argv[2:] if not a.startswith("--")]
    out = os.path.join(cfg.work, "probe-out", "fstore-" + os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, GDB)
    if not produced:
        print(log[-3000:])
        return
    asm = open(produced, errors="replace").read()
    ps = live.procs(asm)
    names = [p[0] for p in ps]
    bodies = {p[0]: p[1] for p in ps}
    funcs, cur = [], None
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "FUNC":
            k = int(f[1])
            cur = {"name": names[k - 1] if 0 < k <= len(names) else "?", "ev": []}
            funcs.append(cur)
        elif cur is None:
            continue
        elif f[0] == "REQ":
            cur["ev"].append("  REQ from %s (%s) allowed %s free %s round %s" % (
                f[1], alloc.CALLERS.get(int(f[1], 16), "?"), sset(int(f[2], 16)), sset(int(f[3], 16)), sset(int(f[4], 16))))
        elif f[0] == "GOT":
            cur["ev"][-1] += " -> %s%s" % (REGS[int(f[1])] if int(f[1]) < 7 else f[1], " NEW" if f[2] == "1" else "")
        elif f[0] == "FST":
            cur["ev"].append("  FST " + " ".join(f[1:]))
    for c in funcs:
        if want and not any(w in c["name"] for w in want):
            continue
        print("=" * 90)
        print(c["name"])
        for e in c["ev"]:
            print(e)
        if "--noasm" not in sys.argv:
            body = bodies.get(c["name"], "")
            for x in (body.split("\n") if isinstance(body, str) else body):
                x = x.rstrip()
                if x.strip() and not x.strip().startswith(";"):
                    print("     ", x)


main()
