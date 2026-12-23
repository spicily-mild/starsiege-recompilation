"""Where each function sits INSIDE its module, ours beside the original's (`ssm image --functions`).

A module's code in the linked image is its object's own code segment (`_TEXT`: the functions in source
order) followed by the virtual code segments the module owns, each 4-aligned, in the order the object
defines them (a template instance, an out-of-line copy of an inline, a generated destructor, a type
descriptor; of several definitions of one, the first module in link order that reaches it keeps it:
`link.emitted`).  The scan finds a function by its content wherever our object has it, so a function at
another place inside its module is MATCH and still moves every byte after it in the linked image.

Each module is compared with the original's range for it (from its place to the next placed module's):
our items in layout order, each with its offset in the module as linked and the original's offset (its
address in the original less the module's original start).  The items that keep the original's order
(the longest run in order, by bytes) are the frame; what is not in it, or not on both sides, is a cause:

  order      a function of the module's own code that the original has elsewhere among its own code:
             defined at another point of the source (`ssm move FILE FILE NAME --after X`)
  inline     ours emits it as a virtual segment (defined in the class body or a header, or a template
             member), the original has it among the module's own code: define it in the .cpp between
             X and Y
  outline    ours has it in the module's own code (defined in the .cpp), the original among the virtual
             segments after the module's code: an inline in the original (the class body), made where
             bcc32 makes inlines
  vorder     a virtual segment both sides lay out after the module's code, in another order
  elsewhere  ours lays it out here, the original in another module (ours the first in link order to
             define and reach it, the original's earlier module defines it too, or ours instantiates
             what the original did not)
  missing    the original has it here, ours lays it out in another module or not at all
  size       in order, of another size than the original's room for it (an open function, an alignment)
  unknown    an original function start in the range nothing of ours accounts for
  taken      (`tu`/`outline`, no link) an instance the link would lay out in another module: this unit defines
             it and is earlier in link order than the original's module, or an earlier unit defines one the
             original has here

An item in order whose offset differs only because of an item before it is `shifted` (counted, no cause
of its own).  Comparable offsets need no stand-ins: inside one module they are taken from its start.
"""
import bisect
import collections
import os
import struct

from . import asm, bcc, link, match, omf

CAUSES = ("order", "inline", "outline", "vorder", "taken", "elsewhere", "missing", "size", "unknown")


def _align(n):
    return (n + 3) & ~3


class Item:
    __slots__ = ("key", "name", "kind", "off", "size", "va", "status", "cause", "fix", "oo", "unit", "room", "voff")

    def __init__(self, key, name, kind, off, size, va=None, status=""):
        self.key, self.name, self.kind, self.off, self.size, self.va, self.status = key, name, kind, off, size, va, status
        self.cause = self.fix = None
        self.oo = None                 # the original's offset into the module
        self.room = None               # the original's room for it (to the next start there)
        self.voff = None               # its offset in the size-compensated layout (`account`)
        self.unit = None

    @property
    def pretty(self):
        return asm.demangle(self.name) if self.name else "?"


def _state(cfg):
    from .cli import read_state, RANK
    rows = read_state(os.path.join(cfg.state, "functions.tsv"))
    bymod, byname, at = {}, {}, {}
    for r in sorted(rows, key=lambda r: (r[0] is None, r[0] or 0)):
        va, st, size, mod, name = r[:5]
        if va is None or st in ("COPY", "LOST", "EXTRA"):
            continue
        bymod.setdefault((mod, name), []).append((va, st, size))     # two statics of one name: in address order
        if mod == "-":
            byname.setdefault(name, (va, st, size))
        o = at.get(va)
        if o is None or RANK.get(st, 0) > RANK.get(o[1], 0):
            at[va] = (va, st, size, mod, name)
    sym = {}
    p = os.path.join(cfg.state, "symbols.tsv")
    if os.path.exists(p):
        with open(p) as f:
            for line in f:
                a, n = line.rstrip("\n").split("\t", 1)
                sym[n] = int(a, 16)
    return bymod, byname, at, sym


def module_items(key, objs, path, owned, label, st, guess=None):
    """Our code items of one module in layout order: [Item] (offsets from the module's start).  `owned`: the
    virtual code segments the module lays out, [(name, size)] in order (`link.emitted`); None with `guess`
    = (g0, g1): those of the object that its own code reaches and that the original does not have outside
    [g0, g1) (without a link: an instance the original lays out in another module is taken to be that
    module's in ours too)."""
    bymod, byname, _, sym = st
    items, pos = [], 0
    seen = collections.Counter()
    vunits = {}
    for o in objs:
        if path and path.lower().endswith(".obj"):
            bcc.load_procs(path, o)
        units = match.split_units(o)                  # once: it adds the calls inside a segment as fixups
        vunits.update((u.gname, u) for u in units if u.gname)
        if owned is None:
            owned = _guess_owned(o, guess, st)
        for s in o.sections:
            if s.virtual or not s.is_code or not s.size:
                continue
            for u in units:
                if u.sec is s:
                    rs = bymod.get((label, u.name), [])
                    r = rs[seen[u.name]] if seen[u.name] < len(rs) else None
                    seen[u.name] += 1
                    it = Item(key, u.name, "text", pos + u.off, u.size, r[0] if r else sym.get(u.name),
                              r[1] if r else "")
                    it.unit = u
                    items.append(it)
            pos += s.size
    for name, size in owned:
        pos = _align(pos)
        va = sym.get(name)
        st_ = byname.get(name)
        if va is None and st_:
            va = st_[0]
        it = Item(key, name, "virt", pos, size, va, st_[1] if st_ else "")
        it.unit = vunits.get(name)
        items.append(it)
        pos += size
    return items, _align(pos)


def _plain(it):
    """A function's name as `ssm move` takes it (`Class::name`, no parameters)."""
    return it.pretty.split("(")[0]


def _guess_owned(o, guess, st):
    """The virtual code segments one object lays out, without a link (see `module_items`)."""
    _, byname, _, sym = st
    g0, g1 = guess
    by = {s.name: s for s in o.sections if s.virtual}
    reached, stack = set(), [s for s in o.sections if not s.virtual]
    while stack:
        for f in stack.pop().fixups:
            t = f[2]
            name = t if isinstance(t, str) else (t.name if t.virtual else None)
            if name in by and name not in reached:
                reached.add(name)
                stack.append(by[name])
    out = []
    at = st[2]
    inside = {r[4] for v, r in at.items() if g0 <= v < g1}
    for s in o.sections:
        # reached by the object's own code, or by another module's (the link lays out what any module reaches,
        # in the first module that defines it): the second is known only where the original has it here
        if not (s.virtual and s.cls == "CODE" and s.size and (s.name in reached or s.name in inside)):
            continue
        row = byname.get(s.name)
        va = sym.get(s.name, row[0] if row else None)
        # one the original lays out elsewhere is that module's; but a REF row is a copy the scan put at the one
        # address it keeps per symbol (identical `$vsn` thunk sets): its own place is unknown, so it stays; and
        # so does one of which the original has a copy of that name inside the range (an instance several
        # modules lay out: state/ and symbols.tsv keep one address per name)
        if va is not None and not g0 <= va < g1 and not (row and row[1] == "REF") and s.name not in inside:
            continue
        out.append((s.name, s.size))
    return out


def _lis(seq):
    """Indices of the heaviest increasing subsequence of [(value, weight)]."""
    n = len(seq)
    best, prev = [0] * n, [-1] * n
    for i, (v, w) in enumerate(seq):
        best[i] = w
        for j in range(i):
            if seq[j][0] < v and best[j] + w > best[i]:
                best[i], prev[i] = best[j] + w, j
    if not n:
        return set()
    i = max(range(n), key=lambda k: best[k])
    out = set()
    while i >= 0:
        out.add(i)
        i = prev[i]
    return out


def analyse(cfg, out_dir, keys=None, rows=None):
    """{key: module record} for the source modules of the last link (or those in `keys`).  `rows`: the
    layout (`image._layout`) when the caller has it."""
    from . import image
    if rows is None:
        rows, _, _ = image._layout(cfg, out_dir, os.path.join(out_dir, link.MAP))
    text = rows["_TEXT"]
    placed = sorted(r[3] for r in text if r[3] is not None)
    srcs = {link._rel(cfg, s) for s in cfg.sources()}
    st = _state(cfg)
    bymod, byname, at, sym = st
    em = link.emitted(cfg, out_dir)
    placed = list(placed)
    where = {n: k for k, lst in em.items() for n, _ in lst}
    tokens = {k: p for k, _, p in link.read_tokens(out_dir)}
    starts = set()
    if cfg.functions and os.path.exists(cfg.functions):
        from .scan import load_starts
        starts = set(load_starts(cfg.functions))
    out = {}
    from . import pe
    img = pe.Image(cfg.exe)
    keyat = {r[3]: r[2] for r in text if r[3] is not None}
    ext = {r[2]: (n[0] - r[0]) for r, n in zip(text, text[1:])}         # ours: to the next module in the map
    # a module with no original address whose first laid-out instance has one (ts_template.cpp: only its
    # Vector<TS::Face>::resize, 0x006336e0) starts where that instance's offset in ours puts it: the module
    # before it ends there, the instance is not that module's
    for va_, ln, key, g0 in text:
        lst = em.get(key)
        if g0 is not None or not lst or key not in ext:
            continue
        own = ext[key] - sum(_align(sz) for _, sz in lst)
        v = sym.get(lst[0][0])
        if v is None and lst[0][0] in byname:
            v = byname[lst[0][0]][0]
        if v is not None and own >= 0:
            s = v - _align(own)
            if s not in keyat:
                keyat[s] = key
                bisect.insort(placed, s)
    for va_, ln, key, g0 in text:
        if key not in srcs or (keys and key not in keys) or g0 is None:
            continue
        ln = ext.get(key, ln)
        k = bisect.bisect_right(placed, g0)
        g1 = placed[k] if k < len(placed) else g0 + ln
        path = tokens.get(key)
        try:
            objs = omf.load(path)
        except (OSError, ValueError, TypeError):
            continue
        label = os.path.splitext(key)[0]
        items, size = module_items(key, objs, path, em.get(key, []), label, st)
        out[key] = classify(key, items, size, g0, g1, ln, st, where, starts, keyat, placed, img)
    return out


def _pair_by_content(items, g0, g1, image):
    """An item with no original address in the range (none known, or state/ has it at another module's copy:
    identical `$vsn` thunk sets, type descriptors all at one address) whose bytes the original has in the
    range where ours would sit, at our offset or at it moved as much as the item in order before it, is
    there: the scan keeps one address per symbol and so cannot see the second copy."""
    if image is None:
        return
    d = 0
    for it in items:
        if it.va is not None and g0 <= it.va < g1:
            d = (it.va - g0) - it.off
            continue
        u = it.unit
        if u is None or u.size < 4:
            continue
        for cand in (g0 + it.off + d, g0 + it.off):
            if g0 <= cand < g1 and match.check(image, u, cand):
                it.va, it.status = cand, (it.status + ", " if it.status else "") + "paired by content"
                break


def classify(key, items, size, g0, g1, linked_len, st, where, starts, keyat, placed, image=None):
    bymod, byname, at, sym = st
    label = os.path.splitext(key)[0]
    _pair_by_content(items, g0, g1, image)
    inr = [i for i, it in enumerate(items) if it.va is not None and g0 <= it.va < g1]
    for it in items:
        if it.va is not None and g0 <= it.va < g1:
            it.oo = it.va - g0
    keep = {inr[j] for j in _lis([(items[i].va, _align(items[i].size)) for i in inr])}
    # the original's extent of each of its starts in the range
    mine = {it.va for it in items if it.oo is not None}
    # a start of the function list inside a function whose bytes agree there (ours, or a row of state/:
    # a jump table, a constant pool, an assembly entry label) is not one of its own
    spans = sorted([(it.va, it.va + it.size) for it in items if it.oo is not None] +
                   [(v, v + r[2]) for v, r in at.items() if g0 <= v < g1 and r[1] in ("MATCH", "REF")])
    los = [a for a, _ in spans]

    def inside(v):
        j = bisect.bisect_left(los, v) - 1
        while j >= 0 and los[j] > v - 0x10000:
            if spans[j][0] < v < spans[j][1]:
                return True
            j -= 1
        return False
    ostarts = sorted(mine | {v for v in at if g0 <= v < g1 and not inside(v)} |
                     {v for v in starts if g0 <= v < g1 and not inside(v)})
    oext = {s: (t - s) for s, t in zip(ostarts, ostarts[1:] + [g1])}
    # the original's end of the module's own code: the end of the last of our text items kept in order
    kept_text = [items[i] for i in keep if items[i].kind == "text"]
    tend = max((it.va for it in kept_text), default=g0)
    kept_sorted = sorted((items[i] for i in keep), key=lambda it: it.va)
    kva = [it.va for it in kept_sorted]

    def nb(va):
        """The kept items around an original address: (before, after) names."""
        j = bisect.bisect_left(kva, va)
        return (kept_sorted[j - 1] if j > 0 else None, kept_sorted[j] if j < len(kept_sorted) else None)
    rec = {"key": key, "g0": g0, "g1": g1, "size": size, "orig_size": g1 - g0, "linked": linked_len,
           "items": items, "listed": [], "shifted": 0, "shifted_bytes": 0}
    for i, it in enumerate(items):
        if it.va is None:
            if it.kind == "virt":
                it.cause, it.fix = "elsewhere", "the original has no copy of it anyone found; ours lays it out here"
            else:
                it.cause, it.fix = "unknown", "no original address (state/ places nothing of it)"
            continue
        if it.oo is None:
            j = bisect.bisect_right(placed, it.va) - 1
            home = keyat.get(placed[j]) if j >= 0 else None
            it.cause = "elsewhere"
            it.fix = "the original lays it out in %s (0x%08x)" % (home or "?", it.va)
            continue
        if i not in keep:
            b, a = nb(it.va)
            between = "between %s and %s" % (b.pretty if b else "the module's start", a.pretty if a else "its end")
            if it.kind == "text" and it.va > tend:
                it.cause = "outline"
                it.fix = "defined in the .cpp in ours; an inline in the original (the class body), made among the " \
                         "virtual segments %s: define it in the class body" % between
            elif it.kind == "text":
                it.cause = "order"
                it.fix = "defined at another point; the original has it %s: %s" % (
                    between, "`ssm move FILE FILE %s --after %s`" % (_plain(it), _plain(b)) if b and b.kind == "text"
                    else "it opens the module: move the functions before it in our source after it")
            elif it.va < tend:
                it.cause = "inline"
                it.fix = "a virtual segment in ours (defined in the class body or a header); the original defines it " \
                         "in the .cpp, %s: take it out of the class body and define it there" % between
            else:
                it.cause = "vorder"
                it.fix = "made at another point of the unit than in the original, which has it %s (a template " \
                         "instance: where its class is first instantiated; README, \"The linked image\")" % between
            continue
        room = oext.get(it.va)
        if room is not None and _align(it.size) != room and not (it.kind == "virt" and room > _align(it.size)
                                                                and room - _align(it.size) < 4):
            it.cause, it.room = "size", room
            it.fix = "ours %d bytes (aligned %d), the original's room %d (%s)" % (
                it.size, _align(it.size), room, it.status or "?")
            continue
        if it.off != it.oo:
            rec["shifted"] += 1
            rec["shifted_bytes"] += it.size
    # the original's functions in the range that nothing of ours puts here
    ours_names = {it.name for it in items}
    have = {it.va for it in items if it.oo is not None}
    for v in ostarts:
        if v in have:
            continue
        r = at.get(v)
        name = r[4] if r else None
        it = Item(key, name, "orig", None, oext[v], v, r[1] if r else "")
        it.oo = v - g0
        if r and name in ours_names:
            continue
        if r and r[3] == "-":
            home = where.get(name)
            it.cause = "missing"
            it.fix = "ours lays it out in %s" % home if home else "not laid out in our link (nothing of ours reaches " \
                                                                 "or defines it)"
        elif r and r[3] == label:
            it.cause = "missing"
            it.fix = "a function of this module our object does not have now"
        elif r:
            it.cause = "missing"
            it.fix = "%s's %s sits here in the original" % (r[3], asm.demangle(name))
        else:
            it.cause = "unknown"
            it.fix = "an original function start nothing of ours has (%d bytes)" % oext[v]
        items.append(it)
    rec["listed"] = [it for it in items if it.cause]
    return rec


def file_check(cfg, src, obj, scanned=None):
    """One source file, with no link: its object (`obj`, as `tu` compiled it) laid out as ilink32 would lay
    it out at the module's original place, beside the original's range for the module.  `scanned`: the
    scan's units of that object; their addresses replace state/'s (the file may have changed since the
    last scan).  -> the module record (`classify`), or None when the module has no original place."""
    from . import pe
    key = link._rel(cfg, os.path.abspath(src))
    label = os.path.splitext(key)[0]
    places = link.original_places(cfg)
    g0 = places.get(key)
    if g0 is None:
        return None
    st = _state(cfg)
    bymod, byname, at, sym = st
    placed = sorted(places.values())
    k = bisect.bisect_right(placed, g0)
    g1 = placed[k] if k < len(placed) else g0 + 0x100000
    # the module ends where the original has another named module's function (an assembled or prebuilt one
    # has no entry in `places` here)
    nxt = min((v for v, r in at.items() if g0 < v < g1 and r[3] not in (label, "-") and r[1] in ("MATCH", "REF")),
              default=g1)
    g1 = min(g1, nxt)
    try:
        objs = omf.load(obj)
    except (OSError, ValueError):
        return None
    items, size = module_items(key, objs, obj, None, label, st, guess=(g0, g1))
    if scanned:
        va = {}
        for u in scanned:
            if u.va is not None and u.is_code:
                va.setdefault(u.gname or (u.sec.name, u.off), u.va)
        for it in items:
            u = it.unit
            if u is not None:
                v = va.get(u.gname or (u.sec.name, u.off))
                if v is not None:
                    it.va = v
    starts = set()
    if cfg.functions and os.path.exists(cfg.functions):
        from .scan import load_starts
        starts = set(load_starts(cfg.functions))
    keyat = {v: kk for kk, v in places.items()}
    rec = classify(key, items, size, g0, g1, None, st, {}, starts, keyat, placed, pe.Image(cfg.exe))
    # without the link only the source-order causes are told reliably: what another module lays out (elsewhere,
    # missing), an open function's room (size) and code nobody claims (unknown) need `ssm image --functions`
    # (against the link, 9 of 521 modules listed such items the link does not)
    if rec is not None:
        rec["listed"] = [it for it in rec["listed"] if it.cause in LOCAL]
        taken, notes = _taken(cfg, key, objs, items, g0, g1, places, st)
        rec["listed"] += taken
        rec["notes"] = notes
    return rec


LOCAL = ("order", "inline", "outline", "vorder", "taken")


def link_positions(cfg):
    """{module key: its line in link.order}."""
    p = cfg.order
    if not os.path.exists(p):
        return {}
    return {k: i for i, (k, _, _) in enumerate(link.parse_order(p)) if k}


def virtual_defs(cfg, paths):
    """{object path: [the names of the virtual CODE segments it defines]}, cached in the scratch directory by
    each object's size and time (`vdefs.json`)."""
    import json
    cp = os.path.join(cfg.work, "vdefs.json")
    try:
        with open(cp) as f:
            cache = json.load(f)
    except (OSError, ValueError):
        cache = {}
    out, changed = {}, False
    for p in paths:
        try:
            s_ = os.stat(p)
        except OSError:
            continue
        stamp = [s_.st_size, s_.st_mtime_ns]
        c = cache.get(p)
        if c is None or c[0] != stamp:
            try:
                names = sorted({s.name for o in omf.load(p) for s in o.sections if s.virtual and s.cls == "CODE"
                                and s.size})
            except (OSError, ValueError, IndexError, struct.error):
                continue
            c = cache[p] = [stamp, names]
            changed = True
        out[p] = c[1]
    if changed:
        os.makedirs(cfg.work, exist_ok=True)
        tmp = cp + ".%d" % os.getpid()
        with open(tmp, "w") as f:
            json.dump(cache, f)
        os.replace(tmp, cp)
    return out


def _taken(cfg, key, objs, items, g0, g1, places, st):
    """Instances the link would lay out in another module than the original's, seen without a link: ilink32 keeps
    a virtual segment in the FIRST module in link order that defines it.  (1) This object defines an instance the
    original lays out in a module LATER in link order: the link takes it here.  (2) A module EARLIER in link order
    defines (its last built object) an instance the original lays out in this module: the link takes it there.
    A unit defines a class template's instances when it names the class only in ways that do not complete it (a
    typedef, a pointer or reference, a prototype) or calls its constructor (README, "Inside a module").
    -> ([Item] with cause `taken`, [note])."""
    bymod, byname, at, sym = st
    pos = link_positions(cfg)
    me = pos.get(key)
    if me is None:
        return [], []
    starts = sorted((v, k) for k, v in places.items())
    vas = [v for v, _ in starts]

    def home(va):
        j = bisect.bisect_right(vas, va) - 1
        return starts[j][1] if j >= 0 else None

    names_at = collections.defaultdict(set)
    for (mod, name), rows in bymod.items():
        for r in rows:
            names_at[r[0]].add(name)

    def original(name):
        """The original's address of an instance, when the evidence names it there (not a body several
        instances share by content: SortableVector<int>::compare and SortableVector<AddListEntry>::compare are
        one body at 0x006835d4, which is netGhostManager's)."""
        va = sym.get(name)
        if va is None and name in byname:
            va = byname[name][0]
        if va is None or len(names_at.get(va, ())) > 1:
            return None
        r = at.get(va)
        if sym.get(name) == va or (r and r[4] == name):
            return va
        return None
    out, seen = [], set()
    for o in objs:
        for s in o.sections:
            if not (s.virtual and s.cls == "CODE" and s.size) or s.name in seen:
                continue
            seen.add(s.name)
            va = original(s.name)
            if va is None or g0 <= va < g1:
                continue
            h = home(va)
            if h is None or pos.get(h, -1) <= me:
                continue
            it = Item(key, s.name, "virt", None, s.size, va)
            it.cause = "taken"
            it.fix = ("this unit defines it and is EARLIER in link order than %s, where the original lays it out "
                      "(0x%08x): the link lays it out here. The original's units before %s did not define it: "
                      "they named its class later, or only in ways that complete it with no constructor call "
                      "(README, \"Inside a module\")" % (h, va, h))
            out.append(it)
    # (2): the instances the original lays out in this module's range
    mine = {it.name for it in items if it.kind == "virt" and it.va is not None and g0 <= it.va < g1}
    mine |= {r[4] for v, r in at.items() if g0 <= v < g1 and r[3] == "-" and r[1] in ("MATCH", "REF")}
    mine = {n for n in mine if original(n) is not None}
    notes = []
    if not mine:
        return out, notes
    srcs = {link._rel(cfg, s): s for s in cfg.sources()}
    earlier = sorted((pos[k], k) for k in srcs if k in pos and pos[k] < me)
    paths = {k: cfg.obj_for(srcs[k]) for _, k in earlier}
    defs = virtual_defs(cfg, list(paths.values()))
    # a stale object matters when what changed since it was built is a file this unit reads too (a shared header)
    reads = {bcc._real(h) for h in (bcc._host(d) for o in objs for d in o.deps) if h}
    stale = set()
    for _, k in earlier:
        if bcc.fresh(cfg, srcs[k]):
            continue
        try:
            built = os.stat(paths[k]).st_mtime_ns
            with open(paths[k] + ".json") as f:
                import json
                deps = json.load(f).get("deps", [])
        except (OSError, ValueError):
            stale.add(k)
            continue
        if any(bcc._mtime(d) > built for d in deps if d in reads):
            stale.add(k)
    first = {}
    for _, k in earlier:
        if k in stale:                    # its definitions may be gone: the note says to rebuild it
            continue
        for n in defs.get(paths[k], ()):
            if n in mine and n not in first:
                first[n] = k
    for name, k in sorted(first.items(), key=lambda x: (pos[x[1]], x[0])):
        va = original(name)
        it = Item(key, name, "virt", None, next((x.size for x in items if x.name == name), 0), va)
        it.oo = va - g0 if va is not None and g0 <= va < g1 else None
        it.cause = "taken"
        it.fix = ("%s, EARLIER in link order, defines it too (its object as last built): the link lays it out there, "
                  "not here, where the original has it" % k)
        out.append(it)
    if stale:
        notes.append("placement: %d unit%s before this one in link order %s stale objects (a header this unit reads "
                     "changed since they were built: %s%s); whether one of them now defines an instance the original lays out "
                     "here is read from its last object: `ssm scan --quick` rebuilds them" % (
                         len(stale), "" if len(stale) == 1 else "s", "has" if len(stale) == 1 else "have",
                         ", ".join([k for _, k in earlier if k in stale][:3]), ", .." if len(stale) > 3 else ""))
    return out, notes


def counts(rec):
    return collections.Counter(it.cause for it in rec["listed"])


def summary_line(rec, name=None):
    """One line for `tu` and `outline`: what is not at its place inside the module, or None when all is."""
    if rec is None:
        return None
    notes = rec.get("notes") or []
    if not rec["listed"]:
        return "\n".join(notes) or None
    c = counts(rec)
    first = sorted(rec["listed"], key=lambda it: (it.cause == "size", it.cause == "taken", _start(it)
                                                  if it.off is not None or it.oo is not None else 0))[0]
    return "\n".join(["placement: %d item%s not at %s place inside the module in the linked image (%s); first: %s %s; "
                      "`ssm outline %s` lists them" % (
                          len(rec["listed"]), "" if len(rec["listed"]) == 1 else "s",
                          "its" if len(rec["listed"]) == 1 else "their",
                          ", ".join("%s %d" % (k, c[k]) for k in CAUSES if c[k]), first.cause, first.pretty[:60],
                          name or rec["key"])] + notes)


def item_lines(rec, every=False):
    """The listed items of one module (`every`: all its items, in our layout order), in the original's order
    where they have a place there."""
    out = []
    if every:
        its = sorted(rec["items"], key=lambda it: (it.off if it.off is not None else it.oo, it.off is None))
    else:
        its = sorted(rec["listed"], key=lambda it: (it.oo if it.oo is not None else 1 << 30, it.off or 0, it.va or 0))
    for it in its:
        mark = it.cause or ("shifted" if it.off != it.oo else "")
        out.append("  %-9s %-4s ours %s  original %s %5d  %s%s" % (
            mark, it.kind, "+%05x" % it.off if it.off is not None else "   -  ",
            "+%05x" % it.oo if it.oo is not None else "   -  ", it.size, it.pretty[:70],
            ": " + it.fix if it.fix else ""))
    return out


TSV_HEAD = ["module", "symbol", "kind", "original", "original_offset", "our_offset", "size", "cause", "fix"]


def tsv_rows(recs):
    for key in sorted(recs, key=lambda k: recs[k]["g0"]):
        rec = recs[key]
        for it in sorted(rec["listed"], key=lambda it: (it.oo if it.oo is not None else 1 << 30, it.off or 0)):
            yield [key, it.name or "", it.kind, "0x%08x" % it.va if it.va is not None else "",
                   "0x%x" % it.oo if it.oo is not None else "", "0x%x" % it.off if it.off is not None else "",
                   str(it.size), it.cause, it.fix]


# ------------------------------------------------------------------------------------------- bytes

class Mapper:
    """Our address -> the original's, by the distance of the module (segment row) it lies in; None where
    the module has no original address or the address lies in no module."""

    def __init__(self, rows, extra=()):
        """`extra`: [(our start, length, name, the original's start)] of what lies in no module: the import
        thunks after the last module of .text (`thunk_span`)."""
        out = [(va, ln, k, og, "extra") for va, ln, k, og in extra]
        for seg, rs in rows.items():
            rs = sorted(rs)
            # a module with no original address of its own: ilink32 lays it out right after the one before
            # it, so it is taken back by that one's distance (before the first placed one: the first's)
            d = next((og - va for va, ln, k, og in rs if og is not None), None)
            for va, ln, k, og in rs:
                if og is not None:
                    d = og - va
                elif d is not None and ln:
                    og = va + d
                if ln:
                    out.append((va, ln, k, og, seg))
        self.rows = sorted(out)
        self.starts = [r[0] for r in self.rows]

    def find(self, v):
        i = bisect.bisect_right(self.starts, v) - 1
        if i >= 0 and self.rows[i][0] <= v < self.rows[i][0] + self.rows[i][1]:
            return self.rows[i]
        return None

    def orig(self, v):
        r = self.find(v)
        if r is None:
            # outside every module: an import slot, the thread-local block, .rdata, the _INIT_/_EXIT_
            # tables: the same address in both images (the sections are page-aligned)
            return v
        if r[3] is None:
            return None
        return v + (r[3] - r[0])


def unwritten(cfg, out_dir, rows):
    """Our addresses in .data that no enumerated-data record writes (an assembled module's `dd ?` and
    iterated tables: `omf.Section.unwritten`): the linked image holds whatever ilink32's buffer held there,
    in the original too.  From `link.data_layout`'s pieces at each module's place in the map."""
    out = set()
    lay = link.data_layout(cfg, out_dir)
    at = {r[2]: r[0] for r in rows.get("_DATA", [])}
    for key, segs in lay.items():
        va = at.get(key)
        if va is None:
            continue
        pos = va
        for kind, name, size, s in segs.get("_DATA", []):
            for a, b in s.unwritten:
                out.update(range(pos + a, pos + b))
            pos += size
    return out


def thunk_span(io, ig):
    """The import thunks (`jmp [slot]`, after the last module of .text) of both images as one Mapper extra:
    [(our first thunk, their length, 'import thunks', the original's first)]; empty when either has none."""
    a, b = io.import_thunks(), ig.import_thunks()
    if not a or not b:
        return []
    lo, hi = min(a), max(a) + 6
    return [(lo, hi - lo, "import thunks", min(b))]


def _pos(it):
    return it.voff if it.voff is not None else it.off


def _start(it):
    """Where an item starts to move what follows it in a module-relative comparison: the earlier of its
    offset in ours and in the original (a function the original has earlier opens a hole there)."""
    return min(x for x in (_pos(it), it.oo) if x is not None)


def _order(rec):
    rec["order"] = sorted((it for it in rec["items"] if it.off is not None or it.oo is not None), key=_start)
    byoff = sorted((it for it in rec["items"] if it.off is not None), key=_pos)
    rec["byoff"], rec["offs"] = byoff, [_pos(it) for it in byoff]
    return rec["order"]


def cause_at(rec, x, sizes=True):
    """The item whose cause decides module offset x of ours: the item covering it if it has a cause, else
    the last listed item before it (what moved it), else None (in place).  Of several before it, the last
    that is not a `size` (an open function's size moves what follows it only until a cause of another kind
    does: that one still moves it once the open functions have their size, so the byte is counted there).
    `sizes` False: `size` items move nothing (the layout `account` compensates them in)."""
    best = best_size = None
    for it in rec["order"]:
        start = _start(it)
        if start > x:
            break
        if not it.cause or (it.cause == "size" and not sizes):
            continue
        p = _pos(it)
        if p is not None and p <= x < p + _align(max(it.size if it.room is None else max(it.size, it.room), 1)):
            return it
        if it.cause == "size":
            best_size = it
        else:
            best = it
    return best or best_size


def item_at(rec, x):
    i = bisect.bisect_right(rec["offs"], x) - 1
    if i >= 0:
        it = rec["byoff"][i]
        p = _pos(it)
        if p <= x < p + _align(max(it.size, it.room or 0)):
            return it
    return None


def _adjust(rec, even):
    """Each item's offset in the layout compared: ours, or (`even`) ours with every `size` item given the
    original's room for it, so what follows it sits where it would once the open function has its size.
    -> [(our offset, adjustment from there on)], ascending."""
    steps, adj = [(0, 0)], 0
    for it in sorted((i for i in rec["items"] if i.off is not None), key=lambda i: i.off):
        it.voff = it.off + adj
        if even and it.cause == "size" and it.room is not None:
            adj += it.room - _align(it.size)
            steps.append((it.off + _align(it.size), adj))
    return steps


def _adj_at(steps, x):
    i = bisect.bisect_right(steps, (x, 1 << 40)) - 1
    return steps[i][1] if i >= 0 else 0


def account(io, ig, rows, recs, even=False, blank=frozenset()):
    """`.text` of each analysed module compared with the original at the module's ORIGINAL address, wherever
    ours sits.  A relocated operand is right when its target, taken back to the original's address by the
    distance of the module it lies in, is the original's word; a relative call or jump likewise (its target
    and its own site both taken back).  `even`: every open function (`size`) is given the original's room
    first, in its own module and in the module a word points into, as the stand-ins do (reference/image/):
    what is left is what differs for another reason.

    Each differing byte is put down to a cause: the item of ours there when it is not at its place, else
    the item before it in the module that moved it, else (an item at its place) a word that points at code
    not at its place (`pointer:CAUSE`, the target's), else `content` (the function's own bytes: an open
    function, a REF).  Bytes one side has past the other's extent count with the module's first cause.
    -> ({cause: bytes}, {(key, cause, item name): bytes}, bytes compared)."""
    mp = Mapper(rows, thunk_span(io, ig))
    text = {r[2]: r for r in rows["_TEXT"]}
    steps = {key: _adjust(rec, even) for key, rec in recs.items()}
    for rec in recs.values():
        _order(rec)

    def back(t):
        """Our address -> the original's, the module's own open functions compensated (`even`)."""
        r = mp.find(t)
        if r is None:
            return t
        if r[3] is None:
            return None
        z = t - r[0]
        if r[4] == "_TEXT" and r[2] in steps:
            z += _adj_at(steps[r[2]], z)
        return r[3] + z
    total, detail = collections.Counter(), collections.Counter()
    compared = 0
    for key, rec in recs.items():
        va, ln, _, og = text[key]
        st = steps[key]
        size = rec["size"] + (st[-1][1] if even else 0)
        n = min(size, rec["orig_size"])
        compared += n
        # ours as compared: each byte's offset in the compared layout (a size item's missing room is padding)
        a = io.off(va)
        mine = bytearray(n + 4)
        own = [-1] * (n + 4)                             # compared offset -> our offset, -1 for padding
        for x in range(rec["size"]):
            y = x + _adj_at(st, x) if even else x
            if 0 <= y < n and own[y] < 0:
                mine[y] = io.mem[a + x]
                own[y] = x
        b = ig.off(og)
        theirs = ig.mem[b:b + n]
        rb = ig.reloc[b:b + n]
        cover, differ, tgt = bytearray(n + 4), bytearray(n + 4), {}

        def word(y, m, t):
            """Our word at compared offset y, taken back (m None: nothing to take back), against the original's."""
            th = struct.unpack_from("<I", theirs, y)[0] if y + 4 <= n else None
            for j in range(4):
                if y + j >= n:
                    break
                cover[y + j] = 1
                if m is None or th is None:
                    d = mine[y + j] != theirs[y + j]
                else:
                    d = (m >> 8 * j) & 0xFF != (th >> 8 * j) & 0xFF
                if d:
                    differ[y + j] = 1
                    if t is not None:
                        tgt[y + j] = t
        for it in rec["byoff"]:
            u = it.unit
            if u is None:
                continue
            for o, kind, target, addend in u.fixups():
                x = it.off + o
                y = x + (_adj_at(st, x) if even else 0)
                if y + 4 > n or x + 4 > rec["size"]:
                    continue
                v = struct.unpack_from("<i", io.mem, a + x)[0]
                if kind == "rel":
                    if io.reloc[a + x]:
                        continue
                    t = (va + x + 4 + v) & 0xFFFFFFFF
                    tm = back(t)
                    word(y, None if tm is None else (tm - (og + y + 4)) & 0xFFFFFFFF, t)
                elif kind == "abs" and io.reloc[a + x]:
                    t = v & 0xFFFFFFFF
                    tm = back(t)
                    word(y, tm if rb[y] else None, t)
        for y in range(0, n):
            if rb[y] and not cover[y]:
                word(y, None, None)                      # the original relocates a word ours does not
        for y in range(n):
            if not (differ[y] or (not cover[y] and mine[y] != theirs[y])):
                continue
            if own[y] < 0:
                cause, who = "size", None
                c = cause_at(rec, y, not even)
                if c is not None:
                    cause, who = c.cause, c
            else:
                c = cause_at(rec, y, not even)
                if c is not None:
                    cause, who = c.cause, c
                else:
                    cause, who = "content", item_at(rec, y)
                    t = tgt.get(y)
                    if t is not None:
                        r = mp.find(t)
                        if r is not None and r[3] is None:
                            cause = "pointer:unplaced"
                        elif r is not None and r[2] in recs and r[4] == "_TEXT":
                            z = t - r[0]
                            tc = cause_at(recs[r[2]], z + (_adj_at(steps[r[2]], z) if even else 0), not even)
                            if tc is not None:
                                cause = "pointer:" + tc.cause
                    if even and who is not None and who.cause == "size":
                        cause = "size"
            total[cause] += 1
            detail[(key, cause, who.name if who is not None else None)] += 1
        extra = abs(size - rec["orig_size"])
        if extra:
            c = next((it for it in rec["order"] if it.cause and (not even or it.cause != "size")), None)
            total[c.cause if c else "size"] += extra
            detail[(key, c.cause if c else "size", c.name if c else None)] += extra

    def pointer(t):
        """The cause a word of data or code pointing at our address t differs by, when taken back it is not
        the original's: the item there or what moved it, `pointer:unplaced` (a module with no original
        address and none to infer), else None."""
        r = mp.find(t)
        if r is not None and r[3] is None:
            return "pointer:unplaced"
        if r is not None and r[2] in recs and r[4] == "_TEXT":
            z = t - r[0]
            tc = cause_at(recs[r[2]], z + (_adj_at(steps[r[2]], z) if even else 0), not even)
            if tc is not None:
                return "pointer:" + tc.cause
        return None
    # .data: each module at its original address (inferred for one with none: after the one before it), and
    # what lies in no module (the _INIT_/_EXIT_ tables at its head) at its own address
    data = {"total": collections.Counter(), "detail": collections.Counter(), "compared": 0, "inferred": 0, "sites": []}
    lo, hi = io.data
    spans = []
    pos = lo
    for r in sorted(r for r in mp.rows if r[4] == "_DATA"):
        if r[0] > pos:
            spans.append((pos, r[0] - pos, "(no module)", pos, True))
        spans.append((r[0], r[1], r[2], r[3], r[2] in {x[2] for x in rows["_DATA"] if x[3] is not None}))
        pos = max(pos, r[0] + r[1])
    for va, n, key, og, own in spans:
        if og is None:
            data["total"]["unplaced"] += n
            continue
        n = max(0, min(n, hi - va, ig.data[1] - og))
        data["compared"] += n
        if not own:
            data["inferred"] += n
        a, b = io.off(va), ig.off(og)
        x = 0
        while x < n:
            ra, rb = io.reloc[a + x], ig.reloc[b + x]
            if (ra or rb) and x + 4 <= n:
                v, w = io.u32(va + x), ig.u32(og + x)
                if ra and rb:
                    m = back(v)
                    ok = m == w
                else:
                    m, ok = None, False
                if not ok:
                    c = (pointer(v) if ra and rb else None) or ("pointer:elsewhere" if ra and rb else
                                                                "relocated in one image only")
                    k = 4 if m is None else sum(1 for j in range(4) if (m >> 8 * j) & 0xFF != (w >> 8 * j) & 0xFF)
                    data["total"][c] += k
                    data["detail"][(key, c)] += k
                    if not c.startswith("pointer:") or c == "pointer:elsewhere":
                        data["sites"].append((key, va + x, og + x, c, v, w))
                x += 4
                continue
            if io.mem[a + x] != ig.mem[b + x]:
                c = ("unwritten (no record writes it: ilink32's buffer)" if va + x in blank else
                     "outside every module (the head of .data: the _INIT_/_EXIT_ records, the pad after them)"
                     if key == "(no module)" else
                     "content" if own else "content (no original address: placed by inference)")
                data["total"][c] += 1
                data["detail"][(key, c)] += 1
                if not c.startswith("unwritten"):
                    data["sites"].append((key, va + x, og + x, c, io.mem[a + x], ig.mem[b + x]))
            x += 1
    for rec in recs.values():
        for it in rec["items"]:
            it.voff = None
        _order(rec)
    return {"total": total, "detail": detail, "compared": compared, "data": data}


