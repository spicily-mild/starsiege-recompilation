"""Tests for `ssm live` (ssm/live.py) and `ssm try --live`.

    PYTHONPATH=. python3 scripts/test_live.py

About a minute.  It writes nothing under src/: variants are compiled from copies in scratch.
The known function is registerOrReplaceEntry (ssMountableTypes.cpp, MATCH at 0x0041a52c), whose
allocation lessons/registers.md, "The allocator", records: i EDX, e EBX, entry ESI, key EAX, the
array base @temp7 in ECX, manager in its stack slot.
"""
import os
import re
import subprocess

from ssm import live, units
from ssm.config import Config

cfg = Config()
ROOT = cfg.root
FILE = os.path.join(cfg.src, "game", "code", "ssMountableTypes.cpp")
NAME = "registerOrReplaceEntry"
MENTION = "         (void) manager;\n"
# The cases below read registerOrReplaceEntry as it matched, with its `(void) manager;` stand-in (removed from src/ by
# a6fec27: the function is DIFF there now): a copy of the file with the mention put back where the OPEN line says it
# stood, compiled through `live --with` / `try --text` (FIXED).  Each case still proves what it did.
STOOD = re.compile(r"^ *// OPEN \(stand-in removed[^\n]*\n", re.M)
FIXED = os.path.join(cfg.work, "test_live_fixture", "ssMountableTypes.cpp")


def fixture():
    with open(FILE, newline="", encoding="latin-1") as f:
        text = f.read()
    if MENTION not in text:
        assert len(STOOD.findall(text)) == 1, "the stand-in's OPEN line is gone from %s: rewrite the fixture" % FILE
        text = STOOD.sub(MENTION, text)
    os.makedirs(os.path.dirname(FIXED), exist_ok=True)
    with open(FIXED, "w", newline="", encoding="latin-1") as f:
        f.write(text)
    return ["--with", FIXED]


def ssm(*args):
    r = subprocess.run([os.path.join(ROOT, "bin", "ssm")] + list(args), cwd=ROOT, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def read(p):
    with open(p, newline="", encoding="latin-1") as f:
        return f.read()


def occupants(out):
    """{statement's ?live label: {register: occupant}} from a listing."""
    got = {}
    for m in re.finditer(r"^\s+(\?live\d+@\d+): ; (.*)$", out, re.M):
        got[m.group(1)] = dict(p.split(" = ") for p in m.group(2).split(", ") if " = " in p)
    return got


def table(out):
    """{candidate: (kind, uses, got)} from the weights table."""
    rows = {}
    head = out.index(live.HEAD)
    for line in out[head:].split("\n")[4:]:
        m = re.match(r"\s+(\S+)\s+(param|local|temp|array|object|other)\s+(\S+)\s+(\S+)  (.{7}) (.*?)\s{2,}", line)
        if not m:
            break
        rows[m.group(1)] = (m.group(2), m.group(3), m.group(6).strip())
    return rows


def test_registers():
    """The listing of a known function names its register variables, their weights and the slot."""
    code, out = ssm("live", FILE, NAME, *fixture())
    assert code == 0, out
    assert out.count(live.HEAD) == 1, out
    occ = occupants(out)
    loop = [r for r in occ.values() if r.get("EBX") == "e"]
    assert loop and all(r.get("EDX") == "i" and r.get("ESI") == "entry" and r.get("ECX") == "@temp7" for r in loop), occ
    rows = table(out)
    # bcc32's rule (reference/BCC32-ALLOCATOR.md): 1 + 4 + 4 + 4 + 1.00 (the store, in an if after the loop's folded
    # `if( c ) continue;`: "Which ifs are halved"); the compiler's own table says 14 too (15 before the fold)
    assert rows["i"] == ("local", "14.00", "EDX"), rows["i"]
    assert rows["e"] == ("local", "10.00", "EBX"), rows["e"]         # 4 + 4 + 2.00 after the folded continue: the table's
    assert rows["entry"][0] == "param" and rows["entry"][2] == "ESI", rows["entry"]
    assert rows["manager"][2] == "slot +0", rows["manager"]
    assert rows["@temp7"][0] == "temp", rows
    assert re.search(r"^\s+entry\s+param\s+[\d.]+\s+[\d.]+\s+EDX\s", out, re.M), out    # arrival register
    assert re.search(r"^   slot: manager$", out, re.M), out
    print("registers: i EDX, e EBX, entry ESI (arrives EDX), @temp7 ECX, manager in its slot; i weighs 14.00")


def test_sub():
    """--sub changes the listing and leaves the source untouched."""
    before = read(FILE)
    code, out = ssm("live", FILE, NAME, *fixture(), "--sub", MENTION, "")
    assert code == 0, out
    assert read(FILE) == before
    assert out.startswith("variant: "), out
    occ = occupants(out)
    loop = [r for r in occ.values() if "e" in r.values()]
    # without the mention, e takes ECX and the shared array base EBX (the table in lessons/registers.md)
    assert loop and all(r.get("ECX") == "e" and r.get("EBX") == "@temp7" for r in loop), occ
    assert "slot: manager" not in out, out
    # the same through a variants file and --pick, and through try --live
    vfile = os.path.join(cfg.work, "test_live_variants.txt")
    with open(vfile, "w") as f:
        f.write("== drop\n<<<<\n%s\n====\n\n>>>>\n" % MENTION.rstrip("\n"))
    code, out2 = ssm("live", FILE, NAME, *fixture(), "--variants", vfile, "--pick", "drop")
    assert code == 0 and occupants(out2) == occ, out2
    fixture()
    code, out3 = ssm("try", FILE, NAME, "--text", FIXED, "--sub", MENTION, "", "--live", "1")
    assert code == 0 and "as `ssm live` lists it" in out3 and occupants(out3) == occ, out3
    assert read(FILE) == before
    os.unlink(vfile)
    print("sub: --sub, --variants --pick and try --live give the variant's allocation (e ECX); the file is unchanged")


TWINS = r'''
Int32 probeSubTwin( Int32 a )
{
   Int32 s = 0;
   if( a > 1 )
      s += 2;
   if( a > 1 )
      s += 3;
   return s;
}

Int32 probeSubTwice( Int32 a )
{
   Int32 s = 0;
   if( a > 1 )
      s += 2;
   if( a > 1 )
      s += 3;
   return s;
}
'''


def test_sub_multiline():
    """A multi-line OLD whose first line occurs twice in the function and whose whole text occurs in another function
    too: `live` and `alloc` (live.variant_text) find it in the function's lines as `ssm try` does (cli.function_span)."""
    import argparse
    from ssm import cli, trial
    alt = os.path.join(cfg.work, "test_live_twins.cpp")
    with open(alt, "w") as f:
        f.write(read(FILE) + TWINS)
    old, new = "   if( a > 1 )\n      s += 3;", "   if( a > 2 )\n      s += 3;"
    a = argparse.Namespace(sub=[(old, new)], variants=None, pick=None, with_=alt, within=None, what="probeSubTwice")
    body, label = live.variant_text(cfg, a, FILE)
    twin, twice = body.split("Int32 probeSubTwice")
    assert twin.endswith(TWINS.split("Int32 probeSubTwice")[0]) and "if( a > 2 )" in twice and twice.count("if( a > 1 )") == 1, body[-400:]
    text = read(alt)
    span, name, why = cli.function_span(cfg, FILE, text, "probeSubTwice")
    got, why2 = trial.apply(text, [(old, new)], span)
    assert got == body, (span, why, why2)
    # the whole text is counted, and the message says so
    _, why3 = trial.apply(text, [(old, new)])
    assert why3.startswith("'if( a > 1 )' (the whole 2-line text) occurs 2 times in the file"), why3
    os.unlink(alt)
    print("sub: a multi-line OLD found in the function's lines as `ssm try` finds them (lines %d-%d)" % span)


def test_loop_weight():
    """The weights table counts as bcc32 does (reference/BCC32-ALLOCATOR.md): 256 a use at the top, x4 per
    loop level (a for's initialiser outside, its condition and step inside), w/2+1 in an arm of an if,
    a ?: or the right side of && and ||; a parameter's declaration is no use."""
    text = ["int f( int n, int *p )",
            "{",
            "   int s = 0;",
            "   for( int i = 0; i < n; i++ )",
            "   {",
            "      s += p[ i ];",
            "      for( int j = 0; j < 2; j++ )",
            "         s += j;",
            "   }",
            "   while( n )",
            "      n--;",
            "   do { s++; } while( s < 9 );",
            "   return s;",
            "}"]
    toks = live.tokens(text)
    body, level, weight = live.block_weights(toks)
    assert live.param_names(toks, body) == ["n", "p"], live.param_names(toks, body)

    def ws(name):
        return [weight[k] // 256 for k in live.mentions(toks, name) if k >= body]
    assert ws("i") == [1, 4, 4, 4], ws("i")
    assert ws("j") == [4, 16, 16, 16], ws("j")
    assert ws("s") == [1, 4, 16, 1, 1, 1], ws("s")          # a do body at the weight around it (jB1)
    assert ws("n") == [4, 4, 4], ws("n")
    assert ws("p") == [4], ws("p")
    text = ["int g( int a, int b )",
            "{",
            "   if( a )",
            "      b++;",
            "   else",
            "      b--;",
            "   for( ;; )",
            "      if( b )",
            "         a++;",
            "   return a && b ? a : b;",
            "}"]
    toks = live.tokens(text)
    body, level, weight = live.block_weights(toks)
    got = {v: [weight[k] for k in live.mentions(toks, v) if k >= body] for v in ("a", "b")}
    # the if's own statement is halved; its else, a ?:'s arms and the right of && are not (measured under the
    # debugger, reference/BCC32-ALLOCATOR.md "Counting")
    assert got["b"] == [129, 256, 1024, 256, 256], got
    assert got["a"] == [256, 513, 256, 256], got
    live.ELSE_HALVED = live.EXPR_ARMS_HALVED = True
    try:
        body, level, weight = live.block_weights(toks)
        old = {v: [weight[k] for k in live.mentions(toks, v) if k >= body] for v in ("a", "b")}
    finally:
        live.ELSE_HALVED = live.EXPR_ARMS_HALVED = False
    assert old["b"] == [129, 129, 1024, 129, 129] and old["a"] == [256, 513, 256, 129], old
    # a switch's arms: w/k + 1 for k arms, one more without a default; its labels and what follows it at w
    text = ["int h( int *p, int n, int k, int m )",
            "{",
            "   while( n-- )",
            "   {",
            "      switch( p[ n ] )",
            "      {",
            "         case 5:",
            "            if( p[ n - 1 ] == k )",
            "               continue;",
            "         case 1:",
            "         case 2:",
            "            g( m );",
            "            break;",
            "         default:",
            "            continue;",
            "      }",
            "      switch( m ) { case 1: g( k ); break; }",
            "      g( m );",
            "   }",
            "   return 0;",
            "}"]
    toks = live.tokens(text)
    body, level, weight = live.block_weights(toks)
    got = {v: [weight[k] for k in live.mentions(toks, v) if k >= body] for v in ("k", "m")}
    assert got["k"] == [342, 513] and got["m"] == [342, 1024, 1024], got
    print("weights: 1 a use, 4 in a loop, 16 in two, w/2+1 in an if's statement; its else, a ?: arm and the right "
          "of && at the weight around them; w/k+1 in a switch's k arms")


def test_nested_if():
    """A plain if whose statement holds an if/else or a switch (not inside a loop of it) is not halved, unless the
    statement ends in break/continue (reference/BCC32-ALLOCATOR.md, "Weights in large `switch` arms"); the old rule
    behind live.IF_NESTED_FULL = False; each token's chain of steps in words; ties keep creation order."""
    def ws(src, names):
        toks = live.tokens(src.split("\n"))
        why = [()] * len(toks)
        body, level, weight = live.block_weights(toks, why)
        return {v: [weight[k] for k in live.mentions(toks, v) if k >= body] for v in names}, toks, why
    full = "void f( int a, int b, int x, int y, int z )\n{\n   if( a ) { h( z ); if( b ) h( x ); else h( y ); }\n}"
    got, toks, why = ws(full, "xyz")
    assert got == {"z": [256], "x": [129], "y": [256]}, got
    k = live.mentions(toks, "x")[-1]
    assert live.chain_words(why[k]) == "if not folded (a label in it): not halved, if /2+1", live.chain_words(why[k])
    sw = "void f( int a, int b, int z )\n{\n   if( a ) { h( z ); switch( b ) { case 1: h( z ); break; } }\n}"
    assert ws(sw, "z")[0] == {"z": [256, 129]}, ws(sw, "z")[0]
    brk = "void f( int a, int b, int x, int y, int z )\n{\n   for( ;; ) {\n   if( a ) { h( z ); if( b ) h( x ); else h( y ); break; }\n   }\n}"
    assert ws(brk, "z")[0] == {"z": [513]}, ws(brk, "z")[0]
    inloop = "void f( int a, int b, int x, int y, int z )\n{\n   if( a ) { h( z ); for( ;; ) { if( b ) h( x ); else h( y ); } }\n}"
    assert ws(inloop, "z")[0] == {"z": [129]}, ws(inloop, "z")[0]
    plain = "void f( int a, int b, int z )\n{\n   if( a ) { h( z ); if( b ) h( z ); }\n}"
    assert ws(plain, "z")[0] == {"z": [129, 65]}, ws(plain, "z")[0]
    live.IF_NESTED_FULL = live.FOLD = False
    try:
        assert ws(full, "z")[0] == {"z": [129]}
    finally:
        live.IF_NESTED_FULL = live.FOLD = True
    sw2 = "void f( int b, int z )\n{\n   switch( b ) { case 1: for( ;; ) h( z ); break; case 2: break; }\n}"
    got, toks, why = ws(sw2, "z")
    assert live.chain_words(why[live.mentions(toks, "z")[-1]]) == "case arm of 3 /3+1, loop x4", why
    print("nested if: a plain if holding an if/else or a switch is not halved (unless it ends in break/continue, "
          "or the if/else is in a loop of it); chains in words")


# The block weight of each use, read out of bcc32 at 0x40de98 (`reference/alloc/probes-2026-12-02/probe.py jumpN.cpp
# --uses`, 2026-12-03): every probe function's x, y, z, w mentions after their definitions, in code order.
FOLD_MEASURED = {
    "jA1": {"x": [513]}, "jA2": {"x": [1024]}, "jA3": {"x": [1024]}, "jA4": {"x": [256]}, "jA4b": {"x": [256]},
    "jA5": {"x": [1024]}, "jA5b": {"x": [1024]}, "jA6": {"x": [1024]}, "jA7": {"y": [513], "x": [1024]},
    "jA8": {"y": [513], "x": [513]}, "jA9": {"y": [342], "z": [342], "x": [1024]}, "jA10": {"x": [2049], "y": [1024]},
    "jA11": {"x": [2052]}, "jA12": {"x": [513], "y": [513]}, "jA13": {"x": [513], "y": [1024]},
    "jA14": {"x": [513], "y": [1024]}, "jA15": {"x": [1024]}, "jA16": {"x": [1024]}, "jA17": {"x": [129]},
    "jA18": {"x": [513]}, "jA19": {"x": [256]}, "jA20": {"y": [256], "x": [256]}, "jA21": {"y": [1024], "x": [1024]},
    "jA22": {"y": [1024], "x": [1024]},
    "jB1": {"x": [256]}, "jB2": {"x": [1024]}, "jB3": {"x": [1024]}, "jB4": {"x": [1024], "y": [513], "z": [1024]},
    "jB5": {"x": [1024], "z": [1024]}, "jB6": {"x": [513], "y": [257], "z": [513]}, "jB7": {"x": [1024], "z": [1024]},
    "jB8": {"x": [129]}, "jB9": {"x": [129]}, "jB10": {"x": [1024]}, "jB11": {"x": [513]}, "jB12": {"x": [1024]},
    "jB13": {"z": [256], "x": [129], "y": [256], "w": [256]}, "jB14": {"z": [513], "x": [257]}, "jB15": {"x": [513]},
    "jB16": {"x": [513]}, "jB17": {"x": [513]},
    "jC1": {"x": [513]}, "jC2": {"x": [513]}, "jC3": {"x": [513]}, "jC4": {"x": [1024], "z": [1024]},
    "jC5": {"x": [1024], "z": [1024]}, "jC6": {"x": [513], "z": [513]}, "jC7": {"x": [513]},
    "jC8": {"z": [1024], "x": [513], "w": [1024]}, "jC9": {"z": [513]}, "jC10": {"z": [256], "y": [256]},
    "jC11": {"z": [256], "y": [256]}, "jC12": {"z": [129], "y": [256]}, "jC13": {"z": [129], "y": [129], "x": [256]},
    "jC14": {"y": [1024], "x": [513]}, "jC15": {"x": [513]}, "jC16": {"x": [513]}, "jC17": {"x": [1024], "z": [1024]},
    "jC18": {"x": [129]}, "jC19": {"x": [256]}, "jC20": {"z": [256]},
    "jD1": {"x": [86], "y": [86], "z": [86]}, "jD2": {"x": [86], "y": [86], "z": [86]},
    "jD3": {"x": [65], "y": [65], "z": [65]}, "jD4": {"x": [44], "y": [86]}, "jD5": {"x": [342], "y": [342]},
    "jD6": {"x": [1024]},
    "jE1": {"x": [257]}, "jE2": {"x": [257]}, "jE3": {"z": [513], "x": [257]}, "jE4": {"z": [513], "x": [257]},
    "jE5": {"z": [1024], "x": [513]}, "jE6": {"z": [513], "x": [257]},
    "jF1": {"z": [257]}, "jF2": {"z": [65]}, "jF3": {"z": [513], "x": [257]}, "jF4": {"y": [129], "z": [129], "x": [65]},
    "jF5": {"y": [129], "z": [65]}, "jF6": {"y": [513], "z": [513], "x": [257]},
}
# a do loop's body is not multiplied by 4 in bcc32 (jB1, jA17): the model says so since 2026-12-03 (live.DO_FLAT)
FOLD_KNOWN = set()


def fold_model(line):
    toks = live.tokens([line])
    body, level, weight = live.block_weights(toks)
    got = {}
    for v in "xyzw":
        ks = [k for k in live.mentions(toks, v) if k > body and not (toks[k + 1] == "=" and toks[k - 1] in ("int", ","))]
        got[v] = [weight[k] for k in ks]
    return got


def test_fold():
    """bcc32 halves an if's statement only when the lowered if folds (0x407854: no label between the jump and its
    target), and the statements after `if( c ) continue;` in a for/do body when they leave no label
    (reference/BCC32-ALLOCATOR.md, "Which ifs are halved: the fold"): the model against the measured probes, and
    playingAnimationsChanged's loop in its three forms."""
    d = os.path.join(ROOT, "reference", "alloc", "probes-2026-12-02")
    seen, bad = set(), []
    for f in ("jump1.cpp", "jump2.cpp", "jump3.cpp", "jump4.cpp", "jump5.cpp", "jump6.cpp"):
        for line in open(os.path.join(d, f)):
            m = re.match(r"(?:void|int) (\w+)\(", line)
            if not m or m.group(1) not in FOLD_MEASURED:
                continue
            name = m.group(1)
            seen.add(name)
            got = fold_model(line)
            for v, want in FOLD_MEASURED[name].items():
                if (got[v] != want) != (name in FOLD_KNOWN):
                    bad.append((name, v, want, got[v]))
    assert seen == set(FOLD_MEASURED), set(FOLD_MEASURED) - seen
    assert not bad, bad
    # playingAnimationsChanged (0x004525b0): `playing` after the test, as the compiler's table weighs it
    loop = ("void f( const UInt8 old ) { UInt8 changed = get() ^ old; if( !changed ) return; %s "
            "for( Int32 i = 0; i < n(); ++i ) { const UInt8 w = ( ( 1 << i ) & changed ) != 0; %s } set(); }")
    rest = "playing = ( ( 1 << i ) & get() ) != 0; if( playing == true ) { m( i ); }"

    def playing(top, body):
        toks = live.tokens([loop % (top, body)])
        b, level, weight = live.block_weights(toks)
        return sum(weight[k] for k in live.mentions(toks, "playing") if k > b)
    assert playing("UInt8 playing = false;", "if( w != true ) continue; else { %s }" % rest) == 256 + 2 * 1024
    assert playing("UInt8 playing = false;", "if( w != true ) continue; %s" % rest) == 256 + 2 * 513
    assert playing("", "if( w == true ) { UInt8 %s }" % rest) == 2 * 513
    old = live.FOLD
    live.FOLD = False
    try:
        assert playing("UInt8 playing = false;", "if( w != true ) continue; %s" % rest) == 256 + 2 * 1024
    finally:
        live.FOLD = old
    print("fold: %d probe functions as measured (the do loops' bodies x1 included); playingAnimationsChanged's three forms"
          % len(seen))


def test_model_2026_12_03():
    """Three corrections to the model (2026-12-03), offline: the listing's cut lines read as the source's
    (live.untruncate), a declaration without an initialiser counts nothing (live.bare_declarator), a do body at the
    weight around it (live.DO_FLAT); and HudMtrRadar::onRender's four entries the compiler's table weighs target 7.52,
    teamColor 2.34, distance 3.00, azimuth 4.01 (the model said 5.54, 4.03, 1.51, 2.52: the cut `getString( manager,
    .. ? IDSTR_RADAR_ACTI` line left a parenthesis open, `if( target )` folded and its switches lost their arms)."""
    src = ["void f( int a )", "{", "   if( a ) g( x, b ? IDSTR_RADAR_ACTIVE : IDSTR_RADAR_PASSIVE );   // a comment", "}"]
    cut = ["void f( int a )", "{", "   if( a ) g( x, b ? IDSTR_RADAR_ACT", "}"]
    assert live.untruncate(cut, src) == src[:2] + [src[2]] + src[3:], live.untruncate(cut, src)
    old = live.UNTRUNCATE
    live.UNTRUNCATE = False
    try:
        assert live.untruncate(cut, src) == cut
    finally:
        live.UNTRUNCATE = old
    for text, name, want in (("{ Int32 team; team = 1; }", "team", True), ("{ float c; c = 1; }", "c", True),
                             ("{ unsigned int u; }", "u", True), ("{ T *a, *b; a = 0; }", "b", True),
                             ("{ T *a, *b; a = 0; }", "a", True), ("{ y = *x; }", "x", False), ("{ return x; }", "x", False),
                             ("{ f( a, x ); }", "x", False), ("{ Int32 x = 0; }", "x", False), ("{ a = b, x; }", "x", False)):
        toks = live.tokens([text])
        k = live.mentions(toks, name)[0]
        assert live.bare_declarator(toks, k) == want, (text, name)
    toks = live.tokens(["void f( int n, int x ) { do { h( x ); } while( n-- ); for( ;; ) { h( x ); } }"])
    b, level, weight = live.block_weights(toks)
    assert [weight[k] for k in live.mentions(toks, "x") if k > b] == [256, 1024], [weight[k] for k in live.mentions(toks, "x")]
    # the text the four weights were measured on: onRender before it matched (feeb119e changed its body)
    import subprocess
    old = subprocess.run(["git", "show", "feeb119e^:src/engine/SimGui/code/ssHudMtrRadar.cpp"], cwd=ROOT,
                         capture_output=True, text=True)
    if old.returncode != 0:
        print("model 2026-12-03: no git history (skipped)")
        return
    lines = old.stdout.split("\n")
    it = [i for i in units.items("\n".join(lines)) if i.kind == "func" and (i.name or "").endswith("HudMtrRadar::onRender")]
    if not it:
        print("model 2026-12-03: onRender not found (skipped)")
        return
    fl = lines[it[0].core[0] - 1:it[0].core[1]]
    # the listing cuts lines at its width: the model reads them back from the source
    listing_like = [l[:130] for l in fl]
    toks = live.tokens(live.untruncate(listing_like, lines, it[0].core[0] - 5))
    b, level, weight = live.block_weights(toks)
    got = {}
    for nm in ("target", "teamColor", "distance", "azimuth"):
        ks = [k for k in live.mentions(toks, nm) if k > b and not live.bare_declarator(toks, k)]
        got[nm] = live.fmt_uses(sum(weight[k] for k in ks))
    assert got == {"target": "7.52", "teamColor": "2.34", "distance": "3", "azimuth": "4.01"}, got
    print("model 2026-12-03: cut lines read back, bare declarations count nothing, do bodies x1; onRender's four entries "
          "as the compiler's table weighs them (%s)" % got)


def test_induction():
    """The induction pointers (reference/BCC32-ALLOCATOR.md, "Loop strength reduction"; `live.induction`, used
    by the model when live.INDUCTION is on): `a[ i ]` in a for/while loop is no use of a or i; one pointer per
    base, counted 1 + 4 x accesses (the measured probes: one access pointer 10, i 9; `g2( p[ i ], i )` i 13;
    three fields 26); never in a do loop, for `&a[ i ]`, or `o->ptr[ i ]` with a call in the loop."""
    def run(src):
        toks = live.tokens([src])
        body, level, weight = live.block_weights(toks)
        drop, ptrs = live.induction(toks, body, weight, lambda v: v in ("p", "i", "n", "o", "s"))
        iw = sum(weight[k] for k in live.mentions(toks, "i") if k >= body and k not in drop) // 256
        return iw, [(nm, 2 * sum(ws) // 256) for nm, ws in ptrs]
    assert run("void f( Int32 *p, Int32 n ) { for( Int32 i = 0; i < n; i++ ) g( p[ i ] ); }") == \
        (9, [("<ptr p[ i ]>", 10)])
    assert run("void f( Int32 *p, Int32 n ) { for( Int32 i = 0; i < n; i++ ) g2( p[ i ], i ); }") == \
        (13, [("<ptr p[ i ]>", 10)])
    assert run("void f( Pt *p, Int32 n ) { for( Int32 i = 0; i < n; i++ ) { g( p[ i ].x ); g( p[ i ].y ); "
               "g( p[ i + 1 ].z ); } }") == (9, [("<ptr p[ i ]>", 26)])
    assert run("void f( Int32 *p, Int32 n ) { Int32 i = 0; while( i < n ) { g( p[ i ] ); i++; } }")[1] == \
        [("<ptr p[ i ]>", 10)]
    for src in ("void f( Int32 *p, Int32 n ) { Int32 i = 0; do { g( p[ i ] ); i++; } while( i < n ); }",
                "void f( Int32 *p, Int32 n ) { for( Int32 i = 0; i < n; i++ ) g( &p[ i ] ); }",
                "void f( Obj *o, Int32 n ) { for( Int32 i = 0; i < n; i++ ) g( o->ptr[ i ] ); }"):
        assert run(src)[1] == [], src
    assert run("void f( Obj *o, Int32 n ) { Int32 s = 0; for( Int32 i = 0; i < n; i++ ) s += o->ptr[ i ]; }")[1] == \
        [("<ptr o -> ptr[ i ]>", 10)]
    print("induction: a[ i ] in a for/while is a pointer of its own (1 + 4 a, doubled); not in a do, &a[ i ], or "
          "o->ptr[ i ] past a call")


def test_slot_records():
    """The variable records: a stack home, an arrival register, an aggregate that is no candidate."""
    code, out = ssm("live", os.path.join(cfg.src, "game", "code", "ssShippedCSDelegate.cpp"), "ESCSDelegate::simConnect")
    assert code == 0, out
    rows = table(out)
    assert rows["buf"][0] == "array" and rows["bstream"][0] == "object", rows
    # a register parameter's register (transportAddress had ESI until simConnect's source changed; it is homed now)
    assert rows["this"][0] == "param" and rows["this"][2] in ("EAX", "EDX", "ECX", "EBX", "ESI", "EDI", "EBP"), rows
    assert re.search(r"^   slot: .*\bbuf\b", out, re.M) is None, out              # aggregates are not listed as slots
    print("records: arrays and objects are not candidates and not slot lines; a parameter's register")


def test_against():
    """--against on a matched function: every occupant has the original's register, none differs."""
    code, out = ssm("live", FILE, NAME, *fixture(), "--against")
    assert code == 0, out
    assert "against the original: MATCH at 0x0041a52c, 42 of 42 instructions paired" in out, out
    lines = [l for l in out.split("\n") if l.startswith("   original: ")]
    assert lines and not any("[ours" in l for l in lines), lines
    assert "   original: EDX = i, EBX = e, ESI = entry, EAX = key, ECX = @temp7" in lines, lines
    # the variant without the mention swaps e and the array base: the swap shows on both
    code, out = ssm("live", FILE, NAME, *fixture(), "--against", "--sub", MENTION, "")
    assert code == 0 and "against the original: DIFF at 0x0041a52c" in out, out
    assert "EBX = e [ours ECX]" in out and "ECX = @temp7 [ours EBX]" in out, out
    print("against: a MATCH function's occupants are the original's; a variant's swap shows as [ours ...]")


def test_inside():
    """A value born and dead within one statement (an inline's argument, the last statement's
    included) is in no occupant list; the `inside:` line names the callee-saved register it took."""
    alt = os.path.join(cfg.work, "test_live_toy.cpp")
    with open(alt, "w") as f:
        f.write(read(FILE) + "\nstruct ToyBox { int a, b; int mix( int x, int y ) { int t = x * a; t += y * b; "
                "return t ^ ( x + y ); } };\nextern ToyBox gToy;\nextern int toySink( int );\n"
                "int toyLast( int p, int q )\n{\n   int r = gToy.mix( p + 1, q * 3 );\n   toySink( r );\n"
                "   return gToy.mix( p * 2, q + 5 );\n}\n")
    try:
        code, out = ssm("live", FILE, "toyLast", "--with", alt)
    finally:
        os.unlink(alt)
    assert code == 0, out
    assert "@temp" not in out, out                       # the listing has no name for them
    assert out.count("   inside: EBX") == 2, out           # the first statement and the last
    print("inside: an inline's argument temporaries, last statement too, show as the register they took")


def test_combine_blocks():
    """--combine takes at most one alternative of each `==` block: two of one block replace the same
    text, so together they cannot apply ("occurs 0 times")."""
    from ssm import trial
    vfile = os.path.join(cfg.work, "test_live_combine.txt")
    with open(vfile, "w") as f:
        f.write("== one\n<<<<\nA\n====\nB\n||||\nC\n>>>>\n== two\n<<<<\nX\n====\nY\n>>>>\n")
    try:
        variants, groups = [], []
        for n, (name, subs) in enumerate(trial.read_variants(vfile)):
            got = trial.expand(name, subs)
            variants += got
            groups += [n] * len(got)
    finally:
        os.unlink(vfile)
    assert [v[0] for v in variants] == ["one a", "one b", "two"], variants
    got = trial.combos(variants, groups)
    assert [c[0] for c in got] == ["one a + two", "one b + two"], got
    for _, subs in got:
        body, why = trial.apply("A\nX\n", subs)
        assert body is not None, why
    assert len(trial.combos(variants)) == 4                 # ungrouped: every pair and the triple, as before
    print("combine: one alternative per block, combined across blocks only")


def test_names():
    """A file-static function is found in the object under its plain name; a name several procs
    share takes none of them and lists them with their addresses; a signature or an address (of a
    function that does not match too) picks one."""
    code, out = ssm("live", os.path.join(cfg.src, "engine", "SimGui", "code", "ssGuiIRCServerFancyList.cpp"),
                    "ssIrcCompareEntries", "--against")
    assert code == 0 and re.search(r"against the original: (DIFF|MATCH) at 0x004c4d2c", out), out
    wait = os.path.join(cfg.src, "game", "code", "ssWaitRoomDelegate.cpp")
    code, out = ssm("live", wait, "WaitRoomDelegate::load")
    assert code == 2 and "2 functions match" in out, out
    assert "0x0053f410  SimGui::WaitRoomDelegate::load()" in out and "0x005408fc  SimGui::WaitRoomDelegate::load(const char*)" in out, out
    assert "== " not in out, out
    for what in ("WaitRoomDelegate::load( const char * )", "0x005408fc"):
        code, out = ssm("live", wait, what)
        assert code == 0 and re.findall(r"^== (\S+)", out, re.M) == ["@SimGui@WaitRoomDelegate@load$qqrpxc"], (what, out)
    code, out = ssm("live", wait, "WaitRoomDelegate::load()")
    assert code == 0 and re.findall(r"^== (\S+)", out, re.M) == ["@SimGui@WaitRoomDelegate@load$qqrv"], out
    print("names: a static function under its plain name; an overloaded name lists both and takes none")


def test_this():
    """`this` weighs its implicit uses: each unqualified member name (a base class's too, data or
    method), by loop level; a local of a member's name is not one.  The table says it is an
    estimate, and that its order is the model's."""
    alt = os.path.join(cfg.work, "test_live_this.cpp")
    with open(alt, "w") as f:
        f.write(read(FILE) + "\nstruct ToyBase { int c; int get() { return c; } };\n"
                "struct ToyCount : ToyBase { int a, b; int sum( int n ); };\n"
                "int ToyCount::sum( int n )\n{\n   int s = 0, b = n;\n   for( int i = 0; i < n; i++ )\n"
                "      s += a * i + get();\n   return s + b + c + this->a;\n}\n")
    try:
        code, out = ssm("live", FILE, "ToyCount::sum", "--with", alt)
    finally:
        os.unlink(alt)
    assert code == 0, out
    assert "the order of these rows is the model's prediction, not the compiler's" in out, out
    m = re.search(r"^\s+this\s+param\s+~(\d+)\s+~(\d+)\s.*\(estimate: unqualified member names", out, re.M)
    # a (4) and get (4) in the loop, c and this->a after it (1 + 1); `b` is the local
    assert m and m.group(1) == "10", out
    print("this: implicit uses counted by loop level (~10), the local `b` not; marked as an estimate")


def test_lineup():
    """The constants the listing lays down after the last `ret` (`align 4`, `db ...`) are no
    instructions in either side; an instruction the listing writes as data (`__emit__`) leaves
    the counts unequal, and the two are lined up by operation instead of giving up."""
    proj = os.path.join(cfg.src, "game", "code", "ssShippedProjectile.cpp")
    code, out = ssm("live", proj, "ssProjectilePointVisibleToLocalView", "--against")
    assert code == 0 and re.search(r"against the original: (DIFF|MATCH) at 0x0044d9ac, \d+ of \d+ instructions paired$",
                                   out, re.M), out
    assert re.search(r"^   original: ", out, re.M), out
    head = "void registerOrReplaceEntry( Int32 key, SSComponent *entry, SimManager *manager )\n{"
    code, out = ssm("live", FILE, NAME, *fixture(), "--against", "--sub", head,
                    "void __emit__( unsigned char __byte, ... );\n" + head + "\n   __emit__( 0x90 );")
    assert code == 0, out
    assert ("the listing has 42 instructions and the object 43: lined up by operation; every listed instruction "
            "paired; 1 of the object's put with the statement before them") in out, out
    assert "   original: EDX = i, EBX = e, ESI = entry, EAX = key, ECX = @temp7" in out, out
    # switches with a byte table before the jump table (`mov al,[eax+table]; jmp [table+21+4*eax]`)
    code, out = ssm("live", os.path.join(cfg.src, "game", "code", "ssDatPlugin.cpp"), "DatPlugin::consoleCallback", "--against")
    assert code == 0 and re.search(r"against the original: MATCH at 0x00411c58, (\d+) of \1 instructions paired$", out, re.M), \
        [l for l in out.split("\n") if "against" in l]
    print("lineup: a function's constants and switch tables are left out; an emitted byte is lined up around")


def _open_case(path, name, *args):
    """`ssm live --against` on a function that was open when the test was written: (output, True)
    while it still differs; a function that has since matched is reported and skipped."""
    code, out = ssm("live", path, name, "--against", *args)
    assert code == 0, out
    if re.search(r"against the original: MATCH", out):
        print("  (%s matches now: that case is skipped; pick another open function for it)" % name)
        return out, False
    return out, True


def test_slots():
    """A variable ours keeps in a stack slot and the original in a register: the original's register
    is named as holding the slot (by the slot's S_BPREL32 record), and the reverse."""
    code, out = ssm("live", FILE, NAME, *fixture(), "--against", "--sub", "SSComponent *e = ", "SSComponent * volatile e = ")
    assert code == 0, out
    assert "   original: EBX holds what ours keeps in slot [esp+0x4] (e)" in out, out
    out, live_ = _open_case(os.path.join(cfg.src, "game", "code", "ssShippedProjectile.cpp"), "ssProjectilePointVisibleToLocalView")
    if live_:
        assert "   original: EDI holds what ours keeps in slot [esp+0x0] (ownerId)" in out, out
        assert "   original: keeps point in a slot [esp+0x0] where ours has EDI" in out, out
    out, live_ = _open_case(os.path.join(cfg.src, "game", "code", "ssHostDelegate.cpp"), "0x0053568c")
    if live_:
        assert "   original: EBP holds what ours keeps in slot [esp+0x8] (teams)" in out, out
    print("slots: a slot of ours in a register of the original, and the reverse, by the slot's name")


def test_temporaries():
    """A statement whose only difference is a temporary's register, or the order of the same
    instructions, says so (`inside:` with the pairs, `order:` with both orders); a matched function
    says neither."""
    code, out = ssm("live", FILE, NAME, *fixture(), "--against")
    assert code == 0 and not re.search(r"^   (inside|order|original: \S+ holds|original: keeps)", out, re.M), out
    host = os.path.join(cfg.src, "game", "code", "ssHostDelegate.cpp")
    out, live_ = _open_case(host, "setupWaitRoomCallbacks")
    if live_:
        assert "   inside: EDX [original ECX], EAX [original EDX] (temporaries" in out, out
    out, live_ = _open_case(os.path.join(cfg.src, "game", "code", "ssHudDlgChat.cpp"), "HudDlgChat::onKeyDown")
    if live_:
        assert ("   order: ours [xor ecx,ecx; mov edx,esi; mov eax,DWORD PTR [ebx+0x44]], "
                "original [mov eax,DWORD PTR [ebx+0x44]; xor ecx,ecx; mov edx,esi]") in out, out
    print("temporaries: a scratch register's pairing and an argument order are shown; a match shows neither")


def test_one_to_one():
    """An occupant is not given an original register that, in the same statement, pairs with
    something else of ours; an operation written the other way round (`xor dl,cl` against
    `xor al,dl`) is paired by what the registers held before it."""
    shape = os.path.join(cfg.src, "game", "code", "ssShapeObject.cpp")
    old = "part.m_animationTime = manager->getCurrentTime();"
    if old not in read(shape):
        print("  (playingAnimationsChanged no longer has the statement this case edits: skipped)")
        return
    code, out = ssm("live", shape, "playingAnimationsChanged", "--against", "--sub", old, old + " (void) part;")
    assert code == 0, out
    assert "EAX = oldPlaying" not in out and re.search(r"^   original: .*\bEDX = oldPlaying\b", out, re.M), out
    if re.search(r"^   \?live.*\bEAX = changed\b", out, re.M):
        # since 2427795 (the two bit tests named) ours keeps `changed` in EAX as the original does: no slot to pair
        print("  (playingAnimationsChanged keeps `changed` in EAX now: the slot half of this case is skipped)")
        return
    assert "   original: EAX holds what ours keeps in slot [esp+0x0] (changed)" in out, out
    print("one to one: oldPlaying stays EDX, the original's AL is `changed`, which ours keeps in a slot")


def test_scope_labels():
    """`ssm live --scope` on the three functions that matched from a scope label, at their texts before: each flags
    the label that was the cause; and the reverse hint on a matched function given the other form."""
    cases = (("ssMissionLoco.cpp", "0x0049f8fc", "25d7316f", "start of a bare block L1732-1736 declaring surface",
              "the window that ends at this label"),
             ("ssGuiEncyEntry.cpp", "0x00502bac", "25d7316f", "start of a bare block L132-136 declaring from, to",
              "the window that ends at this label"),
             ("ssWaitRoomDelegate.cpp", "0x0053f410", "afa89042~1", "start of the for header L614-624 declaring i",
              "the original's order crosses this label"))
    for name, va, rev, label, flag in cases:
        rc, out = ssm("live", os.path.join(cfg.src, "game", "code", name), va, "--text", rev, "--scope")
        assert rc == 0, out
        lines = out.split("\n")
        k = next((i for i, l in enumerate(lines) if label in l), None)
        assert k is not None and flag in lines[k + 1], "%s: the cause not flagged:\n%s" % (name, out)
        assert sum(1 for l in lines if l.strip().startswith(("!", "*"))) == 1, "%s: more than the cause flagged:\n%s" % (name, out)
    pm = os.path.join(cfg.src, "game", "code", "PlayerManager.cpp")
    rc, out = ssm("live", pm, "0x0041d00c", "--scope", "--sub", "   for( int i = 0; i < playerReps.size(); i++ )",
                  "   int i;\\n   for( i = 0; i < playerReps.size(); i++ )")
    assert rc == 0 and re.search(r"\? .*moved `xor ebx,ebx`.*above `mov BYTE PTR \[esi\+0x51\],0x0`", out), out
    from ssm.cli import sub_newlines
    assert sub_newlines(r'#pragma option -O-S\nvoid f(') == '#pragma option -O-S\nvoid f('
    assert sub_newlines(r'printf( "a\n" );\nx') == 'printf( "a\\n" );\nx'
    rc, out = ssm("diff", pm, "0x0041d00c", "--unscheduled", "--summary")
    assert rc == 0 and "unscheduled (#pragma option -O-S" in out and "none (ours is the original's" in out, out
    print("ok scope labels")


if __name__ == "__main__":
    test_scope_labels()
    test_slots()
    test_temporaries()
    test_one_to_one()
    test_lineup()
    test_this()
    test_names()
    test_combine_blocks()
    test_loop_weight()
    test_induction()
    test_nested_if()
    test_fold()
    test_model_2026_12_03()
    test_registers()
    test_sub()
    test_sub_multiline()
    test_slot_records()
    test_against()
    test_inside()
    print("all passed")
