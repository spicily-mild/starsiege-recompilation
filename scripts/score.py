"""Instruction score (original instructions reproduced / total) of every DIFF function, keyed by address+name.
A DIFF function at an address another module MATCHes (a COPY in state/functions.tsv) is left out."""
import glob, os, sys, json
from collections import defaultdict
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
us = [u for u in res["units"] if u.status == "DIFF" and u.is_code and not u.sec.virtual and u.obj.label in srcmap
      and not matched.get(u.va, set()) - {u.obj.label}]
def one(u):
    d = asm.diff(res["image"], u, u.va, r.symbols, r, r.extent(u.va), 0)
    # the source line of its first statement, when that is in the file itself (scripts/near.py finds
    # the function's outline item, and so its `// OPEN` line, by it)
    line = u.line[1] if u.line and u.line[0] and os.path.abspath(u.line[0]) == os.path.abspath(srcmap[u.obj.label]) else 0
    return ("%s|%s" % (u.obj.label, u.name), [u.va, d["same"], d["orig_insns"], d["our_insns"], d["shape"], u.size, line])
with ThreadPoolExecutor(8) as ex:
    out = dict(ex.map(one, us))
st = {"%s|%s" % (u.obj.label, u.name): u.status for u in res["units"] if u.is_code and not u.sec.virtual and u.obj.label in srcmap}
json.dump({"diff": out, "status": st}, open(sys.argv[1], "w"))
print(len(out), "DIFF functions scored")
