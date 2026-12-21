"""analyze.py SRC NAME-SUBSTRING VA: our scheduler windows of one function beside the original's code; for each window
whose final order differs from the original's instructions at the same place: is it the scheduler's input (an
emission order: which one-or-two-move pre-orders schedule to the original's) or its state (a stale sentinel
record: which address masks give the original's)?"""
import os, sys, re, subprocess
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fn, search, sched as S

ROOT = os.getcwd()


def original(va, size):
    out = subprocess.run([os.path.join(ROOT, "bin", "ssm"), "target", hex(va), str(size)], capture_output=True,
                         text=True, cwd=ROOT).stdout
    res = []
    for l in out.splitlines():
        m = re.match(r"^([0-9a-f]{8})\s+(.*)$", l)
        if m:
            res.append((int(m.group(1), 16), m.group(2)))
    return res


def main(src, name, va):
    outdir = os.path.join(HERE, "an_" + re.sub(r"\W", "_", name))
    pname, ws = fn.windows(src, name, outdir)
    n = sum(len(w["recs"]) for w in ws)
    size = sum(sum(len(b) for b in w["bytes"]) for w in ws) + 64
    orig = original(va, size)
    ot = [search.norm(t) for a, t in orig]
    print("== %s: %d windows, %d instructions; model agrees on %d windows" % (pname, len(ws), n,
          sum(w["agree"] for w in ws)))
    k = 0
    bad = 0
    for i, w in enumerate(ws):
        m = len(w["recs"])
        mine = [search.norm(t) for t in w["final"]]
        theirs = ot[k:k + m]
        if mine != theirs:
            bad += 1
            same_set = sorted(mine) == sorted(theirs)
            print("-- window %d @%x (original %x): %d insns%s; same instructions: %s" % (
                i, w["start"], orig[k][0] if k < len(orig) else 0, m, " + barrier" if w["barrier"] > 0 else "",
                same_set))
            pre = w["text"]
            for j in range(m):
                print("   %2d %-40s | %-40s | %s" % (j, pre[j], w["final"][j], orig[k + j][1] if k + j < len(orig) else ""))
            if same_set:
                target = [orig[k + j][1] for j in range(m)]
                hits = search.emitted(w, target)
                print("   emission: %d pre-orders within two moves schedule to the original's" % len(hits))
                search.show(w, hits, 3)
                if not w["barrier"] > 0:
                    masks = []
                    for F in range(256):
                        r = search.final(dict(w, sentF=F), list(range(m)))
                        if r and [search.norm(w["text"][x]) for x in r[0]] == [search.norm(t) for t in target]:
                            masks.append(F)
                    print("   state: sentinel (record %d) address masks giving the original's: %s (ours %s)" % (
                        m, ["%02x" % x for x in masks[:12]] + (["..%d" % len(masks)] if len(masks) > 12 else []),
                        hex(w.get("sentF", 0))))
                else:
                    print("   state: the window ends in a barrier: no stale record is read")
            if bad >= 4:
                break
        k += m
    if not bad:
        print("all windows agree with the original")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], int(sys.argv[3], 16))
