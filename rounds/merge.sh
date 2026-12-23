#!/bin/bash
# rounds/merge.sh BRANCH [PATH-PATTERN...] : merge a worker's branch on main, regenerate state/ (and every
# other build's, builds/NAME/state/), and evaluate it against the commit before.  Nothing is committed:
# read the result, then `git add -A src state builds && git commit`.  Run it only after the worker has
# reported, and chain what follows with `&&`: it exits 2 on a source conflict and 1 on a regression in
# ANY build (a round on 1.004 that costs 1.003 one address fails here).
#
# It prints, every time (HANDOFF.md, "How to run a round"):
#   - the gate (an address that matched must still match), for the default build and then for each build
#     of ssm.json's `builds`, with that build's change tables rewritten (scripts/build_changes.py);
#   - the DIFF functions that got worse (scripts/score.py against the last merge's scores);
#   - added source lines that look like stand-ins (`(void) x;`, `volatile`, `#pragma option`, a
#     bare `x;` statement), to be read before committing;
#   - excluded test and harness files the branch changed, and, when PATH-PATTERNs are given (the
#     files the worker was assigned, as grep -E patterns), the source files it touched outside them;
#   - the worker's trace column (scripts/trace.py) and the usage meter.
cd "$(dirname "$0")/.." || exit 1
branch=$1; shift
pre=$(git rev-parse HEAD)
git merge --no-commit --no-ff "$branch" >/dev/null 2>&1
u=$(git diff --name-only --diff-filter=U | grep -v '^state/')
if [ -n "$u" ]; then echo "SOURCE CONFLICTS (resolve, then run: bin/ssm scan --base $pre):"; echo "$u"; exit 2; fi
git checkout "$pre" -- state builds 2>/dev/null     # a worker's branch carries no state; this is for one that does
builds=$(python3 -c "import json; print(' '.join(json.load(open('ssm.json')).get('builds', {})))")
# the merged tree linked and measured first: the scan's totals carry the image's distance when the last link
# linked the objects it scans (README, "Verdicts"); the link after the scan follows the derived order
bin/ssm link >/dev/null 2>&1; bin/ssm image >/dev/null 2>&1
gate=$(bin/ssm scan --base "$pre" 2>&1 | tail -10)
echo "$gate"
# the other builds: the same sources against their own original, each with its own state and scratch
bad=0
for b in $builds; do
  g=$(bin/ssm --build "$b" scan --base "$pre" 2>&1 | grep -E "^functions:|^\.text:|^since |REGRESSED|failed" | head -14)
  echo "build $b:"; echo "$g" | sed 's/^/  /'
  echo "$g" | grep -q -- "-0 regressed" || bad=1
  SSM_BUILD="$b" PYTHONPATH=. python3 scripts/build_changes.py "builds/$b/changes.tsv" "builds/$b/pairs.tsv" 2>&1 | sed 's/^/  /'
  bin/ssm --build "$b" stop >/dev/null 2>&1
done
work=/dev/shm/ssm-$(id -u); mkdir -p "$work"
if PYTHONPATH=. python3 scripts/score.py "$work/score.new.json" >/dev/null 2>&1; then
  [ -f "$work/score.json" ] && python3 - "$work/score.json" "$work/score.new.json" <<'PY'
import json, sys
b = json.load(open(sys.argv[1]))["diff"]; a = json.load(open(sys.argv[2]))["diff"]
bd = {v[0]: (k, v) for k, v in b.items()}; ad = {v[0]: (k, v) for k, v in a.items()}
up = dn = 0; worse = []
for va, (k, v) in bd.items():
    if va in ad and len(v) > 4 and len(ad[va][1]) > 4:
        d = ad[va][1][4] - v[4]                     # layout-blind score
        if d > 0: up += 1
        if d < 0: dn += 1; worse.append((d, k.split("|")[1][:60], v[4], ad[va][1][4], v[2]))
print("DIFF functions since the last merge: %d no longer DIFF, %d better, %d worse" % (sum(1 for va in bd if va not in ad), up, dn))
for d, n, was, now, of in sorted(worse)[:12]:
    print("  WORSE %+d  %s  (%d -> %d of %d, layout-blind)" % (d, n, was, now, of))
PY
  mv "$work/score.new.json" "$work/score.json"
fi
bin/ssm stop >/dev/null 2>&1
added=$(git diff --cached "$pre" -- src | grep '^+' | grep -v '^+++')
s=$(echo "$added" | grep -nE '^\+\s*\(\s*void\s*\)\s*&?\s*\w+\s*;|\bvolatile\b|#pragma option|^\+\s*[a-z_]\w*\s*;\s*(//.*)?$' | grep -vE '^\S*\+\s*(return|break|continue)\s*;' | head -12)
[ -n "$s" ] && { echo "POSSIBLE STAND-INS in added lines (read before committing):"; echo "$s" | cut -c1-150; }
files=$(git diff --cached --name-only "$pre" -- src)
t=$(echo "$files" | grep -E 'ssTest_|/harness/' | head -8)
[ -n "$t" ] && { echo "excluded test/harness files changed (the gate does not build them):"; echo "$t" | sed 's/^/  /'; }
if [ $# -gt 0 ]; then
  pat=$(IFS='|'; echo "$*")
  o=$(echo "$files" | grep -vE "$pat" | grep -vE 'ssTest_|/harness/' | head -15)
  [ -n "$o" ] && { echo "source files touched outside the assignment:"; echo "$o" | sed 's/^/  /'; }
fi
echo "$(echo "$files" | grep -c .) source files changed"
id=${branch#worktree-agent-}
# the linked image: the order file follows state/, then link and compare (reported, not gated)
bin/ssm link --derive-order 2>/dev/null | grep -E "^unresolved|^duplicate|order changed" | grep -v ": 0" ; bin/ssm image 2>/dev/null | tail -1; bin/ssm stop >/dev/null 2>&1
python3 scripts/trace.py "$id" 2>/dev/null | head -11
python3 rounds/usage.py 2>/dev/null | head -2
echo "$gate" | grep -q -- "-0 regressed" || exit 1
[ "$bad" = 0 ] || exit 1
