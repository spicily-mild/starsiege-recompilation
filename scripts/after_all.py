"""Every source module against its link.order predecessor: compiled alone and after it in one bcc32 run.

    PYTHONPATH=. python3 scripts/after_all.py OUT.tsv [-j N] [FILE ...]

bcc32's scheduler carries stale records from one file of a run into the next (reference/BCC32-ALLOCATOR.md,
"The state across windows, functions and files"), so a file's bytes can depend on the file compiled before it.
For each `.cpp` line of link.order (or the FILEs named, paths under src/), its predecessor is the nearest
`.cpp` line above it; the file alone is the scan's cached object (compiled alone here for a file ssm.json's
`after` lists), the file after its predecessor is compiled here, and both are judged as `ssm tu` judges
(ssm/after.py).  Writes one row per function that changes, either way:

    file  predecessor  between  va  name  alone  after  way (better/WORSE/?)  accept

and one row `-` per file with nothing that changes (so the TSV says which files were checked); `between`
counts the link.order lines (library members, .asm, prebuilt objects) between the two, which bcc32 cannot
have compiled in the same run.  Prints the files with a change and the pairs the evidence rule accepts.
Nothing is written to ssm.json: `ssm after FILE PRED --write` does that for a pair.
"""
import argparse
import os
import sys
from concurrent.futures import ProcessPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)

from ssm import after, bcc, scan as scanmod                      # noqa: E402
from ssm.cli import label_of, load_symbols                      # noqa: E402
from ssm.config import Config                                    # noqa: E402

_W = {}


def pairs(cfg):
    out, prev, between = [], None, 0
    with open(os.path.join(cfg.root, "link.order")) as f:
        for line in f:
            m = line.split("#")[0].strip()
            if not m:
                continue
            if m.endswith(".cpp") and os.path.exists(os.path.join(cfg.src, m)):
                if prev:
                    out.append((m, prev, between))
                prev, between = m, 0
            else:
                between += 1
    return out


def _init(q, cfg_path):
    cfg = Config(cfg_path)
    k = q.get()
    _W.update(cfg=cfg, prefix=bcc.prefix_up(cfg, bcc.lane_prefix(k)), k=k, image=scanmod.pe.Image(cfg.exe),
              symbols=load_symbols(cfg), starts=scanmod.load_starts(cfg.functions))


def one(job):
    f, pred, between = job
    cfg = _W["cfg"]
    src, psrc = os.path.join(cfg.src, f), os.path.join(cfg.src, pred)
    alone = None if bcc.chain(cfg, src) else cfg.obj_for(src)
    work = os.path.join(cfg.work, "after-all", "%d" % _W["k"])
    try:
        rows, accept, err = after.evidence(cfg, src, psrc, _W["prefix"], _W["image"], _W["symbols"], _W["starts"],
                                           label_of, work=work, alone_obj=alone)
    except Exception as e:                       # one file must not stop the sweep
        rows, accept, err = [], False, "%s: %s" % (type(e).__name__, e)
    return f, pred, between, rows, accept, err


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("-j", "--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    ap.add_argument("files", nargs="*")
    a = ap.parse_args()
    cfg = Config(os.environ.get("SSM_CONFIG") or os.path.join(ROOT, "ssm.json"))
    todo = pairs(cfg)
    if a.files:
        want = {os.path.relpath(os.path.abspath(x), cfg.src) if os.path.exists(x) else x for x in a.files}
        todo = [t for t in todo if t[0] in want]
    built = bcc.build(cfg, [os.path.join(cfg.src, t[0]) for t in todo] + [os.path.join(cfg.src, t[1]) for t in todo])
    bad = [s for s, r in built.items() if r[0] is None]
    if bad:
        print("not compiled: %s" % ", ".join(os.path.relpath(s, cfg.src) for s in bad))
    import multiprocessing as mp
    ctx = mp.get_context("fork")
    q = ctx.Queue()
    for k in range(a.jobs):
        q.put(k)
    changed, accepted, errors = [], [], []
    with open(a.out, "w") as out, ProcessPoolExecutor(a.jobs, mp_context=ctx, initializer=_init,
                                                      initargs=(q, cfg.path)) as ex:
        out.write("file\tpredecessor\tbetween\tva\tname\talone\tafter\tway\taccept\n")
        for n, (f, pred, between, rows, accept, err) in enumerate(ex.map(one, todo), 1):
            if err:
                errors.append((f, err))
                out.write("%s\t%s\t%d\t-\t-\t-\t-\terror: %s\t-\n" % (f, pred, between, err.splitlines()[0][:200]))
            elif not rows:
                out.write("%s\t%s\t%d\t-\t-\t-\t-\t-\t-\n" % (f, pred, between))
            for name, x, y, way in rows:
                va = (x or y)[1]
                out.write("%s\t%s\t%d\t%s\t%s\t%s\t%s\t%s\t%s\n" % (
                    f, pred, between, "0x%08x" % va if va else "-", name, after.show(x) if x else "(absent)",
                    after.show(y) if y else "(absent)", {1: "better", -1: "WORSE", 0: "?"}[way],
                    "accept" if accept else "reject"))
            out.flush()
            if rows:
                changed.append((f, pred, between, rows, accept))
                if accept:
                    accepted.append((f, pred))
            if n % 50 == 0:
                print("%d of %d" % (n, len(todo)), flush=True)
    print("%d files checked, %d with a function that changes, %d errors" % (len(todo), len(changed), len(errors)))
    for f, pred, between, rows, accept in changed:
        print("== %s after %s%s: %s" % (f, pred, " (%d lines between)" % between if between else "",
                                        "accept" if accept else "reject"))
        for l in after.report(rows, accept, f, pred)[:-1]:
            print(l)
    for f, err in errors:
        print("ERROR %s: %s" % (f, err.splitlines()[0][:200] if err else ""))
    print("accepted by the rule: %s" % (", ".join("%s after %s" % p for p in accepted) or "none"))


if __name__ == "__main__":
    main()
