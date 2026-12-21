#!/usr/bin/env python3
"""Run `ssm try --shapes --climb` over every DIFF function under src/, unattended.

    python3 scripts/shapes_all.py OUT.tsv [--module SUBSTR] [--limit N] [--parallel P] [-j J]
                                          [--budget N] [--patience N] [--walks N] [--beam K]
                                          [--kinds KINDS] [--no-probe] [--timeout S] [--per-byte S]
                                          [--seeds DIR] [--memory FILE] [--all] [--nice N]
    python3 scripts/shapes_all.py --summary OUT.tsv

One row per function, written as soon as it is done, so the run can be stopped and started again:
rows already in OUT.tsv are skipped.  Columns: file, address, function, the class of its difference
(`ssm next --classes`: wall, effective match, shape distance), exact and layout-blind score before,
the best scores, the best's status, the rewrite chain the search took and the minimal chain (each
step it could not do without), whether it used a `cacheunsafe` rewrite (check its meaning by hand),
the graded distance before and after, the variants compiled and those a bound cut, the address
probes that raise the layout-blind score, seconds, a note.  The minimal chain of every function the
search improved is written as a variants file to OUT.chains/0xVA.txt:

    bin/ssm try FILE 0xVA --variants OUT.chains/0xVA.txt --apply min

applies it.  Nothing is written to src/.

Order (rows 20 and 32 of reference/SWEEP-TECHNIQUES.md): the class table first; functions whose
difference is allocation only (the register or layout wall, or an effective match) run first and get
the occupancy key, then the others by wall and shape distance; the ones above 12 KB last.  A
function under 70% layout-blind gets the single rewrites only (search.FAR).

Throughput: P functions run at once (`--parallel`, default 3), each in its own lane (SSM_LANE: its
own wine prefixes and scratch), each with J compile processes (`-j`, default 4), so the cores stay
busy while one search is between chunks.  Each search stops at its first MATCH, after --budget
compiles, or after --patience compiles without a better body.

Memory (row 30): a function whose file text, headers, tool and kinds are unchanged since a sweep
that did not improve it cannot give a new result; it is skipped (`--all` runs it anyway).  The keys
are kept in --memory (default reference/shapes/exhausted.tsv).  The per-kind counts (compiled,
raised, in a MATCH chain) are added to reference/shapes/kinds.tsv, which orders the kinds of the
next search.  --seeds DIR: a previous sweep's chain files, each a seed body for its function (row 34).
"""
import argparse
import csv
import hashlib
import os
import re
import signal
import subprocess
import sys
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import asm, bcc, classify, search, shapes  # noqa: E402
from ssm.config import Config  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COLS = ["file", "address", "function", "wall", "effective", "regdist", "before_exact", "before_layout", "best_exact",
        "best_layout", "status", "chain", "minimal", "unsafe", "dist_before", "dist_best", "variants", "cut", "failed",
        "address_probes", "seconds", "note", "key"]
BIG = 12000
MEMORY = os.path.join("reference", "shapes", "exhausted.tsv")
TOOL = ("ssm/shapes.py", "ssm/search.py", "ssm/trial.py", "ssm/asm.py", "ssm/classify.py")


def todo(cfg, module=None):
    """The DIFF functions under src/, classified, in the order the sweep takes them."""
    t = time.time()
    from ssm import cli
    files = sorted({os.path.join(cfg.src, m + ".cpp") for _, st, _, m, _, _ in cli.read_state(
        os.path.join(cfg.state, "functions.tsv")) if st == "DIFF" and "/" in m and (not module or module in m)})
    bcc.build(cfg, [x for x in files if os.path.exists(x)])
    rows = classify.table(cfg, module)
    print("classified %d open functions in %.0fs" % (len(rows), time.time() - t), flush=True)
    size = {}
    with open(os.path.join(ROOT, "state", "functions.tsv")) as f:
        for line in f:
            r = line.rstrip("\n").split("\t")
            if len(r) >= 5 and r[1] == "DIFF":
                size[(r[0], r[4])] = int(r[2]) if r[2].isdigit() else 0
    shared = Counter((r["file"], r["address"]) for r in rows)
    out = []
    for r in rows:
        r["size"] = size.get((r["address"], r["function"]), 0)
        r["shared"] = shared[(r["file"], r["address"])] > 1
        out.append(r)
    return [r for r in out if r["size"] <= BIG] + [r for r in out if r["size"] > BIG]


def scope_key(cfg, path, va, kinds, tool):
    """What the result of a function's search depends on: its file's text (normalised), the headers
    the file reads, the tool and the kinds."""
    from ssm import trial
    deps = bcc.deps(cfg, os.path.join(ROOT, path)) or []
    with open(os.path.join(ROOT, path), encoding="latin-1") as f:
        text = trial.normalise(f.read())
    h = hashlib.sha1("\0".join([va, kinds, tool, bcc._stamp(deps), text]).encode("utf-8", "replace"))
    return h.hexdigest()[:24]


def one(r, a, lane, timeout, chains):
    """-> dict of the row's fields from one `ssm try` run."""
    path, va, name = r["file"], r["address"], r["function"]
    what = [asm.pretty(name).split("::")[-1], "--at", va] if r["shared"] else [va]
    cmd = [os.path.join(ROOT, "bin", "ssm"), "try", path] + what + [
        "--shapes", a.kinds, "--climb", "--beam", str(a.beam), "-n", "0", "-j", str(a.jobs),
        "--chain-out", os.path.join(chains, va + ".txt")]
    for opt, val in (("--budget", a.budget), ("--patience", a.patience), ("--walks", a.walks)):
        if val:
            cmd += [opt, str(val)]
    if r.get("wall") in ("registers", "layout", "spills") or classify.allocation_only(r):
        cmd.append("--occupancy")
    if a.seeds and os.path.exists(os.path.join(a.seeds, va + ".txt")):
        cmd += ["--seed", os.path.join(a.seeds, va + ".txt")]
    if not a.no_probe:
        cmd.append("--probe-address")
    t = time.time()
    env = dict(os.environ, SSM_LANE=str(lane))
    # its own session: a timeout must end the search's pool of compile workers with it (killing the
    # parent alone left four of them asleep per timed-out function)
    p = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env,
                         start_new_session=True, preexec_fn=(lambda: os.nice(a.nice)) if a.nice else None)
    try:
        so, se = p.communicate(timeout=timeout)
        out = so + se
    except subprocess.TimeoutExpired:
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        so, se = p.communicate()
        out = (so or "") + "\nTIMEOUT"
    return parse(out, timeout, time.time() - t)


def parse(out, timeout=0, seconds=0.0):
    """One `ssm try --shapes --climb` run's output -> the row's fields (one() runs it)."""
    row = {"seconds": "%.0f" % seconds, "note": "", "kinds": {}}
    probes = re.findall(r"^address probe #\d+: \(void\) &(\w+); raises the layout-blind score by (\d+) \(exact ([+-]\d+)\)",
                        out, re.M)
    row["address_probes"] = "; ".join("%s +%s (exact %s)" % p for p in probes)
    f = re.search(r"^shapes: \d+ variants compiled, (\d+) did not", out, re.M)
    row["failed"] = f.group(1) if f else ""
    if f and f.group(1) != "0":
        fl = re.search(r"failed to compile .*?, e\.g\. (.*)$", out, re.M)
        row["note"] = ("compile failures, e.g. " + fl.group(1))[:160] if fl else ""
    k = re.search(r"^kinds: (.*?)  \(compiled", out, re.M)
    if k:
        for m in re.finditer(r"(\w+) (\d+)/(\d+)/(\d+)", k.group(1)):
            row["kinds"][m.group(1)] = [int(m.group(2)), int(m.group(3)), int(m.group(4))]
    mn = re.search(r"^minimal chain \(\d+ of \d+ steps\): (.*?)(?:; written to .*)?$", out, re.M)
    row["minimal"] = mn.group(1) if mn else ""
    m = re.search(r"climb result: before (\d+) exact (\d+) layout, best (\d+) exact (\d+) layout \d+ bytes, (\S+), "
                  r"\d+ steps, (\d+) variants compiled, (\d+) cut by the bound, beam \d+, distance (\S+) -> (\S+), "
                  r"[\d.]+s; chain: (.*)", out)
    if m:
        row.update(before_exact=m.group(1), before_layout=m.group(2), best_exact=m.group(3), best_layout=m.group(4),
                   status=m.group(5), variants=m.group(6), cut=m.group(7), dist_before=m.group(8), dist_best=m.group(9),
                   chain=m.group(10), unsafe="yes" if "unsafe:" in m.group(10) else "")
        b = re.search(r"^bounds: (.*)$", out, re.M)
        if b and b.group(1) != "nothing cut" and not row["note"]:
            row["note"] = b.group(1)[:160]
        lc = re.search(r"^(locator: .*)$", out, re.M)
        if lc:
            row["note"] = (lc.group(1) + ("; " + row["note"] if row["note"] else ""))[:240]
        return row
    base = re.search(r"^\S+\s+0\s+(\d+)\s+(\d+)\s+\d+\s+\S+\s+(\S+)\s+as it is", out, re.M)
    if base:
        row.update(before_exact=base.group(1), before_layout=base.group(2), best_exact=base.group(1),
                   best_layout=base.group(2), status="DIFF", chain="-", dist_before=base.group(3), dist_best=base.group(3))
    if "TIMEOUT" in out:
        row["note"] = "timeout after %ds" % timeout
    elif "--shapes: 0 variants" in out:
        row.update(note="no sites", variants="0")
    else:
        row["note"] = (next((l for l in out.split("\n") if l.startswith("ssm")), "") or out.strip().split("\n")[-1])[:120]
    return row


def improved(r):
    num = lambda c: int(r[c]) if str(r.get(c, "")).isdigit() else None
    return num("best_layout") is not None and num("before_layout") is not None and \
        (num("best_layout"), num("best_exact")) > (num("before_layout"), num("before_exact"))


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("out")
    p.add_argument("--module")
    p.add_argument("--limit", type=int)
    p.add_argument("--parallel", type=int, default=3)
    p.add_argument("-j", "--jobs", type=int, default=4)
    p.add_argument("--timeout", type=int, default=1800)
    p.add_argument("--per-byte", type=float, default=0.15)
    p.add_argument("--beam", type=int, default=3)
    p.add_argument("--budget", type=int, default=600)
    p.add_argument("--patience", type=int, default=250)
    p.add_argument("--walks", type=int, default=48)
    p.add_argument("--kinds", default="sweep")
    p.add_argument("--no-probe", action="store_true", help="leave out the address probes")
    p.add_argument("--seeds", metavar="DIR", help="a previous sweep's chain files: each a seed body for its function")
    p.add_argument("--memory", default=os.path.join(ROOT, MEMORY))
    p.add_argument("--all", action="store_true", help="also the functions the memory says are exhausted")
    p.add_argument("--nice", type=int, default=0)
    p.add_argument("--kinds-file", default=os.path.join(ROOT, search.KINDS_FILE),
                   help="the per-kind counts this sweep adds to (they order the kinds of the next search)")
    a = p.parse_args()
    cfg = Config()
    tool = hashlib.sha1(b"".join(open(os.path.join(ROOT, x), "rb").read() for x in TOOL)).hexdigest()[:12]
    done = set()
    if os.path.exists(a.out):
        with open(a.out) as f:
            for r in csv.DictReader(f, delimiter="\t"):
                done.add((r["file"], r["address"], r["function"]))
    memory = {}
    if os.path.exists(a.memory):
        with open(a.memory) as f:
            for line in f.read().splitlines()[1:]:
                x = line.split("\t")
                if len(x) >= 3:
                    memory[x[0]] = x[1:]
    work = [r for r in todo(cfg, a.module) if (r["file"], r["address"], r["function"]) not in done]
    skipped = []
    for r in work:
        r["key"] = scope_key(cfg, r["file"], r["address"], a.kinds, tool)
    if not a.all:
        skipped = [r for r in work if r["key"] in memory]
        work = [r for r in work if r["key"] not in memory]
    if a.limit:
        work = work[:a.limit]
    chains = os.path.splitext(a.out)[0] + ".chains"
    os.makedirs(chains, exist_ok=True)
    new = not os.path.exists(a.out)
    print("%d DIFF functions to run (%d already in %s, %d exhausted: unchanged since a sweep that did not improve them), "
          "%d at a time, %d compile processes each" % (len(work), len(done), a.out, len(skipped), a.parallel, a.jobs),
          flush=True)
    t0 = time.time()
    lanes = list(range(1, a.parallel + 1))
    kinds = {}
    nd = [0]
    with open(a.out, "a", newline="") as f:
        w = csv.DictWriter(f, COLS, delimiter="\t", extrasaction="ignore")
        if new:
            w.writeheader()
        import threading
        lock = threading.Lock()
        free = list(lanes)

        def job(r):
            with lock:
                lane = free.pop()
            try:
                row = one(r, a, lane, max(a.timeout, int(r["size"] * a.per_byte)), chains)
            finally:
                with lock:
                    free.append(lane)
            row.update(file=r["file"], address=r["address"], function=r["function"], wall=r.get("wall", ""),
                       effective=r.get("effective", ""), regdist=r.get("regdist", ""), key=r["key"])
            with lock:
                w.writerow({c: row.get(c, "") for c in COLS})
                f.flush()
                for k, v in row["kinds"].items():
                    cur = kinds.setdefault(k, [0, 0, 0])
                    for i in range(3):
                        cur[i] += v[i]
                if not improved(row) and row.get("status") != "MATCH" and not row["note"].startswith("timeout"):
                    new_mem = not os.path.exists(a.memory)
                    with open(a.memory, "a") as m:
                        if new_mem:
                            m.write("key\taddress\tdate\n")
                        m.write("%s\t%s\t%s\n" % (r["key"], r["address"], time.strftime("%Y-%m-%d")))
                if not improved(row) and os.path.exists(os.path.join(chains, r["address"] + ".txt")):
                    os.unlink(os.path.join(chains, r["address"] + ".txt"))
                nd[0] += 1
                print("%d/%d %s %s %s [%s]: %s -> %s %s %s" % (
                    nd[0], len(work), r["file"], r["address"], asm.pretty(r["function"]), r.get("wall", ""),
                    row.get("before_layout", "?"), row.get("best_layout", "?"), row.get("status", "?"), row["note"]),
                    flush=True)

        with ThreadPoolExecutor(a.parallel) as ex:
            list(ex.map(job, work))
    if kinds:
        search.update_kinds(ROOT, kinds, a.kinds_file)
    print("done in %.0fs" % (time.time() - t0))
    summary(a.out)


def summary(path):
    with open(path) as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    num = lambda r, c: int(r[c]) if r.get(c, "").isdigit() else None
    better = [r for r in rows if improved(r)]
    match = [r for r in rows if r.get("status") == "MATCH"]
    secs = sum(float(r["seconds"] or 0) for r in rows)
    nv = sum(num(r, "variants") or 0 for r in rows)
    print("summary: %d functions, %d MATCH, %d improved (MATCH included), %d variants compiled, %d cut by a bound, "
          "%.0f s of runs (%.2f variants a second per run), %d notes, %d with an address probe hit"
          % (len(rows), len(match), len(better), nv, sum(num(r, "cut") or 0 for r in rows), secs, nv / secs if secs else 0,
             sum(1 for r in rows if r.get("note")), sum(1 for r in rows if r.get("address_probes"))))
    if rows and "wall" in rows[0]:
        print("by class: " + ", ".join("%s %d (%d improved, %d MATCH)" % (
            w, n, sum(1 for r in better if r["wall"] == w), sum(1 for r in match if r["wall"] == w))
            for w, n in Counter(r["wall"] for r in rows).most_common()))
    chains = os.path.splitext(path)[0] + ".chains"
    for r in match:
        print("  MATCH %s %s %s%s: %s" % (r["file"], r["address"], r["function"],
                                         " (uses cacheunsafe: check it)" if r.get("unsafe") else "",
                                         r.get("minimal") or r["chain"]))
        if os.path.exists(os.path.join(chains, r["address"] + ".txt")):
            print("      bin/ssm try %s %s --variants %s --apply min" % (
                r["file"], r["address"], os.path.relpath(os.path.join(chains, r["address"] + ".txt"), ROOT)))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--summary":
        summary(sys.argv[2])
    else:
        main()
