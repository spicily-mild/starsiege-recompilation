#!/usr/bin/env python3
"""Compile every source module with one bcc32 warning enabled (-waus: 'x is assigned a value that is never
used', -wuse: 'x is declared but never used'), list the warnings by file and line.  usage: warn.py OUT.tsv [FILTER]"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
sys.argv = [os.path.abspath(a) if a.endswith((".cpp", ".tsv")) else a for a in sys.argv]
os.chdir(ROOT)
from ssm import bcc, config  # noqa

cfg = config.Config()
out_tsv = sys.argv[1]
filt = sys.argv[2] if len(sys.argv) > 2 else ""
files = []
for d, _, fs in os.walk(cfg.src):
    for f in fs:
        if f.lower().endswith(".cpp") and filt in os.path.join(d, f):
            files.append(os.path.join(d, f))
files.sort()
N = 8
prefixes = [bcc.prefix_up(cfg, 220 + i) for i in range(N)]
scratch = os.path.join(cfg.work, "warn-obj")
os.makedirs(scratch, exist_ok=True)


def one(args):
    i, src = args
    pre = prefixes[i % N]
    cwd, cargs, _ = bcc.command(cfg, src, "-c", os.path.join(scratch, str(i % N)), ["-y", "-waus", "-wuse"])
    os.makedirs(os.path.join(scratch, str(i % N)), exist_ok=True)
    r = subprocess.run(["wine", "C:\\BC5\\BIN\\bcc32.exe"] + cargs, cwd=cwd, env=bcc._env(pre),
                       stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
    rows = []
    for l in (r.stdout + r.stderr).splitlines():
        m = re.match(r"Warning ()(\S+) (\d+): (.*)", l)
        if m:
            rows.append((os.path.relpath(src, cfg.src), m.group(2), m.group(3), m.group(1), m.group(4)))
    return rows


with ThreadPoolExecutor(N) as ex, open(out_tsv, "w") as f:
    for rows in ex.map(one, enumerate(files)):
        for r in rows:
            f.write("\t".join(r) + "\n")
        f.flush()
for p in prefixes:
    subprocess.run(["wineserver", "-k"], env=bcc._env(p))
