#!/usr/bin/env python3
"""Gate of port/omf2coff.py.

  python3 -I port/test_omf2coff.py --base SSM_WORK_FOLDER --bindir LLVM_MINGW_BIN --work DIR [--no-exe]

Gate 1: converts the 24 assembly objects of builds/1004/link.order and checks each COFF object, read
by llvm-objdump (-h -t -r -s: an independent reader), against the OMF as ssm's own reader
(ssm/omf.py, written for the relink, not shared with omf2coff) sees it:
  sections (order, size), every byte outside relocated fields, every relocation (offset, type
  DIR32 <-> segment-relative, REL32 <-> self-relative, target section or external name, addend =
  the value stored in the field), the publics (name, section, offset) and the externals.
It also lists, from llvm-objdump -d -r, the instructions that write to a relocated address in a code
section (self-modifying code) per module.
Gate 2 (unless --no-exe): compiles port/test/mathtest.c with clang, links it with the converted
math objects (m_base m_dot m_fpuCW m_matf m_mdiv m_quatf m_sqrt m_trig types) and runs it under wine.
Exit status 0 only when both gates pass.
"""
import argparse
import importlib.util
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import omf2coff  # noqa: E402

LIBS = [("rbts3.lib", "ts_fast")] + [("rbgfx.lib", m) for m in
        "p_scane p_txrc g_cleara b_blit g_contxt rn_fill rn_nontx rn_nptex rn_persp p_rastdc l_raster g_timer".split()] + \
       [("rbgfxio.lib", "g_bm")] + [("rbml.lib", m) for m in "m_base m_dot m_fpuCW m_matf m_mdiv m_quatf m_sqrt".split()]
OBJS = ["src/engine/Ml/obj/rbobj/m_trig.obj", "src/engine/Terrain/obj/rbobj/mipBlit.obj", "src/engine/Core/obj/rbobj/types.obj"]
MATH = "m_base m_dot m_fpuCW m_matf m_mdiv m_quatf m_sqrt m_trig types".split()
SECNAME = {"CODE": ".text", "DATA": ".data", "CONST": ".data", "BSS": ".bss"}
WRITES = {"mov", "add", "sub", "and", "or", "xor", "inc", "dec", "not", "neg", "shl", "shr", "sar", "rol", "ror",
          "adc", "sbb", "xchg", "fstp", "fst", "fistp", "fist", "fisttp", "fbstp", "setne", "sete", "movsb", "movsd"}


def load_ssm(path):
    spec = importlib.util.spec_from_file_location("ssm_omf", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def objdump(bindir, path, *flags):
    r = run([os.path.join(bindir, "llvm-objdump")] + list(flags) + [path])
    if r.returncode:
        raise RuntimeError(r.stderr)
    return r.stdout


def read_coff(bindir, path):
    """sections [(name, size)], contents {name: bytes}, relocs {name: [(off, type, symbol)]},
    symbols [(index, sec, scl, value, name)] -- all from llvm-objdump text."""
    out = objdump(bindir, path, "-h", "-t", "-r", "-s")
    secs, cont, rel, syms = [], {}, {}, []
    cur, mode = None, None
    for ln in out.splitlines():
        m = re.match(r"\s*(\d+) (\S+)\s+([0-9a-f]{8}) [0-9a-f]{8}", ln)
        if m and mode == "h":
            secs.append((m.group(2), int(m.group(3), 16)))
            continue
        if ln.startswith("Sections:"):
            mode = "h"; continue
        if ln.startswith("SYMBOL TABLE"):
            mode = "t"; continue
        m = re.match(r"RELOCATION RECORDS FOR \[(.*)\]:", ln)
        if m:
            mode, cur = "r", m.group(1); rel[cur] = []; continue
        m = re.match(r"Contents of section (.*):", ln)
        if m:
            mode, cur = "s", m.group(1); cont[cur] = bytearray(); continue
        if mode == "t":
            m = re.match(r"\[\s*(\d+)\]\(sec\s+(-?\d+)\)\(fl 0x..\)\(ty\s+\w+\)\(scl\s+(\d+)\) \(nx \d\) 0x([0-9a-f]+) (.*)", ln)
            if m:
                syms.append((int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4), 16), m.group(5)))
        elif mode == "r":
            m = re.match(r"([0-9a-f]{8}) (\S+)\s+(.*)", ln)
            if m:
                rel[cur].append((int(m.group(1), 16), m.group(2), m.group(3)))
        elif mode == "s":
            m = re.match(r" ([0-9a-f]{4,}) ((?:[0-9a-f]{2,8} ?)+)", ln)
            if m:
                cont[cur] += bytes.fromhex(m.group(2)[:35].replace(" ", ""))
    return secs, cont, rel, syms


def smc_writes(bindir, path, codesecs):
    """Instructions whose relocated memory operand points into a code section and that write there."""
    out = objdump(bindir, path, "-d", "-r", "--no-show-raw-insn", "--x86-asm-syntax=intel")
    hits, last = [], None
    for ln in out.splitlines():
        if "IMAGE_REL_I386" not in ln:
            m = re.match(r"\s*([0-9a-f]+):\s+(\w+)\s*(.*)", ln)
            if m:
                last = (int(m.group(1), 16), m.group(2), m.group(3))
            continue
        m = re.match(r"\s*([0-9a-f]+):\s+IMAGE_REL_I386_DIR32\s+(.*)", ln)
        if m and last:
            mn, ops = last[1], last[2]
            dst = ops.split(",")[0]
            if m.group(2) in codesecs and mn in WRITES and "[" in dst:
                hits.append("0x%x %s %s -> %s" % (last[0], mn, ops, m.group(2)))
    return hits


def gate1(a, ssm, workdir):
    bad, rows, symrows = 0, [], []
    items = [(os.path.join(a.base, ".tools/darkstar", lib), mem) for lib, mem in LIBS] + \
            [(os.path.join(a.base, p), None) for p in OBJS]
    for path, mem in items:
        label = mem or os.path.basename(path)[:-4]
        spec = path + (":" + mem if mem else "")
        (theadr, data), = omf2coff.load_input(spec)
        coff = omf2coff.to_coff(omf2coff.parse(data, theadr))
        out = os.path.join(workdir, label + ".o")
        with open(out, "wb") as f:
            f.write(coff)
        ref = [o for o in ssm.load(path) if mem is None or omf2coff.member_base(o.member).lower() == mem.lower()]
        assert len(ref) == 1, (spec, len(ref))
        ref = ref[0]
        rsecs = [s for s in ref.sections if not s.virtual]
        secs, cont, rel, syms = read_coff(a.bindir, out)
        errs = []
        if [(SECNAME.get(s.cls, ".data"), s.size) for s in rsecs] != secs:
            errs.append("sections %s vs %s" % (secs, [(s.name, s.size) for s in rsecs]))
        symsec = {i: sec for (i, sec, scl, v, n) in syms}
        secnames = [n for n, _ in secs]
        nrel = nbytes = 0
        for k, s in enumerate(rsecs):
            name = secnames[k] if k < len(secnames) else "?"
            got = bytes(cont.get(name, b""))
            if s.cls == "BSS":
                continue
            if len(got) != s.size:
                errs.append("%s: %d bytes vs %d" % (name, len(got), s.size)); continue
            relmap = {o: (t, n) for (o, t, n) in rel.get(name, [])}
            fixed = set()
            for (site, kind, target, addend) in s.fixups:
                fixed.update(range(site, site + 4))
                r = relmap.pop(site, None)
                want_t = "IMAGE_REL_I386_DIR32" if kind == ssm.ABS else "IMAGE_REL_I386_REL32"
                want_n = SECNAME.get(target.cls, ".data") if not isinstance(target, str) else omf2coff.coff_name(target)
                stored = int.from_bytes(got[site:site + 4], "little", signed=True)
                if r is None or r != (want_t, want_n) or stored != addend:
                    errs.append("%s+0x%x: %s stored %d, OMF %s %s %d" % (name, site, r, stored, want_t, want_n, addend))
                nrel += 1
            if relmap:
                errs.append("%s: %d extra relocations" % (name, len(relmap)))
            diff = [i for i in range(s.size) if i not in fixed and got[i] != s.data[i]]
            if diff:
                errs.append("%s: %d bytes differ, first 0x%x" % (name, len(diff), diff[0]))
            nbytes += s.size
        pubs = {n: (secnames[sec - 1], v) for (i, sec, scl, v, n) in syms if scl == 2 and sec > 0}
        rpubs = {omf2coff.coff_name(n): (SECNAME.get(sec.cls, ".data"), off) for n, (sec, off) in ref.publics.items()
                 if not sec.virtual}
        if pubs != rpubs:
            errs.append("publics differ: %s" % sorted(set(pubs.items()) ^ set(rpubs.items())))
        exts = sorted(n for (i, sec, scl, v, n) in syms if scl == 2 and sec == 0)
        rexts = sorted(omf2coff.coff_name(e) for e in ref.externals if isinstance(e, str) and e not in ref.publics)
        if exts != rexts:
            errs.append("externals %s vs %s" % (exts, rexts))
        codesecs = {n for n, _ in secs if n == ".text"} | {n for n, (sname, v) in pubs.items() if sname == ".text"}
        smc = smc_writes(a.bindir, out, codesecs)
        renamed = sorted(n for n in ref.publics if omf2coff.coff_name(n) != n)
        rows.append((label, nbytes, nrel, len(pubs), len(exts), len(smc), "ok" if not errs else "FAIL"))
        symrows.append((label, sorted(pubs), exts, renamed, smc))
        if errs:
            bad += 1
            for e in errs[:8]:
                print("  %s: %s" % (label, e))
    print("%-10s %7s %6s %5s %5s %5s %s" % ("module", "bytes", "relocs", "pubs", "exts", "smc", "gate1"))
    for r in rows:
        print("%-10s %7d %6d %5d %5d %5d %s" % r)
    print("gate 1: %d of %d objects pass" % (len(rows) - bad, len(rows)))
    if a.symbols:
        for (label, pubs, exts, renamed, smc) in symrows:
            print("SYM %s publics: %s" % (label, " ".join(pubs)))
            print("SYM %s externals: %s" % (label, " ".join(exts) or "-"))
            if renamed:
                print("SYM %s renamed: %s" % (label, " ".join("%s->%s" % (n, omf2coff.coff_name(n)) for n in renamed)))
            for h in smc:
                print("SMC %s %s" % (label, h))
    return bad == 0


def gate2(a, workdir):
    exe = os.path.join(workdir, "mathtest.exe")
    cc = os.path.join(a.bindir, "i686-w64-mingw32-clang")
    r = run([cc, "-O1", "-march=pentium", "-o", exe, os.path.join(HERE, "test", "mathtest.c")] +
            [os.path.join(workdir, m + ".o") for m in MATH])
    if r.returncode:
        print("gate 2: link FAILED\n" + r.stderr[-3000:])
        return False
    env = dict(os.environ, WINEDEBUG="-all")
    # output to a file, not a pipe: wine's helper processes keep an inherited pipe open after the exe exits
    logp = os.path.join(workdir, "mathtest.out")
    with open(logp, "w") as lf:
        r = subprocess.run(["wine", exe], env=env, timeout=300, stdin=subprocess.DEVNULL, stdout=lf, stderr=subprocess.STDOUT)
    with open(logp, errors="replace") as lf:
        text = lf.read().replace("\r", "")
    print(text)
    lines = [ln for ln in text.strip().splitlines() if ln.startswith("PASS ")]
    last = lines[-1] if lines else ""
    m = re.match(r"PASS (\d+) FAIL (\d+)", last)
    ok = bool(m) and int(m.group(2)) == 0 and int(m.group(1)) >= 10 and r.returncode == 0
    print("gate 2:", "pass" if ok else "FAIL", "(exit %d)" % r.returncode)
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", required=True, help="an ssm work folder of the 1.004 tree (.tools/darkstar, src/engine/*/obj)")
    ap.add_argument("--bindir", required=True, help="llvm-mingw bin folder")
    ap.add_argument("--ssm-omf", default=os.path.join(HERE, "..", "ssm", "omf.py"))
    ap.add_argument("--work", required=True, help="output folder for the .o files and the exe")
    ap.add_argument("--no-exe", action="store_true")
    ap.add_argument("--symbols", action="store_true", help="print the publics, externals, renames, SMC writes")
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    ok = gate1(a, load_ssm(a.ssm_omf), a.work)
    if not a.no_exe:
        ok = gate2(a, a.work) and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
