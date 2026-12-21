#!/usr/bin/env python3
"""Run `ssm alloc FILE NAME --solve` over every DIFF function under src/, unattended.

    python3 scripts/solve_all.py OUT.tsv [--module SUBSTR] [--limit N] [--parallel P] [-j J]
                                         [--solve-budget N] [--timeout S] [--lane-base L] [--resume]
                                         [--only 0xVA,...] [--nice N] [--retry]
    python3 scripts/solve_all.py --summary OUT.tsv

`--solve` (ssm/alloc.py, reference/BCC32-ALLOCATOR.md) rewrites the allocator's sorted candidate table
in the memory of bcc32 run under a debugger and says which change of priorities gives the original's
code: "rep must outrank this: it is 8.25 short".  That answer is a lead for the source: add uses of
one variable or take uses of another away.  This runs it for each DIFF function, smallest first, with
`--solve-budget` (the original's registers paired first, the changes about the candidates whose
register differs tried first, at most N compiles; a better change is printed as it is found, so a run
stopped by the timeout still has its best so far).

One row per function, appended and flushed as each finishes.  Columns: file, function (assembly
name), address, size, as_is (`ssm alloc`'s score of the code as it is: status, instructions the same
of the original's, distance), solvable (`yes`: a change gives MATCH; `improves`: one raises the score;
`no`; `timeout`: stopped, best so far kept; `error`), best (the best change's score), entries (the
table's entries, `live` of them with a positive priority), singles (single changes there are),
compiles, seconds, lead (every change that beats the code as it is, as `--solve` prints it, best
first, each with its score, joined by `; `), named (the candidates the best change names: place,
counted uses, priority, flags, our register, the original's), note.

`--resume` skips the addresses already in OUT.tsv (without it an existing OUT.tsv is refused).
`--retry` reruns only OUT.tsv's rows whose `solvable` is `error` or `timeout` (narrowed by --only, --module,
--limit) and puts each new row in the old one's place, the file rewritten whole as each finishes; the other
rows, their order and the file's header are kept (a file written before a column was added keeps its
columns).  Not while another run still appends to OUT.tsv.  entries_cut: the table's entries when they are
more than the 31 the colouring sees (alloc.CAP), else empty.
Nothing is written to src/ or state/.

Concurrency: `ssm alloc` keeps its wine prefixes per lane (SSM_LANE; bcc.lane_prefix), its scratch
directories and gdb script files per run (alloc._run_dir: the lane's directory, then the process id;
removed when the run exits, or by the next run in the lane when it was killed), and winedbg's gdb port
is the one it offers on its own pty, so runs do not meet, in one lane or two.  Each run here gets a lane from --lane-base (default 20,
clear of `scripts/shapes_all.py`'s lanes 1..P), and uses the prefixes of its lane: `ssm live`'s two
(30, 31) for the pairing with the original, and 32.. for the -j compiles (-j at most 8).

Timeout (default 900 s a function): the run is in its own session; its process group is killed and
`wineserver -k` is run on each of its lane's prefixes, which takes any bcc32.exe or winedbg of that
prefix down; then the processes of the group and of those prefixes still alive are listed in the note
(`left: ...`), and there should be none.

Manual check (about 8 minutes; too long for scripts/test_alloc.py):

    python3 scripts/solve_all.py /tmp/x.tsv --only 0x0052a8a0,0x00463ee8,0x004525b0 --parallel 2
        HudDlgChat::onKeyDown: yes, "rep must outrank this: it is 8.25 short"; Damage::repair and
        StaticShape::playingAnimationsChanged: their leads (see the row's lead column)
    python3 scripts/solve_all.py /tmp/y.tsv --only 0x00529634 --timeout 60
        HudMtrCommand::onRender: timeout, with the best so far if one came within the minute, and
        no `left:` in the note; `ps -eo pid,pgid,args | grep -E 'winedbg|gdb|bcc32'` shows none of it
"""
import argparse
import csv
import os
import re
import signal
import subprocess
import sys
import threading
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import alloc, asm, live  # noqa: E402
from ssm.config import Config  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COLS = ["file", "function", "address", "size", "as_is", "solvable", "best", "entries", "live", "singles", "compiles",
        "seconds", "lead", "named", "note", "entries_cut"]
SCORE = r"(?:MATCH|[A-Z]+, \d+ of \d+, distance -?\d+|does not compile)"


def todo(cfg, module=None):
    """The DIFF functions under src/ (state/functions.tsv), smallest first: dicts of file, address,
    function, size, shared (another DIFF row of the same file has the address)."""
    rows = []
    with open(os.path.join(cfg.state, "functions.tsv")) as f:
        for line in f:
            r = line.rstrip("\n").split("\t")
            if len(r) < 5 or r[1] != "DIFF" or "/" not in r[3] or (module and module not in r[3]):
                continue
            path = os.path.join("src", r[3] + ".cpp")
            if not os.path.exists(os.path.join(ROOT, path)):
                continue
            rows.append({"file": path, "address": r[0], "function": r[4], "size": int(r[2]) if r[2].isdigit() else 0})
    shared = Counter((r["file"], r["address"]) for r in rows)
    for r in rows:
        r["shared"] = shared[(r["file"], r["address"])] > 1
    return sorted(rows, key=lambda r: (r["size"], r["address"], r["function"]))


def prefixes(cfg, lane, jobs):
    """The wine prefixes a run in `lane` may use: live.PREFIX, +1, and alloc.PREFIX + 0 .. jobs - 1."""
    ks = [live.PREFIX, live.PREFIX + 1] + [alloc.PREFIX + k for k in range(jobs)]
    return [os.path.join(cfg.work, "wine-%d" % (100 + 40 * lane + k)) for k in ks]


def _group_left(pgid, dirs):
    """Processes still alive in process group `pgid`, or with WINEPREFIX one of `dirs`: ['pid name']."""
    left = []
    for d in os.listdir("/proc"):
        if not d.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % d) as f:
                st = f.read()
            name = st[st.index("(") + 1:st.rindex(")")]
            fields = st[st.rindex(")") + 2:].split()
            if fields[0] == "Z":
                continue
            mine = int(fields[2]) == pgid
            if not mine and dirs:
                with open("/proc/%s/environ" % d, "rb") as f:
                    env = f.read().split(b"\0")
                mine = any(e == b"WINEPREFIX=" + x.encode() for e in env for x in dirs)
        except (OSError, ValueError, IndexError):
            continue
        if mine and name != "wineserver":
            left.append("%s %s" % (d, name))
    return left


def kill_run(cfg, p, lane, jobs):
    """Take a timed-out run down: its process group, then every wine process of its lane's prefixes.
    -> the processes still alive afterwards (should be none)."""
    try:
        os.killpg(p.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    dirs = [d for d in prefixes(cfg, lane, jobs) if os.path.isdir(d)]
    for d in dirs:
        subprocess.run(["wineserver", "-k"], env=dict(os.environ, WINEPREFIX=d, WINEDEBUG="-all"),
                       stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    left = []
    for _ in range(10):
        left = _group_left(p.pid, dirs)
        if not left:
            break
        time.sleep(0.5)
    return left


def _rank(sc):
    """A score string -> a sort key (MATCH first, then instructions the same, then the distance)."""
    if sc == "MATCH":
        return (1, 1 << 30, 0)
    m = re.match(r"[A-Z]+, (\d+) of \d+, distance (-?\d+)", sc or "")
    return (0, int(m.group(1)), -int(m.group(2))) if m else (0, -1, 0)


def parse(out):
    """`ssm alloc --solve`'s output -> the row's fields (all but file, function, address, size, seconds)."""
    row = {"note": "", "entries_cut": ""}
    m = re.search(r"^   as it is: (.*)$", out, re.M)
    row["as_is"] = m.group(1) if m else ""
    m = re.search(r"^   --solve-budget \d+: (\d+) single changes of (\d+) entries \((\d+) with a positive priority\)",
                  out, re.M) or re.search(r"^   (\d+) single changes of (\d+) entries;", out, re.M)
    if m:
        row["singles"], row["entries"] = m.group(1), m.group(2)
        row["live"] = m.group(3) if m.lastindex >= 3 else ""
        # only the first alloc.CAP entries take part in the colouring: a table over it is one where "X must not be a
        # candidate" may mean one candidate fewer above the cut (the lead says so when the solve confirmed it)
        row["entries_cut"] = m.group(2) if int(m.group(2)) > alloc.CAP else ""
    ranked = [(s, d) for s, d in re.findall(r"^   (%s)\s+(\S.*\S)\s*$" % SCORE, out, re.M) if not d.startswith("(")]
    so_far = re.findall(r"^   best so far \((\d+) compiles\): (%s)  (.*)$" % SCORE, out, re.M)
    if not ranked and so_far:                       # stopped from outside: what it had said by then
        ranked = [(s, d) for _, s, d in reversed(so_far)]
    base = _rank(row["as_is"])
    better = sorted([(s, d) for s, d in ranked if _rank(s) > base], key=lambda x: _rank(x[0]), reverse=True)
    row["lead"] = "; ".join("%s (%s)" % (d, s) for s, d in better)
    row["best"] = better[0][0] if better else row["as_is"]
    m = re.search(r"^   the candidates named: (.*)$", out, re.M)
    row["named"] = m.group(1) if m else ""
    m = re.search(r"^   (?:solved|not solved by priorities|no change)[^(\n]*\((\d+) compiles", out, re.M)
    if m:
        row["compiles"] = m.group(1)
    elif so_far:
        row["compiles"] = so_far[-1][0]
    if re.search(r"^   solved \(", out, re.M):
        row["solvable"] = "yes"
    elif re.search(r"^   not solved by priorities", out, re.M):
        row["solvable"] = "improves"
    elif re.search(r"^   no register candidates", out, re.M):
        row["solvable"] = "no"
        row["note"] = "no register candidates"
    elif re.search(r"^   no change", out, re.M):
        row["solvable"] = "no"
        if "the budget" in out:
            row["note"] = "budget reached"
    else:
        row["solvable"] = "error"
        row["note"] = (next((l for l in out.split("\n") if l.startswith("ssm alloc")), "") or
                       out.strip().split("\n")[-1] if out.strip() else "no output")[:200]
    if row["solvable"] == "improves" and "the budget" in out:
        row["note"] = "budget reached"
    return row


def one(cfg, r, a, lane):
    """-> dict of the row's fields from one `ssm alloc --solve` run."""
    what = asm.demangle(r["function"]) if r["shared"] else r["address"]
    cmd = [os.path.join(ROOT, "bin", "ssm"), "alloc", r["file"], what, "--solve", "-n", "8", "-j", str(a.jobs)]
    if a.solve_budget:
        cmd += ["--solve-budget", str(a.solve_budget)]
    t = time.time()
    env = dict(os.environ, SSM_LANE=str(lane))
    p = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
                         env=env, start_new_session=True, preexec_fn=(lambda: os.nice(a.nice)) if a.nice else None)
    left = None
    try:
        out, _ = p.communicate(timeout=a.timeout)
    except subprocess.TimeoutExpired:
        left = kill_run(cfg, p, lane, a.jobs)
        out, _ = p.communicate()
    row = parse(out or "")
    if left is not None:
        row["solvable"] = "timeout"
        row["note"] = "timeout after %ds%s" % (a.timeout, "; left: " + ", ".join(left) if left else "")
    row["seconds"] = "%.0f" % (time.time() - t)
    return row


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("out")
    p.add_argument("--module", help="only modules whose path contains this")
    p.add_argument("--only", help="only these addresses (comma-separated)")
    p.add_argument("--limit", type=int, help="at most this many functions")
    p.add_argument("--parallel", type=int, default=1, help="functions at once, each in its own lane")
    p.add_argument("-j", "--jobs", type=int, default=4, help="compiles at once within one function (at most 8)")
    p.add_argument("--solve-budget", type=int, default=150, help="compiles a function (`ssm alloc --solve-budget`); 0: "
                   "no bound, `ssm alloc`'s --limit of 400 in table order")
    p.add_argument("--timeout", type=int, default=900, help="seconds a function")
    p.add_argument("--lane-base", type=int, default=20, help="the first lane (SSM_LANE) of this batch")
    p.add_argument("--resume", action="store_true", help="skip the addresses already in OUT")
    p.add_argument("--nice", type=int, default=0)
    p.add_argument("--retry", action="store_true", help="rerun OUT's `error` and `timeout` rows, each replaced in place")
    a = p.parse_args()
    if not 1 <= a.jobs <= 8:
        p.error("-j must be 1 to 8 (alloc's prefixes 32.. stay below the next lane's)")
    if os.path.exists(a.out) and not (a.resume or a.retry):
        p.error("%s exists: --resume to continue it, or name another file" % a.out)
    if a.retry and (a.resume or not os.path.exists(a.out)):
        p.error("--retry reruns rows of an existing OUT, and does not go with --resume")
    if not alloc.debugger_ok():
        print("solve_all: needs winedbg and gdb")
        return 2
    cfg = Config()
    done, fields, old = set(), COLS, []
    if os.path.exists(a.out):
        with open(a.out) as f:
            rd = csv.DictReader(f, delimiter="\t")
            old = list(rd)
            fields = rd.fieldnames or COLS
        done = {r["address"] for r in old}
    if a.retry:
        work = retry_work(cfg, old, a.module)
    else:
        work = [r for r in todo(cfg, a.module) if r["address"] not in done]
    if a.only:
        want = {x.strip().lower() for x in a.only.split(",")}
        work = [r for r in work if r["address"].lower() in want]
    if a.limit:
        work = work[:a.limit]
    print("%d DIFF functions to solve (%d %s %s), %d at a time, %d compiles each, budget %s, timeout %ds"
          % (len(work), len(done), "rows in" if a.retry else "already in", a.out, a.parallel, a.jobs,
             a.solve_budget or "none", a.timeout), flush=True)
    new = not os.path.exists(a.out)
    t0 = time.time()
    lock = threading.Lock()
    free = list(range(a.lane_base, a.lane_base + a.parallel))
    nd = [0]
    with open(os.devnull if a.retry else a.out, "a", newline="") as f:
        w = csv.DictWriter(f, fields, delimiter="\t", extrasaction="ignore")
        if new:
            w.writeheader()
            f.flush()

        def put(row):
            """Append the row, or with --retry, put it in the place of the old row of its address and file."""
            if not a.retry:
                w.writerow({c: row.get(c, "") for c in fields})
                f.flush()
                return
            for k, r in enumerate(old):
                if r["address"] == row["address"] and r["file"] == row["file"] and r["function"] == row["function"]:
                    old[k] = {c: row.get(c, "") for c in fields}
            rewrite(a.out, fields, old)

        def job(r):
            with lock:
                lane = free.pop()
            try:
                row = one(cfg, r, a, lane)
            finally:
                with lock:
                    free.append(lane)
            row.update(file=r["file"], function=r["function"], address=r["address"], size=r["size"])
            with lock:
                put(row)
                nd[0] += 1
                print("%d/%d %s %s %s: %s, %s -> %s (%s compiles, %ss) %s" % (
                    nd[0], len(work), r["file"], r["address"], asm.pretty(r["function"]), row["solvable"],
                    row.get("as_is", ""), row.get("best", ""), row.get("compiles", "?"), row["seconds"],
                    (row["lead"].split("; ")[0] if row["lead"] else row["note"])), flush=True)

        with ThreadPoolExecutor(a.parallel) as ex:
            list(ex.map(job, work))
    print("done in %.0fs" % (time.time() - t0))
    summary(a.out)
    return 0


def retry_work(cfg, rows, module=None):
    """OUT's rows whose run ended in `error` or `timeout`, as todo()'s dicts, in OUT's order.  Whether the address
    is shared by two rows of one file (then the run names the function) is state/'s word where it still has
    the row, else OUT's."""
    now = {(r["file"], r["address"], r["function"]): r for r in todo(cfg)}
    shared = Counter((r["file"], r["address"]) for r in rows)
    out = []
    for r in rows:
        if r["solvable"] not in ("error", "timeout") or (module and module not in r["file"]):
            continue
        hit = now.get((r["file"], r["address"], r["function"]))
        out.append(hit or {"file": r["file"], "address": r["address"], "function": r["function"],
                           "size": int(r["size"]) if r["size"].isdigit() else 0,
                           "shared": shared[(r["file"], r["address"])] > 1})
    return out


def rewrite(path, fields, rows):
    """OUT written whole, through a file beside it, so a run stopped midway leaves the old or the new."""
    tmp = path + ".retry"
    with open(tmp, "w", newline="") as f:
        w = csv.DictWriter(f, fields, delimiter="\t", extrasaction="ignore")
        w.writeheader()
        for r in rows:
            w.writerow({c: r.get(c, "") or "" for c in fields})
    os.replace(tmp, path)


def summary(path):
    with open(path) as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    by = Counter(r["solvable"] for r in rows)
    secs = sum(float(r["seconds"] or 0) for r in rows)
    print("summary: %d functions: %s; %d compiles, %.0f s of runs" % (
        len(rows), ", ".join("%s %d" % kv for kv in by.most_common()),
        sum(int(r["compiles"]) for r in rows if r.get("compiles", "").isdigit()), secs))
    for r in rows:
        if r["solvable"] in ("yes", "improves") or (r["solvable"] == "timeout" and r["lead"]):
            print("  %-8s %s %s %s: %s -> %s: %s" % (r["solvable"], r["file"], r["address"], asm.pretty(r["function"]),
                                                     r["as_is"], r["best"], r["lead"].split("; ")[0]))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--summary":
        summary(sys.argv[2])
    else:
        sys.exit(main())
