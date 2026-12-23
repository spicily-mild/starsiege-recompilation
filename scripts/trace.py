"""How workers spent their tool calls and tokens: one column per worker, from their transcripts.

    python3 scripts/trace.py ID [ID ...]            # agent ids (the `agent-<ID>.jsonl` transcripts)
    python3 scripts/trace.py --all                  # every worker of the newest session
    python3 scripts/trace.py --dir DIR ID ...       # transcripts in another directory

A transcript repeats entries (a message is written once per content block, and resumed workers
replay): every tool call is counted once, by its id, and every model request once, by its message
id.  "minutes active" leaves out gaps of ten minutes or more (a usage-limit pause, a wait for the
coordinator).  The token rows are what the requests were billed for: fresh input, cache writes,
cache reads and output; "context at end" is the size of the last request.  Run it at every merge
(`rounds/merge.sh` does) and compare with the round before: a measure that moves the wrong way is
a rule the brief failed to get across, or a tool that is missing.
"""
import collections
import datetime
import glob
import json
import os
import re
import sys

ROWS = ["model", "tool calls", "minutes active", "minutes in all", "context at end (k)",
        "tokens: output (k)", "tokens: fresh input (k)", "tokens: cache write (k)", "tokens: cache read (k)",
        "requests",
        "Edit tool on source", "sed -i on source", "inline-script source edits", "own scripts run",
        "scratch files written", "cd-prefixed commands",
        "ssm tu", "ssm diff", "  piped to head/sed/grep", "ssm try", "  --alt", "  --variants", "  --permute",
        "  --each", "  --probe", "ssm move", "ssm outline/map", "ssm data", "full scans", "ssm sweep",
        "lessons read", "lessons added", "ghidra", "tribes source read",
        "refused: worktree guard", "refused: cd hook", "refused: permission", "other tool errors",
        "tool output (k chars)", "min to first compile"]
GAP = 600.0


def find(ids, root=None):
    """agent id -> transcript path (the newest session that has it)."""
    # Claude Code keeps a project's transcripts under its path with every other character as `-`
    proj = re.sub(r"[^A-Za-z0-9]", "-", os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    roots = [root] if root else sorted(glob.glob(os.path.join(os.path.expanduser("~/.claude/projects"),
        glob.escape(proj) + "*", "*", "subagents")), key=os.path.getmtime, reverse=True)
    out = {}
    for r in roots:
        for p in glob.glob(os.path.join(r, "agent-*.jsonl")):
            a = os.path.basename(p)[6:-6]
            if a not in out and (ids is None or a in ids):
                out[a] = p
        if ids is None and out:
            break
    return out


def one(path):
    c, t0, t1, first, active, prev = collections.Counter(), None, None, None, 0.0, None
    calls, results, usage, model = {}, {}, {}, ""
    for line in open(path):
        try:
            d = json.loads(line)
        except ValueError:
            continue
        if d.get("type") not in ("assistant", "user"):
            continue
        t = d.get("timestamp")
        if t:
            t = datetime.datetime.fromisoformat(t.replace("Z", "+00:00")).timestamp()
            t0, t1 = t0 or t, t
            if prev is not None and 0 < t - prev < GAP:
                active += t - prev
            prev = t
        m = d.get("message") or {}
        if not isinstance(m, dict):
            continue
        if m.get("usage") and m.get("id"):
            usage[m["id"]] = m["usage"]
            model = m.get("model") or model
        ct = m.get("content")
        if not isinstance(ct, list):
            continue
        for x in ct:
            if not isinstance(x, dict):
                continue
            if x.get("type") == "tool_use" and x.get("id") not in calls:
                calls[x.get("id")] = (x.get("name"), x.get("input") or {}, t)
            elif x.get("type") == "tool_result" and x.get("tool_use_id") not in results:
                r = x.get("content")
                txt = r if isinstance(r, str) else " ".join(y.get("text", "") for y in (r or []) if isinstance(y, dict))
                results[x.get("tool_use_id")] = (bool(x.get("is_error")), txt)
    c["tool calls"] = len(calls)
    for name, inp, t in calls.values():
        if name in ("Bash", "bash"):
            cmd = inp.get("command", "")
            if re.match(r"\s*cd \S+\s*(;|&&)", cmd):
                c["cd-prefixed commands"] += 1
            if re.search(r"python3? - <<", cmd) and (".replace(" in cmd or "write(" in cmd):
                c["inline-script source edits"] += 1
            if re.search(r"\bsed -i\b[^|;&]*\bsrc/|\bsed -i\b[^|;&]*\.(cpp|h)\b", cmd):
                c["sed -i on source"] += 1
            if re.search(r"(python3?|sh|bash) \S*scratchpad\S*\.(py|sh)", cmd):
                c["own scripts run"] += 1
            if "ghidra_live" in cmd:
                c["ghidra"] += 1
            if "TribesRebirth" in cmd:
                c["tribes source read"] += 1
            if re.search(r"lessons/|ssm lesson\s*($|[;&|])", cmd):
                c["lessons read"] += 1
            if re.search(r"ssm lesson [\"']", cmd):
                c["lessons added"] += 1
            for seg in re.split(r";|&&|\n", cmd):
                for k, row in (("ssm tu", "ssm tu"), ("ssm sweep", "ssm sweep"), ("ssm scan", "full scans"),
                               ("ssm move", "ssm move"), ("ssm data", "ssm data")):
                    if k in seg:
                        c[row] += 1
                if "ssm outline" in seg or "ssm map" in seg:
                    c["ssm outline/map"] += 1
                if "ssm try" in seg:
                    c["ssm try"] += 1
                    for k in ("--alt", "--variants", "--permute", "--each", "--probe"):
                        if k in seg:
                            c["  " + k] += 1
                if "ssm diff" in seg:
                    c["ssm diff"] += 1
                    if re.search(r"\|\s*(head|tail|sed|grep|awk)", seg):
                        c["  piped to head/sed/grep"] += 1
            if first is None and re.search(r"ssm (tu|diff|try)", cmd):
                first = t
        elif name == "Edit" and "/src/" in inp.get("file_path", ""):
            c["Edit tool on source"] += 1
        elif name == "Write" and "/src/" not in inp.get("file_path", ""):
            c["scratch files written"] += 1
        elif name in ("Read", "Grep", "Glob") and "TribesRebirth" in json.dumps(inp):
            c["tribes source read"] += 1
        elif name in ("Read", "Grep") and "lessons/" in json.dumps(inp):
            c["lessons read"] += 1
    for err, txt in results.values():
        c["tool output (k chars)"] += len(txt) / 1000
        if "isolated in the worktree" in txt:
            c["refused: worktree guard"] += 1
        elif "Do not prefix commands with cd" in txt:
            c["refused: cd hook"] += 1
        elif "was denied by" in txt or "Permission for this action" in txt:
            c["refused: permission"] += 1
        elif err:
            c["other tool errors"] += 1
    for u in usage.values():
        c["requests"] += 1
        c["tokens: output (k)"] += u.get("output_tokens", 0) / 1000
        c["tokens: fresh input (k)"] += u.get("input_tokens", 0) / 1000
        c["tokens: cache write (k)"] += u.get("cache_creation_input_tokens", 0) / 1000
        c["tokens: cache read (k)"] += u.get("cache_read_input_tokens", 0) / 1000
    if usage:
        u = list(usage.values())[-1]
        c["context at end (k)"] = (u.get("input_tokens", 0) + u.get("cache_creation_input_tokens", 0)
                                   + u.get("cache_read_input_tokens", 0)) / 1000
    if first and t0:
        c["min to first compile"] = (first - t0) / 60
    if t0:
        c["minutes in all"] = (t1 - t0) / 60
        c["minutes active"] = active / 60
    c["model"] = re.sub(r"^claude-", "", model or "?")
    return c


def main(argv):
    if not argv:
        raise SystemExit(__doc__)
    root = None
    if "--dir" in argv:
        k = argv.index("--dir")
        root = argv[k + 1]
        argv = argv[:k] + argv[k + 2:]
    paths = find(None if "--all" in argv else set(argv), root)
    order = sorted(paths, key=lambda a: os.path.getmtime(paths[a])) if "--all" in argv else [a for a in argv if a in paths]
    missing = [a for a in argv if a != "--all" and a not in paths]
    if missing:
        print("no transcript for: " + " ".join(missing))
    cols = [(a[:10], one(paths[a])) for a in order]
    if not cols:
        return 1
    print("%-28s" % "" + "".join("%12s" % n for n, _ in cols))
    for k in ROWS:
        if k == "model":
            print("%-28s" % k + "".join("%12s" % c.get(k, "?")[-11:] for _, c in cols))
        else:
            print("%-28s" % k + "".join("%12.1f" % c.get(k, 0) for _, c in cols))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
