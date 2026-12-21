"""The data segments of `ssm image`: where each module's _DATA and _BSS sit in the original, and what
the original has there.

Ours comes from the link (`link.data_layout`: a module's _DATA is its object's _DATA segment if
anything reaches it, then the virtual tables it owns, each to a multiple of 4; its _BSS likewise).

The original's comes from evidence that one stray reference cannot move:
  * the base: every function of the module that MATCHes (or is REF) at an address in state/ is
    lined up with our object (by name and size), and each of its operands into the module's own
    _DATA or _BSS read from the original at its relocation site: the original's address less our
    offset is the base that operand implies, and the base most of them imply is the module's.  A
    module none of whose functions match keeps state/data.tsv's base;
  * the span: the original addresses those agreeing operands reach (the module's data runs at
    least that far);
  * the virtual tables: where state/symbols.tsv places each one in the original.

A base is set aside (flagged, and kept out of every distance) when it lies in the other segment
(a _BSS base among the original's initialised data: the original initialises what we leave
uninitialised), inside a virtual table the original has there for another module, or inside the
span of another module's references that more operands support."""
import bisect
import collections
import os

from . import link

SEGS = ("_DATA", "_BSS")


class Ev:
    """One module's evidence in one segment of the original."""
    __slots__ = ("key", "seg", "base", "how", "refs", "agree", "hi", "flag", "ours", "tables", "fits", "why_not",
                 "start", "start_how")

    def __init__(self, key, seg):
        self.key, self.seg = key, seg
        self.base, self.how, self.refs, self.agree, self.hi = None, "", [], 0, None
        self.flag = None             # why the base is set aside, or None
        self.ours = 0                # bytes our link gives the module in this segment
        self.tables = []             # (name, our offset in the module, size, original va or None)
        self.fits, self.why_not = None, ""
        self.start, self.start_how = None, ""     # the original's start (`places`), and "end" or "base"


def regions(g):
    """(the original's .data start, the address below which nothing can be uninitialised): the
    section's raw size covers its initialised part, rounded up to the file alignment."""
    d = g.section(".data")
    va = g.base + d["VirtualAddress"]
    return va, va + d["SizeOfRawData"] - g.get("opt.FileAlignment")


def _plain(name):
    from .units import plain_name
    return plain_name(name)


def collect(cfg, out_dir, image, g, order, state=None, symbols=None, objs=None, datatsv=None):
    """{seg: {module key: Ev}} for the modules of the last link that are sources of ours, and
    {module key: {seg: [pieces]}} (link.data_layout).  `order`: {seg: [module keys in the map's
    order]}, along which each module's start in the original is settled (`places`)."""
    from . import cli
    objs = objs if objs is not None else link._link_objects(cfg, out_dir)
    lay = link.data_layout(cfg, out_dir, objs)
    state = state if state is not None else cli.read_state(os.path.join(cfg.state, "functions.tsv"))
    symbols = symbols if symbols is not None else dict(cli.load_symbols(cfg))
    if datatsv is None:
        datatsv = {}
        p = os.path.join(cfg.state, "data.tsv")
        if os.path.exists(p):
            with open(p) as f:
                for line in f:
                    r = line.rstrip("\n").split("\t")
                    if len(r) >= 4:
                        datatsv[(r[2], r[3])] = (int(r[0], 16), int(r[4]) if len(r) > 4 else 0)
    srcs = {link._rel(cfg, s) for s in cfg.sources()}
    placed = collections.defaultdict(dict)             # label -> {(plain name, size): va}
    for va, st, size, mod, name, _ in state:
        if va is not None and st in ("MATCH", "REF"):
            k = (_plain(name), size)
            placed[mod][k] = None if k in placed[mod] else va        # two of one name and size: neither
    ev = {s: {} for s in SEGS}
    for key, os_ in objs:
        if key not in srcs:
            continue
        label = os.path.splitext(key)[0]
        refs = {s: [] for s in SEGS}
        for o in os_:
            text = next((s for s in o.sections if not s.virtual and s.cls == "CODE"), None)
            if text is None:
                continue
            fx = sorted(text.fixups, key=lambda f: f[0])
            offs = [f[0] for f in fx]
            for sec, off, n, name in o.procs:
                if sec is not text:
                    continue
                va = placed.get(label, {}).get((_plain(name), n))
                if va is None:
                    continue
                for fo, kind, t, addend in fx[bisect.bisect_left(offs, off):bisect.bisect_left(offs, off + n)]:
                    if kind != "abs" or isinstance(t, str) or t.virtual or t.name not in SEGS:
                        continue
                    site = va + fo - off
                    if image.is_reloc(site):
                        refs[t.name].append((addend, image.u32(site), name))
        for seg in SEGS:
            pieces = lay.get(key, {}).get(seg, [])
            if not pieces and not refs[seg] and (label, seg) not in datatsv:
                continue
            e = Ev(key, seg)
            e.ours = sum(p[2] for p in pieces)
            e.refs = refs[seg]
            if refs[seg]:
                c = collections.Counter(t - a for a, t, _ in refs[seg])
                e.base, e.agree = c.most_common(1)[0]
                e.how = "%d of %d operands of its matched functions" % (e.agree, len(refs[seg]))
                e.hi = max(t for a, t, _ in refs[seg] if t - a == e.base) + 1
            elif (label, seg) in datatsv:
                e.base, e.agree = datatsv[(label, seg)]
                e.how = "state/data.tsv (none of its functions that refer to it matches)"
            off = 0
            for kind, name, size, sec in pieces:
                if kind == "virtual table":
                    e.tables.append((name, off, size, symbols.get(name)))
                off += size
            ev[seg][key] = e
    _flag(ev, g)
    for seg in SEGS:
        places(ev, seg, order.get(seg, []))
        for e in ev[seg].values():
            _fit(e)
    return ev, lay


def _flag(ev, g):
    data_lo, floor = regions(g)
    bss = [e.base for e in ev["_BSS"].values() if e.base is not None and e.base >= floor]
    bss_lo = min(bss) if bss else floor
    for e in ev["_BSS"].values():
        if e.base is not None and e.base < floor:
            e.flag = ("initialised in the original: in _DATA at 0x%08x, %d bytes (a static or global ours leaves "
                      "uninitialised that the original gives a value, if only `= 0`)" % (e.base, e.ours))
    for e in ev["_DATA"].values():
        if e.base is not None and e.base >= bss_lo:
            e.flag = "uninitialised in the original: in _BSS at 0x%08x, %d bytes" % (e.base, e.ours)
    for seg in SEGS:
        tables = [(va, va + size, e.key, name) for e in ev[seg].values() for name, off, size, va in e.tables if va]
        spans = [(e.base, e.hi, e.key, e.agree) for e in ev[seg].values() if e.base is not None and e.hi and not e.flag]
        for e in ev[seg].values():
            if e.base is None or e.flag:
                continue
            t = next((t for t in tables if t[2] != e.key and t[0] <= e.base < t[1]), None)
            if t:
                e.flag = "its base 0x%08x lies inside the virtual table %s (0x%08x..0x%08x) that %s owns" % (
                    e.base, t[3], t[0], t[1], t[2])
                continue
            s = next((s for s in spans if s[2] != e.key and s[0] < e.base < s[1] and s[3] >= e.agree), None)
            if s:
                e.flag = "its base 0x%08x lies inside the range %s's references reach (0x%08x..0x%08x, %d operands)" % (
                    e.base, s[2], s[0], s[1], s[3])


SLACK = 4096           # how far past our bytes a module's own virtual table may sit in the original


def _own_tables(e, s):
    """The module's virtual tables that the original has near s (from s to our extent and some): the
    others it has elsewhere (another unit emits them first)."""
    return [t for t in e.tables if t[3] is not None and s <= t[3] < s + e.ours + SLACK]


def exact_end(e, s=None):
    """Where the module's data ends in the original, when its virtual tables are placed there (they
    come last in a module's _DATA): the end of the last of them."""
    s = e.start if s is None else s
    if s is None:
        return None
    ts = _own_tables(e, s)
    return max(va + size for name, off, size, va in ts) if ts else None


def _fits(e, s):
    """'exact' when every placed table of the module sits at s plus its offset in ours, 'order' when
    they fill the same room in another order, None otherwise (or when none is placed)."""
    ts = _own_tables(e, s)
    if not ts:
        return None
    if all(va == s + off for name, off, size, va in ts):
        return "exact"
    lo = min(off for name, off, size, va in e.tables)
    if len(ts) == len(e.tables) and min(va for *_, va in ts) == s + lo and exact_end(e, s) == s + e.ours:
        return "order"
    return None


def places(ev, seg, keys):
    """{module key: (the original's start, how it is known)} along `keys` (the map's order).

    Two candidates: where the module before ends, when that one's end is exact (its virtual tables
    are placed in the original), and the base the module's own references imply (unless it is set
    aside).  The base is right where the module's own tables sit at it plus their offsets in ours;
    it is off by a difference at the module's head where the tables fit the other start instead, or
    where it is not 4-aligned (a module's data starts on a multiple of 4).  Without tables, a base
    within 64 bytes of the end before is taken to be off by a difference at the head."""
    out = {}
    prev = None
    for k in keys:
        e = ev[seg].get(k)
        if e is None or not e.ours:
            if e is not None and e.base is not None and not e.flag:
                out[k] = (e.base, "base")
            continue                                   # no bytes of ours: the chain runs past it
        a = exact_end(prev) if prev is not None else None
        a = (a + 3) & ~3 if a is not None else None
        b = e.base if e.base is not None and not e.flag else None
        if a is None or b == a:
            pick = (b, "base")
        elif b is None:
            pick = (a, "end")
        elif _fits(e, b):
            pick = (b, "base")
        elif _fits(e, a) or b % 4 or abs(b - a) <= 64:
            pick = (a, "end")
        else:
            pick = (b, "base")
        if pick[0] is not None:
            out[k] = pick
            e.start, e.start_how = pick
        prev = e
    return out


def _fit(e):
    """Whether the original's evidence fits our N bytes from the module's start: every agreeing
    operand inside them and every virtual table at its offset."""
    s = e.start
    if s is None:
        return
    bad = []
    if e.base is not None and e.base != s and not e.flag:
        bad.append("its references imply a base %+d bytes from where it starts (0x%08x): the items before its first "
                   "referred one take %d %s bytes in the original" % (e.base - s, s, abs(e.base - s),
                                                                      "more" if e.base > s else "fewer"))
    if e.hi is not None and e.base is not None and e.hi > s + e.ours:
        bad.append("an operand reaches 0x%08x, %d bytes past our %d" % (e.hi - 1, e.hi - s - e.ours, e.ours))
    how = _fits(e, s)
    if how == "order":
        bad.append("its virtual tables fill the same room in another order: the original's %s" % ", ".join(
            "%s +0x%x" % (name, va - s) for name, off, size, va in sorted(e.tables, key=lambda t: t[3])))
    elif how is None:
        moved = collections.defaultdict(list)          # (ours - original) offset -> tables
        for name, off, size, va in e.tables:
            if va is None:
                continue
            if s <= va < s + e.ours + SLACK:
                moved[off - (va - s)].append((name, off, va - s))
            else:
                bad.append("the original has %s at 0x%08x, in other data (ours at +0x%x)" % (name, va, off))
        for d, ts in sorted(moved.items(), key=lambda kv: kv[1][0][1]):
            name, off, theirs = ts[0]
            bad.append("the original has %s at +0x%x, ours at +0x%x (%+d)%s" % (
                name, theirs, off, d, " and %d more table%s after it by as much" % (len(ts) - 1, "" if len(ts) == 2 else "s")
                if len(ts) > 1 else ""))
    if s % 4:
        bad.append("its start 0x%08x (by its references) is not 4-aligned, as a module's data always is: the items "
                   "before its first referred one differ from ours" % s)
    e.fits = not bad
    e.why_not = "; ".join(bad)


def hint(x, y, d):
    """A few words on what a size difference between two placed modules is."""
    if x is None:
        return ""
    end = exact_end(x)
    if end is not None and y is not None and y.start_how == "base" and y.start > ((end + 3) & ~3) and x.fits:
        return ("the original has %d bytes between %s's end (its last virtual table, exact) and %s's start (by its "
                "references): data of a module our link does not put here" % (
                    y.start - ((end + 3) & ~3), os.path.basename(x.key), os.path.basename(y.key)))
    if x.fits:
        if y is not None and y.start is not None and y.start % 4:
            return ("%s fits its %d bytes at its start; %s's start by its references is not 4-aligned: the difference "
                    "is at %s's head" % (os.path.basename(x.key), x.ours, os.path.basename(y.key), os.path.basename(y.key)))
        return ("%s fits its %d bytes at its start: the difference is after its last referred item (data nothing "
                "matched refers to), or the next module's head" % (os.path.basename(x.key), x.ours))
    if x.why_not:
        return x.why_not
    return "no matched function refers to it" if not x.refs else ""


# ------------------------------------------------------------------------------------- the accounts

def _reloc_targets(image):
    """The sorted targets of every relocation site of the image (what anything refers to)."""
    import struct
    out, r = [], image.reloc
    i = r.find(1)
    while i >= 0:
        if i + 4 <= len(image.mem):
            out.append(struct.unpack_from("<I", image.mem, i)[0])
        i = r.find(1, i + 1)
    out.sort()
    return out


def _referred(targets, lo, hi):
    return bisect.bisect_left(targets, hi) - bisect.bisect_left(targets, lo)


def _show(b):
    from .why import _show as show
    s = bytes(b)
    k = s.find(b"\0")
    if 0 < k and all(32 <= c < 127 for c in s[:k]) and not s[k + 1:].strip(b"\0"):
        return show(s[:k + 1], True)
    if not s.strip(b"\0"):
        return "%d zero byte%s" % (len(s), "" if len(s) == 1 else "s")
    return show(s, False)


def _span(rows, bases, seg, ev, key):
    """(our start, our end, original start, original end, next placed module, [(module between, bytes)])
    as the size list measures it: to the next module in the map that has an original start."""
    rs = rows[seg]
    i = next((k for k, r in enumerate(rs) if r[2] == key), None)
    if i is None:
        return None
    seg_end = bases[seg][0] + bases[seg][1]
    st = lambda k: ev[seg][k].start if k in ev[seg] else None
    j = next((k for k in range(i + 1, len(rs)) if st(rs[k][2]) is not None), None)
    ours_end = rs[j][0] if j is not None else seg_end
    between = [(rs[k][2], (rs[k + 1][0] if k + 1 < len(rs) else seg_end) - rs[k][0])
               for k in range(i + 1, j if j is not None else len(rs))]
    return rs[i][0], ours_end, st(key), (st(rs[j][2]) if j is not None else None), \
        (rs[j][2] if j is not None else None), between


def why_data(cfg, exe, key, segs=SEGS, out=None):
    """`ssm image MODULE --why` for the data segments: one account per segment, each ending with a
    total and the bytes it could not attribute.  Returns 0, or 2 when the module is not in the link."""
    import sys
    from . import image as imagemod, pe
    out = out or sys.stdout
    w = out.write
    out_dir = os.path.dirname(os.path.abspath(exe))
    rows, bases, _ = imagemod._layout(cfg, out_dir, os.path.join(out_dir, link.MAP))
    g, ig = imagemod.PE(cfg.exe), pe.Image(cfg.exe)
    ev, lay = collect(cfg, out_dir, ig, g, {s: [r[2] for r in rows[s]] for s in SEGS})
    if key not in lay:
        w("ssm image --why: %s is not in the last link\n" % key)
        return 2
    targets = None
    for seg in segs:
        sp = _span(rows, bases, seg, ev, key)
        e = ev[seg].get(key)
        if sp is None:
            w("%s in %s: no bytes in our link\n" % (key, seg))
            if e is not None and e.flag:
                w("  set aside: %s\n" % e.flag)
            continue
        if targets is None:
            targets = _reloc_targets(ig)
        account = _data_account if seg == "_DATA" else _bss_account
        lines = account(cfg, out_dir, key, seg, sp, e, lay, ig, targets, w)
        _total(w, seg, sp, lines)
    return 0


def _head(w, key, seg, sp, e):
    lo, hi, s, end, nxt, between = sp
    w("%s in %s\n" % (key, seg))
    if e is not None and e.flag:
        w("  set aside: %s\n" % e.flag)
    if s is None:
        w("  original: no start (no matched function refers to it, and the module before has no exact end)\n")
    else:
        how = "the end of the module before it (its last virtual table: exact)" if e.start_how == "end" else "the base " + e.how
        if end is not None:
            w("  original 0x%08x..0x%08x %7d bytes  (start: %s; to %s)\n" % (s, end, end - s, how, nxt))
        else:
            w("  original 0x%08x..?  (start: %s; no placed module after it)\n" % (s, how))
    w("  ours     0x%08x..0x%08x %7d bytes  (the map)%s\n" % (lo, hi, hi - lo, "; %d bytes of it in %d module%s between" % (
        sum(n for _, n in between), len(between), "" if len(between) == 1 else "s") if between else ""))
    if s is not None and end is not None:
        w("  difference %+d\n" % ((hi - lo) - (end - s)))


def _total(w, seg, sp, lines):
    lo, hi, s, end, nxt, between = sp
    total = sum(d for d, _ in lines)
    if s is None or end is None:
        w("%s total %+d over %d items (no original extent to compare with)\n" % (seg, total, len(lines)))
        return
    left = ((hi - lo) - (end - s)) - total
    w("%s total %+d over %d item%s%s\n" % (seg, total, len(lines), "" if len(lines) == 1 else "s",
                                          "" if not left else " (%+d not attributed)" % left))


def _gaps(cov, s):
    """Runs of uncovered bytes: [(va, length)]."""
    out, k, n = [], 0, len(cov)
    while k < n:
        if cov[k]:
            k += 1
            continue
        j = k
        while j < n and not cov[j]:
            j += 1
        out.append((s + k, j - k))
        k = j
    return out


def _cover(cov, s, va, n):
    lo, hi = max(va, s), min(va + n, s + len(cov))
    if lo < hi:
        cov[lo - s:hi - s] = b"\1" * (hi - lo)


def _vt(name):
    """`@SimGui@GuiCanvas@3` -> `SimGui::GuiCanvas's table`."""
    from . import asm
    return asm.pretty(name[:-2]) + "'s table" if name.endswith("@3") else asm.pretty(name)


def _load(cfg, out_dir, key):
    """The module's object as linked, with its type records (to size the variables)."""
    from . import omf
    tokens = {k: p for k, _, p in link.read_tokens(out_dir)}
    if not tokens.get(key) or not os.path.exists(tokens[key]):
        return None
    keep, omf.KEEP_TYPES = omf.KEEP_TYPES, True
    try:
        return omf.load(tokens[key])[0]
    finally:
        omf.KEEP_TYPES = keep


def _data_account(cfg, out_dir, key, seg, sp, e, lay, image, targets, w):
    """_DATA: our items (`why.items`, with their origins) lined up with the original's bytes in the
    module's range; the virtual tables by name; what of the original's range nothing of ours covers,
    and whether anything refers into it."""
    from . import asm, bcc, why
    lo, hi, s, end, nxt, between = sp
    _head(w, key, seg, sp, e)
    lines = []
    pieces = lay[key][seg]
    src = os.path.join(cfg.src, key) if key.endswith(".cpp") else None
    its, pre, sec = [], None, None
    segp = next((p for p in pieces if p[0] == "segment"), None)
    o = _load(cfg, out_dir, key) if segp is not None else None
    if o is not None:
        sec = next((x for x in o.sections if not x.virtual and x.name == segp[1]), None)
    if sec is not None:
        its = why.items(o, sec)
        if src:
            # kept per module, so each unit's preprocessed text stays for a look afterwards
            pre_out = os.path.join(cfg.work, "why", "pre", os.path.splitext(key)[0] + ".i")
            pp, log = bcc.preprocess(cfg, src, bcc.prefix_up(cfg, 1), pre_out)
            if pp:
                pre = why.Pre(pp, cfg.libdir(src), os.path.relpath(src, cfg.src), lambda p: os.path.relpath(p, cfg.src))
                why.attribute(its, pre)
    where = (lambda it: why._where(pre, it)) if pre else (lambda it: "?")
    have = s is not None and end is not None
    cov = bytearray(max(end - s, 0) if have else 0)
    base = e.base if e is not None and e.base is not None and not e.flag else s
    if its and base is not None:
        holes = bytearray(sec.size + 4)
        for (off, kind, t, addend) in sec.fixups:
            holes[off:off + 4] = b"\1\1\1\1"
        why.align(image, base, its, holes)
    inside = lambda va, size: have and s <= va and va + size <= end
    moved, same, missing = collections.Counter(), 0, []
    for k, it in enumerate(its):
        if it.at is not None and inside(it.at, it.size):
            _cover(cov, s, it.at, it.size)
            if it.at - s == it.off:
                same += 1
            else:
                moved[it.at - s - it.off] += 1
        else:
            missing.append(k)
    tab, off, tsame = [], 0, []
    for kind, name, size, x in pieces:
        if kind != "segment":
            va = next((t[3] for t in (e.tables if e else []) if t[0] == name), None)
            if va is not None and inside(va, size):
                _cover(cov, s, va, size)
                if va - s == off:
                    tsame.append(_vt(name))
                else:
                    tab.append("%s, %d bytes: ours +0x%x, the original +0x%x (%+d)" % (_vt(name), size, off, va - s, va - s - off))
            elif va is not None:
                lines.append((size, "%s %s, %d bytes: the original has it at 0x%08x, outside this module's range" % (
                    kind, _vt(name), size, va)))
            else:
                lines.append((size, "%s %s, %d bytes: no address in state/symbols.tsv" % (kind, _vt(name), size)))
        off += size
    for k in missing:
        it = its[k]
        show = (asm.pretty(it.name) + " " if it.kind == "object" else "") + why._show(it.data, it.kind == "string")
        want = why._expected(its, k, s if s is not None else 0)
        f = -1
        if have and it.size >= 4:                       # its bytes elsewhere in the range, unclaimed: another order
            f = image.mem.find(it.data, s - image.base, end - image.base)
            while f >= 0 and any(cov[f + image.base - s:f + image.base - s + it.size]):
                f = image.mem.find(it.data, f + 1, end - image.base)
        if f >= 0:
            va = f + image.base
            _cover(cov, s, va, it.size)
            lines.append((0, "+%04x %4d  %s (%s): the original has it at +%04x of this module: another order" % (
                it.off, it.size, show, where(it), va - s)))
            continue
        if inside(want, it.size) and not any(cov[want - s:want - s + it.size]):
            _cover(cov, s, want, it.size)               # the same room, other content
            lines.append((0, "+%04x %4d  %s (%s): in its room the original has other bytes, at 0x%08x: %s" % (
                it.off, it.size, show, where(it), want, _show(image.bytes_at(want, min(it.size, 40))))))
            continue
        note = ""
        if it.at is not None:
            note = "; the original has it at 0x%08x, outside this module's range" % it.at
        elif it.size >= 4:
            dlo, dhi = image.data
            f = image.mem.find(it.data, dlo - image.base, dhi - image.base)
            if f >= 0:
                note = "; the image has these bytes at 0x%08x, in other data" % (f + image.base)
        lines.append((it.size, "+%04x %4d  %s (%s): the original has no room for it here%s" % (
            it.off, it.size, show, where(it), note)))
    if sec is not None:
        # bytes of the segment no item claims (an unreferenced NUL between literals): where the
        # original has zeros in the same place they are the same padding, otherwise ours alone
        mine = bytearray(sec.size)
        for it in its:
            mine[it.off:it.off + it.size] = b"\1" * len(mine[it.off:it.off + it.size])
        for o_, ln in _gaps(mine, 0):
            prev = next((x for x in reversed(its) if x.off < o_ and x.at is not None and inside(x.at, x.size)), None)
            want = (prev.at - prev.off if prev is not None else (s or 0)) + o_
            if inside(want, ln) and not any(cov[want - s:want - s + ln]) and not image.bytes_at(want, ln).strip(b"\0"):
                _cover(cov, s, want, ln)
                continue
            lines.append((ln, "+%04x %4d  ours: %s no item claims (padding between items)" % (
                o_, ln, _show(bytes(sec.data[o_:o_ + ln])))))
    if sec is not None and segp[2] > sec.size:
        lines.append((segp[2] - sec.size, "ours: %d byte%s of alignment after the segment's %d" % (
            segp[2] - sec.size, "" if segp[2] - sec.size == 1 else "s", sec.size)))
    elif segp is not None and sec is None:
        lines.append((segp[2], "ours: %s, %d bytes (no object to itemise)" % (segp[1], segp[2])))
    for k_, nb in between:
        lines.append((nb, "module %s, linked between this and the next, has no original start" % k_))
    if have:
        for va, ln in _gaps(cov, s):
            r = _referred(targets, va, va + ln)
            pad = ln < 4 and not image.bytes_at(va, ln).strip(b"\0")
            lines.append((-ln, "orig  0x%08x %4d  %s: nothing of ours accounts for it; %s%s" % (
                va, ln, _show(image.bytes_at(va, min(ln, 40))),
                "%d relocation site%s of the image point into it" % (r, "" if r == 1 else "s") if r
                else "nothing in the image refers to it", "  (padding?)" if pad else "")))
    for d, t in lines:
        w("  %+7d  %s\n" % (d, t))
    for t in tab:
        w("  %+7d  virtual table %s\n" % (0, t))
    if tsame:
        w("  %+7d  %d virtual table%s at %s own offset from the start (%s)\n" % (
            0, len(tsame), "" if len(tsame) == 1 else "s", "its" if len(tsame) == 1 else "their",
            ", ".join(tsame) if len(tsame) <= 3 else "%s ... %s" % (tsame[0], tsame[-1])))
    if its:
        w("  %+7d  %d of %d items at their own offset from the start%s\n" % (0, same, len(its), "".join(
            "; %d moved by %+d" % (c, d) for d, c in sorted(moved.items()))))
    if pre is None and its:
        w("  (origins not shown: the preprocessor did not run)\n")
    return lines


def _bss_account(cfg, out_dir, key, seg, sp, e, lay, image, targets, w):
    """_BSS: our variables in order with their sizes, beside where the operands of the module's
    matched functions put each one in the original; each placed variable's room there runs to the
    next placed one."""
    from . import asm, omf
    lo, hi, s, end, nxt, between = sp
    _head(w, key, seg, sp, e)
    lines = []
    pieces = lay[key][seg]
    segp = pieces[0] if pieces else None
    vars_ = []                                         # (offset, size, name, room to the next)
    o = _load(cfg, out_dir, key) if segp is not None else None
    sec = next((x for x in o.sections if not x.virtual and x.name == segp[1]), None) if o is not None else None
    if sec is not None:
        types = omf.Types(o.types)
        named = {}
        for sx, off, name, local, ti in o.datasyms:
            if sx is sec and off not in named:
                named[off] = (name, types.size(ti))
        for name, (sx, off) in o.publics.items():
            if sx is sec:
                named.setdefault(off, (name, 0))
        offs = sorted(named)
        if not offs or offs[0]:
            vars_.append((0, offs[0] if offs else sec.size, "(unnamed)", offs[0] if offs else sec.size))
        for k, off in enumerate(offs):
            nxt_off = offs[k + 1] if k + 1 < len(offs) else segp[2]
            name, size = named[off]
            vars_.append((off, min(size or nxt_off - off, nxt_off - off), name, nxt_off - off))
    have = s is not None and end is not None
    orig = {}                                          # our offset -> the original's address the operands imply
    for off, size, name, room in vars_:
        c = collections.Counter(t - (a - off) for a, t, _ in (e.refs if e else []) if off <= a < off + room)
        if c:
            orig[off] = c.most_common(1)[0][0]
    w("  %-6s %6s %6s  %-44s %s\n" % ("ours", "size", "room", "variable", "the original, by the operands into it"))
    for off, size, name, room in vars_:
        v = orig.get(off)
        w("  +%04x %6d %6d  %-44s %s\n" % (
            off, size, room, asm.pretty(name)[:44], "no operand of a matched function" if v is None else
            "0x%08x" % v if s is None else "+%04x%s" % (v - s, "" if v - s == off else " (%+d)" % (v - s - off))))
    known = [(off, orig[off]) for off, *_ in vars_ if off in orig]
    if have and known:
        if known[0][1] != s + known[0][0]:
            lines.append((known[0][0] - (known[0][1] - s), "before %s, the first variable the operands place: ours %d bytes, "
                          "the original %d" % (asm.pretty(next(v[2] for v in vars_ if v[0] == known[0][0])),
                                               known[0][0], known[0][1] - s)))
        for k, (off, va) in enumerate(known):
            noff = known[k + 1][0] if k + 1 < len(known) else (hi - lo) - sum(n for _, n in between)
            nva = known[k + 1][1] if k + 1 < len(known) else end
            names = [v[2] for v in vars_ if off <= v[0] < noff]
            if noff - off != nva - va:
                r = _referred(targets, va, nva)
                lines.append(((noff - off) - (nva - va), "+%04x  %s%s: ours %d bytes, the original's room %d (0x%08x..0x%08x, "
                              "%d relocation site%s point into it)" % (
                                  off, asm.pretty(names[0]) if names else "?", " and %d without an operand after it" % (
                                      len(names) - 1) if len(names) > 1 else "", noff - off, nva - va, va, nva, r,
                                  "" if r == 1 else "s")))
    elif have:
        mine = (hi - lo) - sum(n for _, n in between)
        lines.append((mine - (end - s), "no operand of a matched function places a variable: ours %d bytes, the "
                                        "original's room %d" % (mine, end - s)))
    for k_, nb in between:
        lines.append((nb, "module %s, linked between this and the next, has no original start" % k_))
    for d, t in lines:
        w("  %+7d  %s\n" % (d, t))
    return lines
