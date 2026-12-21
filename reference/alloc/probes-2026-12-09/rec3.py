#!/usr/bin/env python3
"""rec+3 of every register-candidate record, and the storage class it was made from.

A record is made from a front-end symbol at 0x40b836 (an IR symbol node: globals, statics, locals seen as
memory) or 0x409000 (a function's parameters and locals); both read the symbol's storage class with 0x44eb28
and write `rec+3` from it (reference/BCC32-ALLOCATOR.md, "Records").  This script compiles a probe under the
debugger and prints, per function: each record made with its storage class (`SC`), and at the sort (0x411a60)
each table entry's name, kind, flags, rec+3, count, and after the sort (0x411b43) its priority.

usage: rec3.py FILE.cpp [FUNCSUBSTR...]
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv]
os.chdir(ROOT)
from ssm import alloc, config, live  # noqa

NAME = r'(((unsigned char*)%s)[0x1c] > 0x20 && ((unsigned char*)%s)[0x1c] < 0x7f ? (char*)(%s+0x1c) : "-")'


def dump(tag):
    rec = "(*(int*)(0x49f75c+20*$k))"
    return r"""set $k = 0
while $k < *(int*)0x49f754
  printf "%s %%d %%s kind=%%d flags=0x%%x rec3=%%d w=%%d\n", $k, %s, *(unsigned char*)%s, *(unsigned char*)(%s+1), *(signed char*)(%s+3), *(int*)(0x49f758+20*$k)
  set $k = $k + 1
end
""" % (tag, NAME % (rec, rec, rec), rec, rec, rec)


def gdb_text():
    return (r"""break *0x40b93f
commands
silent
printf "SC sym %d %s\n", $eax, """ + NAME % ("$ebx", "$ebx", "$ebx") + r"""
continue
end
break *0x409070
commands
silent
printf "SC auto %d %s\n", $eax, """ + NAME % ("$ebx", "$ebx", "$ebx") + r"""
continue
end
break *0x411a60
commands
silent
printf "FN\n"
""" + dump("PRE") + r"""continue
end
break *0x411b43
commands
silent
""" + dump("POST") + r"""continue
end
continue
""")


def main():
    cfg = config.Config()
    src = os.path.abspath(sys.argv[1])
    want = [a for a in sys.argv[2:] if not a.startswith("--")]
    out = os.path.join(cfg.work, "probe-out", os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, gdb_text())
    for x in log.split("\n"):
        if re.search(r"\b(Error|Warning) ", x):
            print(x.strip())
    if not produced:
        print(log[-2000:])
        return
    procs = live.procs(open(produced, errors="replace").read())
    blocks, cur, sc = [], {}, []
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "SC":
            sc.append("%s sc=%s %s" % (f[1], f[2], f[3] if len(f) > 3 else "-"))
        elif f[0] == "FN":
            cur = {"sc": sc, "rows": {}}
            sc = []
            blocks.append(cur)
        elif f[0] in ("PRE", "POST") and cur:
            k = int(f[1])
            row = cur["rows"].setdefault(k, {})
            if f[0] == "PRE":
                row.update(name=f[2], kind=f[3], flags=f[4], rec3=f[5], w=int(f[6].split("=")[1]))
            else:
                row["prio_of"] = f[2]
                row["prio"] = int(f[6].split("=")[1])
    for k, (name, _, _) in enumerate(procs):
        if want and not any(w in name for w in want):
            continue
        print("=" * 80)
        print(name)
        if k >= len(blocks):
            print("  (no allocator run)")
            continue
        b = blocks[k]
        for s in b["sc"]:
            print("  made  " + s)
        post = {r.get("prio_of"): r.get("prio") for r in b["rows"].values()}
        for k2 in sorted(b["rows"]):
            r = b["rows"][k2]
            if "name" not in r:
                continue
            print("  %-14s %-8s %-11s %-7s count %7.2f  prio %7.2f" % (
                r["name"], r["kind"], r["flags"], r["rec3"], r["w"] / 256.0, post.get(r["name"], 0) / 256.0))


main()
