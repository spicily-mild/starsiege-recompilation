"""What was changed to make each recently matched function match: a log made from the history.

    python3 scripts/matchlog.py [N] [--out reference/MATCH-LOG.md]     # the last N (default 100)

`state/functions.tsv` is committed at every merge, so the history says at which commit an address
became MATCH.  For each of the last N addresses under `src/` that did, this prints: the date, the
address, the function, the file, its size, what it was before, the subjects of the commits in that
merge that name it (workers write `X matches: <cause>`), and the change itself: the hunks of the
file's diff over that merge that contain the function's definition (`git diff -W`, so each hunk is
a whole function).  Nothing here is judged or summarised: it is the record, to read or to mine
(which kinds of rewrite close functions, in what proportion).
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def git(*a):
    return subprocess.run(["git", "-C", ROOT] + list(a), capture_output=True, text=True, errors="replace").stdout


def table(rev):
    """address -> (status, size, module, symbol) for rows that have an address."""
    out = {}
    for l in git("show", "%s:state/functions.tsv" % rev).split("\n"):
        p = l.split("\t")
        if len(p) >= 5 and p[0].startswith("0x"):
            # several rows can share an address: MATCH wins
            if p[0] not in out or p[1] == "MATCH":
                out[p[0]] = (p[1], p[2], p[3], p[4])
    return out


def plain(sym):
    """A Borland symbol as Class::name (arguments dropped)."""
    s = sym.split("$")[0]
    if s.startswith("@"):
        parts = [x for x in s[1:].split("@") if x]
        return "::".join(parts)
    return s


def source(module):
    for ext in (".cpp", ".c", ".h", ".inl"):
        p = "src/" + module + ext
        if os.path.exists(os.path.join(ROOT, p)):
            return p
    return "src/" + module + ".cpp"


def hunks(prev, rev, path, name):
    """The hunks of path's diff over prev..rev that contain the function's definition."""
    d = git("diff", "-W", "--no-color", prev, rev, "--", path)
    last = name.split("::")[-1]
    pat = re.compile(r"^[ +-][^\s/#*].*\b%s\s*\(" % re.escape(last))
    out = []
    for h in re.split(r"(?m)^(?=@@ )", d)[1:]:
        lines = h.split("\n")
        if any(pat.match(l) for l in lines) and any(l[:1] in "+-" for l in lines[1:]):
            out.append("\n".join(lines).rstrip())
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("n", type=int, nargs="?", default=100)
    ap.add_argument("--out", default=os.path.join(ROOT, "reference", "MATCH-LOG.md"))
    ap.add_argument("--max-lines", type=int, default=120, help="per function, of the diff")
    a = ap.parse_args()
    revs = git("log", "--first-parent", "--format=%H %ad", "--date=format:%Y-%m-%d %H:%M", "--", "state/functions.tsv").strip().split("\n")
    revs = [r.split(" ", 1) for r in revs if r]
    found, cur = [], table(revs[0][0])
    for k in range(len(revs) - 1):
        rev, when = revs[k]
        prev = revs[k + 1][0]
        old = table(prev)
        for addr in sorted(cur):
            st, size, module, sym = cur[addr]
            if st == "MATCH" and old.get(addr, ("absent",))[0] != "MATCH" and os.path.exists(os.path.join(ROOT, source(module))):
                found.append((when, rev, prev, addr, plain(sym), source(module), size, old.get(addr, ("absent",))[0]))
        cur = old
        if len(found) >= a.n:
            break
    found = found[:a.n]
    out = ["# Match log: the last %d functions that reached MATCH" % len(found), "",
           "Made by `python3 scripts/matchlog.py %d` from the history of `state/functions.tsv`; run it again to bring it" % a.n,
           "up to date.  The subjects are the commits in the merge that name the function; the diff is the change to its",
           "definition over that merge.", "",
           "| # | date | address | function | file | bytes | was | commit subjects |", "|---|---|---|---|---|---|---|---|"]
    detail = []
    for k, (when, rev, prev, addr, name, path, size, was) in enumerate(found, 1):
        last = name.split("::")[-1]
        subs = [s for s in git("log", "--format=%s", "%s..%s" % (prev, rev), "--", path).strip().split("\n") if s]
        mine = [s for s in subs if last in s] or [git("log", "-1", "--format=%s", rev).strip()]
        out.append("| %d | %s | %s | `%s` | %s | %s | %s | %s |" % (k, when, addr, name, os.path.basename(path), size, was,
                                                                  "; ".join(m.replace("|", "/") for m in mine)))
        hs = hunks(prev, rev, path, name)
        body = "\n".join(hs).split("\n")
        if len(body) > a.max_lines:
            body = body[:a.max_lines] + ["... (%d more lines: git diff -W %s %s -- %s)" % (len(body) - a.max_lines, prev[:9], rev[:9], path)]
        detail += ["", "## %d. `%s` %s (%s, %s bytes, was %s)" % (k, name, addr, path, size, was), "",
                   "%s, merge %s." % (when, rev[:9])] + ["- " + m for m in mine] + ["", "```diff"] + (body if hs else ["(no hunk names the function: the change was elsewhere, e.g. a header, a type, another function of the unit)"]) + ["```"]
    open(a.out, "w").write("\n".join(out + detail) + "\n")
    print("%d functions, %s" % (len(found), os.path.relpath(a.out, ROOT)))


if __name__ == "__main__":
    sys.exit(main())
