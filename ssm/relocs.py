"""The base-relocation table's entry ORDER, and what the original's order says about its objects.

ilink32's rule, read out of the linker (reference/LINK.md, "The relocation table's order"): a segment's entries are
its fixup targets' groups (a target: an external, a virtual segment or one of the unit's own segments; a
fixup of the other kind closes a target's group) in the order of each group's LAST fixup, each group in
record order (`group_order`); the segments in address order, the import thunks after the code, the TLS
directory last (`segments`); per page, chunks of 64 written newest first (`write_pages`, `unchunk`).
`predict` gives our own table entry for entry.

So, for a block holding the same entries in another order, the original's order is cut into the groups the
rule allows and set against ours (`explain`): one of our targets in two groups is two targets there
(`split`: a vtable override the original defines in the class body, a virtual segment of its own); two in
one group are one there (`joined`: one object, one unit's own data); a later segment's entry before an
earlier one's says the two modules are one unit there (`analyse` explains them as one).  Each reading is
checked by applying the rule to it.  It works on any link: a block whose entries differ (a module that
sits off while the open functions have other sizes) is counted and set aside."""
import collections
import os
import struct

from . import link, omf


def table(pe):
    """An image.PE's base-relocation table: [(page va, [entry va, ...] in table order)] (HIGHLOW only)."""
    rva, size = pe.dirs[5]
    out, j = [], rva
    while j + 8 <= rva + size:
        page, n = struct.unpack_from("<II", pe.mem, j)
        if n < 8:
            break
        ents = struct.unpack_from("<%dH" % ((n - 8) // 2), pe.mem, j + 8)
        out.append((pe.base + page, [pe.base + page + (e & 0xFFF) for e in ents if e >> 12 == 3]))
        j += n
    return out


class Site:
    __slots__ = ("module", "section", "target", "own", "record", "va", "what")

    def __init__(self, module, section, target, own, record, va, what=None):
        self.module, self.section, self.target, self.own, self.record, self.va = module, section, target, own, record, va
        self.what = what          # an own-segment site: the variable or function it points into, by the object's records

    @property
    def run(self):
        return (self.module, self.section)

    @property
    def key(self):
        """The group key: the target, an own segment being the module's own."""
        return (self.module, self.target) if self.own else (None, self.target)


def places(cfg, out_dir, objs):
    """{id(Section): va} of every segment of the last link's objects that the link lays out: each code
    segment at its module's place in the map (its own `_TEXT` first, then the virtual code segments it
    owns, `link.emitted`), each data piece where `link.data_layout` puts it."""
    from . import image
    mapfile = os.path.join(out_dir, link.MAP)
    rows, _, _ = image._layout(cfg, out_dir, mapfile)
    em = link.emitted(cfg, out_dir)
    lay = link.data_layout(cfg, out_dir, objs)
    start = {}
    for seg, rs in rows.items():
        start[seg] = {}
        for va, ln, k, og in rs:
            start[seg].setdefault(k, va)
    place = {}
    for key, os_ in objs:
        t = start["_TEXT"].get(key)
        if t is not None:
            va = t
            for o in os_:
                for s in o.sections:
                    if not s.virtual and s.cls == "CODE" and s.name == "_TEXT":
                        place[id(s)] = va
                        va += s.size
            vs = {s.name: s for o in os_ for s in o.sections if s.virtual and s.cls == "CODE"}
            for name, size in em.get(key, ()):
                if name in vs:
                    va = (va + 3) & ~3
                    place[id(vs[name])] = va
                    va += size
        for seg in ("_DATA", "_BSS"):
            d = start[seg].get(key)
            if d is None:
                continue
            for kind, name, size, s in lay.get(key, {}).get(seg, ()):
                place[id(s)] = d
                d += size
    return place


def sites(cfg, out_dir, objs=None):
    """{va: Site} for every segment-relative (ABS) fixup of the last link's objects that the link lays out
    (`places`).  And the publics: {name: module key} of the non-virtual definitions."""
    objs = objs if objs is not None else link._link_objects(cfg, out_dir)
    place = places(cfg, out_dir, objs)
    out, defined = {}, {}
    for key, os_ in objs:
        for o in os_:
            for name, (s, off) in o.publics.items():
                if not s.virtual:
                    defined.setdefault(name, key)
            names = collections.defaultdict(list)
            for sec, off, name, *_ in o.datasyms:
                names[id(sec)].append((off, name))
            for name, (sec, off) in o.publics.items():
                names[id(sec)].append((off, name))
            for sec, off, ln, name in o.procs:
                names[id(sec)].append((off, name))
            for v in names.values():
                v.sort()

            def what(sec, off):
                best = None
                for o_, n in names.get(id(sec), ()):
                    if o_ > off:
                        break
                    best = n
                return best
            for s in o.sections:
                base = place.get(id(s))
                if base is None:
                    continue
                for ri, f in enumerate(s.records or s.fixups):
                    if f[1] != omf.ABS:
                        continue
                    t = f[2]
                    if isinstance(t, str):
                        name, own = t, False
                    elif t.virtual:
                        name, own = t.name, False
                    else:
                        name, own = t.name, True
                    out[base + f[0]] = Site(key, s.name, name, own, ri, base + f[0], what(t, f[3]) if own else None)
    return out, defined


JOIN = {}          # external name -> one target key: `ssm image --relocs --one` (what if these were one symbol)


def _tkey(t):
    if isinstance(t, str):
        return JOIN.get(t, t)
    return ("seg", t.name) if t.virtual else ("own", id(t))


def predict_joined(cfg, out_dir, groups, exe=None):
    """`predict` with each list of external names in `groups` taken as ONE target (one object, referred to by
    one symbol, where ours has several)."""
    JOIN.clear()
    for n, g in enumerate(groups):
        for name in g:
            JOIN[name] = ("one", n)
    try:
        return predict(cfg, out_dir, exe=exe)
    finally:
        JOIN.clear()


def differing(ours, original):
    """The pages whose block differs between two tables ([(page, [entry va])])."""
    a, b = dict(ours), dict(original)
    return [p for p in sorted(set(a) | set(b)) if a.get(p) != b.get(p)]


def symbol_addrs(cfg):
    """{linker name: its address in the original} (state/symbols.tsv): `explain` takes two externals for one
    object only when they sit close together."""
    out = {}
    try:
        with open(os.path.join(cfg.state, "symbols.tsv")) as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 2 and p[0].startswith("0x"):
                    out.setdefault(p[1], int(p[0], 16))
    except OSError:
        pass
    return out


def segment_order(s):
    """One segment's base-relocation sites (offsets) in the order ilink32 adds them: its fixups grouped
    by target, a group per run of one target's fixups of one kind (segment- or self-relative), the
    groups in the order of their LAST fixup, a group's fixups in record order (0x0040de0c, 0x0040de88,
    0x00402c54)."""
    recs = s.records or s.fixups
    return [recs[i][0] for i in group_order([(_tkey(f[2]), f[1] == omf.REL) for f in recs])
            if recs[i][1] == omf.ABS]


def group_order(recs):
    """The rule on a segment's fixups given as [(target, self-relative?)] in record order: the indices of
    the segment-relative ones in the order ilink32 adds their base relocations.

    The object reader keeps a segment's fixups in record order (FIXUPP, 0x0040a6d8).  0x0040de0c chains
    each fixup to the previous one of the same target symbol (the symbol's +0x18 holds the chain's last;
    a fixup of the other kind closes the chain), and at the segment's end marks each chain's LAST fixup
    as a group head.  0x0040de88 walks the fixups in record order and writes a group at each head, its
    offsets from the last back to the first; 0x00402c54 applies them from the end of that list, so each
    group's entries go out in record order, the groups in the order of their last fixup."""
    last, kind, groups = {}, {}, []
    for i, (k, rel) in enumerate(recs):
        if k in last and kind[k] != rel:
            groups.append((last[k][-1], kind[k], last.pop(k)))
        last.setdefault(k, []).append(i)
        kind[k] = rel
    for k, fs in last.items():
        groups.append((fs[-1], kind[k], fs))
    groups.sort(key=lambda g: g[0])
    return [i for _, rel, fs in groups if not rel for i in fs]


def runtime_members(cfg, out_dir):
    """[(module key, [Obj])] of the runtime library's members the last link pulled (ilink32 searches
    the runtime by itself, so link.tsv does not name them): every module of the map that no token names."""
    from . import image
    rows, _, _ = image._layout(cfg, out_dir, os.path.join(out_dir, link.MAP))
    known = {k for k, _, _ in link.read_tokens(out_dir)}
    want = []
    for seg in ("_TEXT", "_DATA", "_BSS"):
        for va, ln, k, og in rows.get(seg, []):
            if k not in known and k not in want and ":" in k:
                want.append(k)
    mods = {}
    for lib, rt in link.libraries(cfg):
        for o in omf.load(lib):                 # the whole library: its members' references to its TLS
            mods.setdefault("%s:%s" % (os.path.basename(lib), o.member), o)
    return [(k, [mods[k]]) for k in want if k in mods]


CHUNK = 64         # entries per page chunk (0x00401fbc: 0x88 bytes); a page's chunks are written newest first


def predict(cfg, out_dir, objs=None, exe=None):
    """Our table as ilink32 writes it: [(page va, [entry va, ...])], from the objects' fixups and the map
    (and the TLS directory's place, from the linked exe when given)."""
    return write_pages(v for _, _, _, vs in segments(cfg, out_dir, objs, exe) for v in vs)


def write_pages(vas):
    """Entries in the order ilink32 adds them -> the table: each page's entries in chunks of 64
    (0x00401ffc), a page's chunks newest first (0x00401fbc puts a new chunk at the head of the page's
    list; 0x00403550 writes the list from the head; an odd chunk gets a zero entry after it)."""
    pages = collections.defaultdict(list)
    for va in vas:
        pages[va & ~0xFFF].append(va)
    out = []
    for page in sorted(pages):
        es = pages[page]
        chunks = [es[i:i + CHUNK] for i in range(0, len(es), CHUNK)]
        out.append((page, [v for c in reversed(chunks) for v in c]))
    return out


def unchunk(es):
    """A block's entries as written -> the order they were added (`write_pages` undone)."""
    n = len(es)
    k = (n + CHUNK - 1) // CHUNK
    r = n - CHUNK * (k - 1)
    chunks = [es[:r]] + [es[r + CHUNK * i:r + CHUNK * (i + 1)] for i in range(k - 1)]
    return [v for c in reversed(chunks) for v in c]


PUBLICS = {}        # the last `segments` call's {module key: {public name: its segment's name}}


def segments(cfg, out_dir, objs=None, exe=None):
    """[(base va, module key, Section or None, [entry va in the order added])] in the order ilink32 adds
    them; Section None for the import thunks and the TLS directory."""
    objs = list(objs if objs is not None else link._link_objects(cfg, out_dir))
    rt = runtime_members(cfg, out_dir)
    objs += rt
    place = places(cfg, out_dir, objs)
    # a runtime member's virtual code segments follow its _TEXT, each at a multiple of 4, unless an
    # earlier module defines one (link.emitted does not cover the members the runtime search pulls)
    have = {s.name for _, os_ in objs for o in os_ for s in o.sections if s.virtual and id(s) in place}
    starts = sorted(place.values())
    import bisect
    for key, os_ in rt:
        for o in os_:
            text = [s for s in o.sections if not s.virtual and s.cls == "CODE" and id(s) in place]
            if not text:
                continue
            # the map lists perror's and _umask's _TEXT at 3 bytes before the next member: ilink32 laid
            # out none of it (its fixups make no entry); such a segment overlaps the next one
            s0 = text[0]
            j = bisect.bisect_right(starts, place[id(s0)])
            if j < len(starts) and starts[j] < place[id(s0)] + s0.size:
                for s in text:
                    del place[id(s)]
                continue
            va = place[id(text[-1])] + text[-1].size
            for s in o.sections:
                if s.virtual and s.cls == "CODE" and s.name not in have:
                    va = (va + 3) & ~3
                    place[id(s)] = va
                    va += s.size
                    have.add(s.name)
    # the _INIT_/_EXIT_ records at the head of .data: each class's segments in link order, unaligned
    # (`_INIT_` .. `_INITEND_`, then `_EXIT_` .. `_EXITEND_`)
    segrows, bases = link.read_map(os.path.join(out_dir, link.MAP))
    va = bases["_DATA"][0]
    for cls in ("INITDATA", "EXITDATA"):
        for end in (False, True):
            for key, os_ in objs:
                for o in os_:
                    for s in o.sections:
                        if s.cls == cls and s.name.endswith("END_") == end:
                            place[id(s)] = va
                            va += s.size
    # the sequence ilink32 adds entries in (0x00403354): the segments by address (code, then data), the
    # import thunks between (0x00402bd8: `jmp [slot]`, 6 bytes each, from the last module's end, 4-aligned,
    # to the end of _TEXT), the TLS directory's four pointers last (0x004034d5)
    seq = []
    PUBLICS.clear()
    for key, os_ in objs:
        for o in os_:
            for name, (s, off) in o.publics.items():
                if not s.virtual:
                    PUBLICS.setdefault(key, {})[name] = s.name
            for s in o.sections:
                if id(s) in place:
                    seq.append((place[id(s)], key, s, [place[id(s)] + off for off in segment_order(s)]))
    end = max(a + n for a, n, m in segrows["_TEXT"])
    th = (end + 3) & ~3
    thi = bases["_TEXT"][0] + bases["_TEXT"][1]
    pe = None
    if exe:
        from . import image
        pe = image.PE(exe)
    ts, v = [], th
    while v + 6 <= thi:                       # a DLL's group ends in two bytes (reference/LINK.md, "The stamp")
        if pe is not None and pe.mem[v - pe.base:v - pe.base + 2] != b"\xff\x25":
            v += 2
            continue
        ts.append(v + 2)
        v += 6
    seq.append((th, "import thunks", None, ts))
    seq.sort(key=lambda x: x[0])
    if pe is not None and pe.dirs[9][1]:
        t = pe.base + pe.dirs[9][0]
        seq.append((t, "TLS directory", None, [t, t + 4, t + 8, t + 12]))
    return seq


def _runs(idx):
    """A sequence of record indices cut where it descends: each piece holds whole groups (a group is
    in record order, so a descent is always a group boundary)."""
    out = []
    for i in idx:
        if out and out[-1][-1] < i:
            out[-1].append(i)
        else:
            out.append([i])
    return out


def explain(s, base, original, at, own=None, addrs=None):
    """What the original's order says about one segment.  original: {page: [entry va in the order the
    original added them]} (this segment's entries only).

    In the original's sequence a group is a contiguous run in record order, and the groups stand in the
    order of their last entries.  So cut it where our target changes or the record order descends (the
    finest grouping our targets allow); where a piece's last entry is later than the next piece's last,
    the two are one group (`joined`: two of our targets are one in the original); one of our targets
    left in two pieces is two targets there (`split`: a function or variable of ours the original refers
    to through a symbol of its own, an inline or another unit's public; or a self-relative fixup of the
    same target between them, a call where ours has none).  A group stands at its last fixup in the
    WHOLE segment, so a piece's end is its target's last record anywhere; a piece that ends too early is
    joined with a target whose group ends where the original puts it: for an external, a part of the same
    object (`addrs`: within 0x100 bytes in the original's data), on any page (ssVehicleModule's
    _g_ssTeamsEnabled with _g_ssAllowMixedTech, a page later); else a target later on this page.  The
    grouping found is checked by applying the rule to it.  -> ([(kind, our target(s), [items])], reproduced?).

    s may also be a list of (Section, base) of consecutive modules: their fixups as ONE unit's (each
    unit's own segments one target by name, the other unit's publics its own), base then unused."""
    parts = s if isinstance(s, list) else [(s, base)]
    recs, vas = [], []
    mine = dict(own or {})                  # a merged unit's publics: {name: its segment's name}
    for s_, b in parts:
        for f in (s_.records or s_.fixups):
            recs.append(f)
            vas.append(b + f[0])
    merged = len(parts) > 1
    lab, chain, kind = [], {}, {}
    for f in recs:                          # our groups: a target's fixups between two of the other kind
        t = f[2]
        k = ("own", t.name) if merged and not isinstance(t, str) and not t.virtual else _tkey(t)
        if merged and isinstance(t, str) and t in mine:
            k = ("own", mine[t])
        rel = f[1] == omf.REL
        if k in kind and kind[k] != rel:
            chain[k] = chain.get(k, 0) + 1
        kind[k] = rel
        lab.append((k, chain.get(k, 0)))
    rel = [f[1] == omf.REL for f in recs]
    va_of = {i: vas[i] for i, f in enumerate(recs) if f[1] == omf.ABS}
    idx_of = {v: i for i, v in va_of.items()}
    want = {p: [idx_of[v] for v in vs if v in idx_of] for p, vs in original.items()}

    def name(i):
        st = at.get(va_of.get(i))
        if st is None:
            return str(lab[i][0])
        return (st.what or st.target) if st.own else st.target

    # A group stands where its LAST fixup is, in the whole segment (its other pages included), so each label's
    # end is its last record anywhere; joined labels (one target in the original) end at the later of the two.
    end, kind_of = {}, {}
    for i, l in enumerate(lab):
        end[l] = i
        kind_of[l] = rel[i]
    up = {}

    def find(l):
        while up.get(l, l) != l:
            l = up[l]
        return l

    gmax = dict(end)                         # a root's group end

    def gend(l):
        return gmax[find(l)]

    def near(l, c):                          # two externals one object: their places in the original are close
        a, b = (addrs or {}).get(l[0]), (addrs or {}).get(c[0])
        return abs(a - b) if isinstance(l[0], str) and isinstance(c[0], str) and a is not None and b is not None \
            else None

    steps, multi = [], []
    for p in sorted(want):
        pieces = []
        for i in want[p]:
            if pieces and lab[pieces[-1][-1]] == lab[i] and pieces[-1][-1] < i:
                pieces[-1].append(i)
            else:
                pieces.append([i])
        on_page = [lab[pc[0]] for pc in pieces]
        prev = -1
        for n, pc in enumerate(pieces):      # a group must end after the one before it: find its partner
            l = lab[pc[0]]
            if gend(l) < prev:
                later = [gend(x) for x in on_page[n + 1:] if gend(x) > prev]
                nxt = min(later) if later else len(recs)
                cands = [c for c in end if find(c) != find(l) and kind_of[c] == kind_of[l] and prev < gend(c)]
                # an external's partner is a part of the same object (close in the original's data), anywhere in
                # the segment; else a target later on this page (the next group the entry is applied with)
                close = sorted((gend(c) >= nxt, near(l, c), gend(c), c) for c in cands
                               if near(l, c) is not None and near(l, c) < 0x100)
                if close:
                    c = close[0][3]
                else:
                    here = [c for c in cands if c in on_page[n + 1:] and gend(c) < nxt]
                    c = min(here, key=gend) if here else None
                if c is not None:
                    nm = sorted({name(i) for q in pieces[n + 1:] for i in q if lab[i] == c}) or [str(c[0])]
                    steps.append(("joined", (l[0], c[0]), nm if c in on_page else nm + ["(not on this page)"]))
                    a, b = find(l), find(c)
                    up[b] = a
                    gmax[a] = max(gmax[a], gmax[b])
            prev = max(prev, gend(l))
        # a target's pieces with others between them whose entries lie between in record order: one group there
        # (the others are joined with it), not a split
        for k in dict.fromkeys(find(lab[pc[0]]) for pc in pieces):     # page order: a set's varies per run
            ns = [n for n, pc in enumerate(pieces) if find(lab[pc[0]]) == k]
            if len(ns) < 2:
                continue
            seq = [i for pc in pieces[ns[0]:ns[-1] + 1] for i in pc]
            if seq == sorted(seq):
                for pc in pieces[ns[0] + 1:ns[-1]]:
                    c = lab[pc[0]]
                    if find(c) != k:
                        steps.append(("joined", (lab[pieces[ns[0]][0]][0], c[0]), sorted({name(i) for i in pc})))
                        b = find(c)
                        up[b] = k
                        gmax[k] = max(gmax[k], gmax[b])
        merged_ = []                         # pieces of one group (joined targets) next to each other are one
        for pc in pieces:
            if merged_ and find(lab[merged_[-1][-1]]) == find(lab[pc[0]]) and merged_[-1][-1] < pc[0]:
                merged_[-1] = merged_[-1] + pc
            else:
                merged_.append(list(pc))
        pieces = merged_
        seen = collections.defaultdict(list)
        for n, pc in enumerate(pieces):
            seen[find(lab[pc[0]])].append(n)
        for k, ns in seen.items():
            if len(ns) > 1:
                multi.append((p, k, [pieces[n] for n in ns]))

    # A target left in several pieces on a page: one piece is its own group, the others are other targets there.
    # Which one is its own is what makes the rule give the original's order: first the piece holding its last
    # record, then each other piece in turn (a target whose group goes on to a later page has its own piece LAST
    # on this page: a site the original refers to through another symbol, a generated constructor in a virtual
    # segment, stands before it: ssHudMtrIntDamage's `push offset Slot::Slot`).
    def build(choice):
        sp, st_ = {}, []
        for (p, k, pcs), own in zip(multi, choice):
            for n, pc in enumerate(pcs):
                if n != own:
                    st_.append(("split", k[0], sorted({name(i) for i in pc})))
                    for i in pc:
                        sp[i] = ("split", p, n)
        new = [sp.get(i, find(lab[i])) for i in range(len(recs))]
        # check: the rule on the grouping found gives the original's order on every page
        got = group_order([(new[i], rel[i]) for i in range(len(recs))])
        return st_, all([i for i in got if (va_of[i] & ~0xFFF) == p] == want[p] for p in want)

    first = [max(range(len(pcs)), key=lambda n: pcs[n][-1]) for _, _, pcs in multi]
    split_steps, ok = build(first)
    if not ok:
        for j, (_, _, pcs) in enumerate(multi):
            for own in range(len(pcs)):
                if own == first[j]:
                    continue
                c = list(first)
                c[j] = own
                st2, ok2 = build(c)
                if ok2:
                    split_steps, ok = st2, ok2
                    break
            if ok:
                break
    out = []
    for st in steps + split_steps:
        if st not in out:
            out.append(st)
    return out, ok


def analyse(ours, original, at, segs, addrs=None):
    """ours, original: `table`s; at: `sites`' map; segs: `segments` of our link.  -> dict:
    blocks: {"equal", "order", "entries", "only_ours"} counts; order: [page va] of the blocks in another
    order; entries_other: blocks whose entries differ; findings: {module key: [{"section", "pages",
    "steps", "reproduced"}]} (`explain`); unknown: entries of a block in another order no segment of
    ours accounts for."""
    g = dict(original)
    res = {"blocks": collections.Counter(), "order": [], "entries_other": [], "findings": {}, "unknown": 0}
    seg_of = {}
    for n, (base, key, s, vs) in enumerate(segs):
        for v in vs:
            seg_of[v] = n
    differ = collections.defaultdict(dict)       # segment number -> {page: the original's order}
    merged = {}                                  # page -> {segment number} its order mixes
    for page, es in ours:
        ge = g.get(page)
        if ge is None:
            res["blocks"]["only_ours"] += 1
            continue
        if es == ge:
            res["blocks"]["equal"] += 1
            continue
        if sorted(es) != sorted(ge):
            res["blocks"]["entries"] += 1
            res["entries_other"].append(page)
            continue
        res["blocks"]["order"] += 1
        res["order"].append(page)
        res["unknown"] += sum(1 for v in es if v not in seg_of)
        a, b = unchunk(es), unchunk(ge)
        pa, pb = collections.defaultdict(list), collections.defaultdict(list)
        for v in a:
            pa[seg_of.get(v)].append(v)
        for v in b:
            pb[seg_of.get(v)].append(v)
        for n in pa:
            if pa[n] != pb[n] and n is not None:
                differ[n][page] = pb[n]
        # the segments' own order on the page (ilink32 adds a segment's entries at once): a later
        # segment's entry before an earlier one's says the two are one segment there (one unit)
        order = [seg_of.get(v) for v in b]
        for j in range(1, len(order)):
            x, y = order[j - 1], order[j]
            if x is not None and y is not None and x > y:
                for n in range(y, x + 1):
                    merged.setdefault(page, set()).add(n)
    # merged units: the segments a page's order mixes, explained as one unit's
    groups = []
    for page, ns in sorted(merged.items()):
        ns = set(ns)
        for gr in groups:
            if gr & ns:
                gr |= ns
                break
        else:
            groups.append(ns)
    done = set()
    for gr in groups:
        ns = sorted(n for n in gr if segs[n][2] is not None and not segs[n][2].virtual)
        if len(ns) < 2:
            continue
        keys = [segs[n][1] for n in ns]
        parts = [(segs[n][2], segs[n][0]) for n in ns if segs[n][2] is not None]
        vas = {v for n in ns for v in segs[n][3]}
        pages = {}
        for page, es in ours:
            ge = g.get(page)
            if ge and sorted(es) == sorted(ge) and es != ge:
                sub = [v for v in unchunk(ge) if v in vas]
                if sub:
                    pages[page] = sub
        own = {}
        for k in keys:
            own.update(PUBLICS.get(k, {}))
        steps, ok = explain(parts, None, pages, at, own, addrs)
        res["findings"].setdefault(keys[0], []).append({
            "section": "%s merged with %s" % (segs[ns[0]][2].name, ", ".join(keys[1:])), "pages": sorted(pages),
            "steps": steps, "reproduced": ok, "units": keys})
        done.update(ns)
    for n, pages in sorted(differ.items()):
        if n in done:
            continue
        base, key, s, vs = segs[n]
        if s is None:
            res["findings"].setdefault(key, []).append({"section": key, "pages": sorted(pages), "steps": [],
                                                        "reproduced": False})
            continue
        steps, ok = explain(s, base, pages, at, addrs=addrs)
        res["findings"].setdefault(key, []).append({"section": s.name, "pages": sorted(pages), "steps": steps,
                                                    "reproduced": ok})
    return res


def _tname(k, defined, mod):
    if isinstance(k, tuple) and k[0] == "own":
        return "its own segment"
    if isinstance(k, tuple) and k[0] == "seg":
        return "%s (virtual segment)" % k[1]
    if isinstance(k, tuple) and k[0] == "new":
        return k[1]
    d = defined.get(k)
    return "%s (%s)" % (k, "defined in %s" % d if d and d != mod else "its own public" if d else "external")


def lines(res, defined, module=None, full=False):
    """The findings in words, per module and segment."""
    out = []
    for mod in sorted(res["findings"], key=lambda m: min(p for f in res["findings"][m] for p in f["pages"])):
        if module and module != mod:
            continue
        for f in res["findings"][mod]:
            where = " ".join("0x%x" % p for p in f["pages"][:6]) + (" .." if len(f["pages"]) > 6 else "")
            head = "  %s %s [pages %s]: " % (mod, f["section"], where)
            if not f["steps"]:
                if f.get("units") and f["reproduced"]:
                    out.append(head + "%s are ONE unit in the original (their fixups as one unit's give its "
                               "order exactly)" % " and ".join(f["units"]))
                else:
                    out.append(head + ("nothing found that gives the original's order" if not f["reproduced"]
                                       else "equal"))
                continue
            words = []
            for kind, k, names in f["steps"]:
                ns = ", ".join(names[:6]) + (" .." if len(names) > 6 else "")
                if kind == "split":
                    words.append("%s are another target than %s" % (ns, _tname(k, defined, mod)))
                else:
                    words.append("%s and %s are one target (%s)" % (_tname(k[0], defined, mod),
                                                                    _tname(k[1], defined, mod), ns))
            out.append(head + "; ".join(words) + ("  [reproduces the original's order]" if f["reproduced"]
                                                   else "  [does NOT reproduce the original's order]"))
    return out


def summary(res):
    b = res["blocks"]
    return "%d equal, %d in another order, %d with other entries" % (b["equal"], b["order"], b["entries"])


def block_lines(ours, original, at, pages):
    """Each named block's two sequences side by side, by group."""
    g = dict(original)
    out = []
    for page, es in ours:
        if page not in pages:
            continue
        out.append("block 0x%08x: %d entries" % (page, len(es)))
        ge = g.get(page, [])
        for i in range(max(len(es), len(ge))):
            a = es[i] if i < len(es) else None
            b = ge[i] if i < len(ge) else None
            sa, sb = at.get(a), at.get(b)
            out.append("  %4d  %s %-44s  %s %s" % (
                i, "%03x" % (a - page) if a else "   ", (sa.module.split("/")[-1] + " " + sa.target)[:44] if sa else "",
                "%03x" % (b - page) if b else "   ", (sb.module.split("/")[-1] + " " + sb.target)[:44] if sb else ""))
    return out
