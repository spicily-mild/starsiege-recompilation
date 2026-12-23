"""Does ours COMPUTE what the original computes?  `ssm diff FILE NAME --flow`, `ssm next --flow`,
`ssm similar --by flow`.

The method is BSim's (Ghidra's signature engine, as ported to kuna: `kuna signatures`).  A function is
lifted to p-code, run through the `normalize` action (SSA, copy propagation, no types), and every value
it computes gets a 32-bit hash of the operation that makes it, its size, the constants it uses and,
three steps deep, the hashes of its inputs.  Registers, stack slots and instruction order do not enter
a hash; neither does block layout.  Each basic block gets one more hash (its in- and out-degree, its
neighbours', the true/false sense of the edges into it, the calls in it), and each op that roots a
statement (CALL, STORE, CBRANCH, RETURN) a hash of itself and the one before it.  Two functions that
compute the same values with the same control flow have the same multiset of hashes, whatever
registers or schedule the compiler chose.

The two sides are signed under the same conditions.  The original is signed in the shipped image.
Ours is placed into a scratch copy of the image at the original's address, every relocated operand
filled with the ORIGINAL's address of its symbol (`state/symbols.tsv`, the resolver's), so a call
reaches the same callee with the same prototype and a global is the same constant.  An operand whose
symbol has no known address gets a private fake address and is reported (`unresolved`).  Ours may be
longer than the original's room and then overwrites the start of what follows: harmless when that is
not signed in the same image, so the functions are batched into images in which no two patched ranges
overlap and none calls another (`groups`).

Both sides are signed under the same prototypes (`symbols_file`, kuna's `--symbols`): every function
address state/ knows with its Borland linker name, which kuna parses into the calling convention and
the parameter list, and for ours the return kind, the implicit `this` and a static's list from the
object's own -v records.  The function itself is lifted under its prototype (a `bool` result is AL, not
EAX with stale upper bytes), and a call to a declared callee passes exactly its arguments (no dead
EAX/EDX/ECX).

What a difference says:
  count        the same value computed on both sides, a different number of times: "the original
               computes LOAD( .. + 0x8 ) twice, ours once" (it re-reads, we cache) or the reverse.  A count
               of arithmetic alone (`EAX + 0x314`) is which address the source names once.
  only         a value one side computes and the other does not.  A difference propagates to every
               value computed from it (three steps), so the features whose inputs all exist on the other
               side are listed first (`root`); the others inherit theirs.
  blocks       the per-block hashes alone: equal means the same control-flow graph up to layout (the
               same blocks by degree and calls, the same edges with the same true/false sense).
Set aside before the verdict, and said as such:
  unresolved   features over an operand whose symbol has no known original address (ours has a fake
               one), the original's features that are the same rendering with an address in its place
               (whose address is then named as the symbol's probable one), and what reads either.
  frame        differing features whose renderings, once stack offsets are masked (`ESP + -0x64`
               against `ESP + -0x60`), occur as often on both sides: a local sits elsewhere.  Only such:
               `same up to the frame`.
  indirect     a pair equal once each indirect call's argument list is masked, differing there only as
               kuna's guesses do (a register one side passes and the other not, or a bare EAX/EDX/ECX): a
               call through a pointer has no prototype, and kuna passes the registers it finds there.
               Only such pairs: `same up to indirect-call arguments`.
  callees      BSim does not hash a call's target: the direct callees are compared apart, one per call,
               and a `same` verdict with other callees says `other callees`.

Measured on 2026-12-01 (HANDOFF.md): of matched functions with
different code, 46% under 32 bytes share their expression features with another, 9% at 64 to 128 bytes,
2% above 256: below about 64 bytes an equal vector says little.
"""
import hashlib
import json
import os
import re
import struct
import subprocess
import tempfile
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor

from .omf import ABS, REL

SETTINGS = 0x09            # BSim's 0x49 without SIG_DONOTUSE_CONST: field offsets and globals are in the hashes
VERSION = 3
CHUNK = 40                 # functions per kuna process
GAP = 16                   # bytes kept between two patched ranges of one image
_FAKE = 0x7F000000
_HEX8 = re.compile(r"0x([0-9a-f]{8})\b")
_STACKREF = re.compile(r"ESP \+ S|stack\[S\]")
_FAKERE = re.compile(r"0x7f0[0-9a-f]{5}\b")       # a fake address `link` gave an operand with no known original address


def _frame(text):
    """A rendering with stack offsets masked."""
    text = re.sub(r"ESP \+ -?0x[0-9a-f]+", "ESP + S", text)
    return re.sub(r"stack\[-?0x[0-9a-f]+\]", "stack[S]", text)


def _args(text):
    """A rendering with the argument list of every indirect call masked: `CALLIND LOAD( .. )( a, b )` ->
    `CALLIND LOAD( .. )(*)`.  A direct call's list is the callee's declared one (`symbols_file`) and is kept."""
    def balanced(j):
        depth = 0
        while j < len(text):
            depth += text[j] == "("
            depth -= text[j] == ")"
            j += 1
            if depth == 0:
                break
        return j
    out, i = [], 0
    for m in re.finditer(r"CALLIND ", text):
        if m.start() < i:
            continue
        j = m.end()
        while j < len(text) and text[j] not in "( ":
            j += 1                                   # the target: a name, an address, or the head of an expression
        if j < len(text) and text[j] == "(":
            k = balanced(j)                          # CALLIND LOAD( .. )( .. ): the target's own parentheses first
            if k < len(text) and text[k] == "(":
                j = k
        if j >= len(text) or text[j] != "(":
            continue
        out.append(text[i:j] + "(*)")
        i = balanced(j)
    out.append(text[i:])
    return "".join(out)


def _arglists(text):
    """[[argument, ..]] of each indirect call in a rendering, in order (top-level commas split them)."""
    masked = _args(text)
    out, i, j = [], 0, 0
    while True:
        k = masked.find("(*)", j)
        if k < 0:
            return out
        i += k - j                              # the same prefix in the unmasked text
        depth, e = 0, i
        while e < len(text):
            depth += text[e] == "("
            depth -= text[e] == ")"
            e += 1
            if depth == 0:
                break
        inner, parts, d, s = text[i + 1:e - 1], [], 0, 0
        for p, ch in enumerate(inner):
            d += ch == "("
            d -= ch == ")"
            if ch == "," and d == 0:
                parts.append(inner[s:p].strip())
                s = p + 1
        parts.append(inner[s:].strip())
        out.append([p for p in parts if p])
        i, j = e, k + 3


_REG = re.compile(r"^(EAX|EDX|ECX)$")


def _dead_only(ta, tb):
    """Do two renderings equal up to their indirect calls' argument lists differ there only as kuna's guesses
    do: a register argument one side has and the other lacks (at the end of a list), or a bare EAX/EDX/ECX
    against something else?  Two different values in one place (0x7 against 0x8) are a real argument."""
    la, lb = _arglists(ta), _arglists(tb)
    if len(la) != len(lb):
        return False
    for x, y in zip(la, lb):
        for k in range(min(len(x), len(y))):
            if x[k] != y[k] and not (_REG.match(x[k]) or _REG.match(y[k])):
                return False
    return True


def missing(cfg):
    """Why the kuna binary cannot be used, or None."""
    path = getattr(cfg, "kuna", None)
    if not path or not os.path.isfile(path) or not os.access(path, os.X_OK):
        return ("kuna not found at %s: build it or set the `kuna` key in ssm.json; "
                "nothing else of ssm needs it" % path)
    return None


def _kuna_id(cfg):
    st = os.stat(cfg.kuna)
    return "%d-%d" % (st.st_size, int(st.st_mtime))


# ---------------------------------------------------------------------------------------------
# ours, as it would sit at the original's address

_STATEFN = {}


def state_functions(cfg):
    """{linker name: original address} for every function state/functions.tsv places (MATCH, REF or DIFF) at
    exactly one address.  state/symbols.tsv lists only what matched code agrees on, so a DIFF or REF callee
    (`ssVehicleStatsFitCaps`, DIFF at 0x00479eb4) is missing there although its address is as well known: a
    call to it is linked to that address, not a fake one, and both sides name and type it alike (the symbols
    file kuna gets lists the same rows).  Code only: data symbols are not rows of functions.tsv."""
    from . import cli
    path = os.path.join(cfg.state, "functions.tsv")
    try:
        st = os.stat(path)
    except OSError:
        return {}
    key = (path, st.st_size, int(st.st_mtime))
    if key not in _STATEFN:
        at = defaultdict(set)
        for va, status, _, _, name, _ in cli.read_state(path):
            if va is not None and status in ("MATCH", "REF", "DIFF"):
                at[name].add(va)
        _STATEFN.clear()
        _STATEFN[key] = {name: next(iter(vas)) for name, vas in at.items() if len(vas) == 1}
    return _STATEFN[key]


_DATARANGES = {}


def data_ranges(cfg):
    """{(module label, segment): (lo, hi)}: where state/data.tsv says the original keeps each module's data."""
    path = os.path.join(cfg.state, "data.tsv")
    try:
        st = os.stat(path)
    except OSError:
        return {}
    key = (path, st.st_size, int(st.st_mtime))
    if key not in _DATARANGES:
        out = {}
        with open(path) as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 4 and p[0].startswith("0x"):
                    lo = int(p[0], 16)
                    out[(p[2], p[3])] = (lo, lo + int(p[1]))
        _DATARANGES.clear()
        _DATARANGES[key] = out
    return _DATARANGES[key]


def _string_at(sec, addend):
    """The NUL-terminated string literal (its bytes and the NUL) that starts at sec+addend, or None."""
    d = sec.data
    if not 0 <= addend < len(d) or (addend > 0 and 32 <= d[addend - 1] < 127):
        return None
    k = addend
    while k < len(d) and (32 <= d[k] < 127 or d[k] in (9, 10, 13)):
        k += 1
    if k == addend or k >= len(d) or d[k] != 0:
        return None
    return bytes(d[addend:k + 1])


def _pool_address(image, s, rng):
    """The one address in the original's range rng where the string s starts (at a NUL or the range's start),
    or None when it occurs there no time or more than once."""
    lo, hi = rng
    mem, b = image.mem, image.base
    hits = []
    k = mem.find(s, lo - b, hi - b)
    while k >= 0:
        if k == lo - b or not 32 <= mem[k - 1] < 127:
            hits.append(k + b)
            if len(hits) > 1:
                return None
        k = mem.find(s, k + 1, hi - b)
    return hits[0] if hits else None


def link(unit, va, symbols, resolver, functions=None, ranges=None):
    """The unit's bytes at va with every fixup filled with the original's address of its target (as
    `asm.linked`, but strict) -> (bytes, unresolved [(offset in unit, symbol, the fake address it got)], call
    destinations).  `functions` (`state_functions`): the addresses of open functions, for a callee that
    `symbols` (what matched code agrees on) does not list.

    An operand into the file's own data has no symbol: it gets the base the matched functions' operands imply
    (`Resolver.segbase`) plus its offset in our segment.  Where our string pool is laid out otherwise than the
    original's (a DIFF function in a file whose data differs), that lands on another literal, and a call ours
    makes too reads as one only the original makes.  With `ranges` (`data_ranges`): an operand at a string
    literal whose bytes are not the original's there is linked to the one place in the module's data range
    (state/data.tsv) where the original has that string, if it has it at exactly one; otherwise left as it is."""
    from .asm import pretty
    d = bytearray(unit.data())
    unresolved, calls = [], set()
    fake = _FAKE
    for (o, kind, target, addend) in unit.fixups():
        if kind not in (ABS, REL):
            continue
        base = None
        if isinstance(target, str):
            key = target
        elif target.virtual:
            key = target.name
        else:
            key = None
            if resolver is not None and target.is_code:
                t = resolver.at.get((unit.obj.label, target.index, addend))
                if t is not None:
                    key = t.name
                    base = (t.va - addend) if t.va is not None else None
                elif target is unit.sec and unit.off <= addend < unit.off + unit.size:
                    base = va - unit.off
            elif resolver is not None:
                c = resolver.segbase.get((unit.obj.label, target.name))
                if c:
                    base = c.most_common(1)[0][0]
                rng = ranges.get((unit.obj.label, target.name)) if ranges and kind == ABS and target.cls != "BSS" else None
                s = _string_at(target, addend) if rng else None
                img = getattr(resolver, "image", None)
                if s and img is not None and (base is None or img.bytes_at(base + addend, len(s)) != s):
                    at = _pool_address(img, s, rng)
                    if at is not None:
                        base = at - addend
            if key is None:
                key = "%s+0x%x" % (target.name, addend)
        if base is None:
            base = symbols.get(key)
        if base is None and functions and isinstance(key, str):
            base = functions.get(key)
        if base is None:
            fake += 0x1000
            base = fake - addend
            unresolved.append((o, pretty(key) if isinstance(key, str) else str(key), fake))
        dest = (base + addend) & 0xFFFFFFFF
        if kind == REL and o > 0 and d[o - 1] == 0xE8:
            calls.add(dest)
        val = dest if kind == ABS else (dest - (va + o + 4)) & 0xFFFFFFFF
        struct.pack_into("<I", d, o, val)
    return bytes(d), unresolved, calls


def line_table(unit):
    """[(offset in unit, file, line)] from the object's line records, sorted."""
    out = [(off - unit.off, f, ln) for sec, off, f, ln in getattr(unit.obj, "lines", ()) if sec is unit.sec
           and unit.off <= off < unit.off + unit.size]
    return sorted(out)


def line_at(table, off, main=None):
    """`L12` (or `file.h:L12` for another file) for an offset into our function."""
    import bisect
    k = bisect.bisect_right([t[0] for t in table], off) - 1
    if k < 0:
        return ""
    _, f, ln = table[k]
    name = os.path.basename(f.replace("\\", "/"))
    if main and name.lower() == os.path.basename(main).lower():
        return "L%d" % ln
    return "%s:L%d" % (name, ln)


# ---------------------------------------------------------------------------------------------
# the prototypes both sides are signed under

def _obj_protos(path):
    """({symbol: dict(ret, this, conv, args)}, [(type name, size, kind)]) for one object, from its -v records:
    a public function by its mangled name, a static by the name the records give it; the enumerations and
    classes it knows, for a name that passes one by value."""
    from . import omf
    keep, omf.KEEP_TYPES = omf.KEEP_TYPES, True
    try:
        objs = omf.load(path)
    except (OSError, ValueError, struct.error, IndexError):
        return {}, []
    finally:
        omf.KEEP_TYPES = keep
    out, named = {}, []
    for o in objs:
        if not o.types:
            continue
        types = omf.Types(o.types)
        named += types.named(o.names or [])
        at = {}
        for name, (sec, off) in o.publics.items():
            at.setdefault((sec, off), name)
        for sec, off, size, name in o.procs:
            p = types.proc(o.proctypes.get((sec, off), 0))
            if p is None:
                continue
            for n in {at.get((sec, off)), name} - {None}:
                out.setdefault(n, p)
    return out, named


def _line(va, name, p):
    """One line of the symbols file: the address and the linker name, then what the name does not say."""
    words = ["0x%08x" % va, name]
    if p:
        if p["ret"]:
            words.append("ret=" + p["ret"])
        words.append("this=%d" % p["this"])
        args = p["args"]
        if p["conv"] and all(args) and ("$q" not in name or any(a.startswith("s") for a in args)):
            words += ["conv=" + p["conv"], "args=" + ",".join(args)]
    return " ".join(words)


def symbols_file(cfg, log=None):
    """The `kuna signatures --symbols` file for this checkout's state/: every function address state/ knows
    (the runtime library's included) with its linker name, and for ours the return kind, the implicit `this`
    and, where the name encodes no parameters (a static), the convention and parameter list, all from the
    object's own -v records.  Written once per state/ and set of objects, under the checkout's scratch."""
    from . import cli
    from concurrent.futures import ProcessPoolExecutor
    import multiprocessing as mp
    fpath = os.path.join(cfg.state, "functions.tsv")
    rows = cli.read_state(fpath)
    mods = sorted({m for _, st, _, m, _, _ in rows if "/" in m and st in ("MATCH", "REF", "DIFF")})
    objs = [os.path.join(cfg.obj, m + ".obj") for m in mods]
    h = hashlib.sha1(b"%d " % VERSION)
    with open(fpath, "rb") as f:
        h.update(f.read())
    for p in objs:
        try:
            st = os.stat(p)
            h.update(("%s %d %d\n" % (p, st.st_size, int(st.st_mtime))).encode())
        except OSError:
            h.update(("%s -\n" % p).encode())
    out = os.path.join(_cache(cfg), "symbols-%s.txt" % h.hexdigest()[:16])
    if os.path.exists(out):
        return out
    t0 = time.time()
    with ProcessPoolExecutor(os.cpu_count(), mp_context=mp.get_context("fork")) as ex:
        got = list(ex.map(_obj_protos, objs, chunksize=8))
    protos = {m: g[0] for m, g in zip(mods, got)}
    sizes = {}
    for _, named in got:
        for name, n, kind in named:
            if "<" not in name and " " not in name:
                sizes.setdefault(name, (n, kind))
    rank = {"MATCH": 0, "REF": 1, "DIFF": 2}
    best = {}
    for va, st, _, m, name, _ in rows:
        if va is None or st not in rank:
            continue
        if va not in best or rank[st] < best[va][0]:
            best[va] = (rank[st], m, name)
    from . import pe
    for va, (_, _, names) in pe.Image(cfg.exe).import_thunks().items():
        best.setdefault(va, (3, None, names[0]))        # the import thunks, named by the image's import directory
    lines = [_line(va, name, protos.get(m, {}).get(name)) for va, (_, m, name) in sorted(best.items())]
    lines += ["type %s %d %s" % (name, n, kind) for name, (n, kind) in sorted(sizes.items())]
    for d in os.listdir(_cache(cfg)):
        if d.startswith("symbols-") and d.endswith(".txt"):
            os.unlink(os.path.join(_cache(cfg), d))
    with open(out + ".tmp", "w") as f:
        f.write("".join(l + "\n" for l in lines))
    os.replace(out + ".tmp", out)
    if log:
        log("flow: wrote %d prototypes (%d with records) in %.1fs" % (
            len(lines), sum(" this=" in l for l in lines), time.time() - t0))
    return out


def _digest(path):
    if not path:
        return "-"
    with open(path, "rb") as f:
        return hashlib.sha1(f.read()).hexdigest()[:16]


# ---------------------------------------------------------------------------------------------
# kuna

def _run(cfg, exe, items, settings, debug, tmp, symbols=None):
    """One kuna process over items [(va, size)] -> {va: row}."""
    defs = os.path.join(tmp, "defs-%x.txt" % items[0][0])
    addrs = os.path.join(tmp, "addrs-%x.txt" % items[0][0])
    out = os.path.join(tmp, "out-%x.json" % items[0][0])
    with open(defs, "w") as f:
        f.write("".join("0x%x-0x%x\n" % (va, va + max(1, size)) for va, size in items))
    with open(addrs, "w") as f:
        f.write("".join("0x%x\n" % va for va, _ in items))
    cmd = [cfg.kuna, "signatures", exe, "--settings", "0x%x" % settings, "--define-function", "@" + defs,
           "--addr", "@" + addrs, "-o", out] + (["--debug"] if debug else []) + (["--symbols", symbols] if symbols else [])
    r = subprocess.run(cmd, capture_output=True, text=True)
    rows = {}
    if r.returncode == 0 and os.path.exists(out):
        with open(out) as f:
            doc = json.load(f)
        for row in doc.get("functions", []):
            rows[int(row["address"], 16)] = row
    for va, size in items:
        rows.setdefault(va, {"address": "0x%08x" % va, "error": "kuna failed: %s" % (r.stderr.strip()[-300:] or r.returncode),
                             "features": [], "count": 0})
    return rows


def sign(cfg, exe, items, settings=SETTINGS, debug=True, jobs=4, symbols=None):
    """{va: kuna's row} for items [(va, size)] of the image at exe, in parallel kuna processes; `symbols`: the
    prototypes file (`symbols_file`)."""
    items = sorted(set(items))
    if not items:
        return {}
    chunks = [items[k:k + CHUNK] for k in range(0, len(items), CHUNK)]
    out = {}
    with tempfile.TemporaryDirectory(prefix="ssm-flow-", dir=cfg.work if os.path.isdir(cfg.work) else None) as tmp:
        with ThreadPoolExecutor(min(jobs, len(chunks))) as ex:
            for got in ex.map(lambda c: _run(cfg, exe, c, settings, debug, tmp, symbols), chunks):
                out.update(got)
    return out


def _cache(cfg):
    d = os.path.join(cfg.work, "flow")
    os.makedirs(d, exist_ok=True)
    return d


def original(cfg, items, settings=SETTINGS, jobs=4, symbols=None):
    """The original's rows for [(va, size)], cached per function under the image, kuna, settings and prototypes."""
    st = os.stat(cfg.exe)
    tag = hashlib.sha1(("%d %d %s %x %d %s" % (st.st_size, int(st.st_mtime), _kuna_id(cfg), settings, VERSION,
                                             _digest(symbols))).encode()
                       ).hexdigest()[:16]
    d = os.path.join(_cache(cfg), "orig-" + tag)
    os.makedirs(d, exist_ok=True)
    out, todo = {}, []
    for va, size in set(items):
        p = os.path.join(d, "%08x-%x.json" % (va, size))
        if os.path.exists(p):
            with open(p) as f:
                out[(va, size)] = json.load(f)
        else:
            todo.append((va, size))
    by_size = defaultdict(list)
    for va, size in todo:
        by_size[va].append(size)
    # one size per address per kuna process (a define-function is per address)
    while by_size:
        batch = [(va, sizes.pop()) for va, sizes in by_size.items()]
        by_size = {va: s for va, s in by_size.items() if s}
        got = sign(cfg, cfg.exe, batch, settings, True, jobs, symbols)
        for va, size in batch:
            row = got[va]
            out[(va, size)] = row
            if not str(row.get("error") or "").startswith("kuna failed"):
                with open(os.path.join(d, "%08x-%x.json" % (va, size)), "w") as f:
                    json.dump(row, f)
    return out


def groups(items):
    """Split [(key, va, data, calls, room)] into images: no two patched ranges overlap (GAP apart), and no
    function calls another of its image."""
    out = []
    for it in sorted(items, key=lambda x: x[1]):
        _, va, data, calls, room = it
        lo, hi = va, va + max(len(data), room)
        for g in out:
            if all(hi + GAP <= o_lo or o_hi + GAP <= lo for o_lo, o_hi, _ in g["ranges"]) and \
                    not any(o_lo <= c < o_hi for o_lo, o_hi, _ in g["ranges"] for c in calls) and \
                    not any(lo <= c < hi for c in g["calls"]):
                break
        else:
            g = {"ranges": [], "calls": set(), "items": []}
            out.append(g)
        g["ranges"].append((lo, hi, it[0]))
        g["calls"] |= set(calls)
        g["items"].append(it)
    return [g["items"] for g in out]


def _file_offset(image, va):
    for name, sva, vsize, rsize, roff in image.sections:
        if sva <= va < sva + rsize:
            return roff + (va - sva)
    return None


def ours(cfg, image, items, settings=SETTINGS, jobs=4, stats=None, symbols=None):
    """Our rows: items [(key, va, data, calls, room)], each signed with data placed at va in a scratch copy of
    the image (batched by `groups`) -> {key: row}.  Cached by the bytes, the address and the settings."""
    d = os.path.join(_cache(cfg), "ours")
    os.makedirs(d, exist_ok=True)
    kid = "%s %s" % (_kuna_id(cfg), _digest(symbols))
    out, todo = {}, []
    for it in items:
        key, va, data, calls, room = it
        h = hashlib.sha1(b"%d %x %x %s %d " % (VERSION, va, settings, kid.encode(), len(data)) + data).hexdigest()
        p = os.path.join(d, h + ".json")
        if os.path.exists(p):
            with open(p) as f:
                out[key] = json.load(f)
        else:
            todo.append((it, p))
    if not todo:
        return out
    with open(cfg.exe, "rb") as f:
        raw = f.read()
    paths = dict((it[0], p) for it, p in todo)
    gs = groups([it for it, _ in todo])
    if stats is not None:
        stats["images"] = stats.get("images", 0) + len(gs)
    t0 = time.time()
    with tempfile.TemporaryDirectory(prefix="ssm-flowimg-", dir=cfg.work if os.path.isdir(cfg.work) else None) as tmp:
        jobsets = []
        for n, g in enumerate(gs):
            buf = bytearray(raw)
            for key, va, data, calls, room in g:
                fo = _file_offset(image, va)
                buf[fo:fo + len(data)] = data
            exe = os.path.join(tmp, "img-%d.exe" % n)
            with open(exe, "wb") as f:
                f.write(buf)
            jobsets.append((exe, g))
        for exe, g in jobsets:
            got = sign(cfg, exe, [(va, len(data)) for _, va, data, _, _ in g], settings, True, jobs, symbols)
            for key, va, data, calls, room in g:
                row = got[va]
                out[key] = row
                if not str(row.get("error") or "").startswith("kuna failed"):
                    with open(paths[key], "w") as f:
                        json.dump(row, f)
    if stats is not None:
        stats["kuna_seconds"] = stats.get("kuna_seconds", 0) + time.time() - t0
    return out


# ---------------------------------------------------------------------------------------------
# the comparison

def _bag(row):
    return Counter({int(h, 16): n for h, n in row.get("features", [])})


def _origins(row):
    by = defaultdict(list)
    for f in row.get("debug", []) or []:
        by[int(f["hash"], 16)].append(f)
    return by


def _name(text, names):
    """Addresses in a rendering replaced by the names state/symbols.tsv has for them."""
    if not names:
        return text
    return _HEX8.sub(lambda m: names.get(int(m.group(1), 16), m.group(0)), text)


def _text(f, names):
    op = f.get("op")
    if f["kind"] == "varnode" and op:
        return _name(op["text"], names)
    if f["kind"] == "block":
        if op:
            prev = f.get("prev")
            return _name(op["text"] + (" [after %s]" % prev["text"] if prev else ""), names)
        b = f.get("block") or {}
        roots = ", ".join(r["opcode"] for r in b.get("roots", [])) or "no root op"
        return "block in %s out %s (%s)" % (b.get("in"), b.get("out"), roots)
    if f["kind"] == "copy":
        return "stand-alone copies in a block"
    return f["kind"]


def _closure(org, seeds):
    """seeds and every feature of org that reads one of them, transitively (kuna's `inputs`)."""
    bad = set(seeds)
    grew = True
    while grew:
        grew = False
        for h, fs in org.items():
            if h not in bad and any(int(i, 16) in bad for f in fs for i in f.get("inputs", ())):
                bad.add(h)
                grew = True
    return bad


def _unresolved(oa, ob, only_a, fakes):
    """The features over an operand that has no known original address: ours give it a fake one (`link`), so
    every feature over it differs.  On our side: each feature whose rendering shows a fake address, and what
    reads them.  On the original's: each differing feature whose rendering is one of those with an address in
    the fake one's place, any other that shows that address, and what reads them.  -> (orig hashes, ours
    hashes, {symbol: the original's address it probably has, or None})."""
    seeds_b = {h for h, fs in ob.items() if any(_FAKERE.search(_text(f, None)) for f in fs)}
    if not seeds_b:
        return set(), set(), {}
    pats = []
    for h in seeds_b:
        t = _text(ob[h][0], None)
        pats.append((re.compile("(0x[0-9a-f]+)".join(re.escape(p) for p in _FAKERE.split(t)) + "$"),
                     _FAKERE.findall(t)))
    learned = {}
    seeds_a = set()
    for h in only_a:
        t = _text(oa[h][0], None) if oa.get(h) else ""
        for rx, fk in pats:
            m = rx.match(t)
            if m:
                seeds_a.add(h)
                for k, v in zip(fk, m.groups()):
                    learned.setdefault(int(k, 16), int(v, 16))
                break
    if learned:
        shown = re.compile("|".join("0x%x\\b" % v for v in set(learned.values())))
        seeds_a |= {h for h in only_a if oa.get(h) and shown.search(_text(oa[h][0], None))}
    names = {}
    for k, name in (fakes or {}).items():
        if any(_FAKERE.search(_text(ob[h][0], None)) and ("0x%08x" % k) in _text(ob[h][0], None) for h in seeds_b):
            names[name] = learned.get(k)
    return _closure(oa, seeds_a), _closure(ob, seeds_b), names


def _calls(org):
    """Counter of the direct callees, one per call (by its op's address), named by its target address."""
    seen = {}
    for fs in org.values():
        for f in fs:
            op = f.get("op") or {}
            if op.get("opcode") == "CALL" and op.get("address"):
                m = re.match(r"CALL (\S+?)\(", op.get("text", ""))
                seen[op["address"]] = m.group(1) if m else "?"
    return Counter(seen.values())


def compare(orig_row, our_row, fakes=None):
    """-> dict: same (bool), count [(hash, n_orig, n_ours)], only_orig, only_ours ([hash]), roots
    ({hash} of the varnode features whose inputs the other side has), blocks_same, block diffs, and what is set
    aside before the verdict: features over an operand without an original address (`unres_*`), pairs that
    differ in a stack offset alone (`frame`), pairs that differ in an indirect call's argument list alone
    (`callargs`).  `fakes`: {fake address: symbol} from `link`."""
    a, b = _bag(orig_row), _bag(our_row)
    oa, ob = _origins(orig_row), _origins(our_row)
    only_a = sorted(h for h in a if h not in b)
    only_b = sorted(h for h in b if h not in a)
    ua, ub, unres = _unresolved(oa, ob, only_a, fakes)
    count = sorted((h, a[h], b[h]) for h in a.keys() & b.keys() if a[h] != b[h] and h not in ua and h not in ub)
    unres_a = [h for h in only_a if h in ua]
    unres_b = [h for h in only_b if h in ub]
    only_a = [h for h in only_a if h not in ua]
    only_b = [h for h in only_b if h not in ub]

    def roots(only, mine, other):
        out = set()
        for h in only:
            fs = mine.get(h, [])
            if any(f["kind"] == "varnode" and all(int(i, 16) in other for i in f.get("inputs", [])) for f in fs):
                out.add(h)
        return out

    def form1(orig):
        return Counter(h for h, fs in orig.items() for f in fs if f["kind"] == "block" and not f.get("op"))

    ba, bb = form1(oa), form1(ob)
    # the frame: a feature over a stack address (`ESP + -0x64`) differs when the local sits elsewhere; a pair
    # of differing features whose renderings are equal once stack offsets are masked is that, not a computation
    # (or computed a different number of times at two offsets: `ESP + -0x24` once and `ESP + -0x2c` twice
    # against the reverse); each masked rendering counted over the differing features, equal on both sides
    ma, mb = Counter(), Counter()
    for org, hs, bag, m in ((oa, only_a, a, ma), (ob, only_b, b, mb)):
        for h in list(hs) + [x[0] for x in count]:
            if org.get(h):
                t = _frame(_text(org[h][0], None))
                if _STACKREF.search(t):
                    m[t] += bag[h]
    frame = {t: n for t, n in ma.items() if mb[t] == n}
    framed = sum(frame.values())
    rest_a = [h for h in only_a if not (oa.get(h) and _frame(_text(oa[h][0], None)) in frame)]
    rest_b = [h for h in only_b if not (ob.get(h) and _frame(_text(ob[h][0], None)) in frame)]
    count = [x for x in count if not (oa.get(x[0]) and _frame(_text(oa[x[0]][0], None)) in frame)]
    frame_only = not count and not rest_a and not rest_b and ba == bb and bool(frame)
    # an indirect call's arguments: kuna cannot know the prototype of a call through a pointer, and under
    # Borland's register convention it passes whatever EAX/EDX/ECX hold there (the vtable pointer, a dead
    # value), so a pair of differing features equal once each indirect call's argument list is masked is that,
    # or a real argument: said as such
    xa = Counter(_args(_frame(_text(oa[h][0], None))) for h in rest_a if oa.get(h))
    xb = Counter(_args(_frame(_text(ob[h][0], None))) for h in rest_b if ob.get(h))
    by_a, by_b = defaultdict(list), defaultdict(list)
    for h in rest_a:
        if oa.get(h):
            by_a[_args(_frame(_text(oa[h][0], None)))].append(_frame(_text(oa[h][0], None)))
    for h in rest_b:
        if ob.get(h):
            by_b[_args(_frame(_text(ob[h][0], None)))].append(_frame(_text(ob[h][0], None)))
    callargs = {t: n for t, n in (xa & xb).items() if "(*)" in t and
                any(_dead_only(x, y) for x in by_a[t] for y in by_b[t])}
    rest_a = [h for h in rest_a if not (oa.get(h) and _args(_frame(_text(oa[h][0], None))) in callargs)]
    rest_b = [h for h in rest_b if not (ob.get(h) and _args(_frame(_text(ob[h][0], None))) in callargs)]
    args_only = not frame_only and not count and not rest_a and not rest_b and ba == bb and bool(callargs)
    ca, cb = _calls(oa), _calls(ob)
    return {"callees_orig": ca - cb, "callees_ours": cb - ca, "same": a == b, "frame_only": frame_only,
            "framed": framed, "args_only": args_only, "callargs": callargs,
            "unres_only": not count and not only_a and not only_b and ba == bb and bool(unres_a or unres_b),
            "unres_orig": unres_a, "unres_ours": unres_b, "unres": unres,
            "count": count, "only_orig": only_a, "only_ours": only_b,
            "roots_orig": roots(only_a, oa, b), "roots_ours": roots(only_b, ob, a),
            "frame": frame, "blocks_same": ba == bb, "blocks_orig": sorted((ba - bb).elements()), "blocks_ours": sorted((bb - ba).elements()),
            "n_orig": sum(a.values()), "n_ours": sum(b.values()), "oa": oa, "ob": ob}


def kinds(c, side):
    """Counter of the kinds of one side's differing features."""
    org = c["oa"] if side == "orig" else c["ob"]
    out = Counter()
    for h in c["only_" + side]:
        fs = org.get(h) or [{"kind": "?"}]
        out[fs[0]["kind"]] += 1
    return out


def _where_orig(f):
    op = f.get("op") or {}
    if op.get("address"):
        return op["address"]
    b = f.get("block") or {}
    return b.get("start") or "?"


def _where_ours(f, va, table, main):
    op = f.get("op") or {}
    a = op.get("address") or (f.get("block") or {}).get("start")
    if not a:
        return "?"
    off = int(a, 16) - va
    ln = line_at(table, off, main) if table else ""
    return "+0x%x%s" % (off, " " + ln if ln else "")


def _our_line(f, va, table, main):
    """The line of our main file an op of ours comes from, or None (no op, or a header's inline)."""
    op = f.get("op") or {}
    a = op.get("address") or (f.get("block") or {}).get("start")
    if not a or not table:
        return None
    m = re.match(r"L(\d+)$", line_at(table, int(a, 16) - va, main))
    return int(m.group(1)) if m else None


_REREAD = {}


def reread_sites(main, lines, cfg=None):
    """The locals of ours that hold a member read defined on one of `lines` of the file `main`: the sites of the
    shape kind `reread` (ssm/shapes.py) -> [(name, definition line, [use lines], why unsafe or None)]."""
    from . import shapes, units
    if not main or not lines or not os.path.exists(main):
        return []
    key = (main, os.path.getmtime(main))
    if key not in _REREAD:
        with open(main, encoding="latin-1") as fh:
            text = fh.read()
        _REREAD.clear()
        _REREAD[key] = (text, [i for i in units.items(text) if i.kind == "func"], {})
    text, items, done = _REREAD[key]
    out = []
    for it in items:
        if not any(it.core[0] <= ln <= it.core[1] for ln in lines):
            continue
        if it.core not in done:
            try:
                fn = shapes.Fn(text, it.core[0], it.core[1], cfg)
                fn.types = shapes.Types(cfg, text)
                g = shapes.Gen(fn, ("reread", "rereadunsafe"))
                done[it.core] = [(name, fn.line(fn.t[e[0]].s), [fn.line(fn.t[u].s) for u in uses], why)
                                 for name, n, st, e, grp, uses, why, form in g._reread_sites()
                                 if form is None]       # an address or a reference local loads nothing itself
            except (shapes.ParseError, IndexError, ValueError):
                done[it.core] = []
        out += [s for s in done[it.core] if s[1] in lines]
    return out


def reread_line(sites, main, va, root=None):
    """The words `--flow` adds below a count of a member the original reads more often: the local of ours that
    holds it and the command that tries the reads again."""
    rel = os.path.relpath(main, root) if root else main
    parts = []
    unsafe = False
    for name, dl, ul, why in sites:
        parts.append("`%s` (defined L%d; its other uses %s%s)" % (
            name, dl, ", ".join("L%d" % x for x in sorted(set(ul) - {dl})) or "-", "; between the reads: " + why if why else ""))
        unsafe = unsafe or why is not None
    return "reread: ours holds it in the local %s -- bin/ssm try %s 0x%08x --shapes reread%s" % (
        " or ".join(parts), rel, va, ",rereadunsafe" if unsafe else "")


def findings(c, va, names=None, table=None, main=None, limit=None, cfg=None, rereads=None):
    """The differences in words, most telling first -> [str].  A member the original reads more often than ours is
    followed by a `reread:` line naming our local that holds it (shapes' kind `reread`); `rereads`, a list, gets
    one (count line, sites) per such member."""
    oa, ob = c["oa"], c["ob"]
    out = []
    for h, na, nb in c["count"]:
        fa, fb = (oa.get(h) or [{}]), (ob.get(h) or [{}])
        if fa[0].get("kind") != "varnode":
            continue
        t = _text(fa[0], names)
        opc = (fa[0].get("op") or {}).get("opcode", "")
        arith = opc.startswith(("INT_", "PTR")) and opc not in ("INT_EQUAL", "INT_NOTEQUAL")
        out.append("count: original %d x %s; ours %d -- %s (original at %s; ours at %s)"
                   % (na, t, nb, ("the original computes this address or value again where ours keeps it" if na > nb else
                                  "ours computes this address or value again where the original keeps it") +
                      " (arithmetic, no memory read: which expression the source names once)" if arith else
                      "the original reads or computes it again where ours keeps it" if na > nb else
                      "ours reads or computes it again where the original keeps it",
                      ", ".join(_where_orig(f) for f in fa[:3]), ", ".join(_where_ours(f, va, table, main) for f in fb[:3])))
        if na > nb and opc == "LOAD":
            lines = {x for x in (_our_line(f, va, table, main) for f in fb) if x}
            sites = reread_sites(main, lines, cfg) if lines else []
            if rereads is not None:
                rereads.append((out[-1], sites))
            if sites:
                out.append(reread_line(sites, main, va, getattr(cfg, "root", None)))
    for h, na, nb in c["count"]:
        fa = oa.get(h) or [{}]
        if fa[0].get("kind") == "varnode":
            continue
        out.append("count: %s %s: %d x in the original, %d x in ours" % (fa[0].get("kind", "?"), _text(fa[0], names), na, nb))
    texts_b = Counter(_text(f, names) for h in c["only_ours"] for f in ob.get(h, []))
    texts_a = Counter(_text(f, names) for h in c["only_orig"] for f in oa.get(h, []))
    for side, only, roots, org, other_texts in (("original", c["only_orig"], c["roots_orig"], oa, texts_b),
                                                ("ours", c["only_ours"], c["roots_ours"], ob, texts_a)):
        rows = []
        for h in only:
            for f in org.get(h, [])[:1]:
                if not (f["kind"] == "varnode" or f["kind"] == "block" and f.get("op")) or _frame(_text(f, None)) in c.get("frame", ()) or \
                        _args(_frame(_text(f, None))) in c.get("callargs", ()):
                    continue
                t = _text(f, names)
                rank = 0 if h in roots else 1
                if t in other_texts:
                    rank = 2                       # the same rendering on both sides: the difference is deeper down
                where = _where_orig(f) if side == "original" else _where_ours(f, va, table, main)
                rows.append((rank, where, "only %s: %s%s (at %s)" % (side, t, "" if rank == 0 else
                             " [inherits a difference below]" if rank == 1 else " [same expression, other inputs]", where)))
        out += [r[2] for r in sorted(rows)]
    if not c["blocks_same"]:
        for side, hs, org in (("original", c["blocks_orig"], oa), ("ours", c["blocks_ours"], ob)):
            for h in hs:
                f = (org.get(h) or [{}])[0]
                b = f.get("block") or {}
                roots = "; ".join(_name(r["text"], names) for r in b.get("roots", [])) or "no root op"
                rng = "%s-%s" % (b.get("start"), b.get("stop")) if side == "original" else \
                    _where_ours({"op": {"address": b.get("start")}}, va, table, main)
                out.append("block only %s: %s, in %s out %s: %s" % (side, rng, b.get("in"), b.get("out"), roots))
    if c.get("callargs"):
        by = defaultdict(lambda: ([], []))
        for k, (only, org) in enumerate(((c["only_orig"], oa), (c["only_ours"], ob))):
            for h in only:
                for f in org.get(h, [])[:1]:
                    t = _args(_frame(_text(f, None)))
                    if t in c["callargs"]:
                        by[t][k].append(f)
        for t, (fa, fb) in sorted(by.items(), key=lambda x: len(x[0])):
            if fa and fb:
                out.append("indirect call arguments: original %s (at %s); ours %s (at %s) -- an argument of a call "
                           "through a pointer differs: a real one, or a register kuna passes because it cannot know "
                           "the callee (the vtable pointer, a dead EAX/EDX/ECX)"
                           % (_name(_text(fa[0], None), names), _where_orig(fa[0]), _name(_text(fb[0], None), names),
                              _where_ours(fb[0], va, table, main)))
    if c.get("framed"):
        out.append("frame: %d feature pairs differ only in a stack offset (%s): the locals sit elsewhere in the frame"
                   % (c["framed"], "; ".join(sorted(c["frame"]))[:200]))
    if c.get("unres_orig") or c.get("unres_ours"):
        out.append(unresolved_line(c))
    return out[:limit] if limit else out


def unresolved_line(c):
    """What was set aside over operands without an original address."""
    def one(n, va):
        return "%s (the original's is probably 0x%08x)" % (n, va) if va else n
    return ("unresolved referents: %d features of the original and %d of ours read an operand that has no known "
            "original address (%s); set aside, not compared"
            % (len(c["unres_orig"]), len(c["unres_ours"]), ", ".join(one(n, v) for n, v in sorted(c["unres"].items())) or "?"))


def callee_note(c, names=None):
    """The direct callees one side calls more often (BSim does not hash a call's target), or ''."""
    if not c["callees_orig"] and not c["callees_ours"]:
        return ""
    f = lambda k: ", ".join("%s x%d" % (_name(t, names), n) for t, n in sorted(k.items()))
    return "; but the callees differ (the hashes do not see a call's target): original %s; ours %s" % (
        f(c["callees_orig"]) or "-", f(c["callees_ours"]) or "-")


def verdict(c):
    """The short verdict (`ssm next --flow`'s flow column)."""
    v = "same computation" if c["same"] or c["unres_only"] else "same up to the frame" if c["frame_only"] else \
        "same up to indirect-call arguments" if c["args_only"] else "differs"
    if v != "differs" and (c["callees_orig"] or c["callees_ours"]):
        v += ", other callees"
    n = len(c["unres_orig"]) + len(c["unres_ours"])
    if n:
        v += ", unresolved set aside"
    return v


def summary_line(c):
    n = len(c["unres_orig"]) + len(c["unres_ours"])
    tail = ("; %d features over unresolved referents set aside (see below)" % n) if n else ""
    if c["same"] or c["unres_only"]:
        return "same computation (%d features%s)" % (c["n_orig"], tail) + callee_note(c)
    if c["args_only"]:
        return ("same computation up to indirect-call arguments (%d features; the differing ones are the argument "
                "list of a call through a pointer: see below%s)" % (c["n_orig"], tail))
    if c["frame_only"]:
        return ("same computation up to the frame (%d features; %d pairs differ only in a stack offset%s)"
                % (c["n_orig"], c["framed"], tail))
    ka, kb = kinds(c, "orig"), kinds(c, "ours")
    return ("differs: %d features only the original has (%s), %d only ours (%s), %d counted differently; "
            "control flow %s%s" % (len(c["only_orig"]), ", ".join("%s %d" % kv for kv in sorted(ka.items())) or "-",
                                   len(c["only_ours"]), ", ".join("%s %d" % kv for kv in sorted(kb.items())) or "-",
                                   len(c["count"]), "the same up to layout" if c["blocks_same"] else
                                   "differs (%d blocks only the original has, %d only ours)" % (len(c["blocks_orig"]), len(c["blocks_ours"])),
                                   tail))


# ---------------------------------------------------------------------------------------------
# `ssm diff --flow`

def report(cfg, image, unit, va, tsize, resolver, symbols, rev, lines_pair=None, src=None, settings=SETTINGS):
    """Print the flow comparison of one function."""
    why = missing(cfg)
    if why:
        print("  flow: " + why)
        return None
    fns = state_functions(cfg)
    data, unresolved, calls = link(unit, va, symbols, resolver, fns, data_ranges(cfg))
    t0 = time.time()
    protos = symbols_file(cfg)
    orow = original(cfg, [(va, tsize)], settings, symbols=protos)[(va, tsize)]
    yrow = ours(cfg, image, [(0, va, data, calls, tsize)], settings, symbols=protos)[0]
    dt = time.time() - t0
    for side, row in (("original", orow), ("ours", yrow)):
        if row.get("error"):
            print("  flow: kuna could not sign %s: %s" % (side, row["error"]))
            return None
    c = compare(orow, yrow, {f: n for _, n, f in unresolved})
    names = dict(rev or {})
    from .asm import pretty
    for name, a in fns.items():
        names.setdefault(a, pretty(name))
    table = line_table(unit)
    print("  flow (kuna signatures, settings 0x%x, %.1fs): %s%s" % (settings, dt, summary_line(c),
                                                                     "" if c["same"] else callee_note(c, names)))
    if unresolved:
        print("  unresolved operands (no original address is known; a fake one was used and the features over "
              "them are set aside): %s" % ", ".join("+0x%x %s" % (o, n) for o, n, _ in unresolved[:8]))
    if c["same"] or c["unres_only"] or c["frame_only"] or c["args_only"]:
        if lines_pair:
            from . import classify
            k = classify.classify(*lines_pair)
            print("  what differs then is not the computation: wall %s (%s); effective %s (%s)"
                  % (k["wall"], k["wall_why"], k["effective"], k["effective_why"]))
        if c["same"]:
            return c
    for line in findings(c, va, names, table, src, cfg=cfg):
        print("    " + line)
    if c["blocks_same"]:
        print("    control flow: the same blocks and edges (true/false sense included), up to layout")
    return c


# ---------------------------------------------------------------------------------------------
# `ssm next --flow`

_T = {}


def _tinit(cfg):
    from . import cli, scan as scanmod
    _T.update(cfg=cfg, symbols=cli.load_symbols(cfg), image=scanmod.pe.Image(cfg.exe),
              starts=scanmod.load_starts(cfg.functions))


def _file(job):
    """One file's DIFF functions: our bytes at the original's address, and the classes -> [dict]."""
    from . import asm, bcc, classify, cli, scan as scanmod
    src, want = job
    cfg = _T["cfg"]
    obj = cfg.obj_for(src)
    rel = os.path.relpath(src, cfg.root)
    if not bcc.fresh(cfg, src):
        return [dict(address=va, function=name, file=rel, note="object not fresh: run `ssm scan` first") for va, name in want]
    res = scanmod.scan(cfg.exe, [obj], seeds=_T["symbols"], root=cfg.obj, image=_T["image"],
                       sources={cli.label_of(cfg, src): src})
    rr = res["resolver"]
    rr.ends = _T["starts"]
    out = []
    for va, name in want:
        u = next((u for u in res["units"] if u.is_code and u.name == name), None)
        row = dict(address=va, function=name, file=rel, note="")
        if u is None:
            row["note"] = "not in the object"
            out.append(row)
            continue
        size = u.size if u.va == va and u.status in ("MATCH", "REF") else rr.extent(va)
        data, unresolved, calls = link(u, va, rr.symbols, rr, state_functions(cfg), data_ranges(cfg))
        d = asm.diff(res["image"], u, va, rr.symbols, rr, size, 0)
        k = classify.classify(*d["lines"])
        row.update(tsize=size, data=data, calls=sorted(calls), unresolved=unresolved, lines=line_table(u), src=src,
                   wall=k["wall"], effective=k["effective"], alloc=classify.allocation_only(k), orig=d["orig_insns"],
                   exact=d["same"])
        out.append(row)
    return out


COLS = ["file", "address", "function", "size", "ours", "flow", "only_orig", "only_ours", "counted", "orig_kinds",
        "ours_kinds", "blocks", "callees", "wall", "effective", "unresolved", "set_aside", "reread", "reread_locals",
        "top1", "top2", "top3", "reread_hint", "note"]


def collect(cfg, module=None, jobs=None):
    """Our bytes and the classes for every DIFF function of state/ under src/ -> [row dict]."""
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
    return rows


def table(cfg, rows, settings=SETTINGS, jobs=4, stats=None):
    """Sign both sides of every collected row and compare -> the rows, each with its verdict and findings."""
    from .cli import load_symbols
    from . import pe
    image = pe.Image(cfg.exe)
    ok = [r for r in rows if "data" in r]
    t0 = time.time()
    protos = symbols_file(cfg)
    orig = original(cfg, [(r["address"], r["tsize"]) for r in ok], settings, jobs, symbols=protos)
    t1 = time.time()
    mine = ours(cfg, image, [(k, r["address"], r["data"], r["calls"], r["tsize"]) for k, r in enumerate(rows) if "data" in r],
                settings, jobs, stats, symbols=protos)
    t2 = time.time()
    if stats is not None:
        stats.update(orig_seconds=t1 - t0, ours_seconds=t2 - t1)
    rev = {}
    from .asm import pretty
    for name, va in load_symbols(cfg).items():
        rev.setdefault(va, pretty(name))
    for name, va in state_functions(cfg).items():
        rev.setdefault(va, pretty(name))
    for k, r in enumerate(rows):
        if "data" not in r:
            continue
        orow, yrow = orig[(r["address"], r["tsize"])], mine[k]
        r["ours"] = len(r["data"])
        r["size"] = r["tsize"]
        if orow.get("error") or yrow.get("error"):
            r["flow"] = "error"
            r["note"] = (orow.get("error") or yrow.get("error"))[:200]
            continue
        c = compare(orow, yrow, {f: n for _, n, f in r.get("unresolved", [])})
        r["cmp"] = c
        r["callees"] = callee_note(c, rev)[2:]
        r["flow"] = verdict(c)
        r["only_orig"], r["only_ours"], r["counted"] = len(c["only_orig"]), len(c["only_ours"]), len(c["count"])
        r["orig_kinds"] = " ".join("%s:%d" % kv for kv in sorted(kinds(c, "orig").items()))
        r["ours_kinds"] = " ".join("%s:%d" % kv for kv in sorted(kinds(c, "ours").items()))
        r["blocks"] = "same" if c["blocks_same"] else "differ %d/%d" % (len(c["blocks_orig"]), len(c["blocks_ours"]))
        r["features"] = c["n_orig"]
        rr = []
        f = findings(c, r["address"], rev, r.get("lines"), r.get("src"), cfg=cfg, rereads=rr)
        r["findings"] = f
        # members the original reads more often than ours, and of them those a local of ours holds (`reread`)
        r["reread"] = len(rr)
        r["reread_locals"] = sum(1 for _, s in rr if s)
        r["reread_hint"] = next((x for x in f if x.startswith("reread:")), "")
        f = [x for x in f if not x.startswith("reread:")]
        for n in range(3):
            r["top%d" % (n + 1)] = f[n] if n < len(f) else ""
        r["unresolved"] = ", ".join(sorted({n for _, n, _ in r.get("unresolved", [])}))[:200]
        r["set_aside"] = len(c["unres_orig"]) + len(c["unres_ours"])
    return rows


def write_tsv(path, rows):
    import csv
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, COLS, delimiter="\t", extrasaction="ignore")
        w.writeheader()
        for r in sorted(rows, key=lambda r: (r.get("file", ""), r.get("address", 0))):
            x = {c: r.get(c, "") for c in COLS}
            x["address"] = "0x%08x" % r["address"]
            w.writerow(x)


# ---------------------------------------------------------------------------------------------
# `ssm similar --by flow`: matched functions sharing rare expression features with an open one

INDEX_BATCH = 400


def index_features(cfg, funcs, settings=SETTINGS, jobs=4, log=print, symbols=None):
    """For each (va, size) of the original, its varnode features -> [{hash: (count, first op address)}]."""
    out = []
    t0 = time.time()
    for k in range(0, len(funcs), INDEX_BATCH):
        part = funcs[k:k + INDEX_BATCH]
        got = sign(cfg, cfg.exe, part, settings, True, jobs, symbols)
        for va, size in part:
            feats = {}
            for f in (got.get(va) or {}).get("debug") or []:
                if f["kind"] != "varnode" or not f.get("op"):
                    continue
                h = int(f["hash"], 16)
                c, a = feats.get(h, (0, None))
                feats[h] = (c + 1, a if a is not None else int(f["op"]["address"], 16))
            out.append(feats)
    log("flow: signed %d matched functions in %.1fs" % (len(funcs), time.time() - t0))
    return out


def load_index(cfg, funcs, key, settings=SETTINGS, log=print, symbols=None):
    """The index for `funcs` (similar.py's matched functions), cached in the checkout's scratch by `key` (the
    similar index's key), the kuna binary and the settings."""
    import pickle
    d = os.path.join(cfg.work, "similar")
    os.makedirs(d, exist_ok=True)
    tag = hashlib.sha1(("%s %s %x %d %s" % (key, _kuna_id(cfg), settings, VERSION, _digest(symbols))).encode()).hexdigest()[:16]
    p = os.path.join(d, "flow-%s.pickle" % tag)
    if os.path.exists(p):
        try:
            with open(p, "rb") as f:
                return pickle.load(f)
        except Exception:
            pass
    feats = index_features(cfg, [(va, size) for va, size, _, _ in funcs], settings, log=log, symbols=symbols)
    for old in os.listdir(d):
        if old.startswith("flow-"):
            os.unlink(os.path.join(d, old))
    with open(p + ".tmp", "wb") as f:
        pickle.dump(feats, f, protocol=pickle.HIGHEST_PROTOCOL)
    os.replace(p + ".tmp", p)
    return feats


def rank_flow(feats, query, exclude=(), cap=0.02):
    """[(score, f, [(weight, hash)])] best first: the rarity-weighted share of the query's distinct varnode
    features that matched function f has; a feature more than `cap` of the functions have is left out."""
    import math
    df = Counter()
    for bag in feats:
        df.update(bag.keys())
    n = len(feats) + 1
    lim = max(2, cap * len(feats))
    w = {h: math.log(n / (1 + df[h])) for h in query if df[h] <= lim}
    total = sum(math.log(n / (1 + df[h])) for h in query) or 1.0
    post = defaultdict(list)
    for f, bag in enumerate(feats):
        if f in exclude:
            continue
        for h in bag.keys() & w.keys():
            post[f].append((w[h], h))
    out = [(sum(x for x, _ in hs) / total, f, sorted(hs, reverse=True)) for f, hs in post.items()]
    return sorted(out, key=lambda x: (-x[0], x[1]))
