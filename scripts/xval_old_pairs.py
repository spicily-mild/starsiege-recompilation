#!/usr/bin/env python3
"""Cross-check ssm's verdicts against the old project's pairing table, address by address.

    PYTHONPATH=. python3 scripts/xval_old_pairs.py [OLD_REPO]      (or $SSM_OLD_REPO)

Needs a built object cache (run `bin/ssm scan` first).  For every row of the old
fixes/accuracy/pairs.tsv it reports the old verdict against ssm's verdict for the unit placed at the
same original address.  A row counts for ssm only when the unit sits at exactly the old row's
address, so an agreement cannot be a coincidence of names.  "none" means ssm has no unit there.
"""
import csv
import glob
import os
import sys
from collections import Counter, defaultdict

from ssm import scan
from ssm.config import Config
from ssm.match import MATCH, REF, DIFF

old = os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("SSM_OLD_REPO") or sys.exit("usage: %s OLD_REPO (the earlier project's checkout)" % sys.argv[0]))
cfg = Config()
objs = glob.glob(cfg.obj + "/**/*.obj", recursive=True)
if not objs:
    sys.exit("no objects in %s -- run `bin/ssm scan` first" % cfg.obj)
srcmap = {os.path.splitext(os.path.relpath(s, cfg.src))[0]: s for s in cfg.sources()}
res, _ = scan.whole(cfg, objs, sources=srcmap)
at = defaultdict(list)
for u in res["units"]:
    if u.va is not None:
        at[u.va].append(u)
rank = {MATCH: 3, REF: 2, DIFF: 1}
acc = {r["pair_id"]: r for r in csv.DictReader(open(old + "/fixes/accuracy/accuracy.tsv"), delimiter="\t")}
c = Counter()
for row in csv.DictReader(open(old + "/fixes/accuracy/pairs.tsv"), delimiter="\t"):
    us = at.get(int(row["orig_va"], 16))
    theirs = "%s/%s" % (acc.get(row["pair_id"], {}).get("verdict") or "?",
                        "bytes-identical" if row["s0"] == "IDENTICAL" else "bytes-differ")
    mine = max(us, key=lambda u: rank[u.status]).status if us else "none"
    c[(theirs, mine)] += 1
for (theirs, mine), n in sorted(c.items()):
    print("%6d  old %-32s ssm %s" % (n, theirs, mine))
