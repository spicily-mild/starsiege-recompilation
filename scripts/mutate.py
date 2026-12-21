"""Mutation test: break matched source, rebuild, and require the verdict to drop.

    PYTHONPATH=. python3 scripts/mutate.py SEED ROUNDS OUT.json      (OPS=string,constant,callee,reorder to pick)

Edits src/ in place and restores it with `git checkout -- src` after every round, so run it on a
clean tree.  A mutant counts only if it compiles and the target function's object code (bytes or
fixups) changed; a string mutant counts when the function refers to the changed literal (an assert
message the release build drops, or the argument of an empty inline, changes nothing it can see)."""
import os, random, re, subprocess, sys, json
from collections import Counter, defaultdict
from ssm import scan as scanmod, bcc, asm
from ssm.config import Config
from ssm.match import MATCH
from ssm.cli import load_symbols, label_of

cfg = Config()
rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
ROUNDS, PER_OP, WANT = int(sys.argv[2]) if len(sys.argv) > 2 else 6, 40, 40
OUT = sys.argv[3]
sources = cfg.sources()
srcmap = {label_of(cfg, s): s for s in sources}

def full():
    built = bcc.build(cfg, sources)
    objs = [r[0] for r in built.values() if r[0]]
    failed = {s for s, r in built.items() if not r[0]}
    return scanmod.whole(cfg, objs, sources=srcmap)[0], failed

def shape(u):
    return (bytes(u.data()), tuple((o, k, t if isinstance(t, str) else t.name, a) for (o, k, t, a) in u.fixups()))

def index(res):
    by = defaultdict(list)
    for u in res["units"]:
        if u.is_code and not u.sec.virtual and u.obj.label in srcmap:
            by[(u.obj.label, u.name)].append(u)
    return {k: v[0] for k, v in by.items() if len(v) == 1}

base, _ = full()
bidx = index(base)
targets = defaultdict(list)                      # file -> [(key, first line, shape)]
for key, u in bidx.items():
    if u.status == MATCH and u.line and u.line[0] == srcmap[key[0]] and u.size >= 48:
        targets[u.line[0]].append((key, u.line[1], shape(u)))
print("baseline: %d MATCH functions with a source line in %d files" % (sum(map(len, targets.values())), len(targets)))

NUM = re.compile(r"(?<![\w.\"'])(0x[0-9a-fA-F]+|\d+)(?![\w.\"'])")
CALL = re.compile(r"(?<![\w])([A-Za-z_]\w*)\s*\(")
KW = {"if", "for", "while", "switch", "return", "sizeof", "case", "else", "do", "catch", "new", "delete", "defined",
      "static_cast", "dynamic_cast", "reinterpret_cast", "const_cast", "int", "float", "char", "bool", "unsigned", "long", "short"}
STMT = re.compile(r"^(\s+)(?!return\b|break\b|continue\b|case\b|default\b|else\b|if\b|for\b|while\b|do\b|goto\b|[{}#/])[^;{}]*;\s*(//.*)?$")

def body(lines, first):
    a = first - 1
    b = a
    while b < len(lines) and not lines[b].startswith("}"):
        b += 1
    return a, b

def code(l):
    return l.split("//")[0]

def nargs(l, pos):
    depth, n, any_ = 0, 0, False
    for ch in l[pos:]:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return n + 1 if any_ else 0
        elif ch == "," and depth == 1:
            n += 1
        elif depth >= 1 and not ch.isspace():
            any_ = True
    return -1

def mut_const(lines, a, b):
    c = [(i, m) for i in range(a, b) if '"' not in lines[i] and not lines[i].lstrip().startswith(("#", "//", "case", "*", "/*"))
         for m in NUM.finditer(code(lines[i]))]
    if not c:
        return None
    i, m = rng.choice(c)
    v = m.group(1)
    new = ("0x%x" % (int(v, 16) + 1)) if v.lower().startswith("0x") else str(int(v) + 1) if not (v.startswith("0") and len(v) > 1) else None
    if new is None:
        return None
    out = list(lines)
    out[i] = lines[i][:m.start(1)] + new + lines[i][m.end(1):]
    return out, "line %d: constant %s -> %s" % (i + 1, v, new)

def mut_callee(lines, a, b):
    calls = []
    for i in range(a, b):
        l = code(lines[i])
        if l.lstrip().startswith("#"):
            continue
        for m in CALL.finditer(l):
            if m.group(1) not in KW:
                memb = l[:m.start(1)].rstrip().endswith(("->", "."))
                calls.append((i, m, memb, nargs(l, m.end(1))))
    names = defaultdict(set)
    for i, m, memb, n in calls:
        names[(memb, n)].add(m.group(1))
    c = [(i, m, memb, n) for (i, m, memb, n) in calls if len(names[(memb, n)]) > 1]
    if not c:
        return None
    i, m, memb, n = rng.choice(c)
    other = rng.choice(sorted(names[(memb, n)] - {m.group(1)}))
    out = list(lines)
    out[i] = lines[i][:m.start(1)] + other + lines[i][m.end(1):]
    return out, "line %d: callee %s -> %s" % (i + 1, m.group(1), other)

def mut_reorder(lines, a, b):
    c = []
    for i in range(a, b - 1):
        m1, m2 = STMT.match(lines[i]), STMT.match(lines[i + 1])
        if m1 and m2 and m1.group(1) == m2.group(1) and lines[i].strip() != lines[i + 1].strip():
            c.append(i)
    if not c:
        return None
    i = rng.choice(c)
    out = list(lines)
    out[i], out[i + 1] = lines[i + 1], lines[i]
    return out, "lines %d,%d swapped: %s <-> %s" % (i + 1, i + 2, lines[i].strip()[:50], lines[i + 1].strip()[:50])

STR = re.compile(r'"([A-Za-z][A-Za-z0-9_ :$%.]{3,})"')
def mut_string(lines, a, b):
    c = [(i, m) for i in range(a, b) if not lines[i].lstrip().startswith(("#", "//")) for m in STR.finditer(code(lines[i]))]
    if not c:
        return None
    i, m = rng.choice(c)
    t = m.group(1)
    k = rng.randrange(len(t))
    while not t[k].isalpha():
        k = rng.randrange(len(t))
    new = t[:k] + ("x" if t[k] != "x" else "y") + t[k + 1:]
    out = list(lines)
    out[i] = lines[i][:m.start(1)] + new + lines[i][m.end(1):]
    return out, "line %d: string %r -> %r" % (i + 1, t, new)

OPS = {"string": mut_string, "constant": mut_const, "callee": mut_callee, "reorder": mut_reorder}
if os.environ.get("OPS"):
    OPS = {k: v for k, v in OPS.items() if k in os.environ["OPS"].split(",")}
done = defaultdict(list)       # op -> records
symbols = load_symbols(cfg)
try:
    for rnd in range(ROUNDS):
        need = [op for op in OPS if len(done[op]) < WANT]
        if not need:
            break
        files = list(targets)
        rng.shuffle(files)
        plan = {}
        for k, f in enumerate(files):
            op = need[k % len(need)]
            if sum(1 for p in plan.values() if p[0] == op) >= PER_OP:
                continue
            lines = open(f, errors="surrogateescape", newline="").read().split("\n")
            key, first, shp = rng.choice(targets[f])
            a, b = body(lines, first)
            r = OPS[op](lines, a, b)
            if r:
                plan[f] = (op, key, shp, r[1], "\n".join(r[0]))
        for f, p in plan.items():
            with open(f, "w", errors="surrogateescape", newline="") as fh:
                fh.write(p[4])
        res, failed = full()
        idx = index(res)
        stats = Counter()
        for f, (op, key, shp, what, _) in plan.items():
            if f in failed:
                stats["does not compile"] += 1
                continue
            u = idx.get(key)
            if u is None:
                stats["function gone"] += 1
                continue
            if op == "string":
                # a string mutant counts only if the literal reaches the object (asserts are compiled out)
                # a string mutant counts only if the target function refers to the changed literal
                # (an assert message is compiled out; an argument of an empty inline is never referenced)
                lit = re.search(r"string '(.*)' -> '(.*)'$", what)
                new = lit.group(2).encode("latin1", "replace") if lit else None
                used = False
                for (o, k, t, ad) in u.fixups():
                    if new and not isinstance(t, str) and not t.is_code:
                        p = bytes(t.data).find(new)
                        used = used or (p >= 0 and p <= ad < p + len(new) + 1)
                if not used:
                    stats["string is not referenced by the function"] += 1
                    continue
            elif shape(u) == shp:
                stats["object code unchanged"] += 1
                continue
            tu = scanmod.scan(cfg.exe, [cfg.obj_for(f)], seeds=symbols, root=cfg.obj, image=res["image"], sources={key[0]: f})
            tuu = index(tu).get(key)
            kind = "bytes" if bytes(u.data()) != shp[0] else "fixups only"
            done[op].append({"op": op, "file": os.path.relpath(f, cfg.root), "function": asm.pretty(key[1]), "what": what,
                             "changed": kind, "scan": u.status, "tu": tuu.status if tuu else "gone"})
            stats["valid"] += 1
        print("round %d: %d mutants; %s; valid so far %s" % (rnd, len(plan), dict(stats), {o: len(v) for o, v in done.items()}), flush=True)
        subprocess.run(["git", "checkout", "-q", "--", "src"], cwd=cfg.root, check=True)
finally:
    subprocess.run(["git", "checkout", "-q", "--", "src"], cwd=cfg.root, check=True)
    json.dump(done, open(OUT, "w"), indent=1)
for op, v in done.items():
    print(op, len(v), "scan:", dict(Counter(r["scan"] for r in v)), "tu:", dict(Counter(r["tu"] for r in v)),
          "changed:", dict(Counter(r["changed"] for r in v)))
    for r in v:
        if r["scan"] == MATCH or r["tu"] == MATCH:
            print("  SURVIVED", r)
