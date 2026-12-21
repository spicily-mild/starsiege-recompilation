"""Does another compiler flag fit a file better?  Compiles FILE as it is under each flag variant and
reports, for the functions that do not match now, how many match and how many instructions are
reproduced.

    PYTHONPATH=. python3 scripts/flags.py FILE.cpp [FILE.cpp ...]
"""
import sys
from ssm import trial
from ssm.cli import label_of, load_symbols, _find_unit, read_state
from ssm.config import Config
from ssm.match import MATCH
import os

VARIANTS = ["", "-v- -vi-", "-O1", "-Od", "-Ox", "-Oa", "-Oi", "-Ov-", "-Og-", "-Oc-", "-Ol-", "-Om-", "-Op-", "-Ob-", "-Oe-",
            "-Z", "-r-", "-rd", "-Os", "-Ot", "-3", "-4", "-6", "-a1", "-K", "-b-", "-d", "-po", "-p-", "-k"]

cfg = Config()
base = list(cfg.flags)
for src in sys.argv[1:]:
    src = os.path.abspath(src)
    text = open(src).read()
    first = None
    print(os.path.basename(src))
    for v in VARIANTS:
        cfg.flags = base + v.split()
        row = trial.run(cfg, src, None, [("x", text, "")], None, label_of, load_symbols, _find_unit, 1)[0]
        per = row[1]
        if per is None:
            print("  %-6s does not compile" % (v or "(now)"))
            continue
        if first is None:
            first = per
            openf = [n for n, t in per.items() if t[0] != MATCH and t[6] is not None]
        nm = sum(1 for n in per if per[n][0] == MATCH)
        got = sum(1 for n in openf if n in per and per[n][0] == MATCH)
        same = sum(per[n][3] if per[n][0] == MATCH else max(per[n][1], 0) for n in openf if n in per)
        tot = sum(first[n][3] or 0 for n in openf)
        print("  %-6s file MATCH %3d   of the %d open now: %d match, %d of %d instructions" % (v or "(now)", nm, len(openf), got, same, tot))
