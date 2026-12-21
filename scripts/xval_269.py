#!/usr/bin/env python3
"""Open every function ssm calls MATCH and the old project's table calls differing, and say why.

    PYTHONPATH=. python3 scripts/xval_269.py [OLD_REPO] > out.tsv      (needs a built object cache)

One line per row of the old fixes/accuracy/pairs.tsv whose byte score is not IDENTICAL while ssm has
a MATCH at the same original address.  Evidence per row, all independent of ssm's own verdict logic:
  insns     original instructions our object reproduces, operands linked to the settled symbols
            (objdump of both sides; `ssm diff` shows the same listing)
  old-image the old project's linked image at the row's rebuilt address against the original:
            bytes that differ in all / outside the relocated operands of our object
  content   whether our object's code occurs in that linked image at all (fixed bytes and
            relocation sites), i.e. whether the image was linked from this source
"""
import csv, glob, os, sys
from collections import defaultdict

from ssm import asm, pe, scan
from ssm.config import Config
from ssm.match import MATCH, search

old = os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("SSM_OLD_REPO") or sys.exit("usage: %s OLD_REPO (the earlier project's checkout)" % sys.argv[0]))
cfg = Config()
R = pe.Image(old + "/build/pin/rebuilt-preadopt-n9.exe")       # the image the old table was scored on
objs = glob.glob(cfg.obj + "/**/*.obj", recursive=True)
srcmap = {os.path.splitext(os.path.relpath(s, cfg.src))[0]: s for s in cfg.sources()}
res, _ = scan.whole(cfg, objs, sources=srcmap)
O, r = res["image"], res["resolver"]
at = defaultdict(list)
for u in res["units"]:
    if u.va is not None and u.status == MATCH and u.is_code:
        at[u.va].append(u)
acc = {x["pair_id"]: x for x in csv.DictReader(open(old + "/fixes/accuracy/accuracy.tsv"), delimiter="\t")}
print("old_verdict\told_score\torig_va\tfunction\tfile\tinsns\told_image_diff_all/outside_operands\tcode_in_old_image\twhy_the_old_table_differs")
for row in csv.DictReader(open(old + "/fixes/accuracy/pairs.tsv"), delimiter="\t"):
    va = int(row["orig_va"], 16)
    if row["s0"] == "IDENTICAL" or va not in at:
        continue
    u = at[va][0]
    verdict = acc.get(row["pair_id"], {}).get("verdict") or "?"
    d = asm.diff(O, u, va, r.symbols, r, u.size, 0)
    fx = set()
    for (o, k, t, a) in u.fixups():
        fx.update(range(o, o + 4))
    rva = int(row["reb_va"], 16) if row["reb_va"].startswith("0x") else None
    img, outside = "-", None
    if rva and R.lo <= rva < R.hi - u.size:
        a, b = O.bytes_at(va, u.size), R.bytes_at(rva, u.size)
        diff = [i for i in range(u.size) if a[i] != b[i]]
        outside = len([i for i in diff if i not in fx])
        img = "%d/%d" % (len(diff), outside)
    inimg = len(search(R, u))
    if row["unit"] == "SITE":
        why = "trace-point row (%s), not a function comparison" % row["note"][:40]
        if outside:
            why += "; its rebuilt address is not this function's start"
    elif row["s0"] == "-":
        why = "never byte-compared: %s" % (row["reb_where"] if rva is None else (row["note"][:40] or "no extent in the old table"))
    elif outside == 0:
        why = "scored %s on operand bytes only (relocated address as an add/sub immediate, unmasked by the old s0)" % row["s0"]
    elif not inimg:
        why = "scored %s on the old image; our object's code is not in that image (source changed after it was linked)" % row["s0"]
    else:
        why = "scored %s against rebuilt function `%s`, a different function from the one that matches here" % (row["s0"], row["reb_name"][:40])
    print("\t".join([verdict, row["s0"], row["orig_va"], asm.pretty(u.name), u.obj.label, "%d/%d" % (d["same"], d["orig_insns"]),
                     img, "yes" if inimg else "no", why]))
