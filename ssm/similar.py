"""`ssm similar FILE NAME`: the matched functions whose original code is most like an open function's.

The idea is coddog's (`reference/OTHER-PROJECTS.md`): a function nobody has matched often has a relative
somebody has, a twin in another vehicle class or the same inline expanded elsewhere, and the matched one's
source shows the studio's form for the same code.  Both sides are the ORIGINAL's code (the open function's
at its address, each matched function's at its own), so what our source makes of either does not enter.

Instructions are normalised (`norm`): the mnemonic and the registers are kept; stack offsets, immediates
above 0xff, and every address (call and jump targets, absolute operands) are masked.  A function is the
sequence of its normalised instructions.  The index (built once, cached in the checkout's scratch under
the content of state/functions.tsv) holds every MATCH function under src/, and the positions of every
run of K = 6 instructions (`KGRAM`).

Similarity (measured on the open functions it was written for, see the report of the change that added
it): the share of the open function's distinct 6-instruction runs, each weighted by its rarity (log of
the number of indexed functions over the number holding it), that the candidate holds too.  A common
prologue or a frame setup counts for little; a run only a few functions share counts for much.  For the
best N the longest common run is then found exactly, with both address ranges.

The second score (`--by features`, Ghidra's BSim idea): a bag of features per function, without order and
without registers: each callee by identity (its name from state/symbols.tsv; a virtual call by its slot),
each field displacement off a register, each immediate and absolute address, each instruction with its
registers by class, each conditional branch with the compare before it.  A feature weighs its rarity times
sqrt( 1 + log2( count ) ); two functions score the cosine of their bags, a shared feature at the smaller of
its two weights.  Measured on the 102 open DIFF functions: for 95 its top 3 holds a function the run score
does not rank in its top 10; of ten such pairs read, seven were real relatives (a twin class, a sibling's
constructor, a read/write pair, a byte-for-byte inline copy) and three were not (shared field offsets of
unrelated linked lists, big switch dispatchers).

"Runs shared with matched code": every stretch of at least `--min-run` instructions of the open function
that some matched function contains as it is, longest first, without overlap; each with the matched
function holding it and the source lines that produced those instructions in our object (the object's
line records, as `ssm diff` reads them: the matched bytes are the original's, so an offset into the
original is the same offset into our object).
"""
import hashlib
import math
import os
import pickle
import re
import time
from collections import Counter, defaultdict

KGRAM = 6
VERSION = 2
POSTING_CAP = 4000                 # a run this many functions share is a prologue, not a relative

_STACK = re.compile(r"\[([^\]]*\b(?:ebp|esp)\b[^\]]*)\]")
_HEX = re.compile(r"0x([0-9a-f]+)")


def norm(text):
    """One instruction's objdump text, normalised: registers kept; stack offsets, immediates over 0xff
    and addresses masked."""
    t = text.split("#")[0].strip()
    t = re.sub(r"\s+", " ", t)
    m = t.split(" ", 1)
    op = m[0]
    rest = m[1] if len(m) > 1 else ""
    if op.startswith("j") or op in ("call", "loop", "loope", "loopne", "jecxz"):
        rest = re.sub(r"0x[0-9a-f]+", "A", rest)
    rest = _STACK.sub(lambda x: "[" + _HEX.sub("S", x.group(1)) + "]", rest)
    rest = re.sub(r"ds:0x[0-9a-f]+", "ds:A", rest)
    rest = _HEX.sub(lambda x: x.group(0) if int(x.group(1), 16) <= 0xff else "I", rest)
    return (op + " " + rest).strip()


def _key(cfg):
    h = hashlib.sha1()
    with open(os.path.join(cfg.state, "functions.tsv"), "rb") as f:
        h.update(f.read())
    st = os.stat(cfg.exe)
    h.update(("%d %d %d" % (VERSION, st.st_size, KGRAM)).encode())
    return h.hexdigest()


def _sources(cfg):
    """{module: source path} for the state's modules that are files under src/."""
    out = {}
    for root, dirs, names in os.walk(cfg.src):
        for n in names:
            if n.endswith((".cpp", ".c", ".CPP", ".C")):
                p = os.path.join(root, n)
                out[os.path.splitext(os.path.relpath(p, cfg.src))[0].replace(os.sep, "/")] = p
    return out


def state_rows(cfg):
    with open(os.path.join(cfg.state, "functions.tsv")) as f:
        return [l.rstrip("\n").split("\t") for l in f if l.strip()]


def _disasm_all(image, funcs):
    """{va: [(address, text)]} for each (va, size), from one objdump over the range they span and a
    function of its own wherever that pass did not start an instruction at va."""
    from . import asm
    out = {}
    if not funcs:
        return out
    lo = min(va for va, _ in funcs)
    hi = max(va + size for va, size in funcs)
    ins = asm.disasm(image.bytes_at(lo, hi - lo), lo)
    addrs = [a for a, _ in ins]
    import bisect
    for va, size in funcs:
        k = bisect.bisect_left(addrs, va)
        if k < len(addrs) and addrs[k] == va:
            out[va] = ins[k:bisect.bisect_left(addrs, va + size, k)]
        else:
            out[va] = asm.disasm(image.bytes_at(va, size), va)
    return out


# ---------------------------------------------------------------------------------------------
# the second score: a bag of features, blind to registers and to order (Ghidra's BSim idea)

_REG32 = r"\b(?:eax|ebx|ecx|edx|esi|edi|ebp|esp)\b"
_REG16 = r"\b(?:ax|bx|cx|dx|si|di|bp|sp)\b"
_REG8 = r"\b(?:al|ah|bl|bh|cl|ch|dl|dh)\b"
_FIELD = re.compile(r"\[(?:eax|ebx|ecx|edx|esi|edi)(?:[+*][a-z0-9*]+)*([+-]0x[0-9a-f]+)\]")
_IMM = re.compile(r"(?<![\w:\[+-])0x([0-9a-f]+)\b(?![\]])")
_ABS = re.compile(r"ds:0x([0-9a-f]+)")


def regclass(text):
    """An instruction with each register replaced by its class and stack offsets and addresses masked."""
    t = norm(text)
    t = re.sub(_REG32, "r32", t)
    t = re.sub(_REG16, "r16", t)
    t = re.sub(_REG8, "r8", t)
    return re.sub(r"\bst(\(\d\))?", "st", t)


def features(ins, names=None):
    """Counter of a function's features from its instructions [(address, objdump text)]: the callees by
    identity (an address's name where `names` has one; an indirect call by its displacement), each field
    displacement off a register, each immediate and absolute address, each instruction by register class,
    each conditional branch with the compare before it (register classes)."""
    out = Counter()
    prev = None
    for a, text in ins:
        t = text.split("#")[0].strip()
        op = t.split(" ", 1)[0]
        rest = t[len(op):].strip()
        if op == "call":
            m = re.match(r"0x([0-9a-f]+)$", rest)
            if m:
                va = int(m.group(1), 16)
                out["call " + ((names or {}).get(va) or "0x%x" % va)] += 1
            else:
                d = re.search(r"([+-]0x[0-9a-f]+)\]", rest)
                out["vcall " + (d.group(1) if d else re.sub(_REG32, "r32", rest))] += 1
        elif not op.startswith("j"):
            for d in _FIELD.findall(rest):
                out["field " + d] += 1
            for v in _ABS.findall(rest):
                out["abs 0x" + v] += 1
            for v in _IMM.findall(re.sub(r"\[[^\]]*\]|ds:0x[0-9a-f]+", "", rest)):
                out["imm 0x" + v] += 1
        if op.startswith("j") and op != "jmp":
            out["branch %s | %s" % (op, regclass(prev) if prev else "-")] += 1
        out["ins " + regclass(t)] += 1
        if op in ("cmp", "test", "fcomp", "fcom", "fcompp", "fnstsw", "sahf", "or", "and", "sub", "dec", "inc"):
            prev = t
    return out


def symbol_names(cfg):
    """{address: symbol} from state/symbols.tsv."""
    out = {}
    p = os.path.join(cfg.state, "symbols.tsv")
    if os.path.exists(p):
        with open(p) as f:
            for line in f:
                r = line.rstrip("\n").split("\t")
                if len(r) >= 2 and r[0].startswith("0x"):
                    out.setdefault(int(r[0], 16), r[1])
    return out


class Index:
    """The matched functions' normalised original code and the positions of their KGRAM-runs; and, for the
    second score, each one's bag of features."""

    def __init__(self, funcs, vocab, seqs, addrs, feats=None):
        self.funcs, self.vocab, self.seqs, self.addrs = funcs, vocab, seqs, addrs
        self.feats = feats
        self._fpost = None
        self.word = {w: k for k, w in enumerate(vocab)}
        self.post = defaultdict(list)
        for f, seq in enumerate(seqs):
            for i in range(len(seq) - KGRAM + 1):
                self.post[tuple(seq[i:i + KGRAM])].append((f, i))
        self.df = {g: len({f for f, _ in p}) for g, p in self.post.items()}

    def encode(self, texts):
        return [self.word.get(norm(t), -1 - (hash(norm(t)) & 0xffff)) for t in texts]

    def fweights(self, bag):
        """{feature: weight}: rarity (log of functions over those holding it) x sqrt( 1 + log2( count ) )."""
        self._fpostings()
        nf = len(self.funcs) + 1
        return {g: math.log(nf / (1 + self.fdf.get(g, 0))) * math.sqrt(1 + math.log2(c)) for g, c in bag.items()}

    def _fpostings(self):
        if self._fpost is not None:
            return
        self._fpost = defaultdict(list)
        for f, bag in enumerate(self.feats or []):
            for g in bag:
                self._fpost[g].append(f)
        self.fdf = {g: len(p) for g, p in self._fpost.items()}
        self.fvec = [None] * len(self.feats or [])
        self.fnorm = [0.0] * len(self.feats or [])


def build(cfg, log=print):
    from . import pe
    t0 = time.time()
    image = pe.Image(cfg.exe)
    srcs = _sources(cfg)
    funcs, seen = [], set()
    for r in state_rows(cfg):
        if len(r) < 5 or r[1] != "MATCH" or r[3] not in srcs:
            continue
        va, size = int(r[0], 16), int(r[2])
        if va in seen or size < 8 or not image.in_text(va):
            continue
        seen.add(va)
        funcs.append((va, size, r[3], r[4]))
    funcs.sort()
    code = _disasm_all(image, [(va, size) for va, size, _, _ in funcs])
    vocab, word, seqs, addrs = [], {}, [], []
    names = symbol_names(cfg)
    feats = []
    for va, size, mod, sym in funcs:
        ins = code.get(va, [])
        feats.append(dict(features(ins, names)))
        seq = []
        for a, t in ins:
            w = norm(t)
            if w not in word:
                word[w] = len(vocab)
                vocab.append(w)
            seq.append(word[w])
        seqs.append(seq)
        addrs.append([a for a, _ in ins])
    log("similar: indexed %d matched functions (%d instructions) in %.1fs" % (len(funcs), sum(map(len, seqs)), time.time() - t0))
    return funcs, vocab, seqs, addrs, feats


def load(cfg, log=print):
    d = os.path.join(cfg.work, "similar")
    os.makedirs(d, exist_ok=True)
    key = _key(cfg)
    p = os.path.join(d, "index-%s.pickle" % key[:16])
    data = None
    if os.path.exists(p):
        try:
            with open(p, "rb") as f:
                data = pickle.load(f)
        except Exception:
            data = None
    if data is None:
        data = build(cfg, log)
        for old in os.listdir(d):
            if old.startswith("index-"):
                os.unlink(os.path.join(d, old))
        tmp = p + ".tmp"
        with open(tmp, "wb") as f:
            pickle.dump(data, f, protocol=pickle.HIGHEST_PROTOCOL)
        os.replace(tmp, p)
    return Index(*data)


def longest(a, b):
    """(i, j, n): the longest common run of sequences a and b."""
    import difflib
    m = difflib.SequenceMatcher(None, a, b, autojunk=False).find_longest_match(0, len(a), 0, len(b))
    return m.a, m.b, m.size


def rank(ix, q, exclude=()):
    """[(score, f)] best first: the rarity-weighted share of q's distinct KGRAM-runs that f holds."""
    nf = max(1, len(ix.funcs))
    grams = {tuple(q[i:i + KGRAM]) for i in range(len(q) - KGRAM + 1)}
    total = 0.0
    acc = Counter()
    for g in grams:
        p = ix.post.get(g)
        idf = math.log((nf + 1) / (1 + (ix.df.get(g, 0))))
        total += idf
        if not p or len(p) > POSTING_CAP:
            continue
        for f in {f for f, _ in p}:
            if f not in exclude:
                acc[f] += idf
    if not total:
        return []
    return sorted(((s / total, f) for f, s in acc.items() if s > 0), key=lambda x: (-x[0], x[1]))


def rank_features(ix, bag, exclude=(), common=0.3):
    """[(score, f)] best first by the cosine of the feature bags, a shared feature counted at the smaller of
    its two weights; a feature more than `common` of the functions hold is left out (it says nothing)."""
    ix._fpostings()
    wq = ix.fweights(bag)
    nq = math.sqrt(sum(w * w for w in wq.values())) or 1.0
    lim = common * len(ix.funcs)
    dot = Counter()
    for g, w in wq.items():
        p = ix._fpost.get(g)
        if not p or len(p) > lim:
            continue
        for f in p:
            if f in exclude:
                continue
            if ix.fvec[f] is None:
                ix.fvec[f] = ix.fweights(ix.feats[f])
                ix.fnorm[f] = math.sqrt(sum(x * x for x in ix.fvec[f].values())) or 1.0
            m = min(w, ix.fvec[f][g])
            dot[f] += m * m
    return sorted(((d / (nq * ix.fnorm[f]), f) for f, d in dot.items() if d > 0), key=lambda x: (-x[0], x[1]))


def runs(ix, q, min_run, exclude=()):
    """Maximal stretches of q of at least min_run instructions that a matched function holds as they
    are -> [(qi, n, f, fj, others)] longest first, without overlap in q; `others` counts the other
    functions holding the same stretch."""
    found = {}
    for i in range(len(q) - KGRAM + 1):
        p = ix.post.get(tuple(q[i:i + KGRAM]))
        if not p or len(p) > POSTING_CAP:
            continue
        for f, j in p:
            if f in exclude:
                continue
            s = ix.seqs[f]
            if i > 0 and j > 0 and q[i - 1] == s[j - 1]:
                continue                                    # not left-maximal: found from an earlier start
            n = KGRAM
            while i + n < len(q) and j + n < len(s) and q[i + n] == s[j + n]:
                n += 1
            if n >= min_run:
                found.setdefault((i, n), []).append((f, j))
    out, taken = [], set()
    for (i, n), hits in sorted(found.items(), key=lambda x: (-x[0][1], x[0][0])):
        span = set(range(i, i + n))
        if len(span & taken) * 2 > n:
            continue
        taken |= span
        f, j = hits[0]
        out.append((i, n, f, j, len({h[0] for h in hits}) - 1))
    return sorted(out)


# ---------------------------------------------------------------------------------------------
# source lines of a matched function, from our object's line records

_OBJ = {}


def _proc_lines(cfg, mod_src, sym):
    """(proc offset, [(offset, file, line)] of the function's line records) from the cached object, or None."""
    from . import omf
    obj = cfg.obj_for(mod_src)
    if not os.path.exists(obj):
        return None
    if obj not in _OBJ:
        try:
            _OBJ[obj] = omf.load(obj)[0]
        except Exception:
            _OBJ[obj] = None
    o = _OBJ[obj]
    if o is None:
        return None
    # a public by its mangled name, its length from the debug record at the same place; a static by its name
    pub = o.publics.get(sym)
    hit = None
    if pub is not None:
        hit = next(((s, off, ln) for s, off, ln, name in o.procs if s is pub[0] and off == pub[1]), None)
    if hit is None:
        hit = next(((s, off, ln) for s, off, ln, name in o.procs if name == sym), None)
    if hit is None:
        return None
    sec, off, ln = hit
    lines = sorted((x[1], x[2], x[3]) for x in o.lines if x[0] is sec and off <= x[1] < off + ln)
    return off, lines


def _span(lines, lo, hi, main):
    """The line numbers of the records in [lo, hi) (and the one in force at lo) as `L12-18`, with the
    file named when it is not the function's own."""
    got = [(f, l) for o, f, l in lines if lo <= o < hi]
    before = [(f, l) for o, f, l in lines if o <= lo]
    if before:
        got.append(before[-1])
    if not got:
        return "?"
    by = defaultdict(list)
    for f, l in got:
        by[f].append(l)
    parts = []
    for f, ls in by.items():
        name = "" if os.path.basename(f.replace("\\", "/")).lower() == os.path.basename(main).lower() else \
            os.path.basename(f.replace("\\", "/")) + ":"
        parts.append("%sL%d-%d" % (name, min(ls), max(ls)) if min(ls) != max(ls) else "%sL%d" % (name, min(ls)))
    return ", ".join(parts)


def where(cfg, ix, f, srcs, lo=None, hi=None):
    """`file Lx-y` for matched function f (its whole span, or the original's address range [lo, hi))."""
    va, size, mod, sym = ix.funcs[f]
    path = srcs.get(mod)
    rel = os.path.relpath(path, cfg.root) if path else mod
    pl = _proc_lines(cfg, path, sym) if path else None
    if pl is None:
        return "%s (no line records: run `ssm scan` or `ssm tu` on it)" % rel
    off, lines = pl
    if lo is None:
        return "%s %s" % (rel, _span(lines, off, off + size, path))
    return "%s %s" % (rel, _span(lines, off + (lo - va), off + (hi - va), path))


# ---------------------------------------------------------------------------------------------

def resolve(cfg, src, what):
    """The open function's (va, size of the original, symbol) from state/: an address, or a name in FILE."""
    from . import asm, scan as scanmod
    rows = state_rows(cfg)
    mod = os.path.splitext(os.path.relpath(os.path.abspath(src), cfg.src))[0].replace(os.sep, "/")
    if re.match(r"0x[0-9a-fA-F]+$", what):
        va = int(what, 16)
        hit = [r for r in rows if len(r) >= 5 and r[0] != "-" and int(r[0], 16) == va]
        sym = hit[0][4] if hit else what
    else:
        mine = [r for r in rows if len(r) >= 5 and r[3] == mod and r[0] != "-"]
        hit = [r for r in mine if asm.pretty(r[4]) == what or asm.pretty(r[4]).endswith("::" + what)] or \
              [r for r in mine if what in asm.pretty(r[4])]
        if len({r[0] for r in hit}) != 1:
            return None, ("no single function of %s with an address is named %r (%d candidates); name it by its address"
                          % (mod, what, len({r[0] for r in hit})))
        va, sym = int(hit[0][0], 16), hit[0][4]
    starts = sorted({int(r[0], 16) for r in rows if len(r) >= 3 and r[0] != "-"} |
                    set(scanmod.load_starts(cfg.functions)))
    import bisect
    k = bisect.bisect_right(starts, va)
    end = starts[k] if k < len(starts) else va + 0x1000
    return (va, min(end - va, 0x10000), sym), None


def cmd_similar(cfg, a):
    from . import asm, pe
    t0 = time.time()
    got, why = resolve(cfg, a.file, a.what)
    if got is None:
        print("ssm similar: %s" % why)
        return 2
    va, size, sym = got
    ix = load(cfg)
    if getattr(a, "by", None) == "flow":
        return _by_flow(cfg, a, ix, va, size, sym, t0)
    image = pe.Image(cfg.exe)
    ins = asm.disasm(image.bytes_at(va, size), va)
    qa = [x[0] for x in ins]
    q = ix.encode([x[1] for x in ins])
    srcs = _sources(cfg)
    mine = {f for f, x in enumerate(ix.funcs) if x[0] == va}
    print("%s at 0x%08x: %d instructions of the original (to the next known start, 0x%08x); against %d matched "
          "functions" % (asm.pretty(sym), va, len(q), va + size, len(ix.funcs)))
    by = getattr(a, "by", None) or "both"
    rr = rank(ix, q, mine)
    fr = rank_features(ix, features(ins, symbol_names(cfg)), mine) if ix.feats is not None else []
    rpos = {f: k for k, (_, f) in enumerate(rr)}
    fpos = {f: k for k, (_, f) in enumerate(fr)}
    rsc, fsc = dict((f, s) for s, f in rr), dict((f, s) for s, f in fr)
    if by == "runs":
        rows = [f for _, f in rr[:a.n]]
    elif by == "features":
        rows = [f for _, f in fr[:a.n]]
    else:
        rows = []
        for f in [f for _, f in rr[:a.n]] + [f for _, f in fr[:a.n]]:
            if f not in rows:
                rows.append(f)
    print("  %-7s %-7s %-9s (runs: rare 6-instruction runs shared; features: callees, fields, constants, instructions"
          " by register class, branches, no order)" % ("runs", "feat.", "from"))
    if not rows:
        print("  no matched function shares a run of %d instructions or a rare feature with it" % KGRAM)
    for f in rows:
        fva, fsize, mod, fsym = ix.funcs[f]
        i, j, n = longest(q, ix.seqs[f])
        fa = ix.addrs[f]
        inr, inf = rpos.get(f, 1 << 30) < a.n, fpos.get(f, 1 << 30) < a.n
        tag = "both" if inr and inf else "runs" if inr else "features"
        print("  %6s  %6s  %-9s %-44s 0x%08x %5d ins.  longest run %d: 0x%08x-0x%08x here, 0x%08x-0x%08x there"
              % ("%.1f%%" % (100 * rsc[f]) if f in rsc else "-", "%.3f" % fsc[f] if f in fsc else "-",
                 "%s #%d" % (tag, (rpos[f] if tag != "features" else fpos[f]) + 1), asm.pretty(fsym)[:44], fva,
                 len(ix.seqs[f]), n, qa[i] if n else va, _end(qa, i + n, va + size) if n else va,
                 fa[j] if n else fva, _end(fa, j + n, fva + fsize) if n else fva))
        print("          %s%s" % (where(cfg, ix, f, srcs), "; the run: %s" % where(cfg, ix, f, srcs, fa[j], _end(fa, j + n, fva + fsize)).split(" ", 1)[1]
                                   if n else ""))
    rs = runs(ix, q, a.min_run, mine)
    print("runs shared with matched code (at least %d instructions): %d, covering %d of %d instructions"
          % (a.min_run, len(rs), sum(n for _, n, _, _, _ in rs), len(q)))
    for i, n, f, j, others in rs[:a.runs]:
        fva, fsize, mod, fsym = ix.funcs[f]
        fa = ix.addrs[f]
        print("  0x%08x-0x%08x %3d instructions  in %s at 0x%08x: %s%s"
              % (qa[i], _end(qa, i + n, va + size), n, asm.pretty(fsym)[:48], fa[j],
                 where(cfg, ix, f, srcs, fa[j], _end(fa, j + n, fva + fsize)),
                 " (and %d other function%s)" % (others, "" if others == 1 else "s") if others else ""))
    if len(rs) > a.runs:
        print("  ... %d more (--runs N)" % (len(rs) - a.runs))
    print("(%.1fs)" % (time.time() - t0))
    return 0


def _end(addrs, k, default):
    return addrs[k] if k < len(addrs) else default


def _by_flow(cfg, a, ix, va, size, sym, t0):
    """The third score: matched functions sharing RARE expression features (BSim varnode hashes, by `kuna
    signatures`) with the open function's original, whatever registers either got; each shared feature with
    the source lines of the matched function that produce it (an inline's expansion shows here)."""
    from . import asm, flow
    why = flow.missing(cfg)
    if why:
        print("ssm similar --by flow: " + why)
        return 2
    protos = flow.symbols_file(cfg)
    feats = flow.load_index(cfg, ix.funcs, _key(cfg), symbols=protos)
    row = flow.original(cfg, [(va, size)], symbols=protos)[(va, size)]
    if row.get("error"):
        print("kuna could not sign the original at 0x%08x: %s" % (va, row["error"]))
        return 2
    texts = {}
    query = Counter()
    for f in row.get("debug") or []:
        if f["kind"] == "varnode" and f.get("op"):
            h = int(f["hash"], 16)
            query[h] += 1
            texts.setdefault(h, (f["op"]["address"], f["op"]["text"]))
    mine = {f for f, x in enumerate(ix.funcs) if x[0] == va}
    ranked = flow.rank_flow(feats, query, mine)
    srcs = _sources(cfg)
    names = {addr: asm.pretty(s) for addr, s in symbol_names(cfg).items()}
    print("%s at 0x%08x: %d expression features of the original (%d distinct); against %d matched functions"
          % (asm.pretty(sym), va, sum(query.values()), len(query), len(ix.funcs)))
    print("  flow score: the rarity-weighted share of its expression features a matched function computes too "
          "(a feature more than 2%% of the functions compute is left out)")
    if not ranked:
        print("  no matched function computes one of its rare expression features")
    for score, f, shared in ranked[:a.n]:
        fva, fsize, mod, fsym = ix.funcs[f]
        print("  %5.1f%%  %-48s 0x%08x  %d shared  %s" % (100 * score, asm.pretty(fsym)[:48], fva, len(shared),
                                                          where(cfg, ix, f, srcs)))
        for wt, h in shared[:a.runs if a.runs < 6 else 6]:
            at, text = texts[h]
            there = feats[f][h][1]
            print("          %-70s here %s, there 0x%08x %s" % (flow._name(text, names)[:70], at, there,
                                                              where(cfg, ix, f, srcs, there, there + 1).split(" ", 1)[1]))
    print("(%.1fs)" % (time.time() - t0))
    return 0
