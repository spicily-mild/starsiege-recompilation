"""What kind of difference separates a function from the original: `ssm diff --class`, the sweep's
`class` column, `scripts/classes.py`.

Three readings of the same two instruction lists (the original's and ours, as `asm.diff` renders
them: references by name, labels inside the function as `L..`), none of which compiles anything:

  wall           the first of four walls the function stands at (after other projects' triage,
                 reference/OTHER-PROJECTS.md): `calls` (a callee called more or less often, or in
                 another order), `branches` (conditional jumps, jumps or returns counted differently),
                 `layout` (the same apart from stack offsets and labels: the frame), `registers` (every instruction the same once registers are masked: allocation only),
                 `spills` (the same calls and branches, but stack slots used differently: a value one
                 side keeps in a register, the other in its slot), `referents` (data referred
                 to by name, or a constant value one side lacks: immediates and non-stack displacements
                 counted together), else `order` (the same parts in another order or selection).
  effective      after reccmp's find_effective_match (isledecomp/reccmp compare/asm/fixes.py): with the
                 same instruction count, whether the difference is a consistent register renaming,
                 that plus operand swaps of a commutative or mirrored instruction, that plus
                 instructions moved, or a different computation.  The first three are allocation and
                 scheduling (the sweep's work); the last is a worker's.
  computations   after zbtools' near_misses.py: what each side computes that the other does not
                 (operations folded into families, constants above 1, address-taken stack slots):
                 `needs a look` (listed), `frame layout`, or `allocation only`.

And the jump tables: the case-to-arm mapping of each table, compared before anything is scored
(arms are laid out in source order, so a case reaching another arm is a real difference that a
near-perfect instruction count hides).

And the stepping pointers (`stepping`, `stepping_report`; lessons/control-flow.md's checklist): in each loop
(a conditional back edge), each loop-carried register or stack dword stepped by `inc`/`dec`/`add r,k` and
dereferenced is a pointer; one compared and stepped by at most 2 a counter.  A pointer is the programmer's
with no counter beside it, in a loop with no top test (unless the bottom test is against a constant: a
`for` whose first test is known true), stepped before the counter, compared, used after the loop, pushed,
or set up before the counter's start; the compiler's (`a[ i ]` with a plain counter, `-Ov`) when set up
after the counter's start and stepped right after it.  A pointer stepped further away is not judged.
"""
import re
from collections import Counter

from . import asm

_MOVES = {"mov", "movsx", "movzx", "xchg", "push", "pop", "lea", "nop", "cdq", "cwde", "cbw"}
_FAMILY = {"je": "jeq", "jne": "jeq", "jz": "jeq", "jnz": "jeq", "jl": "jsigned", "jge": "jsigned", "jg": "jsigned",
           "jle": "jsigned", "jnge": "jsigned", "jnl": "jsigned", "jng": "jsigned", "jnle": "jsigned",
           "jb": "junsigned", "jae": "junsigned", "ja": "junsigned", "jbe": "junsigned", "jc": "junsigned",
           "jnc": "junsigned", "jnae": "junsigned", "jnb": "junsigned", "jna": "junsigned", "jnbe": "junsigned",
           "js": "jsign", "jns": "jsign", "jo": "jover", "jno": "jover", "jp": "jpar", "jnp": "jpar", "jpe": "jpar",
           "jpo": "jpar"}
_MIRROR = {"ja": "jb", "jb": "ja", "jae": "jbe", "jbe": "jae", "jg": "jl", "jl": "jg", "jge": "jle", "jle": "jge",
           "je": "je", "jne": "jne"}
_COMM = {"add", "and", "or", "xor", "imul", "fadd", "fmul", "faddp", "fmulp"}
_STACK = re.compile(r"\[(esp|ebp)\+S\]")


def split(ins):
    """'mnemonic' and its operands (text) of one rendered instruction."""
    parts = ins.strip().split(" ", 1)
    mn = parts[0]
    rest = parts[1] if len(parts) > 1 else ""
    if mn in ("rep", "repz", "repe", "repnz", "repne", "lock") and rest:
        sub = rest.split(" ", 1)
        mn, rest = mn + " " + sub[0], sub[1] if len(sub) > 1 else ""
    ops, cur, depth = [], "", 0
    for ch in rest:
        depth += ch in "[("
        depth -= ch in "])"
        if ch == "," and not depth:
            ops.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        ops.append(cur.strip())
    return mn, ops


def _calls(lines):
    out = []
    for t in lines:
        mn, ops = split(t)
        if mn == "call":
            out.append(asm.masked(asm._shape(ops[0])) if ops and not ops[0].startswith("<") else (ops[0] if ops else "?"))
    return out


def _branches(lines):
    c = Counter()
    for t in lines:
        mn = split(t)[0]
        if mn == "jmp":
            c["jmp"] += 1
        elif mn.startswith("j"):
            c["jcc"] += 1
        elif mn == "ret":
            c["ret"] += 1
    return c


def _referents(lines):
    """Data referred to by name (not calls): the operands at relocation sites, which the rendering names `<..>`, and
    the constants: bare immediates counted together with the displacements of memory operands that are not stack
    slots, so a constant is a referent difference only when its value is missing from the other side, not when it
    moved between an immediate and an address (`add eax,0x1c` against `lea edx,[eax+0x1c]`: a selection, Reactor::
    capacity; an immediate is no relocation site)."""
    c = Counter()
    for t in lines:
        mn, ops = split(t)
        if mn == "call" or mn.startswith("j"):
            continue
        for o in ops:
            for m in re.finditer(r"<([^>]*)>", o):
                c[m.group(1)] += 1
            if re.fullmatch(r"0x[0-9a-f]+|\d+", o):
                c["#" + o] += 1
            elif "[" in o and not re.search(r"\b(esp|ebp)\b", o):
                for m in re.finditer(r"[+]\s*(0x[0-9a-f]+|\d+)\s*\]", o):
                    c["#" + m.group(1)] += 1
    return c


def wall(a, b):
    """-> (class, evidence).  a, b: rendered instructions, the original's and ours."""
    na, nb = [asm._shape(t) for t in a], [asm._shape(t) for t in b]
    ca, cb = _calls(a), _calls(b)
    if ca != cb:
        miss = Counter(ca) - Counter(cb)
        extra = Counter(cb) - Counter(ca)
        ev = []
        if miss:
            ev.append("the original calls more: " + ", ".join("%s x%d" % kv for kv in miss.most_common(4)))
        if extra:
            ev.append("ours calls more: " + ", ".join("%s x%d" % kv for kv in extra.most_common(4)))
        if not ev:
            ev.append("the same callees in another order")
        return "calls", "; ".join(ev)
    ba, bb = _branches(a), _branches(b)
    if ba != bb:
        return "branches", ", ".join("%s %d vs %d" % (k, ba[k], bb[k]) for k in ("jcc", "jmp", "ret") if ba[k] != bb[k]) \
            + " (original vs ours)"
    ma, mb = [asm.masked(t) for t in na], [asm.masked(t) for t in nb]
    ra, rb = _referents(a), _referents(b)
    if ma == mb and ra == rb:
        if na == nb:
            return "layout", "the same apart from stack offsets, labels and addresses (the frame or a length)"
        return "registers", "every instruction the same once registers are masked"
    sa = sum(len(_STACK.findall(t)) for t in na)
    sb = sum(len(_STACK.findall(t)) for t in nb)
    if sa != sb:
        return "spills", "stack operands %d vs %d, instructions %d vs %d (original vs ours)" % (sa, sb, len(na), len(nb))
    if ra != rb:
        miss, extra = ra - rb, rb - ra
        return "referents", "; ".join(x for x in (
            "only the original: " + ", ".join(k for k, _ in miss.most_common(4)) if miss else "",
            "only ours: " + ", ".join(k for k, _ in extra.most_common(4)) if extra else "") if x)
    return "order", "the same calls, branches, stack operands and referents; %d vs %d instructions in another order or " \
                    "selection" % (len(na), len(nb))


def _regs(t):
    return re.findall(r"\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?bp)\b", t)


def effective(a, b):
    """reccmp's effective match -> (class, evidence)."""
    na, nb = [asm._shape(t) for t in a], [asm._shape(t) for t in b]
    if _calls(a) != _calls(b) or _referents(a) != _referents(b):
        return "different computation", "other callees or referents (%s)" % wall(a, b)[1]
    if na == nb:
        return "layout only", "the same apart from stack offsets, labels and addresses"
    if len(na) != len(nb):
        return "different computation", "%d vs %d instructions" % (len(na), len(nb))
    disputed = [i for i in range(len(na)) if na[i] != nb[i]]
    ma, mb = [asm.masked(t) for t in na], [asm.masked(t) for t in nb]
    rename = [i for i in disputed if ma[i] == mb[i]]
    # a consistent bijection of our registers onto the original's, over the renamed lines
    fwd, back, consistent = {}, {}, True
    for i in rename:
        for x, y in zip(_regs(nb[i]), _regs(na[i])):
            if fwd.setdefault(x, y) != y or back.setdefault(y, x) != x:
                consistent = False
    rest = [i for i in disputed if ma[i] != mb[i]]
    swaps, hints = set(), []
    for i in rest:
        if i in swaps:
            continue
        mn_a, op_a = split(ma[i])
        mn_b, op_b = split(mb[i])
        # a mirrored jump after a compare of two registers (the compare itself masks alike)
        if i > 0 and _MIRROR.get(mn_a) == mn_b and mn_a != mn_b and split(na[i - 1])[0] == "cmp":
            pa, pb = split(na[i - 1])[1], split(nb[i - 1])[1]
            if len(pa) == 2 and pa == pb[::-1]:
                swaps.update((i - 1, i))
                hints.append("commute the comparison at original +%d (cmp operands swapped, jump mirrored)" % (i - 1))
                continue
        # cmp a,b; jcc  against  cmp b,a; jcc' (mirrored)
        if mn_a == mn_b == "cmp" and len(op_a) == 2 and op_a == op_b[::-1] and i + 1 < len(ma):
            ja, jb = split(ma[i + 1])[0], split(mb[i + 1])[0]
            if _MIRROR.get(ja) == jb:
                swaps.update((i, i + 1))
                hints.append("commute the comparison at original +%d (cmp operands swapped, jump mirrored)" % i)
                continue
        # mov r,A; op r,B  against  mov r,B; op r,A  (op commutative); fld A; fmul B against fld B; fmul A
        if i + 1 < len(ma):
            mn2a, op2a = split(ma[i + 1])
            mn2b, op2b = split(mb[i + 1])
            if (mn_a == mn_b and mn2a == mn2b and mn2a in _COMM and mn_a in ("mov", "fld")
                    and op_a[-1:] == op2b[-1:] and op2a[-1:] == op_b[-1:] and op_a != op_b):
                swaps.update((i, i + 1))
                hints.append("commute the %s at original +%d (%s's operands loaded the other way round)"
                             % ("product or sum" if mn_a == "fld" else "expression", i, mn2a))
                continue
    left = [i for i in rest if i not in swaps]
    moved = False
    if left and Counter(ma[i] for i in left) == Counter(mb[i] for i in left):
        moved = True
        hints.append("%d instructions in another place: swapstmt or movetouse on their statements" % len(left))
        left = []
    if left:
        ex = left[0]
        return "different computation", "e.g. original +%d %r against ours %r" % (ex, na[ex], nb[ex])
    cls = "renaming only" if not swaps and not moved else \
        "renaming and operand swaps" if not moved else "renaming, swaps and moved instructions"
    ev = "%d lines renamed (%s)" % (len(rename), "a consistent bijection" if consistent else
                                    "registers swap roles inside the function")
    return cls, "; ".join([ev] + hints[:4])


def _ops(lines):
    """zbtools' operation counters and constants of one side."""
    ops, consts, slots = Counter(), Counter(), Counter()
    for t in lines:
        mn, o = split(t)
        if mn in _MOVES or mn in ("jmp", "ret", "leave"):
            if mn == "lea" and o[1:] and _STACK.search(asm._shape(o[1])):
                slots["lea stack"] += 1
            continue
        if mn == "xor" and len(o) == 2 and o[0] == o[1]:
            continue
        if o and o[0] in ("esp", "ebp"):
            continue
        fam = _FAMILY.get(mn, mn)
        if mn in ("test", "cmp"):
            fam = "compare"
        if mn == "inc":
            fam, o = "add", o + ["1"]
        elif mn == "dec":
            fam, o = "sub", o + ["1"]
        if fam == "call":
            fam = "call " + (o[0] if o and o[0].startswith("<") else "indirect")
        ops[fam] += 1
        if fam.startswith("call") or fam.startswith("j"):
            continue
        for x in o:
            if "<" in x:
                continue
            for m in re.finditer(r"(?<![\w*])(-?0x[0-9a-f]+|-?\d+)\b(?!\s*\*)", x):
                if "[" in x and re.search(r"\[(esp|ebp)", x):
                    continue
                try:
                    v = abs(int(m.group(1), 16) if "0x" in m.group(1) else int(m.group(1)))
                except ValueError:
                    continue
                if v > 1:
                    consts[v] += 1
    return ops, consts, slots


def computations(a, b):
    """-> (class, evidence)."""
    oa, ca, sa = _ops(a)
    ob, cb, sb = _ops(b)
    ev = []
    for what, x, y in (("operations", oa, ob), ("constants", ca, cb)):
        if x != y:
            miss, extra = x - y, y - x
            if miss:
                ev.append("%s only the original has: %s" % (what, ", ".join(
                    "%s x%d" % (hex(k) if isinstance(k, int) else k, n) for k, n in miss.most_common(5))))
            if extra:
                ev.append("%s only ours has: %s" % (what, ", ".join(
                    "%s x%d" % (hex(k) if isinstance(k, int) else k, n) for k, n in extra.most_common(5))))
    if ev:
        return "needs a look", "; ".join(ev)
    if sa != sb:
        return "frame layout", "address-taken stack slots: %d vs %d (original vs ours)" % (sa["lea stack"], sb["lea stack"])
    return "allocation only", "the same operations and constants"


def tables(theirs, da, ours, db, va, tsize, osize):
    """The jump tables' case-to-arm mapping, original against ours -> list of findings ([]: equal)."""
    ta, tb = asm._tables(theirs, da, va, tsize), asm._tables(ours, db, va, osize)
    out = []
    if len(ta) != len(tb):
        return ["the original has %d jump tables, ours %d" % (len(ta), len(tb))]
    for n, ((_, xa), (_, xb)) in enumerate(zip(ta, tb)):
        if len(xa) != len(xb):
            out.append("table %d: %d cases in the original, %d in ours" % (n + 1, len(xa), len(xb)))
            continue
        rank = lambda xs: [sorted(set(xs)).index(x) for x in xs]
        ra, rb = rank(xa), rank(xb)
        bad = [i for i in range(len(ra)) if ra[i] != rb[i]]
        if bad:
            out.append("table %d: case-to-arm mapping differs at case %s (arm %s in the original, %s in ours)"
                       % (n + 1, ",".join(str(i) for i in bad[:8]), ra[bad[0]], rb[bad[0]]))
    return out


def classify(a, b):
    """All three readings -> {wall, wall_why, effective, effective_why, computations, computations_why}."""
    w = wall(a, b)
    e = effective(a, b)
    c = computations(a, b)
    return {"wall": w[0], "wall_why": w[1], "effective": e[0], "effective_why": e[1], "computations": c[0],
            "computations_why": c[1]}


def allocation_only(c):
    """Whether a classification says the difference is allocation and scheduling only."""
    return c.get("effective") in ("layout only", "renaming only", "renaming and operand swaps", "renaming, swaps and moved instructions")


WALL_ORDER = ("layout", "registers", "spills", "order", "referents", "branches", "calls")


# ---------------------------------------------------------------------------------------------
# the table for every open function (`ssm next --classes`)

_T = {}


def _tinit(cfg):
    from . import cli, scan as scanmod
    _T.update(cfg=cfg, symbols=cli.load_symbols(cfg), image=scanmod.pe.Image(cfg.exe),
              starts=scanmod.load_starts(cfg.functions))


def _file(job):
    """One file's DIFF functions, classified from its cached object -> [row dict]."""
    import os
    from . import bcc, cli, scan as scanmod
    src, want = job
    cfg = _T["cfg"]
    obj = cfg.obj_for(src)
    if not bcc.fresh(cfg, src):
        return [dict(address="0x%08x" % va, function=name, file=os.path.relpath(src, cfg.root), note="object not fresh: run "
                     "`ssm scan` (or `ssm tu` on the file) first") for va, name in want]
    res = scanmod.scan(cfg.exe, [obj], seeds=_T["symbols"], root=cfg.obj, image=_T["image"],
                       sources={cli.label_of(cfg, src): src})
    rr = res["resolver"]
    rr.ends = _T["starts"]
    out = []
    for va, name in want:
        u = next((u for u in res["units"] if u.is_code and u.name == name), None)
        row = dict(address="0x%08x" % va, function=name, file=os.path.relpath(src, cfg.root))
        if u is None:
            row["note"] = "not in the object"
            out.append(row)
            continue
        size = u.size if u.va == va and u.status in ("MATCH", "REF") else rr.extent(va)
        d = asm.diff(res["image"], u, va, rr.symbols, rr, size, 0)
        (theirs, da, _, _), (ours, db, _, osize) = asm._sides(res["image"], u, va, rr.symbols, rr, size, None)
        row.update(classify(*d["lines"]))
        row.update(status=u.status if u.va == va else "DIFF", exact=d["same"], layout=d["shape"], orig=d["orig_insns"],
                   regdist=d["regdist"], tables="; ".join(tables(theirs, da, ours, db, va, size, osize)), note="")
        out.append(row)
    return out


COLS = ["file", "address", "function", "orig", "exact", "layout", "regdist", "wall", "effective", "computations", "tables",
        "wall_why", "effective_why", "computations_why", "note"]


def table(cfg, module=None, jobs=None):
    """Every DIFF function of state/functions.tsv under src/, classified -> rows (dicts), sorted as the
    sweep takes them: allocation-only first, then by wall, then by shape distance."""
    import os
    from concurrent.futures import ProcessPoolExecutor
    import multiprocessing as mp
    from . import cli
    per = {}
    for va, st, size, mod, name, why in cli.read_state(os.path.join(cfg.state, "functions.tsv")):
        if st != "DIFF" or mod == "-" or "/" not in mod or (module and module not in mod):
            continue
        for ext in (".cpp", ".CPP", ".c"):
            p = os.path.join(cfg.src, mod + ext)
            if os.path.exists(p):
                per.setdefault(p, []).append((va, name))
                break
    rows = []
    with ProcessPoolExecutor(jobs or os.cpu_count(), mp_context=mp.get_context("fork"), initializer=_tinit,
                             initargs=(cfg,)) as ex:
        for got in ex.map(_file, sorted(per.items())):
            rows += got
    return sorted(rows, key=order_key)


def order_key(r):
    """Allocation-only functions first (the register wall, or an effective match), then the other
    walls from the nearest, then the shape distance."""
    w = r.get("wall", "")
    return (not (allocation_only(r) or w in ("registers", "layout")), WALL_ORDER.index(w) if w in WALL_ORDER else len(WALL_ORDER),
            int(r.get("regdist") or 0) if str(r.get("regdist", "")).isdigit() else 1 << 20)


# ---------------------------------------------------------------------------------------------
# stepping pointers (reference/BCC32-ALLOCATOR.md, "Loop strength reduction"; lessons/control-flow.md has the checklist)

_REG32 = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp")
_JCC = re.compile(r"^(j[a-z]+) (0x[0-9a-f]+)$")
_SPILL = re.compile(r"^DWORD PTR \[(esp|ebp)[+-]0x[0-9a-f]+\]$")


def _step(text):
    """`inc r` / `dec r` / `add r,k` / `sub r,k` (r a 32-bit register or a stack dword) -> (what, k) or None."""
    mn, ops = split(text)
    if mn in ("inc", "dec") and len(ops) == 1 and (ops[0] in _REG32 or _SPILL.match(ops[0])):
        return ops[0], 1 if mn == "inc" else -1
    if mn in ("add", "sub") and len(ops) == 2 and (ops[0] in _REG32 or _SPILL.match(ops[0])):
        try:
            k = int(ops[1], 16) if ops[1].startswith(("0x", "-0x")) else int(ops[1])
        except ValueError:
            return None
        if k & 0x80000000:
            k -= 1 << 32
        return ops[0], k if mn == "add" else -k
    return None


def _reads(text, what):
    """Instruction `text` reads `what` (a register: anywhere but as a plain mov/lea destination; a stack dword: as
    an operand that is not the destination of a mov)."""
    mn, ops = split(text)
    if not ops:
        return False
    if what in _REG32:
        pat = re.compile(r"\b%s\b" % what)
        for k, o in enumerate(ops):
            if pat.search(o) and not (k == 0 and o == what and mn in ("mov", "lea", "movzx", "movsx", "xor", "pop")
                                      and not (mn == "xor" and len(ops) > 1 and ops[1] != what)):
                return True
        return False
    return any(o == what for k, o in enumerate(ops) if not (k == 0 and mn == "mov"))


def _writes(text, what):
    mn, ops = split(text)
    return bool(ops) and ops[0] == what and mn not in ("cmp", "test", "push") or (mn == "pop" and ops == [what])


def _derefs(text, what):
    """`what` (a register) is the base of a memory operand."""
    return what in _REG32 and re.search(r"\[%s(?:[+-]0x[0-9a-f]+)?\]" % what, text) is not None


def loops(lines):
    """The loops of one function's instructions [(addr, text)], by their conditional back edges: [(head index, the
    back edge's index)] (innermost last for a shared head)."""
    at = {a: i for i, (a, _) in enumerate(lines)}
    out = []
    for i, (a, t) in enumerate(lines):
        m = _JCC.match(t)
        if m and m.group(1) != "jmp":
            dest = int(m.group(2), 16)
            if dest <= a and dest in at:
                out.append((at[dest], i))
    return out


def stepping(lines):
    """Each stepping pointer of each loop, classified -> [dict(loop=(lo, hi), what, step, who: 'compiler' | 'programmer',
    why, counter)].  A loop whose structure cannot be read safely (no counter compared, a pointer that is not
    dereferenced in it) gives nothing."""
    out = []
    lps = loops(lines)
    for lo, hi in lps:
        inner = [(l, h) for l, h in lps if lo <= l and h <= hi and (l, h) != (lo, hi)]
        body = [i for i in range(lo, hi + 1) if not any(l <= i <= h for l, h in inner)]
        steps = [(i,) + _step(lines[i][1]) for i in body if _step(lines[i][1])]
        if not steps:
            continue
        compared = set()
        for i in range(lo, hi + 1):
            mn, ops = split(lines[i][1])
            if mn in ("cmp", "test"):
                compared.update(ops)
            elif mn == "mov" and len(ops) == 2 and ops[0] in _REG32 and _SPILL.match(ops[1]):
                # a stack variable loaded for a compare just after: `mov eax,[esp+0x8]; cmp edx,eax`
                for j in range(i + 1, min(hi + 1, i + 4)):
                    mj, oj = split(lines[j][1])
                    if mj in ("cmp", "test") and ops[0] in oj:
                        compared.add(ops[1])
                        break
                    if oj and oj[0] == ops[0]:
                        break
        derefd = {w for _, w, _ in steps if any(_derefs(lines[i][1], w) for i in range(lo, hi + 1))}
        for i in range(lo, hi + 1):
            # a stack pointer loaded and dereferenced: `mov edx,[ebp-0x20]; mov BYTE PTR [edx],0x0`
            mn, ops = split(lines[i][1])
            if mn == "mov" and len(ops) == 2 and ops[0] in _REG32 and _SPILL.match(ops[1]):
                for j in range(i + 1, min(hi + 1, i + 4)):
                    if _derefs(lines[j][1], ops[0]):
                        derefd.add(ops[1])
                        break
                    if _writes(lines[j][1], ops[0]):
                        break
        # a stepping variable is loop-carried: in the body nothing but its steps writes it (a temporary's `add eax,8`
        # is no step)
        stepped = {i for i, _, _ in steps}
        carried = {w for _, w, _ in steps if not any(_writes(lines[i][1], w) for i in body if i not in stepped)}
        counters = [(i, w, k) for i, w, k in steps if w in compared and abs(k) <= 2 and w in carried]
        pointers = [(i, w, k) for i, w, k in steps if (w in derefd or (_SPILL.match(w) and abs(k) >= 2))
                    and w in carried and not any(w == c[1] for c in counters)]
        # the bottom test against a constant: a `for` whose first test is known true has no guard
        constant = any(split(lines[i][1])[0] == "cmp" and re.fullmatch(r"(0x)?[0-9a-f]+", split(lines[i][1])[1][-1])
                       for i in range(max(lo, hi - 4), hi))
        # a top test: a conditional jump past the back edge, or a jump into the loop, in the instructions just before it
        guard = None
        for j in range(lo - 1, max(-1, lo - 8), -1):
            m = _JCC.match(lines[j][1])
            if m:
                dest = int(m.group(2), 16)
                if dest > lines[hi][0] or (m.group(1) == "jmp" and lines[lo][0] <= dest <= lines[hi][0]):
                    guard = j
                break
        for pi, p, k in pointers:
            rec = dict(loop=(lines[lo][0], lines[hi][0]), what=p, step=k, counter=None)
            before_c = [c for c in counters if c[0] < pi]
            after_c = [c for c in counters if c[0] > pi]
            if not counters:
                rec.update(who="programmer", why="no counter beside it")
            elif guard is None and not constant:
                rec.update(who="programmer", why="it steps in a bottom-tested do loop (the compiler never reduces there)")
            elif after_c and not before_c:
                rec.update(who="programmer", why="it is stepped before the counter's %s (a `p++` where written)"
                           % split(lines[after_c[0][0]][1])[0], counter=after_c[0][1])
            else:
                c = before_c[-1]
                rec["counter"] = c[1]
                # after the loop: read before it is written again
                used_after = False
                for j in range(hi + 1, min(len(lines), hi + 40)):
                    t = lines[j][1]
                    if _reads(t, p):
                        used_after = True
                        break
                    if _writes(t, p) or split(t)[0] == "ret":
                        break
                # its start: the last write before the loop, after the counter's start
                init_p = next((j for j in range(lo - 1, -1, -1) if _writes(lines[j][1], p)), None)
                init_c = next((j for j in range(lo - 1, -1, -1) if _writes(lines[j][1], c[1])), None)
                passed = any(split(lines[j][1])[0] == "push" and split(lines[j][1])[1] == [p] for j in range(lo, hi + 1))
                if p in compared:
                    rec.update(who="programmer", why="it is compared")
                elif used_after:
                    rec.update(who="programmer", why="it is used after the loop")
                elif passed:
                    rec.update(who="programmer", why="it is passed as a value")
                elif pi - c[0] > 3:
                    rec = None                        # stepped somewhere else in the body: not safe to say
                elif init_p is not None and init_c is not None and init_p < init_c:
                    rec.update(who="programmer", why="it is set up before the counter's start")
                else:
                    cn = c[1].upper() if c[1] in _REG32 else c[1]
                    rec.update(who="compiler", why="set up after the counter %s's start and %s, stepped right after it"
                               % (cn, "before the loop's guard" if guard is not None else
                                  "the loop entered untested (a constant count)"))
            if rec:
                out.append(rec)
    return out


def _say(r, base=0):
    loc = "0x%x-0x%x" % r["loop"] if not base else "+0x%x-+0x%x" % (r["loop"][0] - base, r["loop"][1] - base)
    head = "the stepping pointer %s (step %d) in the loop at %s is" % (r["what"].upper() if r["what"] in _REG32 else r["what"],
                                                                     r["step"], loc)
    if r["who"] == "compiler":
        return "%s the compiler's (%s): the source indexes `a[ i ]` with a plain counter" % (head, r["why"])
    return "%s the programmer's (%s): the source steps a pointer itself" % (head, r["why"])


def stepping_report(da, db, va):
    """`ssm diff --class`'s lines on stepping pointers: the original's, and where ours differs."""
    a, b = stepping(da), stepping(db)
    out = ["original: " + _say(r) for r in a]
    ka = [r["who"] for r in a]
    kb = [r["who"] for r in b]
    if ka != kb:
        for r in b:
            out.append("ours: " + _say(r, va))
        if len(b) > len(a):
            out.append("ours has %d stepping pointer%s more than the original" % (len(b) - len(a), "" if len(b) - len(a) == 1 else "s"))
        elif len(a) > len(b):
            out.append("the original has %d stepping pointer%s ours does not" % (len(a) - len(b), "" if len(a) - len(b) == 1 else "s"))
        elif not out:
            pass
    return out
