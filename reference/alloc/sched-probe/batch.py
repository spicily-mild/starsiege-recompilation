"""batch.py OUTDIR MODE SRC1 SRC2 ...: compile several sources in ONE bcc32 run (as a make batch would), MODE -S or -c,
all in the first source's library directory."""
import os, sys, subprocess
sys.path.insert(0, os.getcwd())
from ssm import config, bcc

cfg = config.Config()
out, mode = os.path.abspath(sys.argv[1]), sys.argv[2]
srcs = [os.path.abspath(s) for s in sys.argv[3:]]
os.makedirs(out, exist_ok=True)
cwd = cfg.libdir(srcs[0])
rels = [os.path.relpath(s, cwd).replace("/", "\\") for s in srcs]
p = bcc.prefix_up(cfg, int(os.environ.get("LSTK", "44")))
incs = []
for s in srcs:
    d = "-I" + bcc._win(os.path.dirname(s))
    if d not in incs:
        incs.append(d)
cmd = (["wine", "C:\\BC5\\BIN\\bcc32.exe", mode] + cfg.flags + ["-I" + bcc._win(d) for d in cfg.include] + incs
       + ["-n" + bcc._win(out)] + list(bcc.PLAIN) + rels)
r = subprocess.run(cmd, cwd=cwd, env=bcc._env(p), stdin=subprocess.DEVNULL, capture_output=True, text=True,
                   errors="replace")
print(r.stdout[-1500:])
print(sorted(os.listdir(out)))
