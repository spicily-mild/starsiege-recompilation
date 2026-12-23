"""ssm.json's `after`: a file compiled after a predecessor in one bcc32 run (ssm/bcc.py chain, command).

    PYTHONPATH=. python3 scripts/test_after.py [--no-alloc]

- the proven pair: SimGui::GuiActiveArray's constructor (game/code/ssActiveArray.cpp, 0x004f8490) is DIFF
  compiled alone and MATCH compiled after game/code/ssGuiChatController.cpp; nothing else of the file
  changes; the two objects differ in one LEDATA record of _TEXT and one line-number record, nothing else;
- a control pair across directories (engine/SimGui/code/ssGuiActiveTextEdit.cpp after game/code/ssInterp.cpp:
  the predecessor's directory joins the include path) and one in the same directory (game/code/ssCameraOrbit.cpp
  after game/code/main.cpp): the object is byte for byte the one compiled alone;
- the cache: a listed file's record names its predecessor and the headers it read; the object is stale when
  the predecessor's text changes (a copy of it, in scratch), fresh again when it is restored, stale when the
  pair is removed; a cycle and two files of one name in a run are refused;
- `ssm alloc` of the constructor finds its table although the predecessor's functions run first (the
  ordinal counts from the run's start); --no-alloc skips it (a debugged compile, about a minute).
"""
import copy
import os
import shutil
import sys
import tempfile

from ssm import after, bcc, scan as scanmod
from ssm.cli import label_of, load_symbols
from ssm.config import Config
from ssm.match import MATCH, DIFF

FILE, PRED, CTOR = "game/code/ssActiveArray.cpp", "game/code/ssGuiChatController.cpp", 0x004f8490
CONTROLS = [("engine/SimGui/code/ssGuiActiveTextEdit.cpp", "game/code/ssInterp.cpp"),
            ("game/code/ssCameraOrbit.cpp", "game/code/main.cpp")]
PREFIX = 36                                   # below 40: inside this process's lane (bcc.lane_prefix)
fails = []


def check(ok, what):
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        fails.append(what)


def records(p):
    with open(p, "rb") as f:
        b = f.read()
    out, j = [], 0
    while j + 3 <= len(b):
        n = b[j + 1] | b[j + 2] << 8
        out.append((b[j], b[j + 3:j + 3 + n - 1]))
        j += 3 + n
    return out


def both(cfg, f, pred, prefix, work):
    src, psrc = os.path.join(cfg.src, f), os.path.join(cfg.src, pred)
    a = after.compile_to(after.with_after(cfg, src, None), src, prefix, os.path.join(work, "alone"), label_of(cfg, src))[0]
    b = after.compile_to(after.with_after(cfg, src, psrc), src, prefix, os.path.join(work, "after"), label_of(cfg, src))[0]
    return a, b


def section_pair(cfg, prefix, work, image, symbols, starts):
    src = os.path.join(cfg.src, FILE)
    check(bcc.chain(cfg, src) == [os.path.join(cfg.src, PRED)], "ssm.json lists %s after %s" % (FILE, PRED))
    a, b = both(cfg, FILE, PRED, prefix, work)
    check(a is not None and b is not None, "both compiles work")
    va = after.verdicts(cfg, src, a, os.path.join(work, "alone"), label_of(cfg, src), image, symbols, starts)
    vb = after.verdicts(cfg, src, b, os.path.join(work, "after"), label_of(cfg, src), image, symbols, starts)
    ca = [v for v in va.values() if v[1] == CTOR]
    cb = [v for v in vb.values() if v[1] == CTOR]
    check(ca and ca[0][0] == DIFF, "the constructor alone: %s" % (after.show(ca[0]) if ca else "absent"))
    check(cb and cb[0][0] == MATCH, "the constructor after %s: %s" % (PRED, after.show(cb[0]) if cb else "absent"))
    rows, accept = after.compare(va, vb)
    check(accept and [r[1][1] for r in rows] == [CTOR], "the evidence rule accepts, and only the constructor changes")
    ra, rb = records(a), records(b)
    kinds = sorted({hex(x[0]) for x, y in zip(ra, rb) if x != y})
    check(len(ra) == len(rb) and kinds == ["0x95", "0xa0"] and sum(1 for x, y in zip(ra, rb) if x != y) == 2,
          "the objects differ in one LEDATA and one LINNUM record (%s)" % kinds)


def section_controls(cfg, prefix, work):
    for f, pred in CONTROLS:
        a, b = both(cfg, f, pred, prefix, work)
        same = a and b and open(a, "rb").read() == open(b, "rb").read()
        check(bool(same), "%s after %s: the object is the one compiled alone, byte for byte" % (f, pred))


def section_cache(cfg, prefix, work):
    src = os.path.join(cfg.src, FILE)
    c = copy.copy(cfg)
    c.obj = os.path.join(work, "cache")
    pred = os.path.join(work, "pred", "code", os.path.basename(PRED))
    os.makedirs(os.path.dirname(pred), exist_ok=True)
    shutil.copy(os.path.join(cfg.src, PRED), pred)
    c.after = {src: pred}
    obj, log, _ = bcc.compile_one(c, src, prefix)
    open(obj + ".procs", "w").write('{"exact": true, "procs": []}')
    import json
    m = json.load(open(obj + ".json"))
    check(m.get("after") and m["after"][0][0] == pred and len(m["after"][0][1]) > 10,
          "the record names the predecessor and the %d headers it read" % (len(m["after"][0][1]) if m.get("after") else 0))
    check(bcc.fresh(c, src), "fresh after the compile")
    text = open(pred).read()
    with open(pred, "a") as f:
        f.write("\nstatic int afterTestProbe;\n")
    check(not bcc.fresh(c, src), "stale when the predecessor's text changes")
    with open(pred, "w") as f:
        f.write(text)
    check(bcc.fresh(c, src), "fresh again when it is restored")
    c.after = {}
    check(not bcc.fresh(c, src), "stale when the pair is removed")
    c.after = {src: pred, pred: src}
    try:
        bcc.chain(c, src)
        check(False, "a cycle is refused")
    except SystemExit as e:
        check("cycle" in str(e), "a cycle is refused: %s" % e)
    other = os.path.join(work, "pred2", "code", os.path.basename(FILE))
    os.makedirs(os.path.dirname(other), exist_ok=True)
    shutil.copy(src, other)
    c.after = {src: other}
    try:
        bcc.chain(c, src)
        check(False, "two files of one name in a run are refused")
    except SystemExit as e:
        check("two files" in str(e), "two files of one name in a run are refused")
    check(bcc.dependents(cfg, os.path.join(cfg.src, PRED)) == [src], "the predecessor's dependents: the file")


def section_alloc(cfg):
    from ssm import alloc
    t, why = alloc.table(cfg, os.path.join(cfg.src, FILE), "0x%08x" % CTOR)
    check(t is not None and t["pname"] == "@SimGui@GuiActiveArray@$bctr$qqrv" and t["ordinal"] > 100
          and any(e.name == "col" for e in t["dump"]["SORTED"]),
          "ssm alloc: the constructor's table, the allocator's run %s of the whole run" % (t["ordinal"] if t else why))


def main():
    cfg = Config()
    work = tempfile.mkdtemp(prefix="after-", dir=cfg.work)
    prefix = bcc.prefix_up(cfg, bcc.lane_prefix(PREFIX))
    image = scanmod.pe.Image(cfg.exe)
    try:
        section_pair(cfg, prefix, work, image, load_symbols(cfg), scanmod.load_starts(cfg.functions))
        section_controls(cfg, prefix, work)
        section_cache(cfg, prefix, work)
        if "--no-alloc" not in sys.argv:
            section_alloc(cfg)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("%d failed" % len(fails) if fails else "all passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
