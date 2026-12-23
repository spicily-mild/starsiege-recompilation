"""Tests for `ssm outline`, `ssm map` and `ssm move` (ssm/units.py).

    PYTHONPATH=. python3 scripts/test_units.py

About a minute.  It leaves the tree as it found it: the moves run on two scratch files next to the
sources (`ssTest*`, which ssm.json excludes from scans), deleted at the end, and the one move between
real files is undone from the saved text in a `finally`.
"""
import json
import os
import re
import subprocess
import sys

from ssm import units
from ssm.config import Config

cfg = Config()
ROOT = cfg.root
GAME = os.path.join(cfg.src, "game", "code")
TURRET = os.path.join(GAME, "turret.cpp")
CLOAK = os.path.join(GAME, "ssCloakSubsystem.cpp")
ENGINE = os.path.join(cfg.src, "engine", "Sim", "code", "netCSDelegate.cpp")
SQUAD = os.path.join(GAME, "ssSquadCommand.cpp")
AREA = os.path.join(GAME, "ssAreaDetach.cpp")
SPAWN = os.path.join(GAME, "ssSpawnState.cpp")
TMP_A = os.path.join(GAME, "ssTestUnitsA.cpp")
TMP_B = os.path.join(GAME, "ssTestUnitsB.cpp")


def ssm(*args):
    r = subprocess.run([os.path.join(ROOT, "bin", "ssm")] + list(args), cwd=ROOT, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def read(p):
    with open(p, newline="", encoding="latin-1") as f:
        return f.read()


def write(p, text):
    with open(p, "w", newline="", encoding="latin-1") as f:
        f.write(text)


def put_back(p, text, st):
    """A source file the test edited, written back with its time stamp `st` (os.stat before the edit): bcc32 records
    each header's time in the object, so an object rebuilt from it is the one the last link recorded, and the next
    scan does not call that link stale."""
    write(p, text)
    os.utime(p, ns=(st.st_atime_ns, st.st_mtime_ns))


def test_cover_every_file():
    """Every source file reads into items that cover it, in order, with no gap, and whose lines
    put together are the file."""
    n = 0
    for src in cfg.sources():
        text = read(src)
        its = units.items(text)
        lines = units._lines(text)
        assert its and its[0].first == 1, src
        for a, b in zip(its, its[1:]):
            assert b.first == a.last + 1, (src, a.first, a.last, b.first)
        assert its[-1].last == len(lines), (src, its[-1].last, len(lines))
        assert "".join("".join(lines[it.first - 1:it.last]) for it in its) == text, src
        n += 1
    print("cover: %d files read into items with no gap, and back" % n)


def tu_rows(path):
    """(address, verdict, name) of every function `ssm tu --all` lists."""
    rc, out = ssm("tu", "--all", path)
    assert rc == 0, out
    got = set()
    for line in out.splitlines():
        m = re.match(r"(MATCH|REF|DIFF|LOST|EXTRA)\s+(0x[0-9a-f]{8}|\s*[?-]\s*)\s+(\d+)\s+(.*?)(\s+\+0x.*|\s+\(.*)?$", line)
        if m:
            va = int(m.group(2), 16) if m.group(2).startswith("0x") else None
            got.add((va, m.group(1), m.group(4).strip()))
    return got


def test_outline_matches_tu():
    """The addresses and verdicts outline shows are the ones `ssm tu --all` gives."""
    for path in (TURRET, CLOAK, ENGINE):
        rc, out = ssm("outline", "--json", path)
        assert rc == 0, out
        o = json.loads(out)
        mine = {(f["va"], f["status"], f["pretty"]) for it in o["items"] for f in it["functions"]}
        mine |= {(f["va"], f["status"], f["pretty"]) for f in o["elsewhere"]}
        theirs = tu_rows(path)
        assert mine == theirs, (path, sorted(mine ^ theirs)[:8])
        text = read(path)
        last = o["items"][-1]["last"]
        assert last == len(units._lines(text)), (path, last)
        funcs = [it for it in o["items"] if it["kind"] == "func"]
        assert funcs and all(it["functions"] for it in funcs), path
        print("outline %s: %d items, %d functions, as `ssm tu --all`" % (os.path.basename(path), len(o["items"]), len(mine)))


def test_extents():
    """A function's item holds its comment block, its `//@` marker and its `// OPEN:` line."""
    text = read(TURRET)
    lines = text.split("\n")
    its = units.items(text)
    for name, want in (("Turret::packUpdate", "//@WRITTEN 0x004458c4"), ("Turret::updateMountReadyFlags", "// A null mount leaves its slot untouched")):
        hit = [it for it in its if it.kind == "func" and it.name == name]
        assert len(hit) == 1, name
        body = "\n".join(lines[hit[0].first - 1:hit[0].last])
        assert want in body, (name, want)
        assert body.rstrip().endswith("}"), name
        k = lines.index(next(l for l in lines if l.startswith(want)))
        assert hit[0].first - 1 <= k < hit[0].core[0] - 1, (name, k, hit[0].first, hit[0].core)
    print("extents: comment block and marker belong to the function below them")


def test_series_bytes():
    """A series function is recognised by its bytes at another unit's copy."""
    from ssm import pe
    image = pe.Image(cfg.exe)
    # ssAxisSample in turret.cpp's series and in ssSquadCommand.cpp's (state/functions.tsv)
    assert units.same_code(image, 0x00443d74, 0x004ab2d4, 15)
    # a copy refers to its own unit's data and to a constant laid after it: compared by what it is, not where
    assert units.same_code(image, 0x0048cdb8, 0x004011e0, 28, True) and not units.same_code(image, 0x0048cdb8, 0x004011e0, 28)
    assert not units.same_code(image, 0x00443d74, 0x004ab2e4, 15)
    assert "ssAxisSample" in units.series_names(cfg) and "SSRunTimer::start" in units.series_names(cfg)
    print("series: a copy is recognised by its bytes, names from the headers")


def test_map():
    rc, out = ssm("map", "0x004ab2b4", "0x004af1a0")
    assert rc == 0, out
    assert "from state/functions.tsv" in out, out[:200]
    assert re.search(r"0x004ab2b4 .* ssArmorQueryValue\s+series\s+<- unit start", out), out[:600]
    assert re.search(r"_STCON0_\s+<- unit end", out)
    assert re.search(r"game/code/ssSquadCommand\s+\d+ functions\s+\d+ runs?\b", out), out[-600:]
    addrs = [int(m, 16) for m in re.findall(r"^(0x[0-9a-f]{8}) ", out, re.M)]
    assert addrs == sorted(addrs), "map rows are not in address order"
    print("map: series, unit end, per-file runs, address order")
    # a template body matched for many types is named by a type the file around it instantiates
    # (0x00402800 holds 35 types' Vector<T>::increment; main.cpp, the unit there, defines Vector<void*>'s)
    rc, out = ssm("map", "0x00402790", "0x00402830")
    assert re.search(r"^0x00402800 .* %Vector\$tpv%::increment", out, re.M), out
    print("map: one body for many template types, named by the type its unit instantiates")


def test_emitted():
    rc, out = ssm("outline", "src/game/code/esDropPointGroup.cpp", "--emitted")
    assert rc == 0, out
    assert re.search(r"0x0048d1b8 MATCH\s+70\s+_STCON0_", out), out
    assert re.search(r"0x0048cd00 MATCH\s+15\s+ssAxisSample\s+\(ssControlAxisQueries.h\)", out), out
    assert re.search(r"0x0048d284 MATCH\s+41\s+Persistent::TaggedClass<ESDropPointGroup>::create\(\) const", out), out
    assert re.search(r"^also defined, reached by nothing of it .*: \d+, \d+ bytes; type descriptors: \d+", out, re.M), out
    print("outline --emitted: header and compiler-generated code, the instances the object's code reaches, with addresses")
    # an instance state/ has no row for, paired by its bytes at the one unclaimed start of the unit's range
    rc, out = ssm("outline", "src/engine/SimGui/code/ssHudMtrRadar.cpp", "--emitted")
    assert rc == 0, out
    # (state/ has a row for it since the radar constructor matched, c595b1e4: MATCH there now, by content before)
    assert re.search(r"0x0051b52c (BYTES\s+72\s+SimGui::HudMtrRadar::3\$vsn\s+\(by content|MATCH\s+72\s+SimGui::HudMtrRadar"
                     r"::3\$vsn)", out), out
    rc, out = ssm("outline", "src/game/code/esBasePlugin.cpp", "--emitted")
    # (state/ has a row for it since the ordering round: MATCH there now, by content before)
    assert re.search(r"0x004bd880 (BYTES\s+7\s+Redbook::getDesiredVolume\(\)\s+\(by content|MATCH\s+7\s+Redbook::getDesiredVolume\(\))",
                     out), out
    print("outline --emitted: a thunk set and an out-of-line inline with no row in state/, paired by content")


def test_destructors():
    rc, out = ssm("outline", "src/game/code/FearGuiBitmapCtrl.cpp", "--emitted")
    assert rc == 0, out
    assert "constructors and destructors (the explicit-destructor question):" in out, out
    assert re.search(r"GuiBitmapCtrl::~GuiBitmapCtrl \(lines \d+-\d+, explicit and empty\): MATCH at 0x004c00d8", out), out
    assert re.search(r"SimObjectList::~SimObjectList\(\) \(no line record.*\): MATCH at 0x0040441c: the original has this "
                     r"code there \(another module's place", out), out
    assert "not told by this:" in out, out

    # an explicit empty destructor whose matched neighbours sit back to back, and one with room (no compile)
    class U:
        def __init__(self, name, va, size, status, line):
            self.name, self.va, self.size, self.status, self.line, self.off = name, va, size, status, ("x.cpp", line), 0

    text = "\n".join(["void A::f()", "{", "   g();", "}", "A::~A()", "{", "}", "void A::h()", "{", "   g();", "}",
                      "B::~B() {}", "void B::k()", "{", "}"]) + "\n"

    class J:
        pass
    j = J()
    j.text, j.label, j.path = text, "game/code/x", "x.cpp"
    j.items = units.items(text)
    f, a, h, b, k = (U("@A@f$qv", 0x1000, 0x20, "MATCH", 1), U("@A@$bdtr$qv", None, 0x10, "EXTRA", 5),
                     U("@A@h$qv", 0x1020, 0x20, "MATCH", 8), U("@B@$bdtr$qv", 0x1048, 0x10, "DIFF", 12),
                     U("@B@k$qv", 0x1060, 0x8, "MATCH", 13))
    j.units = [f, a, h, b, k]
    units.attach(j.items, j.units, "x.cpp")
    rows = [(0x1000, "MATCH", 0x20, "game/code/x", "f"), (0x1020, "MATCH", 0x20, "game/code/x", "h"),
            (0x1060, "MATCH", 8, "game/code/x", "k")]
    said = "\n".join(units.destructor_check(j, [], rows=rows, starts=[0x1000, 0x1020, 0x1048, 0x1060]))
    assert re.search(r"A::~A \(lines 5-7, explicit and empty\): EXTRA; 0 bytes between A::f .* no room for its 16 bytes",
                     said), said
    assert re.search(r"B::~B \(lines 12-12, explicit and empty\): DIFF at 0x00001048; 32 bytes between A::h .* room for "
                     r"its 16", said), said
    assert "original function starts no module claims in it (and 0x40 bytes past its end): 0x00001048" in said, said
    print("outline --emitted: generated and explicit empty destructors, the room the matched neighbours leave")


def scratch_pair():
    """Two scratch files: A, a copy of turret.cpp; B, turret.cpp with every function taken out
    (includes, statics, helpers and declarations kept), so a function of A compiles in B."""
    text = read(TURRET)
    lines = units._lines(text)
    keep = [it for it in outline_json(TURRET) if it["kind"] != "func"]          # inline helpers are "other"
    write(TMP_A, text)
    write(TMP_B, "".join("".join(lines[it["first"] - 1:it["last"]]) for it in keep))


def outline_json(path):
    rc, out = ssm("outline", "--json", path)
    assert rc == 0, out
    return json.loads(out)["items"]


def test_move_scratch():
    """Out to B and back: both files byte for byte as they were, the same verdicts, the marker and
    the OPEN line carried along, address-order placement, and the refusals."""
    scratch_pair()
    a0, b0 = read(TMP_A), read(TMP_B)
    before = outline_json(TMP_A)
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::removeOwner")
    assert rc == 0, out
    assert "Turret::removeOwner" not in read(TMP_A) and "Turret::removeOwner" in read(TMP_B), out
    assert "moved Turret::removeOwner" in out, out
    rc, out = ssm("move", TMP_B, TMP_A, "removeOwner")
    assert rc == 0, out
    assert read(TMP_A) == a0 and read(TMP_B) == b0, "a move out and back did not give the files back"
    after = outline_json(TMP_A)
    v = lambda its: [(f["va"], f["status"], f["name"]) for it in its for f in it["functions"]]
    assert v(before) == v(after), "verdicts differ after the round trip"
    print("move: out and back gives both files byte for byte, with the same verdicts")

    # several at once, in address order among themselves, the marker and OPEN line with them
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::packUpdate", "Turret::updateMountReadyFlags", "0x00444274-0x00444310")
    assert rc == 0, out
    b = read(TMP_B)
    for want in ("//@WRITTEN 0x004458c4 Turret::packUpdate", "// A null mount leaves its slot untouched"):
        assert want in b and want not in read(TMP_A), want
    order = [it["functions"][0]["va"] for it in outline_json(TMP_B) if it["kind"] == "func"]
    assert order == sorted(order) and len(order) == 4, order
    print("move: four functions, in address order, marker and comment block carried")
    write(TMP_A, a0)
    write(TMP_B, b0)

    # placement between the right neighbours: B holds two functions, one moved lands between them
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::shapeFlagsChanged", "Turret::processArguments")
    assert rc == 0, out
    a1, b1 = read(TMP_A), read(TMP_B)
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::bindShapeDefinition", "--dry-run")
    assert rc == 0 and "after Turret::shapeFlagsChanged" in out and "dry run: nothing written" in out, out
    assert read(TMP_A) == a1 and read(TMP_B) == b1, "a dry run wrote"
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::bindShapeDefinition")
    assert rc == 0, out
    names = [it["functions"][0]["pretty"] for it in outline_json(TMP_B) if it["kind"] == "func"]
    assert names == ["Turret::shapeFlagsChanged", "Turret::bindShapeDefinition", "Turret::processArguments"], names
    print("move: address order puts a function between its neighbours")
    write(TMP_A, a0)
    write(TMP_B, b0)

    # refusals: nothing written
    for args, why in ((("nosuchfunction",), "names no function"),
                      (("Turret::getClass",), "has no address"),       # a macro moves now; this copy has no address
                      (("ssAxisSample",), "comes from"),
                      (("0x00400000-0x00400010",), "no function"),
                      (("Turret::removeOwner", "--after", "nosuch"), "--after"),
                      (("Turret::removeOwner", "--after", "x", "--at-end"), "not both")):
        rc, out = ssm("move", TMP_A, TMP_B, *args)
        assert rc == 2 and why in out and "nothing written" in out, (args, out)
        assert read(TMP_A) == a0 and read(TMP_B) == b0, args
    # a name that matches several functions
    write(TMP_A, a0.replace("void Turret::removeOwner(", "static void removeOwner() {}\n\nvoid Turret::removeOwner(", 1))
    rc, out = ssm("move", TMP_A, TMP_B, "removeOwner")
    assert rc == 2 and "names 2 functions" in out, out
    print("move: refusals write nothing")


MARK = "//@WRITTEN 0x00448384 Turret::removeOwner\n"
HELPER = "static inline int ssTestHelper( int x ) { return x; }\n"


def without(path, names):
    """turret.cpp's text with every compiled function taken out, and the items named here too."""
    lines = units._lines(read(TURRET))
    keep = [it for it in outline_json(TURRET) if it["kind"] != "func" and not any(n in it["name"] for n in names)]
    return "".join("".join(lines[it["first"] - 1:it["last"]]) for it in keep)


def test_move_carry():
    """A comment block cut off from its function by a helper travels with the function; `--with`
    carries the helper (moved, or copied when SRC still uses it); the hints say what DEST lacks:
    `--with` names, headers, and where a static table sits in the original."""
    scratch_pair()
    a0, b0 = read(TMP_A), read(TMP_B)
    assert a0.count(MARK) == 1
    # (a) the helper between the marker and the function
    a1 = a0.replace(MARK, MARK + HELPER)
    write(TMP_A, a1)
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::removeOwner", "--dry-run")
    assert rc == 0 and re.search(r"its comment block, lines \d+-\d+, comes along from above .*ssTestHelper.*which stays", out), out
    assert read(TMP_A) == a1 and read(TMP_B) == b0, "a dry run wrote"
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::removeOwner")
    assert rc == 0 and re.search(r"moved Turret::removeOwner\s+MATCH -> MATCH", out), out
    a, b = read(TMP_A), read(TMP_B)
    assert MARK + "void Turret::removeOwner" in b and MARK not in a and HELPER in a and HELPER not in b, out
    print("move: a comment block above a helper goes with its function; the helper stays")
    write(TMP_A, a1)
    write(TMP_B, b0)
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::removeOwner", "--with", "ssTestHelper")
    assert rc == 0 and "with other static ssTestHelper" in out and "carried too" in out, out
    a, b = read(TMP_A), read(TMP_B)
    assert HELPER not in a and MARK not in a and b.index(HELPER) < b.index(MARK) < b.index("void Turret::removeOwner"), out
    print("move: --with carries the helper, before the function that uses it")

    # (b) a helper SRC still uses is copied; the hint lists it as --with arguments
    b2 = without(TURRET, ("turretStrNew", "gTurretOrderTable"))
    write(TMP_A, a0)
    write(TMP_B, b2)
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::bindShapeDefinition", "--dry-run")
    assert rc == 0 and "to carry them, add: --with turretStrNew" in out, out
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::bindShapeDefinition", "--with", "turretStrNew")
    assert rc == 0 and "(copied: SRC keeps it" in out and re.search(r"moved Turret::bindShapeDefinition\s+MATCH -> MATCH", out), out
    a, b = read(TMP_A), read(TMP_B)
    assert "turretStrNew( const char" in a and b.index("turretStrNew( const char") < b.index("Turret::bindShapeDefinition("), out
    print("move: --with copies a helper SRC still uses; the uses hint prints the --with arguments")

    # (d) a static table: where SRC's copy sits in the original, and whose data that is
    write(TMP_A, a0)
    write(TMP_B, b2)
    rc, out = ssm("move", TMP_A, TMP_B, "lookupTurretOrderByName", "--dry-run")
    assert rc == 0 and re.search(r"uses static gTurretOrderTable \(SRC lines \d+-\d+\): SRC's _DATA\+0x009c, the original's "
                                 r"0x006cce7c\.\.0x006cce9c, in the data of game/code/turret _DATA", out), out
    print("move: a static table the function uses, with its address range in the original and whose data it is")

    # (c) DEST without SRC's includes: the headers it lacks, by what they declare; all of them when it does not compile
    lines = units._lines(read(TURRET))
    inc = [it for it in outline_json(TURRET) if it["kind"] == "include"][0]
    first = next(l for l in lines[inc["first"] - 1:inc["last"]] if l.startswith("#include"))
    write(TMP_A, a0)
    write(TMP_B, first + "\n")
    rc, out = ssm("move", TMP_A, TMP_B, "Turret::removeOwner")
    assert rc == 2 and "does not compile after the move" in out and "the include lines of SRC that DEST lacks" in out, out
    assert re.search(r"SRC has what DEST has not.*\n(    #include .*\n)*    #include <\w+\.h>\s+declares ", out), out
    assert "ssm data DEST --why" in out, out
    assert re.search(r"^  Error ", out, re.M) and "restored as they were: nothing written" in out, out
    assert read(TMP_A) == a0 and read(TMP_B) == first + "\n", "a move that does not compile left the files changed"
    print("move: the include lines DEST lacks, the ones that declare what the moved text uses first; the files restored")
    write(TMP_A, a0)
    write(TMP_B, b0)


def test_reorder():
    """SRC = DEST: out of address order and back, byte for byte; `outline --order` prints the command
    that does it; a function already in its place is left alone; a reorder that changes the pool's
    first-use order says so."""
    scratch_pair()
    a0 = read(TMP_A)
    rc, out = ssm("move", TMP_A, TMP_A, "Turret::removeOwner")
    assert rc == 0 and "already stands where address order puts it" in out and read(TMP_A) == a0, out
    rc, out = ssm("outline", TMP_A, "--order")                   # turret.cpp is in address order since the ordering round
    assert rc == 0 and "is in address order: nothing to move" in out, out
    rc, out = ssm("move", TMP_A, TMP_A, "Turret::removeOwner", "--after", "0x00444274")
    assert rc == 0 and "reorder 1 function within" in out and re.search(r"moved Turret::removeOwner\s+MATCH -> MATCH", out), out
    names = [it["functions"][0]["pretty"] for it in outline_json(TMP_A) if it["kind"] == "func"]
    assert names[names.index("Turret::shapeFlagsChanged") + 1] == "Turret::removeOwner", names
    rc, out = ssm("outline", TMP_A)
    assert re.search(r"\d+ functions? to move for address order: `bin/ssm outline \S+ --order`", out), out
    rc, out = ssm("outline", TMP_A, "--order")
    cmd = re.findall(r"^  (bin/ssm move \S+ \S+ 0x00448384 --after 0x[0-9a-f]{8})", out, re.M)
    assert rc == 0 and len(cmd) == 1 and "or all at once" in out, out
    rc, out = ssm(*cmd[0].split()[1:])
    assert rc == 0 and read(TMP_A) == a0, ("the reorder and back did not give the file back", out)
    print("move: reorder out of address order and back, by the command `outline --order` printed, byte for byte")
    # the pool's first use: a function with literals moved to the end
    rc, out = ssm("move", TMP_A, TMP_A, "Turret::processArguments", "--at-end")
    assert rc == 0 and re.search(r"the order of ssTestUnitsA.cpp's string pool changed from _DATA\+0x[0-9a-f]{4}.*\n"
                                 r"  before: .*\n  after: ", out), out
    print("move: a reorder that changes the string pool's first-use order prints the pool there, before and after")
    write(TMP_A, a0)


ENUM = ("\nenum { SS_TEST_ENUM_FIRST = 2, SS_TEST_ENUM_VALUE = 3 };\n\nint ssTestEnumUser()\n{\n   return SS_TEST_ENUM_VALUE;\n}\n")
NSDEF = ("\nnamespace ssTestNs {\n#define SS_TEST_DEFINE 7\n}\n\nint ssTestDefineUser()\n{\n   return SS_TEST_DEFINE;\n}\n")
CALLS = ("\nstatic int ssTestCallee( int x )\n{\n   return x + 1;\n}\n\n"
         "int ssTestCaller( int x )\n{\n   return ssTestCallee( x ) * 2;\n}\n")
SHAPEVIEW = os.path.join(GAME, "fearGuiShapeView.cpp")


def test_move_fixes():
    """The ordering round's move bugs: an enum value and a `#define` in a namespace (the "defined below"
    warning, `--with`); a callee left below its caller (warned; the move does not compile, so nothing is
    written); the next step of address order after a reorder; a function the original has past the unit's
    `_STCON0_`/`_STDES0_` (not proposed by `outline --order`, refused by a reorder, said what it is)."""
    scratch_pair()
    a0, b0 = read(TMP_A), read(TMP_B)
    # (a) an enum value used by a function moved above it: warned, and --with carries the enum
    write(TMP_A, a0 + ENUM)
    rc, out = ssm("move", TMP_A, TMP_A, "ssTestEnumUser", "--after", "Turret::removeOwner", "--dry-run")
    assert rc == 0 and re.search(r"uses enum value SS_TEST_ENUM_VALUE, defined at line \d+, below its new place: "
                                 r"--with SS_TEST_ENUM_VALUE", out), out
    rc, out = ssm("move", TMP_A, TMP_B, "ssTestEnumUser", "--with", "SS_TEST_ENUM_VALUE", "--dry-run")
    assert rc == 0 and "SRC defines no" not in out and re.search(r"^  with .*SS_TEST_ENUM_VALUE .*-> ssTestUnitsB", out, re.M), out
    print("move: an enum value is warned about below its user and carried by --with")
    # (b) a #define inside a namespace block: --with carries it
    write(TMP_A, a0 + NSDEF)
    write(TMP_B, b0)
    rc, out = ssm("move", TMP_A, TMP_B, "ssTestDefineUser", "--with", "SS_TEST_DEFINE")
    assert rc == 0 and "move it by hand" not in out and "does not compile" not in out, out
    b = read(TMP_B)
    assert b.index("#define SS_TEST_DEFINE 7") < b.index("int ssTestDefineUser()"), out
    print("move: --with carries a #define that sits in a namespace block")
    # (c) a callee left below its caller: warned before, and the move, which does not compile, writes nothing
    write(TMP_A, a0 + CALLS)
    a1 = read(TMP_A)
    rc, out = ssm("move", TMP_A, TMP_A, "ssTestCaller", "--after", "Turret::removeOwner", "--dry-run")
    assert rc == 0 and "ssTestCaller calls ssTestCallee, which is below it now and declared nowhere above it: " \
                       "add a declaration (`static int ssTestCallee( int x );`)" in out, out
    rc, out = ssm("move", TMP_A, TMP_A, "ssTestCaller", "--after", "Turret::removeOwner")
    assert rc == 2 and "does not compile after the move" in out and "Call to undefined function 'ssTestCallee'" in out, out
    assert "restored as it was: nothing written" in out and read(TMP_A) == a1, out
    rc, out = ssm("move", TMP_A, TMP_A, "ssTestCallee", "--after", "Turret::removeOwner", "--dry-run")
    assert rc == 0 and "calls ssTestCallee" not in out, out          # the callee up: nothing to declare
    print("move: a callee left below its caller is warned about; a move that does not compile restores the file")
    # (d) after a reorder, the next step of address order
    write(TMP_A, a0)
    rc, out = ssm("move", TMP_A, TMP_A, "Turret::removeOwner", "--after", "0x00444274")
    assert rc == 0 and re.search(r"address order: \d+ moves? left; next: bin/ssm move \S+ \S+ 0x00448384", out), out
    rc, out = ssm("outline", TMP_A, "--order")
    assert "the plan is for the file as it is now" in out, out
    write(TMP_A, a0)
    print("move: a reorder prints the next step of address order")
    # (e) a function the original has past _STCON0_/_STDES0_ (fearGuiShapeView's becomeFirstResponder)
    # Since a2a37c5a becomeFirstResponder is an inline in the class (a virtual segment), and no other
    # function of the tree lies past its unit's _STCON0_: the case is checked only while the file has it.
    v0 = read(SHAPEVIEW)
    if "GuiShapeView::becomeFirstResponder" not in v0:
        print("move: SKIPPED the function past _STCON0_: fearGuiShapeView.cpp no longer defines becomeFirstResponder")
        write(TMP_A, a0)
        write(TMP_B, b0)
        return
    write(TMP_A, v0)
    rc, out = ssm("outline", TMP_A, "--order")
    assert rc == 0 and "not by a move: SimGui::GuiShapeView::becomeFirstResponder (0x004efcfc" in out, out
    assert "lies past the unit's _STCON0_/_STDES0_ (0x004efa08)" in out and "0x004efcfc --after" not in out, out
    rc, out = ssm("move", TMP_A, TMP_A, "becomeFirstResponder", "--after", "read")
    assert rc == 2 and "lies past the unit's _STCON0_" in out and "nothing written" in out and read(TMP_A) == v0, out
    print("move: a function past the unit's _STCON0_ is not proposed by outline --order, and a reorder refuses it")
    write(TMP_A, a0)
    write(TMP_B, b0)


TVECTOR = os.path.join(cfg.src, "engine", "Core", "inc", "tVector.h")
ITRINSTANCE = os.path.join(cfg.src, "engine", "Interior", "inc", "itrinstance.h")
SIS = os.path.join(cfg.src, "engine", "common", "Sim", "Code", "simInteriorShape.cpp")
MAIN = os.path.join(GAME, "main.cpp")


def test_placement_line():
    """`tu` and `outline` say, with no link, which functions sit elsewhere inside the module than the
    original has them (ssm/place.py): simInteriorShape.cpp's Vector<ITRInstance::LightThread*> instances,
    made later in the unit than the original has them with Tribes' tVector.h (VectorPtr's begin/end the
    `#if 1` branch: the record is made at simInteriorShape.h's member, after itrrender.h's Vector<PointM>);
    with Starsiege's (`#else`: `Vector<T>::iterator VectorPtr<T>::begin()`) every item is at its place.  A
    file with none says nothing."""
    tv, tv_st = read(TVECTOR), os.stat(TVECTOR)
    assert "\n#if 0\ntemplate<class T> inline VectorPtr<T>::iterator VectorPtr<T>::begin()" in tv, \
        "tVector.h is not Starsiege's (#else branch of VectorPtr::begin/end) any more: update this test"
    rc, out = ssm("tu", SIS)
    assert rc == 0 and not re.search(r"^placement: \d+ items?", out, re.M), out
    try:
        write(TVECTOR, tv.replace("\n#if 0\ntemplate<class T> inline VectorPtr<T>::iterator",
                                  "\n#if 1\ntemplate<class T> inline VectorPtr<T>::iterator", 1))
        rc, out = ssm("tu", SIS)
        assert rc == 0 and re.search(r"^placement: 3 items not at their place inside the module in the linked image "
                                     r"\(vorder 3\); first: vorder Vector<ITRInstance::LightThread\*>::~Vector\(\)",
                                     out, re.M), out
        rc, out = ssm("outline", SIS, "--placement")
        assert rc == 0 and re.search(r"vorder\s+virt ours \+[0-9a-f]{5}\s+original \+[0-9a-f]{5}\s+150  "
                                     r"Vector<ITRInstance::LightThread\*>::resize\(int\): made at another point of the unit",
                                     out), out
    finally:
        put_back(TVECTOR, tv, tv_st)
    rc, out = ssm("tu", TURRET)
    assert rc == 0 and not re.search(r"^placement: \d+ items?", out, re.M), out
    print("placement: tu and outline name the functions out of their place inside the module, with no link "
          "(simInteriorShape's instances with Tribes' tVector.h; at their place with Starsiege's)")


def test_placement_taken():
    """A mention that does not complete a class template in a header (a typedef) makes every unit that includes it
    emit the class's instances, and the link lays them out in the first such unit in link order (998be1ca, reverted:
    main.cpp took simInteriorShape's three Vector<LightThread*> instances).  With no link, `tu` of the EARLIER unit
    says so (`taken`: it defines an instance the original lays out in a later module), and `tu` of the later one
    names the earlier units whose objects are stale (a header it reads changed since they were built), then, once
    main.cpp's is rebuilt, the earlier unit that defines it."""
    it = read(ITRINSTANCE)
    tv = read(TVECTOR)
    old = "   typedef Vector<PlaneEntry>    PlaneStack;\n"
    assert old in it, "itrinstance.h changed: update test_placement_taken"
    it_st, tv_st = os.stat(ITRINSTANCE), os.stat(TVECTOR)
    from ssm import bcc
    bcc.build(cfg, [MAIN])                    # main.cpp's cached object from the tree as it is
    try:
        # Tribes' tVector.h: LightThreadList's base no longer completes Vector<LightThread*> in every unit that
        # includes itrinstance.h, so the typedef alone names the class there (with Starsiege's it is completed and
        # the typedef makes no block)
        write(TVECTOR, tv.replace("\n#if 0\ntemplate<class T> inline VectorPtr<T>::iterator",
                                  "\n#if 1\ntemplate<class T> inline VectorPtr<T>::iterator", 1))
        write(ITRINSTANCE, it.replace(old, old + "   typedef Vector<LightThread*>  LightThreadVector;\n", 1))
        rc, out = ssm("tu", MAIN)
        assert rc == 0 and re.search(r"^placement: 3 items not at their place .*\(taken 3\); first: taken "
                                     r"Vector<ITRInstance::LightThread\*>::", out, re.M), out
        rc, out = ssm("outline", MAIN, "--placement")
        assert rc == 0 and re.search(r"taken\s+virt ours\s+-\s+original\s+-\s+150  Vector<ITRInstance::LightThread\*>"
                                     r"::resize\(int\): this unit defines it and is EARLIER in link order than "
                                     r"engine/common/Sim/Code/simInteriorShape.cpp", out), out
        rc, out = ssm("tu", SIS)
        assert rc == 0 and re.search(r"^placement: \d+ units? before this one in link order ha(s|ve) stale objects "
                                     r"\(.*game/code/main\.cpp", out, re.M), out
        from ssm import bcc
        r = bcc.build(cfg, [MAIN])            # main.cpp's object rebuilt in the cache (as `scan --quick` does)
        assert r[MAIN][0], r
        rc, out = ssm("tu", SIS)
        # the typedef makes the record early here too: no vorder (998be1ca's "the unit right"), but main.cpp takes them
        # (the other earlier units' objects stay stale against the edited tVector.h: the note may still name them)
        assert rc == 0 and re.search(r"^placement: 3 items .*\(taken 3\)", out, re.M), out
        rc, out = ssm("outline", SIS, "--placement")
        assert rc == 0 and re.search(r"taken\s+virt ours\s+-\s+original \+[0-9a-f]{5}\s+48  Vector<ITRInstance::"
                                     r"LightThread\*>::~Vector\(\): game/code/main\.cpp, EARLIER in link order, defines "
                                     r"it too", out), out
    finally:
        put_back(ITRINSTANCE, it, it_st)
        put_back(TVECTOR, tv, tv_st)
        from ssm import bcc
        bcc.build(cfg, [MAIN])                # its cached object as it was (the others were not touched)
    rc, out = ssm("tu", MAIN)
    assert rc == 0 and "taken" not in out, out
    print("placement: a header typedef that makes an earlier unit emit a later unit's instances is `taken`, seen "
          "from both units, with no link")


def unchanged(out, *moved):
    """The move compiled and left every verdict as it was: the moved functions MATCH -> MATCH, no other row."""
    assert "does not compile" not in out, out
    for name in moved:
        assert re.search(r"moved %s\s+MATCH -> MATCH" % re.escape(name), out), (name, out)
    assert not re.search(r"^  ssTestUnits\w\.cpp \S+ +\w+ -> ", out, re.M), out


def test_move_namespaces():
    """Out of a namespace block, into the middle of one, and back, by the command `outline --order`
    prints: namespace lines written around the moved function, the blocks merged again or dropped when
    the move leaves them back to back or empty; both files byte for byte after the round trips, and
    every verdict the same throughout."""
    write(TMP_A, read(INPUT))
    a0 = read(TMP_A)
    # out of `namespace InputConfig` to between two free functions, and back
    rc, out = ssm("move", TMP_A, TMP_A, "InputConfig::Plugin::parseFalloffType", "--after", "0x0040e19c")
    assert rc == 0 and "namespace lines around it: open namespace InputConfig, then close namespace InputConfig" in out, out
    unchanged(out, "InputConfig::Plugin::parseFalloffType")
    a = read(TMP_A)
    k = a.index("bool Plugin::parseFalloffType(")
    assert a.rindex("namespace InputConfig {", 0, k) > a.index("bool appendButtonEntry(") and \
        a.index("} // namespace InputConfig", k) < a.index("bool appendAxialEntry("), out
    a1 = a
    rc, out = ssm("outline", TMP_A, "--order")
    cmds = re.findall(r"^  bin/ssm (move \S+ \S+ 0x[0-9a-f]{8}.*?)\s+#", out, re.M)
    assert rc == 0 and cmds, out
    for c in cmds:
        rc, out = ssm(*c.split())
        assert rc == 0, out
        unchanged(out)
    rc, out = ssm("outline", TMP_A)
    assert rc == 0 and "(0 out of order)" in out, out
    print("move: out of a namespace block (lines written around it); the commands `outline --order` prints restore address order")
    write(TMP_A, a1)
    rc, out = ssm("move", TMP_A, TMP_A, "0x0040e134")
    assert rc == 0 and read(TMP_A) == a0, ("out of the namespace and back did not give the file back", out)
    unchanged(out, "InputConfig::Plugin::parseFalloffType")
    print("move: and back by address: the block it was put in emptied and dropped, the file byte for byte")

    # a free function into the middle of the block: closed and opened again around it; back: merged
    rc, out = ssm("move", TMP_A, TMP_A, "appendButtonEntry", "--after", "0x0040dcec")
    assert rc == 0 and "close namespace InputConfig, then open namespace InputConfig" in out, out
    unchanged(out, "appendButtonEntry")
    a = read(TMP_A)
    assert a.count("namespace InputConfig {") == 2 and a.index("} // namespace InputConfig") < a.index("bool appendButtonEntry("), out
    rc, out = ssm("move", TMP_A, TMP_A, "0x0040e19c")
    assert rc == 0 and read(TMP_A) == a0, ("into the namespace and back did not give the file back", out)
    unchanged(out, "appendButtonEntry")
    print("move: into the middle of a namespace block and back: the two blocks merged again")

    # the function of a block of its own: the emptied block goes, the function joins the first block
    # (its static constructor no longer follows the last function, so that one is LOST meanwhile);
    # back by address, it gets a block of its own again, and every verdict is as it was
    verdicts = lambda: [(f["va"], f["status"], f["name"]) for it in outline_json(TMP_A) for f in it["functions"]]
    v0 = verdicts()
    rc, out = ssm("move", TMP_A, TMP_A, "InputConfig::Plugin::printDefaultInputBindings", "--after", "0x0040e134")
    assert rc == 0 and "namespace lines around it" not in out and "does not compile" not in out, out
    a = read(TMP_A)
    assert a.count("namespace InputConfig") == 2 and a0.count("namespace InputConfig") == 4, a.count("namespace InputConfig")
    rc, out = ssm("move", TMP_A, TMP_A, "0x0040e310")
    assert rc == 0 and "namespace lines around it: open namespace InputConfig, then close namespace InputConfig" in out, out
    assert read(TMP_A).count("namespace InputConfig") == 4 and verdicts() == v0, out
    print("move: a namespace block the move leaves empty is dropped; back, a block of its own, every verdict as before")
    write(TMP_A, a0)

    # between files, from one namespace into another's block; DEST's own back-to-back empty blocks stay
    lines = units._lines(a0)
    keep = [it for it in outline_json(INPUT) if it["kind"] != "func"]
    b0 = "".join("".join(lines[it["first"] - 1:it["last"]]) for it in keep) + OTHER
    write(TMP_B, b0)
    # by address: after the last function, which ends a block of another namespace: after that block
    rc, out = ssm("move", TMP_A, TMP_B, "InputConfig::Plugin::init")
    assert rc == 0 and "namespace lines around it: open namespace InputConfig, then close namespace InputConfig" in out, out
    unchanged(out, "InputConfig::Plugin::init")
    b = read(TMP_B)
    assert b.index("}   // namespace ssTestOther") < b.index("namespace InputConfig {", b.index("ssTestOtherNext")), out
    rc, out = ssm("move", TMP_B, TMP_A, "InputConfig::Plugin::init")
    assert rc == 0 and read(TMP_A) == a0 and read(TMP_B) == b0, ("between files and back did not give the files back", out)
    unchanged(out, "InputConfig::Plugin::init")
    # into the middle of the other namespace's block: it is closed, and opened again after
    rc, out = ssm("move", TMP_A, TMP_B, "InputConfig::Plugin::init", "--after", "ssTestOtherValue")
    assert rc == 0 and "close namespace ssTestOther, open namespace InputConfig, then close namespace InputConfig, " \
                       "open namespace ssTestOther" in out, out
    unchanged(out, "InputConfig::Plugin::init")
    rc, out = ssm("move", TMP_B, TMP_A, "InputConfig::Plugin::init")
    assert rc == 0 and read(TMP_A) == a0 and read(TMP_B) == b0, ("between files and back did not give the files back", out)
    unchanged(out, "InputConfig::Plugin::init")
    print("move: from one namespace to after, and into the middle of, another's block in another file, and back, "
          "both files byte for byte")


INPUT = os.path.join(GAME, "ssInputConfig.cpp")
OTHER = ("\nnamespace ssTestOther {\n\nint ssTestOtherValue()\n{\n   return 1;\n}\n\n"
         "int ssTestOtherNext()\n{\n   return 2;\n}\n\n}   // namespace ssTestOther\n")


def test_move_real():
    """A matched function out of its unit's file and back, in place: GONE while it is away, MATCH
    and between its neighbours when it is back."""
    sq, ar = read(SQUAD), read(SPAWN)
    sq_st, ar_st = os.stat(SQUAD), os.stat(SPAWN)
    try:
        rc, out = ssm("move", SQUAD, SPAWN, "Vehicle::runSpawnHookIfAuthoritative", "--after", "Herc::packUpdate")
        assert "moved Vehicle::runSpawnHookIfAuthoritative" in out and "ssSquadCommand.cpp" in out, out
        rc, out = ssm("move", SPAWN, SQUAD, "Vehicle::runSpawnHookIfAuthoritative")
        assert rc == 0 and re.search(r"moved Vehicle::runSpawnHookIfAuthoritative\s+\S+ -> MATCH", out) and "GONE" not in out, out
        fn = [it for it in outline_json(SQUAD) if it["kind"] == "func"]
        k = [i for i, it in enumerate(fn) if it["functions"][0]["pretty"] == "Vehicle::runSpawnHookIfAuthoritative"][0]
        assert fn[k + 1]["functions"][0]["va"] > 0x004ad4e0 > fn[k - 1]["functions"][0]["va"], fn[k - 1:k + 2]
        assert not re.search(r"ssSquadCommand.cpp \S+ +MATCH -> ", out), out
        assert read(SQUAD) == sq and read(SPAWN) == ar, "the real round trip did not give the files back"
        print("move: a matched function out of ssSquadCommand.cpp and back, MATCH between its neighbours, files as they were")
    finally:
        put_back(SQUAD, sq, sq_st)
        put_back(SPAWN, ar, ar_st)


SHELL = os.path.join(GAME, "ssShellScreens.cpp")
SHELL_REG = "IMPLEMENT_PERSISTENT_TAG( ShellMusic, FOURCC( 'S', 'H', 'M', 'C' ) );\n"


def test_move_registration():
    """A getClass a registration macro emits moves with its macro line, after the statics that follow the
    function before it (ssShellScreens.cpp, 91b5bf70: before them _DATA shifts); `outline --order` prints
    the command and the file comes back byte for byte; `outline --placement --json` lists what is out of
    place."""
    text = read(SHELL)
    assert SHELL_REG in text, "ssShellScreens.cpp is not as this test knows it"
    moved = text.replace(SHELL_REG + "\n", "", 1).rstrip("\n") + "\n\n" + SHELL_REG
    write(TMP_A, moved)
    rc, out = ssm("outline", TMP_A, "--order")
    cmd = re.findall(r"^  (bin/ssm move \S+ \S+ 0x0055d498 --after 0x0055d3a8)", out, re.M)
    assert rc == 0 and len(cmd) == 1, out
    rc, out = ssm(*cmd[0].split()[1:])
    assert rc == 0 and read(TMP_A) == text, ("the registration macro did not go back to its place", out)
    rc, out = ssm("outline", TMP_A, "--placement", "--json")
    assert rc == 0 and json.loads(out)["placement"] == [], out
    print("move: a registration macro's getClass, by the command `outline --order` printed, after the statics; "
          "outline --placement --json")


def test_line_pins():
    """`#line N` pins: one in a branch the build skips is not read, a trailing comment is allowed."""
    from ssm import match
    text = ["a", "#if STARSIEGE_VERSION < 1004   // why", "x", "#line 3", "#endif", "b",
            "#line 40 // why", "c", "#ifdef FOO", "#line 90", "#endif", "d"]
    saved = match.DEFINES
    try:
        match.DEFINES = {}
        assert match._live_pins(text) == [(4, 3), (7, 40), (10, 90)], match._live_pins(text)
        match.DEFINES = {"STARSIEGE_VERSION": "1004"}
        assert match._live_pins(text) == [(7, 40), (10, 90)], match._live_pins(text)
    finally:
        match.DEFINES = saved
    print("ok  line pins")


def test_lane_claim():
    """Two runs in one scratch directory claim different lanes; a run alone, or after the other ended,
    gets lane 0; `SSM_LANE` set is taken as it is and claims nothing."""
    import tempfile
    child = ("import sys, types; from ssm import bcc; "
             "print(bcc.lane(types.SimpleNamespace(work=sys.argv[1])), bcc.lane(), bcc.lane_prefix(3), flush=True); "
             "sys.stdin.read()")
    env = dict(os.environ, PYTHONPATH=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    env.pop("SSM_LANE", None)

    def start(work, e=env):
        p = subprocess.Popen([sys.executable, "-c", child, work], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.DEVNULL, env=e, text=True)
        return p, p.stdout.readline().split()

    with tempfile.TemporaryDirectory() as work:
        a, la = start(work)
        b, lb = start(work)
        c, lc = start(work, dict(env, SSM_LANE="7"))
        assert la == ["0", "0", "3"], la
        assert lb == ["60", "60", str(100 + 40 * 60 + 3)], lb
        assert lc == ["7", "7", str(100 + 40 * 7 + 3)], lc
        for p in (a, b, c):
            p.communicate("")
        d, ld = start(work)
        d.communicate("")
        assert ld == ["0", "0", "3"], ld
    print("ok  lane claim")


if __name__ == "__main__":
    try:
        test_line_pins()
        test_lane_claim()
        test_cover_every_file()
        test_extents()
        test_series_bytes()
        test_outline_matches_tu()
        test_map()
        test_emitted()
        test_destructors()
        test_move_scratch()
        test_move_carry()
        test_reorder()
        test_move_registration()
        test_move_fixes()
        test_placement_line()
        test_placement_taken()
        test_move_namespaces()
        test_move_real()
    finally:
        for p in (TMP_A, TMP_B):
            if os.path.exists(p):
                os.unlink(p)
    print("all passed")
