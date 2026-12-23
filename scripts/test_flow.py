"""Tests for `--flow` (ssm/flow.py): ours at the original's address, both sides signed by `kuna signatures`.

    PYTHONPATH=. python3 scripts/test_flow.py

About half a minute.  The parts that need kuna say so and are skipped when `flow.missing` says it is absent;
the rest (linking, batching, the comparison) run without it.
"""
import os
import re
import subprocess
import sys

from ssm import bcc, cli, flow, scan as scanmod
from ssm.config import Config

cfg = Config()
ROOT = cfg.root
FAILS = []


def check(cond, what):
    print("%s  %s" % ("ok  " if cond else "FAIL", what))
    if not cond:
        FAILS.append(what)


def ssm(*args):
    r = subprocess.run([os.path.join(ROOT, "bin", "ssm")] + list(args), cwd=ROOT, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def units_of(src):
    src = os.path.join(cfg.src, src)
    if not bcc.fresh(cfg, src):
        bcc.build(cfg, [src])
    image = scanmod.pe.Image(cfg.exe)
    res = scanmod.scan(cfg.exe, [cfg.obj_for(src)], seeds=cli.load_symbols(cfg), root=cfg.obj, image=image,
                       sources={cli.label_of(cfg, src): src})
    return image, res


# --- the link: a MATCH function placed at its address is the image there, byte for byte
image, res = units_of("game/code/turret.cpp")
r = res["resolver"]
matched = [u for u in res["units"] if u.is_code and not u.sec.virtual and u.status == "MATCH" and u.va is not None]
same = [u for u in matched if flow.link(u, u.va, r.symbols, r)[0] == image.bytes_at(u.va, u.size)]
check(len(matched) > 10 and len(same) == len(matched),
      "every MATCH function of turret.cpp (template instances aside: one body serves many) linked at its address equals the image (%d of %d)" % (len(same), len(matched)))
unres = [u for u in matched if flow.link(u, u.va, r.symbols, r)[1]]
check(not unres, "no MATCH function of turret.cpp has an unresolved operand")
u = matched[0]
data, un, calls = flow.link(u, u.va, {}, None)
check(len(un) > 0 or not u.fixups(), "with no symbol table the operands are reported unresolved, not guessed")

# --- a callee that is open (DIFF or REF) elsewhere has the address state/functions.tsv gives it
fns = flow.state_functions(cfg)
check(fns.get("@ssVehicleStatsFitCaps$qqrp7Vehicleffff") == 0x00479eb4,
      "state_functions: a DIFF function's address by its linker name (ssVehicleStatsFitCaps, 0x00479eb4)")
_, pres = units_of("game/code/PlayerManager.cpp")
pr = pres["resolver"]
hu = next(x for x in pres["units"] if x.is_code and "handleTargetedVehicleEvent" in x.name)
_, un0, calls0 = flow.link(hu, 0x00420f60, pr.symbols, pr)
_, un1, calls1 = flow.link(hu, 0x00420f60, pr.symbols, pr, fns)
check(any("ssVehicleStatsFitCaps" in n for _, n, _ in un0) and not any("ssVehicleStatsFitCaps" in n for _, n, _ in un1)
      and 0x00479eb4 in calls1 and 0x00479eb4 not in calls0,
      "handleTargetedVehicleEvent's call to the DIFF ssVehicleStatsFitCaps links to 0x00479eb4, not a fake address")

# --- a string literal our pool lays out elsewhere: linked to where the original has that string in the module's data
import struct  # noqa: E402
mimage, mres = units_of("game/code/ssMapViewSave.cpp")
mr = mres["resolver"]
mu = next(x for x in mres["units"] if x.is_code and "buildMapObjectList" in x.name)
want = b"Gui::MapCheat\0"
sites = [o for (o, k, t, a) in mu.fixups() if k == flow.ABS and not isinstance(t, str) and not t.virtual
         and not t.is_code and bytes(t.data[a:a + len(want)]) == want]
ranges = flow.data_ranges(cfg)
d0, _, _ = flow.link(mu, 0x00510c04, mr.symbols, mr, fns)
d1, _, _ = flow.link(mu, 0x00510c04, mr.symbols, mr, fns, ranges)
v0 = struct.unpack_from("<I", d0, sites[0])[0] if sites else None
v1 = struct.unpack_from("<I", d1, sites[0])[0] if sites else None
check(len(sites) == 1 and v1 == 0x006f1c21 and mimage.bytes_at(v0, len(want)) != want,
      "buildMapObjectList's \"Gui::MapCheat\": the base plus our offset lands on other bytes (0x%x); linked to the "
      "original's one copy of the string in the module's data, 0x006f1c21 (0x%x)" % (v0 or 0, v1 or 0))
other = [o for (o, k, t, a) in mu.fixups() if o not in sites]
check(all(d0[o:o + 4] == d1[o:o + 4] for o in other), "no other operand of it changes")
lo, hi = ranges[("game/code/ssMapViewSave", "_DATA")]
check(flow._pool_address(mimage, want, (lo, hi)) == 0x006f1c21 and flow._pool_address(mimage, want, (lo, 0x006f1c20)) is None,
      "the string is found only inside the module's range")
dup = mimage.bytes_at(0x006f1c21, len(want)) * 2
check(flow._pool_address(type("I", (), {"mem": b"\0" + dup, "base": 0})(), want, (0, len(dup) + 1)) is None,
      "two copies in the range: left as it is")

# --- the batching: overlapping ranges and calls into another member go to separate images
items = [(0, 0x1000, b"\x90" * 0x40, set(), 0x30), (1, 0x1030, b"\x90" * 0x10, set(), 0x10),
         (2, 0x2000, b"\x90" * 0x10, {0x1000}, 0x10), (3, 0x3000, b"\x90" * 0x10, set(), 0x10)]
gs = flow.groups(items)
where = {it[0]: k for k, g in enumerate(gs) for it in g}
check(where[0] != where[1], "a function longer than its room is not batched with the one it overwrites")
check(where[0] != where[2], "a function is not batched with one it calls")
check(where[3] == where[0], "an unrelated function shares the image")

# --- the comparison, on rows as kuna writes them
def row(feats):
    debug, bag = [], {}
    for h, kind, text, inputs, addr in feats:
        bag[h] = bag.get(h, 0) + 1
        f = {"hash": "0x%08x" % h, "kind": kind, "op": {"address": "0x%08x" % addr, "opcode": "X", "text": text}}
        if inputs:
            f["inputs"] = ["0x%08x" % i for i in inputs]
        debug.append(f)
    return {"features": [["0x%08x" % h, n] for h, n in sorted(bag.items())], "debug": debug}


base = [(1, "varnode", "LOAD( (EAX + 0x200) )", [], 0x10), (2, "varnode", "EAX + 0x200", [], 0x0c)]
c = flow.compare(row(base), row(base))
check(c["same"] and flow.summary_line(c).startswith("same computation"), "equal vectors: same computation")
c = flow.compare(row(base + [(1, "varnode", "LOAD( (EAX + 0x200) )", [], 0x20)]), row(base))
f = flow.findings(c, 0)
check(c["count"] == [(1, 2, 1)] and f and f[0].startswith("count: original 2 x LOAD( (EAX + 0x200) ); ours 1"),
      "a value read twice against once is a count difference, listed first: %s" % (f[:1],))
c = flow.compare(row(base + [(3, "varnode", "LOAD( .. ) + 0x4", [1], 0x30), (4, "varnode", "CALL f( .. )", [3], 0x34)]),
                 row(base))
check(c["roots_orig"] == {3}, "a feature whose inputs the other side has is where the difference starts")
f = flow.findings(c, 0)
check("[inherits a difference below]" in f[-1] and "inherits" not in f[0], "an inherited difference is listed after its root")
c = flow.compare(row(base + [(5, "varnode", "ESP + -0x64", [], 0x40)]), row(base + [(6, "varnode", "ESP + -0x60", [], 0x40)]))
check(c["frame_only"] and "frame" in flow.summary_line(c), "features differing only in a stack offset: the frame")
c = flow.compare(row(base + [(5, "varnode", "ESP + -0x24", [], 0x40), (6, "varnode", "ESP + -0x2c", [], 0x44),
                             (6, "varnode", "ESP + -0x2c", [], 0x48)]),
                 row(base + [(5, "varnode", "ESP + -0x24", [], 0x40), (5, "varnode", "ESP + -0x24", [], 0x44),
                             (6, "varnode", "ESP + -0x2c", [], 0x48)]))
check(c["frame_only"] and not c["count"], "two locals' addresses computed 1 and 2 times against 2 and 1: the frame, not a count")

# --- a member the original reads more often: the local of ours that holds it (shape kind `reread`), offline
import tempfile  # noqa: E402
SRC = """
class Row { public: float base; };
class Owner
{
public:
   Row *type;
   float f() const;
   float g() const;
};

float Owner::f() const
{
   const Row *t;
   if( ( t = type ) != 0 )
      return t->base * 2.0f;
   return 0.0f;
}

float Owner::g() const
{
   const Row *t = type;
   h();
   return t->base + t->base;
}
"""
with tempfile.TemporaryDirectory() as td:
    main = os.path.join(td, "own.cpp")
    with open(main, "w") as fh:
        fh.write(SRC.lstrip("\n"))
    lf = SRC.lstrip("\n").split("\n").index("   if( ( t = type ) != 0 )") + 1
    lg = SRC.lstrip("\n").split("\n").index("   const Row *t = type;") + 1

    def loads(n, at):
        return [(21, "varnode", "LOAD( (EAX + 0x0) )", [], at + 4 * k) for k in range(n)]

    def with_load(r):
        for f in r["debug"]:
            if f["op"]["text"].startswith("LOAD"):
                f["op"]["opcode"] = "LOAD"
        return r
    va = 0x500000
    for lno, words, unsafe in ((lf, "`t` (defined L%d; its other uses L%d)" % (lf, lf + 1), False),
                               (lg, "`t` (defined L%d; its other uses L%d; between the reads: the call h() at L%d)"
                                % (lg, lg + 2, lg + 1), True)):
        c = flow.compare(with_load(row(base + loads(2, va + 0x10))), with_load(row(base + loads(1, va + 0x10))))
        rr = []
        f = flow.findings(c, va, None, [(0x0, "own.cpp", lno)], main, rereads=rr)
        hint = [x for x in f if x.startswith("reread:")]
        check(len(rr) == 1 and rr[0][1] and hint and words in hint[0] and hint[0].endswith(
            "bin/ssm try %s 0x%08x --shapes reread%s" % (main, va, ",rereadunsafe" if unsafe else "")),
            "a member read twice against once: our local named, its uses, the command%s (%s)"
            % (" with rereadunsafe and what lies between" if unsafe else "", hint[:1]))
    c = flow.compare(with_load(row(base + loads(2, va + 0x10))), with_load(row(base + loads(1, va + 0x10))))
    rr = []
    f = flow.findings(c, va, None, [(0x0, "own.cpp", lf + 3)], main, rereads=rr)
    check(len(rr) == 1 and not rr[0][1] and not any(x.startswith("reread:") for x in f),
          "a load on a line where no local holds a member read: counted, no hint")

# --- what is set aside: an operand with no original address, an indirect call's guessed registers
c = flow.compare(row(base + [(7, "varnode", "(EDX * 0x4c) + 0x7372a8", [], 0x50), (8, "varnode", "LOAD( .. )", [7], 0x54)]),
                 row(base + [(9, "varnode", "(EDX * 0x4c) + 0x7f001000", [], 0x50), (10, "varnode", "LOAD( .. )", [9], 0x54)]),
                 {0x7f001000: "g_table"})
check(c["unres_only"] and c["unres"] == {"g_table": 0x7372a8} and flow.verdict(c) == "same computation, unresolved set aside"
      and not c["only_orig"], "a symbol with no original address: its features and what reads them are set aside, its "
      "probable address named (%s)" % (c["unres"],))
dead = flow.compare(row(base + [(11, "varnode", "CALLIND LOAD( (LOAD( .. ) + 0x5c) )( LOAD( (EAX + 0x44) ), 0x0, ECX )", [], 0x60)]),
                    row(base + [(12, "varnode", "CALLIND LOAD( (LOAD( .. ) + 0x5c) )( LOAD( (EAX + 0x44) ), 0x0 )", [], 0x60)]))
real = flow.compare(row(base + [(11, "varnode", "CALLIND LOAD( (LOAD( .. ) + 0x68) )( ECX, 0x7 )", [], 0x60)]),
                    row(base + [(12, "varnode", "CALLIND LOAD( (LOAD( .. ) + 0x68) )( ECX, 0x8 )", [], 0x60)]))
check(dead["args_only"] and flow.verdict(dead) == "same up to indirect-call arguments" and flow.verdict(real) == "differs",
      "an indirect call's extra register is kuna's guess; 0x7 against 0x8 in one place is a real argument")
check(flow._args("CALL f( a, b ) + CALLIND EAX( c )") == "CALL f( a, b ) + CALLIND EAX(*)",
      "a direct call's arguments are kept (the callee's declared list), an indirect call's masked")
check(flow._line(0x401000, "@A@f$qqri", {"ret": "i1", "this": True, "conv": "fastcall", "args": ["i4"]})
      == "0x00401000 @A@f$qqri ret=i1 this=1" and
      flow._line(0x401010, "sf", {"ret": "f4", "this": False, "conv": "fastcall", "args": ["p"]})
      == "0x00401010 sf ret=f4 this=0 conv=fastcall args=p" and flow._line(0x401020, "_strcat", None) == "0x00401020 _strcat",
      "a symbols line: the name, the return and this; the list only where the name encodes none")

# --- the third score of `similar`
feats = [{1: (1, 0x10), 2: (1, 0x20)}, {1: (1, 0x10)}, {9: (1, 0x10)}] + [{2: (1, 0)} for _ in range(200)]
ranked = flow.rank_flow(feats, {1: 1, 2: 1})
check(ranked and ranked[0][1] in (0, 1) and all(h != 2 for _, _, hs in ranked for _, h in hs),
      "rare expression features rank the matched functions; a common one is left out")

# --- end to end, with kuna
why = flow.missing(cfg)
saved = cfg.kuna
cfg.kuna = "/nonexistent/kuna"
check(flow.missing(cfg) and "ssm.json" in flow.missing(cfg), "a missing kuna is named, with the ssm.json key")
cfg.kuna = saved
if why:
    print("skip  the kuna parts: %s" % why)
else:
    rows = flow.original(cfg, [(u.va, u.size)])
    mine = flow.ours(cfg, image, [(0, u.va, flow.link(u, u.va, r.symbols, r)[0], set(), u.size)])
    c = flow.compare(rows[(u.va, u.size)], mine[0])
    check(c["same"] and c["n_orig"] > 0, "a MATCH function patched into a copy of the image signs as the original (%d features)"
          % c["n_orig"])
    code, out = ssm("diff", "src/game/code/ssSubsystemState.cpp", "0x0054f380", "--flow")
    check(code == 0 and "same computation" in out, "Reactor::capacity (an add for a lea, registers renamed) is the same "
          "computation")
    code, out = ssm("diff", "src/game/code/ssShapeObject.cpp", "0x00452028", "--flow")
    # it matched on 2026-12-02 (a getter read twice): while it differed the flow named the second read
    check(code == 0 and (re.search(r"count: original 2 x LOAD\( \(EAX \+ 0x200\) \); ours 1", out) is not None
                         or (out.startswith("MATCH") and "same computation" in out)),
          "StaticShape::shapeFlagsChanged: the member read twice was named while it differed; matched, the same computation")
    code, out = ssm("diff", "src/game/code/ssVehicleModule.cpp", "0x00469ee4", "--flow")
    # 2026-12-02: `vehicleDefinition` read 8 times in the original, 7 in ours; `regions` is defined on one of its lines
    check(code == 0 and ("reread: ours holds it in the local `regions` (defined L" in out
                         and "--shapes reread,rereadunsafe" in out or out.startswith("MATCH")),
          "Vehicle::buildDamageRegionNodeTables: a member read more often in the original names our local and the command")
    code, out = ssm("diff", "src/game/code/PlayerManager.cpp", "0x00420f60", "--flow", "--summary")
    check(code == 0 and "unresolved" not in out and "only original: CALL loadPersistentFromMemory" not in out,
          "handleTargetedVehicleEvent: the DIFF callee's arguments are compared, not set aside on one side")

print("%d failed" % len(FAILS) if FAILS else "all passed")
sys.exit(1 if FAILS else 0)
