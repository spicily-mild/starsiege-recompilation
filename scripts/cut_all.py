#!/usr/bin/env python3
"""Run `ssm alloc FILE 0xVA --cut` over every DIFF function under src/, then the merge or split climb where it says so.

    python3 scripts/cut_all.py OUT.tsv [--chains DIR] [--only 0xVA,...] [--module SUBSTR] [--limit N] [-j J]
                                       [--timeout S] [--giant-timeout S] [--giant-size BYTES] [--budget N]
                                       [--lane L] [--resume] [--nice N] [--no-climb]
    python3 scripts/cut_all.py --summary OUT.tsv

`--cut` (ssm/alloc.py) rewrites the allocator's sorted table in the debugged compiler, one trial each: every
positive entry inside the 31-entry cut out (`-cN`), one and two pads at the head, the middle and the cut's last
place, the first entries below the cut in at its last place (`cN@30`), each object scored; its verdict says whether
the original's table is one entry shorter (ONE ENTRY FEWER: two locals of ours are one variable there, or a free
function's cast local is `this`), one longer (ONE ENTRY MORE), or tied at the cut.  Then, for a function where one
entry fewer or more gives MATCH or a rise, this runs the shape climb with the kinds that add or take away a local:

    fewer: bin/ssm try FILE 0xVA --shapes mergevar,sharedcounter,samereg,zeroinit --climb --beam 3 --budget 300
    more:  bin/ssm try FILE 0xVA --shapes splitcounter,splitvar,zeroinit --climb --beam 3 --budget 300

(samereg takes `--cut`'s candidate pairs first: the run before writes them to the checkout's scratch).  The chain
of each climb that rises goes to --chains (default OUT without `.tsv` + `.chains/`), `0xVA.txt`, as a variants
file: `bin/ssm try FILE 0xVA --variants CHAIN --apply min` would write it; nothing here writes to src/ or state/.

One row per function, appended and flushed as each finishes, smallest first; the functions of --giant-size bytes
or more (the two console callbacks) last, with --giant-timeout.  Columns: file, function, address, size, entries
(the table's, with a positive priority in brackets), base (`--cut`'s score of the code as it is), verdict (one
fewer, one more, a tie, the cut does not bind, rise <group> <SPEC>, nothing, timeout, error), match (the SPECs
that give MATCH), best (the best three SPECs when none matches), pairs (the merge candidates, one register
first), counters (sibling loops' counter pairs), member (a first parameter cast once into a local), climb (the
kinds run), climb_best (exact/layout before -> after, status), chain (the minimal chain), chain_file, seconds, note.

Runs are sequential, each in its own session in one lane (SSM_LANE, default 24); on a timeout its process group is
killed and `wineserver -k` run on every prefix of the lane (bcc.lane_prefix: 100 + 40 * lane + 0..39).
`--resume` skips the addresses already in OUT.
"""
import argparse
import csv
import os
import re
import signal
import subprocess
import sys
import time
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
sys.path.insert(0, os.path.join(ROOT, "scripts"))
from ssm import alloc, asm  # noqa: E402
from ssm.config import Config  # noqa: E402
import solve_all  # noqa: E402

COLS = ["file", "function", "address", "size", "entries", "base", "verdict", "match", "best", "pairs", "counters",
        "member", "climb", "climb_best", "chain", "chain_file", "seconds", "note"]
FEWER_KINDS = "mergevar,sharedcounter,samereg,zeroinit"
MORE_KINDS = "splitcounter,splitvar,zeroinit"


def lane_dirs(cfg, lane):
    return [os.path.join(cfg.work, "wine-%d" % (100 + 40 * lane + k)) for k in range(40)]


def kill(cfg, p, lane):
    try:
        os.killpg(p.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    dirs = [d for d in lane_dirs(cfg, lane) if os.path.isdir(d)]
    for d in dirs:
        subprocess.run(["wineserver", "-k"], env=dict(os.environ, WINEPREFIX=d, WINEDEBUG="-all"),
                       stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    left = []
    for _ in range(10):
        left = solve_all._group_left(p.pid, dirs)
        if not left:
            break
        time.sleep(0.5)
    return left


def run(cfg, cmd, a, lane, timeout):
    """-> (output, None) or (output so far, 'timeout after Ns; left: ..')."""
    env = dict(os.environ, SSM_LANE=str(lane))
    p = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
                         env=env, start_new_session=True, preexec_fn=(lambda: os.nice(a.nice)) if a.nice else None)
    try:
        out, _ = p.communicate(timeout=timeout)
        return out or "", None
    except subprocess.TimeoutExpired:
        left = kill(cfg, p, lane)
        out, _ = p.communicate()
        return out or "", "timeout after %ds%s" % (timeout, "; left: " + ", ".join(left) if left else "")


def parse_cut(out):
    """`ssm alloc --cut`'s output -> the row's fields."""
    row = {"note": ""}
    m = re.search(r"^   (\d+) entries \((\d+) with a positive priority\)", out, re.M)
    if m:
        row["entries"] = "%s (%s)" % m.groups()
    m = re.search(r"the cut does not bind: (\d+) entries, (\d+) with a positive", out)
    if m:
        row["entries"] = "%s (%s)" % m.groups()
    m = re.search(r"^   as it is: (.*)$", out, re.M)
    row["base"] = m.group(1) if m else ""
    m = re.search(r"^   verdict: (.*)$", out, re.M)
    row["verdict"] = m.group(1) if m else "error"
    row["match"] = " ".join(re.findall(r"^   (?:fewer|more|tie)\s+(\S+)\s.*  MATCH$", out, re.M))
    rises = re.findall(r"^   (fewer|more|tie)\s+(\S+)\s.*  rise$", out, re.M)
    row["rises"] = rises
    m = re.search(r"^   no trial matches; the best three: (.*)$", out, re.M)
    row["best"] = m.group(1) if m else ""
    sect, pairs, counters = None, [], []
    for l in out.split("\n"):
        if l.startswith("   candidates to merge"):
            sect = pairs
        elif l.startswith("   sibling loops"):
            sect = counters
        elif l.startswith("     "):
            if sect is not None and not l.strip().startswith(".."):
                sect.append(l.strip())
        else:
            sect = None
    row["pairs"] = "; ".join(pairs[:6])
    row["counters"] = "; ".join(counters[:4])
    row["member"] = "; ".join(re.findall(r"^   a member function candidate: (.*)$", out, re.M))
    if row["verdict"] == "error":
        row["note"] = (next((l for l in out.split("\n") if l.startswith("ssm alloc") or "Error" in l), "") or
                       (out.strip().split("\n")[-1] if out.strip() else "no output"))[:200]
    return row


def climb_kinds(row):
    """The climb a --cut row asks for: fewer/more by a MATCH, else by the best rise's group; None for none."""
    v = row["verdict"]
    if "one fewer" in v:
        return FEWER_KINDS
    if "one more" in v:
        return MORE_KINDS
    if v.startswith("rise fewer"):
        return FEWER_KINDS
    if v.startswith("rise more"):
        return MORE_KINDS
    return None


def parse_climb(out):
    m = re.search(r"climb result: before (\d+) exact (\d+) layout, best (\d+) exact (\d+) layout \d+ bytes, (\S+), "
                  r"\d+ steps, (\d+) variants compiled.*?; chain: (.*)", out)
    mn = re.search(r"^minimal chain \(\d+ of \d+ steps\): (.*?)(?:; written to .*)?$", out, re.M)
    if m:
        return ("%s/%s -> %s/%s %s (%s compiled)" % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5),
                                                    m.group(6)), (mn.group(1) if mn else m.group(7))[:400],
                (int(m.group(3)), int(m.group(4))) > (int(m.group(1)), int(m.group(2))) or m.group(5) == "MATCH")
    base = re.search(r"^\S+\s+0\s+(\d+)\s+(\d+)\s+\d+\s+\S+\s+(\S+)\s+as it is", out, re.M)
    if base:
        return "%s/%s, no step" % (base.group(1), base.group(2)), "-", False
    last = next((l for l in out.split("\n") if l.startswith("ssm")), "") or (out.strip().split("\n")[-1] if out.strip() else "")
    return "no result: " + last[:150], "-", False


def one(cfg, r, a, chains):
    what = [asm.pretty(r["function"]).split("::")[-1], "--at", r["address"]] if r["shared"] else [r["address"]]
    t = time.time()
    giant = r["size"] >= a.giant_size
    tmo = a.giant_timeout if giant else a.timeout
    cmd = [os.path.join(ROOT, "bin", "ssm"), "alloc", r["file"]] + (what if not r["shared"] else
                                                                     [asm.demangle(r["function"])]) + ["--cut", "-j", str(a.jobs)]
    out, why = run(cfg, cmd, a, a.lane, tmo)
    row = parse_cut(out)
    if why:
        row["verdict"], row["note"] = "timeout", why
    kinds = None if a.no_climb or why else climb_kinds(row)
    if kinds:
        chain = os.path.join(chains, r["address"] + ".txt")
        cmd = [os.path.join(ROOT, "bin", "ssm"), "try", r["file"]] + what + [
            "--shapes", kinds, "--climb", "--beam", "3", "--budget", str(a.budget), "-n", "0", "-j", str(a.jobs),
            "--chain-out", chain]
        out2, why2 = run(cfg, cmd, a, a.lane, tmo)
        best, ch, rose = parse_climb(out2)
        row.update(climb=kinds, climb_best=best, chain=ch)
        if rose and os.path.exists(chain):
            row["chain_file"] = os.path.relpath(chain, ROOT)
        elif os.path.exists(chain):
            os.remove(chain)
        if why2:
            row["note"] = (row["note"] + "; climb " + why2).strip("; ")
    row["seconds"] = "%.0f" % (time.time() - t)
    return row


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("out")
    p.add_argument("--chains", help="where the climbs' chains go (default: OUT without .tsv + .chains)")
    p.add_argument("--module")
    p.add_argument("--only", help="only these addresses (comma-separated)")
    p.add_argument("--limit", type=int)
    p.add_argument("-j", "--jobs", type=int, default=6, help="compiles at once (at most 8)")
    p.add_argument("--timeout", type=int, default=1800, help="seconds for each of the two runs of a function")
    p.add_argument("--giant-timeout", type=int, default=10800, help="the same for a function of --giant-size or more")
    p.add_argument("--giant-size", type=int, default=12000, help="bytes from which a function is a giant (run last)")
    p.add_argument("--budget", type=int, default=300, help="the climb's compiles")
    p.add_argument("--lane", type=int, default=24)
    p.add_argument("--resume", action="store_true")
    p.add_argument("--nice", type=int, default=0)
    p.add_argument("--no-climb", action="store_true")
    a = p.parse_args()
    if not 1 <= a.jobs <= 8:
        p.error("-j must be 1 to 8")
    if os.path.exists(a.out) and not a.resume:
        p.error("%s exists: --resume to continue it, or name another file" % a.out)
    if not alloc.debugger_ok():
        print("cut_all: needs winedbg and gdb")
        return 2
    cfg = Config()
    chains = a.chains or re.sub(r"\.tsv$", "", a.out) + ".chains"
    os.makedirs(chains, exist_ok=True)
    done = set()
    if os.path.exists(a.out):
        with open(a.out) as f:
            done = {(r["file"], r["address"], r["function"]) for r in csv.DictReader(f, delimiter="\t")}
    work = [r for r in solve_all.todo(cfg, a.module) if (r["file"], r["address"], r["function"]) not in done]
    if a.only:
        want = {x.strip().lower() for x in a.only.split(",")}
        work = [r for r in work if r["address"].lower() in want]
    work.sort(key=lambda r: (r["size"] >= a.giant_size, r["size"], r["address"]))
    if a.limit:
        work = work[:a.limit]
    print("%d DIFF functions (%d already in %s), -j %d, timeout %ds (giants of %d bytes or more last, %ds)" % (
        len(work), len(done), a.out, a.jobs, a.timeout, a.giant_size, a.giant_timeout), flush=True)
    new = not os.path.exists(a.out)
    t0 = time.time()
    with open(a.out, "a", newline="") as f:
        w = csv.DictWriter(f, COLS, delimiter="\t", extrasaction="ignore")
        if new:
            w.writeheader()
            f.flush()
        for k, r in enumerate(work, 1):
            row = one(cfg, r, a, chains)
            row.update(file=r["file"], function=r["function"], address=r["address"], size=r["size"])
            w.writerow({c: row.get(c, "") for c in COLS})
            f.flush()
            print("%d/%d %s %s: %s; %s%s (%ss)" % (k, len(work), r["address"], asm.pretty(r["function"]), row["verdict"],
                                                  row.get("match") or row.get("best", "")[:80],
                                                  "; climb " + row["climb_best"] if row.get("climb_best") else "",
                                                  row["seconds"]), flush=True)
    print("done in %.0fs" % (time.time() - t0))
    summary(a.out)
    return 0


def summary(path):
    with open(path) as f:
        rows = list(csv.DictReader(f, delimiter="\t"))
    by = Counter(re.sub(r"^rise .*", "rise", r["verdict"]) for r in rows)
    print("summary: %d functions: %s" % (len(rows), ", ".join("%s %d" % kv for kv in by.most_common())))
    for r in rows:
        if r["match"] or r["climb_best"]:
            print("  %s %s: %s; match %s; climb %s" % (r["address"], asm.pretty(r["function"]), r["verdict"],
                                                       r["match"] or "-", r["climb_best"] or "-"))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--summary":
        summary(sys.argv[2])
    else:
        sys.exit(main())
