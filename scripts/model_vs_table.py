#!/usr/bin/env python3
"""The live model's weights (ssm/live.py) against the compiler's own table (`ssm alloc --table`) over the open DIFF
functions under src/: per function, the named entries (a name one entry of the table has, a positive count), how many
the model weighs as the compiler counts them (within 1/128 of a use) with the model's flags as they were before
(OLD: the listing's cut lines, a bare declaration counted, a do body x4) and as they are, and the disagreements left.

    python3 scripts/model_vs_table.py OUT.tsv [--limit N] [--only 0xVA,..]

One debugged compile per function (minutes in all); run it in the background."""
import argparse
import os
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
os.chdir(ROOT)

from ssm import alloc, config, live, omf  # noqa: E402
from ssm.cli import read_state  # noqa: E402

# the model's switches as they were before 2026-12-03 (after the fold) and as they are
OLD = {"UNTRUNCATE": False, "BARE_DECL_FREE": False, "DO_FLAT": False}
NEW = {"UNTRUNCATE": True, "BARE_DECL_FREE": True, "DO_FLAT": True}


def model(t, src_lines, flags):
    saved = {k: getattr(live, k) for k in flags}
    try:
        for k, v in flags.items():
            setattr(live, k, v)
        asm_text = t["asm"]
        names = live.names_of(asm_text)
        types = omf.Types(live.segment_bytes(asm_text, "$$BTYPES"))
        p = [x for x in live.procs(asm_text) if x[0] == t["pname"]][0]
        fn = live.Fn(p[0], p[1], p[2], names, src_lines, types)
        return {r[0]: (r[3], r[2]) for r in fn.weights()}, fn
    finally:
        for k, v in saved.items():
            setattr(live, k, v)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    cfg = config.Config()
    rows = [r for r in read_state(os.path.join(cfg.state, "functions.tsv")) if r[1] == "DIFF" and r[0] is not None]
    only = {int(x, 16) for x in a.only.split(",") if x}
    todo = []
    for va, status, size, module, name, _ in rows:
        if only and va not in only:
            continue
        for ext in (".cpp", ".CPP", ".c"):
            p = os.path.join(cfg.src, module + ext)
            if os.path.exists(p):
                todo.append((va, module, name, p))
                break
    if a.limit:
        todo = todo[:a.limit]
    tot = [0, 0, 0]
    with open(a.out, "w") as out:
        out.write("addr\tfile\tsymbol\tentries\tagree_old\tagree_new\tchanged\tdisagree_new\n")
        for va, module, name, path in todo:
            t0 = time.time()
            t, why = alloc.table(cfg, path, "0x%08x" % va)
            if t is None:
                print("0x%08x %s: no table (%s)" % (va, name, why), flush=True)
                continue
            with open(path, errors="replace") as f:
                src_lines = f.read().split("\n")
            d = t["dump"]
            sorted_ = d.get("SORTED") or []
            counted = {e.rec: e for e in d.get("COUNTED") or []}
            labels = [alloc.label(sorted_, e) for e in sorted_]
            named = {}
            for e, nm in zip(sorted_, labels):
                if e.temp or nm.startswith("<") or nm.startswith("@") or labels.count(nm) != 1:
                    continue
                c = counted.get(e.rec)
                if c is not None and c.w > 0:
                    named[nm] = c.w
            mo, _ = model(t, src_lines, OLD)
            mn, fn = model(t, src_lines, NEW)
            ok_old = {nm for nm, w in named.items() if nm in mo and abs(mo[nm][0] - w) <= 2}
            ok_new = {nm for nm, w in named.items() if nm in mn and abs(mn[nm][0] - w) <= 2}
            changed = sorted(ok_old ^ ok_new)
            dis = []
            for nm, w in named.items():
                if nm in ok_new:
                    continue
                m = mn.get(nm)
                dis.append("%s table %s model %s" % (nm, live.fmt_uses(w), live.fmt_uses(m[0]) if m else "-"))
            tot[0] += len(named)
            tot[1] += len(ok_old)
            tot[2] += len(ok_new)
            out.write("0x%08x\t%s\t%s\t%d\t%d\t%d\t%s\t%s\n" % (va, module, t["pname"], len(named), len(ok_old), len(ok_new),
                                                             ",".join(changed), " | ".join(dis)))
            out.flush()
            print("0x%08x %-50s %3d entries, old %3d, new %3d  (%.0fs)" % (va, name[:50], len(named), len(ok_old),
                                                                          len(ok_new), time.time() - t0), flush=True)
    print("total: %d named entries; the model as before agrees on %d, as now on %d" % tuple(tot))


if __name__ == "__main__":
    main()
