#!/usr/bin/env python3
"""The loop strength reduction's induction temporaries, as bcc32 makes and RECYCLES them (0x40d574 / 0x40d478 /
0x40d424): every loop record pushed (0x40cfc6) and popped (0x40d388), every request for a temporary with the loop,
the base, the displacement and the table's entry count at that moment, whether an earlier loop's temporary was
taken (0x40d424) or a new record made (0x4230bc), and the record's name/index.
usage: lsr.py FILE.cpp [FUNC|0xVA] [--text ALT.cpp]
  FILE.cpp alone (a probe): every function.  A tree file and FUNC: that function only (its allocator ordinal is found
  as `ssm alloc` finds it); --text ALT.cpp compiles ALT's text in FILE's place (as `ssm try --with`)."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
args = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv[1:]]
os.chdir(ROOT)
from ssm import alloc, config, live  # noqa

GDB = alloc._DEFS + r"""
break *0x411a60
commands
silent
set $fn = $fn + 1
printf "F %d %d\n", $fn, $proc
continue
end
break *0x40cfc6
commands
silent
printf "LOOP+ %d %x parent=%x node=%x op=%02x\n", $fn, $eax, *(int*)($eax+8), $ebx, *(unsigned char*)$ebx
continue
end
break *0x40d39a
commands
silent
printf "LOOP- %d %x\n", $fn, $edi
continue
end
break *0x40d478
commands
silent
printf "REQ %d loop=%x base=%s disp=%d count=%d\n", $fn, $eax, (*(unsigned char*)$edx < 0x14 && ((unsigned char*)$edx)[0x1c] > 0x20 && ((unsigned char*)$edx)[0x1c] < 0x7f) ? (char*)($edx+0x1c) : "?", *(int*)($esp+8), *(int*)0x49f754
continue
end
break *0x40d48f
commands
silent
if $eax != 0
printf "RECYCLED %d node=%x rec=%x idx=%d\n", $fn, $eax, *(int*)($eax+8), *(unsigned char*)(*(int*)($eax+8)+5)
else
printf "NEW %d\n", $fn
end
continue
end
break *0x40d506
commands
silent
printf "TEMP %d node=%x rec=%x idx=%d count=%d\n", $fn, $ebx, *(int*)($ebx+8), *(unsigned char*)(*(int*)($ebx+8)+5), *(int*)0x49f754
continue
end
continue
"""


def main():
    cfg = config.Config()
    src = args[0]
    text = None
    if "--text" in args:
        text = open(args[args.index("--text") + 1], errors="replace").read()
    want = [a for a in args[1:] if not a.startswith("--") and not a.endswith(".cpp")]
    at, ordinal = None, None
    if want and (text is not None or src.startswith(os.path.join(ROOT, "src"))):
        t, why = alloc.table(cfg, src, want[0], text)
        if t is None:
            sys.exit(why)
        at, ordinal = t["at"], t["ordinal"]
        print("function %s: allocator run %d" % (t["pname"], ordinal))
    if "--force" in args:
        # a locator: open the recycling gate (0x40d424: `cmp [0x49f754],0x20; jge`) for the function's requests made
        # when the table holds at least N entries, as if N..31 more entries had been made before them; score the object
        n = int(args[args.index("--force") + 1])
        g = alloc._DEFS + ("break *0x411a60\ncommands\nsilent\nset $fn = $fn + 1\ncontinue\nend\n"
                           "break *0x40d424\ncommands\nsilent\nif $fn == %d && *(int*)0x49f754 >= %d\n"
                           "printf \"FORCED %%d\\n\", *(int*)0x49f754\nset $pc = 0x40d430\nend\ncontinue\nend\ncontinue\n"
                           % (ordinal - 1, n))
        from ssm import cli
        base = os.path.join(cfg.work, "probe-out", "lsr-force")
        outd = os.path.join(base, "obj", os.path.dirname(cli.label_of(cfg, src)))
        lines, obj, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-c", outd, g, at)
        print("forced at counts:", " ".join(l.split()[1] for l in lines if l.startswith("FORCED")))
        if obj is None:
            sys.exit(log[-1500:])
        want_obj = os.path.join(base, "obj", cli.label_of(cfg, src) + ".obj")
        if obj != want_obj:
            os.replace(obj, want_obj)
        d = alloc.score_detail(cfg, src, want[0], want_obj, os.path.join(base, "obj"), t.get("copy"), {"hunks": 12})
        print("%s %d/%d exact, %d layout, %d bytes, dist %d" % (d["status"], d["same"], d["orig"], d["shape"], d["size"], d["dist"]))
        if "--show" in args:
            print(d["text"])
        return
    out = os.path.join(cfg.work, "probe-out", "lsr-" + os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, GDB, at)
    if not produced:
        print(log[-2000:])
        return
    names = [p[0] for p in live.procs(open(produced, errors="replace").read())]
    depth, loops = 0, {}
    fn_proc = {}
    for l in lines:
        f = l.split()
        if f and f[0] == "F":
            fn_proc[int(f[1])] = int(f[2])
    for l in lines:
        f = l.split()
        if not f or f[0] not in ("LOOP+", "LOOP-", "REQ", "RECYCLED", "NEW", "TEMP"):
            continue
        fn = int(f[1]) + 1                     # the events before allocator run k+1 belong to it
        if ordinal is not None and fn != ordinal:
            continue
        if ordinal is None and want:
            p = fn_proc.get(fn)
            nm = names[p - 1] if p and 0 < p <= len(names) else "?"
            if not any(w in nm for w in want):
                continue
        if f[0] == "LOOP+":
            loops[f[2]] = "L%d" % (len(loops) + 1)
            print("%s%s pushed (parent %s)" % ("  " * depth, loops[f[2]], loops.get(f[3][7:], "top")))
            depth += 1
        elif f[0] == "LOOP-":
            depth -= 1
            print("%s%s ends" % ("  " * depth, loops.get(f[2], f[2])))
        elif f[0] == "REQ":
            print("%s  request in %s: base %s %s %s" % ("  " * depth, loops.get(f[2][5:], f[2]), f[3], f[4], f[5]))
        else:
            print("%s    %s" % ("  " * depth, " ".join(f[:1] + f[2:])))


main()
