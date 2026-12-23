"""Checks of the search and scoring machinery of `ssm try` (trial.py, search.py, classify.py).

    PYTHONPATH=. python3 scripts/test_sweep.py [TEST ...]

Without arguments every test runs.  The compiling ones use the tree as it is (no file is changed):

  pch        each of twenty files across src/ compiled as `ssm try` compiles a variant, with and
             without the precompiled header: every function's bytes, status and address must be the
             same (the gate's own scan of both objects).  Prints the time of both.
  normalise  comment and blank changes normalise alike, a line break or a string does not.
  scores     five functions' rows from `trial.run` against the numbers `ssm diff` gives.
  classify   the effective-match and computations classifiers on hand-made instruction lists.
  search     the lazy order, the walk, chain minimisation and the exhausted-scope memory on a stub
             compiler (no bcc32).
  oldtext    an OLD that is not in the file: `\n` read as a line break, the nearest-text hint (no bcc32).
  variantfiles  several --variants files: every block, shared labels prefixed (no bcc32).
"""
import os
import sys
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import bcc, cli, scan as scanmod, trial  # noqa: E402
from ssm.config import Config  # noqa: E402

PCH_FILES = """engine/SimGui/code/ssGuiButton.cpp engine/SimGui/code/simGuiFancyList.cpp game/code/dlgOptions.cpp
game/code/ssInputBindList.cpp game/code/ssMapViewDelegate.cpp game/code/ssNavigation.cpp game/code/ssServerList.cpp
engine/console/code/console.cpp engine/Core/code/base.cpp engine/Dgfx/code/b_draw.cpp engine/Ml/Code/m_coll.cpp
engine/Landscape/code/ls_block.cpp engine/Terrain/Code/grdBlock.cpp engine/SimObjects/Code/boxRender.cpp
engine/Ted/Code/simTed.cpp engine/Window/Code/gwBase.cpp engine/common/AI/Code/BayesChance.cpp
engine/Sim/code/genericActions.cpp engine/Ts3/Code/ts_BoundingBox.cpp engine/DNet/code/DNet.cpp""".split()


def test_pch():
    cfg = Config()
    symbols = cli.load_symbols(cfg)
    image = scanmod.pe.Image(cfg.exe)
    root = os.path.join(cfg.work, "test-pch")

    def one(job):
        k, rel = job
        src = os.path.join(cfg.src, rel)
        with open(src, encoding="latin-1", newline="") as f:
            text = f.read()
        pre = bcc.prefix_up(cfg, 60 + k)
        lay = lambda t, d: trial.layout(cfg, src, t, d, cli.label_of)[:2]
        use = bcc.pch(cfg, src, pre, text, lay)
        out = {}
        for mode, extra in (("plain", None), ("pch", use)):
            if mode == "pch" and not use:
                continue
            copy, at, obj = trial.layout(cfg, src, text, os.path.join(root, str(k), mode), cli.label_of)
            got, log, dt = bcc.compile_pair(cfg, src, [pre], out=obj, at=at, extra=extra)
            assert got, "%s %s does not compile: %s" % (rel, mode, log)
            res = scanmod.scan(cfg.exe, [got], seeds=symbols, root=os.path.join(root, str(k), mode, "obj"), image=image,
                               sources={cli.label_of(cfg, src): copy})
            out[mode] = (dt, sorted((u.name, u.status, u.va, bytes(u.data())) for u in res["units"] if u.is_code))
        return rel, use, out

    with ThreadPoolExecutor(8) as ex:
        results = list(ex.map(one, enumerate(PCH_FILES)))
    used = bad = 0
    tp = tu = 0.0
    for rel, use, out in results:
        if not use:
            print("  %-45s no precompiled header (a header defines data or code)" % rel)
            continue
        used += 1
        same = out["plain"][1] == out["pch"][1]
        bad += not same
        tp += out["plain"][0]
        tu += out["pch"][0]
        print("  %-45s %4d functions, bytes/status/address %s; %.2fs plain, %.2fs with the header"
              % (rel, len(out["plain"][1]), "equal" if same else "DIFFER", out["plain"][0], out["pch"][0]))
    print("pch: %d of %d files precompile; %d differ; compile time %.1fs plain, %.1fs with headers" % (
        used, len(results), bad, tp, tu))
    assert bad == 0


def test_normalise():
    a = 'int f()\n{\n   return 1;   // one\n}\n'
    b = 'int f()\n{\n\treturn  1;\n}\n'
    c = 'int f()\n{ return 1;\n}\n'
    d = 'int f()\n{\n   /* x\n y */ return 1;\n}\n'
    assert trial.normalise(a) == trial.normalise(b)
    assert trial.normalise(a) != trial.normalise(c), "a line break moves __LINE__"
    assert trial.normalise(d).count("\n") == a.count("\n") + 1
    assert trial.normalise('f( "a  b" );') != trial.normalise('f( "a b" );')
    assert trial.normalise('f( "//" );') == 'f( "//" );'
    print("normalise: ok")


SCORE_FUNCS = [("game/code/aiManeuverFiring.cpp", "0x0042bc1c"), ("engine/SimGui/code/ssGuiButton.cpp", "0x004d9ebc"),
               ("game/code/dlgOptions.cpp", "0x0053c82c"), ("game/code/ssInputBindList.cpp", "0x00506ca0"),
               ("game/code/ssNavigation.cpp", "0x00488224")]


def test_scores():
    """trial.run (one compile per variant, no twin, a pool of processes, a precompiled header where
    the file has one, the caches) gives each function the numbers `ssm diff` computes."""
    import contextlib
    import io
    import re
    cfg = Config()
    for rel, va in SCORE_FUNCS:
        src = os.path.join(cfg.src, rel)
        with open(src, encoding="latin-1", newline="") as f:
            text = f.read()
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            cli.main(["diff", src, va, "--summary"])
        m = re.search(r"^(\w+) .* at 0x[0-9a-f]+: (\d+) of (\d+) original instructions reproduced(?: \((\d+) ignoring)?",
                      buf.getvalue(), re.M)
        assert m, buf.getvalue()
        want = (m.group(1), int(m.group(2)), int(m.group(4) or m.group(2)), int(m.group(3)))
        rows = trial.run(cfg, src, va, [("as it is", text, ""), ("again", text + "\n", "")], None, cli.label_of,
                         cli.load_symbols, cli._find_unit, 2)
        for r in rows:
            got = (r[1], r[2], r[3], r[4])
            assert got == want, "%s %s: try %s, diff %s" % (rel, va, got, want)
        assert rows[0][9] == rows[1][9], "one output, one signature"
        print("scores: %s %s %s %d/%d, layout %d: try and diff agree" % (rel, va, want[0], want[1], want[3], want[2]))


def test_classify():
    from ssm import classify
    orig = ["push ebx", "mov ebx,DWORD PTR [esp+0x8]", "cmp ebx,ecx", "ja L20", "call <f>", "mov eax,ebx", "pop ebx", "ret"]
    ren = ["push esi", "mov esi,DWORD PTR [esp+0x8]", "cmp esi,ecx", "ja L20", "call <f>", "mov eax,esi", "pop esi", "ret"]
    c = classify.classify(orig, ren)
    assert (c["wall"], c["effective"], c["computations"]) == ("registers", "renaming only", "allocation only"), c
    swp = ["push ebx", "mov ebx,DWORD PTR [esp+0x8]", "cmp ecx,ebx", "jb L20", "call <f>", "mov eax,ebx", "pop ebx", "ret"]
    c = classify.classify(orig, swp)
    assert c["effective"] == "renaming and operand swaps" and "commute the comparison" in c["effective_why"], c
    mov = ["push ebx", "mov ebx,DWORD PTR [esp+0x8]", "cmp ebx,ecx", "ja L20", "mov eax,ebx", "call <f>", "pop ebx", "ret"]
    assert classify.classify(orig, mov)["effective"] == "renaming, swaps and moved instructions"
    call = ["push ebx", "mov ebx,DWORD PTR [esp+0x8]", "cmp ebx,ecx", "ja L20", "call <g>", "mov eax,ebx", "pop ebx", "ret"]
    c = classify.classify(orig, call)
    assert c["wall"] == "calls" and c["effective"] == "different computation" and c["computations"] == "needs a look", c
    br = orig[:3] + ["jmp L20"] + orig[4:]
    assert classify.classify(orig, br)["wall"] == "branches"
    const = orig[:2] + ["cmp ebx,0x10"] + orig[3:]
    c = classify.classify(orig, const)
    assert c["wall"] == "referents" and c["computations"] == "needs a look" and "0x10" in c["computations_why"], c
    # an immediate that moved into an address is a selection, not a referent (Reactor::capacity 0x0054f380: the
    # original's `lea edx,[eax+0x1c]`, ours `add eax,0x1c`, said "referents -- only ours: #0x1c" before)
    cap_o = ["mov ecx,DWORD PTR [eax]", "test ecx,ecx", "je L25", "lea edx,[eax+0x1c]", "cmp DWORD PTR [edx],0x0",
             "je L18", "mov edx,DWORD PTR [edx]", "fld DWORD PTR [edx+0xb4]", "jmp L1e", "fld DWORD PTR ds:<_TEXT+0x16c>",
             "fadd DWORD PTR [ecx+0xb8]", "ret", "fld DWORD PTR ds:<_TEXT+0x16c>", "ret"]
    cap_b = ["mov edx,DWORD PTR [eax]", "test edx,edx", "je L25", "add eax,0x1c", "cmp DWORD PTR [eax],0x0", "je L18",
             "mov ecx,DWORD PTR [eax]", "fld DWORD PTR [ecx+0xb4]", "jmp L1e", "fld DWORD PTR ds:<_TEXT+0x16c>",
             "fadd DWORD PTR [edx+0xb8]", "ret", "fld DWORD PTR ds:<_TEXT+0x16c>", "ret"]
    c = classify.classify(cap_o, cap_b)
    assert c["wall"] == "order" and "#0x1c" not in c["wall_why"], c
    # a displacement the other side lacks is still one
    c = classify.classify(cap_o, cap_b[:7] + ["fld DWORD PTR [ecx+0xb0]"] + cap_b[8:])
    assert c["wall"] == "referents" and "#0xb4" in c["wall_why"], c
    spill = orig[:5] + ["mov eax,DWORD PTR [esp+0x8]"] + orig[6:]
    assert classify.classify(orig, spill)["wall"] == "spills"
    lay = orig[:1] + ["mov ebx,DWORD PTR [esp+0xc]"] + orig[2:]
    assert classify.classify(orig, lay)["wall"] == "layout"
    # stepping pointers, on the original's code (reference/BCC32-ALLOCATOR.md, "Loop strength reduction"):
    # AddressBook::readQuotedField's ESI is the compiler's (counter EBX), HudDlgChat::onKeyDown's two loops step EAX
    # with no counter (the programmer's)
    from ssm import asm
    from ssm.config import Config
    from ssm import pe
    img = pe.Image(Config().exe)
    rq = asm.disasm(img.bytes_at(0x00537940, 132), 0x00537940)
    got = classify.stepping(rq)
    assert [(r["what"], r["step"], r["who"], r["counter"]) for r in got] == [("esi", 1, "compiler", "ebx")], got
    kd = asm.disasm(img.bytes_at(0x0052a8a0, 304), 0x0052a8a0)
    got = classify.stepping(kd)
    assert len(got) == 2 and all(r["who"] == "programmer" and "no counter" in r["why"] for r in got), got
    # ours with the pointer stepped before the counter (a `p++` written in the body): the programmer's, and said
    k = next(i for i, (_, t) in enumerate(rq) if t == "inc esi")
    ours = rq[:k - 1] + [(rq[k - 1][0], "inc esi"), (rq[k][0], "inc ebx")] + rq[k + 1:]
    got = classify.stepping(ours)
    assert got and got[0]["who"] == "programmer" and "before the counter" in got[0]["why"], got
    rep = classify.stepping_report(rq, ours, 0x00537940)
    assert any(x.startswith("original:") and "compiler's" in x for x in rep) and \
        any(x.startswith("ours:") and "programmer's" in x for x in rep), rep
    assert classify.stepping_report(rq, rq, 0x00537940) == [r for r in rep if r.startswith("original:")]
    # no stepping pointer in ours where the original has one
    flat = [(a, t) for a, t in rq if t != "inc esi"]
    rep = classify.stepping_report(rq, flat, 0x00537940)
    assert any("the original has 1 stepping pointer ours does not" in x for x in rep), rep
    # a pointer stepped away from its counter (other work between): not safe to say, nothing said
    far = rq[:k] + [(rq[k][0], "mov eax,DWORD PTR [ebp-0x4]"), (rq[k][0] + 1, "mov edx,DWORD PTR [eax]"),
                    (rq[k][0] + 2, "mov eax,DWORD PTR [ebp-0x8]"), (rq[k][0] + 3, "inc esi")] + rq[k + 1:]
    assert not classify.stepping(far), classify.stepping(far)
    print("classify: ok")


SAMPLE = """#include <x.h>

int Foo::bar( int a, int b )
{
   int n = a + 1;
   if( a )
   {
      if( b )
      {
         n += b;
         call( n );
      }
   }
   int m = b * 2;
   call( m );
   return n;
}
"""


class _Args:
    def __init__(self, **kw):
        self.__dict__.update(dict(jobs=2, budget=None, patience=None, walks=0, metropolis=None, occupancy=False,
                                  seed=None, chain_out=None, beam=1, what="bar", _extent=None, step_cap=None))
        self.__dict__.update(kw)


def _stub(goal, log):
    """A compiler stand-in: the score is how many of the `goal` strings the text holds; all of them is
    MATCH.  Records every text it is given."""
    def compile_rows(pairs):
        rows = []
        for label, text in pairs:
            log.append(label)
            n = sum(1 for g in goal if g in text)
            st = "MATCH" if n == len(goal) else "DIFF"
            rows.append((label, st, 10 + n, 10 + n, 12, 100, 0, "", 4 * (len(goal) - n), "%s %d %s" % (st, n, hash(text)),
                         100, 0, [6] if "if( a )" in text else [], "registers"))
        return rows
    return compile_rows


def test_search():
    import random
    from ssm import search
    cfg = Config()
    kinds = ("ifchain", "decl", "earlyret")
    base = _stub(["zzz"], [])([("as it is", SAMPLE)])[0]
    # lazy: the goal is one single rewrite; the search stops at it, and minimising keeps that one step
    log = []
    a = _Args()
    best, s, rep = search.run(cfg, a, "x.cpp", SAMPLE, 3, kinds, base, None, _stub(["if( a && b )"], log), lambda *x: None)
    assert s.best.row[1] == "MATCH" and best is not None, s.best.row
    assert rep["minimal"] and len(rep["minimal"]) == 1 and "ifchain" in rep["minimal"][0], rep
    assert "the first MATCH (lazy stop)" in s.cut or len(log) <= 5, (s.cut, log)
    # the focus: the stub says line 6 differs; the ifchain rewrites at lines 6-13 come first
    assert log[0].startswith("L6 ifchain"), log
    # two goals: a climb of two steps; the minimal chain keeps both
    log = []
    goal = ["if( a && b )", "int m;"]
    best, s, rep = search.run(cfg, a, "x.cpp", SAMPLE, 3, kinds, base, None, _stub(goal, log), lambda *x: None)
    assert s.best.row[1] == "MATCH" and len(s.best.chain) == 2, (s.best.row, s.best.chain)
    # minimise: a step that does not matter is dropped
    st = s.best
    extra = search.substitution(SAMPLE, SAMPLE.replace("return n;", "return( n );"))
    st.subs = [extra] + st.subs
    st.chain = ["noise"] + st.chain
    text_all = search.replay(SAMPLE, st.subs)
    assert text_all and "return( n );" in text_all
    subs, labels = s.minimise(SAMPLE, st)
    assert "noise" not in labels and len(subs) == 2, labels
    # budget: it says what it cut
    a2 = _Args(budget=2)
    best, s, rep = search.run(cfg, a2, "x.cpp", SAMPLE, 3, kinds, base, None, _stub(["nothing matches this"], []),
                              lambda *x: None)
    assert s.compiled <= 2 and any("budget" in k for k in s.cut), (s.compiled, s.cut)
    # walks: they compile bodies the steps did not, from the seeds
    a3 = _Args(walks=6)
    s0 = search.Search(cfg, a3, "x.cpp", 3, kinds, None, _stub(["nothing"], []), lambda *x: None, random.Random(1))
    seed = search.State(SAMPLE, base, [], [], "as it is")
    s0.best = seed
    s0.walks([seed], 6)
    assert 0 < s0.compiled <= 6, s0.compiled
    # a rewrite above the function (retlocal edits a same-file inline) moves its lines: the steps after it still
    # find the function, by its name
    inl = "static inline Point2F gp( const Point3F &p )\n{\n   return Point2F( p.x, p.y );\n}\n\n"
    t0 = inl + SAMPLE.replace("int Foo::bar( int a,", "int Foo::bar( Point3F &q, int a,", 1).replace(
        "return n;", "return n + gp( q ).x;", 1)
    first = 3 + inl.count("\n")
    s1 = search.Search(cfg, _Args(), "x.cpp", first, ("retlocal", "ifchain"), None, _stub(["nothing"], []),
                       lambda *x: None, random.Random(1))
    from ssm import units
    s1.fname = next(it.name for it in units.items(t0) if it.kind == "func" and it.core[0] == first)
    nb = s1.neighbours(search.State(t0, base, [], [], "as it is"))
    moved = [x for x in nb if x[3] == "retlocal"]
    assert len(moved) == 1 and "Point2F r( p.x, p.y );" in moved[0][1], [x[0] for x in nb]
    after = s1.neighbours(search.State(moved[0][1], base, [], [], "x"))
    assert any(x[3] == "ifchain" for x in after) and any(x[3] == "retlocal" for x in after), [x[0] for x in after]
    # stand-ins are stripped for a seed
    t = SAMPLE.replace("   return n;", "   (void) m;\n   return n;")
    assert search.strip_standins(t, 3, 18) == SAMPLE
    # the learned order puts kinds with MATCH chains first, unknown ones before those that never raised
    order = search.kind_order(cfg.root, ["loopvar", "ifchain", "nosuchkind"])
    assert order.index("ifchain") < order.index("nosuchkind"), order
    print("search: ok")


def test_guard():
    """A step must not be taken on the layout-blind count alone when the length moves away from the original's or
    the distance does not fall; a conditional jump of the inverse condition costs more than another difference."""
    from ssm import asm, search
    cfg = Config()

    def r(st, exact, layout, size, dist):
        return ("x", st, exact, layout, 400, size, 0, "", dist, "%s %d %d %d" % (st, exact, layout, size))
    base = r("DIFF", 339, 349, 1216, 60)              # buildDamageRegionNodeTables' numbers: the original is 1236 bytes
    assert not search.improves(r("DIFF", 339, 366, 1267, 50), base, 1236), "layout alone, the length further: no step"
    assert search.improves(r("DIFF", 339, 366, 1230, 50), base, 1236), "layout alone, nearer and closer: a step"
    assert not search.improves(r("DIFF", 339, 366, 1230, 60), base, 1236), "layout alone, the distance not lower: no step"
    assert search.improves(r("DIFF", 348, 366, 1267, 70), base, 1236), "a higher exact count is a step"
    # GuiPilotSummaryCtrl::load's refused splitvar: exact +23, layout +6, the length 3 -> 17 bytes off the original's
    pilot = r("DIFF", 519, 592, 2244, 78)
    assert not search.improves(r("DIFF", 542, 598, 2258, 55), pilot, 2241), "an exact rise past the layout one, further"
    assert search.improves(r("DIFF", 542, 598, 2244, 55), pilot, 2241), "the same with the length kept"
    assert search.improves(r("MATCH", 400, 400, 1236, 0), base, 1236) and not search.improves(base, base, 1236)
    assert not search.improves(r("DIFF", 339, 366, 1267, 50), r("MATCH", 400, 400, 1236, 0), 1236)
    assert asm.flipped("jbe A", "ja A") and asm.flipped("jz A", "jne A") and asm.flipped("jnae A", "jae A")
    assert not asm.flipped("je A", "je A") and not asm.flipped("jmp A", "je A") and not asm.flipped("jb A", "jl A")
    ops = [("replace", 0, 1, 0, 1)]
    assert asm.distance(["jbe A"], ["ja A"], ops) == asm.DIST_FLIP > asm.distance(["jbe A"], ["jb A"], ops) == asm.DIST_OTHER
    # in a climb: the one rewrite that raises the layout-blind count does so by moving the length away (and the exact
    # count stays): the search keeps the body as it is
    def stub(pairs):
        out = []
        for label, text in pairs:
            hit = "if( a && b )" in text
            out.append((label, "DIFF", 10, 12 if hit else 10, 20, 130 if hit else 104, 0, "", 4 if hit else 8,
                        "DIFF %d" % hash(text), 100, 0, [], "registers"))
        return out
    base = stub([("as it is", SAMPLE)])[0]
    for beam in (1, 3):
        best, s, rep = search.run(cfg, _Args(_extent=100, beam=beam), "x.cpp", SAMPLE, 3, ("ifchain",), base, None,
                                  stub, lambda *x: None)
        assert best is None and s.best.row is base, (beam, s.best.chain, s.best.row)
    # the same rise with the length unchanged is taken
    def stub2(pairs):
        return [r[:5] + (104,) + r[6:] for r in stub(pairs)]
    best, s, rep = search.run(cfg, _Args(_extent=100), "x.cpp", SAMPLE, 3, ("ifchain",), stub2([("as it is", SAMPLE)])[0],
                              None, stub2, lambda *x: None)
    assert best is not None and s.best.row[3] == 12, s.best.row
    print("guard: ok")


def test_locator():
    """A rise that adds instructions the original lacks at the rewrite's own lines is a locator (readlocal's `float
    z; z = delta.z;` on Flyer::updateGroundNavigationState, 627 -> 774): labelled, ranked below a rise of the same
    score that is not, and named in the chain file's header; from the rows' line field, no compile."""
    import tempfile
    from ssm import search, trial

    def r(exact, layout, added, size=104):
        return ("x", "DIFF", exact, layout, 20, size, 0, "", 8, "DIFF %d %d %r" % (exact, layout, added), 100, 0, [],
                "registers", added)
    before = "a\nb\nif( x < delta.z )\nc\n"
    after = "a\nb\nfloat z = delta.z;\nif( x < z )\nc\n"
    assert search._changed_lines(before, after) == ({3}, {3, 4}), search._changed_lines(before, after)
    base = r(10, 12, [[3, 1]])
    assert search.locator(r(16, 13, [[3, 3], [9, 1]]), base, before, after) == 2, "two added at its lines: a locator"
    assert search.locator(r(16, 13, [[3, 1], [9, 1]]), base, before, after) == 0, "no more there than before: none"
    assert search.locator(r(16, 13, [[2, 3]]), base, before, after) == 0, "added elsewhere only: none"
    assert search.locator(r(9, 11, [[3, 3]]), base, before, after) == 0, "no rise: none (a plain worse variant)"
    assert search.locator(r(16, 13, [[3, 3]])[:14], base, before, after) == 0, "an old row without the field: none"
    assert search.chain_locator(["L3 readlocal: a", "L9 decl: b [locator +2]"]).startswith(
        "locator: the rewrite adds 2 instructions at its own site; the gain is elsewhere (an extra table entry)")
    assert search.chain_locator(["L3 readlocal: a"]) is None
    # in a climb: two rewrites raise the score alike, the one that is a locator comes second
    gl, gn = "if( a && b )", "int m;"

    def stub(pairs):
        out = []
        for label, text in pairs:
            hit = gl in text or gn in text
            added = [[ln + 1, 2] for ln, l in enumerate(text.split("\n")) if gl in l]
            out.append((label, "DIFF", 12 if hit else 10, 12 if hit else 10, 20, 104, 0, "", 4 if hit else 8,
                        "DIFF %d" % hash(text), 100, 0, [], "registers", added))
        return out
    t0 = SAMPLE
    base = stub([("as it is", t0)])[0]
    s = search.Search(Config(), _Args(_extent=104, beam=3), "x.cpp", 3, ("ifchain", "decl"), None, stub, lambda *x: None)
    root = s.best = search.State(t0, base, [], [], "as it is")
    cands = [(n[0], n[1], n[2], n[3], n[4]) for n in s.neighbours(s.best)]
    got = s.score([c for c in cands if gl in c[1] or gn in c[1]])
    locs = [g for g in got if g.loc]
    plain = [g for g in got if not g.loc]
    assert locs and plain and all("[locator +2]" in g.chain[-1] for g in locs), [g.chain for g in got]
    assert not s.best.loc, ("the best at an equal score is not a locator", s.best.chain)
    nxt = s.select(got, {id(g): root for g in got}, 3)
    assert nxt and not nxt[0].loc, [g.chain for g in nxt]
    d = tempfile.mkdtemp()
    p = os.path.join(d, "c.txt")
    search.write_chain(p, "min", [("a", "b")], [search.locator_words(2)])
    with open(p) as f:
        head = f.readline()
    assert head.startswith("# locator: the rewrite adds 2"), head
    assert trial.read_variants(p) == [("min", [("a", ["b"])])], trial.read_variants(p)
    # scripts/shapes_all.py puts the line in the TSV's note column
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import shapes_all
    out = "\n".join([
        "shapes: 12 variants compiled, 0 did not; 0 MATCH; lazy order, 4 single rewrites in focus first",
        "kinds: readlocal 12/2/0  (compiled/raised/in a MATCH chain)",
        "bounds: nothing cut",
        "climb result: before 627 exact 777 layout, best 774 exact 779 layout 3224 bytes, DIFF, 1 steps, 12 variants "
        "compiled, 0 cut by the bound, beam 1, distance 32 -> 29, 9.1s; chain: L1751 readlocal: delta.z [locator +2]",
        "minimal chain (1 of 1 steps): L1751 readlocal: delta.z [locator +2]",
        search.locator_words(2)])
    row = shapes_all.parse(out)
    assert row["note"].startswith("locator: the rewrite adds 2 instructions") and row["best_exact"] == "774", row
    print("locator: ok")


def test_oldtext():
    """An OLD that is not in the file (2026-12-02: `--alt` across a line ending in `// 0x..`, ssPostLoadoutActionEvents):
    `\\n` in --sub/--alt OLD reads as a line break, and the message names the nearest text and the first difference
    (a comment left out, other blanks, a `\\n` in a variants file); --each says where its pattern stops matching."""
    text = ("void f( Vehicle *vehicle )\n{\n   for( Int32 i = 0; i < 4; i++ )\n   {\n"
            "      MountPoint *slot = vehicle->mountSlotAt( i );                         // 0x0047b24f\n"
            "      if( ssDescribeSingleMountedType( slot ) == 0 )                         // 0x0047b26e\n"
            "         break;\n   }\n}\n")
    with_c = "MountPoint *slot = vehicle->mountSlotAt( i );                         // 0x0047b24f\n      if("
    no_c = "MountPoint *slot = vehicle->mountSlotAt( i );\n      if("
    esc = with_c.replace("\n", "\\n")
    # the literal newline with the comment: found
    assert trial.apply(text, [(with_c, "X")])[0] is not None
    # `\n` written in --sub/--alt OLD: read as a line break when the file has no backslash-n there
    assert cli.old_newlines(esc, text) == with_c
    assert cli.old_newlines('printf( "a\\n" );', 'printf( "a\\n" );') == 'printf( "a\\n" );'
    # the comment left out: the hint says so, and where OLD matches with comments ignored
    body, why = trial.apply(text, [(no_c, "X")], (1, 9))
    assert body is None and "the line ends in a `//` comment OLD leaves out" in why and "line 5 column 52" in why \
        and "with blanks and `//` comments ignored OLD matches line 5" in why, why
    # one blank before the comment where the file has 25
    body, why = trial.apply(text, [(with_c.replace("                         //", " //"), "X")])
    assert body is None and "(25 blanks in the file, 1 in OLD)" in why, why
    # a `\n` in a variants file block is text as written: the hint names it
    body, why = trial.apply(text, [(esc, "X")])
    assert body is None and "OLD has `\\n` where the file has a line break" in why, why
    # --each: the pattern's start matches, the rest does not (the comment)
    h = trial.each_hint(text, r"mountSlotAt\( i \);\n", 1, 9)
    assert "first 19 characters" in h and "line 5" in h and "// 0x0047b24f" in h, h
    assert "outside lines 6-9 only, at line 5" in trial.each_hint(text, r"mountSlotAt", 6, 9)
    print("oldtext: ok")


def test_variantfiles():
    """Several --variants files: every block of each, a label two files share prefixed with the file's name, and the
    bare label refused by --apply/--pick with the names to give (2026-12-02: `--variants mine.txt --variants
    chain.txt` scored only the chain)."""
    import tempfile
    d = tempfile.mkdtemp()
    a_, b_ = os.path.join(d, "mine.txt"), os.path.join(d, "chain.txt")
    with open(a_, "w") as f:
        f.write("== one\n<<<<\nA\n====\nB\n>>>>\n== min\n<<<<\nC\n====\nD\n>>>>\n")
    with open(b_, "w") as f:
        f.write("== min\n<<<<\nE\n====\nF\n||||\nG\n>>>>\n")
    blocks, amb = trial.read_variant_files([a_, b_])
    assert [n for n, _, _ in blocks] == ["one", "mine.txt:min", "chain.txt:min"], blocks
    assert amb == {"min": ["mine.txt:min", "chain.txt:min"]}, amb
    assert trial.ambiguous_label("min", amb) == ["mine.txt:min", "chain.txt:min"]
    assert trial.ambiguous_label("min ab", amb) == ["mine.txt:min ab", "chain.txt:min ab"]
    assert trial.ambiguous_label("one", amb) is None
    assert trial.read_variant_files(a_)[0] == [("one", [("A", ["B"])], 0), ("min", [("C", ["D"])], 0)]
    print("variantfiles: ok")


def test_trynotes():
    """`ssm try`'s words for two outcomes (round 2026-12-09b): a variant that puts a helper's `}` between a `//@`
    marker and its function (the marker no longer reaches it: said, not "no function matching"), and a variant
    that changes a declaration and gives the same object (`--live`/`alloc` suggested)."""
    from ssm import cli
    t = "x\n//@WRITTEN 0x0054c7fc A::f\nstatic inline void h()\n{\n}\nvoid A::f( int a )\n{\n}\n"
    w = trial.separated_marker(t, "0x0054c7fc")
    assert w and "marker (line 2) is separated from its function (line 6)" in w and "`}` at line 5" in w, w
    assert trial.separated_marker(t, "f", 6) == w
    ok = "//@WRITTEN 0x0054c7fc A::f\n#pragma argsused\nvoid A::f( int a )\n{\n}\n"
    assert trial.separated_marker(ok, "0x0054c7fc") is None
    base = "void A::f( int a )\n{\n   g( a );\n}\n"
    decl = "void A::f( int a )\n{\n   int b = a;\n   g( a );\n}\n"
    call = "void A::f( int a )\n{\n   g( a );\n   g( a );\n}\n"
    rows = [("as it is",) + (0,) * 8 + ("DIFF s1",), ("decl",) + (0,) * 8 + ("DIFF s1",),
            ("call",) + (0,) * 8 + ("DIFF s1",)]
    bodies = [("as it is", base, ""), ("decl", decl, ""), ("call", call, "")]
    line = cli._same_decl_note(rows, bodies, {"DIFF s1": [0, 1, 2]}, base, "f.cpp", "f")
    assert "#1 (as #0)" in line and "#2" not in line and "ssm live f.cpp f" in line and "ssm alloc f.cpp f" in line, line
    assert cli._same_decl_note(rows, bodies, {"DIFF s1": [0, 2], "DIFF s2": [1]}, base, "f.cpp", "f") == ""
    print("trynotes: ok")


TESTS = {"pch": test_pch, "normalise": test_normalise, "scores": test_scores, "classify": test_classify,
         "search": test_search, "guard": test_guard, "locator": test_locator, "oldtext": test_oldtext,
         "variantfiles": test_variantfiles, "trynotes": test_trynotes}

if __name__ == "__main__":
    names = sys.argv[1:] or list(TESTS)
    t = time.time()
    for n in names:
        TESTS[n]()
    print("all passed (%s) in %.0fs" % (", ".join(names), time.time() - t))
