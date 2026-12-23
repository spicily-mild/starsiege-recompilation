"""What changed between the build the sources match and another build of the game, per DIFF function.

    SSM_BUILD=1004 PYTHONPATH=. python3 scripts/build_changes.py OUT.tsv [PAIRS.tsv]

The sources are the default build's, byte for byte, so `ours` in a diff against another build's original IS the
default build's code: each DIFF function of that build is one the studio's change reached.  This sorts them by
how:

    layout   the same instructions, only numbers differ (member offsets, sizes, constants): a class or a table
             changed, not this function's text.  PAIRS.tsv lists each number pair (ours -> the build's) with the
             source line that produced the instruction, and how many functions show it: a member's new offset
             read off the lines that name it.
    code     instructions differ: the function's own text changed (or an inline it expands, or a callee's
             prototype).  `same of N` says how much is left.

Reads the build's objects from its scratch (run `bin/ssm --build NAME scan` first); writes nothing but OUT and PAIRS.
"""
import bisect, glob, os, re, sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from ssm import scan, asm
from ssm.config import Config

cfg = Config()
objs = glob.glob(cfg.obj + "/**/*.obj", recursive=True)
srcmap = {os.path.splitext(os.path.relpath(s, cfg.src))[0]: s for s in cfg.sources()}
res, _ = scan.whole(cfg, objs, sources=srcmap)
r = res["resolver"]
matched = defaultdict(set)
for u in res["units"]:
    if u.status == "MATCH" and u.is_code and u.va is not None:
        matched[u.va].add(u.obj.label)
us = [u for u in res["units"] if u.status == "DIFF" and u.is_code and u.va is not None
      and not matched.get(u.va, set()) - {u.obj.label}]
seen, uniq = set(), []
for u in sorted(us, key=lambda u: (u.va, u.obj.label not in srcmap, u.obj.label)):
    if u.va not in seen:                               # one row per address: a template instance's first copy
        seen.add(u.va)
        uniq.append(u)

NUM = re.compile(r"0x[0-9a-f]+|(?<![\w.])\d+(?![\w.])")
lines_of = {}


def line_at(u, off):
    """The source line (file, number) of the instruction at `off` in the function."""
    o = u.obj
    if id(o) not in lines_of:
        per = defaultdict(list)
        for sec, at, fname, line in o.lines or []:
            per[sec.index].append((at, fname, line))
        for v in per.values():
            v.sort()
        lines_of[id(o)] = per
    row = lines_of[id(o)].get(u.sec.index)
    if not row:
        return None
    k = bisect.bisect_right(row, (u.off + off, "\xff", 0)) - 1
    if k < 0 or row[k][0] < u.off:
        return None
    return row[k][1], row[k][2]


def one(u):
    (theirs, da, a, tsize), (ours, db, b, osize) = asm._sides(res["image"], u, u.va, r.symbols, r, r.extent(u.va), None)
    na, nb = [asm._shape(t) for t in a], [asm._shape(t) for t in b]
    pairs = []
    if len(na) == len(nb) and all(NUM.sub("N", x) == NUM.sub("N", y) for x, y in zip(na, nb)):
        for j, (x, y) in enumerate(zip(na, nb)):
            if x != y:
                for p, q in zip(NUM.findall(x), NUM.findall(y)):
                    if p != q:
                        pairs.append((q, p, line_at(u, db[j][0] - u.va), NUM.sub("N", y)))
        return u, "layout", len(na), len(na), len(nb), pairs
    import difflib
    same = sum(blk.size for blk in difflib.SequenceMatcher(None, na, nb, autojunk=False).get_matching_blocks())
    return u, "code", same, len(na), len(nb), pairs


with ThreadPoolExecutor(8) as ex:
    rows = list(ex.map(one, uniq))

text = {}


def src_line(loc):
    if not loc:
        return ""
    fname, n = loc
    path = r.resolve(fname) if hasattr(r, "resolve") else None
    if not path:
        base = fname.replace("\\", "/").split("/")[-1].lower()
        if base not in text:
            hit = [p for p in glob.glob(cfg.src + "/**/*", recursive=True) if os.path.basename(p).lower() == base]
            text[base] = open(hit[0], errors="replace").read().split("\n") if len(hit) == 1 else None
        t = text[base]
    else:
        t = open(path, errors="replace").read().split("\n")
    return "%s:%d: %s" % (fname.replace("\\", "/").split("/")[-1], n, t[n - 1].strip() if t and 0 < n <= len(t) else "")


kinds = Counter()
with open(sys.argv[1], "w") as f:
    f.write("address\tmodule\tfunction\tkind\tsame\toriginal\tours\tnumbers\n")
    for u, kind, same, no, nb_, pairs in sorted(rows, key=lambda x: x[0].va):
        kinds[kind] += 1
        nums = Counter("%s->%s" % (q, p) for q, p, _, _ in pairs)
        f.write("0x%08x\t%s\t%s\t%s\t%d\t%d\t%d\t%s\n" % (u.va, u.obj.label, asm.pretty(u.name), kind, same, no, nb_,
                                                      " ".join("%s x%d" % kv for kv in nums.most_common(6))))
print("%d DIFF functions at %d addresses: %s" % (len(us), len(uniq), ", ".join("%d %s" % (v, k) for k, v in kinds.most_common())))
if len(sys.argv) > 2:
    agg, fns = Counter(), defaultdict(set)
    for u, kind, same, no, nb_, pairs in rows:
        for q, p, loc, shape in pairs:
            key = (q, p, src_line(loc))
            agg[key] += 1
            fns[key].add(u.va)
    with open(sys.argv[2], "w") as f:
        f.write("ours\tbuild\tsites\tfunctions\tsource line\n")
        for (q, p, line), n in sorted(agg.items(), key=lambda kv: (-len(fns[kv[0]]), -kv[1])):
            f.write("%s\t%s\t%d\t%d\t%s\n" % (q, p, n, len(fns[(q, p, line)]), line))
    print("%d distinct number pairs by source line -> %s" % (len(agg), sys.argv[2]))
