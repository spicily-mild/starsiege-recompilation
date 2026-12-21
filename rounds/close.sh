#!/bin/bash
# rounds/close.sh AGENT_ID... : after those workers have reported and been merged -- keep their
# inbox lines (lessons/inbox.md, to be sorted into the topic files at once: HANDOFF.md), stop any
# shell a worker left running in its worktree (a wait loop, a hung heredoc), and remove their
# worktrees, branches and caches.  Only ever name workers that have reported.
cd "$(dirname "$0")/.." || exit 1
root=$(pwd)
shared=/dev/shm/ssm-$(id -u)/inbox.md
if [ -s "$shared" ]; then cat "$shared" >> lessons/inbox.md; : > "$shared"; fi
for id in "$@"; do
  p=.claude/worktrees/agent-$id
  [ -d "$p" ] || continue
  for d in /proc/[0-9]*; do                      # processes whose working directory is in the worktree
    c=$(readlink "$d/cwd" 2>/dev/null) || continue
    case "$c" in "$root/$p"|"$root/$p"/*) kill "${d#/proc/}" 2>/dev/null ;; esac
  done
  h=$(python3 -c "import hashlib,os,sys;print(hashlib.sha1(os.path.abspath(sys.argv[1]).encode()).hexdigest()[:8])" "$p")
  for q in /dev/shm/ssm-$(id -u)/$h/wine-*; do [ -d "$q" ] && WINEPREFIX=$q wineserver -k 2>/dev/null; done
  rm -rf /dev/shm/ssm-$(id -u)/$h
  git worktree unlock "$p" 2>/dev/null
  git worktree remove --force "$p" 2>/dev/null && git branch -q -D "worktree-agent-$id" 2>/dev/null
done
git worktree list | wc -l
# bring the match log up to date with the merge just committed (it reads the committed history)
python3 scripts/matchlog.py 100 >/dev/null 2>&1
