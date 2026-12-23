"""bscore.py OUTDIR SRC [PREV ...]: compile PREV... then SRC in one bcc32 run (-c), and print the verdict of every
function of SRC's object that is not MATCH (as ssm scores it).  With no PREV: SRC alone (the scan's way)."""
import os, sys, subprocess
sys.path.insert(0, os.getcwd())
from ssm import config, bcc, cli
from ssm import scan as scanmod
from ssm.match import MATCH

cfg = config.Config()
out = os.path.abspath(sys.argv[1])
src = os.path.abspath(sys.argv[2])
prev = [os.path.abspath(s) for s in sys.argv[3:]]
srcs = prev + [src]
label = cli.label_of(cfg, src)
objdir = os.path.join(out, "obj")
dest = os.path.join(objdir, os.path.dirname(label))
os.makedirs(dest, exist_ok=True)
cwd = cfg.libdir(src)
rels = [os.path.relpath(s, cwd).replace("/", "\\") for s in srcs]
p = bcc.prefix_up(cfg, int(os.environ.get("LSTK", "44")))
incs = []
for s in srcs:
    d = "-I" + bcc._win(os.path.dirname(s))
    if d not in incs:
        incs.append(d)
stem = os.path.splitext(os.path.basename(src))[0]
for n in os.listdir(dest):
    if n.lower() == stem.lower() + ".obj":
        os.unlink(os.path.join(dest, n))
cmd = (["wine", "C:\\BC5\\BIN\\bcc32.exe", "-c"] + cfg.flags + ["-I" + bcc._win(d) for d in cfg.include] + incs
       + ["-n" + bcc._win(dest)] + list(bcc.PLAIN) + rels)
r = subprocess.run(cmd, cwd=cwd, env=bcc._env(p), stdin=subprocess.DEVNULL, capture_output=True, text=True,
                   errors="replace")
obj = [os.path.join(dest, n) for n in os.listdir(dest) if n.lower() == stem.lower() + ".obj"]
if not obj:
    raise SystemExit(r.stdout[-2000:])
want = os.path.join(objdir, label + ".obj")
if obj[0] != want:
    os.replace(obj[0], want)
image = scanmod.pe.Image(cfg.exe)
symbols = cli.load_symbols(cfg)
res = scanmod.scan(cfg.exe, [want], seeds=symbols, root=objdir, image=image, sources={label: src})
from ssm import asm
rr = res["resolver"]
rr.ends = scanmod.load_starts(cfg.functions)
n = m = 0
for u in res["units"]:
    if not u.is_code:
        continue
    n += 1
    if u.status == MATCH:
        m += 1
        continue
    sc = ""
    if u.va is not None:
        d = asm.diff(image, u, u.va, rr.symbols, rr, rr.extent(u.va), 0)
        sc = "%d/%d" % (d["same"], d["orig_insns"])
    print("%-6s %s %s %s" % (u.status, hex(u.va) if u.va else "-", u.name, sc))
print("%s: %d of %d functions MATCH (%s)" % (label, m, n, "after " + ", ".join(os.path.basename(x) for x in prev) if prev else "alone"))
