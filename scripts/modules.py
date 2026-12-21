"""Files of ours whose data overlaps in the original: one original module split over several files
(or, sometimes, a file whose data base is wrong).  From state/data.tsv, written by `ssm scan`.

    python3 scripts/modules.py [N]

Merging such a group into one file, functions in address order, is what turns functions whose code
is complete but whose strings and statics sit at the wrong addresses (REF) into MATCH."""
import collections
import sys

rows = []
for line in open("state/data.tsv"):
    q = line.rstrip("\n").split("\t")
    if q[3] == "_DATA" and int(q[4]) >= 2:
        rows.append((int(q[0], 16), int(q[1]), q[2]))
rows.sort()
groups, cur, end = [], [], 0
for r in rows:
    if cur and r[0] < end:
        cur.append(r)
        end = max(end, r[0] + r[1])
    else:
        if len({x[2] for x in cur}) > 1:
            groups.append(cur)
        cur, end = [r], r[0] + r[1]
if len({x[2] for x in cur}) > 1:
    groups.append(cur)
size = collections.defaultdict(collections.Counter)
for line in open("state/functions.tsv"):
    p = line.split("\t")
    size[p[3]][p[1]] += int(p[2] or 0)
open_ = lambda g: sum(size[r[2]]["REF"] + size[r[2]]["DIFF"] for r in g)
print("%d groups of files whose data overlaps in the original" % len(groups))
for g in sorted(groups, key=lambda g: -open_(g))[:int(sys.argv[1]) if len(sys.argv) > 1 else 30]:
    print("data from 0x%08x, %d bytes open (DIFF+REF):" % (g[0][0], open_(g)))
    for b, n, lab in g:
        print("    0x%08x..0x%08x  src/%s.cpp" % (b, b + n, lab))


# A module that includes the resource headers begins its string pool with ".sae", ".dtb", ".dtf"
# in some order, so those triples in the image are module starts in the data.  A file of ours
# whose data range holds more of them than its own is several original modules and has to be split.
import os
import re
sys.path.insert(0, os.getcwd())
from ssm import pe
from ssm.config import Config

image = pe.Image(Config().exe)
pools = [image.base + m.start()
         for m in re.finditer(rb"\.(sae|dtb|dtf)\x00\.(sae|dtb|dtf)\x00\.(sae|dtb|dtf)\x00", bytes(image.mem))]
span = []
for line in open("state/data.tsv"):
    q = line.rstrip("\n").split("\t")
    if q[3] == "_DATA" and int(q[4]) >= 2:
        b, n = int(q[0], 16), int(q[1])
        inside = [p_ for p_ in pools if b + 16 < p_ < b + n]
        if inside:
            span.append((len(inside), q[2], b, n, inside))
print("\n%d module pools start in the original's data; %d of our files have one or more inside their own data "
      "(the file spans that many more modules):" % (len(pools), len(span)))
for c, lab, b, n, inside in sorted(span, reverse=True)[:int(sys.argv[1]) if len(sys.argv) > 1 else 30]:
    print("  %2d  src/%s.cpp  data 0x%08x..0x%08x  pools at %s" % (c, lab, b, b + n, " ".join("0x%08x" % x for x in inside[:12])))
