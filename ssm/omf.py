"""Borland C++ 5.x OMF-386 object reader.

Gives a linker's view of one object: sections (the real segments plus Borland's "virtual segments",
one per template/inline function, vtable or type descriptor), public symbols, and every fixup with
its target resolved to either a section of this object or an external name.

Borland specifics, each checked against TDUMP on real objects:
  * record 0xB0 defines a virtual segment (name, type, base segment, length); it shares the EXTERNAL
    index space with EXTDEF, in order of appearance;
  * an index with bit 0x4000 set (two-byte form 0xC0|hi, lo) refers to that external index space, so
    LEDATA/PUBDEF/fixup "segment" operands can name a virtual segment;
  * every fixup has P=1: the addend is the value stored at the fixup site;
  * a segment-relative fixup whose target is thread-local (a segment of class TLS, or a name that a
    member of the same library defines in one) is TLS, not ABS: the linker stores the target's offset
    in the thread-local block and records no base relocation for it.
"""
import collections
import struct

ABS, REL, TLS = "abs", "rel", "tls"
KEEP_TYPES = False        # keep each object's type records (`ssm data --why` sizes the variables with them)


_SEG_ALIGN = {1: 1, 2: 2, 3: 16, 4: 4096, 5: 4}      # SEGDEF's A field: byte, word, paragraph, page, dword


class Section:
    __slots__ = ("name", "cls", "virtual", "size", "data", "fixups", "records", "index", "unwritten", "align")

    def __init__(self, name, cls, virtual, size, index):
        self.name, self.cls, self.virtual, self.size, self.index = name, cls, virtual, size, index
        self.data = bytearray(size)
        self.fixups = []          # (offset, ABS|REL, target, addend); target = Section or str (external name)
        self.records = ()         # the same fixups in the object's record order (the linker's base-relocation order)
        # (offset, end) of the bytes no enumerated-data record (LEDATA) gives: ilink32 writes only those
        # records, so in the linked image these bytes hold whatever its buffer held.  The runtime's and the
        # assembled libraries' iterated data (LIDATA: an `xchg bx,bx` pad after a function, a table of
        # 1.0f) and their `dd ?` reservations; never a byte of bcc32's own objects.
        self.unwritten = ()
        self.align = 4            # what its start is a multiple of (SEGDEF's A field; a virtual segment: 4)

    @property
    def is_code(self):
        return self.cls == "CODE"

    def __repr__(self):
        return "<Section %s %s %d>" % (self.name, self.cls, self.size)


class Obj:
    def __init__(self, path, member=None):
        self.path, self.member = path, member
        self.source = None
        self.deps = []
        self.sections = []        # real segments first, then virtual ones
        self.externals = []       # the external index space in order: EXTDEF names (str), virtual segments (Section)
        self.publics = {}         # name -> (Section, offset)
        self.lines = []           # (Section, offset, file, line) from the compiler's line records
        self.procs = []           # (Section, offset, length, name) from -v debug records: every function, statics too
        self.datasyms = []        # (Section, offset, name, local, type index) from -v debug records: every variable with storage
        self.types = None         # the $$BTYPES bytes, kept only when KEEP_TYPES is set (see Types)
        self.names = None         # the $$BNAMES table (index -> name), kept only when KEEP_TYPES is set
        self.proctypes = {}       # (Section, offset) -> the type index of the function there, from the -v records
        self.exact = None         # True: boundaries are the compiler's; False: its debug twin differed; None: no record
        self.prebuilt = False     # a member of a prebuilt library: set by the loader (scan._load)

    @property
    def label(self):
        return self.member or self.path.rsplit("/", 1)[-1]


def _index(b, j):
    v = b[j]
    if v & 0x80:
        return ((v & 0x7F) << 8) | b[j + 1], j + 2
    return v, j + 1


def _name(b, j):
    n = b[j]
    return b[j + 1:j + 1 + n].decode("latin1"), j + 1 + n


def _comlen(b, j):
    v = b[j]
    if v <= 0x80:
        return v, j + 1
    if v == 0x81:
        return struct.unpack_from("<H", b, j + 1)[0], j + 3
    if v == 0x84:
        return b[j + 1] | (b[j + 2] << 8) | (b[j + 3] << 16), j + 4
    if v == 0x88:
        return struct.unpack_from("<I", b, j + 1)[0], j + 5
    raise ValueError("bad communal length 0x%02x" % v)


def _lidata(b, j, big):
    """Expand one iterated-data block; returns (bytes, next j)."""
    if big:
        rep = struct.unpack_from("<I", b, j)[0]; j += 4
    else:
        rep = struct.unpack_from("<H", b, j)[0]; j += 2
    blocks = struct.unpack_from("<H", b, j)[0]; j += 2
    if blocks == 0:
        n = b[j]
        content = bytes(b[j + 1:j + 1 + n]); j += 1 + n
    else:
        parts = []
        for _ in range(blocks):
            part, j = _lidata(b, j, big)
            parts.append(part)
        content = b"".join(parts)
    return content * rep, j


def parse(data, path="?", member=None, start=0):
    """Parse one OMF module beginning at `start`; returns (Obj, offset just past MODEND)."""
    o = Obj(path, member)
    lnames = [None]
    segs = [None]                 # SEGDEF index -> Section
    exts = [None]                 # external index -> str (EXTDEF) or Section (virtual segment)
    last = None                   # (Section, base offset) of the preceding LEDATA/LIDATA
    written = collections.defaultdict(list)       # id(Section) -> [(offset, end)] of its LEDATA records
    threads = {}
    curfile = None
    i = start
    n = len(data)
    while i + 3 <= n:
        t = data[i]
        ln = struct.unpack_from("<H", data, i + 1)[0]
        b = data[i + 3:i + 3 + ln - 1]
        i += 3 + ln
        if t == 0x80:
            curfile = _name(b, 0)[0]                       # repeated with -y: the file the next lines are in
            if o.source is None:
                o.source = curfile
        elif t in (0x94, 0x95):
            _, j = _index(b, 0)
            si, j = _index(b, j)
            sec = exts[si & 0x3FFF] if si & 0x4000 else segs[si]
            step = 6 if t == 0x95 else 4
            while j + step <= len(b):
                line = struct.unpack_from("<H", b, j)[0]
                off = struct.unpack_from("<I", b, j + 2)[0] if t == 0x95 else struct.unpack_from("<H", b, j + 2)[0]
                o.lines.append((sec, off, curfile, line))
                j += step
        elif t == 0x88:
            cls = b[1] if len(b) > 1 else 0
            if cls == 0xE9 and len(b) > 7:
                o.deps.append(_name(b, 6)[0])
        elif t in (0x96, 0xCA):
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                lnames.append(s)
        elif t in (0x98, 0x99):
            attr = b[0]; j = 1
            if (attr >> 5) == 0:
                j += 3
            if t == 0x99:
                size = struct.unpack_from("<I", b, j)[0]; j += 4
            else:
                size = struct.unpack_from("<H", b, j)[0]; j += 2
            ni, j = _index(b, j)
            ci, j = _index(b, j)
            s = Section(lnames[ni], lnames[ci], False, size, len(o.sections))
            s.align = _SEG_ALIGN.get(attr >> 5, 1)
            segs.append(s)
            o.sections.append(s)
        elif t == 0x8C or t == 0xB4:
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                _, j = _index(b, j)
                exts.append(s)
        elif t == 0xB0:
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                _, j = _index(b, j)
                bi, j = _index(b, j)
                size, j = _comlen(b, j)
                v = Section(s, segs[bi].cls, True, size, len(o.sections))
                exts.append(v)
                o.sections.append(v)
                o.publics[s] = (v, 0)
        elif t in (0x90, 0x91, 0xB6, 0xB7):
            j = 0
            _, j = _index(b, j)
            si, j = _index(b, j)
            if si == 0:
                j += 2
                sec = None
            else:
                sec = exts[si & 0x3FFF] if si & 0x4000 else segs[si]
            while j < len(b):
                s, j = _name(b, j)
                if t & 1:
                    off = struct.unpack_from("<I", b, j)[0]; j += 4
                else:
                    off = struct.unpack_from("<H", b, j)[0]; j += 2
                _, j = _index(b, j)
                if sec is not None and t in (0x90, 0x91):
                    o.publics[s] = (sec, off)
        elif t in (0xA0, 0xA1, 0xA2, 0xA3):
            si, j = _index(b, 0)
            sec = exts[si & 0x3FFF] if si & 0x4000 else segs[si]
            if t & 1:
                off = struct.unpack_from("<I", b, j)[0]; j += 4
            else:
                off = struct.unpack_from("<H", b, j)[0]; j += 2
            if t in (0xA0, 0xA1):
                payload = b[j:]
            else:
                parts = []
                while j < len(b):
                    part, j = _lidata(b, j, t == 0xA3)
                    parts.append(part)
                payload = b"".join(parts)
            end = off + len(payload)
            if end > len(sec.data):
                sec.data.extend(bytes(end - len(sec.data)))
                sec.size = max(sec.size, end)
            sec.data[off:end] = payload
            if t in (0xA0, 0xA1) and end > off:
                written[id(sec)].append((off, end))
            last = (sec, off)
        elif t in (0x9C, 0x9D):
            j = 0
            while j < len(b):
                first = b[j]
                if not first & 0x80:                       # THREAD
                    is_frame = bool(first & 0x40)
                    method = (first >> 2) & 7
                    j += 1
                    idx = None
                    if not is_frame or method < 3:
                        idx, j = _index(b, j)
                    threads[(is_frame, first & 3)] = (method, idx)
                    continue
                locat = (first << 8) | b[j + 1]; j += 2
                seg_relative = bool(locat & 0x4000)
                loc = (locat >> 10) & 0xF
                roff = locat & 0x3FF
                fixdat = b[j]; j += 1
                if not fixdat & 0x80 and ((fixdat >> 4) & 7) < 3:
                    _, j = _index(b, j)
                if fixdat & 0x08:
                    method, idx = threads[(False, fixdat & 3)]
                else:
                    method = fixdat & 3
                    idx, j = _index(b, j)
                if not fixdat & 0x04:
                    j += 4 if t == 0x9D else 2
                if method == 0:
                    target = exts[idx & 0x3FFF] if idx & 0x4000 else segs[idx]
                elif method == 2:
                    target = exts[idx & 0x3FFF]
                else:
                    target = "?group%d" % idx
                sec, base = last
                if loc == 9:
                    site = base + roff
                    addend = struct.unpack_from("<i", sec.data, site)[0]
                    kind = ABS if seg_relative else REL
                    if kind == ABS and not isinstance(target, str) and target.cls == "TLS":
                        kind = TLS
                    sec.fixups.append((site, kind, target, addend))
                else:
                    sec.fixups.append((base + roff, "loc%d" % loc, target, 0))
        elif t in (0x8A, 0x8B):
            break
    o.externals = exts[1:]
    for s in o.sections:
        s.records = tuple(s.fixups)
        s.fixups.sort(key=lambda f: f[0])
        s.data = bytes(s.data)
        holes, pos = [], 0
        for a, b in sorted(written.get(id(s), ())):
            if a > pos:
                holes.append((pos, a))
            pos = max(pos, b)
        if pos < s.size and s.cls != "BSS":
            holes.append((pos, s.size))
        s.unwritten = tuple(holes) if s.cls != "BSS" else ()
    _procs(o)
    if KEEP_TYPES:
        o.types = next((s.data for s in o.sections if s.name == "$$BTYPES"), None)
    # debug segments are read once here and dropped: they are ten times the size of the code
    o.sections = [s for s in o.sections if not s.name.startswith("$$B")]
    for k, s in enumerate(o.sections):
        s.index = k
    return o, i


def _procs(o):
    """Function starts and lengths from Borland's TD32 symbols ($$BSYMS, names in $$BNAMES).
    A procedure record (S_LPROC32 0x204 / S_GPROC32 0x205) holds its length at +12 and a 16:32
    pointer at +24 whose fixup names the section and whose stored value is the offset."""
    by = {s.name: s for s in o.sections}
    syms, nb = by.get("$$BSYMS"), by.get("$$BNAMES")
    if syms is None or nb is None:
        return
    names, j, d = [None], 0, nb.data
    while j < len(d):
        n = d[j]
        names.append(d[j + 1:j + 1 + n].decode("latin1"))
        j += 1 + n
    if KEEP_TYPES:
        o.names = names
    fix = {f[0]: f[2] for f in syms.fixups}
    d = syms.data
    i = 4
    while i + 4 <= len(d):
        ln, t = struct.unpack_from("<HH", d, i)
        if ln < 2:
            break
        if t in (0x204, 0x205) and ln >= 42:
            body = i + 4
            target = fix.get(body + 24)
            if target is not None and not isinstance(target, str):
                size, = struct.unpack_from("<I", d, body + 12)
                off, = struct.unpack_from("<I", d, body + 24)
                ti, ni = struct.unpack_from("<II", d, body + 32)
                o.procs.append((target, off, size, names[ni] if 0 < ni < len(names) else None))
                o.proctypes[(target, off)] = ti
        elif t in (0x201, 0x202) and ln >= 18:
            # S_LDATA32 / S_GDATA32: a static or a global, statics inside functions included (the names
            # of a data segment's items): offset at +0 under a fixup naming the segment, type index at +8,
            # name index at +12
            body = i + 4
            target = fix.get(body)
            if target is not None and not isinstance(target, str):
                off, ti, ni = struct.unpack_from("<I", d, body)[0], *struct.unpack_from("<II", d, body + 8)
                if 0 < ni < len(names):
                    o.datasyms.append((target, off, names[ni], t == 0x201, ti))
        i += 2 + ln


class Types:
    """An object's TD32 type records ($$BTYPES), for the size of a variable."""

    _REAL = {0: 4, 1: 8, 2: 10}
    _INT = {0: 1, 1: 2, 2: 4, 3: 8}
    _REALLY = {0: 1, 1: 2, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8}

    def __init__(self, data):
        self.data, self.at = data or b"", {}
        i, k = 4, 0x1000                               # records are numbered from 0x1000 in order
        while i + 2 <= len(self.data):
            ln, = struct.unpack_from("<H", self.data, i)
            if ln == 0:
                break
            self.at[k] = i + 2
            i += 2 + ln
            k += 1

    def _numeric(self, q):
        v, = struct.unpack_from("<H", self.data, q)
        if v < 0x8000:
            return v
        fmt = {0x8000: "<b", 0x8001: "<h", 0x8002: "<H", 0x8003: "<i", 0x8004: "<I"}.get(v)
        return struct.unpack_from(fmt, self.data, q + 2)[0] if fmt else None

    def size(self, ti, depth=0):
        """Bytes of type index ti, or None.  Below 0x1000 a CV4 basic type (mode bits 8-10 nonzero:
        a pointer; kind bits 4-7; size bits 0-2); above, LF_MODIFIER (0x01), LF_POINTER (0x02),
        LF_ARRAY (0x03, length in bytes at +14), LF_CLASS/LF_STRUCTURE (0x04/0x05, length at +26),
        LF_ENUM (0x07)."""
        if ti < 0x1000:
            if (ti >> 8) & 7:
                return 4
            kind, sz = (ti >> 4) & 0xF, ti & 7
            return {1: self._INT, 2: self._INT, 3: {0: 1}, 4: self._REAL, 7: self._REALLY}.get(kind, {}).get(sz)
        p = self.at.get(ti)
        if p is None or depth > 8:
            return None
        leaf, = struct.unpack_from("<H", self.data, p)
        if leaf == 0x01:
            return self.size(struct.unpack_from("<I", self.data, p + 4)[0], depth + 1)
        if leaf in (0x02, 0x07):
            return 4
        if leaf == 0x03:
            return self._numeric(p + 14)
        if leaf in (0x04, 0x05):
            return self._numeric(p + 26)
        return None

    def kind(self, ti, depth=0):
        """A value's kind as `kuna signatures --symbols` spells it: v, i1 i2 i4 i8, f4 f8 f10, p, sN (a class
        or structure of N bytes), `...` (the ellipsis an argument list ends with), or None."""
        if ti == 0:
            return "..."
        if ti < 0x1000:
            if (ti >> 8) & 7:
                return "p"
            if ti == 0x03:
                return "v"
            kind = (ti >> 4) & 0xF
            if kind == 4:
                return {0: "f4", 1: "f8", 2: "f10"}.get(ti & 7)
            n = self.size(ti)
            return "i%d" % n if n in (1, 2, 4, 8) else None
        p = self.at.get(ti)
        if p is None or depth > 8:
            return None
        leaf, = struct.unpack_from("<H", self.data, p)
        if leaf == 0x01:
            return self.kind(struct.unpack_from("<I", self.data, p + 4)[0], depth + 1)
        if leaf in (0x02, 0x03, 0x08, 0x09):
            return "p"
        if leaf == 0x07:
            return "i4"
        if leaf in (0x04, 0x05):
            n = self._numeric(p + 26)
            return "s%d" % n if n else None
        return None

    def named(self, names):
        """[(name, size, 'enum'|'struct')]: the enumerations (LF_ENUM: underlying type at +4, name index at
        +16) and classes and structures (name index at +22, length at +26) the records define, names from
        the object's $$BNAMES (qualified with `::`)."""
        out = []
        for ti, p in self.at.items():
            leaf, = struct.unpack_from("<H", self.data, p)
            if leaf == 0x07:
                ut, ni = struct.unpack_from("<I", self.data, p + 4)[0], struct.unpack_from("<I", self.data, p + 16)[0]
                n, kind = self.size(ut), "enum"
            elif leaf in (0x04, 0x05):
                ni, n, kind = struct.unpack_from("<I", self.data, p + 22)[0], self._numeric(p + 26), "struct"
            else:
                continue
            if n and 0 < ni < len(names) and names[ni]:
                out.append((names[ni], n, kind))
        return out

    _CALLS = {0: "cdecl", 4: "fastcall", 7: "stdcall"}

    def proc(self, ti):
        """A function's type record (LF_PROCEDURE 0x08, LF_MFUNCTION 0x09) -> dict(ret, this, conv, args), or
        None.  The calling convention byte's low nibble: 0 cdecl, 4 register (fastcall), 7 stdcall."""
        p = self.at.get(ti)
        if p is None:
            return None
        leaf, = struct.unpack_from("<H", self.data, p)
        if leaf == 0x08:
            rv, call, count, al = struct.unpack_from("<IBxHI", self.data, p + 2)
            this = False
        elif leaf == 0x09:
            rv, _cls, th, call, count, al = struct.unpack_from("<IIIBxHI", self.data, p + 2)
            this = th != 0
        else:
            return None
        q = self.at.get(al)
        args = []
        if q is not None and struct.unpack_from("<H", self.data, q)[0] == 0x0201:
            n, = struct.unpack_from("<H", self.data, q + 2)
            args = [self.kind(struct.unpack_from("<I", self.data, q + 4 + 4 * k)[0]) for k in range(n)]
        return dict(ret=self.kind(rv), this=this, conv=self._CALLS.get(call & 0xF), args=args)


def load(path):
    """All modules in an .obj or .lib file."""
    with open(path, "rb") as f:
        data = f.read()
    if not data:
        return []
    if data[0] != 0xF0:
        return [parse(data, path)[0]]
    page = struct.unpack_from("<H", data, 1)[0] + 3
    out = []
    i = page
    while i < len(data) and data[i] == 0x80:
        o, end = parse(data, path, start=i)
        o.member = (o.source or "?").replace("\\", "/").rsplit("/", 1)[-1]
        out.append(o)
        i = (end + page - 1) // page * page
    # A library's thread-local variables are referred to by name from its other members (XX.CPP's 55
    # references to ___xxInfo, which XXV.CPP defines in its _TLS): those references are TLS too.
    tls = {n for o in out for n, (s, off) in o.publics.items() if s.cls == "TLS"}
    if tls:
        for o in out:
            for s in o.sections:
                if any(k == ABS and t in tls for (_, k, t, _) in s.fixups):
                    s.fixups = [(f, TLS, t, a) if k == ABS and isinstance(t, str) and t in tls else (f, k, t, a)
                                for (f, k, t, a) in s.fixups]
                    s.records = tuple((f, TLS, t, a) if k == ABS and isinstance(t, str) and t in tls else (f, k, t, a)
                                      for (f, k, t, a) in s.records)
    return out


def impdefs(path):
    """An import library's IMPDEF records (COMENT class 0xA0, subtype 1): {the linker name our objects
    call: (DLL, the entry name or `#ordinal`)}.  import32.lib maps `SearchPathA` to KERNEL32's SearchPathA
    and `_wsprintfA` (cdecl, so underscored) to USER32's wsprintfA."""
    with open(path, "rb") as f:
        b = f.read()
    out = {}
    j = 0
    while j + 3 <= len(b):
        t = b[j]
        ln = struct.unpack_from("<H", b, j + 1)[0]
        rec = b[j + 3:j + 2 + ln]
        if t == 0x88 and len(rec) > 4 and rec[1] == 0xA0 and rec[2] == 0x01:
            ordinal = rec[3]
            internal, k = _name(rec, 4)
            dll, k = _name(rec, k)
            if ordinal:
                entry = "#%d" % struct.unpack_from("<H", rec, k)[0]
            else:
                entry, k = _name(rec, k)
            out[internal] = (dll, entry or internal)
        if t == 0xF1:
            break
        j += 3 + ln
        if j < len(b) and b[j] == 0 and t in (0x8A, 0x8B, 0xF0):
            while j < len(b) and b[j] == 0:            # the padding to the library's page size
                j += 1
    return out
