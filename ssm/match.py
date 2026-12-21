"""Link-free matcher: decide, from object files alone, which compiled functions are the original's.

A unit is one function of a module's _TEXT or one virtual segment (template/inline function, vtable,
type descriptor).  A unit MATCHES at an address when
  * every byte outside its fixup sites equals the image there,
  * its absolute fixup sites are exactly the image's relocation sites in that range, and
  * every fixup, read back out of the image, points at the address its target symbol really has.
The last condition is what a link would establish; here it is established by agreement: each matched
unit testifies where the symbols it references live, and a symbol has one address.

Nothing is keyed by name on disk.  Addresses are found by content search and by propagation from
units already placed, so renaming a function, moving it to another file or changing its signature
needs no bookkeeping at all.
"""
import os
import re
import struct
from collections import Counter, defaultdict

from .omf import ABS, REL, TLS

MATCH, REF, DIFF, LOST, EXTRA = "MATCH", "REF", "DIFF", "LOST", "EXTRA"
# A virtual code segment (template instance, out-of-line inline, thunk set) that nothing the link lays out
# reaches: ilink32 discards it, so it has no bytes in the image and is no open work (`Resolver._unused`).
UNUSED = "UNUSED"
TABLE_MAX = 1 << 14   # bytes of a data item whose pointers are followed
DATA_MAX = 256        # bytes of a module-local data item compared where code refers to it
LIKE_MIN = 0.6        # share of a lost function's four-byte runs that must line up at one place in unmatched code
STRINGS_MIN = 3       # string literals a file needs before their absence from the image says the file is not in it
FAR = 1 << 16         # matched neighbours further apart than this say nothing about what lies between them
CALL_CONTEXT = 2      # instructions that must agree before and after a call for its target to be believed
PAD_MAX = 4           # two functions of one file are adjacent in the image when fewer bytes than this lie between them
MARK_WEIGHT = 2000    # an address stated in the source beats inference; disagreeing callers then show as REF
SEED_WEIGHT = 1000    # a symbol address carried over from the last full scan outvotes one module
UNIQUE_MIN = 12       # fixed bytes a unit needs before one content hit alone places it; smaller ones need a referrer or neighbour
_FLOW_END = (0xC3, 0xC2, 0xE9, 0xEB, 0xFF, 0xCC)


class Unit:
    __slots__ = ("obj", "sec", "off", "size", "names", "cands", "va", "how", "status", "badrefs", "key",
                 "nfix", "gname", "line", "mark", "dname", "said")

    def __init__(self, obj, sec, off, size, names):
        self.obj, self.sec, self.off, self.size, self.names = obj, sec, off, size, names
        self.cands = ()
        self.va = None
        self.dname = None         # display name of a static function, from debug records
        self.line = None          # (file, line) of the first statement, from -y line records
        self.mark = None          # address the source states for this function (//@ 0x...)
        self.nfix = 0
        self.how = ""
        self.status = LOST
        self.badrefs = []
        self.said = None          # the votes this unit cast where it was placed (so a wrong placement can be taken back)
        self.gname = sec.name if sec.virtual else None          # a virtual segment is a global symbol
        self.key = self.gname or "%s|%s+%x" % (obj.label, sec.name, off)

    @property
    def name(self):
        return self.names[0] if self.names else (self.dname or "%s+0x%x" % (self.sec.name, self.off))

    @property
    def is_code(self):
        return self.sec.is_code

    def fixups(self):
        """This unit's fixups as (offset within unit, kind, target, addend)."""
        lo, hi = self.off, self.off + self.size
        if self.sec.virtual:
            return self.sec.fixups
        return [(o - lo, k, t, a) for (o, k, t, a) in self.sec.fixups if lo <= o < hi]

    def data(self):
        return self.sec.data[self.off:self.off + self.size]


def split_units(obj):
    """Units of one object: functions of each real code segment, and each virtual segment whole."""
    units = []
    pub_at = defaultdict(list)
    for name, (sec, off) in obj.publics.items():
        pub_at[(sec.index, off)].append(name)
    for sec in obj.sections:
        if sec.virtual:
            if sec.size:
                units.append(Unit(obj, sec, 0, sec.size, [sec.name]))
            continue
        if not sec.is_code or not sec.size:
            continue
        d = sec.data
        covered = bytearray(sec.size + 4)
        for (o, kind, target, addend) in sec.fixups:
            covered[o:o + 4] = b"\1\1\1\1"
        starts = {off for (si, off) in pub_at if si == sec.index}
        for s2 in obj.sections:
            for (o, kind, target, addend) in s2.fixups:
                if target is sec and 0 <= addend < sec.size and addend % 4 == 0:
                    if kind == REL or s2 is not sec:
                        starts.add(addend)
        # Calls between functions of one module carry NO fixup: bcc32 resolves them itself.  They are
        # found by their encoding and become implicit relative fixups, so a neighbour of a different
        # size does not make an otherwise identical caller differ.
        calls = []
        for op in (b"\xe8", b"\xe9"):
            i = d.find(op)
            while i >= 0 and i + 5 <= sec.size:
                if not covered[i + 1] and not covered[i + 4] and not covered[i]:
                    t = i + 5 + struct.unpack_from("<i", d, i + 1)[0]
                    if 0 <= t < sec.size and t % 4 == 0:
                        calls.append((i, t))
                i = d.find(op, i + 1)

        def plausible(s):
            if s == 0 or (sec.index, s) in pub_at:
                return True
            j = s - 1
            while j > 0 and d[j] == 0x90 and s - j <= 3:
                j -= 1
            # a start follows a return/jump (plus padding); anything else is a label inside a function
            return d[j] in _FLOW_END or (j >= 2 and d[j - 2] == 0xC2) or (j >= 4 and d[j - 4] in (0xE9, 0xE8))

        exact = {off: name for (psec, off, size, name) in obj.procs if psec is sec}
        if exact:
            # the compiler's own debug records: every function, including statics nothing references
            ok = sorted(set(exact) | {0})
        else:
            # no debug records (a prebuilt library): infer starts from symbols, calls and data references
            ok = sorted({s for s in starts if plausible(s)} | {t for (_, t) in calls if plausible(t)} | {0})
        bounds = ok[1:] + [sec.size]
        import bisect
        extra = []
        for (i, t) in calls:
            k = bisect.bisect_right(ok, i) - 1
            if ok[bisect.bisect_right(ok, t) - 1] == t and t != ok[k]:
                extra.append((i + 1, REL, sec, t))
        if extra:
            sec.fixups = sorted(sec.fixups + extra, key=lambda f: f[0])
        for a, b in zip(ok, bounds):
            end = b
            while end > a and d[end - 1] == 0x90 and b - end < 3:
                end -= 1
            u = Unit(obj, sec, a, end - a, sorted(pub_at.get((sec.index, a), [])))
            u.dname = exact.get(a)
            units.append(u)
    return units


def _gaps(unit):
    """Fixup-free byte runs of a unit: [(start, end)].

    The bytes no LEDATA record of the object gives (`Section.unwritten`) are left out as well: ilink32
    does not write them.  The runtime pads a function with `xchg bx,bx` (87 db) in an iterated-data
    record, and in the linked image those bytes are whatever ilink32's buffer held (00 00 after RAND.C's
    _srand, 17 8b after SETARGV.C's __setargv): the six such ranges our link lays out each hold the
    original's bytes there and none holds 87 db."""
    skip = [(o, o + 4) for (o, kind, target, addend) in unit.fixups()]
    if unit.sec.unwritten and not unit.sec.virtual:
        lo, hi = unit.off, unit.off + unit.size
        skip += [(max(a, lo) - lo, min(b, hi) - lo) for a, b in unit.sec.unwritten if a < hi and b > lo]
        skip.sort()
    out, pos = [], 0
    for a, b in skip:
        if a > pos:
            out.append((pos, a))
        pos = max(pos, b)
    if pos < unit.size:
        out.append((pos, unit.size))
    return out


def check(image, unit, va, data=None, gaps=None, fix=None):
    """True when the unit's fixed bytes and relocation sites equal the image at va."""
    if va < image.lo or va + unit.size > image.hi:
        return False
    data = unit.data() if data is None else data
    base = va - image.base
    mem = image.mem
    for a, b in (gaps if gaps is not None else _gaps(unit)):
        if mem[base + a:base + b] != data[a:b]:
            return False
    fix = unit.fixups() if fix is None else fix
    nabs = 0
    rel = image.reloc
    for (o, kind, target, addend) in fix:
        if kind == ABS:
            nabs += 1
            if not rel[base + o]:
                return False
        elif kind == TLS and rel[base + o]:
            return False                               # an offset in the thread-local block is never relocated
    return image.relocs_in(va, unit.size) == nabs


def mismatch(image, unit, va):
    """Number of fixed bytes that differ from the image at va (for ranking near misses)."""
    data = unit.data()
    base = va - image.base
    mem = image.mem
    n = 0
    for a, b in _gaps(unit):
        x, y = mem[base + a:base + b], data[a:b]
        if x != y:
            n += sum(1 for p, q in zip(x, y) if p != q) + abs(len(x) - len(y))
    return n


def similar(image, unit, va):
    """Share of the unit's four-byte runs (fixups blanked) found in the image near va: 0..1."""
    d = bytearray(unit.data())
    for (o, kind, target, addend) in unit.fixups():
        d[o:o + 4] = b"\0\0\0\0"
    d = bytes(d)
    grams = {d[i:i + 4] for i in range(len(d) - 3)}
    if not grams:
        return 0.0
    span = image.bytes_at(va, int(unit.size * 1.3) + 16)
    return sum(1 for g in grams if g in span) / len(grams)


def search(image, unit, limit=48):
    """Addresses in the image where the unit matches, found from its longest fixed run."""
    gaps = _gaps(unit)
    unit.nfix = sum(g[1] - g[0] for g in gaps)
    if not gaps:
        return ()
    a, b = max(gaps, key=lambda g: g[1] - g[0])
    if b - a < 5:
        return ()
    data = unit.data()
    fix = unit.fixups()
    lo, hi = image.text if unit.is_code else image.data
    needle = data[a:b]
    mem = image.mem
    pos = lo - image.base + a
    stop = hi - image.base
    out = []
    tries = 0
    while True:
        k = mem.find(needle, pos, stop)
        if k < 0:
            break
        tries += 1
        va = k - a + image.base
        if check(image, unit, va, data, gaps, fix):
            out.append(va)
            if len(out) >= limit:
                break
        if tries > 20000:
            break
        pos = k + 1
    return tuple(out)


def implied(image, unit, va, fixup):
    """The address the image gives this fixup's target symbol (target base, addend removed)."""
    o, kind, target, addend = fixup
    site = va + o
    if kind == ABS:
        return (image.u32(site) - addend) & 0xFFFFFFFF
    if kind == REL:
        return (site + 4 + image.i32(site) - addend) & 0xFFFFFFFF
    if kind == TLS:
        return (image.u32(site) - addend) & 0xFFFFFFFF     # the target's offset in the thread-local block
    return None


class Resolver:
    """Places every unit and settles one address per symbol."""

    def __init__(self, image, units, seeds=None, starts=None, order=None):
        self.starts = starts or []                # the original's function starts, when a list of them is configured
        self.order = order                        # scan.LinkOrder: what the link links, in its order (a whole scan)
        self.unused = []                          # the units set aside as UNUSED (`_unused`)
        self.kept = None                          # virtual segment name -> the copy the link lays out (`_linked_reach`)
        self.image = image
        self.units = units
        self.votes = defaultdict(Counter)        # symbol key -> Counter(va)
        self.segbase = defaultdict(Counter)      # (obj label, segment) -> Counter(base va)
        self.segrefs = defaultdict(list)         # (obj label, segment) -> [(offset referred to, base it implies, by)]
        self.by_key = defaultdict(list)
        self.by_name = defaultdict(list)
        self.text_units = defaultdict(list)      # (obj label, section) -> units in offset order
        self.at = {}                             # (obj label, section index, offset) -> unit
        for u in units:
            self.by_key[u.key].append(u)
            for n in u.names:
                self.by_name[n].append(u)
            if not u.sec.virtual:
                self.text_units[(u.obj.label, u.sec.index)].append(u)
                self.at[(u.obj.label, u.sec.index, u.off)] = u
        for name, va in (seeds or {}).items():
            self.votes[name][va] += SEED_WEIGHT
        for u in units:
            if u.mark is not None:
                self.votes[u.key][u.mark] += MARK_WEIGHT
        self.symbols = {}
        self.tlsvotes = defaultdict(Counter)     # ("tls", name or label|segment) -> Counter(offset in the thread-local block)
        self.tls = {}
        self._seeded = set((seeds or {}).values())   # addresses the last full scan gave some symbol
        self._denied = defaultdict(set)          # template key -> addresses another instance holds by its references
        self._inst_note = {}                     # template key -> what is known of an instance that has no address
        self._heard = set()
        self._layouts = {}
        self._tables, self._cuts = set(), {}
        self.whole = seeds is None                # every object is here (a scan), not one file checked against the last scan
        names = image.thunk_names() if hasattr(image, "thunk_names") else {}
        self.thunk_at = names                     # linker name -> import thunk va, from the image's import directory
        self.thunks = set(names.values())
        self._defset = None

    def _defined(self):
        """Every name the linked objects define (their publics), and the image's imports."""
        if self._defset is None:
            d = set(self.thunk_at)
            objs = getattr(self, "all_objs", None) or {id(u.obj): u.obj for u in self.units}.values()
            for o in objs:
                d.update(o.publics)
            self._defset = d
        return self._defset

    def _target_key(self, unit, target, addend):
        """(vote key, unit or None) for a fixup target."""
        if isinstance(target, str):
            return target, None
        if target.virtual:
            return target.name, None
        if target.is_code:
            t = self.at.get((unit.obj.label, target.index, addend))
            if t is not None:
                return t.key, t
            return None, None
        return None, None

    def _testify(self, u):
        img = self.image
        said = u.said = []
        for f in u.fixups():
            o, kind, target, addend = f
            if kind == TLS:
                v = implied(img, u, u.va, f)
                for key, at in self._tls_keys(u, target, v):
                    self.tlsvotes[key][at] += 1
                    said.append((key, at, None))
                continue
            if kind not in (ABS, REL):
                continue
            v = implied(img, u, u.va, f)
            if not isinstance(target, str) and not target.virtual:
                if target.is_code:
                    t = self.at.get((u.obj.label, target.index, addend))
                    if t is not None:
                        self.votes[t.key][(v + addend) & 0xFFFFFFFF] += 1
                        said.append((t.key, (v + addend) & 0xFFFFFFFF, None))
                else:
                    self.segbase[(u.obj.label, target.name)][v] += 1
                    self.segrefs[(u.obj.label, target.name)].append((addend, v, u.name))
                    if kind == ABS and u.is_code and target.cls != "BSS":
                        self._table(u, target, addend, (v + addend) & 0xFFFFFFFF)
                continue
            key = target if isinstance(target, str) else target.name
            if u.sec.virtual:
                # A template or inline function is emitted into every module that uses it: its copies
                # are one witness, not one each.  (Identical instances for other types sit elsewhere in
                # the image; twelve copies placed on a neighbour's body once outvoted six real callers.)
                if (u.key, key, v) in self._heard:
                    continue
                self._heard.add((u.key, key, v))
                said.append((key, v, (u.key, key, v)))
            else:
                said.append((key, v, None))
            self.votes[key][v] += 1

    def _tls_keys(self, u, target, v):
        """What a thread-local operand says, as (key, offset in the thread-local block): a named
        variable is at v; a TLS segment of the file starts at v, and so each variable it defines is at
        v plus its offset.  The block is laid out by the linker like data, so these must agree."""
        if isinstance(target, str):
            return [(("tls", target), v)]
        out = [(("tls", "%s|%s" % (u.obj.label, target.name)), v)]
        out += [(("tls", n), (v + off) & 0xFFFFFFFF) for n, (s, off) in u.obj.publics.items() if s is target]
        return out

    def _unplace(self, u):
        """Take a placement back, with the votes it cast from there (the testimony of a template
        instance placed on another instance's bytes is that other instance's)."""
        for key, v, heard in u.said or ():
            c = (self.tlsvotes if isinstance(key, tuple) else self.votes).get(key)
            if c is not None and c[v] > 0:
                c[v] -= 1
                if not c[v]:
                    del c[v]
            if heard is not None:
                self._heard.discard(heard)
        u.said = None
        u.va, u.how = None, ""

    def _table(self, u, sec, addend, at):
        """Matched code that points at an item of its file's data says where the original keeps that
        item.  The pointers in the item then say where the original keeps what they point to: the
        functions of a callback table, the strings of a name table."""
        img = self.image
        key = (id(sec), addend)
        if key in self._tables or not 0 <= addend < sec.size:
            return
        self._tables.add(key)
        if id(sec) not in self._cuts:
            cuts = {sec.size}
            for s2 in u.obj.sections:
                cuts.update(a for (o, k, t, a) in s2.fixups if t is sec)
            self._cuts[id(sec)] = (sorted(cuts), sorted(f for f in sec.fixups if f[1] == ABS))
        cuts, ptrs = self._cuts[id(sec)]
        import bisect
        end = min(cuts[bisect.bisect_right(cuts, addend)], addend + TABLE_MAX)
        if not (img.lo <= at and at + (end - addend) <= img.hi):
            return
        for (o, kind, target, a2) in ptrs[bisect.bisect_left(ptrs, (addend,)):]:
            if o + 4 > end:
                break
            site = at + (o - addend)
            if not img.is_reloc(site):
                return                                 # not the same table: stop believing it
            tv = img.u32(site)
            if isinstance(target, str):
                self.votes[target][(tv - a2) & 0xFFFFFFFF] += 1
            elif target.virtual:
                self.votes[target.name][(tv - a2) & 0xFFFFFFFF] += 1
            elif target.is_code:
                t = self.at.get((u.obj.label, target.index, a2))
                if t is not None:
                    self.votes[t.key][tv] += 1

    def _place(self, u, va, how):
        u.va, u.how = va, how
        self._testify(u)
        return True

    def _voted(self, u):
        c = Counter()
        c.update(self.votes.get(u.key, ()))
        for n in u.names:
            if n != u.key:
                c.update(self.votes.get(n, ()))
        return c

    def _guesses(self, u, neighbours=True):
        """Addresses worth testing for an unplaced unit: what its referrers say, then what its placed
        neighbours in the module imply (a module's code is contiguous in the image)."""
        denied = self._denied.get(u.key, ()) if u.sec.virtual else ()
        out = [va for va, _ in self._voted(u).most_common(3 + len(denied)) if va not in denied][:3]
        if neighbours and not u.sec.virtual:
            row = self.text_units[(u.obj.label, u.sec.index)]
            k = self.row_pos[id(u)]
            for nb in (row[k - 1] if k else None, row[k + 1] if k + 1 < len(row) else None):
                if nb is not None and nb.va is not None and nb.how != "target":
                    want = nb.va + (u.off - nb.off)
                    if want not in out:
                        out.append(want)
        return out

    def _linked_reach(self):
        """The virtual segments the link lays out, by ilink32's rule (`link.emitted`, checked there against
        the map): a virtual segment is kept when a segment that is itself laid out refers to it, and of its
        definitions only the first module's in link order is kept, so only that copy's references reach
        further (ts_partInstance's ~Resource<MaterialList> calls an out-of-line unlock that the kept copy
        does not).  The roots are the non-virtual segments of the objects link.order names (the runtime's
        members included: a pulled member's own virtual segments are laid out after it, XXTYPE.CPP's).  None
        without a link order or outside a whole scan."""
        if not (self.order and self.whole):
            return None
        objs, seen = [], set()
        for u in self.units:
            if id(u.obj) not in seen:
                seen.add(id(u.obj))
                objs.append(u.obj)
        pos = {id(o): self.order.pos(o) for o in objs}
        defs = {}
        for o in sorted((o for o in objs if pos[id(o)] is not None), key=lambda o: pos[id(o)]):
            for s in o.sections:
                if s.virtual and s.name not in defs:
                    defs[s.name] = s
        self.kept = defs
        reached, stack = set(), []

        def visit(t):
            name = t if isinstance(t, str) else (t.name if t.virtual else None)
            if name is None or name in reached or name not in defs:
                return
            reached.add(name)
            stack.append(defs[name])
        for o in objs:
            if pos[id(o)] is not None:
                for s in o.sections:
                    if not s.virtual:
                        for f in s.fixups:
                            visit(f[2])
        while stack:
            for f in stack.pop().fixups:
                visit(f[2])
        return reached

    def _unused(self):
        """Set aside the virtual code units the link does not lay out (`_linked_reach`): no address, no
        testimony, status UNUSED.  Borland emits a class template's members whether or not they are called,
        and their bytes often equal another instance's (every `Vector<T>::increment` is one body), so a
        content hit says nothing about them."""
        reach = self._linked_reach()
        self.unused = []
        if reach is None:
            return
        keep = []
        for u in self.units:
            if u.sec.virtual and u.is_code and u.sec.name not in reach:
                u.status, u.va, u.how = UNUSED, None, ""
                self.unused.append(u)
            else:
                keep.append(u)
        self.units = keep

    def _unused_notes(self):
        """Each UNUSED unit's reason: what the link does, and where its bytes are in the original."""
        at = {}
        for u in self.units:
            if u.va is not None and u.is_code and u.status == MATCH:
                at.setdefault(u.va, u.name)
        for u in self.unused:
            if u.cands:
                v = u.cands[0]
                who = at.get(v)
                where = "; its bytes occur at %d address%s of the original, the first 0x%08x%s" % (
                    len(u.cands), "" if len(u.cands) == 1 else "es", v,
                    " (%s MATCHes there)" % who if who else "")
            else:
                where = ""
            u.how = ("not laid out: nothing the link lays out refers to it (ilink32 keeps a virtual segment only "
                     "when a laid-out segment refers to it, the first copy in link order)" + where)

    def run(self):
        img = self.image
        self._unused()
        self.row_pos = {}
        for row in self.text_units.values():
            for k, u in enumerate(row):
                self.row_pos[id(u)] = k
        pending = []
        shared = self._shared_bytes()
        for u in self.units:
            if len(u.cands) == 1 and u.nfix >= UNIQUE_MIN and u.key not in shared:
                self._place(u, u.cands[0], "unique")
            else:
                pending.append(u)
        pending = self._propagate(pending)
        pending = self._instances(pending, shared)
        pending = self._order_neighbours(pending)
        self._settle(pending)

    def _order_neighbours(self, pending):
        """A module of one code segment and no template instances, none of whose functions is placed, sits
        where the link puts it: after the module before it in link.order, or before the one after it, at
        the alignment its segment asks for (the object's SEGDEF; trying 1, 2, 4 and 16 alike left CVTFAK.C
        and CVTFAKW.C, two identical modules in a row, with two places each in 1.004, where ATOL.C ends on
        an odd address).  Of those addresses the one where all its
        functions' bytes and relocation sites are the original's is its, when there is one.  The runtime's
        smallest members have no run long enough to search for (CVTFAK.C: two 12-byte functions, `push`
        the message, `call __ErrorExit`; TZDATA.C, _tzset.ASM) and nothing refers to them from code."""
        if not (self.order and self.whole):
            return pending
        img = self.image
        mods = {}
        for u in self.units:
            o = u.obj
            if id(o) not in mods:
                mods[id(o)] = [self.order.pos(o), o, []]
            if u.is_code and not u.sec.virtual:
                mods[id(o)][2].append(u)
        simple = {}
        for k, (pos, o, us) in mods.items():
            secs = {id(u.sec) for u in us}
            if pos is None or len(secs) != 1 or any(s.virtual and s.cls == "CODE" and s.size for s in o.sections):
                continue
            simple[k] = (pos, o, sorted(us, key=lambda u: u.off), us[0].sec.size)
        ordered = sorted(simple.values(), key=lambda m: m[0])

        def start(m):
            for u in m[2]:
                if u.va is not None:
                    return u.va - u.off
            return None
        placed_any = False
        changed = True
        while changed:
            changed = False
            for i, m in enumerate(ordered):
                pos, o, us, size = m
                if start(m) is not None or any(u.size < 4 for u in us):
                    continue
                fw, bw = set(), set()
                al = us[0].sec.align
                if i and ordered[i - 1][0] == pos - 1 and start(ordered[i - 1]) is not None:
                    end = start(ordered[i - 1]) + ordered[i - 1][3]
                    fw = {(end + al - 1) & ~(al - 1)}
                if i + 1 < len(ordered) and ordered[i + 1][0] == pos + 1 and start(ordered[i + 1]) is not None:
                    nxt = start(ordered[i + 1])
                    bw = {nxt - size - k for k in range(16) if not (nxt - size - k) % al}
                # both neighbours placed: where both put it (two identical modules in a row, CVTFAK.C and
                # CVTFAKW.C, fit the room twice over from one side)
                cands = (fw & bw) if fw and bw else (fw | bw)
                good = [c for c in sorted(cands) if img.in_text(c) and all(check(img, u, c + u.off) for u in us)]
                if len(good) == 1:
                    for u in us:
                        self._place(u, good[0] + u.off, "order")
                    changed = placed_any = True
        if not placed_any:
            return pending
        return self._propagate([u for u in pending if u.va is None])

    def _propagate(self, pending):
        """Place what the placed units imply, until nothing more follows."""
        img = self.image
        changed = True
        while changed and pending:
            changed = False
            rest = []
            for u in pending:
                for va in self._guesses(u):
                    if va in u.cands or check(img, u, va):
                        self._place(u, va, "ref")
                        changed = True
                        break
                else:
                    rest.append(u)
            pending = rest
        return pending

    # -- template instances -------------------------------------------------------------------------
    # Borland emits a template member into every module that uses it, once per element type, and the
    # linker keeps one copy per mangled name: the image holds each type's instance at its own address,
    # in the code that follows the module that instantiated it first.  Where the bytes do not depend on
    # the type (every four-byte element gives the same `resize`), content alone cannot say which
    # instance is which.  What can: a reference (a matched caller), and where the module's code ends.

    def _shared_bytes(self):
        """Template keys whose bytes, fixups blanked, another template key has too.  A single content
        hit for one of them says that some instance is there, not that it is this one."""
        by = defaultdict(set)
        for u in self.units:
            if u.sec.virtual and u.is_code and u.size:
                d = bytearray(u.data())
                for (o, kind, target, addend) in u.fixups():
                    d[o:o + 4] = b"\0\0\0\0"
                by[bytes(d)].add(u.key)
        return {k for keys in by.values() if len(keys) > 1 for k in keys}

    def _instances(self, pending, shared):
        img = self.image
        inst = lambda u: u.sec.virtual and u.is_code
        # 1. One address, one instance.  Where instances of several keys sit at one address and the
        #    references to that address name one of them more often than any other, the others are
        #    taken back (they came from a mistyped caller or from a copy placed on another's bytes),
        #    and that address is not theirs from then on.
        for _ in range(4):
            held = defaultdict(set)
            for u in self.units:
                if u.va is not None and inst(u):
                    held[u.va].add(u.key)
            lose = []
            for va, keys in held.items():
                if len(keys) < 2:
                    continue
                w = {k: self.votes[k][va] if k in self.votes else 0 for k in keys}
                top = max(w.values())
                if top == 0 or sum(1 for x in w.values() if x == top) > 1:
                    continue
                lose += [(k, va) for k in keys if w[k] < top]
            if not lose:
                break
            for k, va in lose:
                self._denied[k].add(va)
                for u in self.by_key[k]:
                    if u.va == va:
                        self._unplace(u)
                        pending.append(u)
            pending = self._propagate(pending)
        # 2. No reference: the instance is among the code after the module that instantiates it.
        reach = self._reachable()
        taken = set(self._seeded)
        spans = []
        for u in self.units:
            if u.va is not None:
                taken.add(u.va)
                if u.is_code:
                    spans.append((u.va, u.va + u.size))
        spans.sort()
        starts = [a for a, _ in spans]
        import bisect

        def inside(va):
            k = bisect.bisect_right(starts, va) - 1
            return k >= 0 and spans[k][0] < va < spans[k][1]
        tail = self._tails()
        waiting = defaultdict(list)
        for u in pending:
            if inst(u) and u.key in reach:
                waiting[u.key].append(u)
        placed = False
        for key, us in sorted(waiting.items()):
            if any(u.va is not None for u in self.by_key[key]):
                continue
            u0 = us[0]
            occ = u0.cands if len(u0.cands) < 48 else search(img, u0, limit=4096)
            free = [a for a in occ if a not in taken and a not in self._denied[key] and not inside(a)]
            near = set()
            for label in {u.obj.label for u in self.by_key[key]}:
                for a, b in tail.get(label, ()):
                    near.update(x for x in free if a <= x < b)
            if len(near) == 1:
                va = near.pop()
                taken.add(va)
                for u in self.by_key[key]:
                    if u.va is None:
                        self._place(u, va, "after")
                placed = True
            elif occ and "%" in key:
                # a template's instance whose bytes are in the image, but not where we can say is its
                self._inst_note[key] = (len(occ), len(free), len(near))
        if placed:
            pending = self._propagate([u for u in pending if u.va is None])
        # 3. A key whose bytes other keys share, with one content hit and nothing else to go on: it is
        #    placed there, as one of the instances that could be, but says nothing about its callees.
        rest = []
        for u in pending:
            if (u.va is None and u.key in shared and len(u.cands) == 1 and u.nfix >= UNIQUE_MIN
                    and u.cands[0] not in self._denied[u.key]):
                u.va, u.how = u.cands[0], "unique"
            elif u.va is None:
                rest.append(u)
        return rest

    def _reachable(self):
        """Template keys our own functions use, directly or through other template members: an
        instance nothing uses was not linked (Borland emits a class template's members whether or not
        they are called)."""
        seen, todo = set(), []

        def visit(u):
            for (o, kind, target, addend) in u.fixups():
                k = target if isinstance(target, str) else target.name if target.virtual else None
                if k is not None and k not in seen and k in self.by_key:
                    seen.add(k)
                    todo.append(k)
        for u in self.units:
            if u.is_code and not u.sec.virtual:
                visit(u)
        while todo:
            for u in self.by_key[todo.pop()]:
                if u.is_code:
                    visit(u)
        return seen

    def _tails(self):
        """label -> [(lo, hi)]: the stretches of code that follow one of an object's placed functions,
        up to the next placed function of any object.  The linker puts the template instances it keeps
        from a module after the module's code (after its static constructor, and before the late
        inline virtuals that follow that), so they are in one of these; so is whatever of the module
        is not matched yet, which is not a template's bytes."""
        marks = sorted((u.va, u.va + u.size, u.obj.label) for u in self.units
                       if u.va is not None and u.is_code and not u.sec.virtual and u.how != "target")
        out = defaultdict(list)
        for k, (va, end, label) in enumerate(marks):
            nxt = marks[k + 1][0] if k + 1 < len(marks) else end + FAR
            if nxt > end:
                out[label].append((end, min(nxt, end + FAR)))
        return out

    def _settle(self, pending):
        img = self.image
        matched = [u for u in self.units if u.va is not None]
        # one address per symbol: a matched definition is authoritative, otherwise the references vote
        defs = defaultdict(Counter)
        for u in matched:
            defs[u.key][u.va] += 1
            for n in u.names:
                if n != u.key:
                    defs[n][u.va] += 1
        # References outvote definitions: when two modules define one name (the game's allocator
        # replacing the runtime's), the callers say which definition the image actually uses.
        sym = {}
        for k in set(self.votes) | set(defs):
            c = Counter()
            c.update(self.votes.get(k, ()))
            c.update(defs.get(k, ()))
            for va in self._denied.get(k, ()):
                del c[va]                              # another instance's address, by its references
            if k not in self.thunk_at:
                for va in [x for x in c if x in self.thunks]:
                    del c[va]                          # an import thunk is its own entry's, whoever calls it
            if c:
                sym[k] = c.most_common(1)[0][0]
        sym.update(self.thunk_at)                      # the image names its import thunks: no vote decides them
        for u in matched:
            want = sym.get(u.key)
            if want is not None and want != u.va:
                if check(img, u, want):
                    u.va, u.how = want, "ref"
                elif "|" in u.key and u.mark is None:
                    # Callers inside the file name this function by position, not by symbol.  Where its
                    # bytes matched is where it is; a caller whose original calls some other address is
                    # calling another function, however many of them there are.  (A `//@` marker is the
                    # exception: it is believed over the match, and the callers that disagree show REF.)
                    sym[u.key] = u.va
        self.symbols = sym
        self.tls = {k: c.most_common(1)[0][0] for k, c in self.tlsvotes.items() if c}
        self.conflicts = {k: c for k, c in self.votes.items() if len(c) > 1}
        for u in matched:
            self._judge(u)
        self._other_copy(matched)
        held = defaultdict(set)                        # address -> template keys placed there
        for u in matched:
            if u.sec.virtual:
                held[u.va].add(u.key)
        inside = self._inside_matched(matched)
        for u in pending:
            g = self._guesses(u, neighbours=False)
            if u.sec.virtual:
                # an address where another template's instance matches is that instance's, not this one's
                g = [va for va in g if not held.get(va, set()) - {u.key}]
            if not g and u.names and u.names[0] in sym:
                g = [sym[u.names[0]]]
            if not g:
                # A neighbour only suggests an address.  It is believed for a function that does not
                # match only when the code there resembles ours; otherwise the function stays LOST
                # until its source states the address.
                g = [va for va in self._guesses(u) if img.in_text(va) and similar(img, u, va) >= 0.5]
            if u.obj.prebuilt:
                # A library member's bytes are fixed: where they do not match, the code is some other
                # function's.  The middle of a function another module matches is never its address.
                g = [va for va in g if not inside(va, u.obj.label)]
            if g and img.lo <= g[0] < img.hi - u.size:
                u.va, u.how, u.status = g[0], "target", DIFF
            else:
                u.status = LOST
                if u.key in self._inst_note:
                    n, free, near = self._inst_note[u.key]
                    u.how = ("template instance: its bytes occur at %d address%s of the original, %d not claimed by another "
                             "function, %s after the code of the file%s that instantiate%s it; nothing refers to it from a "
                             "matched function" % (n, "" if n == 1 else "es", free,
                                                   "none" if not near else "%d" % near,
                                                   "s" if len({x.obj.label for x in self.by_key[u.key]}) > 1 else "",
                                                   "" if len({x.obj.label for x in self.by_key[u.key]}) > 1 else "s"))
        self._callers_say()
        if self.whole:
            self._lookalikes()
        self._series_before_diff()
        self._extras()
        self._unused_notes()

    def _other_copy(self, matched):
        """A virtual code unit judged REF that the matched code refers to at ANOTHER address with its bytes:
        it is there.  A small thunk set (`@SimGame@3$vsn`, three `add eax,-0x28; jmp`) has no run long
        enough to search for, so only a referrer places it, and a referrer can be wrong first: SimGame's
        virtual table, placed on EarthSiegeGame's (identical but for its pointers) before its own, testified
        EarthSiegeGame's thunk set at 0x00403684, and the votes it cast from there stay.  Its own table, in
        its place, points at 0x0059dcfc, where the bytes are the set's and its jumps land on SimGame's
        functions: the image keeps both sets."""
        keys = {u.key for u in matched if u.status == REF and u.sec.virtual and u.is_code}
        if not keys:
            return
        img = self.image
        said = defaultdict(set)
        for c in matched:
            if c.status not in (MATCH, REF):
                continue
            for f in c.fixups():
                o, kind, target, addend = f
                if kind not in (ABS, REL):
                    continue
                key = target if isinstance(target, str) else (target.name if target.virtual else None)
                if key in keys:
                    said[key].add(implied(img, c, c.va, f))
        held = {}
        for c in matched:
            if c.status == MATCH:
                held.setdefault(c.va, set()).add(c.key)
        for key in sorted(keys):
            us = [u for u in self.by_key[key] if u.va is not None]
            if not us or any(u.status == MATCH for u in us):
                continue
            for v in sorted(said[key] - {u.va for u in us}):
                if held.get(v, set()) - {key} or not all(check(img, u, v) for u in us):
                    continue
                old = [(u.va, u.how, u.status, u.badrefs) for u in us]
                was = self.symbols.get(key)
                self.symbols[key] = v
                for u in us:
                    u.va, u.how = v, "copy"
                    self._judge(u)
                if all(u.status == MATCH for u in us):
                    break
                if was is None:
                    self.symbols.pop(key, None)
                else:
                    self.symbols[key] = was
                for u, (va, how, st, bad) in zip(us, old):
                    u.va, u.how, u.status, u.badrefs = va, how, st, bad

    def _judge(self, u):
        """MATCH or REF for a unit whose bytes are the original's at u.va: every reference must land
        where the settled symbols are (self.symbols), and each of the file's strings and statics it
        refers to must have the original's content there, from one data base."""
        img, sym = self.image, self.symbols
        u.status = MATCH
        u.badrefs = []
        # A file's data segment has one base.  Every operand of this function into it must imply the
        # same one; an operand that implies another refers to a different static than the original's.
        bases = defaultdict(Counter)
        if u.is_code:
            for f in u.fixups():
                o, kind, target, addend = f
                if kind == ABS and not isinstance(target, str) and not target.virtual and not target.is_code:
                    bases[target.name][implied(img, u, u.va, f)] += 1
        # The base the function's operands into each segment are held to: the one most of them imply.  A tie
        # (two vectors' blocks swapped imply two bases three times each, beside the right one three times) is
        # broken by what the file's other placed functions imply; the operands that imply another are REF.
        chosen = {}
        for seg, c in bases.items():
            if len(c) > 1:
                top = max(c.values())
                tied = [b for b, n in c.items() if n == top]
                if len(tied) > 1:
                    fw = self.segbase.get((u.obj.label, seg), Counter())
                    tied.sort(key=lambda b: (-fw[b], b))
                chosen[seg] = tied[0]
        for f in u.fixups():
            o, kind, target, addend = f
            if kind == TLS:
                # an offset in the thread-local block: it must be where the other references put it
                v = implied(img, u, u.va, f)
                key, at = self._tls_keys(u, target, v)[0]
                if self.tls.get(key, at) != at:
                    u.badrefs.append((o, "thread-local " + key[1], at, self.tls[key]))
                continue
            if kind not in (ABS, REL):
                continue
            v = implied(img, u, u.va, f)
            key, t = self._target_key(u, target, addend)
            if key is None:
                if not isinstance(target, str) and not target.virtual and target.is_code:
                    # a reference into the middle of a function (jump table): it must be our own body
                    own = self.at_containing(u, target, addend)
                    if own is not None and own.va is not None and (v + addend) & 0xFFFFFFFF != own.va + (addend - own.off):
                        u.badrefs.append((o, "%s+0x%x" % (target.name, addend), v + addend, own.va + addend - own.off))
                elif kind == ABS and not isinstance(target, str) and not target.virtual:
                    # a string or static of this file: it has no symbol to agree on, so its content decides
                    at = (v + addend) & 0xFFFFFFFF
                    base = chosen.get(target.name)
                    if base is not None and v != base:
                        u.badrefs.append((o, "%s+0x%x" % (target.name, addend), at, (base + addend) & 0xFFFFFFFF))
                    elif not self._data_same(u.obj, target, addend, at):
                        u.badrefs.append((o, "%s+0x%x" % (target.name, addend), at, None))
                continue
            if (self.whole and isinstance(target, str) and not u.obj.prebuilt
                    and key not in self._defined()):
                # Nothing the link links defines it (a declaration left behind when a definition's
                # parameters changed): ilink32 leaves it unresolved, whatever address the votes give it.
                u.badrefs.append((o, key + " (defined by no linked object)", (v + addend) & 0xFFFFFFFF, None))
                continue
            want = sym.get(key)
            if t is not None:
                v = (v + addend) & 0xFFFFFFFF
            if want is None and v in self.thunks:
                # the original calls an import thunk, and it is another entry's (ours calls a function no
                # import of the image has, or an import the image lacks): a different callee
                u.badrefs.append((o, key, v, None))
                continue
            if want is not None and want != v:
                # A template instance or a class's type information is emitted into every module
                # that uses it, and the image can keep more than one copy (and identical instances
                # for other types).  A reference that lands on bytes equal to that unit's own is a
                # reference to it: which copy the linker chose is not something source decides.
                if any(c.sec.virtual and check(img, c, v) for c in self.by_key.get(key, ())[:4]):
                    continue
                if (not self.whole and "%" in key and not self.by_key.get(key) and t is None
                        and _same_code(img, want, v)):
                    # One file alone does not hold the instance (another file emits it): the original's
                    # code at the instance's address stands in for its bytes.
                    continue
                u.badrefs.append((o, key, v, want))
        if u.badrefs:
            u.status = REF

    def _series_before_diff(self):
        """A module's leading functions that sit back to back before its first located function.

        `_propagate` places a function from a placed neighbour, so a header-static series that opens a
        module (the ten `static` functions of the query headers) waits for the function after it to
        MATCH.  When that function is DIFF at a known address instead, the series is still where the
        original has it if the bytes say so: walked back from that address in our object's order and
        spacing (Borland aligns each function in the object as the linker keeps it), the original's
        bytes equal ours, outside relocated operands and on the relocation sites, for EVERY function of
        the run.  Then the run is placed there and each function judged as any matched one is.  Nothing
        is placed when one function fails, when a marker of the run says otherwise, when the run's bytes
        are too few to be evidence (UNIQUE_MIN together), or when another module's matched code occupies
        the range.  A run function that a weaker rule had put somewhere else (a resemblance, a symbol of
        another module's copy of the same static) takes this address instead."""
        img = self.image
        spans = sorted((u.va, u.va + u.size, u.obj.label) for u in self.units
                       if u.status in (MATCH, REF) and u.is_code and u.va is not None and not u.sec.virtual)
        import bisect
        starts = [s[0] for s in spans]

        def claimed(a, b, label):
            k = max(0, bisect.bisect_left(starts, a) - 1)
            while k < len(spans) and spans[k][0] < b:
                x, y, l = spans[k]
                if l != label and x < b and a < y:
                    return True
                k += 1
            return False
        placed = []                                    # ranges this step has given a series
        for row in self.text_units.values():
            # the module's leading functions that nothing matched; a DIFF one among them may be the
            # function after the series (the last such that every function before it agrees) or a series
            # function a weaker rule put elsewhere
            lead = []
            for u in row:
                if u.status in (MATCH, REF) or not u.is_code:
                    break
                lead.append(u)
            found = None
            for k in range(len(lead) - 1, 0, -1):
                d = lead[k]
                if d.status != DIFF or d.va is None:
                    continue
                run = lead[:k]
                vas = [d.va - (d.off - u.off) for u in run]
                if any(u.mark is not None and u.mark != va for u, va in zip(run, vas)):
                    continue
                if sum(b - a for u in run for a, b in _gaps(u)) < UNIQUE_MIN:
                    continue
                if not all(img.in_text(va) and check(img, u, va) for u, va in zip(run, vas)):
                    continue
                if claimed(vas[0], d.va, d.obj.label) or any(a < d.va and vas[0] < b for a, b in placed):
                    continue
                found = run, vas
                break
            if found is None:
                continue
            run, vas = found
            placed.append((vas[0], vas[-1] + run[-1].size))
            for u, va in zip(run, vas):
                if u.said:
                    self._unplace(u)
                u.va, u.how = va, "series"
                self._testify(u)
                self.symbols[u.key] = va
            for u in run:
                self._judge(u)

    @staticmethod
    def _inside_matched(units):
        """inside(va, label): True when va lies past the start of a code unit of another object among
        `units` (placed), within its bytes."""
        import bisect
        spans = sorted((u.va, u.va + u.size, u.obj.label) for u in units if u.va is not None and u.is_code)
        starts = [s[0] for s in spans]

        def inside(va, label):
            k = bisect.bisect_left(starts, va) - 1
            while k >= 0 and va - starts[k] < FAR:
                a, b, l = spans[k]
                if a < va < b and l != label:
                    return True
                k -= 1
            return False
        return inside

    def _callers_say(self):
        """A function that differs still calls what the original calls.  Its instructions are lined up
        with the original's at its address; where one of our calls to a LOST function sits on an
        original call, inside a run of instructions that agree, the original's target is that
        function's address.  The function becomes DIFF there: real, located, not yet right."""
        from . import asm
        img = self.image
        norm = re.compile(r"0x[0-9a-f]{5,8}")
        starts = set(self.starts)
        for _ in range(3):
            said = defaultdict(Counter)
            for c in self.units:
                if c.status != DIFF or not c.is_code or c.sec.virtual or c.size < 16:
                    continue
                want = []
                for (o, kind, target, addend) in c.fixups():
                    if kind != REL:
                        continue
                    key, t = self._target_key(c, target, addend)
                    ts = [t] if t is not None else self.by_name.get(key, ()) if key else ()
                    # (a library member is placed only by a matched caller: one that differs is no witness
                    # for fixed bytes that are not there)
                    ts = [x for x in ts if x.status == LOST and x.is_code and not x.sec.virtual and not x.obj.prebuilt]
                    if ts:
                        want.append((o, ts))
                if not want:
                    continue
                d = bytearray(c.data())
                for (o, kind, target, addend) in c.fixups():
                    d[o:o + 4] = b"\0\0\0\0"
                ours = asm.disasm(bytes(d), c.va)
                theirs = asm.disasm(img.bytes_at(c.va, min(self.extent(c.va), 2 * c.size + 64)), c.va)
                import difflib
                sm = difflib.SequenceMatcher(None, [norm.sub("A", t) for _, t in theirs],
                                             [norm.sub("A", t) for _, t in ours], autojunk=False)
                pair = {}
                for blk in sm.get_matching_blocks():
                    for k in range(CALL_CONTEXT, blk.size - CALL_CONTEXT):      # agreement on both sides of the call
                        pair[ours[blk.b + k][0]] = theirs[blk.a + k]
                for o, ts in want:
                    hit = pair.get(c.va + o - 1)               # the call opcode precedes its operand
                    if hit is None or not hit[1].startswith("call "):
                        continue
                    m = norm.search(hit[1])
                    if not m:
                        continue
                    va = int(m.group(0), 16)
                    if img.in_text(va) and (not starts or va in starts):
                        for t in ts:
                            said[id(t)][va] += 1
            if not said:
                break
            for u in self.units:
                if u.status == LOST and id(u) in said:
                    u.va, u.how, u.status = said[id(u)].most_common(1)[0][0], "target", DIFF

    def _lookalikes(self):
        """A LOST function gets an address when code nobody has matched resembles it: at least
        LIKE_MIN of its four-byte runs (fixups excluded) occur there at one common displacement.  It
        becomes DIFF, which is what it is: real, located, not yet right."""
        img = self.image
        lo, hi = img.text
        cov = bytearray(hi - lo)
        for u in self.units:
            if u.status in (MATCH, REF) and u.is_code and lo <= u.va < hi:
                cov[u.va - lo:u.va - lo + u.size] = b"\1" * u.size
        # Not a library member: its bytes cannot differ from themselves, so code that only resembles them
        # is some other function (MBSCPY.C's `repne scasb` inside a game function).
        lost = [u for u in self.units if u.status == LOST and u.is_code and not u.sec.virtual and u.size >= 32
                and not u.obj.prebuilt]
        if not lost:
            return
        mem, tb = img.mem, lo - img.base
        index = defaultdict(list)
        for p in range(hi - lo - 3):
            if not (cov[p] or cov[p + 3]):
                index[mem[tb + p:tb + p + 4]].append(p)
        for u in lost:
            d = bytes(u.data())
            fx = bytearray(len(d) + 4)
            for (o, kind, target, addend) in u.fixups():
                fx[o:o + 4] = b"\1\1\1\1"
            grams = [i for i in range(len(d) - 3) if not (fx[i] or fx[i + 3])]
            if len(grams) < 24:
                continue
            votes = Counter()
            for i in grams:
                hits = index.get(d[i:i + 4], ())
                if len(hits) <= 64:                    # a run found everywhere says nothing about where
                    for p in hits:
                        votes[p - i] += 1
            if not votes:
                continue
            at, n = votes.most_common(1)[0]
            if n < LIKE_MIN * len(grams):
                continue
            # The common displacement is where most of the body lines up.  Functions start aligned; a
            # different prologue leaves the displacement unaligned, and then the start is the nearest
            # aligned address before it that follows a return or padding.
            va = lo + at
            if va & 3:
                for va in range(va & ~3, max(lo, va - 32), -4):
                    b = mem[va - img.base - 3:va - img.base]
                    if b[2] in (0xC3, 0x90, 0xCC, 0x00) or b[0] == 0xC2:
                        break
                else:
                    continue
            if lo <= va < hi - u.size and not cov[va - lo]:
                u.va, u.how, u.status = va, "target", DIFF

    def _extras(self):
        self._find_extras()
        # A static initialiser or destructor is not a function anyone wrote: the compiler emits it for
        # the file's statics that have constructors.  When the original has none where ours would sit,
        # the thing to fix is those statics (they belong to another file, or are plain data there).
        for u in self.units:
            if u.status == EXTRA and re.match(r"_ST(CON|DES)\d+_$", u.name):
                u.status = LOST
                u.how = "compiler-generated for this file's statics with constructors; the original has none here: " + u.how
            elif u.status == EXTRA and u.line and u.line[0] and u.line[0].lower().endswith((".h", ".hpp", ".inl")):
                # an inline from a header that the compiler also emitted out of line in this file
                u.status = LOST
                u.how = "out-of-line copy of an inline from %s; the original did not emit one here: %s" % (
                    os.path.basename(u.line[0]), u.how)

    def _find_extras(self):
        """LOST functions the original has no room for become EXTRA.

        A file's functions are contiguous in the image in source order.  So when the nearest matched
        function before and the nearest one after sit back to back in the original, nothing was
        compiled between them there: whatever our source defines in between was invented by the
        rebuild.

        At a file's edge there is only one neighbour, and our files are not the original's files: the
        function could belong somewhere else.  There it is EXTRA only when matched code occupies the
        bytes next to the file's matched edge and, in addition, nothing refers to the function
        (references from other EXTRA functions do not count).  Only exact boundaries are trusted, and
        a function with open room beside it stays LOST.

        A whole file is EXTRA when nothing in it matches or has an address and none of its string
        literals (at least STRINGS_MIN of them) occurs in the image: it was not linked into the
        original.  A member function is EXTRA when our build emits run-time type information for its
        class and the class name is nowhere in the image."""
        img = self.image
        lo, hi = img.text
        cov = bytearray(hi - lo + PAD_MAX)
        for u in self.units:
            if u.status in (MATCH, REF) and u.is_code and lo <= u.va < hi:
                cov[u.va - lo:u.va - lo + u.size] = b"\1" * u.size
        mem = img.mem

        def copy_of(x):
            """Address of code in the image that x resembles, or None.  A function that resembles code
            which is there (matched by its twin in another file, or by its own earlier form) is a
            copy or a broken version of something real, not an invention."""
            d = bytes(x.data())
            tried = set()
            for (p, q) in _gaps(x):
                for w in range(p, q - 5, 3):           # six-byte pieces: one changed byte leaves most intact
                    k = mem.find(d[w:w + 6], lo - img.base, hi - img.base)
                    n = 0
                    while k >= 0 and n < 16:
                        va = k - w + img.base
                        if va not in tried and lo <= va < hi - x.size:
                            tried.add(va)
                            if similar(img, x, va) >= LIKE_MIN:
                                return va
                        k = mem.find(d[w:w + 6], k + 1, hi - img.base)
                        n += 1
                    if len(tried) > 512:
                        return None
            return None

        weak = []                                      # (unit, reason): EXTRA if nothing refers to it
        note = {}                                      # id(unit) -> what is known about a function that stays LOST
        room = {}                                      # id(unit) -> (lo, hi) of the unmatched bytes it would sit in

        def free(a, b):
            return (b - a) - sum(cov[a - lo:b - lo]) if lo <= a <= b <= hi else 0

        for row in self.text_units.values():
            if getattr(row[0].obj, "exact", None) is not True:
                for x in row:
                    note[id(x)] = "function boundaries in this file are inferred, not exact"
                continue
            if not any(u.status in (MATCH, REF) for u in row):
                for x in row:
                    note[id(x)] = "nothing in this file is matched"
                continue
            prev, run = None, []
            for u in row:
                if u.status in (MATCH, REF):
                    if prev is not None:
                        if 0 <= u.va - (prev.va + prev.size) < PAD_MAX:
                            for x in run:
                                c = copy_of(x)
                                if c is None:
                                    x.status, x.how = EXTRA, "0x%08x and 0x%08x are back to back" % (prev.va, u.va)
                                else:
                                    x.va, x.how, x.status = c, "target", DIFF      # a copy of what is there
                        else:
                            a, b = prev.va + prev.size, u.va
                            n = free(a, b) if 0 < b - a < FAR else 0
                            for x in run:
                                note[id(x)] = ("room: %d unmatched bytes between its matched neighbours, 0x%08x to 0x%08x" % (n, a, b)
                                               if n else "its matched neighbours are not adjacent in the image in file order")
                                if n:
                                    room[id(x)] = (a, b)
                    elif run and lo < u.va < hi and any(cov[u.va - lo - PAD_MAX:u.va - lo]):
                        weak += [(x, "nothing refers to it and matched code ends at 0x%08x, where this file's starts" % u.va)
                                 for x in run]
                    elif run and lo < u.va < hi:
                        a = u.va
                        while a > lo and not cov[a - 1 - lo] and u.va - a < FAR:
                            a -= 1
                        for x in run:
                            note[id(x)] = "room: %d unmatched bytes before the file's first matched function, 0x%08x to 0x%08x" % (u.va - a, a, u.va)
                            room[id(x)] = (a, u.va)
                    prev, run = u, []
                elif u.status == LOST:
                    run.append(u)
            if prev is not None and run and lo <= prev.va < hi:
                end = prev.va + prev.size
                if any(cov[end - lo:end - lo + PAD_MAX]):
                    weak += [(x, "nothing refers to it and matched code follows this file's at 0x%08x" % end) for x in run]
                else:
                    b = end
                    while b < hi and not cov[b - lo] and b - end < FAR:
                        b += 1
                    for x in run:
                        note[id(x)] = "room: %d unmatched bytes after the file's last matched function, 0x%08x to 0x%08x" % (b - end, end, b)
                        room[id(x)] = (end, b)
        # A static constructor or destructor follows the file's last function.  With no room at the edge,
        # the usual cause is a file whose functions are not in address order (what `ssm outline` reports).
        def disorder(x):
            if not re.match(r"_ST(CON|DES)\d+_$", x.name):
                return None
            row = self.text_units[(x.obj.label, x.sec.index)]
            vas = [y.va for y in row if y.va is not None and y.is_code]
            if all(a < b for a, b in zip(vas, vas[1:])):
                return None
            base = os.path.basename(x.obj.label)
            path = next((y.line[0] for y in row if y.line and y.line[0]
                         and os.path.splitext(os.path.basename(y.line[0]))[0] == base), None)
            return "the file is out of address order: `ssm outline %s --order`" % (os.path.relpath(path) if path else x.obj.label)
        for k, (x, why) in enumerate(weak):
            d = disorder(x)
            if d:
                weak[k] = (x, "%s (%s)" % (d, why))
            note[id(x)] = d + "; no room at the file's edge (matched code is there)" if d else ("no room at the file's edge (matched code is there), but something refers to it" if self.whole else
                                "no room at the file's edge (matched code is there); who refers to it needs a full scan")
        for u in self.units:
            if u.status == LOST and id(u) in note:
                u.how = note[id(u)]
        if not self.whole:                             # the rest needs every object loaded
            return
        # A file of which nothing matches, nothing has an address, and whose string literals are all
        # missing from the image was not linked into the original.
        dlo, dhi = img.data
        data = img.mem[dlo - img.base:dhi - img.base]
        by_obj = defaultdict(list)
        for row in self.text_units.values():
            by_obj[id(row[0].obj)] += row
        for us in by_obj.values():
            obj = us[0].obj
            if getattr(obj, "exact", None) is not True or any(u.status != LOST for u in us):
                continue
            strs = set()
            for sec in obj.sections:
                if not sec.is_code and not sec.virtual and sec.cls != "BSS":
                    strs.update(re.findall(rb"[\x20-\x7e]{8,}\x00", bytes(sec.data)))
            if len(strs) >= STRINGS_MIN and not any(t in data for t in strs):
                for u in us:
                    u.status, u.how = EXTRA, "nothing in this file matches and none of its %d strings is in the original" % len(strs)
        # A class whose type descriptor our build emits, and whose name is nowhere in the image, is not
        # in the original; neither are its member functions.
        known = {}
        for u in self.units:
            if u.sec.virtual and u.sec.name.startswith("@$xt$"):
                m = re.findall(rb"[\x20-\x7e]{3,}\x00", bytes(u.sec.data))
                if m:
                    c = m[-1][:-1].decode("latin1")
                    known[c] = known.get(c, False) or u.status in (MATCH, REF) or m[-1] in data
        for u in self.units:
            if u.status == LOST and u.is_code and not u.sec.virtual and getattr(u.obj, "exact", None) is True:
                c = _class_of(u.name)
                if c and known.get(c) is False:
                    u.status, u.how = EXTRA, "class %s has run-time type information in our build and none in the original" % c
        # With the original's function starts known, a room can be counted: the functions that start in
        # it and that nothing of ours has an address for are what a LOST function there could be.
        if self.starts:
            import bisect
            claimed = {u.va for u in self.units if u.status in (MATCH, REF, DIFF)}
            waiting = Counter(room[id(u)] for u in self.units if u.status == LOST and id(u) in room)
            for u in self.units:
                if u.status != LOST or id(u) not in room:
                    continue
                a, b = room[id(u)]
                free = [g for g in self.starts[bisect.bisect_left(self.starts, a):bisect.bisect_left(self.starts, b)]
                        if g not in claimed]
                if not free:
                    # no function without an address in its room; EXTRA if, as at a file's edge, nothing refers to it
                    weak.append((u, "nothing refers to it and every original function in its room, 0x%08x to 0x%08x, is accounted for" % (a, b)))
                    u.how = "no room where it would sit (every original function there is accounted for), but something refers to it"
                else:
                    u.how = "%s: %d unclaimed original function%s for %d of ours in 0x%08x to 0x%08x: %s" % (
                        "real" if len(free) >= waiting[(a, b)] else "room", len(free), "" if len(free) == 1 else "s",
                        waiting[(a, b)], a, b, " ".join("0x%08x" % g for g in free[:4]) + (" ..." if len(free) > 4 else ""))
        if not weak:
            return
        # who refers to whom: every fixup of every section of every object, by the unit it sits in
        import bisect
        users = defaultdict(set)                       # unit key or public name -> ids of referring units (None: data)
        seen = set()
        for u0 in self.units:
            obj = u0.obj
            if id(obj) in seen:
                continue
            seen.add(id(obj))
            for sec in obj.sections:
                row = self.text_units.get((obj.label, sec.index), ()) if not sec.virtual else ()
                offs = [t.off for t in row]
                for (o, kind, target, addend) in sec.fixups:
                    src = None
                    if sec.virtual:
                        src = sec.name
                    elif row:
                        k = bisect.bisect_right(offs, o) - 1
                        src = row[k].key if k >= 0 else None
                    if isinstance(target, str):
                        users[target].add(src)
                    elif target.virtual:
                        users[target.name].add(src)
                    elif target.is_code:
                        t = self.at.get((obj.label, target.index, addend))
                        if t is not None:
                            users[t.key].add(src)
        dead = {u.key for u in self.units if u.status == EXTRA}
        changed = True
        while changed:
            changed = False
            for x, why in weak:
                if x.status != LOST:
                    continue
                who = set(users.get(x.key, ()))
                for n in x.names:
                    who |= users.get(n, set())
                if all(w is not None and (w == x.key or w in dead) for w in who):
                    c = copy_of(x)
                    if c is not None:
                        x.va, x.how, x.status = c, "target", DIFF          # a copy of what is there
                        continue
                    x.status, x.how = EXTRA, why
                    dead.add(x.key)
                    changed = True

    def _data_same(self, obj, sec, addend, at):
        """True when the initialised data our code refers to (sec+addend) equals what the original has
        at the address its operand holds.  The item runs to the next offset anything refers to; pointer
        fields are skipped on both sides, and so is the zero padding after the item.  Uninitialised data has no content and always passes,
        and so do the bytes no LEDATA record gives (an assembled module's `dd ?` and iterated tables: ilink32
        leaves its buffer's bytes there, "Noise" in g_timer.asm's in the original)."""
        if sec.cls == "BSS" or not 0 <= addend < sec.size:
            return True
        lay = self._layouts.get(id(sec))
        if lay is None:
            cuts, holes = {sec.size}, bytearray(sec.size + 4)
            for s2 in obj.sections:
                for (o, kind, target, a) in s2.fixups:
                    if target is sec:
                        cuts.add(a)
                    if s2 is sec:
                        holes[o:o + 4] = b"\1\1\1\1"
            for a, b in sec.unwritten:                 # bytes ilink32 does not write: no content of ours
                holes[a:b] = b"\1" * (b - a)
            lay = self._layouts[id(sec)] = (sorted(cuts), holes)
        cuts, holes = lay
        import bisect
        end = min(cuts[bisect.bisect_right(cuts, addend)], addend + DATA_MAX)
        # A string literal ends at its NUL.  What follows it in the pool is another literal, which
        # this reference says nothing about (the function refers to it or it does not).
        k = addend
        while k < end and 32 <= sec.data[k] < 127 and not holes[k]:
            k += 1
        if k - addend >= 3 and k < end and sec.data[k] == 0:
            end = k + 1
        while end > addend + 1 and not sec.data[end - 1] and not sec.data[end - 2]:
            end -= 1                                   # padding after the item is layout, not content
        img = self.image
        n = end - addend
        if not (img.lo <= at and at + n <= img.hi):
            return False
        base = at - img.base
        ours, theirs, rel = sec.data, img.mem, img.reloc
        skip = -1
        for j in range(-3, n):
            if rel[base + j]:
                skip = j + 3
            if j >= 0 and j > skip and not holes[addend + j] and ours[addend + j] != theirs[base + j]:
                return False
        return True

    def extent(self, va):
        """Estimated size of the original function at va: up to the next address known to start something."""
        import bisect
        if not hasattr(self, "_starts"):
            st = {u.va for u in self.units if u.va is not None} | set(self.symbols.values())
            st.update(u.mark for u in self.units if u.mark is not None)
            st.update(getattr(self, "ends", None) or self.starts)    # the original's function starts, when listed
            self._starts = sorted(v for v in st if self.image.in_text(v))
        k = bisect.bisect_right(self._starts, va)
        end = self._starts[k] if k < len(self._starts) else self.image.text[1]
        mem = self.image
        while end > va + 1 and mem.bytes_at(end - 1, 1) == b"\x90":
            end -= 1
        return min(end - va, 65536)

    def at_containing(self, u, target, addend):
        row = self.text_units.get((u.obj.label, target.index), ())
        for t in row:
            if t.off <= addend < t.off + t.size:
                return t
        return None


def _same_code(img, a, b, limit=1024):
    """True when the original's functions at a and b are the same code: equal bytes, relocation sites
    in the same places holding the same addresses, and calls to the same targets, up to a return that
    ends both (padding or an aligned address after it).  Two instances of a template whose code does
    not depend on the type compare equal."""
    if a == b:
        return True
    if not (img.in_text(a) and img.in_text(b)):
        return False
    i = 0
    while i < limit and img.in_text(a + i + 5) and img.in_text(b + i + 5):
        ra, rb = img.is_reloc(a + i), img.is_reloc(b + i)
        if ra != rb:
            return False
        if ra:
            if img.u32(a + i) != img.u32(b + i):
                return False
            i += 4
            continue
        x, y = img.bytes_at(a + i, 1)[0], img.bytes_at(b + i, 1)[0]
        if x != y:
            return False
        if (x in (0xE8, 0xE9) and img.bytes_at(a + i + 1, 4) != img.bytes_at(b + i + 1, 4)
                and not img.relocs_in(a + i + 1, 4) and not img.relocs_in(b + i + 1, 4)):
            # a call or jump from each copy's own place: the same target, or not the same code
            if a + i + 5 + img.i32(a + i + 1) != b + i + 5 + img.i32(b + i + 1):
                return False
            i += 5
            continue
        i += 1
        if x == 0xC3 and i >= 16:
            p, q = img.bytes_at(a + i, 1)[0], img.bytes_at(b + i, 1)[0]
            if (p == 0x90 or (a + i) % 4 == 0) and (q == 0x90 or (b + i) % 4 == 0):
                return True
    return False


PAD_RUN = 4           # a run of `nop` shorter than this between two claimed bytes is alignment padding


def claimed(image, units, also=(MATCH,)):
    """The bytes of .text the scan claims, as a mask over .text, and {kind: bytes}:
      functions  the bytes of the units whose status is in `also` (MATCH: each image byte counted once);
      padding    a run of fewer than PAD_RUN `nop`s (0x90) with claimed bytes on both sides: the alignment
                 a function or a module is given (bcc32's inside an object, ilink32's between modules);
      thunks     the import thunks (`jmp [IAT slot]`, `pe.Image.import_thunks`), which ilink32 makes after the
                 last module, one per imported entry;
      fill       the zeros from the last thunk to the end of the section.
    `ssm link` + `scripts/test_link.py` check that the linked image has the original's bytes in each of the
    last three (taken back by the module distance): what the link reproduces.  An open function's bytes
    are never claimed, nor a pad beside one (one side unclaimed)."""
    lo, hi = image.text
    seen = bytearray(hi - lo)
    for u in units:
        if u.status in also and u.is_code and u.va is not None and lo <= u.va < hi:
            seen[u.va - lo:u.va - lo + u.size] = b"\1" * u.size
    kinds = Counter(functions=sum(seen))
    th = sorted(va for va in (image.import_thunks() if hasattr(image, "import_thunks") else {}) if lo <= va <= hi - 6)
    last = lo
    if th:
        # the thunks and the two bytes that take each DLL's group of them to a multiple of 4 (bytes ilink32
        # leaves holding its buffer's contents: `ssm link` stamps them with the original's, README "The stamp")
        first, last = th[0], min(hi, (th[-1] + 6 + 3) & ~3)
        seen[first - lo:last - lo] = b"\1" * (last - first)
        kinds["thunks"] += last - first
    if th and last < hi and not image.bytes_at(last, hi - last).strip(b"\0"):
        seen[last - lo:] = b"\1" * (hi - last)
        kinds["fill"] += hi - last
    mem, base = image.mem, image.base
    k, n = 0, hi - lo
    while k < n:
        if seen[k]:
            k += 1
            continue
        j = k
        while j < n and not seen[j] and j - k < PAD_RUN:
            j += 1
        if 0 < k and j < n and seen[j] and j - k < PAD_RUN and \
                all(mem[lo - base + x] == 0x90 for x in range(k, j)):
            seen[k:j] = b"\1" * (j - k)
            kinds["padding"] += j - k
        while j < n and not seen[j]:
            j += 1
        k = j
    return seen, kinds


def coverage(image, units):
    """Bytes of .text the scan claims (`claimed`) and the section's size."""
    seen, _ = claimed(image, units)
    return sum(seen), image.text[1] - image.text[0]


def _class_of(name):
    """Class of a Borland-mangled member function name (`@A@B@f$q...` -> `A::B`), or None."""
    if not name.startswith("@") or "$" not in name:
        return None
    parts = name[1:name.index("$")].split("@")
    if parts and parts[-1] == "":                       # `@A@$bctr$...`: a constructor, destructor or operator
        parts = parts[:-1] + ["x"]
    return "::".join(parts[:-1]) if len(parts) > 1 and "%" not in name[:name.index("$")] else None


_MARK = re.compile(r"//\s*@(?!\d+\s)\w*\s+0x([0-9a-fA-F]{8})\b")
MARK_TAG = ""             # the build whose markers count: "" the default build's `//@ 0xVA`, "1004" `//@1004 0xVA`


def mark_for(build):
    """Choose whose address markers count (Config does, from the build in use).  A marker states an address
    in ONE original: `//@ 0xVA` (and `//@WRITTEN 0xVA`) the default build's, `//@1004 0xVA` build 1004's.  A
    function may carry one of each, on lines of their own; the other builds' are skipped."""
    global _MARK, MARK_TAG
    MARK_TAG = build or ""
    _MARK = re.compile((r"//\s*@%s\s+0x([0-9a-fA-F]{8})\b" % re.escape(build)) if build
                       else r"//\s*@(?!\d+\s)\w*\s+0x([0-9a-fA-F]{8})\b")
_files = {}


def forget_files():
    """Drop the source texts read so far: a process that rewrites a file (`ssm move`) judges it again."""
    _files.clear()
    _pins.clear()


def _file_lines(path):
    if path not in _files:
        try:
            with open(path, errors="replace") as f:
                _files[path] = f.read().split("\n")
        except OSError:
            _files[path] = None
    return _files[path]


_pins = {}
DEFINES = {}          # the active build's -D macros (config sets it): which `#if` branch a pin sits in
_PIN = re.compile(r"\s*#\s*line\s+(\d+)\s*(?://.*|/\*.*\*/\s*)?$")
_COND = re.compile(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)")
_CMP = re.compile(r"\s*(\w+)\s*(>=|<=|==|!=|>|<)\s*(\d+)\s*(?://.*|/\*.*\*/\s*)?$")
_OPS = {">=": lambda a, b: a >= b, "<=": lambda a, b: a <= b, "==": lambda a, b: a == b,
        "!=": lambda a, b: a != b, ">": lambda a, b: a > b, "<": lambda a, b: a < b}


def _branch(kind, expr):
    """Whether the compiler reads the branch a conditional opens: True, False, or None when the
    condition is not one of the build's own macros compared with a number (then it counts as read)."""
    if kind == "if":
        m = _CMP.match(expr)
        if m and (m.group(1) in DEFINES or m.group(1) == "STARSIEGE_VERSION"):
            try:
                have = int(DEFINES.get(m.group(1), 0))          # an undefined macro reads as 0
            except ValueError:
                return None
            return _OPS[m.group(2)](have, int(m.group(3)))
    return None


def _live_pins(text):
    """The file's `#line N` pins the active build compiles: (physical index of the line after, N)."""
    segs, stack = [], []
    for n, t in enumerate(text):
        c = _COND.match(t)
        if c:
            kind = c.group(1)
            if kind in ("if", "ifdef", "ifndef"):
                stack.append(_branch(kind, c.group(2)))
            elif kind == "elif" and stack:
                stack[-1] = None
            elif kind == "else" and stack:
                stack[-1] = None if stack[-1] is None else not stack[-1]
            elif kind == "endif" and stack:
                stack.pop()
            continue
        m = _PIN.match(t)
        if m and False not in stack:
            segs.append((n + 1, int(m.group(1))))     # (first physical index after the pin, its stated number - 1 based)
    return segs


def _physical(path, line):
    """The line of the file a compiler line number means.  `#line N` (used to pin __LINE__ in an
    assert) makes the two differ for everything below it."""
    if path not in _pins:
        _pins[path] = _live_pins(_file_lines(path) or [])
    segs = _pins[path]
    if not segs:
        return line
    best = line if line <= segs[0][0] else None           # above the first pin the numbers are the file's own
    for k, (first, stated) in enumerate(segs):
        end = segs[k + 1][0] - 1 if k + 1 < len(segs) else 1 << 30
        phys = first + 1 + (line - stated)
        if line >= stated and first < phys <= end:
            best = phys
    return best if best is not None else line


def attach_lines(obj, units, resolve):
    """Give each function its source position, and the address a `//@ 0x...` comment above it states.
    `resolve` maps a file name recorded by the compiler to a host path."""
    if not obj.lines:
        return
    per = defaultdict(list)
    for sec, off, fname, line in obj.lines:
        per[sec.index].append((off, fname, line))
    for v in per.values():
        v.sort()
    import bisect
    for u in units:
        if u.sec.virtual or not u.is_code:
            continue
        row = per.get(u.sec.index)
        if not row:
            continue
        k = bisect.bisect_left(row, (u.off, "", 0))
        if k >= len(row) or row[k][0] >= u.off + max(u.size, 1):
            continue
        _, fname, line = row[k]
        path = resolve(fname)
        if path:
            line = _physical(path, line)
        u.line = (path, line)
        text = _file_lines(path) if path else None
        if not text:
            continue
        # the comment block above the definition, back to the end of the previous function
        for n in range(min(line, len(text)) - 1, max(-1, line - 80), -1):
            t = text[n]
            if n < line - 1 and t.startswith("}"):
                break
            m = _MARK.search(t)
            if m:
                u.mark = int(m.group(1), 16)
                break
