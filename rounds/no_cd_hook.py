#!/usr/bin/env python3
"""PreToolUse hook for Bash: refuse a command that starts by cd-ing into a worker's worktree.

A worker's shell is already in its worktree.  The prefix does nothing useful, and it turns a plain
command into a compound one, which the harness's worktree guard then refuses when git is involved
(210 of one worker's commands carried it).  Everything else passes untouched."""
import json
import re
import sys

try:
    cmd = json.load(sys.stdin).get("tool_input", {}).get("command", "")
except ValueError:
    sys.exit(0)
if re.match(r"\s*cd\s+\S*/\.claude/worktrees/\S*\s*(;|&&)", cmd):
    print(json.dumps({"hookSpecificOutput": {
        "hookEventName": "PreToolUse",
        "permissionDecision": "deny",
        "permissionDecisionReason": "Do not prefix commands with cd: your shell is already in your worktree. "
                                    "Run the command on its own."}}))
