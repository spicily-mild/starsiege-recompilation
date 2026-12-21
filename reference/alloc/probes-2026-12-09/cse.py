#!/usr/bin/env python3
"""The expression list (0x49f6d0 count, 0x49f6d4 32 slots) as the counting walk keeps it: every
clear (0x40dadc, with its caller), kill (0x40d9ec after a call or an unknown store, 0x40da80 after a
store to an address-taken record, 0x40d988 of one record and what depends on it), insert that finds
the list full (0x40d87f), CSE check (0x40dbd0) and temporary made (0x40d88c, with the list then), in
walk order.  Weights in 1/256.

usage: cse.py FILE.cpp [RUN] [--checks] [--raw]
   no RUN: every allocator run, one line per run (events, temporaries made), then the events of each
   run that made a temporary, without the CHECK lines (--checks: with them)
   RUN: that run's events in full
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.argv = [os.path.abspath(a) if a.endswith(".cpp") else a for a in sys.argv]
sys.path.insert(0, ROOT)
os.chdir(ROOT)
from ssm import alloc, config  # noqa

NAME = r'(((unsigned char*)%s)[0x1c] > 0x20 && ((unsigned char*)%s)[0x1c] < 0x7f ? (char*)(%s+0x1c) : "-")'


def live():
    # count of live slots and the count
    return r"""set $i = 0
set $live = 0
while $i < *(int*)0x49f6d0
  if *(int*)(0x49f6d4 + 4*$i) != 0
    set $live = $live + 1
  end
  set $i = $i + 1
end
"""


def dump():
    return r"""set $i = 0
while $i < *(int*)0x49f6d0
  set $e = *(unsigned char**)(0x49f6d4 + 4*$i)
  if $e != 0
    if $e[0] < 0x14
      printf "  SLOT %d rec %x %s\n", $i, $e[0], """ + NAME % ("$e", "$e", "$e") + r"""
    else
      printf "  SLOT %d op %x a=%x b=%x\n", $i, $e[0], *(int*)($e+0xc), *(int*)($e+0x10)
    end
  end
  set $i = $i + 1
end
"""


def gdb_text():
    return (r"""break *0x40dadc
commands
silent
""" + live() + r"""printf "CLEAR %d count=%d live=%d from=%x\n", *(int*)0x49f6a8, *(int*)0x49f6d0, $live, *(int*)$esp
continue
end
break *0x40d9ec
commands
silent
""" + live() + r"""printf "KILLCALL count=%d live=%d from=%x\n", *(int*)0x49f6d0, $live, *(int*)$esp
continue
end
break *0x40da80
commands
silent
printf "KILLPTR count=%d\n", *(int*)0x49f6d0
continue
end
break *0x40d988
commands
silent
set $r = (unsigned char*)$eax
printf "KILLREC %s idx=%d count=%d\n", ($r[0] < 0x14 ? """ + NAME % ("$r", "$r", "$r") + r""" : "-"), *(short*)($r+6), *(int*)0x49f6d0
continue
end
break *0x40d87f
commands
silent
printf "FULL op=%x\n", *(unsigned char*)$eax
continue
end
break *0x40dbd0
commands
silent
set $n = (unsigned char*)$eax
""" + live() + r"""printf "CHECK %d op=%x idx=%d count=%d live=%d\n", *(int*)0x49f6a8, $n[0], *(short*)($n+6), *(int*)0x49f6d0, $live
continue
end
break *0x40d88c
commands
silent
set $n = (unsigned char*)$edx
set $t = (unsigned char*)$eax
set $a = *(unsigned char**)($edx+0xc)
printf "CSE %d tmp=%x op=%x idx=%d a=%x/%x\n", *(int*)0x49f6a8, $t, $n[0], *(short*)($n+6), $a, ($a > 0x10000 ? $a[0] : 0)
""" + dump() + r"""continue
end
break *0x40e810
commands
silent
printf "CALL %d\n", *(int*)0x49f6a8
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
    args = [a for a in sys.argv[2:] if not a.startswith("-")]
    want = int(args[0]) if args else None
    out = os.path.join(cfg.work, "probe-out", "cse-" + os.path.basename(src))
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 3), "-S", out, gdb_text())
    if "--raw" in sys.argv:
        print(log[-3000:])
    for x in log.split("\n"):
        if " Error " in x:
            print(x.strip())
    runs, cur = [], []
    for l in lines:
        if l.startswith("FN"):
            runs.append(cur)
            cur = []
        elif l.split() and l.split()[0] in ("CLEAR", "KILLCALL", "KILLPTR", "KILLREC", "FULL", "CHECK", "CSE",
                                             "CALL", "SLOT"):
            cur.append(l.rstrip())
    if want is None:
        for k, r in enumerate(runs):
            print("run %d: %d events, %d temporaries made" % (k + 1, len(r), len({x.split()[2] for x in r if x.startswith("CSE")})))
        for k, r in enumerate(runs):
            if not any(x.startswith("CSE") for x in r):
                continue
            print("== run %d" % (k + 1))
            for x in r:
                if x.startswith("CHECK") and "--checks" not in sys.argv:
                    continue
                print("  " + x)
        return
    for x in runs[want - 1]:
        print(x)


main()
