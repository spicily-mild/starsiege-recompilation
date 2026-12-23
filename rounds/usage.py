"""Report the Claude subscription usage of the account this machine is logged in with.

    python3 rounds/usage.py            # one line per window: used %, when it resets, how old the figure is
    python3 rounds/usage.py --max 80   # the same; exit status 1 when the all-models week is at or over 80%

The figure is what the CLI's own /usage screen prints: `claude -p /usage` (no model request, a few
seconds), run from a temporary directory with no input, its "Current session" and "Current week (..)"
lines parsed.  The weekly figure the limit applies to is the ALL-MODELS line; a per-model line (Fable)
is printed and may pass the limit (maintainer, 2026-12-09).  Touches no credentials.

The reading is kept in a small file for --cache minutes (default 5), so a hook that runs before every
tool call costs milliseconds.  When a fresh reading cannot be had, the last good one is used while
it is younger than --stale minutes (default 30); past that the answer is "unknown".

Exit status: 0 under the limit, 1 at or over it, 2 could not tell.  The hooks in
.claude/settings.json block on 1 AND on 2: an unknown figure must not let work run on (the CLI
stopped refreshing the figure it caches in ~/.claude.json, the script kept reading it, reported
"unknown", and the hook let everything through for two weeks).
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import time

CACHE = os.path.join(tempfile.gettempdir(), "ssm-usage-%d.json" % os.getuid())
LINE = re.compile(r"Current (session|week)(?: \(([^)]*)\))?:\s*([0-9]+(?:\.[0-9]+)?)% used(?:\s*·\s*resets (.*))?")


def parse(text):
    """{"session": (pct, resets), "week": [(scope, pct, resets), ..]} from the /usage screen's text."""
    out = {"session": None, "week": []}
    for line in text.splitlines():
        m = LINE.search(line)
        if not m:
            continue
        kind, scope, pct, resets = m.group(1), m.group(2) or "", float(m.group(3)), (m.group(4) or "").strip()
        if kind == "session":
            out["session"] = (pct, resets)
        else:
            out["week"].append((scope, pct, resets))
    return out


def fetch():
    r = subprocess.run(["claude", "-p", "/usage"], cwd=tempfile.gettempdir(), timeout=60,
                       stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    got = parse(r.stdout or "")
    if not got["week"]:
        raise ValueError("no weekly line in the /usage output")
    return got


def cached():
    try:
        c = json.load(open(CACHE))
        return (time.time() - c["at"]) / 60.0, c["got"]
    except Exception:
        return None, None


def reading(cache, stale):
    """(age in minutes, the parsed figures) or (None, why)."""
    age, got = cached()
    if got is not None and age <= cache:
        return age, got
    try:
        new = fetch()
        tmp = CACHE + ".%d" % os.getpid()
        with open(tmp, "w") as f:
            json.dump({"at": time.time(), "got": new}, f)
        os.replace(tmp, CACHE)
        return 0.0, new
    except Exception as e:
        if got is not None and age <= stale:
            return age, got
        return None, type(e).__name__


def main(argv):
    def opt(name, default):
        return float(argv[argv.index(name) + 1]) if name in argv else default
    limit = opt("--max", None)
    age, got = reading(opt("--cache", 5.0), opt("--stale", 30.0))
    if age is None:
        print("usage: unknown (%s): no reading of `claude -p /usage`, and none younger than --stale" % got)
        return 2
    if got.get("session"):
        print("%-22s %5.1f%%  resets %s" % ("session", got["session"][0], got["session"][1] or "-"))
    weekly = None
    for scope, pct, resets in got["week"]:
        print("%-22s %5.1f%%  resets %s" % ("week (%s)" % scope if scope else "week", pct, resets or "-"))
        if not scope or "all" in scope.lower():
            weekly = pct if weekly is None else max(weekly, pct)
    print("figure is %.0f minutes old" % age)
    if weekly is None:
        print("usage: unknown (no all-models weekly window)")
        return 2
    if limit is not None and weekly >= limit:
        print("STOP: weekly usage (all models) %.1f%% is at or over %.0f%%: no further work until it resets or the "
              "owner raises --max in .claude/settings.json" % (weekly, limit))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
