"""Log every register-argument insertion (0x41c3b4) of a compile: proc, key word (node+6), register set, node opcode,
free registers (0x4a01d0); and each call's emission order (0x41c6e2 reached per argument).
usage: argkey.py FILE.cpp [PROCSUBSTR] [--sub OLD NEW] (FILE may be a tree file; --sub compiles a copy)"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
src = os.path.abspath(sys.argv[1])
os.chdir(ROOT)
from ssm import alloc, config, live, trial  # noqa

cfg = config.Config()
args = sys.argv[2:]
at = None
if "--sub" in args:
    i = args.index("--sub")
    old, new = args[i + 1], args[i + 2]
    args = args[:i] + args[i + 3:]
    text = open(src).read()
    assert text.count(old) == 1, "OLD must occur once"
    text = text.replace(old, new)
    base = os.path.join(cfg.work, "argkey-copy")
    import shutil
    shutil.rmtree(base, ignore_errors=True)
    copy, at, _ = trial.layout(cfg, src, text, base, lambda c, s: "copy")
want = args[0] if args else ""
G = alloc._DEFS + r"""
break *0x41c3b4
commands
silent
printf "INS P%d key=%04x regs=%x node=%x op=%02x free=%x n=%d\n", $proc, *(unsigned short*)($esp+4), *(int*)($esp+8), $ecx, *(unsigned char*)$ecx, *(int*)0x4a01d0, $edx
continue
end
break *0x41c6e2
commands
silent
printf "EMIT P%d node=%x regs=%x key=%04x\n", $proc, *(int*)$ebx, *(int*)($ebx+4), *(unsigned short*)($ebx+8)
continue
end
continue
"""
lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 5), "-S", os.path.join(cfg.work, "argkey"), G, at)
names = [p[0] for p in live.procs(open(produced, errors="replace").read())] if produced else []
for l in lines:
    if l.startswith(("INS", "EMIT")):
        p = int(l.split()[1][1:])
        n = names[p - 1] if 0 < p <= len(names) else "?"
        if want in n:
            print(n[:40], l)
if not produced:
    print(log[-1500:])
