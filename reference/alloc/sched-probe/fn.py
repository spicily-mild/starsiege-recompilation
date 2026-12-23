"""fn.py SRC NAME-SUBSTRING OUTDIR: the scheduler's windows of one function (bcc32 under the debugger), each with
the pre-scheduling order (as emitted), the scheduler's order and whether it applied, disassembled.  Writes
OUTDIR/fn.log (the dump) and prints the windows that the scheduler reordered (all with -a)."""
import os, sys, subprocess, re
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sched as S
import cmp as C


def disasm(byteslist):
    blob = b"".join(byteslist)
    path = os.path.join(HERE, "dis.bin")
    open(path, "wb").write(blob)
    out = subprocess.run(["objdump", "-D", "-b", "binary", "-m", "i386", "-M", "intel", path],
                         capture_output=True, text=True).stdout
    at = {}
    for l in out.splitlines():
        m = re.match(r"^\s*([0-9a-f]+):\t[0-9a-f ]+\t(.*)$", l)
        if m:
            at[int(m.group(1), 16)] = re.sub(r"\s+", " ", m.group(2).strip())
    res, o = [], 0
    for b in byteslist:
        res.append(at.get(o, "?" + b.hex()))
        o += len(b)
    return res


def windows(src, name, outdir, extra=()):
    os.makedirs(outdir, exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, "lst.py"), src, outdir] + list(extra), capture_output=True)
    on, off = C.load(outdir)
    names = [n for n, _ in on]
    hits = [i for i, n in enumerate(names, 1) if name in n]
    if len(hits) != 1:
        raise SystemExit("%d procs match %s: %s" % (len(hits), name, [names[i - 1] for i in hits][:8]))
    p = hits[0]
    log = os.path.join(outdir, "fn.log")
    subprocess.run([sys.executable, os.path.join(HERE, "sdump.py"), src, log] + list(extra),
                   env=dict(os.environ, WANT=str(p)), capture_output=True)
    ws = [w for w in S.parse_log(log) if w["proc"] == p]
    for w in ws:
        w["text"] = disasm(w["bytes"])
        order, c1, c2, ch, ap = S.schedule(w["recs"], w["barrier"] > 0, w["dd0"], w.get("sentF"))
        w["model"] = (order, c1, c2, ch, ap)
        w["agree"] = (c2 is None) or (order == w["order"] and c1 == w["orig"] and c2 == w["new"])
        w["final"] = [w["text"][i] for i in order] if ap else list(w["text"])
    return names[p - 1], ws


if __name__ == "__main__":
    src, name, outdir = sys.argv[1:4]
    allw = "-a" in sys.argv
    pname, ws = windows(src, name, outdir)
    print("==", pname, "windows", len(ws), "model agrees", sum(w["agree"] for w in ws))
    for k, w in enumerate(ws):
        order, c1, c2, ch, ap = w["model"]
        if not allw and not ap:
            continue
        print("-- window %d @%x: %d insns%s, cost %s -> %s%s" % (k, w["start"], len(w["recs"]),
              " + barrier" if w["barrier"] > 0 else "", c1, c2, " APPLIED" if ap else ""))
        for i, t in enumerate(w["text"]):
            j = order[i] if ap else i
            print("   %2d %-44s | %2d %s" % (i, t, j, w["text"][j]))
