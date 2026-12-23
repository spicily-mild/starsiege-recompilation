"""`ssm alloc FILE NAME`: the register allocator's own table for one function, read out of bcc32.

bcc32.exe 5.02 is run under winedbg's gdb proxy (`winedbg --gdb --no-start`, gdb in batch mode) in a
private wine prefix; breakpoints in the allocator dump its candidate table.  What the addresses are and
how the allocator works: reference/BCC32-ALLOCATOR.md.  In short:

  - each variable and optimizer temporary the code uses is a record (`rec`), and gets an entry in the
    candidate table at 0x49f758 (20 bytes: weight, rec, interference set, assigned register set,
    constraint word); 0x49f754 counts them;
  - every use adds the current block weight: 256 at function level, times 4 per loop level, halved
    (+1) in the statement an `if` controls (not its `else`, a `?:`'s arms or the right of && and ||),
    divided by k (+1) in each of a switch's k arms;
  - 0x411a60 turns the counts into priorities (a temporary's is doubled; an address-taken variable's
    is quartered less 767; a volatile one is no candidate) and sorts the table, highest first, stably;
    only the first 31 entries are kept;
  - 0x418d30 colours: parameters keep their arrival register where they can, then the entries are
    taken (the first three by priority, then by register demand) and each gets the lowest free
    register its constraint allows (EAX, EDX, ECX, EBX, ESI, EDI, EBP).

`--solve` changes the order of the sorted table (a candidate moved up or down, or taken out) in the
debugged compiler's memory, at the point between the sort and the colouring, lets the compile finish,
and scores the object as `ssm try` does.  Nothing on disk is changed, and no object compiled this way
is cached or seen by the scan, `ssm tu` or `ssm try`: they live in this command's scratch directory only.
"""
import atexit
import hashlib
import os
import pty
import re
import select
import shutil
import subprocess
import tempfile
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from queue import Queue

from . import bcc

PREFIX = 32                       # wine prefixes 32.. (the pool uses 0..29, `ssm live` 30 and 31)
REGS = ("EAX", "EDX", "ECX", "EBX", "ESI", "EDI", "EBP")     # register code 0..6, and set bit 0..6
UNIT = 256                        # one use outside loops and conditionals
CAP = 31                          # entries the colouring sees
REWRITE_JOBS = 4                  # --rewrite: debugged compiles at once (prefixes PREFIX .. PREFIX + 3, as --solve's)

# the compiler's addresses (bcc32.exe 5.02, 700416 bytes)
A_PROC = 0x40618e                 # the -S writer emits a `proc near` line (once per function, -S only)
A_SORT = 0x411a60                 # priorities from counts, insertion sort (once per function)
A_SORTED = 0x411b43               # the table sorted, before indices are given out and the cut to 31
A_COLOUR = 0x418d30               # the colouring
A_COLOURED = 0x419044             # the colouring's result
TABLE, COUNT, FUNC = 0x49f758, 0x49f754, 0x49f280

_DEFS = r"""
set $proc = 0
set $fn = 0
define dumptab
  set $n = *(int*)0x49f754
  set $k = 0
  while $k < $n
    set $e = 0x49f758 + $k*20
    set $r = *(unsigned char**)($e+4)
    printf "T %d %d %x %x %x %x %x %02x %02x %02x %02x %d %s\n", $k, *(int*)$e, *(int*)($e+8), *(int*)($e+12), *(unsigned short*)($e+16), *(unsigned short*)($e+18), $r, $r[0], $r[1], $r[3], $r[4], *(int*)(*(int*)($r+8)+4), ($r[0x1c] > 0x20 ? (char*)($r+0x1c) : "-")
    set $k = $k + 1
  end
end
define dumprecs
  set $r = *(unsigned char**)(*(int*)0x49f280 + 4)
  while $r != 0
    set $t = *(unsigned char**)($r+8)
    printf "R %x %02x %02x %02x %02x %02x %02x/%d %s\n", $r, $r[0], $r[1], $r[3], $r[4], $r[5], $t[0], *(int*)($t+4), ($r[0x1c] > 0x20 ? (char*)($r+0x1c) : "-")
    set $r = *(unsigned char**)($r+16)
  end
end
break *0x40618e
commands
silent
set $proc = $proc + 1
printf "P %d\n", $proc
continue
end
"""


A_CUT_DONE = 0x411bd4             # after the cut (both paths): indices given out, the count cut to 31
PAD_BASE = TABLE + 110 * 20       # the pads' synthetic records: table entries 110..126, unused after the cut
PAD_REC = 0x28                    # bytes per synthetic record
PAD_MAX = 8                       # pads in one SPEC (the room above entry 127)


def pad_script(layout):
    """gdb commands, run at A_CUT_DONE, that insert synthetic entries in the table the compiler just cut: `layout`
    lists the new table, each place either a real entry's position in the (rewritten) sorted table or None for a
    pad.  A pad is what one entry more at that place would be to everything after the cut, and nothing else: an
    entry of weight -1 (the colouring never picks it, 0x418bc0; it gets no register, 0x419044 writes none) whose
    record is synthetic (kind 1, size 0, named `<pad>`) and on no record list, so no statement mentions it (no
    live range, no conflicts) and the home passes never see it (no frame).  The real entries take their new places:
    `rec+5` is the new index, those pushed past 31 get 31 (the cut's), the count, the all-entries mask 0x4a0174 and
    the parameter mask (EDI, `1 << index` of each kind-0 record, as 0x411b4e computes it, bits mod 32) are as the
    compiler's own code would have left them for that table."""
    T = TABLE
    N = len(layout)
    keep = min(N, CAP)
    out = ["printf \"PADDING\\n\"", "set $pedi = 0"]
    for c, j in enumerate(layout):
        if j is not None:
            out.append("if *(unsigned char*)(*(int*)(0x%x)) == 0\nset $pedi = $pedi | %d\nend" % (T + 4 + j * 20, 1 << (c % 32)))
    for c in range(keep):
        j = layout[c]
        if j is not None:
            for i in range(5):
                out.append("set $pa%d_%d = *(int*)(0x%x)" % (c, i, T + j * 20 + 4 * i))
    pushed = [j for c, j in enumerate(layout) if j is not None and c >= CAP and j < CAP]
    for j in pushed:
        out.append("set $px%d = *(int*)(0x%x)" % (j, T + 4 + j * 20))
    if N > CAP:
        out.append("set $p31 = *(int*)(0x%x)" % (T + 4 + layout[CAP] * 20))
    pads = [c for c, j in enumerate(layout) if j is None]
    for i, c in enumerate(pads):
        b = PAD_BASE + i * PAD_REC
        for o in range(0, PAD_REC, 4):
            out.append("set *(int*)(0x%x) = 0" % (b + o))
        out.append("set *(unsigned char*)(0x%x) = 1" % b)
        out.append("set *(int*)(0x%x) = 0x%x" % (b + 8, b))
        for o, ch in enumerate(b"<pad>"):
            out.append("set *(unsigned char*)(0x%x) = %d" % (b + 0x1c + o, ch))
    for c in range(keep):
        e = T + c * 20
        j = layout[c]
        if j is None:
            b = PAD_BASE + pads.index(c) * PAD_REC
            out += ["set *(int*)(0x%x) = -1" % e, "set *(int*)(0x%x) = 0x%x" % (e + 4, b)]
            out += ["set *(int*)(0x%x) = 0" % (e + 4 * i) for i in range(2, 5)]
            out.append("set *(unsigned char*)(0x%x) = %d" % (b + 5, c))
        else:
            out += ["set *(int*)(0x%x) = $pa%d_%d" % (e + 4 * i, c, i) for i in range(5)]
            out.append("set *(unsigned char*)($pa%d_1 + 5) = %d" % (c, c))
    for j in pushed:
        out.append("set *(unsigned char*)($px%d + 5) = %d" % (j, CAP))
    if N > CAP:
        out += ["set *(int*)(0x%x) = -1" % (T + CAP * 20), "set *(int*)(0x%x) = $p31" % (T + 4 + CAP * 20),
                "set *(int*)0x%x = %d" % (COUNT, CAP), "set *(int*)0x4a0174 = -1"]
    else:
        out += ["set *(int*)0x%x = %d" % (COUNT, N), "set *(int*)0x4a0174 = %d" % ((1 << N) - 1)]
    out += ["set $edi = $pedi", "printf \"PADDED\\n\"", "dumptab"]
    return "\n".join(out)


def script(target=None, perm=None, layout=None):
    """The gdb commands: count functions (F ordinal, the -S proc count at that point); for function
    `target` (an ordinal), dump the table counted, sorted and coloured; with `perm`, rewrite the sorted
    table before the colouring sees it: perm = [(new position, old position, weight)]; with `layout`
    (pad_script's), insert the pads after the cut."""
    # Every stop under winedbg's gdb stub costs about 4 ms, and a file runs the allocator for every function it
    # compiles (553 times for ssShippedProjectile.cpp), so only what is needed is armed: the counting run (no
    # target) stops at the proc writer and the sort only; a target run stops at the sort only (to count) until the
    # target's sort, arms the breakpoints after it there, and disarms everything once the target is coloured (the
    # rest of the file compiles without a stop).
    s = [_DEFS if not target else _DEFS.split("break *0x40618e")[0]]
    if not target:
        s.append("break *0x%x\ncommands\nsilent\nset $fn = $fn + 1\nprintf \"F %%d %%d\\n\", $fn, $proc\ncontinue\nend\n"
                 % A_SORT)
        s.append("continue\n")
        return "".join(s)
    want = "$fn == %d" % target
    later = ["$b_sorted"] + (["$b_cut"] if layout is not None else []) + ["$b_col"]
    s.append("break *0x%x\nset $b_sort = $bpnum\ncommands\nsilent\nset $fn = $fn + 1\nprintf \"F %%d %%d\\n\", $fn, $proc\n"
             "if %s\nprintf \"COUNTED\\n\"\ndumptab\n%s\nend\ncontinue\nend\n"
             % (A_SORT, want, "\n".join("enable " + b for b in later)))
    body = ["printf \"SORTED\\n\"", "dumptab"]
    if perm:
        for new, old, w in perm:
            body.append("set $o%d = *(int*)(0x%x + %d*20)" % (old, TABLE + 4, old))
        for new, old, w in perm:
            body.append("set *(int*)(0x%x + %d*20) = $o%d" % (TABLE + 4, new, old))
            body.append("set *(int*)(0x%x + %d*20) = %d" % (TABLE, new, w))
        body.append("printf \"PATCHED\\n\"")
        body.append("dumptab")
    s.append("break *0x%x\nset $b_sorted = $bpnum\ndisable $b_sorted\ncommands\nsilent\nif %s\n%s\nend\ncontinue\nend\n"
             % (A_SORTED, want, "\n".join(body)))
    if layout is not None:
        s.append("break *0x%x\nset $b_cut = $bpnum\ndisable $b_cut\ncommands\nsilent\nif %s\n%s\nend\ncontinue\nend\n"
                 % (A_CUT_DONE, want, pad_script(layout)))
    s.append("break *0x%x\nset $b_col = $bpnum\ndisable $b_col\ncommands\nsilent\nif %s\nprintf \"COLOURED\\n\"\ndumptab\n"
             "dumprecs\n%s\nend\ncontinue\nend\n" % (A_COLOURED, want, "\n".join("disable " + b for b in ["$b_sort"] + later)))
    s.append("continue\n")
    return "".join(s)


def debugger_ok():
    return bool(shutil.which("winedbg") and shutil.which("gdb"))


def run(cfg, src, prefix, mode, outdir, gdb_text, at=None, timeout=900):
    """Compile `src` (`-S` or `-c`) under winedbg's gdb proxy, running `gdb_text`; -> (gdb's output
    lines, the produced file or None, the compiler's own output)."""
    src = os.path.abspath(src)
    os.makedirs(outdir, exist_ok=True)
    # a file listed under `after` is compiled after its predecessors, as its object is (bcc.command); the
    # allocator runs of the predecessors come first in gdb's count (see table())
    cwd, args, files = bcc.command(cfg, src, mode, outdir, None, at)
    ext = ".asm" if mode == "-S" else ".obj"
    for _, stem in files:
        for n in os.listdir(outdir):
            if n.lower() == stem.lower() + ext:
                os.unlink(os.path.join(outdir, n))
    stem = files[-1][1]
    master, slave = pty.openpty()
    p = subprocess.Popen(["winedbg", "--gdb", "--no-start", "C:\\BC5\\BIN\\bcc32.exe"] + args, cwd=cwd,
                         env=bcc._env(prefix), stdin=subprocess.DEVNULL, stdout=slave, stderr=slave)
    os.close(slave)
    buf, port, t = b"", None, time.time()
    while time.time() - t < 60:
        r, _, _ = select.select([master], [], [], 1)
        if r:
            try:
                buf += os.read(master, 4096)
            except OSError:
                break
            m = re.search(rb"target remote localhost:(\d+)", buf)
            if m:
                port = m.group(1).decode()
                break
        if p.poll() is not None:
            break
    if port is None:
        p.kill()
        os.close(master)
        return [], None, "winedbg did not offer a gdb connection: " + buf.decode(errors="replace")[-300:]
    fd, path = tempfile.mkstemp(suffix=".gdb", dir=outdir)
    with os.fdopen(fd, "w") as f:
        f.write(gdb_text)
    try:
        g = subprocess.run(["gdb", "-batch", "-nx", "-ex", "set pagination off", "-ex", "set architecture i386",
                            "-ex", "target remote localhost:" + port, "-x", path],
                           capture_output=True, text=True, errors="replace", timeout=timeout)
        out = g.stdout.splitlines()
        gerr = g.stderr.strip()
    except subprocess.TimeoutExpired:
        out, gerr = [], "gdb timed out after %ds" % timeout
        p.kill()
    # the compiler's own messages come through the pty
    rest = b""
    try:
        p.wait(timeout=30)
    except subprocess.TimeoutExpired:
        p.kill()
    while True:
        r, _, _ = select.select([master], [], [], 0.1)
        if not r:
            break
        try:
            chunk = os.read(master, 65536)
        except OSError:
            break
        if not chunk:
            break
        rest += chunk
    os.close(master)
    os.unlink(path)
    produced = None
    for n in os.listdir(outdir):
        if n.lower() == stem.lower() + ext:
            produced = os.path.join(outdir, n)
    log = (buf + rest).decode(errors="replace")
    if gerr:
        log += "\n[gdb] " + gerr
    if produced is None and not gerr.startswith("gdb timed out"):
        # under winedbg the compiler's own messages do not reach the pty (only the debugger's DLL lines and
        # "exit process (1)" do): compile once more without the debugger and give its errors
        try:
            r = subprocess.run(["wine", "C:\\BC5\\BIN\\bcc32.exe"] + args, cwd=cwd, env=bcc._env(prefix),
                               stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", timeout=300)
            said = [l for l in (r.stdout + r.stderr).splitlines() if re.match(r"\s*(Error|Fatal)\b", l)]
            if said:
                log += "\n[bcc32] " + "\n[bcc32] ".join(said[:4])
        except (OSError, subprocess.TimeoutExpired):
            pass
    return out, produced, log


# ---------------------------------------------------------------------------------------------
# reading the dump

class Entry:
    __slots__ = ("k", "w", "conflicts", "got", "con", "con2", "rec", "kind", "flags", "r3", "code", "size", "name")

    def __init__(self, f):
        self.k, self.w = int(f[1]), int(f[2])
        self.conflicts, self.got, self.con, self.con2, self.rec = (int(x, 16) for x in f[3:8])
        self.kind, self.flags, self.r3, self.code = (int(x, 16) for x in f[8:12])
        self.size = int(f[12])
        self.name = f[13] if len(f) > 13 else "-"

    @property
    def temp(self):
        return self.name == "-"

    def reg(self):
        if not self.got:
            return None
        b = (self.got & -self.got).bit_length() - 1
        return REGS[b] if b < len(REGS) else "bit%d" % b


def parse(lines):
    """gdb output -> {"F": [(fn, proc)], "COUNTED"|"SORTED"|"PATCHED"|"COLOURED": [Entry], "R": [records]}."""
    out = {"F": [], "R": []}
    cur = None
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "F" and len(f) == 3:
            out["F"].append((int(f[1]), int(f[2])))
        elif f[0] in ("COUNTED", "SORTED", "PATCHED", "PADDED", "COLOURED"):
            cur = out.setdefault(f[0], [])
        elif f[0] == "T" and cur is not None and len(f) >= 13:
            cur.append(Entry(f))
        elif f[0] == "R" and len(f) >= 7:
            out["R"].append(f[1:])
    return out


def label(tab, e):
    """The name `?live` comments give an entry: its own, or @tempN by its place after the sort."""
    if not e.temp:
        return e.name
    return "@temp%d" % e.k


def mentions(w):
    return "%.2f" % (w / UNIT) if w % UNIT else "%d" % (w // UNIT)


# ---------------------------------------------------------------------------------------------
# the function

def _prefix(cfg, k=0):
    return bcc.prefix_up(cfg, bcc.lane_prefix(PREFIX + k))


def _run_dir(cfg):
    """This run's own scratch: the lane's directory, then this process's id.  Two runs in one checkout
    (one lane or two) never share a file; a run removes its own directory when it exits, and on its
    first use, the directories of runs whose process is gone (killed before they could)."""
    lane_dir = os.path.join(cfg.work, "alloc" if not bcc.lane() else "alloc-%d" % bcc.lane())
    d = os.path.join(lane_dir, str(os.getpid()))
    if d not in _RUNS:
        _RUNS.add(d)
        try:
            for n in os.listdir(lane_dir):
                if n.isdigit() and int(n) != os.getpid() and not _alive(int(n)):
                    shutil.rmtree(os.path.join(lane_dir, n), ignore_errors=True)
        except OSError:
            pass
        atexit.register(shutil.rmtree, d, True)
    return d


def _alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


_RUNS = set()


def _scratch(cfg, name):
    d = os.path.join(_run_dir(cfg), name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    return d


def _proc_offset(cfg, src, asmdir):
    """A file compiled after predecessors (ssm.json `after`): their functions come first in the run's proc
    count (and in the allocator's runs, which a target ordinal counts from the run's start) -> how many
    procs their listings (in asmdir, from the same run) hold; 0 for a file compiled alone."""
    from . import live
    n = 0
    for p in bcc.chain(cfg, src):
        q = bcc._find(asmdir, os.path.splitext(os.path.basename(p))[0] + ".asm")
        if q is None:
            raise SystemExit("ssm alloc: no listing of the predecessor %s in the run" % os.path.relpath(p, cfg.src))
        with open(q, errors="replace") as f:
            n += len(live.procs(f.read()))
    return n


def _source(src, text):
    """The text compiled: the variant's, else the file's (its `//@` markers name an edited file's functions)."""
    if text is not None:
        return text
    try:
        with open(src, errors="replace") as f:
            return f.read()
    except OSError:
        return None


def table(cfg, src, what, text=None):
    """The function's tables -> dict(pname, fn (live.Fn), ordinal, dump, asm text), or (None, why).
    `text`: a variant of the file, compiled from a copy laid out as `ssm try` lays out its variants."""
    from . import live, omf, trial
    base = _scratch(cfg, "listing")
    at, copy = None, None
    if text is not None:
        # the copy stays for the run: --solve compiles it again (compile_scored's `at`)
        copy, at, _ = trial.layout(cfg, src, text, os.path.join(base, "copy"), lambda c, s: "copy")
    lines, asm_path, log = run(cfg, src, _prefix(cfg), "-S", os.path.join(base, "asm"), script(), at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    with open(asm_path, errors="replace") as f:
        asm_text = f.read()
    ps = live.procs(asm_text)
    chosen, why = live.select(cfg, [p[0] for p in ps], what, _source(src, text))
    if len(chosen) != 1:
        return None, why or "%d functions match" % len(chosen)
    pname = chosen[0]
    index = [p[0] for p in ps].index(pname) + 1                       # the -S proc count
    index += _proc_offset(cfg, src, os.path.join(base, "asm"))
    fs = parse(lines)["F"]
    ords = [fn for fn, proc in fs if proc == index]
    if len(ords) != 1:
        return None, ("the allocator ran %d times for %s (proc %d of %d; %d runs in all): cannot tell its table"
                      % (len(ords), pname, index, len(ps), len(fs)))
    for attempt in range(2):
        lines2, _, log2 = run(cfg, src, _prefix(cfg), "-S", os.path.join(base, "asm"), script(ords[0]), at)
        dump = parse(lines2)
        if "SORTED" in dump:
            break
    if "SORTED" not in dump:
        # the breakpoint after the sort is reached for every allocator run, an empty table included (it then
        # dumps no rows): no dump means the debugged compile itself failed, twice
        return None, ("the debugged compile gave no table for %s (run %d; COUNTED %s), twice: %s"
                      % (pname, ords[0], "dumped" if "COUNTED" in dump else "not reached",
                         " | ".join(log2.strip().split("\n")[-4:])[-600:] or "no output"))
    if text is None:
        with open(src, errors="replace") as f:
            source_text = f.read()
    else:
        source_text = text
    names = live.names_of(asm_text)
    types = omf.Types(live.segment_bytes(asm_text, "$$BTYPES"))
    body, syms = next((b, s) for n, b, s in ps if n == pname)
    fn = live.Fn(pname, body, syms, names, source_text.split("\n"), types)
    return {"pname": pname, "fn": fn, "ordinal": ords[0], "dump": dump, "asm": asm_text, "procs": len(ps),
            "at": at, "copy": copy}, None


def originals(cfg, src, fn, text=None):
    """{our occupant name: Counter(original register)} from `ssm live --against`'s pairing, or (None, note)."""
    from . import live
    bs, note = live.against(cfg, src, fn, text)
    if bs is None:
        return None, note
    out = {}
    for k, per in enumerate(bs.occ):
        regs = fn.at[k] if k < len(fn.at) else {}
        for ours, theirs in per.items():
            v = regs.get(ours)
            if v and theirs:
                out.setdefault(v, Counter()).update(theirs)
    return out, note


def render(t, orig=None, note=None):
    from . import live
    d = t["dump"]
    fn = t["fn"]
    sorted_ = d.get("SORTED") or []
    coloured = {e.rec: e for e in d.get("COLOURED") or []}
    counted = {e.rec: e for e in d.get("COUNTED") or []}
    model = {r[0]: r for r in fn.weights()}
    out = ["== %s (the allocator's run %d)" % (t["pname"], t["ordinal"]),
           "   the compiler's own table (bcc32 under a debugger), in its order after the sort; `uses` is the counted",
           "   weight in uses at function level (1 per use, x4 per loop level, halved in an if's own statement, /k in a switch's k arms), `prio`",
           "   what the sort ranks by (a temporary's doubled; an address-taken variable's quartered less 3)"]
    hdr = "   %-3s %-22s %8s %8s  %-10s %-6s %-14s %s" % ("#", "candidate", "uses", "prio", "flags", "got", "model", "original")
    out.append(hdr)
    for e in sorted_:
        c = counted.get(e.rec)
        col = coloured.get(e.rec, e)
        name = label(sorted_, e)
        flags = []
        if e.flags & 0x20:
            flags.append("addr")
        if e.flags & 2 or e.r3 == 2:
            flags.append("never")
        if e.kind == 1:
            flags.append("param")
        m = model.get(name)
        mtxt = ""
        if m is not None:
            mtxt = live.fmt_uses(m[4]) if m[4] is not None and m[4] > 0 else "no cand." if m[4] is None else "-1"
        o = ""
        if orig is not None and name in orig:
            o = ", ".join("%s%s" % (r, "" if n == 1 else " x%d" % n) for r, n in orig[name].most_common(2))
        got = col.reg() or ("-" if e.k < CAP else "cut")
        out.append("   %-3d %-22s %8s %8s  %-10s %-6s %-14s %s" % (
            e.k, name[:22], mentions(c.w) if c else "?", mentions(e.w) if e.w > 0 else str(e.w),
            ",".join(flags) or "-", got, mtxt, o))
    if len(sorted_) > CAP:
        out.append("   %d entries: only the first %d by priority take part in the colouring" % (len(sorted_), CAP))
    listed = {e.rec for e in sorted_}
    others = [r for r in d["R"] if int(r[0], 16) not in listed and r[-1] != "-"]
    if others:
        out.append("   records with no entry (never used as a value in a register's place): " +
                   ", ".join("%s%s" % (r[-1], " (addr)" if int(r[2], 16) & 0x20 else "") for r in others))
    if note:
        out.append("   against the original: %s" % note)
    return out


# ---------------------------------------------------------------------------------------------
# scoring an object compiled under the debugger

def near_misses(cfg, src, what, text=None):
    """The named locals one dead definition could lift into the register the original gives them -> ([(name, gap,
    holder, register, definition weight)], None) or ([], why).  From the compiler's table (`--table`) and the pairing with
    the original (its `original` column): for a local whose original register R is not ours, the entry that holds R in
    ours, conflicts with it and ranks above it; the gap between their priorities is under the weight one more definition
    adds by the live model (the block weight at its declaration, at least one use at function level: a `= 0` there or
    the declaration hoisted to the function's or the loop's top).  `ssm try --shapes --climb` tries the variants that
    name these first (zeroinit, bodydecl)."""
    from . import live
    t, why = table(cfg, src, what, text)
    if t is None:
        return [], why
    orig, note = originals(cfg, src, t["fn"], text)
    if not orig:
        return [], note or "no pairing with the original"
    fn = t["fn"]
    srt = t["dump"].get("SORTED") or []
    col = {e.rec: e for e in t["dump"].get("COLOURED") or []}
    out = []
    for kx, x in enumerate(srt):
        name = label(srt, x)
        if x.temp or name.startswith("<") or name not in orig or name not in fn.vars:
            continue
        want = orig[name].most_common(1)[0][0]
        mine = (col.get(x.rec) or x).reg()
        if want == mine:
            continue
        holders = [(j, e) for j, e in enumerate(srt[:kx]) if (col.get(e.rec) or e).reg() == want
                   and ((col.get(e.rec) or e).conflicts >> kx & 1 or (col.get(x.rec) or x).conflicts >> j & 1)]
        if not holders:
            continue
        j, e = holders[-1]
        gap = e.w - x.w
        hits = [k for k in live.mentions(fn.toks, name) if k >= fn.body]
        defw = max([live.UNIT] + [fn.weight[k] for k in hits[:1]])
        if 0 <= gap < defw:
            out.append((name, gap, label(srt, e), want, defw))
    return out, None


def unit_hit(res, cfg, src, what):
    """The scanned units that are `what`: the unit of exactly this assembly name (solve() and --rewrite pass the
    table's, the `-S` proc name), else as `ssm diff` reads a name.  A file-static function is `@name$q..` in the
    listing and plain `name` in the object's symbols (ssRunCallbackOverSetMembers): the plain name of a mangled
    free function is tried too."""
    from . import cli
    code = [u for u in res["units"] if u.is_code]
    hit = [u for u in code if u.name == what] or cli._find_unit(res, cfg, src, what)
    if not hit and what.startswith("@") and "$" in what:
        plain = what[1:what.index("$")]
        if "@" not in plain:
            hit = [u for u in code if u.name == plain]
    return hit


def score(cfg, src, what, obj, root, copy=None):
    """(status, same, original instructions, distance) of `what` in `obj`, as `ssm try` scores it; `copy`:
    the variant's text the object was compiled from (its markers and lines), else `src`."""
    from . import asm, cli, scan as scanmod
    from .match import MATCH, REF
    image = _IMAGE.get("image") or scanmod.pe.Image(cfg.exe)
    _IMAGE["image"] = image
    symbols = _IMAGE.get("symbols") or cli.load_symbols(cfg)
    _IMAGE["symbols"] = symbols
    res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=root, image=image, sources={cli.label_of(cfg, src): copy or src})
    hit = unit_hit(res, cfg, src, what)
    if not hit:
        return None
    u = hit[0]
    if u.va is None:
        return (u.status, -1, -1, -1)
    rr = res["resolver"]
    rr.ends = _IMAGE.get("starts") or scanmod.load_starts(cfg.functions)
    _IMAGE["starts"] = rr.ends
    size = u.size if u.status in (MATCH, REF) else rr.extent(u.va)
    d = asm.diff(image, u, u.va, rr.symbols, rr, size, 0)
    return (u.status, d["same"], d["orig_insns"], d["dist"])


_IMAGE = {}


def compile_scored(cfg, src, what, ordinal, perm, k, at=None, copy=None):
    """One compile under the debugger with the table rewritten by `perm`; -> (score or None, dump).
    `at`, `copy`: a variant's copy (table()'s), compiled in place of the file."""
    from . import cli
    base = _scratch(cfg, "solve-%d" % k)
    out = os.path.join(base, "obj", os.path.dirname(cli.label_of(cfg, src)))
    lines, obj, log = run(cfg, src, _prefix(cfg, k), "-c", out, script(ordinal, perm), at)
    if obj is None:
        return None, parse(lines)
    want = os.path.join(base, "obj", cli.label_of(cfg, src) + ".obj")
    if obj != want:
        os.replace(obj, want)
    try:
        dump = parse(lines)
        with open(want, "rb") as f:
            dump["DIGEST"] = hashlib.sha256(f.read()).hexdigest()      # the object, to tell two changes' apart
        return score(cfg, src, what, want, os.path.join(base, "obj"), copy), dump
    finally:
        shutil.rmtree(base, ignore_errors=True)


def _unnamed(e):
    return e.temp or e.name.startswith("<")


def moves(sorted_, top=12, window=4):
    """Single changes of the sorted table: a named variable to any other place, a temporary at most
    `window` places or to the top, or either out of the colouring; named variables and short moves first.
    -> [(change, perm)] where perm = [(new position, old position, weight)]."""
    n = len(sorted_)
    col = [e.w for e in sorted_]
    live = [e for e in sorted_ if e.w > 0]
    m = min(n, max(top, len(live) + 1))
    out = []
    for i in range(m):
        for p in range(m):
            # a named variable may go anywhere; an optimizer temporary only a few places, or to the top
            if p == i or (_unnamed(sorted_[i]) and abs(p - i) > window and p != 0):
                continue
            order = list(range(n))
            order.pop(i)
            order.insert(p, i)
            out.append((("up", i, p) if p < i else ("down", i, p), _perm(order, col, sorted_)))
        if sorted_[i].w > 0:
            order = list(range(n))
            order.pop(i)
            order.append(i)
            perm = _perm(order, col, sorted_)
            perm = [(a, b, -1 if b == i else w) for a, b, w in perm]
            out.append((("out", i, n - 1), perm))
    out.sort(key=lambda x: (_unnamed(sorted_[x[0][1]]), abs(x[0][2] - x[0][1]) if x[0][0] != "out" else 1))
    return out


def _perm(order, col, sorted_):
    """New position p holds old entry order[p] with the weight column's value at p (kept positive for
    a positive entry moved where a non-candidate was)."""
    perm = []
    for p, old in enumerate(order):
        if old == p:
            continue
        w = col[p]
        if sorted_[old].w > 0 and w <= 0:
            w = UNIT
        if sorted_[old].w <= 0 and w > 0 and p >= len(order) - 1:
            w = sorted_[old].w
        perm.append((p, old, w))
    return perm


def say(change, sorted_):
    kind, i, p = change
    e = sorted_[i]
    me = label(sorted_, e)
    if kind == "out":
        return "%s must not be a register candidate (priority %s; the original keeps it in memory)" % (me, mentions(e.w) if e.w > 0 else e.w)
    other = sorted_[p]
    them = label(sorted_, other)
    if kind == "up":
        gap = other.w - e.w
        if e.w <= 0:
            return "%s must be a candidate and outrank %s (it is none now: priority %d)" % (me, them, e.w)
        return "%s must outrank %s: %s" % (me, them, "they tie, and %s was counted first" % them if gap == 0
                                           else "it is %s short" % _gap(gap))
    gap = e.w - other.w
    return "%s must rank below %s: %s" % (me, them, "they tie, and %s was counted first" % me if gap == 0
                                          else "it is %s too heavy" % _gap(gap))


def _gap(gap):
    """A priority difference in uses: `2.99`, or `1/256` where two decimals would print 0.00 (a halving's +1)."""
    return "%d/256" % gap if abs(gap) < 2 else "%.2f" % (gap / UNIT)


def focus(sorted_, coloured, orig, reach=1):
    """The entries whose register differs from the original's (`orig`: originals()' pairing; an entry
    with no register where the original has one counts), and those `reach` places from one in the
    sorted order.  -> (differing, near) as sets of positions."""
    differ = set()
    for k, e in enumerate(sorted_):
        name = label(sorted_, e)
        if name.startswith("<") or not orig or not orig.get(name):
            continue
        if orig[name].most_common(1)[0][0] != coloured.get(e.rec, e).reg():
            differ.add(k)
    near = {j for k in differ for j in range(k - reach, k + reach + 1) if 0 <= j < len(sorted_)}
    return differ, near


def focused(singles, near):
    """`singles` with the changes that move an entry of `near`, or move another to its place, first
    (the order within each part kept)."""
    if not near:
        return singles
    hit = [m for m in singles if m[0][1] in near or m[0][2] in near]
    return hit + [m for m in singles if not (m[0][1] in near or m[0][2] in near)]


def solve(cfg, src, what, t, jobs=4, limit=400, pairs=12, log=print, near=None, singles_cap=None):
    """Search single, then paired, changes of the sorted table for one that compiles to the original.
    `near`: positions whose changes go first (focus()); `singles_cap`: once a single change has improved on
    the code as it is, the single changes stop at this many compiles (the rest of `limit` is left to the
    pairs; with no improvement they go on to `limit`).  Each better change found is logged as
    `best so far` when its chunk ends, so a run stopped from outside has said what it found.
    -> (rows, best, base, compiles) with rows [(changes, score)]."""
    sorted_ = t["dump"].get("SORTED") or []
    if not sorted_:
        return [], None, None, 0
    singles = focused(moves(sorted_), near)
    what = t.get("pname") or what               # the unit scored is the one whose table this is
    at, copy = t.get("at"), t.get("copy")       # a variant's text: the solve compiles it, not the file
    base, _ = compile_scored(cfg, src, what, t["ordinal"], [], 0, at, copy)
    log("   as it is: %s" % (_fmt(base),))
    rows = []
    used = 1
    seen = {}
    shown = [base]

    slots = Queue()
    for k in range(jobs):
        slots.put(k)

    def one(perm):
        k = slots.get()                       # each worker its own prefix and scratch directory
        try:
            return compile_scored(cfg, src, what, t["ordinal"], perm, k, at, copy)
        finally:
            slots.put(k)

    digest = {}

    def batch(items, cap, soft=None, stop=True):
        nonlocal used
        todo = [x for x in items if repr(x[1]) not in seen][:max(0, cap - used)]
        with ThreadPoolExecutor(jobs) as ex:
            for c in range(0, len(todo), 2 * jobs):           # a match ends the search
                chunk = todo[c:c + 2 * jobs]
                for (ch, perm), (sc, dump) in zip(chunk, ex.map(lambda a: one(a[1]), chunk)):
                    used += 1
                    seen[repr(perm)] = sc
                    digest[repr(perm)] = (dump or {}).get("DIGEST")
                    rows.append((ch, sc))
                if not stop:
                    continue
                b = _best(rows)
                if b and b[1] and _key(b[1]) > _key(shown[0]):
                    shown[0] = b[1]
                    log("   best so far (%d compiles): %s  %s" % (used, _fmt(b[1]), describe(b[0], sorted_)))
                if any(r[1] and r[1][0] == "MATCH" for r in rows):
                    break
                if soft and used >= soft and _key(shown[0]) > _key(base):
                    break                                     # the rest is the pairs'
        return todo

    # a table over the cut keeps three compiles of the budget for the cut's check (below)
    batch(singles, limit - (3 if len(sorted_) > CAP and limit > 6 else 0), singles_cap + 1 if singles_cap else None)
    best = _best(rows)
    cut = None
    if _cut_case(sorted_, best, base):
        # "X must not be a candidate" in a table over the cut: is it X, or one candidate fewer above the cut?
        # Every other entry above the cut taken out so far, and up to three more (within the budget) when fewer
        # than two of those gave X's object; the objects compared
        i = best[0][1]
        mine = digest.get(repr(out_perm(sorted_, i)))

        def outs():
            got = {}
            for j in range(min(CAP, len(sorted_))):
                k = repr(out_perm(sorted_, j))
                if j != i and k in seen:
                    got[j] = digest.get(k) == mine if mine and digest.get(k) else seen[k] == best[1]
            return got
        got = outs()
        if sum(got.values()) < 2:
            more = [j for j in cut_trials(sorted_, i, k=len(sorted_)) if j not in got][:3]
            batch([(("out", j, len(sorted_) - 1), out_perm(sorted_, j)) for j in more], limit, stop=False)
            got = outs()
        same = sorted((j for j in got if got[j]), key=lambda j: -sorted_[j].w)
        differ = sorted((j for j in got if not got[j]), key=lambda j: -sorted_[j].w)
        cut = {"x": i, "same": same, "differ": differ, "n": len(sorted_)}
        parts = []
        if same:
            parts.append("the same object as without %s: %s" % (label(sorted_, sorted_[i]),
                                                                ", ".join(label(sorted_, sorted_[j]) for j in same)))
        if differ:
            parts.append("another: %s" % ", ".join(label(sorted_, sorted_[j]) for j in differ))
        log("   the cut: %d entries, %d take part; other entries above it taken out: %s"
            % (len(sorted_), CAP, "; ".join(parts) or "none (no compile left in the budget)"))
        if not cut_confirmed(cut):
            cut = None
        best = _best(rows)
    if not (best and best[1] and best[1][0] == "MATCH"):
        better = sorted([r for r in rows if r[1] and base and _key(r[1]) > _key(base)], key=lambda r: _key(r[1]), reverse=True)[:pairs]
        two = []
        for a in range(len(better)):
            for b in range(a + 1, len(better)):
                ca, cb = better[a][0], better[b][0]
                if ca[1] == cb[1]:
                    continue
                order = list(range(len(sorted_)))
                for c in (ca, cb):
                    order.remove(c[1])
                    order.insert(c[2], c[1])
                perm = _perm(order, [e.w for e in sorted_], sorted_)
                outs = {c[1] for c in (ca, cb) if c[0] == "out"}
                perm = [(x, y, -1 if y in outs else w) for x, y, w in perm]
                two.append(((ca, cb), perm))
        batch(two, limit)
        best = _best(rows)
    return rows, best, base, used, cut


# ---------------------------------------------------------------------------------------------
# the cut: only the CAP heaviest entries take part in the colouring (reference/BCC32-ALLOCATOR.md,
# "Kept out without the flag").  In a table over the cut, "X must not be a candidate" often means
# "one candidate fewer above the cut": the entry at CAP then enters, and taking out any of several
# others gives the same object (HudMtrCommand::onRender, 65 entries: surface, pilot or number)

def _cut_case(sorted_, best, base):
    """Whether the best change is one candidate taken out of a table over the cut, from above the cut, and
    it beats the code as it is."""
    return (len(sorted_) > CAP and best is not None and best[1] is not None and not isinstance(best[0][0], tuple)
            and best[0][0] == "out" and best[0][1] < CAP and _key(best[1]) > _key(base))


def out_perm(sorted_, i):
    """The permutation moves() gives for ("out", i): entry i to the end, with no priority."""
    n = len(sorted_)
    order = list(range(n))
    order.pop(i)
    order.append(i)
    return [(a, b, -1 if b == i else w) for a, b, w in _perm(order, [e.w for e in sorted_], sorted_)]


def cut_trials(sorted_, i, k=3):
    """Up to k other entries above the cut whose removal, like i's, takes one candidate from above it: those
    with a positive priority nearest the cut first (their own register matters least), named before
    temporaries."""
    above = [j for j in range(min(CAP, len(sorted_)) - 1, -1, -1) if j != i and sorted_[j].w > 0]
    return ([j for j in above if not _unnamed(sorted_[j])] + [j for j in above if _unnamed(sorted_[j])])[:k]


def cut_confirmed(cut):
    """Two other entries above the cut, taken out instead, give the same object (others may give another: an
    entry with a register of its own changes more than the count above the cut)."""
    return bool(cut) and len(cut["same"]) >= 2


def say_cut(cut, sorted_, sc=None):
    """The lead for a confirmed cut: what the change says about the source."""
    names = [label(sorted_, sorted_[j]) for j in [cut["x"]] + cut["same"][:4]]
    who = ", ".join(names[:-1]) + " or " + names[-1] if len(names) > 1 else names[0]
    enters = label(sorted_, sorted_[CAP]) if len(sorted_) > CAP else "-"
    return ("the table has %d entries and only %d take part: one candidate fewer gives %s (removing %s each does; "
            "%s, #%d, then enters at position %d): merge two variables (one shared loop counter, one reused local) "
            "or drop a local read once" % (cut["n"], CAP, "the original" if sc and sc[0] == "MATCH" else "this code",
                                           who, enters, CAP, CAP))


def say_below_cut(change, sorted_, show=5):
    """The cut read the other way: a best change "X must not be a register candidate" for X at position k inside the
    cut in OUR table, X an inline's parameter or temporary (`<temp>`) or a named local of low priority (under two uses,
    or in the lower half of the 31), says that X may fall below the cut in the original: CAP - k more candidates ranked
    above it there, or X lighter.  Lists the entries ranked just below X (those that would have to rise above it).
    -> the words, or None where the reading does not apply."""
    if isinstance(change[0], tuple) or change[0] != "out":
        return None
    k = change[1]
    if k >= CAP or k >= len(sorted_):
        return None
    e = sorted_[k]
    if e.temp:
        return None                                     # an optimizer temporary: never a home, no frame reading
    inline = e.name.startswith("<")
    if not inline and not (0 < e.w < 2 * UNIT or k >= CAP // 2):
        return None
    below = [(j, sorted_[j]) for j in range(k + 1, len(sorted_)) if sorted_[j].w > 0][:show]
    return ("%s is #%d of %d in ours and may fall below the cut in the original: the original has at least %d more "
            "candidate%s ranked above it (a value ours inlines or re-reads is a named local or an inline's parameter "
            "there), or %s weighs less there; ranked just below it in ours (those that would have to rise): %s"
            % (label(sorted_, e), k, len(sorted_), CAP - k, "" if CAP - k == 1 else "s", label(sorted_, e),
               ", ".join("%s (#%d, prio %s)" % (label(sorted_, x), j, mentions(x.w)) for j, x in below) or "none"))


def _key(sc):
    if not sc:
        return (-1, -1, 0)
    return (sc[0] == "MATCH", sc[1], -sc[3])


def _best(rows):
    ok = [r for r in rows if r[1]]
    return max(ok, key=lambda r: _key(r[1])) if ok else None


def _fmt(sc):
    if not sc:
        return "does not compile"
    return "%s, %d of %d, distance %d" % sc if sc[0] != "MATCH" else "MATCH"


def named(change, dump, orig=None):
    """The entries a change names, each with its place, counted uses, priority, flags, register and the
    original's register where known: `rep (#10, 0.51 uses, prio 0.51, EAX; original EDI)`."""
    sorted_ = dump.get("SORTED") or []
    counted = {e.rec: e for e in dump.get("COUNTED") or []}
    coloured = {e.rec: e for e in dump.get("COLOURED") or []}
    ks = []
    for kind, i, p in (change if isinstance(change[0], tuple) else (change,)):
        for k in ((i,) if kind == "out" else (i, p)):
            if k not in ks:
                ks.append(k)
    out = []
    for k in ks:
        e = sorted_[k]
        name = label(sorted_, e)
        c = counted.get(e.rec)
        flags = (["addr"] if e.flags & 0x20 else []) + (["param"] if e.kind == 1 else [])
        o = ", ".join("%s%s" % (r, "" if n == 1 else " x%d" % n) for r, n in orig[name].most_common(2)) \
            if orig and orig.get(name) else "-"
        out.append("%s (#%d, %s uses, prio %s%s, %s; original %s)" % (
            name, k, mentions(c.w) if c else "?", mentions(e.w) if e.w > 0 else e.w, "".join(", " + f for f in flags),
            coloured.get(e.rec, e).reg() or ("-" if k < CAP else "cut"), o))
    return "; ".join(out)


def describe(change, sorted_, cut=None, sc=None):
    """A change in words; `cut` (solve()'s, confirmed): the single change taking out its entry, or one of the
    others that gave the same object, is said as one candidate fewer above the cut."""
    if cut and not isinstance(change[0], tuple) and change[0] == "out" and change[1] in [cut["x"]] + cut["same"]:
        return say_cut(cut, sorted_, sc)
    if isinstance(change[0], tuple):
        return " and ".join(say(c, sorted_) for c in change)
    return say(change, sorted_)


def cmd_alloc(cfg, a):
    src = os.path.abspath(a.file)
    if not debugger_ok():
        print("ssm alloc: needs winedbg and gdb")
        return 2
    from . import live
    for k in ("variants", "pick", "with_", "within"):
        setattr(a, k, getattr(a, k, None))
    v = live.variant_text(cfg, a, src)
    text = v[0] if v else None
    if v is not None:
        print("variant: %s (compiled from a copy; the source file is not changed)" % v[1])
    if getattr(a, "scratch", False):
        return cmd_scratch(cfg, a, src, text)
    if getattr(a, "frame", False):
        return cmd_frame(cfg, a, src, text)
    t, why = table(cfg, src, a.what, text)
    if t is None:
        print("ssm alloc: %s" % why)
        return 2
    for k in ("table", "rewrite", "propose", "ranges", "show", "layout", "hunks", "target", "target_from_rewrite",
              "source_rewrites", "cut", "jobs"):
        setattr(a, k, getattr(a, k, None))
    if a.cut:
        return cmd_cut(cfg, a, src, text, t)
    if getattr(a, "source", False) and (a.target or a.target_from_rewrite):
        return cmd_source(cfg, a, src, text, t)
    if a.table or a.rewrite or a.propose or a.ranges:
        return cmd_table_modes(cfg, a, src, text, t)
    budget = getattr(a, "solve_budget", None)
    orig, note = (None, None)
    if a.against or (a.solve and budget):
        orig, note = originals(cfg, src, t["fn"], text)
    print("\n".join(render(t, orig, note)), flush=True)
    if not a.solve:
        return 0
    sorted_ = t["dump"].get("SORTED") or []
    if not any(e.w > 0 for e in sorted_):
        print("   no register candidates: nothing to solve (%d entries, none with a positive priority)" % len(sorted_))
        return 0
    limit, near, cap = a.limit, None, None
    singles = moves(sorted_)
    if budget:
        # the bound: the changes about candidates whose register differs from the original's (and their
        # neighbours in priority order) first; at most `budget` compiles, a quarter kept for the pairs
        # once a single change has improved the score
        coloured = {e.rec: e for e in t["dump"].get("COLOURED") or []}
        differ, near = focus(sorted_, coloured, orig)
        limit, cap = budget, max(1, budget * 3 // 4)
        print("   --solve-budget %d: %d single changes of %d entries (%d with a positive priority); %d about the %d "
              "candidates whose register differs from the original's (%s) or their neighbours, tried first"
              % (budget, len(singles), len(sorted_), sum(1 for e in sorted_ if e.w > 0),
                 sum(1 for m in singles if m[0][1] in near or m[0][2] in near),
                 len(differ), ", ".join(label(sorted_, sorted_[k]) for k in sorted(differ)) or "none known"))
    else:
        print("   %d single changes of %d entries; at most %d compiles" % (len(singles), len(sorted_), limit))
    print("\n   solving: the sorted table rewritten in the compiler's memory, one change, then two", flush=True)
    rows, best, base, used, cut = solve(cfg, src, a.what, t, a.jobs or 4, limit, log=lambda s: print(s, flush=True),
                                   near=near, singles_cap=cap)
    ranked = sorted([r for r in rows if r[1]], key=lambda r: _key(r[1]), reverse=True)
    for ch, sc in ranked[:a.n]:
        print("   %-34s %s" % (_fmt(sc), describe(ch, sorted_, cut if best and ch == best[0] else None, sc)))
    useful = False
    capped = ", the budget" if used >= limit or sum(1 for ch, _ in rows if not isinstance(ch[0], tuple)) < len(singles) else ""
    if best and best[1] and best[1][0] == "MATCH":
        print("   solved (%d compiles): %s" % (used, describe(best[0], sorted_, cut, best[1])))
        useful = True
    elif best and base and _key(best[1]) > _key(base):
        print("   not solved by priorities (%d compiles%s); the best change: %s (%s)" % (used, capped, describe(best[0], sorted_, cut, best[1]),
                                                                                       _fmt(best[1])))
        useful = True
    elif capped:
        print("   no change tried improves on the code as it is (%d compiles, the budget; %d single changes in all)"
              % (used, len(singles)))
    else:
        print("   no change of priorities improves on the code as it is (%d compiles): the difference is not allocation order"
              % used)
    if useful:
        print("   the candidates named: " + named(best[0], t["dump"], orig))
        other_way = say_below_cut(best[0], sorted_)
        if other_way and not (cut and best[0][1] in [cut["x"]] + cut["same"]):
            print("   the cut, the other way: " + other_way)
    if getattr(a, "source", False) or a.source_rewrites:
        if not useful:
            print("   --source: no answer to look for in the source")
            return 0
        if a.source_rewrites:
            print("\n   searching the source: rewrites that change those candidates' mentions, compiled as `ssm try` compiles")
            out = a.out or os.path.join(cfg.work, "alloc-source")
            source_search(cfg, src, a.what, t, best[0], text, a.jobs, out_dir=out)
            return 0
        print("\n   searching the source for that table: combinations of weight-only rewrites, scored by the model")
        return _run_source(cfg, a, src, text, t, None, change_final(best[0], len(sorted_)), describe(best[0], sorted_))
    return 0


def change_final(change, n):
    """--solve's answer (one change or a pair) -> the target table as the base's positions (wsolve.target_from_order)."""
    order = list(range(n))
    for kind, i, p in (change if isinstance(change[0], tuple) else (change,)):
        order.remove(i)
        if kind == "out":
            order.append(i)
        else:
            order.insert(p, i)
    return order


def cmd_source(cfg, a, src, text, t):
    """`--source --target T` / `--target-from-rewrite SPEC`: wsolve's search for the table, compiled."""
    if a.target_from_rewrite:
        sorted_ = t["dump"].get("SORTED") or []
        order, outs, layout, _ = rewrite_order(a.target_from_rewrite, sorted_, creation(t))
        final = order if layout is None else [order[j] if j is not None else None for j in layout]
        return _run_source(cfg, a, src, text, t, None, final, a.target_from_rewrite)
    return _run_source(cfg, a, src, text, t, a.target, None, None)


def _run_source(cfg, a, src, text, t, target, final, spec):
    from . import wsolve
    print("== %s (the allocator's run %d): the source for a target table (ssm/wsolve.py)" % (t["pname"], t["ordinal"]))
    res = wsolve.run(cfg, src, a.what, t, target, text, depth=getattr(a, "depth", None) or 4,
                     compile_k=getattr(a, "compile", None) or 12, chain_out=getattr(a, "chain_out", None),
                     loose=getattr(a, "loose", False), jobs=a.jobs, beam=getattr(a, "beam", None) or 300,
                     budget=getattr(a, "model_budget", None) or 60000, spec=spec, final=final,
                     log=lambda s: print(s, flush=True))
    if res.get("missing"):
        print("   left: %s" % res["missing"])
    return 0


# ---------------------------------------------------------------------------------------------
# --source: the answer of --solve searched for in the source

# the rewrites that can change how often, or at what weight, a variable is mentioned: a value cached or
# read in place, a local inlined or named, a pointer hoisted, an if chain reshaped (a mention into or out
# of a conditional arm), a statement moved (into or out of a loop)
SOURCE_KINDS = ("cache", "cacheunsafe", "onceuse", "derefhoist", "addrinline", "ifchain", "earlyret", "ternary",
                "callternary", "movetouse", "swapstmt", "loophoist", "loopform", "asgncond", "elsereturn", "tailjoin",
                "casesink", "getterlocal")


def wants(change, sorted_):
    """What an answer of --solve asks of the named candidates: {name: +1 (heavier) or -1 (lighter)}."""
    out = {}
    for kind, i, p in (change if isinstance(change[0], tuple) else (change,)):
        me = sorted_[i]
        if kind == "up":
            out.setdefault(label(sorted_, me), 1)
            out.setdefault(label(sorted_, sorted_[p]), -1)
        elif kind == "down":
            out.setdefault(label(sorted_, me), -1)
            out.setdefault(label(sorted_, sorted_[p]), 1)
        else:
            out.setdefault(label(sorted_, me), -1)
    return {k: v for k, v in out.items() if not k.startswith(("@", "<"))}


def orderings(change, sorted_):
    """What an answer asks, between the named candidates: ("gap", X, Y) for X to rise above Y, ("up", X, None)
    or ("down", X, None) where the other side is an optimizer temporary (its count is not in the text) or
    X is to leave the colouring."""
    named = lambda n: not n.startswith(("@", "<"))
    out = []
    for kind, i, p in (change if isinstance(change[0], tuple) else (change,)):
        a, b = label(sorted_, sorted_[i]), label(sorted_, sorted_[p])
        if kind == "out":
            if named(a):
                out.append(("down", a, None))
            continue
        hi, lo = (a, b) if kind == "up" else (b, a)
        if named(hi) and named(lo):
            out.append(("gap", hi, lo))
        elif named(hi):
            out.append(("up", hi, None))
        elif named(lo):
            out.append(("down", lo, None))
    return out


def model_priority(fn, lines, name):
    """The live model's priority of `name` (units of 1/256 of a use) in the function's text `lines`;
    `this` counts its unqualified member names as `live.Fn.implicit` does."""
    from . import live
    toks = live.tokens(lines)
    body, _, weight = live.block_weights(toks)
    hits = [k for k in live.mentions(toks, name) if k >= body]
    if name == "this" and fn.members is not None:
        hits += [k for k in range(body, len(toks)) if toks[k] in fn.members and toks[k] not in fn.vars and
                 not (k and toks[k - 1] in (".", "->", "::", "~")) and not (k + 1 < len(toks) and toks[k + 1] == "::")]
    uses = sum(weight[k] for k in hits)
    if any(live.address_taken(toks, k) for k in hits):
        uses = (uses >> 2) - 0x2ff
        return -1 if uses <= 0 else uses
    return uses


def source_search(cfg, src, what, t, change, text=None, jobs=None, keep=60, out_dir=None, log=print):
    """Rewrites of the source (shapes.generate, SOURCE_KINDS) that move the candidates `change` names the
    way it asks, by the live model's count; compiled and ranked as `ssm try` ranks.  -> (rows, path of the
    variants file written, or None)."""
    from . import cli, live, search, shapes, trial, units
    sorted_ = t["dump"].get("SORTED") or []
    want = wants(change, sorted_)
    fn = t["fn"]
    if not want:
        log("   --source: the answer names only optimizer temporaries; nothing in the source to count")
        return [], None
    if text is None:
        with open(src, errors="replace") as f:
            text = f.read()
    lines_at = [s.line for s in fn.segs if s.line]
    if not lines_at:
        log("   --source: no line records for the function")
        return [], None
    lo = min(lines_at)
    core = next((it.core for it in units.items(text) if it.kind == "func" and it.core[0] <= lo <= it.core[1]), None)
    if core is None:
        log("   --source: no function of the file holds line %d" % lo)
        return [], None
    first, last = core
    try:
        # the named kinds first; then every kind the sweep runs, kept only where the model sees the counts move
        kinds = list(SOURCE_KINDS) + [k for k in shapes.SWEEP if k not in SOURCE_KINDS]
        vs, refused, dup = shapes.generate(text, first, last, kinds, 1, cfg)
    except (shapes.ParseError, IndexError) as e:
        log("   --source: the function does not parse (%s)" % e)
        return [], None
    flines = text.split("\n")
    base = {n: model_priority(fn, flines[first - 1:last], n) for n in want}
    order = orderings(change, sorted_)
    cands = []
    for v in vs:
        if shapes.is_locator(shapes.label(v)):
            continue
        body = shapes.apply_edits(text, v[3])
        bl = body.split("\n")
        d = len(bl) - len(flines)
        now = {n: model_priority(fn, bl[first - 1:last + d], n) for n in want}
        # each ordering the answer asks for: a gap between two named candidates must widen, a lone one's
        # count move its way; none may go the other way
        moved = {n: now[n] - base[n] for n in want if now[n] != base[n]}
        deltas = [(now[x] - now[y]) - (base[x] - base[y]) if k == "gap" else
                  (now[x] - base[x]) * (1 if k == "up" else -1) for k, x, y in order]
        if moved and any(g > 0 for g in deltas) and not any(g < 0 for g in deltas):
            cands.append((sum(deltas), v, body, moved))
    cands.sort(key=lambda c: -c[0])
    log("   --source: %s; %d rewrites of lines %d-%d (%s), %d move them that way by the model, %d compiled"
        % (", ".join("%s %s" % (n, "heavier" if w > 0 else "lighter") for n, w in want.items()), len(vs), first, last,
           ", ".join(SOURCE_KINDS[:5]) + ", ...", len(cands), min(len(cands), keep)))
    if not cands:
        return [], None
    cands = cands[:keep]
    bodies = [("as it is", text, "")] + [
        ("%s  [%s]" % (shapes.label(v), ", ".join("%s %+.2f" % (n, x / live.UNIT) for n, x in moved.items())), body, "")
        for _, v, body, moved in cands]
    rows = trial.run(cfg, src, what, bodies, None, cli.label_of, cli.load_symbols, cli._find_unit, jobs)
    b0 = rows[0]
    order = sorted(range(1, len(rows)), key=lambda k: (rows[k][1] != "MATCH", -rows[k][3], -rows[k][2], cli._dist(rows[k]), k))
    log("   %-6s %9s %9s  %s" % ("", "exact", "layout", "rewrite  [the model's change in uses]"))
    log("   %-6s %9d %9d  as it is" % (b0[1], b0[2], b0[3]))
    for k in order[:12]:
        r = rows[k]
        if r[2] < 0:
            log("   %-6s %9s %9s  %s   [%s]" % (r[1], "-", "-", r[0], (r[7] or "")[:80]))
            continue
        log("   %-6s %9s %9s  %s" % (r[1], "%d (%+d)" % (r[2], r[2] - b0[2]), "%d (%+d)" % (r[3], r[3] - b0[3]), r[0]))
    good = [k for k in order if rows[k][2] >= 0 and (rows[k][1] == "MATCH" or rows[k][3] > b0[3] or
                                                       (rows[k][3] == b0[3] and rows[k][2] > b0[2]))]
    path = None
    if out_dir and good:
        os.makedirs(out_dir, exist_ok=True)
        name = re.sub(r"[^A-Za-z0-9_]+", "_", "%s-%s" % (os.path.splitext(os.path.basename(src))[0], what)).strip("_")
        path = os.path.join(out_dir, name + ".txt")
        with open(path, "w") as f:
            f.write("# ssm alloc %s %s --solve --source: %s\n" % (os.path.relpath(src, cfg.root), what, describe(change, sorted_)))
            f.write("# as it is: %s, %d of %d (layout %d); each block below is one variant, best first\n"
                    % (b0[1], b0[2], b0[4], b0[3]))
            for k in good[:5]:
                sub = search.substitution(text, bodies[k][1])
                if sub is None:
                    continue
                r = rows[k]
                f.write("== %s -> %s %d (layout %d)\n<<<<\n%s\n====\n%s\n>>>>\n"
                        % (bodies[k][0].replace("\n", " "), r[1], r[2], r[3], sub[0], sub[1]))
        log("   --source: %d rewrite%s raise%s the score; the best written to %s (`ssm try FILE NAME --variants` takes it)"
            % (len(good), "" if len(good) == 1 else "s", "s" if len(good) == 1 else "", os.path.relpath(path, cfg.root)))
    elif not good:
        log("   --source: no rewrite raises the score")
    return rows, path


# ---------------------------------------------------------------------------------------------
# --scratch: the scratch registers' requests (reference/BCC32-ALLOCATOR.md, "The scratch registers")
#
# Every register the code generator needs for a statement temporary is asked for, one value at a time in
# code order, from one routine (0x412464).  It keeps a *round*: the scratch registers EAX, EDX, ECX not yet
# handed out; a pick takes the lowest free, allowed one still in the round, and when there is none starts a
# new round with the lowest free, allowed register.  Only the function's start resets the round.  The log is
# read with the Pentium scheduler off (-O-S: the picks are -O2's, and the code buffer then holds the
# instructions in the order the picks were made) and set beside the original's registers.

A_PICK = 0x412464                 # the picker: EAX = the allowed set; returns the register in AL
A_PICK_KEPT = 0x412492            # its return when the round goes on
A_PICK_NEW = 0x4124ba             # its return when a new round starts
A_PAIR = 0x412430                 # the EAX:EDX pair: both taken, both out of the round
A_ROUND = 0x418db3                # round = {EAX, EDX, ECX}: the colouring's set-up, once per function
FREE, ROUND, CODE = 0x4a01d0, 0x4a01dc, 0x4a090c
FULL = 7                          # EAX | EDX | ECX
SREGS = ("EAX", "EDX", "ECX", "EBX", "ESI", "EDI", "EBP", "bit7")

A_BODY_DONE = 0x41984d            # the colouring's driver: the body generated, before the prologue goes in front
BUF_JUMP = 0x4000                 # more new bytes than this between two requests: the buffer is not followed

# Breakpoints 3-7 are armed only while the chosen function is generated (from its 0x418db3 to the body's end at
# 0x41984d or the next function's start), so a large file costs two stops a function outside it.  The buffer
# (0x4a090c: the write pointer, +4 the limit, +8 the base, +0xc the size) is reallocated when it fills
# (0x40c704 doubles it and moves it), so every position is an offset from the base, as bcc32 keeps them.
_SCRATCH_GDB = r"""
set $proc = 0
set $lo = 0
set $hi = 0
set $armed = 0
define dumpsince
  set $c = *(int*)0x4a090c - *(int*)0x4a0914
  if $c > $hi
    if $c - $hi > BUFJUMP
      printf "JUMP %x %x\n", $hi, $c
    else
      printf "BUF %x %x\n", $hi, *(int*)0x4a0914 + $hi
      eval "x/%dxb %d", $c - $hi, *(int*)0x4a0914 + $hi
      printf "ENDBUF\n"
    end
  end
  set $hi = $c
end
break *0x40618e
commands
silent
set $proc = $proc + 1
continue
end
break *0x418db3
commands
silent
if $armed
  printf "LEFT %d %x\n", $proc, *(int*)0x4a090c - *(int*)0x4a0914
  set $armed = 0
  disable 3-7
end
if $proc == WANTPROC
  set $lo = *(int*)0x4a090c - *(int*)0x4a0914
  set $hi = $lo
  printf "FUNC %d %x %x\n", $proc, $lo, *(int*)0x4a0918
  set $armed = 1
  enable 3-7
end
continue
end
break *0x412464
commands
silent
printf "REQ %x %x %x %x %x %x\n", *(int*)$esp, $eax, *(int*)0x4a01d0, *(int*)0x4a01dc, *(int*)0x4a090c - *(int*)0x4a0914, *(int*)0x4a0918
dumpsince
continue
end
break *0x412492
commands
silent
printf "GOT %d 0\n", $al
continue
end
break *0x4124ba
commands
silent
printf "GOT %d 1\n", *(unsigned char*)($eax+0x4a0200)
continue
end
break *0x412430
commands
silent
printf "PAIR %x %x %x %x %x\n", *(int*)$esp, *(int*)0x4a01d0, *(int*)0x4a01dc, *(int*)0x4a090c - *(int*)0x4a0914, *(int*)0x4a0918
continue
end
break *0x41984d
commands
silent
dumpsince
printf "END %x\n", $hi
set $armed = 0
disable 3-7
continue
end
disable 3-7
continue
""".replace("BUFJUMP", str(BUF_JUMP))

# every request of every function, the picks only (`ssm alloc FILE '*' --scratch`)
_SCRATCH_ALL_GDB = r"""
set $proc = 0
break *0x40618e
commands
silent
set $proc = $proc + 1
continue
end
break *0x418db3
commands
silent
printf "FUNC %d 0 0\n", $proc
continue
end
break *0x412464
commands
silent
printf "REQ %x %x %x %x 0 0\n", *(int*)$esp, $eax, *(int*)0x4a01d0, *(int*)0x4a01dc
continue
end
break *0x412492
commands
silent
printf "GOT %d 0\n", $al
continue
end
break *0x4124ba
commands
silent
printf "GOT %d 1\n", *(unsigned char*)($eax+0x4a0200)
continue
end
break *0x412430
commands
silent
printf "PAIR %x %x %x 0 0\n", *(int*)$esp, *(int*)0x4a01d0, *(int*)0x4a01dc
continue
end
continue
"""

# who asked (the picker's return address): the code templates seen in the probes
CALLERS = {0x41b0bc: "an integer zero (xor r,r)", 0x41bae1: "a float constant store", 0x413124: "an operand into a register",
           0x4130dc: "a copy into a new register", 0x41c1ef: "a value to push", 0x41b4c2: "a vtable load",
           0x415718: "a byte zero-extended for an Int32", 0x41e76a: "a bool from a condition",
           0x421675: "the old value x++ returns"}
CALLEE_SAVED = ("EBX", "ESI", "EDI", "EBP")


def sset(m):
    return "{" + ",".join(SREGS[i] for i in range(8) if m >> i & 1) + "}"


def pick_rule(rnd, allowed, free):
    """The picker's rule -> (register bit, the round after, whether a new round started)."""
    c = rnd & allowed & free
    if c:
        b = c & -c
        return b, rnd & ~b, False
    c = allowed & free
    if not c:
        return 0, rnd, False
    b = c & -c
    return b, FULL & ~b, True


def _bit(name):
    return 1 << SREGS.index(name) if name in SREGS else 0


class Request:
    """One request of the picker: who asked (`caller`), the allowed and free sets, the round before and after,
    the register; then the buffer instruction that uses it (`ins`), its source line, the original's register
    (`orig`, or `why` it is not known), and (verdict()) its `status`."""
    __slots__ = ("n", "caller", "allowed", "free", "rnd", "ptr", "reg", "new", "after", "bad", "ins", "line", "orig",
                 "why", "status", "pair", "t", "use")

    def __init__(self, n, caller, allowed, free, rnd, ptr):
        self.n, self.caller, self.allowed, self.free, self.rnd, self.ptr = n, caller, allowed, free, rnd, ptr
        self.reg = self.new = self.after = self.ins = self.line = self.orig = self.why = self.t = self.use = None
        self.bad, self.status, self.pair = [], "", False

    @property
    def name(self):
        return "EAX:EDX" if self.pair else SREGS[self.reg & 7] if self.reg is not None and self.reg < 8 else "?"

    @property
    def broad(self):
        return bin(self.allowed & 0x7f).count("1") > 1

    def allowed_text(self):
        return "any" if self.allowed & 0x7f == 0x7f else sset(self.allowed)

    def tag(self):
        return "the EAX:EDX pair" if self.pair else CALLERS.get(self.caller, "asked from %x" % self.caller)


def parse_scratch(lines):
    """The output of _SCRATCH_GDB -> (requests, {offset: byte} of the code buffer, the function's start offset,
    how often the code generator started the wanted function, where the log lost the buffer: None or (the first
    request not followed, why)).  Positions are offsets from the buffer's base.  Each request's pick is checked
    against the rule, and its round against the one the previous pick left; a run started again (FUNC once more)
    replaces the one before."""
    reqs, mem, lo, inbuf, pend, expect, funcs, lost = [], {}, None, False, None, FULL, 0, None
    size = 0

    def lose(why):
        nonlocal lost
        if lost is None:
            lost = (len(reqs), why)

    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "BUF" and len(f) == 3:
            off, absolute, inbuf = int(f[1], 16), int(f[2], 16), True
        elif f[0] == "ENDBUF":
            inbuf = False
        elif inbuf and ":" in l:
            try:
                a = int(l.split(":", 1)[0].split()[0], 16) - absolute + off
                for k, x in enumerate(l.split(":", 1)[1].split()):
                    mem[a + k] = int(x, 16)        # written now (a pointer moved back is written again)
            except ValueError:
                pass
        elif f[0] == "FUNC":
            reqs, mem, expect, lost, pend = [], {}, FULL, None, None
            lo, size = (int(f[2], 16), int(f[3], 16)) if len(f) >= 4 else (0, 0)
            funcs += 1
        elif f[0] == "JUMP":
            lose("the code buffer's pointer jumped 0x%x bytes between two requests (another buffer)"
                 % (int(f[2], 16) - int(f[1], 16)))
        elif f[0] == "LEFT":
            lose("the code generator started another function before this one's body ended")
        elif f[0] == "REQ" and len(f) in (6, 7):
            v = [int(x, 16) for x in f[1:]]
            pend = Request(len(reqs), *v[:5])
            if len(v) == 6 and lo is not None:
                if v[4] < lo:
                    lose("the code buffer's pointer is before the function's start (+%x)" % (v[4] - lo))
                elif v[5] < size:
                    lose("the code buffer shrank (another buffer in its place)")
                size = max(size, v[5])
        elif f[0] == "GOT" and pend is not None:
            r = pend
            r.reg, r.new = int(f[1]), f[2] == "1"
            b, r.after, _ = pick_rule(r.rnd, r.allowed, r.free)
            if b.bit_length() - 1 != (r.reg & 7):
                r.bad.append("the rule predicts %s" % SREGS[max(b.bit_length() - 1, 7)])
            if expect != r.rnd:
                r.bad.append("the round moved outside the picker: %s expected" % sset(expect))
            expect = r.after
            reqs.append(r)
            pend = None
        elif f[0] == "PAIR" and len(f) >= 5:
            r = Request(len(reqs), int(f[1], 16), 3, int(f[2], 16), int(f[3], 16), int(f[4], 16))
            r.reg, r.new, r.pair, r.after = 0, False, True, int(f[3], 16) & ~3
            expect = r.after
            reqs.append(r)
        elif f[0] == "END":
            pass
    if lost is not None and lost[0] >= len(reqs):
        lost = None                              # nothing after it: the requests all followed
    return reqs, mem, lo, funcs, lost


def decode_buffer(lo, mem, starts, stop_after=None):
    """The code buffer's bytes -> [(address, text or None)]: None for a run of zero bytes, a branch or label the
    code generator fills in later (decoding goes on at the first byte after it).  `starts`: addresses known to
    begin an instruction (the requests' buffer pointers): decoding restarts there.  Decoding ends at the first
    `ret` at or after `stop_after` (the constants follow)."""
    from . import asm
    if lo is None or not mem:
        return []
    hi = max(mem) + 1
    data = bytes(mem.get(a, 0) for a in range(lo, hi))
    cuts = sorted({s for s in starts if lo < s < hi} | {hi})
    out, a = [], lo
    while a < hi:
        if data[a - lo] == 0 and a + 1 < hi and data[a + 1 - lo] == 0:
            z = a
            while z < hi and data[z - lo] == 0:
                z += 1
            out.append((a, None))
            a = z
            continue
        b = next(c for c in cuts if c > a)
        nxt = b
        for x, t in asm.disasm(data[a - lo:b - lo], a):
            if t.startswith("add BYTE PTR [eax],al") or t.startswith("(bad)"):
                nxt = x
                break
            out.append((x, t))
            if stop_after is not None and x >= stop_after and t.split(" ")[0] in ("ret", "retn"):
                return out
        if nxt == a:                      # a lone zero byte, or nothing decodes: step over it
            out.append((a, None))
            nxt = a + 1
        a = nxt
    return out


def _fine(t):
    """An instruction's text as the buffer and the object both give it: registers kept, relocated operands
    (zero or a compiler pointer in the buffer, a name or an address in the object) and branch targets out."""
    t = t.lower().strip()
    mn = t.split(" ", 1)[0]
    if (mn.startswith("j") or mn == "call") and "[" not in t:
        return mn
    t = re.sub(r"<[^>]*>", "A", t)
    t = re.sub(r"\b0x(?:[0-9a-f]{5,8}|0)\b", "A", t)
    return re.sub(r"\s+", " ", t)


def _coarse(t):
    """Every number out as well: the buffer holds a relocated operand's offset in its segment (a string's)."""
    return re.sub(r"\b0x[0-9a-f]+\b|\b\d+\b|\bA\b", "N", _fine(t))


def map_buffer(bufs, ours):
    """Our pre-scheduling instructions (`bufs`, texts) onto our object's (`ours`): the scheduler reorders and
    never renames, so an instruction is the one of the same text nearby -> {buffer index: object index}."""
    import difflib
    sm = difflib.SequenceMatcher(None, [_fine(x) for x in bufs], [_fine(x) for x in ours], autojunk=False)
    got = {}
    for blk in sm.get_matching_blocks():
        for d in range(blk.size):
            got[blk.a + d] = blk.b + d
    used = set(got.values())
    for key in (_fine, _coarse):
        kb, ko = [key(x) for x in bufs], [key(x) for x in ours]
        for i in range(len(bufs)):
            if i in got:
                continue
            # where it should be: between the neighbours already placed, a few places either way
            before = max([got[j] for j in got if j < i] or [-1])
            after = min([got[j] for j in got if j > i] or [len(ours)])
            cands = [j for j in range(max(0, before - 12), min(len(ours), after + 12)) if j not in used and ko[j] == kb[i]]
            if cands:
                j = min(cands, key=lambda j: abs(j - (before + 1)))
                got[i] = j
                used.add(j)
    return got


def _mentions(parsed, fam):
    """Places of register family `fam` in a live._parse()d instruction: [(operand, k)], k its place in a
    memory operand's registers, None where the operand is the register."""
    out = []
    for n, o in enumerate(parsed[1]):
        if o[0] == "reg" and o[1] == fam:
            out.append((n, None))
        elif o[0] == "mem":
            out += [(n, k) for k, r in enumerate(o[1]) if r == fam]
    return out


def original_register(po, pt, fam):
    """The original's register where our instruction `po` has `fam`, read from its paired instruction `pt` (both
    live._parse()d) -> (register, None) or (None, why not)."""
    if pt is None:
        return None, "the alignment pairs no instruction of the original with it"
    if po[0] != pt[0] or len(po[1]) != len(pt[1]):
        return None, "the alignment pairs it with another operation (%s)" % pt[0]
    at = _mentions(po, fam)
    if not at:
        return None, "the object's instruction there does not name it (the scheduler's order not followed)"
    got = set()
    for n, k in at:
        o = pt[1][n]
        if k is None:
            if o[0] != "reg":
                return None, "the original has a memory operand where ours has the register"
            got.add(o[1])
        elif o[0] != "mem" or len(o[1]) != len(po[1][n][1]):
            return None, "the paired operands differ in form"
        else:
            got.add(o[1][k])
    if len(got) != 1:
        return None, "the original has %s at its places" % "/".join(sorted(got))
    return got.pop(), None


def zero_idiom(parsed):
    """`xor r,r` / `sub r,r`: a zero made in a register."""
    mn, ops = parsed
    return mn in ("xor", "sub") and len(ops) == 2 and ops[0][0] == "reg" and ops[0] == ops[1]


def use_of(ins, j, fam, reach=16):
    """The first instruction after ins[j] that reads register `fam` (before it is set again) -> index or None."""
    from . import live
    for k in range(j + 1, min(len(ins), j + 1 + reach)):
        mn, ops = live._parse(ins[k][1])
        at = _mentions((mn, ops), fam)
        if not at:
            continue
        if at == [(0, None)] and (mn in ("mov", "lea", "movzx", "movsx", "pop") or zero_idiom((mn, ops))):
            return None                           # set again before any use
        return k
    return None


def same_place(po, pt):
    """Two paired instructions' memory operands name the same place (base registers aside): a store's
    pairing is safe only then."""
    for a, b in zip(po[1], pt[1]):
        if a[0] == "mem" and (b[0] != "mem" or a[2] != b[2] or len(a[1]) != len(b[1])):
            return False
    return True


def store_near(po, pt, o, t, o2t, reach=16):
    """The original's instruction that does what our po[o] does at the same place (the operation, the
    operands' kinds, the memory operand's offset), the only one near where the alignment puts it -> index or
    None.  Near: `t`, else the original's place of our nearest paired neighbour."""
    if t is None:
        near = [o2t[k] for k in sorted(o2t, key=lambda k: abs(k - o)) if abs(k - o) <= reach][:1]
        if not near:
            return None
        t = near[0] + (o - min(o2t, key=lambda k: abs(k - o)))
    mn, ops = po[o]
    hits = [k for k in range(max(0, t - reach), min(len(pt), t + reach + 1))
            if pt[k][0] == mn and len(pt[k][1]) == len(ops) and all(a[0] == b[0] for a, b in zip(ops, pt[k][1]))
            and same_place(po[o], pt[k])]
    return hits[0] if len(hits) == 1 else None


def scratch_log(cfg, src, what, text=None):
    """The scratch registers' requests of one function (`text`: a variant's), each with its instruction, source
    line and the original's register -> (dict, None) or (None, why)."""
    import copy as copymod
    import difflib
    from . import live, omf, trial
    cfg2 = copymod.copy(cfg)
    cfg2.flags = list(cfg.flags) + ["-O-S"]
    base = _scratch(cfg, "scratch")
    at = None
    if text is not None:
        _, at, _ = trial.layout(cfg, src, text, os.path.join(base, "copy"), lambda c, s: "copy")
    # the first run names the procs (the -S writer's order), the second logs the chosen one's requests
    _, asm_path, log = run(cfg2, src, _prefix(cfg), "-S", os.path.join(base, "asm"), "continue\n", at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    with open(asm_path, errors="replace") as f:
        ps = live.procs(f.read())
    chosen, why = live.select(cfg, [p[0] for p in ps], what, _source(src, text))
    if len(chosen) != 1:
        return None, why or "%d functions match" % len(chosen)
    pname = chosen[0]
    index = [p[0] for p in ps].index(pname) + 1 + _proc_offset(cfg, src, os.path.join(base, "asm"))
    lines, asm_path, log = run(cfg2, src, _prefix(cfg), "-S", os.path.join(base, "asm"),
                               _SCRATCH_GDB.replace("WANTPROC", str(index)), at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    reqs, mem, lo, funcs, lost = parse_scratch(lines)
    if lo is None:
        return None, "the code generator was not seen to start %s (proc %d): %s" % (
            pname, index, " | ".join(log.strip().split("\n")[-3:])[-400:])
    with open(asm_path, errors="replace") as f:
        asm_text = f.read()
    if text is None:
        with open(src, errors="replace") as f:
            text_ = f.read()
    else:
        text_ = text
    body, syms = next((b, s) for n, b, s in live.procs(asm_text) if n == pname)
    fn = live.Fn(pname, body, syms, live.names_of(asm_text), text_.split("\n"),
                 omf.Types(live.segment_bytes(asm_text, "$$BTYPES")))
    ptrs = [r.ptr for r in (reqs[:lost[0]] if lost else reqs)]
    code = decode_buffer(lo, mem, ptrs, max(ptrs) if ptrs else None)
    ins = [(a, t) for a, t in code if t is not None]
    # source lines: the buffer's instructions lined up with the -O-S listing's (both before the scheduler)
    lst = [(k, x) for k, s in enumerate(fn.segs) for x in s.code]
    sm = difflib.SequenceMatcher(None, [live._mnemonic(x) for _, x in lst], [live._mnemonic(t) for _, t in ins],
                                 autojunk=False)
    line_of = {}
    for blk in sm.get_matching_blocks():
        for d in range(blk.size):
            line_of[blk.b + d] = fn.segs[lst[blk.a + d][0]].line or None
    last = None
    for j in range(len(ins)):                  # an instruction the listing does not pair: the line before it
        if line_of.get(j):
            last = line_of[j]
        else:
            line_of[j] = last
    # each request's instruction: the first from its pointer, before the next request's, that names its register
    for i, r in enumerate(reqs):
        if lost and i >= lost[0]:
            r.why = "the log lost the code buffer at #%d" % lost[0]
            continue
        nxt = next((q.ptr for q in reqs[i + 1:] if q.ptr > r.ptr), None)
        fam = None if r.pair else SREGS[r.reg & 7] if r.reg is not None and r.reg < 7 else None
        first = None
        for j, (a, t) in enumerate(ins):
            if a < r.ptr:
                continue
            if first is None:
                first = j
            if nxt is not None and a >= nxt:
                break
            if fam and _mentions(live._parse(t), fam):
                r.ins = j
                break
        j = r.ins if r.ins is not None else first
        r.line = line_of.get(j) if j is not None else None
        if r.ins is not None and zero_idiom(live._parse(ins[r.ins][1])):
            r.use = use_of(ins, r.ins, fam)
        if r.pair:
            r.why = "the EAX:EDX pair: not compared"
        elif r.ins is None:
            r.why = ("no register in its code (a float constant store asks and need not use it)" if r.caller == 0x41bae1
                     else "no instruction names %s before the next request" % fam)
    # the original: our object's instructions beside the original's (as `ssm live --against` pairs them), and the
    # buffer's instructions on our object's
    al, note = live.aligned(cfg, src, fn, text)
    theirs = None
    if al is not None:
        theirs, ours, opcodes, u, paired = al
        note = "%s at 0x%08x, %d of %d of the original's instructions paired" % (u.status, u.va, paired, len(theirs))
        pt, po = [live._parse(x) for x in theirs], [live._parse(x) for x in ours]
        o2t = {j: i for i, j in live.pairs(pt, po, opcodes) if i is not None and j is not None}
        b2o = map_buffer([t for _, t in ins], ours)
        unmapped = 0
        for r in reqs:
            if r.pair or r.ins is None:
                continue
            zero = r.broad and zero_idiom(live._parse(ins[r.ins][1]))
            if zero and r.use is None:
                # the scheduler hoists a zero's `xor r,r` away from its store and the alignment pairs one `xor`
                # with any other: only the instruction that uses the zero tells the original's register
                r.why = "a zero, told only by the instruction that uses it, and none uses it before it is set again"
                continue
            o = b2o.get(r.use if zero else r.ins)
            if o is None:
                unmapped += 1
                r.why = "not found in the object (the scheduler's order not followed)"
                continue
            r.t = o2t.get(o)
            if zero and (r.t is None or not same_place(po[o], pt[r.t])):
                r.t = store_near(po, pt, o, r.t, o2t)
            r.orig, r.why = original_register(po[o], pt[r.t] if r.t is not None else None, SREGS[r.reg & 7])
            if r.orig and zero and not same_place(po[o], pt[r.t]):
                r.orig, r.why = None, ("a zero, told by its store `%s`, which the alignment pairs with another "
                                       "place's (`%s`): not safe" % (ours[o], theirs[r.t]))
            if r.orig and r.orig != r.name and not r.broad:
                # a fixed request (an argument's register, `this` in EAX) is that register on both sides: the
                # alignment has paired the instruction with another of the original's
                r.orig, r.why = None, ("a fixed request %s paired with the original's %s: not the same value (the "
                                       "alignment is not safe here)" % (r.allowed_text(), r.orig))
        note += "; %d of %d buffer instructions found in the object" % (len(b2o), len(ins))
    return {"pname": pname, "reqs": reqs, "ins": ins, "code": code, "lo": lo, "fn": fn, "theirs": theirs,
            "note": note, "src": text_.split("\n"), "funcs": funcs, "lost": lost}, None


# what verdict() says, in these words (rounds/diff.md, lessons/registers.md "Scratch registers: the round")
SAY_CANDIDATE = ("the original's value here is requested as {EAX}: it is a candidate (a named local, an inline's "
                 "parameter or result) where ours is a statement temporary: name it (`T v = <expr>;` just before its use; "
                 "for a tested inline predicate `bool v = p->inlinePredicate(); if( v ) ..`) or pass it through the "
                 "class's inline (`p->getX()`, `p->setX( v )` for a member read or written directly)")
SAY_BYTE = ("the original's byte here (a comparison's result, a byte widened) is in EAX, where the round cannot give it: it "
            "is a candidate the colouring places: a comparison's result named as a local of the field's type (`UInt8 v = "
            "( a == b ); obj->field = v;`; `bool` where the field is a bool)")
SAY_PREVIOUS = ("; or the value requested just before it, #%d at line %s (%s%s), is the candidate: a call's object or "
                "argument named as a local (`T *m = x->member; m->f( .. );`): a candidate takes its register from the "
                "colouring without using up the round, so the divergence shows one request later")
SAY_MORE = ("the original made one request more since the last restart at %s: one temporary more: a float constant "
            "store, a value loaded for a push, a call chain split at an intermediate")
SAY_FEWER = ("the original made one request fewer since the last restart at %s: one temporary fewer: a float constant "
             "store, a value loaded for a push, a call chain joined at an intermediate")
SAY_ORDER = ("; or the same requests in another order around the last callee-saved restart at %s: a request ours "
             "makes %s it the original makes %s it, so %s request(s) count in the round after it (an expression's operands in the "
             "other order: `T t = a - b;` against `T t = a; t -= b;`, the shapes kind splitasgn, also inside an "
             "inline; a candidate's definition moved: HudMtrRadar's chordSquared)")
SAY_RESTART = ("the original's round restarted here (a load into a callee-saved candidate, a fixed-register request): "
               "`T *x = e; if( x )` against `if( ( x = e ) != 0 )`")


def _where(log, r):
    """`mov edx,DWORD PTR [ebx+0x300]` (line 131) for a request."""
    if r is None:
        return "the function's start"
    t = log["ins"][r.ins][1] if r.ins is not None else "(%s)" % r.tag()
    return "`%s`%s" % (t, " (line %d)" % r.line if r.line else "")


def _restart_evidence(log, reqs, i):
    """The original's load into a callee-saved register between the request before i that has an instruction of
    the original and request i, where ours makes no request for one -> the instruction's text, or None."""
    r = reqs[i]
    theirs = log["theirs"]
    if theirs is None or r.t is None:
        return None
    from . import live
    prev = next((q for q in reversed(reqs[:i]) if q.t is not None and q.t < r.t), None)
    lo_ = prev.t + 1 if prev else max(0, r.t - 8)
    ours_fixed = any(not q.pair and q.allowed & 0x7f in (8, 0x10, 0x20, 0x40) for q in reqs[(prev.n + 1 if prev else 0):i])
    if ours_fixed:
        return None
    for k in range(lo_, r.t):
        mn, ops = live._parse(theirs[k])
        if mn in ("mov", "lea", "movzx", "movsx") and ops and ops[0][0] == "reg" and ops[0][1] in CALLEE_SAVED:
            return theirs[k]
    return None


def _callee_restart(r):
    """Whether request r started its round by taking a callee-saved register (a candidate's load: `{ESI}`)."""
    return r is not None and r.reg is not None and 3 <= (r.reg & 7) <= 6 and not r.pair


def _order_reading(log, reqs, i, Rt, reach=4):
    """The same requests in another order around the last callee-saved restart before request i: the m (1..reach)
    requests just after the restart made before it in the original (one round's worth fewer after it), or the m just
    before it made after it; the round replayed from the restart (a full round) gives the original's register Rt at
    i -> the reading's words, or ''."""
    cr = next((k for k in range(i - 1, -1, -1) if not reqs[k].pair and reqs[k].new and _callee_restart(reqs[k])), None)
    if cr is None:
        return ""

    def replay(seq):
        T = FULL
        for q in seq:
            if q.pair:
                T &= ~3
                continue
            _, T, _ = pick_rule(T, q.allowed, q.free)
        b, _, _ = pick_rule(T, reqs[i].allowed, reqs[i].free)
        return b == Rt

    after = [q for q in reqs[cr + 1:i]]
    before = [q for q in reqs[max(0, cr - reach):cr] if not q.pair and not _callee_restart(q)]
    for m in range(1, min(reach, len(after)) + 1):
        if any(_callee_restart(q) and q.new for q in after[:m]):
            break
        if replay(after[m:]):
            return SAY_ORDER % (_where(log, reqs[cr]), "after", "before", "%d fewer" % m)
    for m in range(1, len(before) + 1):
        if replay(before[-m:] + after):
            return SAY_ORDER % (_where(log, reqs[cr]), "before", "after", "%d more" % m)
    return ""


def _byte_result(log, r):
    """Whether request r's instruction is a `setcc` or a `movzx`/`movsx` from a byte: a comparison's result or a byte
    widened."""
    if r.ins is None or not log.get("ins") or r.ins >= len(log["ins"]):
        return False
    t = log["ins"][r.ins][1].strip().lower()
    mn = t.split(" ", 1)[0]
    if mn.startswith("set"):
        return True
    if mn in ("movzx", "movsx"):
        src_ = t.split(",", 1)[1] if "," in t else ""
        return "byte ptr" in src_ or src_.strip() in ("al", "dl", "cl", "bl", "ah", "dh", "ch", "bh")
    return False


def verdict(log):
    """Follow the original's round beside ours: where the original's register is known and the rule, run on the
    original's round, does not give it, the two sequences part; what the rule says about it.  A request whose
    original register differs from ours but is the one the rule gives from the original's round inherits an
    earlier divergence.  Sets each request's status -> [(request, kind, text)] in order, the first first."""
    reqs = log["reqs"]
    st = {"T": FULL, "picks": [], "restart": None}     # the original's round, its picks since it began, where

    def take(r, b, after, new):
        st["T"] = after
        if new:
            st["picks"], st["restart"] = [b], r
        else:
            st["picks"].append(b)

    divs = []
    stop = log["lost"][0] if log.get("lost") else len(reqs)
    for i, r in enumerate(reqs):
        if i >= stop:
            r.status = "lost"
            continue
        if r.pair:
            st["T"] &= ~3
            continue
        T = st["T"]
        b, after, new = pick_rule(T, r.allowed, r.free)
        pred = SREGS[b.bit_length() - 1] if b else None
        if r.orig not in SREGS[:7] or r.orig == pred:
            r.status = "?" if r.orig not in SREGS[:7] else "same" if r.orig == r.name else "inherited"
            take(r, b, after, new)
            continue
        if r.orig == r.name:
            r.status = "back in step"              # the original's round is ours again
            take(r, 1 << (r.reg & 7), r.after, r.new)
            continue
        Rt, A, F = _bit(r.orig), r.allowed, r.free
        ev = _restart_evidence(log, reqs, i)
        c = T & A & F
        more = pick_rule(T & ~(c & -c), A, F) if c else None
        prev = st["picks"][-1] & FULL if st["picks"] else 0
        fewer = pick_rule(T | prev, A, F) if prev else None
        full = pick_rule(FULL, A, F)
        if ev and T != FULL and full[0] == Rt:
            kind, text = "restart", SAY_RESTART + "; the original loads `%s` before it" % ev
            take(r, *full)
            st["restart"] = r
        elif Rt == 1 and r.broad and (A & F) & -(A & F) == 1:
            kind, text = "candidate", SAY_CANDIDATE
            if fewer and fewer[0] == Rt:
                # the request before it, made by a fixed {reg} load, would leave the round as the original's if it were
                # a candidate's (no request): a call's object or argument named as a local
                pr = next((q for q in reversed(reqs[:i]) if not q.pair), None)
                if pr is not None:
                    s_ = log["src"][pr.line - 1].strip() if pr.line and pr.line <= len(log["src"]) else ""
                    text += SAY_PREVIOUS % (pr.n, pr.line or "?", "`%s`, " % s_[:70] if s_ else "", _where(log, pr).split(" (line")[0])
            take(r, *pick_rule(T, Rt, F | Rt))
        elif Rt == 1 and r.broad and _byte_result(log, r):
            kind, text = "candidate", SAY_BYTE
            take(r, *pick_rule(T, Rt, F | Rt))
        elif more and more[0] == Rt:
            kind, text = "more", SAY_MORE % _where(log, st["restart"])
            text += _order_reading(log, reqs, i, Rt)
            st["picks"].append(c & -c)
            take(r, *more)
        elif fewer and fewer[0] == Rt:
            kind, text = "fewer", SAY_FEWER % _where(log, st["restart"])
            text += _order_reading(log, reqs, i, Rt)
            st["picks"] = st["picks"][:-1]
            take(r, *fewer)
        elif T != FULL and full[0] == Rt:
            kind, text = "restart", SAY_RESTART + "; no load into a callee-saved register is seen before it"
            take(r, *full)
            st["restart"] = r
        else:
            kind = "unexplained"
            text = ("not explained by the round: ours %s from the round %s (allowed %s, free %s: %s), the original %s, "
                    "which neither one request more or fewer since the last restart nor a new round gives"
                    % (r.name, sset(T), r.allowed_text(), sset(F & 0x7f), r.tag(), r.orig))
            take(r, *pick_rule(T, Rt, F | Rt))
        r.status = "first" if not divs else "independent"
        divs.append((r, kind, text))
    return divs


def render_scratch(log, divs, limit=10):
    reqs = log["reqs"]
    lost = log.get("lost")
    bad = sum(1 for r in reqs if r.bad)
    known = [r for r in reqs if not r.pair and r.orig in SREGS[:7]]
    out = ["== %s: the scratch registers' requests (bcc32 under a debugger, -O-S: the picks are -O2's, the code "
           "before the Pentium scheduler reorders it)" % log["pname"],
           "   %d requests; %s; the original's register known at %d (%d the same as ours)"
           % (len(reqs), "every pick as the rule says" if not bad else "%d picks NOT as the rule says" % bad,
              len(known), sum(1 for r in known if r.orig == r.name)),
           "   against the original: %s" % log["note"],
           "   pick lines: request number, register, NEW where it starts a round, the allowed set, the round before ->",
           "   after, who asked; then the original's register at the instruction that uses it (`orig`)"]
    if log["funcs"] > 1:
        out.append("   (the code generator started this function %d times: the last is shown)" % log["funcs"])
    by = {}
    for r in reqs:
        by.setdefault(r.ptr, []).append(r)
    src = log["src"]
    shown_line = None
    lo = log["lo"]
    for a, t in log["code"]:
        for r in by.pop(a, []):
            if r.status == "lost":
                continue
            out += _pick_line(r, src, shown_line)
            shown_line = r.line or shown_line
        if t is None:
            out.append("   %5x  (a branch or label, filled in later)" % (a - lo))
        else:
            out.append("   %5x  %s" % (a - lo, t))
    for a in sorted(by):
        for r in by[a]:
            if r.status == "lost":
                continue
            out += _pick_line(r, src, shown_line, " (at +%x, not an instruction start)" % (a - lo))
    if lost:
        out.append("   -- the log lost the code buffer here: requests #%d to #%d are not shown" % (lost[0], len(reqs) - 1))
    out.append("")
    lost_line = ("   the log lost the code buffer at request #%d (%s): nothing after it is judged (%d of %d requests)"
                 % (lost[0], lost[1], len(reqs) - lost[0], len(reqs))) if lost else None
    if not divs and lost:
        out.append(lost_line)
        if any(r.orig in SREGS[:7] for r in reqs[:lost[0]] if not r.pair):
            out.append("   verdict: before #%d every request whose original register is known agrees with the rule run on "
                       "the original's round; after it nothing is known" % lost[0])
        else:
            out.append("   verdict: no request before #%d has a known register of the original: nothing to compare"
                       % lost[0])
        return out
    if not divs:
        if known:
            out.append("   verdict: every request whose original register is known agrees with the rule run on the "
                       "original's round: the scratch registers are not where ours and the original part")
        else:
            out.append("   verdict: no request has a known register of the original: nothing to compare")
        return out
    first = divs[0]
    if lost_line:
        out.append(lost_line)
    out.append("   verdict: the first request where ours and the original part: " + _div_line(log, first))
    inh = sum(1 for r in reqs if r.status == "inherited")
    if inh:
        out.append("   %d later request%s differ%s only by carrying that shift on (inherited)" % (inh, "" if inh == 1 else "s", "s" if inh == 1 else ""))
    if len(divs) > 1:
        out.append("   later independent divergences:")
        for d in divs[1:limit + 1]:
            out.append("     " + _div_line(log, d))
        if len(divs) > limit + 1:
            out.append("     ... %d more" % (len(divs) - limit - 1))
    return out


def _div_line(log, d):
    r, kind, text = d
    s = log["src"][r.line - 1].strip() if r.line and r.line <= len(log["src"]) else ""
    return "#%d, line %s%s, %s: ours %s, the original %s: %s" % (
        r.n, r.line or "?", " `%s`" % s[:70] if s else "", _where(log, r).split(" (line")[0], r.name, r.orig, text)


def _pick_line(r, src, shown, where=""):
    out = []
    if r.line and r.line != shown and r.line <= len(src):
        out.append("   // line %d: %s" % (r.line, src[r.line - 1].strip()[:100]))
    if r.pair:
        out.append("      #%-3d pick EAX:EDX pair  round %s -> %s  %s" % (r.n, sset(r.rnd), sset(r.after), r.tag()))
        return out
    st = {"same": "", "inherited": "  inherited", "first": "  <- FIRST DIVERGENCE", "independent": "  <- divergence",
          "back in step": "  (the original back in step)", "?": ""}.get(r.status, "")
    orig = "orig %s" % r.orig if r.orig else "orig ? (%s)" % r.why if r.why else "orig ?"
    out.append("      #%-3d pick %-3s %-3s %-16s round %-13s -> %-13s %-34s %s%s%s%s" % (
        r.n, r.name, "NEW" if r.new else "", r.allowed_text(), sset(r.rnd), sset(r.after), r.tag(), orig, st, where,
        ("   RULE: " + "; ".join(r.bad)) if r.bad else ""))
    return out


def scratch_check(cfg, src, text=None, sched=False):
    """Every request of every function of the file, each pick checked against the rule and each round against
    the one the previous pick left (the check that found the rule) -> ([(proc, requests, not as the rule)], None)
    or (None, why).  `sched`: with the Pentium scheduler on (the picks are the same)."""
    import copy as copymod
    from . import live, trial
    cfg2 = copymod.copy(cfg)
    cfg2.flags = list(cfg.flags) + ([] if sched else ["-O-S"])
    base = _scratch(cfg, "scratch")
    at = None
    if text is not None:
        _, at, _ = trial.layout(cfg, src, text, os.path.join(base, "copy"), lambda c, s: "copy")
    lines, asm_path, log = run(cfg2, src, _prefix(cfg), "-S", os.path.join(base, "asm"), _SCRATCH_ALL_GDB, at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    with open(asm_path, errors="replace") as f:
        names = [p[0] for p in live.procs(f.read())]
    skip = _proc_offset(cfg, src, os.path.join(base, "asm"))     # the predecessors' procs (ssm.json `after`)
    names = [None] * skip + names
    out, cur, proc = [], [], None
    for l in lines + ["FUNC -1"]:
        if l.startswith("FUNC "):
            if proc is not None and proc > skip:
                reqs = parse_scratch(cur)[0]
                out.append((names[proc - 1] if 0 < proc <= len(names) else "proc %d" % proc, reqs,
                            [r for r in reqs if r.bad]))
            proc, cur = int(l.split()[1]), []
        else:
            cur.append(l)
    return out, None


def cmd_scratch(cfg, a, src, text):
    if a.what == "*":
        got, why = scratch_check(cfg, src, text, getattr(a, "sched", False))
        if got is None:
            print("ssm alloc --scratch: %s" % why)
            return 2
        n, bad = sum(len(r) for _, r, _ in got), sum(len(b) for _, _, b in got)
        print("%s: %d code generator runs, %d requests%s; %d not as the rule says" % (
            os.path.relpath(src, cfg.root), len(got), n, " (the scheduler on)" if getattr(a, "sched", False) else " (-O-S)", bad))
        for name, reqs, b in got:
            for r in b:
                print("   %s #%d: %s %s from %s (%s, round %s): %s" % (name, r.n, r.name, r.allowed_text(), r.tag(),
                                                                     sset(r.free & 0x7f), sset(r.rnd), "; ".join(r.bad)))
        return 0 if not bad else 1
    log, why = scratch_log(cfg, src, a.what, text)
    if log is None:
        print("ssm alloc --scratch: %s" % why)
        return 2
    divs = verdict(log)
    print("\n".join(render_scratch(log, divs)))
    return 0


# ---------------------------------------------------------------------------------------------
# --frame: the stack frame of one function as the compiler lays it out, beside the original's
# (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)")

A_COUNT_WALK = 0x40f18c           # the counting walk starts (once per function): the window opens
A_HOME = 0x422fc4                 # home(rec): a record gets its stack home (who called it says why)
A_HOME_SIZE = 0x423079            # inside home(): the size and alignment the home takes
A_HOME_SET = 0x4230b5             # inside home(): rec+0xc given
A_EXPR_TEMP = 0x4132f0            # an expression temporary of EAX bytes (depth 0x4a01c4)
A_PUSHED = 0x414bc0               # a pushed argument area (`?tN`): below ESP, not in the frame
A_HOMES_DONE = 0x419145           # the homes' total rounded to 4 (func+0x24)

HOME_CALLERS = {0x405c1f: "the writer", 0x40de5e: "the counting walk", 0x414b95: "code generation",
                0x4190df: "pass 1", 0x41913a: "pass 2"}

# Breakpoints 3-9 are armed only from the chosen proc's counting walk (0x40f18c) to its body's end (0x41984d) or the
# next function's counting walk; the sorted table (0x411b43, before the cut) is dumped in that window
_FRAME_GDB = r"""
set $proc = 0
set $armed = 0
break *0x40618e
commands
silent
set $proc = $proc + 1
continue
end
break *0x40f18c
commands
silent
if $armed
  printf "LEFT %d\n", $proc
  set $armed = 0
  disable 3-9
end
if $proc == WANTPROC
  printf "BEGIN %d\n", $proc
  set $armed = 1
  enable 3-9
end
continue
end
break *0x411b43
commands
silent
set $n = *(int*)0x49f754
printf "SORTED %d\n", $n
set $k = 0
while $k < $n
  set $e = 0x49f758 + $k*20
  printf "S %d %d %x\n", $k, *(int*)$e, *(int*)($e+4)
  set $k = $k + 1
end
continue
end
break *0x422fc4
commands
silent
set $r = (unsigned char*)$eax
set $t = *(unsigned char**)($r+8)
printf "H %x %x k=%x fl=%02x r3=%x tk=%x sz=%d idx=%d reg=%x %s\n", *(int*)$esp, $r, $r[0], $r[1], $r[3], $t[0], *(int*)($t+4), $r[5], $r[4], ($r[0x1c] > 0x20 && $r[0x1c] < 0x7f ? (char*)($r+0x1c) : "-")
continue
end
break *0x423079
commands
silent
printf "Z f48=%x size=%d al=%x\n", *(int*)($eax+0x48), $edx, $ecx & 0xff
continue
end
break *0x4230b5
commands
silent
printf "O %x %d\n", $ebx, *(int*)($ebx+0xc)
continue
end
break *0x414bc0
commands
silent
set $r = (unsigned char*)$eax
printf "PUSH %x %d %d %s\n", $r, *(int*)(*(int*)($r+8)+4), *(int*)0x4a01cc, ($r[0x1c] > 0x20 && $r[0x1c] < 0x7f ? (char*)($r+0x1c) : "-")
continue
end
break *0x4132f0
commands
silent
printf "TMP %d %d %d\n", $eax, *(int*)0x4a01c4, *(int*)(*(int*)0x49f280+0x24)
continue
end
break *0x419145
commands
silent
printf "FRAME %d %x\n", *(int*)($edx+0x24), *(int*)($edx+0x48)
continue
end
break *0x41984d
commands
silent
if $armed
  printf "END\n"
  set $armed = 0
  disable 3-9
end
continue
end
disable 3-9
continue
"""


def parse_frame(lines):
    """The debugger's lines for one function -> dict(homes, temps, pushed, sorted [(priority, rec)], f24, esp (an ESP
    frame?), runs (how often the window opened: the last is kept)), or None.  A home: rec, name, caller, kind, flags,
    tk (the type's kind), size, idx (rec+5), slot (the size home() takes), off (rec+0xc: an EBP offset, negative, or
    in an ESP frame the distance from the frame's bottom)."""
    out, runs = None, 0
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "BEGIN":
            runs += 1
            out = {"homes": [], "temps": [], "pushed": [], "sorted": [], "f24": None, "esp": None, "tree": 0}
            continue
        if out is None:
            continue
        if f[0] == "SORTED":
            out["sorted"] = []
        elif f[0] == "S" and len(f) == 4:
            out["sorted"].append((int(f[2]), f[3]))
        elif f[0] == "H" and len(f) >= 11:
            kv = dict(x.split("=", 1) for x in f[3:10] if "=" in x)
            out["homes"].append(dict(rec=f[2], name=" ".join(f[10:]), caller=int(f[1], 16), kind=int(kv["k"], 16),
                                     flags=int(kv["fl"], 16), tk=int(kv["tk"], 16), size=int(kv["sz"]),
                                     idx=int(kv["idx"]), off=None, slot=None))
        elif f[0] == "Z" and len(f) >= 4:
            kv = dict(x.split("=", 1) for x in f[1:])
            out["esp"] = int(kv["f48"], 16) != 0
            if out["homes"]:
                out["homes"][-1]["slot"] = int(kv["size"])
        elif f[0] == "O" and len(f) == 3:
            for h in reversed(out["homes"]):
                if h["rec"] == f[1] and h["off"] is None:
                    h["off"] = int(f[2])
                    break
        elif f[0] == "TMP" and len(f) == 4:
            size, depth, f24 = (int(x) for x in f[1:])
            if depth == 0:
                out["tree"] += 1                    # the depth is 0 again after each expression tree (0x41e230)
            out["temps"].append(dict(size=size, depth=depth, f24=f24, tree=out["tree"]))
        elif f[0] == "PUSH" and len(f) >= 4:
            out["pushed"].append(dict(rec=f[1], size=int(f[2]), depth=int(f[3]), name=" ".join(f[4:]) or "-"))
        elif f[0] == "FRAME" and len(f) == 3:
            out["f24"] = int(f[1])
            out["esp"] = int(f[2], 16) != 0
    if out is not None:
        out["runs"] = runs
    return out


def why_home(h, pos, n):
    """Why a record has a home, in words (the reference's "Who gets a home"); `pos`: its place in the sorted table
    (None: no entry), `n`: the table's entries before the cut."""
    tk, size = h["tk"], h["size"]
    if tk in (9, 0xa):
        why = "a float (the colouring gives none)" if tk == 0xa else "a 64-bit integer (the colouring gives none)"
    elif tk > 0xa:
        why = "an aggregate (by its type)"
    elif h["flags"] & 0x20:
        why = "address-taken"
    elif h["flags"] & 2:
        why = "volatile"
    elif size > 4:
        why = "over 4 bytes"
    elif pos is not None and pos >= CAP:
        why = "BELOW THE CUT (#%d of %d)" % (pos, n)
    elif pos is not None:
        why = "an evicted candidate (#%d of %d)" % (pos, n)
    else:
        why = "no table entry"
    if h["kind"] == 1:
        why = "a parameter homed: " + why
    return why


def frame_slots(fr):
    """parse_frame()'s result -> (slots in allocation order: the homes, then the expression temporaries by offset;
    the homes' total; the temporaries' high-water mark rounded to 4; records home() saw without an offset).  A
    slot: dict(name, what ("home" | "temp"), why, size, at (the offset as the code writes it: [ebp-X] negative,
    [esp+X] positive), pos, n, cut, caller)."""
    esp = bool(fr["esp"])
    n = len(fr["sorted"])
    where = {rec: k for k, (w, rec) in enumerate(fr["sorted"])}
    slots, unhomed = [], []
    for h in fr["homes"]:
        if h["off"] is None:
            unhomed.append(h)
            continue
        pos = where.get(h["rec"])
        slots.append(dict(name=h["name"] if h["name"] != "-" else "<unnamed>", what="home", rec=h["rec"], size=h["slot"] or h["size"],
                          at=h["off"], pos=pos, n=n, cut=pos is not None and pos >= CAP, why=why_home(h, pos, n),
                          caller=HOME_CALLERS.get(h["caller"], "caller 0x%x" % h["caller"])))
    if fr["f24"] is not None:
        homes = abs(fr["f24"])
    else:
        homes = max([0] + [(-s["at"] if not esp else s["at"] + s["size"]) for s in slots])
        homes = (homes + 3) & ~3
    groups, tmax = {}, 0
    for t in fr["temps"]:
        if esp:
            off = homes + ((t["depth"] + 3) & ~3)
            tmax = max(tmax, ((t["depth"] + 3) & ~3) + t["size"])
        else:
            d1 = (t["depth"] + t["size"] + 3) & ~3
            off = -homes - d1
            tmax = max(tmax, d1)
        g = groups.setdefault((off, t["size"]), dict(name="<expression temporary>", what="temp", size=t["size"], at=off,
                                                     pos=None, n=n, cut=False, trees=[], depths=set(),
                                                     caller="code generation"))
        if t["tree"] not in g["trees"]:
            g["trees"].append(t["tree"])
        g["depths"].add(t["depth"])
    for g in groups.values():
        g["why"] = "depth %s, tree%s %s" % (
            ",".join(str(d) for d in sorted(g["depths"])), "s" if len(g["trees"]) > 1 else "",
            ",".join(str(x) for x in g["trees"][:8]) + (" .." if len(g["trees"]) > 8 else ""))
    slots += sorted(groups.values(), key=lambda g: (abs(g["at"]), g["size"]))
    return slots, homes, (tmax + 3) & ~3, unhomed


def prologue_frame(parsed):
    """The frame a function's prologue sets up: `add esp,-N` / `sub esp,N`, or `push ecx` for 4 bytes."""
    from . import live

    def imm(op):
        try:
            v = op[1]
            n = int(v, 16) if v.startswith("0x") else int(v)
        except (ValueError, IndexError, AttributeError):
            return None
        return n - (1 << 32) if n >= 1 << 31 else n
    # a frame past a page is probed (bcc32): `push eax; mov eax,N; L: add esp,-0xffc; push eax; dec eax; jne L;
    # mov eax,[ebp-4]; add esp,-Y`: 4 + N pages + Y bytes.  `enter N,0`: N bytes.
    head = parsed[:12]
    for k, (mn, ops) in enumerate(head):
        if mn == "enter" and ops and ops[0][0] == "imm":
            return imm(ops[0]) or 0
        if (mn == "mov" and ops and ops[0] == ("reg", "EAX") and len(ops) > 1 and ops[1][0] == "imm" and k
                and head[k - 1] == ("push", [("reg", "EAX")]) and k + 4 < len(head) and head[k + 3][0] == "dec"
                and head[k + 4][0] in ("jne", "jnz")):
            pages = imm(ops[1]) or 0
            step = imm(head[k + 1][1][1]) if head[k + 1][0] == "add" and len(head[k + 1][1]) > 1 else None
            if step is None:
                break
            total = 4 + pages * (-step + 4)
            for mn2, ops2 in head[k + 5:]:
                if mn2 in ("add", "sub") and ops2 and ops2[0] == ("reg", "ESP") and len(ops2) > 1 and ops2[1][0] == "imm":
                    y = imm(ops2[1]) or 0
                    total += -y if mn2 == "add" else y
                    break
            return total
    fr = live._Frame(parsed)
    for mn, ops in parsed[:fr.prologue + 1]:
        if mn in ("add", "sub") and ops and ops[0] == ("reg", "ESP") and len(ops) > 1 and ops[1][0] == "imm":
            v = ops[1][1]
            try:
                n = int(v, 16) if v.startswith("0x") else int(v)
            except ValueError:
                return 0
            n = n - (1 << 32) if n >= 1 << 31 else n
            return -n if mn == "add" else n
        if mn == "push" and ops == [("reg", "ECX")]:
            return 4
    return 0


def _cross_arm(arms, a, b):
    """The original's instruction a and ours b lie in different switch arms (the cases that reach each differ): a
    pairing of their stack operands says nothing about one variable (a temporary of one arm against another's)."""
    if not arms or not arms.get("theirs") or not arms.get("ours"):
        return False
    x = arms["theirs"][a] if a < len(arms["theirs"]) else None
    y = arms["ours"][b] if b < len(arms["ours"]) else None
    return x is not None and y is not None and not (x & y)


def frame_pairs(theirs, ours, opcodes, owner=None, segs=None, arms=None):
    """Every paired instruction with a stack operand on both sides (`ssm live --against`'s alignment) -> (m: {our
    offset: Counter(the original's)}, back: {the original's offset: Counter(ours)}, lines: {our offset: [source
    lines]}, first: {the original's offset: (its first instruction there, ours paired with it or None)}, (our frame,
    the original's) from the prologues, (ours EBP?, the original's EBP?), ml: {our offset: {the original's: [our
    source line of each paired use]}})."""
    from . import live
    pt = [live._parse(x) for x in theirs]
    po = [live._parse(x) for x in ours]
    ft, fo = live._Frame(pt), live._Frame(po)
    st, so = [], []
    for k, (mn, ops) in enumerate(pt):
        st.append([ft.slot(o) for o in ops])
        ft.step(k, mn, ops, pt[k + 1] if k + 1 < len(pt) else None)
    for k, (mn, ops) in enumerate(po):
        so.append([fo.slot(o) for o in ops])
        fo.step(k, mn, ops, po[k + 1] if k + 1 < len(po) else None)
    m, back, first, lines, ml = {}, {}, {}, {}, {}

    def line_of(j):
        if owner and segs and j < len(owner) and owner[j] is not None:
            return segs[owner[j]].line or None
        return None
    for j, offs in enumerate(so):
        for y in offs:
            ln = line_of(j) if y is not None else None
            if ln and ln not in lines.setdefault(y, []):
                lines[y].append(ln)
    for a, b in live.pairs(pt, po, opcodes):
        if a is not None:
            for x in st[a]:
                if x is not None:
                    first.setdefault(x, (theirs[a].strip(), ours[b].strip() if b is not None else None))
        if a is None or b is None or _cross_arm(arms, a, b):
            continue
        for x, y in zip(st[a], so[b]):
            if y is not None and x is not None:
                m.setdefault(y, Counter())[x] += 1
                back.setdefault(x, Counter())[y] += 1
                ln = line_of(b)
                if ln:
                    ml.setdefault(y, {}).setdefault(x, []).append(ln)
    return m, back, lines, first, (prologue_frame(po), prologue_frame(pt)), (fo.ebp, ft.ebp), ml


def _depth(off, ebp):
    """How far into the homes a slot lies: [ebp-4] and [esp] are the first."""
    return -off if ebp else off


def _orig_of(s, m):
    """A slot's original offset by the alignment -> (offset or None, safe?, Counter).  An operand into the slot's
    other bytes (a field of an aggregate) counts for the slot's start.  Not safe: fewer than two thirds of the
    paired uses agree on one offset."""
    c = Counter()
    for off in range(s["at"], s["at"] + max(1, s["size"])):
        for x, k in (m.get(off) or {}).items():
            c[x - (off - s["at"])] += k
    if not c:
        return None, True, c
    (top, k), = c.most_common(1)
    return top, k * 3 >= 2 * sum(c.values()), c


FRAME_SAFE_SHARE = 0.5          # under this share of the homes paired safely (one offset), no verdict is given
REORDER_WINDOW = 8              # homes looked at together for an order the other way round


def _orig_lines(s, ml):
    """A slot's paired uses by the original's offset -> {offset: sorted [our source lines]} (as _orig_of folds them)."""
    out = {}
    for off in range(s["at"], s["at"] + max(1, s["size"])):
        for x, ls in (ml.get(off) or {}).items():
            out.setdefault(x - (off - s["at"]), []).extend(ls)
    return {x: sorted(ls) for x, ls in out.items()}


def frame_blocks(s, m, ml=None):
    """A home whose paired uses fall on several offsets of the original, each with two uses or more and (when the
    lines are known) in lines apart from the others': one variable per block in the original where ours has one
    -> [(offset, uses, first line, last line)] in source order, or None.  One stray use beside the main offset, or
    offsets whose uses interleave, is a mispairing, not this."""
    o, safe, c = _orig_of(s, m)
    if o is None or safe or len(c) < 2:
        return None
    strong = [(x, k) for x, k in c.items() if k >= 2]
    if len(strong) < 2 or 3 * sum(k for _, k in strong) < 2 * sum(c.values()):
        return None
    ls = _orig_lines(s, ml or {})
    out = []
    for x, k in strong:
        lx = ls.get(x) or []
        out.append((x, k, lx[0] if lx else None, lx[-1] if lx else None))
    if all(a[2] is not None for a in out):
        out.sort(key=lambda a: a[2])
        if any(out[i][3] >= out[i + 1][2] for i in range(len(out) - 1)):
            return None                                  # the uses interleave: not one block each
    return out


def frame_verdict(slots, m, back, first, ebp, frames, fmt, lines=None, src=None, ml=None):
    """The first slot where our layout and the original's part, and what the model says about it -> [lines].
    A home paired unsafely (its uses on several offsets) anchors nothing: it is said as one variable per block when
    its offsets are blocks of lines (frame_blocks), else set aside like an unpaired one; homes whose offsets are
    each other's are an order the other way round; under FRAME_SAFE_SHARE of the homes paired safely, no verdict."""
    lines = lines or {}

    def nm(s):
        if s is None:
            return "the frame's start"
        base = "`%s`" % s["name"] if s["what"] == "home" else "the expression temporary at %s" % fmt(s["at"])
        ln = lines.get(s["at"])
        if s["what"] == "home" and s["name"].startswith("<") and ln:
            base += " (line %d%s)" % (ln[0], ": `%s`" % src[ln[0] - 1].strip()[:60].rstrip() if src and ln[0] <= len(src) else "")
        return base

    def cut_note(s):
        if s.get("cut"):
            return ("; %s is BELOW THE CUT in ours (#%d of %d entries, 31 take part): if the original keeps it in a register "
                    "it ranks inside the 31 there (one candidate fewer above it, or it weighs more)"
                    % ("`%s` at %s" % (s["name"], fmt(s["at"])), s["pos"], s["n"]))
        return ""

    def orig_use(lo, hi):
        """The original's first instruction on an offset in [lo, hi) of depth that nothing of ours pairs with."""
        for off in sorted(first, key=lambda o: _depth(o, ebp)):
            if lo <= _depth(off, ebp) < hi:
                t, o = first[off]
                return "; the original's first use of %s: `%s`, %s" % (fmt(off), t, "ours there `%s`" % o if o else
                                                                     "nothing of ours paired with it")
        return ""

    def span(a, b):
        if a is None:
            return ""
        return " in line %d" % a if a == b else " in lines %d-%d" % (a, b)

    def offsets(bl):
        return ", ".join("%s%s" % (fmt(x), span(a, b)) for x, k, a, b in bl)

    def blocks_text(s, bl):
        return "%s pairs with %d offsets in the original (%s)" % (nm(s), len(bl), offsets(bl))

    homes = [s for s in slots if s["what"] == "home"]
    temps = [s for s in slots if s["what"] == "temp"]
    orig = {id(s): _orig_of(s, m) for s in homes}
    blocks = {id(s): frame_blocks(s, m, ml) for s in homes}
    safe_n = sum(1 for s in homes if orig[id(s)][0] is not None and orig[id(s)][1])
    if homes and safe_n < FRAME_SAFE_SHARE * len(homes):
        none_ = sum(1 for s in homes if orig[id(s)][0] is None)
        return ["not judged: only %d of %d homes pair safely with one offset of the original (%d have no paired use, %d "
                "pair with several offsets); the alignment is too loose here to name where the layouts part"
                % (safe_n, len(homes), none_, len(homes) - safe_n - none_)]
    temp_orig = {}                              # where the original has an expression temporary that ours has elsewhere
    for t in temps:
        o, safe, _ = _orig_of(t, m)
        if o is not None and safe and o != t["at"]:
            temp_orig.setdefault(o, t)

    def reordered(i):
        """homes[i] parts; the smallest run from it whose original offsets are its own offsets in another order."""
        for k in range(i + 1, min(len(homes), i + REORDER_WINDOW)):
            win = homes[i:k + 1]
            if any(orig[id(x)][0] is None or not orig[id(x)][1] for x in win):
                return None
            if sorted(x["at"] for x in win) == sorted(orig[id(x)][0] for x in win):
                return win
        return None

    prev, unpaired, unsafe, agreed = None, [], [], {}
    for i, s in enumerate(homes):
        o, safe, c = orig[id(s)]
        if o is None:
            unpaired.append(s)
            continue
        if not safe:
            bl = blocks[id(s)]
            if bl:
                more = [x for x in homes if x is not s and blocks[id(x)]]
                return ["%s: one variable per block there (declare it in each arm or block that uses it) where ours has "
                        "one for the function%s; the homes after it are shifted by that, so nothing past it is judged"
                        % (blocks_text(s, bl), "; so do %s" % "; ".join("%s (%s)" % (nm(x), offsets(blocks[id(x)]))
                                                                        for x in more[:4])
                           + (" and %d more" % (len(more) - 4) if len(more) > 4 else "") if more else "")]
            unsafe.append(s)                     # a stray pairing: it anchors nothing
            continue
        d = _depth(o, ebp) - _depth(s["at"], ebp)
        if d == 0 and o not in temp_orig:
            prev, unpaired, unsafe = s, [], []
            agreed.setdefault(o, s)
            continue
        if o in agreed and agreed[o] is not prev:
            # (the home just before: ours has that record more, its uses paired by the shift; said below)
            x = agreed[o]
            return ["%s pairs with %s's slot in the original (%s): the original builds that value straight into %s where "
                    "ours builds it in a separate record and copies it (a constructor or `set( .. )` into %s, or the "
                    "variable named in the call, rather than `%s = T( .. )` or a copy)"
                    % (nm(s), nm(x), fmt(o), nm(x), nm(x), x["name"])]
        win = reordered(i)
        if win:
            moved = [x for x in win if orig[id(x)][0] != x["at"]]
            if len(moved) == 2:
                a, b = moved
                return ["%s and %s have each other's slots (ours %s and %s): their declaration order (or the order their "
                        "inlines are expanded) is the other way round in the original"
                        % (nm(a), nm(b), fmt(a["at"]), fmt(b["at"]))]
            theirs = sorted(win, key=lambda x: _depth(orig[id(x)][0], ebp))
            return ["%d homes sit in another order in the original (ours %s; the original's %s): their declarations (or "
                    "the inlines that make them) come in that order there"
                    % (len(win), ", ".join(nm(x) for x in win), ", ".join(nm(x) for x in theirs))]
        if o in temp_orig:
            return ["%s is an expression temporary in the original and a home in ours (ours %s; the original's %s is where "
                    "our expression temporary %s sits): a value the original computes inside one statement that ours "
                    "keeps in a variable (a local read once, an inline's parameter)%s"
                    % (nm(s), fmt(s["at"]), fmt(o), fmt(temp_orig[o]["at"]), cut_note(s))]
        between = "between %s and %s" % (nm(prev), nm(s)) if prev else "before %s" % nm(s)
        loose = unpaired + unsafe
        lo = min(_depth(prev["at"], ebp) + 1, _depth(s["at"], ebp)) if prev else 0    # past the last home that agrees
        if d > 0 and loose:
            return ["%d bytes not accounted for %s (ours has %s at %s, the original at %s): %d slot%s of ours pair%s with "
                    "nothing there (%s), so this is not one home: the original has more bytes there than ours, how many "
                    "variables is not known%s"
                    % (d, between, nm(s), fmt(s["at"]), fmt(o), len(loose), "" if len(loose) == 1 else "s",
                       "s" if len(loose) == 1 else "", ", ".join("%s %s" % (nm(x), fmt(x["at"])) for x in loose[:6]),
                       orig_use(lo, _depth(o, ebp)))]
        if d > 0:
            return ["the original has a %d-byte home %s (ours has %s at %s, the original at %s): a variable that lives in "
                    "memory there (address-taken, an aggregate, a float, or one more candidate below the cut)%s"
                    % (d, between, nm(s), fmt(s["at"]), fmt(o), orig_use(lo, _depth(o, ebp)))]
        lo_ = _depth(s["at"], ebp) + d
        extra = [x for x in homes if lo_ <= _depth(x["at"], ebp) < _depth(s["at"], ebp)] or loose
        return ["ours has %s more before %s (ours at %s, the original at %s): %s no counterpart: a local or inline "
                "temporary the original does not have, or one that keeps a register there%s"
                % ("one record" if len(extra) <= 1 else "%d records" % len(extra), nm(s), fmt(s["at"]), fmt(o),
                   ", ".join("%s (%s, %s)" % (nm(x), fmt(x["at"]), x["why"]) for x in extra) + (" has" if len(extra) == 1 else " have")
                   if extra else "a record has", "".join(cut_note(x) for x in extra))]
    unpaired = unpaired + unsafe                # past the last home that agrees: not judged
    # the homes agree, or are not paired: the expression temporaries
    for t in temps:
        o, safe, c = _orig_of(t, m)
        if o is None:
            continue
        d = _depth(o, ebp) - _depth(t["at"], ebp)
        if d == 0:
            continue
        if o in back and any(_orig_of(s, m)[0] == o for s in homes):
            continue                                    # a home's place: judged with the homes
        last = homes[-1] if homes else None
        if d < 0:
            return ["%s (%s) is at %s in the original, %d bytes nearer the homes: ours has %d bytes of homes more than the "
                    "original past %s that no paired instruction shows, or this value is a home in the original%s"
                    % (nm(t), t["why"], fmt(o), -d, -d, nm(last), "".join(cut_note(x) for x in unpaired))]
        return ["the original's expression temporaries start %d bytes further (ours %s, the original %s): the original has "
                "a %d-byte home past the last of ours (%s), a variable that lives in memory there (address-taken, an "
                "aggregate, a float, or one more candidate below the cut)%s"
                % (d, fmt(t["at"]), fmt(o), d, nm(last), orig_use(_depth(t["at"], ebp), _depth(o, ebp)))]
    ours_f, theirs_f = frames
    if ours_f == theirs_f:
        return ["the frames agree slot by slot (%d bytes)%s: the difference is not the frame"
                % (ours_f, "; not paired, so not judged: " + ", ".join(nm(s) for s in unpaired) if unpaired else "")]
    return ["every paired slot agrees, but the frames differ by %d bytes (ours %d, the original %d): %s that no paired "
            "instruction shows%s" % (abs(ours_f - theirs_f), ours_f, theirs_f,
                                     "ours has a home or temporary more" if ours_f > theirs_f else
                                     "the original has a home or temporary more",
                                     "; not paired: " + ", ".join(nm(s) for s in unpaired) if unpaired else "")]


def frame_log(cfg, src, what, text=None):
    """The chosen function's frame from the debugged compile (`text`: a variant's), and its slots beside the
    original's -> (dict, None) or (None, why)."""
    from . import live, omf, trial
    base = _scratch(cfg, "frame")
    at = None
    if text is not None:
        _, at, _ = trial.layout(cfg, src, text, os.path.join(base, "copy"), lambda c, s: "copy")
    # the first run names the procs (the -S writer's order); the second logs the chosen one's frame
    _, asm_path, log = run(cfg, src, _prefix(cfg), "-S", os.path.join(base, "asm"), "continue\n", at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    with open(asm_path, errors="replace") as f:
        ps = live.procs(f.read())
    chosen, why = live.select(cfg, [p[0] for p in ps], what, _source(src, text))
    if len(chosen) != 1:
        return None, why or "%d functions match" % len(chosen)
    pname = chosen[0]
    index = [p[0] for p in ps].index(pname) + 1 + _proc_offset(cfg, src, os.path.join(base, "asm"))
    lines, asm_path, log = run(cfg, src, _prefix(cfg), "-S", os.path.join(base, "asm"),
                               _FRAME_GDB.replace("WANTPROC", str(index)), at)
    if asm_path is None:
        return None, "no listing: " + log[-800:]
    fr = parse_frame(lines)
    if fr is None:
        return None, "the allocator was not seen to start %s (proc %d): %s" % (
            pname, index, " | ".join(log.strip().split("\n")[-3:])[-400:])
    with open(asm_path, errors="replace") as f:
        asm_text = f.read()
    if text is None:
        with open(src, errors="replace") as f:
            text_ = f.read()
    else:
        text_ = text
    body, syms = next((b, s) for n, b, s in live.procs(asm_text) if n == pname)
    fn = live.Fn(pname, body, syms, live.names_of(asm_text), text_.split("\n"),
                 omf.Types(live.segment_bytes(asm_text, "$$BTYPES")))
    slots, homes, tmax, unhomed = frame_slots(fr)
    res = {"pname": pname, "fr": fr, "slots": slots, "homes": homes, "tmax": tmax, "unhomed": unhomed,
           "ebp": not fr["esp"], "src": text_.split("\n"), "m": {}, "back": {}, "lines": {}, "first": {},
           "frames": (None, None), "note": None, "ml": {}}
    arms = {}
    al, note = live.aligned(cfg, src, fn, text, arms)
    if al is None:
        res["note"] = note
        return res, None
    theirs, ours, opcodes, u, paired = al
    owner, _ = live._owners(fn, ours)
    m, back, lines_, first, frames, ebps, ml = frame_pairs(theirs, ours, opcodes, owner, fn.segs, arms)
    res.update(m=m, back=back, lines=lines_, first=first, frames=frames, ml=ml,
               note="%s at 0x%08x, %d of %d of the original's instructions paired; the original: %s frame, %d bytes"
               % (u.status, u.va, paired, len(theirs), "EBP" if ebps[1] else "ESP", frames[1]))
    if ebps[0] != ebps[1]:
        res["note"] += "; ours is an %s frame and the original's an %s frame: the offsets are not compared" % (
            "EBP" if ebps[0] else "ESP", "EBP" if ebps[1] else "ESP")
        res["m"], res["back"] = {}, {}
    return res, None


def render_frame(r):
    ebp = r["ebp"]
    fmt = (lambda o: "[ebp%s0x%x]" % ("-" if o < 0 else "+", abs(o))) if ebp else (lambda o: "[esp+0x%x]" % o)
    fr, slots = r["fr"], r["slots"]
    n = len(fr["sorted"])
    passes = Counter(s["caller"] for s in slots if s["what"] == "home")
    total = (r["homes"] + r["tmax"] + 3) & ~3
    out = ["== %s: the frame as bcc32 lays it out (home() and the expression temporaries, under a debugger)" % r["pname"],
           "   %s frame: homes %d bytes (%s; rounded to 4) + the expression temporaries' high-water mark %d = %d bytes%s"
           % ("an EBP" if ebp else "an ESP", r["homes"], ", ".join("%s: %d" % kv for kv in passes.items()) or "none",
              r["tmax"], total, "" if r["frames"][0] in (None, total) else " (the object's prologue sets up %d)" % r["frames"][0]),
           "   the table: %d entries%s" % (n, ", only %d take part (the cut)" % CAP if n > CAP else ""),
           "   against the original: %s" % r["note"]]
    if fr.get("runs", 1) > 1:
        out.append("   (the allocator ran %d times for this function: the last is shown)" % fr["runs"])
    out.append("   %-12s %4s  %-30s %-34s %s" % ("ours", "size", "what (line)", "why", "the original (paired uses)"))
    for s in slots:
        o, safe, c = _orig_of(s, r["m"])
        orig = ", ".join("%s x%d" % (fmt(x), k) for x, k in c.most_common(3)) if c else "- (no paired use)"
        if c and not safe and s["what"] == "home" and frame_blocks(s, r["m"], r.get("ml")):
            orig += "  (several offsets, each in its own lines: one variable per block in the original)"
        elif c and not safe:
            orig += "  (not safe: the uses pair with several offsets)"
        elif o is not None and o != s["at"]:
            orig += "  <-- differs"
        ln = r["lines"].get(s["at"]) or []
        what = s["name"] if s["what"] == "home" else "temp"
        if ln:
            what += " (%s%s)" % (",".join(str(x) for x in ln[:4]), " .." if len(ln) > 4 else "")
        why = s["why"] + ("" if s["what"] == "temp" or s["caller"] in ("pass 1", "pass 2") else ", from " + s["caller"])
        out.append("   %-12s %4d  %-30s %-34s %s" % (fmt(s["at"]), s["size"], what, why, orig))
    for p in fr["pushed"]:
        out.append("   pushed below ESP (not in the frame): %s, %d bytes, at push depth %d" % (p["name"], p["size"], p["depth"]))
    if r["unhomed"]:
        out.append("   seen by home() without an offset (globals, other kinds): %s"
                   % ", ".join(sorted(set(h["name"] for h in r["unhomed"]))))
    if not r["m"]:
        out.append("   verdict: nothing paired with the original (%s): not judged" % r["note"])
        return out
    homes = [s for s in slots if s["what"] == "home"]
    if len(homes) > LARGE_HOMES:
        # a giant: its temporaries of one arm pair with the original's of another too easily (pairs across switch
        # arms are already left out); any home whose uses fall on several offsets, not one per block, withholds it
        unsafe = [s for s in homes if _orig_of(s, r["m"])[2] and not _orig_of(s, r["m"])[1]
                  and not frame_blocks(s, r["m"], r.get("ml"))]
        if unsafe:
            out.append("   verdict withheld: %d homes pair unsafely (%s%s) in a frame of %d homes (over %d: a large "
                       "function's verdict is given only when every home pairs with one offset, or one per block); "
                       "read the listing above" % (len(unsafe), ", ".join(s["name"] for s in unsafe[:6]),
                                                    " .." if len(unsafe) > 6 else "", len(homes), LARGE_HOMES))
            return out
    v = frame_verdict(slots, r["m"], r["back"], r["first"], ebp, r["frames"], fmt, r["lines"], r["src"], r.get("ml"))
    out += ["   verdict: " + x for x in v]
    return out


LARGE_HOMES = 40                   # over this many homes, --frame's verdict is withheld when any home pairs unsafely


def cmd_frame(cfg, a, src, text):
    r, why = frame_log(cfg, src, a.what, text)
    if r is None:
        print("ssm alloc --frame: %s" % why)
        return 2
    print("\n".join(render_frame(r)))
    return 0


# ---------------------------------------------------------------------------------------------
# --table: the table in creation order; --rewrite SPEC: a target table proven under the debugger;
# --propose: the SPEC the original's registers and homes ask for; --ranges: the colouring's input
# (folded in from the research prototypes reference/alloc/cut-probe/ and colour-probe/, 2026-12-02)

TABLE_MAX = 127                    # the candidate table's entries (reference/BCC32-ALLOCATOR.md, large functions)


def creation(t):
    """Each counted entry's creation (its index at counting time, `cN`) and how it was made -> {rec: (k, how)}:
    `loop pass` (a value assigned in a loop, before the record list is walked), `list` (the record list, in its
    order: declarations), `counting` (a temporary or global made while counting, not on the list)."""
    d = t["dump"]
    counted = d.get("COUNTED") or []
    recs = d["R"]
    pos = {int(r[0], 16): i for i, r in enumerate(recs)}
    first_list = 0
    for k0 in range(len(counted) + 1):
        ps = [pos[e.rec] for e in counted[k0:] if e.rec in pos]
        if ps == sorted(ps):
            first_list = k0
            break
    out = {}
    for e in counted:
        # an optimizer temporary (`@tempN`: no name) is appended to the record list when it is made, while counting
        # (0x40dc82, 0x40d478); the list walk had given every list record its entry before that
        how = "loop pass" if e.k < first_list else "counting" if e.temp or e.rec not in pos else "list"
        out[e.rec] = (e.k, how)
    return out


def _cname(e, made):
    c = made.get(e.rec)
    return "c%d" % c[0] if c else "c?"


def cut_ties(sorted_, made):
    """The tie group the cut falls in: [(entry, rank)] in creation order, or [] when the 31st and 32nd differ."""
    if len(sorted_) <= CAP or sorted_[CAP - 1].w != sorted_[CAP].w:
        return []
    w = sorted_[CAP].w
    grp = [(e, k) for k, e in enumerate(sorted_) if e.w == w]
    return sorted(grp, key=lambda x: made.get(x[0].rec, (1 << 20,))[0])


def render_creation(t, orig=None, note=None):
    """`--table`: every entry with its creation index and how it was made, weight, rank, the cut, register, the
    original's; the tie group the cut falls in; a full table's records with no entry; each named candidate's
    weight chain by the live model."""
    from . import live
    d = t["dump"]
    fn = t["fn"]
    sorted_ = d.get("SORTED") or []
    counted = d.get("COUNTED") or []
    coloured = {e.rec: e for e in d.get("COLOURED") or []}
    made = creation(t)
    rank = {e.rec: k for k, e in enumerate(sorted_)}
    ghosts = phantoms(t)
    out = ["== %s (the allocator's run %d): the table in creation order" % (t["pname"], t["ordinal"]),
           "   cN = the entry's index when it was made (loop pass: a value assigned in a loop, made first; list: the record",
           "   list, declarations; counting: a temporary made while counting); rank after the sort; the first %d are coloured" % CAP,
           "   %-5s %-10s %-22s %8s %8s %5s  %-6s %-14s %s" % ("c", "made", "candidate", "uses", "prio", "rank", "got",
                                                           "original", "weight chain (the live model)")]
    for e in counted:
        s = sorted_[rank[e.rec]] if e.rec in rank else e
        r = rank.get(e.rec)
        name = label(sorted_, s)
        col = coloured.get(e.rec)
        got = (col.reg() if col else None) or ("-" if r is not None and r < CAP else "cut")
        o = ""
        if orig is not None and name in orig:
            o = ", ".join("%s%s" % (x, "" if n == 1 else " x%d" % n) for x, n in orig[name].most_common(2))
        ch = ""
        if not s.temp and name in fn.vars:
            chain = fn.chain(name)
            ch = "; ".join("%d x %s (%s)" % (c, live.fmt_uses(w), words) for c, w, words in chain[:4])
            if len(chain) > 4:
                ch += "; .."
        if e.rec in ghosts:
            ch = "PHANTOM: counted, then no live range and no code; " + ch
        out.append("   %-5s %-10s %-22s %8s %8s %5s  %-6s %-14s %s" % (
            "c%d" % e.k, made[e.rec][1], name[:22], mentions(e.w), mentions(s.w) if s.w > 0 else str(s.w),
            "#%d" % r if r is not None else "-", got, o, ch))
    if len(sorted_) > CAP:
        a, b = sorted_[CAP - 1], sorted_[CAP]
        out.append("   the cut: #%d %s (%s, prio %s) is the last coloured, #%d %s (%s, prio %s) the first left out" % (
            CAP - 1, label(sorted_, a), _cname(a, made), mentions(a.w), CAP, label(sorted_, b), _cname(b, made),
            mentions(b.w) if b.w > 0 else str(b.w)))
    ties = cut_ties(sorted_, made)
    if ties:
        parts = ["%s %s #%d%s" % (_cname(e, made), label(sorted_, e), k, "" if k < CAP else " (out)") for e, k in ties]
        inn = sum(1 for _, k in ties if k < CAP)
        out.append("   the cut falls in a tie group of %d at prio %s (%d in, %d out), in creation order (made first, "
                   "ranked first): %s" % (len(ties), mentions(ties[0][0].w), inn, len(ties) - inn, ", ".join(parts)))
    listed = {e.rec for e in counted}
    none = [r for r in d["R"] if int(r[0], 16) not in listed]
    named_none = [r for r in none if r[-1] != "-"]
    if len(counted) >= TABLE_MAX:
        out.append("   table full: %d of %d records have no entry (the table holds %d); the first that missed: %s" % (
            len(none), len(d["R"]), TABLE_MAX, ", ".join(r[-1] for r in named_none[:8]) or "unnamed records"))
    elif named_none:
        out.append("   records with no entry (never used as a value in a register's place): " +
                   ", ".join(r[-1] for r in named_none[:12]) + (" .." if len(named_none) > 12 else ""))
    if ghosts:
        names = ", ".join("%s %s" % (_cname(e, made), label(sorted_, e)) for e in sorted_ if e.rec in ghosts)
        out.append("   phantom entries (%d): %s.  Each was counted (its definitions and the reads in them) but every "
                   "definition was dead, so the liveness walk turned it into an expression statement (0x4115e5): a "
                   "place above the cut, a register no instruction uses, no home.  The original may have more or "
                   "fewer of these (reference/BCC32-ALLOCATOR.md, \"Phantom entries\")" % (len(ghosts), names))
    if note:
        out.append("   against the original: %s" % note)
    return out


def phantoms(t):
    """The records of the chosen function's table that are PHANTOM entries: a weight above 0, inside the cut, given a
    register by the colouring, and in no statement node's sets (its conflict set lacks its own bit: an inline's local
    that lives inside one statement has it, though no `?live` comment names it).  bcc32 counts every definition
    before it knows which are dead (0x40dd48, before the sort); the liveness walk after the cut (0x4115a3..0x4115e5)
    turns a definition whose target is not live after it into an expression statement (opcode 0x87: the right side
    kept for its effects, the store dropped), for a local or parameter of index below 31, not volatile or address-taken.
    A record all of whose definitions are dead (an assignment never read, a `const` integral local whose uses the front
    end replaced by its value, an inline's local folded to a constant) keeps its entry and weight but has no live
    range: it conflicts with nothing, takes the lowest register (EAX) and appears in no instruction."""
    d = t["dump"]
    sorted_ = d.get("SORTED") or []
    coloured = {e.rec: e for e in d.get("COLOURED") or []}
    out = set()
    for k, e in enumerate(sorted_[:CAP]):
        col = coloured.get(e.rec)
        if e.w <= 0 or col is None or not col.reg():
            continue
        # every statement node that mentions an entry or has it live gives it its own bit in its conflict set
        # (0x410f6c ORs the node's set into each member's); an entry no node mentions has no bit of its own
        if not (col.conflicts >> col.k) & 1:
            out.add(e.rec)
    return out


def _resolve(item, sorted_, made):
    """A SPEC item (`c13`, a name, `@temp4`) -> the sorted position it names; SystemExit with the choices when unclear."""
    byc = {c: rec for rec, (c, _) in made.items()}
    rank = {e.rec: k for k, e in enumerate(sorted_)}
    m = re.match(r"c(\d+)$", item)
    if m:
        rec = byc.get(int(m.group(1)))
        if rec is None or rec not in rank:
            raise SystemExit("--rewrite: no entry %s (creation indices run c0..c%d)" % (item, len(made) - 1))
        return rank[rec]
    hits = [k for k, e in enumerate(sorted_) if label(sorted_, e) == item]
    if len(hits) == 1:
        return hits[0]
    if not hits:
        raise SystemExit("--rewrite: no entry named %r" % item)
    raise SystemExit("--rewrite: %r names %d entries: %s; say which by its creation index" % (
        item, len(hits), ", ".join("%s (#%d)" % (_cname(sorted_[k], made), k) for k in hits)))


def rewrite_order(spec, sorted_, made):
    """SPEC -> (order: the new table as old positions, the positions moved out, layout, words).
    SPEC: comma-separated items: `cN` or a name (in order: the new first positions), `cN@P` (to position P), `-cN` or
    `-name` (out of the colouring: just below the cut, in their old order), `pad@P` (one entry more at P that takes no
    register and is nothing else: everything from P on moves one place down, and the cut by one; pad_script).
    Positions are those of the final table, pads counted.  `layout`: None without pads; else the final table, each
    place the real entry's position in `order` or None for a pad (as pad_script takes it)."""
    n = len(sorted_)
    head, at, outs, pads = [], [], [], []

    def place(item, p):
        if not re.match(r"\d+$", p):
            raise SystemExit("--rewrite: %r: a position is a whole number from 0 (the first place) to %d, as in "
                             "`c13@25` or `pad@4`; the SPEC grammar: `cN` or NAME (to the head, in order), `cN@P` (to "
                             "place P), `-cN` (out of the colouring), `pad@P` (one entry more at P)" % (item, n))
        return int(p)
    for item in [x.strip() for x in spec.split(",") if x.strip()]:
        if item.startswith("pad@"):
            p = place(item, item[4:])
            if p >= CAP:
                raise SystemExit("--rewrite: pad@%d sits below the cut: one entry more there changes nothing the "
                                 "colouring sees (a pad goes at 0..%d)" % (p, CAP - 1))
            pads.append(p)
        elif item.startswith("-"):
            outs.append(_resolve(item[1:], sorted_, made))
        elif "@" in item and not item.startswith("@"):
            nm, _, p = item.rpartition("@")
            at.append((_resolve(nm, sorted_, made), place(item, p)))
        else:
            head.append(_resolve(item, sorted_, made))
    moved = set(head) | {k for k, _ in at} | set(outs)
    if len(moved) != len(head) + len(at) + len(outs):
        raise SystemExit("--rewrite: an entry is named twice in %r" % spec)
    if len(pads) > PAD_MAX:
        raise SystemExit("--rewrite: at most %d pads in one SPEC" % PAD_MAX)
    rest = [k for k in range(n) if k not in moved]
    comb = head + rest
    for k, p in sorted(at + [(-1 - i, p) for i, p in enumerate(pads)], key=lambda x: x[1]):
        comb.insert(min(p, len(comb)), k)
    for j, k in enumerate(sorted(outs)):
        comb.insert(min(CAP + j, len(comb)), k)
    late = [c for c, k in enumerate(comb) if k < 0 and c >= CAP]
    if late:
        raise SystemExit("--rewrite: %r puts a pad at #%d, below the cut: one entry more there changes nothing the "
                         "colouring sees (two pads at the cut's last place are `pad@%d,pad@%d`)" % (spec, late[0], CAP - 2,
                                                                                                    CAP - 2))
    order = [k for k in comb if k >= 0]
    words = []
    for c, k in enumerate(comb):
        if k < 0:
            words.append("pad #%d (no register, no record)" % c)
        elif c != k and k in moved:
            e = sorted_[k]
            words.append("%s %s #%d -> #%d" % (_cname(e, made), label(sorted_, e), k, c))
    if not pads:
        return order, outs, None, words
    pos = {k: j for j, k in enumerate(order)}
    layout = [pos[k] if k >= 0 else None for k in comb]
    for c, k in enumerate(comb):
        if k >= 0 and pos[k] < CAP <= c:
            e = sorted_[k]
            words.append("%s %s #%d -> #%d: below the cut, pushed by the pads" % (_cname(e, made), label(sorted_, e), pos[k], c))
    return order, outs, layout, words


def pad_honesty(layout, t):
    """What a pad cannot stand for, in words ([] when it is exactly one entry more at its place)."""
    if layout is None:
        return []
    out = []
    counted = t["dump"].get("COUNTED") or []
    if len(counted) >= TABLE_MAX:
        out.append("the table is full (%d entries): one record more in the source would also leave the last-made "
                   "record with no entry at all (homed, whatever its weight); the pad does not simulate that"
                   % TABLE_MAX)
    return out


def rewrite_perm(order, outs, sorted_, layout=None):
    """The table write for `order` (as _perm); an entry moved out of a table too short for a cut loses its weight
    (as --solve's `out`)."""
    col = [e.w for e in sorted_]
    perm = _perm(order, col, sorted_)
    final = order if layout is None else [order[j] if j is not None else None for j in layout]
    gone = {k for k in outs if final.index(k) < CAP}
    return [(a, b, -1 if b in gone else w) for a, b, w in perm]


def score_detail(cfg, src, what, obj, root, copy=None, show=None):
    """`score` with the layout-blind count, the size, the hunks left and (show: dict(layout, hunks)) the diff text."""
    from . import asm, cli, scan as scanmod
    from .match import MATCH, REF
    image = _IMAGE.get("image") or scanmod.pe.Image(cfg.exe)
    _IMAGE["image"] = image
    symbols = _IMAGE.get("symbols") or cli.load_symbols(cfg)
    _IMAGE["symbols"] = symbols
    res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=root, image=image, sources={cli.label_of(cfg, src): copy or src})
    hit = unit_hit(res, cfg, src, what)
    if not hit or hit[0].va is None:
        return None
    u = hit[0]
    rr = res["resolver"]
    rr.ends = _IMAGE.get("starts") or scanmod.load_starts(cfg.functions)
    _IMAGE["starts"] = rr.ends
    size = u.size if u.status in (MATCH, REF) else rr.extent(u.va)
    d = asm.diff(image, u, u.va, rr.symbols, rr, size, 3, None, True, 0)
    out = dict(status=u.status, same=d["same"], shape=d["shape"], orig=d["orig_insns"], dist=d["dist"], size=u.size,
               osize=size, hunks=d["text"].count("\n@@") + d["text"].startswith("@@"), va=u.va, text=None)
    if show:
        out["text"] = asm.diff(image, u, u.va, rr.symbols, rr, size, 3, None, show.get("layout", False),
                               show.get("hunks", 6))["text"]
    return out


def compile_detail(cfg, src, what, ordinal, perm, k, at=None, copy=None, show=None, pads=None):
    """compile_scored with score_detail -> (dict or None, dump).  `pads`: rewrite_order's layout (pad_script)."""
    from . import cli
    base = _scratch(cfg, "rewrite-%d" % k)
    out = os.path.join(base, "obj", os.path.dirname(cli.label_of(cfg, src)))
    lines, obj, log = run(cfg, src, _prefix(cfg, k), "-c", out, script(ordinal, perm, pads), at)
    if obj is None:
        return None, parse(lines)
    want = os.path.join(base, "obj", cli.label_of(cfg, src) + ".obj")
    if obj != want:
        os.replace(obj, want)
    try:
        return score_detail(cfg, src, what, want, os.path.join(base, "obj"), copy, show), parse(lines)
    finally:
        shutil.rmtree(base, ignore_errors=True)


def fmt_detail(sc):
    if sc is None:
        return "no score (the debugged compile failed)"
    return "%s, %d of %d exact, %d layout-blind, %d bytes (the original's %d), distance %d, %d hunk%s" % (
        sc["status"], sc["same"], sc["orig"], sc["shape"], sc["size"], sc["osize"], sc["dist"], sc["hunks"],
        "" if sc["hunks"] == 1 else "s")


def cmd_rewrite(cfg, src, t, specs, show=None, layout=False, hunks=6, log=print, jobs=None):
    """Each SPEC's table written in the debugged compiler between the sort and the colouring, the object scored
    -> [(spec, score dict)], the code as it is first (spec None).  `jobs`: debugged compiles at once (REWRITE_JOBS;
    at most 8, the prefixes PREFIX.. of the lane)."""
    sorted_ = t["dump"].get("SORTED") or []
    made = creation(t)
    sh = {"layout": layout, "hunks": hunks}
    plans = [rewrite_order(spec, sorted_, made) for spec in specs]       # a bad SPEC stops before anything compiles
    perms = [rewrite_perm(order, outs, sorted_, pads) for order, outs, pads, _ in plans]
    # the code as it is and every SPEC compiled at once, each in a wine prefix of its own (REWRITE_JOBS at a time)
    import queue
    from concurrent.futures import ThreadPoolExecutor
    slots = queue.Queue()
    for k in range(min(max(1, min(8, jobs or REWRITE_JOBS)), len(specs) + 1)):
        slots.put(k)

    def one(i):
        k = slots.get()
        try:
            if i == 0:
                return compile_detail(cfg, src, t["pname"], t["ordinal"], [], k, t["at"], t["copy"],
                                      sh if show == 0 else None)
            return compile_detail(cfg, src, t["pname"], t["ordinal"], perms[i - 1], k, t["at"], t["copy"],
                                  sh if show == i else None, plans[i - 1][2])
        finally:
            slots.put(k)

    pool = ThreadPoolExecutor(max_workers=slots.qsize())
    futs = [pool.submit(one, i) for i in range(len(specs) + 1)]
    base, _ = futs[0].result()
    log("   #0 %-36s %s" % ("as it is", fmt_detail(base)))
    if show == 0 and base and base["text"]:
        log(base["text"])
    results = [(None, base)]
    for i, spec in enumerate(specs, 1):
        order, outs, pads, words = plans[i - 1]
        perm = perms[i - 1]
        sc, dump = futs[i].result()
        p = dump.get("PATCHED") or []
        rs = dump.get("SORTED") or []           # this run's own table: record addresses differ from run to run
        seen = ([e.rec for e in p[:CAP]] == [rs[k].rec for k in order[:CAP] if k < len(rs)]) if perm else True
        if [(e.w, e.name) for e in rs] != [(e.w, e.name) for e in sorted_]:
            seen = False                        # the run did not compile the text the table was read from
        if pads is not None:
            # the table the colouring got: each real entry at its place, `<pad>` at each pad's
            pd = dump.get("PADDED") or []
            want = [None if j is None else rs[order[j]].rec if order[j] < len(rs) else -1 for j in pads[:CAP]]
            got = [None if e.name == "<pad>" else e.rec for e in pd]
            seen = seen and got == want
        log("   #%d %-36s %s%s" % (i, spec, fmt_detail(sc), "" if seen else "  (the compiler's table is not the one asked for)"))
        for w in pad_honesty(pads, t):
            log("        not honest: " + w)
        for w in words[:12]:
            log("        " + w)
        if len(words) > 12:
            log("        .. %d more" % (len(words) - 12))
        if show == i and sc and sc["text"]:
            log(sc["text"])
        results.append((spec, sc))
    pool.shutdown()
    if any(s and "pad@" in s and sc and (sc["status"] == "MATCH" or (base and sc["same"] > base["same"]))
           for s, sc in results[1:]):
        log("   " + PAD_HINT)
    return results


# what an entry more has been, in the rounds that matched after a pad was proved (lessons/registers.md, the cut)
PAD_HINT = ("an entry more: floats and by-value float parameters take a place and never a register: look for "
            "hand-expanded vector or point code (`m_dist`, `p.set( x, y )`, `v *= k`), a loop sharing a counter with "
            "another, a cast written apart from the call that feeds it")


def written_once(parsed, slots):
    """Stack slots written once (`mov [x],reg`) and then only read, their address never taken: a home with one
    definition (an inline's parameter temporary, a value the original homes) -> {slot: (write index, [read
    indices])}."""
    refs = {}
    for k, (mn, ops) in enumerate(parsed):
        for i, s in enumerate(slots[k]):
            if s is None:
                continue
            if mn == "lea":
                kind = "addr"
            elif i == 0 and mn in ("mov", "pop"):
                kind = "write"
            elif i == 0 and mn not in ("cmp", "test", "push"):
                kind = "both"
            else:
                kind = "read"
            refs.setdefault(s, []).append((k, kind))
    out = {}
    for s, r in refs.items():
        if len(r) >= 2 and r[0][1] == "write" and all(x[1] == "read" for x in r[1:]):
            out[s] = (r[0][0], [x[0] for x in r[1:]])
    return out


def single_uses(parsed, slots):
    """written_once's slots read once: one definition and one use -> {slot: (write index, read index)}."""
    return {s: (w, rs[0]) for s, (w, rs) in written_once(parsed, slots).items() if len(rs) == 1}


def _counterpart_reg(pt, po, pair_of, k, slot_at, near=4):
    """Our register at the place of the original's operand: instruction k of the original reads a value (the stack
    slot `slot_at`, or the register a `mov R,[slot]` there loaded): the operand of the paired instruction of ours in
    the same position, or, when k is not paired and loads R, that of the next paired instruction that reads R ->
    (our instruction index, register) or (None, None)."""
    mn, ops = pt[k]
    b = pair_of.get(k)
    if b is not None:
        for i, o in enumerate(ops):
            if o[0] == "mem" and i < len(po[b][1]) and po[b][1][i][0] == "reg" and slot_at(k, i):
                return b, po[b][1][i][1]
    if mn != "mov" or not ops or ops[0][0] != "reg":
        return None, None
    R = ops[0][1]
    for k2 in range(k + 1, min(len(pt), k + 1 + near)):
        mn2, ops2 = pt[k2]
        b2 = pair_of.get(k2)
        for i, o in enumerate(ops2):
            uses = (o[0] == "reg" and o[1] == R and i > 0) or (o[0] == "mem" and R in o[1])
            if not uses:
                continue
            if b2 is None or i >= len(po[b2][1]):
                return None, None
            oo = po[b2][1][i]
            if oo[0] == "reg":
                return b2, oo[1]
            if oo[0] == "mem" and oo[1]:
                return b2, oo[1][0]
            return None, None
        if ops2 and ops2[0] == ("reg", R) and mn2 in ("mov", "movzx", "movsx", "lea", "pop", "xor"):
            return None, None                          # R written again before it is read
    return None, None


def _anchor(theirs, ours, k, back=6):
    """Ours' instruction that is the original's k: the nearest instruction at or before k whose text occurs once in
    the original's code and once in ours (a string's or a global's operand, a call's target), with the instructions
    from it to k the same text on both sides -> our index, or None.  The register-blind alignment can slide over a
    region where ours lacks a store (a home of the original) onto a later, similar one; this does not."""
    from collections import Counter as C
    ct = getattr(_anchor, "_cache", None)
    if ct is None or ct[0] is not theirs or ct[1] is not ours:
        ct = (theirs, ours, C(x.strip() for x in theirs), C(x.strip() for x in ours),
              {x.strip(): j for j, x in enumerate(ours)})
        _anchor._cache = ct
    _, _, nt, no, at = ct
    for a in range(k, max(-1, k - back), -1):
        s = theirs[a].strip()
        if nt[s] == 1 and no[s] == 1 and ("<" in s or "[" not in s and "0x" in s):
            j = at[s]
            if all(j + d < len(ours) and theirs[a + d].strip() == ours[j + d].strip() for d in range(k - a + 1)):
                return j + (k - a)
            return None
    return None


def _def_counterpart(pt, po, pair_of, kw, x, st, fn, owner, byname, near=6, theirs=None, ours=None):
    """The original's `mov [x],R` at kw, the instruction before it ours' b (by a unique anchor before it, else the
    alignment's pair): ours' `mov R2,R` (R2 not R) within the next two instructions, and the occupant the listing
    names for R2 in the statements that follow -> its sorted position (a name one entry has, above the cut), or None."""
    if kw == 0 or pt[kw][0] != "mov" or len(pt[kw][1]) != 2 or st[kw][0] != x or pt[kw][1][1][0] != "reg":
        return None
    R = pt[kw][1][1][1]
    b = _anchor(theirs, ours, kw - 1) if theirs is not None and ours is not None else None
    if b is None:
        b = pair_of.get(kw - 1)
    if b is None:
        return None
    for j in range(b + 1, min(len(po), b + 3)):
        mn, ops = po[j]
        if mn == "mov" and len(ops) == 2 and ops[0][0] == "reg" and ops[1] == ("reg", R) and ops[0][1] != R:
            R2 = ops[0][1]
            for j2 in range(j, min(len(po), j + near)):
                o = owner[j2] if j2 < len(owner) else None
                nm = fn.at[o].get(R2) if o is not None and o < len(fn.at) else None
                if nm and len(byname.get(nm, [])) == 1 and byname[nm][0] < CAP:
                    return byname[nm][0]
            return None
        if mn not in ("mov",) or not ops or ops[0] == ("reg", R):
            break
    return None


def propose_spec(i_, o_, sorted_, made):
    """The SPEC and how it reads: outs that are exactly the last ones above the cut (after the ins have pushed
    their own share out) are pads going in; others entries going out."""
    items, how = [], []
    bottom = set(range(CAP - len(o_), CAP))
    if o_ and set(o_) == bottom and not i_:
        items += ["pad@%d" % (CAP - len(o_))] * len(o_)
        how.append("pads going in: %s %s the last %d above the cut in ours, so %d entr%s more ranked above "
                   "them (the original's) push%s them out" % (
                       ", ".join(label(sorted_, sorted_[k]) for k in sorted(o_)), "is" if len(o_) == 1 else "are",
                       len(o_), len(o_), "y" if len(o_) == 1 else "ies", "es" if len(o_) == 1 else ""))
    else:
        items += ["-" + _cname(sorted_[k], made) for k in o_]
        if o_:
            how.append("entries going out: %s (not all of them the last above the cut: no pad explains it)"
                       % ", ".join(label(sorted_, sorted_[k]) for k in o_))
    first = max(0, CAP - len(i_))
    for j, k in enumerate(sorted(i_)):
        items.append("%s@%d" % (_cname(sorted_[k], made), first + j))
    if i_:
        how.append("entries coming in: %s" % ", ".join(label(sorted_, sorted_[k]) for k in sorted(i_)))
    return ",".join(items), "; ".join(how)


def propose(cfg, src, what, t, text=None):
    """The records the original keeps in registers and ours homes (in), and those ours keeps in registers and the
    original homes (out), from the paired instructions (`live --against`'s alignment) and the frame log's homes ->
    (SPECs [(spec, how, which)], words).  Two kinds of evidence: a home used at two places or more that the other side
    never pairs with a stack operand, or a slot of the original written once whose loads, followed to their use,
    meet a register of ours twice or more (strong); and a home with one definition and one use, a store to a stack
    slot and its only load, against a register on the other side (single use: weaker).  The first SPEC is the strong
    evidence alone (when there is any), the second adds the single uses.  Entries the original homes that are the
    last ones above the cut in ours are proposed as pads (the original has that many entries more, ranked above
    them), others as entries going out."""
    from . import live
    fr, why = frame_log(cfg, src, what, text)
    if fr is None:
        return [], ["no frame: %s" % why]
    fn = t["fn"]
    al, note = live.aligned(cfg, src, fn, text)
    if al is None:
        return [], ["nothing to pair with: %s" % note]
    theirs, ours, opcodes, u, paired = al
    owner, _ = live._owners(fn, ours)
    pt = [live._parse(x) for x in theirs]
    po = [live._parse(x) for x in ours]
    ft, fo = live._Frame(pt), live._Frame(po)
    st, so = [], []
    for k, (mn, ops) in enumerate(pt):
        st.append([ft.slot(o) for o in ops])
        ft.step(k, mn, ops, pt[k + 1] if k + 1 < len(pt) else None)
    for k, (mn, ops) in enumerate(po):
        so.append([fo.slot(o) for o in ops])
        fo.step(k, mn, ops, po[k + 1] if k + 1 < len(po) else None)
    sorted_ = t["dump"].get("SORTED") or []
    made = creation(t)
    rank = {e.rec: k for k, e in enumerate(sorted_)}
    # our homes by offset, each by its record (several records may share an offset: then none is named)
    home_at = {}
    for sl in fr["slots"]:
        if sl["what"] == "home" and sl.get("rec"):
            home_at.setdefault(sl["at"], set()).add(int(sl["rec"], 16))
    # in: a home of ours that the code uses and no use of which pairs with a stack operand of the original (the
    # original keeps that value in a register); out: an original slot no stack operand of ours pairs with, where
    # ours has a register at the same operand (ours keeps in a register what the original homes)
    into, outof, unnamed = Counter(), Counter(), 0
    used, slot_paired, theirs_paired = Counter(), Counter(), set()
    seq = live.pairs(pt, po, opcodes)
    pair_of = {a_: b for a_, b in seq if a_ is not None and b is not None}
    back = {b: a_ for a_, b in pair_of.items()}
    to_ours, to_theirs = {}, {}
    for a_, b in seq:
        if b is not None:
            for y in so[b]:
                if y is not None:
                    used[y] += 1
        if a_ is None or b is None:
            continue
        for x, y in zip(st[a_], so[b]):
            if x is not None and y is not None:
                slot_paired[y] += 1
                to_ours.setdefault(x, set()).add(y)
                to_theirs.setdefault(y, set()).add(x)
    # an original slot counts as paired with a home of ours only through a home of ours paired with no other slot of
    # the original: the register-blind alignment can slide a store of the original onto an unrelated store of ours
    # (HercPlugin::consoleCallback: the original's orbitCamera store at [ebp-0x1b8] paired with ours' next arm's
    # [ebp-0x1c0], which also pairs with the original's own [ebp-0x1c0]: orbitCamera, in ESI in ours, went unseen)
    for x, ys in to_ours.items():
        if any(to_theirs.get(y) == {x} for y in ys):
            theirs_paired.add(x)
    for y, n in used.items():
        if n >= 2 and not slot_paired[y] and len(home_at.get(y, ())) == 1:
            rec = next(iter(home_at[y]))
            if rec in rank:
                into[rank[rec]] += n
    for a_, b in seq:
        if a_ is None or b is None:
            continue
        for x, ox, y, oy in zip(st[a_], pt[a_][1], so[b], po[b][1]):
            if x is not None and x not in theirs_paired and y is None and oy[0] == "reg":
                nm = fn.at[owner[b]].get(oy[1]) if owner[b] is not None and owner[b] < len(fn.at) else None
                if nm:
                    outof[nm] += 1
                else:
                    unnamed += 1
    byname = {}
    for k, e in enumerate(sorted_):
        byname.setdefault(label(sorted_, e), []).append(k)

    def occupant(b, r):
        return fn.at[owner[b]].get(r) if b is not None and owner[b] is not None and owner[b] < len(fn.at) else None
    ranges = {}

    def by_range(b, r):
        """An occupant the listing does not name (an inline's temporary born and dead inside one statement): the one
        coloured entry that has register r and is live at the statement's line, by the liveness walk (--ranges'
        debugged compile, run once, only when needed) -> its sorted position or None."""
        if "r" not in ranges:
            rr, _ = ranges_log(cfg, src, t)
            ranges["r"] = rr
        rr = ranges["r"]
        if rr is None or b is None or owner[b] is None:
            return None
        line = fn.segs[owner[b]].line
        col = t["dump"].get("COLOURED") or []
        hits = []
        for k, e in enumerate(col[:CAP]):
            if e.reg() != r:
                continue
            if any(ln == line and (lo >> k & 1 or any(s_ >> k & 1 for s_, _ in calls)) for ln, lo, calls, _ in rr["nodes"]):
                hits.append(k)
        return hits[0] if len(hits) == 1 else None
    # a slot of the original written once and then only read (no home of ours pairs with it), each load followed to
    # the instruction that uses the value: where ours has a register there, ours keeps in a register what the
    # original homes.  Read two times or more: strong; once (one definition, one use): weaker
    w_out, w_in, w_unnamed, h_out = Counter(), Counter(), [], Counter()
    for x, (kw, reads) in written_once(pt, st).items():
        if x in theirs_paired:
            continue
        who, last = Counter(), None
        for kr in reads:
            b, r = _counterpart_reg(pt, po, pair_of, kr, lambda k, i: st[k][i] == x)
            if r is None:
                continue
            last = (b, r)
            nm = occupant(b, r)
            if nm and len(byname.get(nm, [])) == 1 and byname[nm][0] < CAP:
                who[byname[nm][0]] += 1
                continue
            k = by_range(b, r) if not nm else None
            if k is not None:
                who[k] += 1
        if not who:
            # the definition instead: the original stores a call's (or a move's) result register to the slot right
            # after an instruction paired with ours; ours moves that register into another one there and the
            # listing names the occupant: every read of the slot is a use ours makes of that register
            k2 = _def_counterpart(pt, po, pair_of, kw, x, st, fn, owner, byname, theirs=theirs, ours=ours)
            if k2 is not None:
                who[k2] += len(reads)
        if not who:
            if last is not None:
                w_unnamed.append("%s (ours %s at %s)" % (ft.text(x), last[1], ours[last[0]].strip()[:40]))
            continue
        k, n = who.most_common(1)[0]
        if len(reads) == 1:
            w_out[k] += 1
        elif n >= 2:
            h_out[k] += n
    # and the reverse: a home of ours written once and read once, where the original keeps the value in a register
    for y, (kw, kr) in single_uses(po, so).items():
        if slot_paired[y] or len(home_at.get(y, ())) != 1:
            continue
        rec = next(iter(home_at[y]))
        if rec not in rank or rank[rec] < CAP:
            continue
        b, r = _counterpart_reg(po, pt, back, kr, lambda k, i: so[k][i] == y)
        if r is not None:
            w_in[rank[rec]] += 1
    words, ins, outs = [], [], []
    for k, c in into.most_common():
        if c >= 2 and k >= CAP:
            ins.append(k)
            words.append("in: %s (%s, #%d): homed in ours, and none of its %d uses pairs with a stack operand of the "
                         "original" % (label(sorted_, sorted_[k]), _cname(sorted_[k], made), k, c))
    for nm, c in outof.most_common():
        ks = byname.get(nm, [])
        if c >= 2 and len(ks) == 1 and ks[0] < CAP:
            outs.append(ks[0])
            words.append("out: %s (%s, #%d): a register in ours at %d paired uses where the original has a slot no home of ours pairs with" % (
                nm, _cname(sorted_[ks[0]], made), ks[0], c))
    for k, c in h_out.most_common():
        if k not in outs:
            outs.append(k)
            words.append("out: %s (%s, #%d): the original stores it to a slot once and loads it %d times; at each load "
                         "ours has it in a register" % (label(sorted_, sorted_[k]), _cname(sorted_[k], made), k, c))
    if unnamed:
        words.append("%d paired uses where ours has a register the listing names no occupant for and the original a "
                     "stack slot (an unnamed temporary: not proposed)" % unnamed)
    weak_in = [k for k in sorted(w_in) if k not in ins]
    weak_out = [k for k in sorted(w_out) if k not in outs]
    for k in weak_out:
        words.append("out (single use, weaker): %s (%s, #%d): the original stores it to a slot and loads it once; ours "
                     "keeps it in a register" % (label(sorted_, sorted_[k]), _cname(sorted_[k], made), k))
    for k in weak_in:
        words.append("in (single use, weaker): %s (%s, #%d): ours stores it to its home and loads it once; the original "
                     "keeps it in a register" % (label(sorted_, sorted_[k]), _cname(sorted_[k], made), k))
    if w_unnamed:
        words.append("single uses of the original's slots against a register of ours the listing names no occupant for "
                     "(an unnamed temporary: not proposed): " + ", ".join(w_unnamed[:4]) + (" .." if len(w_unnamed) > 4 else ""))
    if not ins and not outs and not weak_in and not weak_out:
        return [], words + ["no record is a register on one side and a home on the other, at two paired uses or at a "
                            "single use"]

    specs = []
    if ins or outs:
        specs.append(propose_spec(ins, outs, sorted_, made) + ("from the strong evidence (two uses or more)",))
    if weak_in or weak_out:
        specs.append(propose_spec(ins + weak_in, outs + weak_out, sorted_, made) + ("adding the single uses (weaker evidence)",))
    return specs, words


# --ranges: the colouring's input under the debugger (the liveness walk's nodes and the interference sets of its
# last pass, the table at the colouring's start with conflicts, constraint words and type kinds, the arrivals),
# and the colouring re-run offline: reference/BCC32-ALLOCATOR.md, "The colouring" (it reproduces every register of
# the runs measured there)

_RANGES_GDB = r"""
set $fn = 0
set $on = 0
set $pass = 0
set $col = 0
define dumptab
  set $n = *(int*)0x49f754
  set $k = 0
  while $k < $n
    set $e = 0x49f758 + $k*20
    set $r = *(unsigned char**)($e+4)
    printf "T %d %d %x %x %x %x %x %02x %02x %02x %02x %d %d %s\n", $k, *(int*)$e, *(int*)($e+8), *(int*)($e+12), *(unsigned short*)($e+16), *(unsigned short*)($e+18), $r, $r[0], $r[1], $r[3], $r[4], *(int*)(*(int*)($r+8)+4), **(unsigned char**)($r+8), ($r[0x1c] > 0x20 ? (char*)($r+0x1c) : "-")
    set $k = $k + 1
  end
end
break *0x411a60
commands
silent
set $fn = $fn + 1
if $fn == TARGET
  set $on = 1
  enable 2-7
end
continue
end
break *0x411d0b
commands
silent
if $on
  set $pass = $pass + 1
  printf "PASS %d\n", $pass
end
continue
end
break *0x4112f3
commands
silent
if $on
  printf "W %x %02x %x %x\n", $ebx, *(unsigned char*)$ebx, *(int*)($ebx+0x30), *(int*)($ebx+0x1c)
end
continue
end
break *0x4112e8
commands
silent
if $on
  printf "ENTER\n"
end
continue
end
break *0x411a56
commands
silent
if $on
  printf "LEAVE\n"
end
continue
end
break *0x410f6c
commands
silent
if $on
  printf "I %x %04x\n", $eax, $edx & 0xffff
end
continue
end
break *0x418d30
commands
silent
if $on
  printf "COLSTART\n"
  dumptab
  printf "CPU %d\n", *(unsigned char*)0x494402
  printf "AVAIL %x\n", *(int*)0x4a01d8
  set $a = *(int*)(*(int*)0x49f280 + 0x20)
  while $a != 0
    printf "ARR %x %d\n", *(int*)($a+0xc), *(char*)($a+0x10)
    set $a = *(int*)$a
  end
  printf "END\n"
  set $on = 0
  set $col = 1
  disable 2-7
end
continue
end
break *0x418db3
commands
silent
if $col
  printf "AVAIL2 %x\n", *(int*)0x4a01d8
  set $col = 0
end
continue
end
disable 2-7
continue
"""
# AVAIL at 0x418d30 is the previous function's: 0x418d60 sets 0x4a01d8 to EAX..EDI and 0x418dac adds EBP for this
# one (the ESP-frame rule), so the colouring's set is read at 0x418db3 (AVAIL2), after both (2026-12-08: an EBP-frame
# function after an ESP-frame one showed EBP available and the model gave four entries EBP the compiler did not)

POP = [bin(i).count("1") for i in range(256)]


class TEntry(Entry):
    __slots__ = ("tkind",)


def parse_ranges(lines):
    """The ranges log -> dict(tab [TEntry] at the colouring's start, avail, cpu, arrivals [(rec, reg code)], nodes
    [[line, live-out set, [(set, word)], depth]] of the walk's last pass), or None."""
    tab, avail, cpu, arr, on = [], None, 5, [], False
    last = max([i for i, l in enumerate(lines) if l.startswith("PASS")] or [0])
    nodes, stack = [], [None]
    for i, l in enumerate(lines):
        f = l.split()
        if not f:
            continue
        if f[0] == "COLSTART":
            on = True
            continue
        if f[0] == "AVAIL2":
            avail = int(f[1], 16)
            continue
        if on:
            if f[0] == "T" and len(f) >= 14:
                e = TEntry(f[:13] + f[14:])
                e.tkind = int(f[13])
                tab.append(e)
            elif f[0] == "AVAIL":
                avail = int(f[1], 16)
            elif f[0] == "CPU":
                cpu = int(f[1])
            elif f[0] == "ARR":
                arr.append((int(f[1], 16), int(f[2])))
            elif f[0] == "END":
                on = False
            continue
        if i < last:
            continue
        if f[0] == "ENTER":
            stack.append(None)
        elif f[0] == "LEAVE" and len(stack) > 1:
            stack.pop()
        elif f[0] == "W" and len(f) >= 5:
            ln = int(f[4], 16)
            ln = ln & 0xfffff if (ln >> 20) == 1 else 0
            cur = [ln, int(f[3], 16), [], len(stack)]
            stack[-1] = cur
            nodes.append(cur)
        elif f[0] == "I" and len(f) >= 3 and stack[-1] is not None:
            stack[-1][2].append((int(f[1], 16), int(f[2], 16)))
    if not tab:
        return None
    return dict(tab=tab, avail=0x3f if avail is None else avail, cpu=cpu, arrivals=arr, nodes=nodes)


def allowed(w, free):
    """0x41463c: the registers a constraint word allows out of `free`."""
    if w == 0:
        return 0xff
    if POP[free & 0xff] <= POP[(w & 0x3c0) >> 6]:
        return 0
    if not (~(w >> 10) & free):
        return 0
    b = POP[w & 0x3c]
    if b > 0 and b >= POP[free & 0xf]:
        return ~(w >> 10) & 0xff & 0xf0
    return ~(w >> 10) & 0xff


def _regs(bits):
    return ",".join(REGS[b] for b in range(7) if bits >> b & 1) or "none"


def colour_model(tab, avail, arrivals=(), cpu=5):
    """0x418d30 re-run on the table at the colouring's start -> ([register bit or 0 per entry], {k: why in words})."""
    n = len(tab)
    w = [e.w for e in tab]
    got = [0] * n
    has = [bool(e.flags & 8) for e in tab]
    coloured = 0
    why = {}
    nm = [label(tab, e) for e in tab]

    def held(s):
        r = 0
        for k in range(n):
            if s >> k & 1:
                r |= got[k]
        return avail & ~r

    free0 = 0xff
    byrec = {e.rec: k for k, e in enumerate(tab)}
    arr = {}
    for rec, a in arrivals:
        if rec not in byrec:
            continue
        k = byrec[rec]
        e = tab[k]
        arr[k] = a
        if a > 7:
            if w[k] <= 0x100:
                w[k] = -1
                why[k] = "a stack parameter used once: no candidate"
            continue
        if e.flags & 0x38 or not (allowed(e.con, free0) & (1 << a)) or k >= CAP:
            continue
        free0 &= ~(1 << a)
        got[k] = 1 << a
        has[k] = True
        coloured |= 1 << k
        why[k] = "arrives in %s and keeps it" % REGS[a]
    step = 0
    while True:
        k = None
        for j in range(min(n, 3)):
            if w[j] > 0 and not has[j]:
                k = j
                break
        how = "one of the first three by priority"
        if k is None:
            best, bc = -1, 0
            for j in range(n - 1, -1, -1):
                if w[j] > 0 and not has[j]:
                    c = tab[j].con & 0x3c0
                    if bc <= c:
                        best, bc = j, c
            k = best
            how = "the largest demand left, %d" % ((tab[k].con & 0x3c0) >> 6) if k >= 0 else ""
        if k < 0:
            break
        step += 1
        e = tab[k]
        mask = 0xff
        if (e.flags & 0x20 or e.kind > 1) and cpu == 5:
            w[k] = -1
            why[k] = "address-taken or global: memory"
            continue
        if not (e.flags & 0x20) and e.kind <= 1:
            tk = e.tkind
            if tk <= 4:
                if e.size == 1:
                    mask &= 0xf
            elif tk <= 8:
                if e.size > 4:
                    w[k] = -1
                    why[k] = "over 4 bytes: memory"
                    continue
            elif e.size >= 0:
                if tk in (9, 10) or (tk == 0xb and (e.size > 4 or e.size == 3)):
                    w[k] = -1
                    why[k] = "its type: memory"
                    continue
                if tk == 0xb and e.size == 1:
                    mask &= 0xf
        free = held(e.conflicts & coloured)
        ok = allowed(e.con, free) & free
        if e.kind >= 1 and 0 <= arr.get(k, 0) <= 7:
            mask &= ~((1 << arr.get(k, 0)) - 1)
        evicted = None
        if not (mask & ok):
            ev = _evict(tab, k, coloured, mask, got, w, has, held)
            if ev:
                coloured &= ~ev
                evicted = [nm[j] for j in range(n) if ev >> j & 1]
                for j in range(n):
                    if ev >> j & 1:
                        why[j] = "evicted by %s" % nm[k]
                free = held(e.conflicts & coloured)
                ok = allowed(e.con, free) & free
            else:
                w[k] = -1
                why[k] = ("no register: pick %d (%s); its conflicts hold %s, free %s, its constraint refuses %s, demand %d"
                          % (step, how, _regs(avail & ~free), _regs(free), _regs((e.con >> 10) & 0x7f), (e.con & 0x3c0) >> 6))
                continue
        r = ok & mask
        r &= -r
        got[k] = r
        has[k] = True
        coloured |= 1 << k
        why[k] = ("pick %d (%s): demand %d: free %s, its constraint refuses %s, allowed %s: the lowest, %s%s"
                  % (step, how, (e.con & 0x3c0) >> 6, _regs(free), _regs((e.con >> 10) & 0x7f), _regs(ok & mask),
                     REGS[(r & -r).bit_length() - 1] if r else "-",
                     "; after evicting %s" % ", ".join(evicted) if evicted else ""))
    return got, why


def _evict(tab, idx, coloured, mask, got, w, has, held):
    n = len(tab)
    for k in range(n - 1, -1, -1):
        s = ~(1 << k) & coloured & tab[idx].conflicts
        free = held(s)
        ok = allowed(tab[idx].con, free) & mask & free
        if not ok:
            continue
        if mask == 0xf and got[k] & 0xf and tab[k].size > 1:
            low = ok & -ok
            free2 = held(~(1 << k) & coloured & tab[k].conflicts)
            if allowed(tab[k].con, free2) & free2 & ~low:
                got[k] = 0
                has[k] = False
                return 1 << k
        if k > idx:
            got[k] = 0
            has[k] = False
            w[k] = -1
            return 1 << k
    return 0


def _spans(lines):
    """[1, 2, 3, 7] -> '1-3, 7'."""
    out = []
    for x in sorted(set(x for x in lines if x)):
        if out and x == out[-1][1] + 1:
            out[-1][1] = x
        else:
            out.append([x, x])
    return ", ".join("%d" % a if a == b else "%d-%d" % (a, b) for a, b in out)


def ranges_log(cfg, src, t):
    """One debugged compile, armed for the chosen function only -> (parse_ranges' dict, None) or (None, why)."""
    base = _scratch(cfg, "ranges")
    lines, asm_path, log = run(cfg, src, _prefix(cfg), "-S", os.path.join(base, "asm"),
                               _RANGES_GDB.replace("TARGET", str(t["ordinal"])), t["at"])
    r = parse_ranges(lines)
    if r is None:
        return None, "the colouring was not seen for run %d: %s" % (t["ordinal"], " | ".join(log.strip().split("\n")[-3:])[-400:])
    return r, None


CALLER_SAVED = 0x7                 # EAX | EDX | ECX


def statement_demands(r, nm):
    """Each statement's demand, by source line: the word the liveness walk ORs into every entry live through the
    statement (0x410f6c, its `+6` from 0x40f2dc: bits 6-9 a thermometer of registers the statement's tree needs,
    bits 10-16 the registers it refuses, 0x1c00 EAX..ECX for a call) and the entries it reaches -> lines."""
    by = {}
    for ln, live_out, calls, depth in r["nodes"]:
        if not ln:
            continue
        d = by.setdefault(ln, [0, 0, 0])
        for st, word in calls:
            d[0] = max(d[0], POP[(word & 0x3c0) >> 6])
            d[1] |= (word >> 10) & 0x7f
            d[2] |= st
    if not by:
        return []
    out = ["   per statement (by source line): the demand its expression tree makes (registers it needs; 0x40f2dc),",
           "   the registers it refuses to the entries live through it (a call: EAX, EDX, ECX), and those entries"]
    for ln in sorted(by):
        need, refuse, st = by[ln]
        who = [nm[k] for k in range(len(nm)) if st >> k & 1]
        out.append("   line %-5d demand %d  refuses %-14s %s" % (ln, need, _regs(refuse) if refuse else "-",
                                                             " ".join(who[:12]) + (" .." if len(who) > 12 else "")))
    return out


def render_ranges(t, r, orig=None, note=None):
    tab = r["tab"]
    n = len(tab)
    nm = [label(tab, e) for e in tab]
    got, why = colour_model(tab, r["avail"], r["arrivals"], r["cpu"])
    per = {k: [] for k in range(n)}
    for ln, live_out, calls, depth in r["nodes"]:
        for k in range(n):
            if ln and (live_out >> k & 1 or any(st >> k & 1 for st, _ in calls)):
                per[k].append(ln)
    out = ["== %s (the allocator's run %d): the colouring's input, logged for this function only" % (t["pname"], t["ordinal"]),
           "   each entry at the colouring's start: its live range (the source lines of the liveness walk's nodes it is live",
           "   in or mentioned by), its constraint word (the registers it refuses), the register it got, the model's (0x418d30",
           "   re-run offline) and the original's, the entries it conflicts with; registers available: %s" % _regs(r["avail"]),
           "   %-3s %-18s %7s %-5s %-13s %-6s %-9s %-12s %-18s %s" % ("#", "entry", "prio", "con", "refuses", "got", "model",
                                                                 "original", "live (lines)", "conflicts with")]
    # the registers the table run gave, by place: record addresses differ from one debugged run to the next, the
    # table at the colouring's start is the sorted table's first entries in order (checked by weight)
    col_t = {e.rec: e for e in t["dump"].get("COLOURED") or []}
    st_ = t["dump"].get("SORTED") or []

    def real_of(k, e):
        if k < len(st_) and st_[k].w == e.w and col_t.get(st_[k].rec):
            return col_t[st_[k].rec].reg() or "-"
        return "?"
    first = None
    for k, e in enumerate(tab):
        real = real_of(k, e)
        mod = REGS[(got[k] & -got[k]).bit_length() - 1] if got[k] else "-"
        oc = orig.get(nm[k]) if orig else None
        o = ", ".join("%s%s" % (x, "" if c == 1 else " x%d" % c) for x, c in oc.most_common(2)) if oc else ""
        conf = [nm[j] for j in range(n) if e.conflicts >> j & 1 and j != k]
        out.append("   %-3d %-18s %7s %04x  %-13s %-6s %-9s %-12s %-18s %s" % (
            k, nm[k][:18], mentions(e.w) if e.w > 0 else str(e.w), e.con & 0xffff, _regs((e.con >> 10) & 0x7f)[:13],
            real, mod + ("" if mod == real else " <<"), o[:12], _spans(per[k])[:18],
            " ".join(conf[:10]) + (" .." if len(conf) > 10 else "")))
        if (first is None and oc and oc.most_common(1)[0][0] != real and not nm[k].startswith("<")
                and nm.count(nm[k]) == 1):          # a name several entries share: the pairing cannot tell them apart
            first = (k, real, oc.most_common(1)[0][0])
    bad = sum(1 for k, e in enumerate(tab) if real_of(k, e) !=
              (REGS[(got[k] & -got[k]).bit_length() - 1] if got[k] else "-"))
    out.append("   the model gives the compiler's register for %d of %d entries" % (n - bad, n))
    out += statement_demands(r, nm)
    if first is None:
        out.append("   every candidate the pairing names has the original's register" if orig else
                   "   (no pairing with the original: %s)" % (note or "none"))
        return out
    k, real, theirs = first
    e = tab[k]
    out.append("   the first whose register differs: #%d %s, ours %s, the original %s" % (k, nm[k], real, theirs))
    out.append("     why ours: " + why.get(k, "no record of the pick"))
    if theirs in ("EBX", "ESI", "EDI", "EBP") and not (e.con >> 10) & CALLER_SAVED and real in ("EAX", "EDX", "ECX"):
        out.append("     its constraint refuses none of EAX, EDX, ECX: in ours it is live across no call (it dies in a "
                   "plain call statement: no call constraint); the original's callee-saved %s says it lives past a call "
                   "there" % theirs)
    holders = [nm[j] for j in range(n) if e.conflicts >> j & 1 and j != k and got[j] and
               REGS[(got[j] & -got[j]).bit_length() - 1] == theirs]
    if holders:
        out.append("     %s is held by %s, which conflicts with it" % (theirs, ", ".join(holders)))
    return out


CUT_BELOW = 6                      # --cut: the entries just below the cut tried at its last place


def cut_specs(t):
    """--cut's trials -> [(group, SPEC, words)]: every positive entry inside the cut out (`-cN`: one entry fewer), a
    pad at the head, the middle and the cut's last place, once and twice (one or two entries more), and each of the
    first CUT_BELOW positive entries below the cut at its last place (`cN@30`: a tie at the cut)."""
    sorted_ = t["dump"].get("SORTED") or []
    made = creation(t)
    out = []
    for k, e in enumerate(sorted_[:CAP]):
        if e.w > 0 and e.rec in made:
            out.append(("fewer", "-c%d" % made[e.rec][0], "%s #%d" % (label(sorted_, e), k)))
    for p in sorted({0, CAP // 2, CAP - 1}):
        out.append(("more", "pad@%d" % p, "one entry more at #%d" % p))
        q = min(p, CAP - 2)             # the second of two pads at the cut's last place would sit below it
        out.append(("more", "pad@%d,pad@%d" % (q, q), "two entries more at #%d" % q))
    below = [(k, e) for k, e in enumerate(sorted_) if k >= CAP and e.w > 0 and e.rec in made][:CUT_BELOW]
    for k, e in below:
        out.append(("tie", "c%d@%d" % (made[e.rec][0], CAP - 1), "%s #%d in at #%d" % (label(sorted_, e), k, CAP - 1)))
    return out


def _cut_key(sc):
    if sc is None:
        return (-1, 0, 0, 0)
    return (1 if sc["status"] == "MATCH" else 0, sc["same"], sc["shape"], -sc["dist"])


def _short(sc):
    if sc is None:
        return "no score"
    if sc["status"] == "MATCH":
        return "MATCH"
    return "%d/%d exact, %d layout, dist %d, %d B" % (sc["same"], sc["orig"], sc["shape"], sc["dist"], sc["size"])


def _tab_regs(t, r):
    """The ranges log's table -> [(name, register or '-', live source lines)] by place, with the table run's registers
    (record addresses differ between debugged runs: matched by place and weight, as render_ranges does)."""
    tab = r["tab"]
    col_t = {e.rec: e for e in t["dump"].get("COLOURED") or []}
    st_ = t["dump"].get("SORTED") or []
    per = {k: set() for k in range(len(tab))}
    for ln, live_out, calls, depth in r["nodes"]:
        for k in range(len(tab)):
            if ln and (live_out >> k & 1 or any(st >> k & 1 for st, _ in calls)):
                per[k].add(ln)
    out = []
    for k, e in enumerate(tab):
        reg = "?"
        if k < len(st_) and st_[k].w == e.w and st_[k].rec in col_t:
            reg = col_t[st_[k].rec].reg() or "-"
        out.append((label(tab, e), reg, per[k]))
    return out


def merge_candidates(t, r, text, fewer=False):
    """From the ranges log (registers, live lines, conflicts) and the source: the pairs of locals that could be one
    variable (samereg's pairs: one type, lives apart in the source; `counter` when both are bare counters of loops
    apart, which go first when they share a register and the verdict is one entry `fewer`), the pairs of sibling
    loops' counters, and a first parameter cast once into a local (a member function candidate) -> (dict, None) or
    (None, why)."""
    from . import shapes, units
    lines = [s.line for s in t["fn"].segs if s.line]
    if not lines or text is None:
        return None, "no source lines for the function"
    items = [it for it in units.items(text) if it.kind == "func" and it.core[0] <= min(lines) <= it.core[1]]
    if not items:
        return None, "the function's lines %d.. are in no function of the text" % min(lines)
    try:
        fn = shapes.Fn(text, items[0].core[0], items[0].core[1])
    except (shapes.ParseError, IndexError) as ex:
        return None, "the function does not parse (%s)" % ex
    g = shapes.Gen(fn, ["samereg", "sharedcounter"])
    tabr = _tab_regs(t, r) if r else []
    tab = r["tab"] if r else []

    def line_of(i):
        return fn.line(fn.t[i].s)

    def entry(name, lo, hi):
        """The colouring's entry of a local declared at line lo, in scope to hi -> (place, register) or None."""
        ks = [k for k, (nm, _, _) in enumerate(tabr) if nm == name]
        if len(ks) > 1:
            ks = [k for k in ks if tabr[k][2] and all(lo <= x <= hi for x in tabr[k][2])]
        return (ks[0], tabr[ks[0]][1]) if len(ks) == 1 else None

    def weight(e):
        return tab[e[0]].w / 256.0 if e and e[0] < len(tab) and tab[e[0]].w > 0 else 0.0

    pairs = []
    for n1, d1, n2, d2 in g.samereg_pairs(cap=400, near=40):
        e1 = entry(d1["name"], line_of(n1.t0), line_of(n1.parent.t1 - 1))
        e2 = entry(d2["name"], line_of(n2.t0), line_of(n2.parent.t1 - 1))
        if e1 and e2 and tab[e1[0]].conflicts >> e2[0] & 1:
            continue                    # the compiler has them live together
        r1, r2 = (e1[1] if e1 else "homed"), (e2[1] if e2 else "homed")
        ty = d1["head"].strip()
        pairs.append(dict(x=d1["name"], y=d2["name"], lx=line_of(n1.t0), ly=line_of(n2.t0), rx=r1, ry=r2, type=ty,
                          wx=weight(e1), wy=weight(e2), same=r1 == r2 and r1 not in ("homed", "-", "?"),
                          counter=(n1.t0, n2.t0) in g._counter_pairs))
    # with ONE ENTRY FEWER, two bare counters of loops apart in one register first (onConnectionAccepted's i and k,
    # both EBX, 2026-12-09); then one register; then the merge INTO the heaviest existing entry (it keeps its place and
    # takes the other's weight: one entry fewer near the cut), then source order
    pairs.sort(key=lambda p: (not (fewer and p["same"] and p["counter"]), not p["same"],
                              p["rx"] == "homed" and p["ry"] == "homed", -max(p["wx"], p["wy"]), p["ly"]))
    # groups: three or more locals of one type whose lives are apart, every two a pair the compiler does not have live
    # together (samereg's N-way variant), with the registers and the sum of the weights the one variable would have
    groups = []
    for members in g.samereg_groups(most=12):
        es = [entry(d["name"], line_of(n.t0), line_of(n.parent.t1 - 1)) for n, d in members]
        if any(a and b and tab[a[0]].conflicts >> b[0] & 1 for i, a in enumerate(es) for b in es[i + 1:]):
            continue
        regs = [e[1] if e else "homed" for e in es]
        groups.append(dict(names=[d["name"] for _, d in members], lines=[line_of(n.t0) for n, _ in members], regs=regs,
                           weights=[weight(e) for e in es], total=sum(weight(e) for e in es),
                           type=members[0][1]["head"].strip(),
                           same=len(set(regs)) == 1 and regs[0] not in ("homed", "-", "?")))
    groups.sort(key=lambda q: (not q["same"], -q["total"], q["lines"][0]))
    counters = []
    loops = []
    for n in fn.nodes:
        if n.kind != "for":
            continue
        fi = fn.for_init(n)
        if fi and len(fi.decls) == 1 and fi.decls[0][2] and "&" not in fi.decls[0][1]:
            # `Int32 i`, `int k` and `long n` are one 32-bit integer to the colouring (shapes.int_class)
            loops.append((n, fn.t[fi.decls[0][0]].text, shapes.int_class(fn.tx(fi.a, fi.b) + fi.decls[0][1])))
    for a_ in range(len(loops)):
        for b_ in range(a_ + 1, len(loops)):
            (n1, x, t1), (n2, y, t2) = loops[a_], loops[b_]
            if t1 != t2 or n1.t0 <= n2.t0 < n1.t1:
                continue
            e1 = entry(x, line_of(n1.t0), line_of(n1.t1 - 1))
            e2 = entry(y, line_of(n2.t0), line_of(n2.t1 - 1))
            r1, r2 = (e1[1] if e1 else "homed"), (e2[1] if e2 else "homed")
            counters.append(dict(x=x, y=y, lx=line_of(n1.t0), ly=line_of(n2.t0), rx=r1, ry=r2, type=t1,
                                 same=r1 == r2 and r1 not in ("homed", "-", "?"),
                                 adjacent=b_ == a_ + 1))
    counters.sort(key=lambda p: (not p["same"], not p["adjacent"], p["ly"]))
    member = []
    ps = list(fn.params.items())
    if ps:
        p, ty = ps[0]
        if ty.endswith("*") and not all(w in shapes.SCALARS for w in ty.rstrip("*").split()):
            for n in fn.nodes:
                if not n.decl or len(n.decl.decls) != 1 or n.decl.decls[0][2] is None:
                    continue
                name_i, ptr, init = n.decl.decls[0][:3]
                ws = [x.text for x in fn.t[init[0]:init[1]]]
                if p not in ws or "*" not in ptr or not (set(ws) & {"static_cast", "reinterpret_cast", "("}):
                    continue
                if not (len(ws) <= 12 and ("static_cast" in ws or "reinterpret_cast" in ws or ws[0] == "(")):
                    continue
                x = fn.t[name_i].text
                ms = fn.mentions(x, n.t1)
                arrows = sum(1 for i in ms if fn.t[i + 1].text == "->")
                if len(ms) >= 3 and arrows * 2 >= len(ms):
                    member.append(dict(param=p, ptype=ty, local=x, ltype=fn.tx(n.decl.a, n.decl.b) + " " + ptr,
                                       uses=len(ms), arrows=arrows, free=fn.cls is None, line=line_of(n.t0)))
    return dict(key=shapes.fn_key(fn), pairs=pairs, groups=groups, counters=counters, member=member), None


def _pair_words(p):
    return "%s (L%d, %s%s) + %s (L%d, %s%s)%s%s" % (
        p["x"], p["lx"], p["rx"], ", %.2f" % p["wx"] if p.get("wx") else "", p["y"], p["ly"], p["ry"],
        ", %.2f" % p["wy"] if p.get("wy") else "", ": one register" if p["same"] else "",
        "; counters of loops apart" if p.get("counter") else "")


def _group_words(q):
    return "%s: %s, one variable would weigh %.2f" % (
        " + ".join("%s (L%d, %s, %.2f)" % (n, l, r, w) for n, l, r, w in zip(q["names"], q["lines"], q["regs"], q["weights"])),
        "one register" if q["same"] else "registers " + "/".join(q["regs"]), q["total"])


def cmd_cut(cfg, a, src, text, t):
    """--cut: is the original's table one entry shorter, one longer, or tied at the cut?  Every positive entry inside
    the cut taken out, pads at three places, the first entries below the cut brought in, all compiled in one batch;
    then the merge candidates (ranges log) and the hints `ssm try --shapes samereg` orders its pairs by."""
    import json
    from . import shapes
    sorted_ = t["dump"].get("SORTED") or []
    live_n = sum(1 for e in sorted_ if e.w > 0)
    print("== %s (the allocator's run %d): the cut at %d, one entry fewer, more, or a tie" % (t["pname"], t["ordinal"], CAP))
    if live_n <= CAP:
        print("   the cut does not bind: %d entries, %d with a positive priority; the colouring sees every candidate"
              % (len(sorted_), live_n))
        print("   verdict: the cut does not bind")
        return 0
    trials = cut_specs(t)
    print("   %d entries (%d with a positive priority): %d trials (%d entries out, %d pads, %d entries in at #%d), "
          "%d at a time" % (len(sorted_), live_n, len(trials), sum(1 for g in trials if g[0] == "fewer"),
                            sum(1 for g in trials if g[0] == "more"), sum(1 for g in trials if g[0] == "tie"),
                            CAP - 1, a.jobs or REWRITE_JOBS), flush=True)
    full = len(t["dump"].get("COUNTED") or []) >= TABLE_MAX
    res = cmd_rewrite(cfg, src, t, [s for _, s, _ in trials], jobs=a.jobs, log=lambda s: None)
    base = res[0][1]
    print("   as it is: %s" % _short(base))
    rows = [(g, s, w, sc) for (g, s, w), (_, sc) in zip(trials, res[1:])]
    for g, s, w, sc in rows:
        mark = "  MATCH" if sc and sc["status"] == "MATCH" else "  rise" if _cut_key(sc) > _cut_key(base) else ""
        print("   %-6s %-16s %-28s %s%s" % (g, s, w[:28], _short(sc), mark))
    hits = {g: [r for r in rows if r[3] and r[3]["status"] == "MATCH" and r[0] == g] for g in ("fewer", "more", "tie")}
    verdict = []
    if hits["fewer"]:
        verdict.append("one fewer")
        print("   ONE ENTRY FEWER: any of %s matches: the original has one local fewer above the cut (two of ours are "
              "one variable there, or a free function's cast local is `this`)" % ", ".join(r[1] for r in hits["fewer"]))
    if hits["more"]:
        verdict.append("one more")
        print("   ONE ENTRY MORE: %s match%s: the original has an entry more above the cut (a phantom: a dead definition, "
              "a const local; or a split variable)%s" % (", ".join(r[1] for r in hits["more"]),
                                                          "es" if len(hits["more"]) == 1 else "",
                                                          "; the table is full: a pad is not honest there" if full else ""))
        print("   " + PAD_HINT)
    if hits["tie"]:
        verdict.append("a tie")
        print("   A TIE AT THE CUT: %s match%s: an entry below the cut outranks #%d in the original"
              % (", ".join(r[1] for r in hits["tie"]), "es" if len(hits["tie"]) == 1 else "", CAP - 1))
    last = sorted_[CAP - 1]
    lastc = "-c%d" % creation(t).get(last.rec, (-1,))[0]
    if hits["fewer"] and [r[1] for r in hits["fewer"]] == [lastc] and (hits["more"] or hits["tie"]):
        print("   ONE AND THE SAME: only %s (#%d %s, the last coloured) going out matches, and so does what pushes it below "
              "the cut: the original does not colour %s; that one entry fewer (or more) is not evidence of a merge"
              % (lastc, CAP - 1, label(sorted_, last), label(sorted_, last)))
        verdict = ["#%d out (%s %s)" % (CAP - 1, lastc[1:], label(sorted_, last))]
    if not verdict:
        ranked = sorted([r for r in rows if r[3]], key=lambda r: _cut_key(r[3]), reverse=True)
        rises = [r for r in ranked if _cut_key(r[3]) > _cut_key(base)]
        print("   no trial matches; the best three: %s" % "; ".join("%s (%s)" % (r[1], _short(r[3])) for r in ranked[:3]))
        verdict.append(("rise %s %s" % (rises[0][0], rises[0][1])) if rises else "nothing")
    print("   verdict: %s" % ", ".join(verdict))
    # the merge candidates: the colouring's registers and lives from one more debugged run
    r, why = ranges_log(cfg, src, t)
    if r is None:
        print("   candidates: no ranges log (%s); from the source alone" % why)
    cands, why2 = merge_candidates(t, r, _source(src, text), fewer="one fewer" in verdict)
    if cands is None:
        print("   candidates: %s" % why2)
        return 0
    if cands["pairs"]:
        same = [p for p in cands["pairs"] if p["same"]]
        print("   candidates to merge (one type, lives apart; samereg): %d pair%s, %d in one register" % (
            len(cands["pairs"]), "" if len(cands["pairs"]) == 1 else "s", len(same)))
        for p in cands["pairs"][:12]:
            print("     %s  [%s]" % (_pair_words(p), p["type"]))
        if len(cands["pairs"]) > 12:
            print("     .. %d more" % (len(cands["pairs"]) - 12))
    else:
        print("   candidates to merge: no two locals of one type whose lives are apart")
    if cands.get("groups"):
        print("   groups (three or more of one type, lives apart; samereg's one-variable variant): %d" % len(cands["groups"]))
        for q in cands["groups"][:8]:
            print("     %s  [%s]" % (_group_words(q), q["type"]))
    if cands["counters"]:
        print("   sibling loops' counters (sharedcounter): %d pair%s" % (len(cands["counters"]),
                                                                       "" if len(cands["counters"]) == 1 else "s"))
        for p in cands["counters"][:8]:
            print("     %s%s  [%s]" % (_pair_words(p), ", adjacent loops" if p["adjacent"] else "", p["type"]))
    for m in cands["member"]:
        print("   a member function candidate: the first parameter `%s` (%s) is cast once into `%s` (%s, L%d), used %d "
              "times, %d through ->%s" % (m["param"], m["ptype"], m["local"], m["ltype"].strip(), m["line"], m["uses"],
                                          m["arrows"], "; the function is free: as a member of that class, `%s` is "
                                                       "`this` (one entry fewer)" % m["local"] if m["free"] else ""))
    path = shapes.cut_hint_path(cfg, cands["key"])
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        json.dump({"function": cands["key"], "verdict": verdict,
                   "pairs": [[p["x"], p["y"], p["rx"], p["ry"]] for p in cands["pairs"]],
                   "groups": [q["names"] for q in cands.get("groups", [])],
                   "counters": [[p["x"], p["y"], p["lx"], p["ly"]] for p in cands["counters"]]}, f)
    print("   hints for `ssm try --shapes samereg` written (its pairs in this order first): %s" % path)
    return 0


def cmd_table_modes(cfg, a, src, text, t):
    """--table, --rewrite, --propose, --ranges (after table() succeeded)."""
    orig, note = originals(cfg, src, t["fn"], text)
    if a.table:
        print("\n".join(render_creation(t, orig, note)), flush=True)
    if a.ranges:
        r, why = ranges_log(cfg, src, t)
        if r is None:
            print("ssm alloc --ranges: %s" % why)
            return 2
        print("\n".join(render_ranges(t, r, orig, note)), flush=True)
    specs = list(a.rewrite or [])
    if a.propose:
        got, words = propose(cfg, src, a.what, t, text)
        for w in words or ["nothing"]:
            print("   --propose: " + w)
        for spec, how, which in got:
            print("   --propose: the SPEC %s: --rewrite '%s'%s" % (which, spec, " (%s)" % how if how else ""), flush=True)
            if spec not in specs:
                specs.append(spec)
    if specs:
        print("   the table rewritten in the compiler between the sort and the colouring, each object scored "
              "(as `ssm try`: exact, layout-blind, bytes, the graded distance):", flush=True)
        cmd_rewrite(cfg, src, t, specs, a.show, a.layout, a.hunks or 6, log=lambda s: print(s, flush=True))
    return 0
