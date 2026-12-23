"""Single-file mode against the full scan: no file may match less alone than in state/.

    PYTHONPATH=. python3 scripts/test_single.py [-j N] [SUBSTRING]

Every source (the tree's, as ssm.json lists it) is judged alone, as `ssm tu` and `scan --quick`
judge it: its object against the last scan's symbol addresses.  The addresses it matches are
compared with the rows of the committed state/functions.tsv whose module is that file.  A file
where the single-file path matches fewer is printed with what it missed: there `ssm tu` would call
a correct file broken.  (The reverse, single-file mode matching more, is what it cannot see without
the other files, and is not a fault of this test.)  Run it on a clean tree whose state/ is current."""
import os
import re
import sys
import time
from concurrent.futures import ProcessPoolExecutor

from ssm import bcc, scan as scanmod, xref
from ssm.cli import load_symbols, label_of, read_state
from ssm.config import Config
from ssm.match import MATCH

cfg = None
_image = None


def _init():
    global cfg, _image
    cfg = Config()
    _image = scanmod.pe.Image(cfg.exe)


def one(job):
    src, obj = job
    label = label_of(cfg, src)
    res = scanmod.scan(cfg.exe, [obj], seeds=load_symbols(cfg), root=cfg.obj, image=_image, sources={label: src})
    mine = [u for u in res["units"] if u.is_code and not u.sec.virtual]
    got = {u.va for u in mine if u.status == MATCH}
    return label, got, xref.owed(cfg, label, mine)


BEAM = "game/code/ssBeam"
GONE_FILE = "game/code/ssTestGoneRenderImage"          # no such source: a file deleted since the last scan
TAG = "IMPLEMENT_PERSISTENT_TAG( ESBeam, ESBeamPersTag );\n"


def test_fold():
    """The fold of ssBeamRenderImage.cpp into ssBeam.cpp (round 72), replayed on the finished file:
    the last scan's state as before the fold (the series, render, setSortValue and the render image's
    constructor under a file now deleted), and ssBeam.cpp with its tag macro back among the includes
    (where it stood before the fold), where it cuts the series off from `render` -- the intermediate the worker had, which
    `tu` and `scan --quick` passed and the full scan failed with 10 regressed.  Both must now see
    the 10; the finished file must give none."""
    import argparse, contextlib, io, shutil
    from ssm import cli, units
    c = Config()
    src = os.path.join(c.src, BEAM + ".cpp")
    with open(src, newline="", encoding="latin-1") as f:
        good = f.read()
    assert good.count(TAG) == 1 and "#include <projectile.h>\n" in good, "ssBeam.cpp is not as this test knows it"
    broken = good.replace(TAG, "").replace("#include <projectile.h>\n", "#include <projectile.h>\n" + TAG, 1)
    rows = read_state(os.path.join(c.state, "functions.tsv"))
    series = sorted(r[0] for r in rows if r[3] == BEAM and r[0] < 0x004893fc)
    assert len(series) == 10, series
    before = [(va, st, size, GONE_FILE if mod == BEAM and (va <= 0x00489d98 or va == 0x0048cb20) else mod, name, why)
              for va, st, size, mod, name, why in rows]
    state = os.path.join(c.work, "test_fold_state")
    os.makedirs(state, exist_ok=True)
    with open(os.path.join(state, "functions.tsv"), "w") as f:
        for va, st, size, mod, name, why in before:
            f.write("%s\t%s\t%d\t%s\t%s%s\n" % ("0x%08x" % va if va is not None else "-", st, size, mod, name, "\t" + why if why else ""))
    shutil.copy(os.path.join(c.state, "symbols.tsv"), os.path.join(state, "symbols.tsv"))
    got = {}
    try:
        for kind, text in (("broken", broken), ("finished", good)):
            with open(src, "w", newline="", encoding="latin-1") as f:
                f.write(text)
            (j,), _ = units.judge_files(c, [src])
            assert j.res is not None, j.log
            tu = [r[0] for r in xref.owed(c, BEAM, j.units, state=before)]
            built = bcc.build(c, [src])
            c.state, keep = state, c.state
            out = io.StringIO()
            try:
                with contextlib.redirect_stdout(out):
                    rc = cli._quick(c, argparse.Namespace(base=None), built, {src}, time.time())
            finally:
                c.state = keep
            quick = [int(m, 16) for m in re.findall(r"REGRESSED (0x[0-9a-f]{8})", out.getvalue())]
            got[kind] = (tu, quick, rc)
    finally:
        with open(src, "w", newline="", encoding="latin-1") as f:
            f.write(good)
    # (the file's own _STCON0_/_STDES0_, matched in today's state, may be GONE as well)
    assert set(series) <= set(got["broken"][0]), ("tu", got["broken"][0])
    assert set(series) <= set(got["broken"][1]) and got["broken"][2] == 1, ("quick", got["broken"])
    assert got["finished"][:2] == ([], []) and got["finished"][2] == 0, ("finished", got["finished"])
    print("fold: the series cut off in the file that took the functions in: tu GONE %d, quick REGRESSED %d; "
          "the finished fold: none" % (len(got["broken"][0]), len(got["broken"][1])))


NANO = "game/code/ssNanoRepairRecord"
GONE_NANO = "game/code/ssTestGoneRepair"               # no such source


def test_moved_by_address():
    """`scan --quick` judges by address, as the full scan does.  The last scan's state as if two of
    ssNanoRepairRecord.cpp's functions had sat in a file deleted since (folded into
    ssNanoRepairRecord.cpp, which has not changed since its object was compiled): nothing changed is
    judged, so the quick check used to print both as REGRESSED "nothing at this address".  They are
    matched, by the file that has them now; an address nothing has now is still reported."""
    import argparse, contextlib, io
    from ssm import cli
    c = Config()
    rows = read_state(os.path.join(c.state, "functions.tsv"))
    moved = [r[0] for r in rows if r[3] == NANO and r[0] in (0x0041032c, 0x004103cc) and r[1] == MATCH]
    assert len(moved) == 2, "ssNanoRepairRecord.cpp is not as this test knows it"
    lost = moved[0] + 2                                   # inside a matched function: no unit starts there
    before = [(va, st, size, GONE_NANO if va in moved else mod, name, why) for va, st, size, mod, name, why in rows]
    state = os.path.join(c.work, "test_moved_state")
    os.makedirs(state, exist_ok=True)

    def run(extra):
        with open(os.path.join(state, "functions.tsv"), "w") as f:
            for va, st, size, mod, name, why in before + extra:
                f.write("%s\t%s\t%d\t%s\t%s%s\n" % ("0x%08x" % va if va is not None else "-", st, size, mod, name, "\t" + why if why else ""))
        import shutil
        shutil.copy(os.path.join(c.state, "symbols.tsv"), os.path.join(state, "symbols.tsv"))
        src = os.path.join(c.src, NANO + ".cpp")
        built = bcc.build(c, [src])
        c.state, keep = state, c.state
        out = io.StringIO()
        try:
            with contextlib.redirect_stdout(out):
                rc = cli._quick(c, argparse.Namespace(base=None), built, set(), time.time())
        finally:
            c.state = keep
        return rc, [int(m, 16) for m in re.findall(r"REGRESSED (0x[0-9a-f]{8})", out.getvalue())], out.getvalue()
    rc, reg, text = run([])
    assert rc == 0 and reg == [], text
    assert re.search(r"%s +unchanged, judged too: holds 0x%08x, 0x%08x now" % (NANO, moved[0], moved[1]), text), text
    rc, reg, text = run([(lost, MATCH, 16, GONE_NANO, "@ssTestNoSuchFunction$qqrv", "")])
    assert rc == 1 and reg == [lost], text
    print("quick: a deleted file's functions, now in an unchanged file, are matched by address; a real loss is still reported")


def test_inline_by_address():
    """A function moved from its .cpp into the class body (an inline the unit does not inline: a virtual
    segment of the object) holds its address there.  The last scan's state as if PlayerManager::processQuery
    (0x0042686c, a virtual segment since it went into PlayerManager.h) were still a row of PlayerManager.cpp:
    the quick check of that file used to print it as REGRESSED "nothing at this address"; the full scan
    calls it MATCH."""
    import argparse, contextlib, io, shutil
    from ssm import cli
    c = Config()
    rows = read_state(os.path.join(c.state, "functions.tsv"))
    va = 0x0042686c
    assert any(r[0] == va and r[1] == MATCH and "processQuery" in r[4] for r in rows), "processQuery is not as this test knows it"
    mod = "game/code/PlayerManager"
    before = [(v, st, size, mod if v == va else m, name, why) for v, st, size, m, name, why in rows]
    state = os.path.join(c.work, "test_inline_state")
    os.makedirs(state, exist_ok=True)
    with open(os.path.join(state, "functions.tsv"), "w") as f:
        for v, st, size, m, name, why in before:
            f.write("%s\t%s\t%d\t%s\t%s%s\n" % ("0x%08x" % v if v is not None else "-", st, size, m, name, "\t" + why if why else ""))
    shutil.copy(os.path.join(c.state, "symbols.tsv"), os.path.join(state, "symbols.tsv"))
    src = os.path.join(c.src, mod + ".cpp")
    built = bcc.build(c, [src])
    c.state, keep = state, c.state
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            rc = cli._quick(c, argparse.Namespace(base=None), built, {src}, time.time())
    finally:
        c.state = keep
    reg = [int(m, 16) for m in re.findall(r"REGRESSED (0x[0-9a-f]{8})", out.getvalue())]
    assert va not in reg and rc == 0, out.getvalue()
    print("quick: a function moved into its class body holds its address as a virtual segment")


def test_linked_object_not_gone():
    """A module of state/ that is an assembly source `link.order` names (game/code/stdlib.asm: __ftol, _stricmp) is
    no C++ source and not a deleted file: the quick check of any changed file used to print it as "deleted since
    the last scan" and its functions as REGRESSED (2026-12-09)."""
    import argparse, contextlib, io
    from ssm import cli
    c = Config()
    rows = read_state(os.path.join(c.state, "functions.tsv"))
    asm = sorted({r[3] for r in rows if "/" in r[3] and r[3].endswith(".asm") and r[1] == MATCH})
    assert asm, "state/ has no assembled module with a path: the test knows game/code/stdlib.asm"
    src = os.path.join(c.src, NANO + ".cpp")
    built = bcc.build(c, [src])
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        rc = cli._quick(c, argparse.Namespace(base=None), built, {src}, time.time())
    assert rc == 0 and "deleted since" not in out.getvalue() and "REGRESSED" not in out.getvalue(), out.getvalue()
    print("quick: an assembled module of link.order (%s) is not a deleted file" % asm[0])


def main():
    args = sys.argv[1:]
    jobs = None
    if args[:1] == ["-j"]:
        jobs, args = int(args[1]), args[2:]
    only = args[0] if args else None
    if not only:
        test_fold()
        test_moved_by_address()
        test_inline_by_address()
        test_linked_object_not_gone()
    c = Config()
    want = {}
    for va, st, size, mod, name, why in read_state(os.path.join(c.state, "functions.tsv")):
        if st == MATCH and va is not None:
            want.setdefault(mod, {})[va] = name
    sources = [s for s in c.sources() if not only or only in s]
    t0 = time.time()
    built = bcc.build(c, sources, jobs)
    todo = [(s, built[s][0]) for s in sources if built[s][0]]
    bad = ngone = 0
    with ProcessPoolExecutor(max_workers=jobs or os.cpu_count(), initializer=_init) as ex:
        for label, got, gone in ex.map(one, todo, chunksize=2):
            missed = sorted(set(want.get(label, {})) - got)
            if missed:
                bad += 1
                print("%s: %d of %d matched addresses not matched alone: %s" % (
                    label, len(missed), len(want[label]),
                    ", ".join("0x%08x %s" % (va, want[label][va]) for va in missed[:6]) + (" ..." if len(missed) > 6 else "")))
            if gone:                                     # what `ssm tu` would print as GONE on a clean tree
                ngone += 1
                print("%s: tu would say GONE: %s" % (label, ", ".join("0x%08x %s" % (va, n) for va, n, _ in gone[:6])))
    print("%d files checked alone in %.0fs (%d failed to compile); %d match less alone than in state/, %d have GONE lines"
          % (len(todo), time.time() - t0, len(sources) - len(todo), bad, ngone))
    return 1 if bad or ngone else 0


if __name__ == "__main__":
    sys.exit(main())
