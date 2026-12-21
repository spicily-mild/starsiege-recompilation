"""`ssm image`: a linked PE (by default the last `ssm link` output) beside the original.

What it compares: every header field and every byte, nothing masked.  The differences fall in three
groups: (a) the noise fields `ssm link` stamps with the original's values (`stamp.py`: none differ
in a stamped PE), (b) what follows from layout (header sizes and addresses, the RVAs and addresses
in the linker's tables, the relocation table: equal once module sizes are), (c) anything else.
Then the section table, the imports and the import thunks, the exports, the resources, the
relocation blocks; from the link's map against state/, each module's address and size per segment
class (_TEXT, _DATA, _BSS): how many sit at the original's address, where the layouts part, which
modules differ in size, and whether the order agrees; the bytes of the modules that sit at the
original's address, outside relocated operands; the data account (`data_account`: each placed _DATA
module against the original's bytes at its own address, its differences split into pointers whose
target moved, pointers elsewhere, relocation sites in one image only, and content); last, the whole file: sizes, differing bytes in the
headers and per section, and both SHA-256s.  Nothing here is gated: the numbers are reported.
`why`: one module's .text difference, item by item (`ssm image MODULE --why`).
"""
import collections
import hashlib
import json
import os
import struct

from . import asm, imgdata, link, pe, relocs, stamp

RES_TYPES = {1: "CURSOR", 2: "BITMAP", 3: "ICON", 4: "MENU", 5: "DIALOG", 6: "STRING", 7: "FONTDIR", 8: "FONT",
             9: "ACCELERATOR", 10: "RCDATA", 11: "MESSAGETABLE", 12: "GROUP_CURSOR", 14: "GROUP_ICON",
             16: "VERSION", 24: "MANIFEST"}

COFF = [("Machine", "H"), ("NumberOfSections", "H"), ("TimeDateStamp", "I"), ("PointerToSymbolTable", "I"),
        ("NumberOfSymbols", "I"), ("SizeOfOptionalHeader", "H"), ("Characteristics", "H")]
OPTIONAL = [("Magic", "H"), ("MajorLinkerVersion", "B"), ("MinorLinkerVersion", "B"), ("SizeOfCode", "I"),
            ("SizeOfInitializedData", "I"), ("SizeOfUninitializedData", "I"), ("AddressOfEntryPoint", "I"),
            ("BaseOfCode", "I"), ("BaseOfData", "I"), ("ImageBase", "I"), ("SectionAlignment", "I"),
            ("FileAlignment", "I"), ("MajorOperatingSystemVersion", "H"), ("MinorOperatingSystemVersion", "H"),
            ("MajorImageVersion", "H"), ("MinorImageVersion", "H"), ("MajorSubsystemVersion", "H"),
            ("MinorSubsystemVersion", "H"), ("Win32VersionValue", "I"), ("SizeOfImage", "I"), ("SizeOfHeaders", "I"),
            ("CheckSum", "I"), ("Subsystem", "H"), ("DllCharacteristics", "H"), ("SizeOfStackReserve", "I"),
            ("SizeOfStackCommit", "I"), ("SizeOfHeapReserve", "I"), ("SizeOfHeapCommit", "I"), ("LoaderFlags", "I"),
            ("NumberOfRvaAndSizes", "I")]
DIRS = ["export", "import", "resource", "exception", "security", "basereloc", "debug", "architecture",
        "globalptr", "tls", "load_config", "bound_import", "iat", "delay_import", "clr", "reserved"]
SECTION = [("VirtualSize", "I"), ("VirtualAddress", "I"), ("SizeOfRawData", "I"), ("PointerToRawData", "I"),
           ("PointerToRelocations", "I"), ("PointerToLinenumbers", "I"), ("NumberOfRelocations", "H"),
           ("NumberOfLinenumbers", "H"), ("Characteristics", "I")]
_SIZE = {"B": 1, "H": 2, "I": 4}

# header fields that hold a size or an address: equal once the modules' sizes are
LAYOUT_OPT = {"opt.SizeOfCode", "opt.SizeOfInitializedData", "opt.SizeOfUninitializedData", "opt.AddressOfEntryPoint",
              "opt.BaseOfCode", "opt.BaseOfData", "opt.SizeOfImage"}
LAYOUT_SEC = {"VirtualSize", "VirtualAddress", "SizeOfRawData", "PointerToRawData"}


def layout_field(name):
    return name in LAYOUT_OPT or name.startswith("dir.") or \
        (name.startswith("sec[") and name.split(".", 1)[1] in LAYOUT_SEC)


def _xor(a, b):
    n = max(len(a), len(b))
    return (int.from_bytes(a, "little") ^ int.from_bytes(b, "little")).to_bytes(n, "little") if n else b"", \
        abs(len(a) - len(b))


def _count_diff(a, b):
    """Bytes that differ between a and b, position by position; a byte only one has differs."""
    x, extra = _xor(a, b)
    m = min(len(a), len(b))
    return m - x[:m].count(0) + extra


def _diff_at(a, b):
    """The positions where a and b differ (a byte only one has differs)."""
    x, _ = _xor(a, b)
    m = min(len(a), len(b))
    return [i for i in range(m) if x[i]] + list(range(m, max(len(a), len(b))))


class PE:
    """A PE's header fields (name, file offset, size, value) and its tables."""

    def __init__(self, path):
        with open(path, "rb") as f:
            self.raw = raw = f.read()
        self.path = path
        self.fields = []
        pe_ = struct.unpack_from("<I", raw, 0x3C)[0]
        self.stub = raw[:pe_]
        o = pe_ + 4
        for name, t in COFF:
            o = self._field("coff." + name, o, t)
        opt = o
        for name, t in OPTIONAL:
            o = self._field("opt." + name, o, t)
        self.dirs = []
        for d in DIRS:
            rva = struct.unpack_from("<I", raw, o)[0]
            size = struct.unpack_from("<I", raw, o + 4)[0]
            self.dirs.append((rva, size))
            o = self._field("dir.%s.rva" % d, o, "I")
            o = self._field("dir.%s.size" % d, o, "I")
        nsec = self.get("coff.NumberOfSections")
        o = opt + self.get("coff.SizeOfOptionalHeader")
        self.base = self.get("opt.ImageBase")
        self.sections = []
        for k in range(nsec):
            name = raw[o:o + 8].rstrip(b"\0").decode("latin1")
            self.fields.append(("sec[%d].Name" % k, o, 8, name))
            p = o + 8
            vals = {}
            for fn, t in SECTION:
                vals[fn] = struct.unpack_from("<" + t, raw, p)[0]
                p = self._field("sec[%d].%s" % (k, fn), p, t)
            self.sections.append((name, vals))
            o += 40
        self.header_end = o
        hi = max(v["VirtualAddress"] + max(v["VirtualSize"], v["SizeOfRawData"]) for _, v in self.sections)
        self.mem = bytearray(hi)
        self.file_of = []                  # (rva, raw size, file offset)
        for _, v in self.sections:
            self.mem[v["VirtualAddress"]:v["VirtualAddress"] + v["SizeOfRawData"]] = \
                raw[v["PointerToRawData"]:v["PointerToRawData"] + v["SizeOfRawData"]]
            self.file_of.append((v["VirtualAddress"], v["SizeOfRawData"], v["PointerToRawData"]))

    def _field(self, name, o, t):
        v = struct.unpack_from("<" + t, self.raw, o)[0]
        self.fields.append((name, o, _SIZE[t], v))
        return o + _SIZE[t]

    def header_size(self):
        """The file's bytes before the first section's raw data: the headers and the slack after them
        (the section table may run past SizeOfHeaders, as both images' does)."""
        return min((v["PointerToRawData"] for _, v in self.sections if v["SizeOfRawData"]), default=len(self.raw))

    def get(self, name):
        return next(v for n, _, _, v in self.fields if n == name)

    def section(self, name):
        return next((v for n, v in self.sections if n == name), None)

    def fileoff(self, rva):
        for r, n, f in self.file_of:
            if r <= rva < r + n:
                return f + rva - r
        return None

    def u32(self, rva):
        return struct.unpack_from("<I", self.mem, rva)[0]

    def cstr(self, rva):
        e = self.mem.index(0, rva)
        return bytes(self.mem[rva:e]).decode("latin1")

    def imports(self):
        """[(dll, [names])] in descriptor order, and {IAT va: (dll, name)}."""
        out, iat = [], {}
        d = self.dirs[1][0]
        if not d:
            return out, iat
        while True:
            ilt, tds, fwd, name, first = struct.unpack_from("<IIIII", self.mem, d)
            if not name:
                break
            dll = self.cstr(name)
            names, k = [], 0
            while True:
                e = self.u32((ilt or first) + 4 * k)
                if not e:
                    break
                nm = self.cstr(e + 2) if not e & 0x80000000 else "#%d" % (e & 0xFFFF)
                names.append(nm)
                iat[self.base + first + 4 * k] = (dll, nm)
                k += 1
            out.append((dll, names))
            d += 20
        return out, iat

    def exports(self):
        er = self.dirs[0][0]
        if not er:
            return None, []
        n, names = self.u32(er + 24), self.u32(er + 32)
        return self.cstr(self.u32(er + 12)), [self.cstr(self.u32(names + 4 * i)) for i in range(n)]

    def resources(self):
        """[((type, name, language), size, data rva, data)] in directory order (the order ilink32 writes
        both the directory and the data in: by type, names before ids, names alphabetically, ids
        ascending)."""
        root = self.dirs[2][0]
        out = []
        if not root:
            return out

        def name(e):
            if e & 0x80000000:
                o = root + (e & 0x7FFFFFFF)
                ln = struct.unpack_from("<H", self.mem, o)[0]
                return bytes(self.mem[o + 2:o + 2 + 2 * ln]).decode("utf-16le")
            return e

        def walk(off, path):
            nn, ni = struct.unpack_from("<HH", self.mem, root + off + 12)
            for i in range(nn + ni):
                nm, o = struct.unpack_from("<II", self.mem, root + off + 16 + 8 * i)
                p = path + [name(nm)]
                if o & 0x80000000:
                    walk(o & 0x7FFFFFFF, p)
                else:
                    rva, size = struct.unpack_from("<II", self.mem, root + o)
                    t = RES_TYPES.get(p[0], p[0])
                    out.append(((t,) + tuple(p[1:]), size, rva, bytes(self.mem[rva:rva + size])))
        walk(0, [])
        return out

    def rsrc_normal(self):
        """The .rsrc section's bytes with each data entry's RVA taken relative to the section: equal
        in two images when the resources, their directory (time stamps included) and their layout
        are, wherever the section sits."""
        root, _ = self.dirs[2]
        v = next((v for n, v in self.sections if v["VirtualAddress"] == root), None)
        if v is None:
            return None
        b = bytearray(self.mem[root:root + v["VirtualSize"]])

        def walk(off):
            nn, ni = struct.unpack_from("<HH", b, off + 12)
            for i in range(nn + ni):
                _, o = struct.unpack_from("<II", b, off + 16 + 8 * i)
                if o & 0x80000000:
                    walk(o & 0x7FFFFFFF)
                else:
                    struct.pack_into("<I", b, o, struct.unpack_from("<I", b, o)[0] - root)
        walk(0)
        return bytes(b)

    def relocs(self):
        """{page rva: sorted tuple of HIGHLOW offsets}, in table order."""
        rva, size = self.dirs[5]
        out = {}
        j = rva
        while j + 8 <= rva + size:
            page, n = struct.unpack_from("<II", self.mem, j)
            if n < 8:
                break
            ents = struct.unpack_from("<%dH" % ((n - 8) // 2), self.mem, j + 8)
            out[page] = tuple(sorted(e & 0xFFF for e in ents if e >> 12 == 3))
            j += n
        return out

    def layout_sites(self):
        """File offsets of the bytes outside .text and .data that hold an address, an RVA or a table
        that is one: the import descriptors' RVAs and the lookup and address tables, the export
        directory's RVAs and its function and name tables, each resource data entry's RVA, every
        relocated operand (the TLS directory), and the whole relocation section."""
        out = set()

        def add(rva, n=4):
            f = self.fileoff(rva)
            if f is not None:
                out.update(range(f, f + n))
        irva = self.dirs[1][0]
        d = irva
        while irva:
            ilt, _, _, name, first = struct.unpack_from("<IIIII", self.mem, d)
            for k in (0, 12, 16):
                add(d + k)
            if not name:
                break
            for arr in {a for a in (ilt, first) if a}:
                k = 0
                while self.u32(arr + 4 * k):
                    add(arr + 4 * k)
                    k += 1
            d += 20
        er = self.dirs[0][0]
        if er:
            for k in (12, 28, 32, 36):
                add(er + k)
            nf, nn = self.u32(er + 20), self.u32(er + 24)
            add(self.u32(er + 28), 4 * nf)
            add(self.u32(er + 32), 4 * nn)
        root = self.dirs[2][0]

        def walk(off):
            nn, ni = struct.unpack_from("<HH", self.mem, root + off + 12)
            for i in range(nn + ni):
                _, o = struct.unpack_from("<II", self.mem, root + off + 16 + 8 * i)
                if o & 0x80000000:
                    walk(o & 0x7FFFFFFF)
                else:
                    add(root + o)
        if root:
            walk(0)
        for page, offs in self.relocs().items():
            for e in offs:
                n, v = next(((n, v) for n, v in self.sections
                             if v["VirtualAddress"] <= page + e < v["VirtualAddress"] + v["VirtualSize"]), (None, None))
                if n not in (".text", ".data"):
                    add(page + e)
        for n, v in self.sections:
            if v["VirtualAddress"] == self.dirs[5][0]:
                out.update(range(v["PointerToRawData"], v["PointerToRawData"] + v["SizeOfRawData"]))
        return out


def thunks(img, iat):
    """The import thunks: `jmp [IAT slot]` at a relocation site in .text -> [(va, (dll, name))]."""
    lo, hi = img.text
    out = []
    mem, base = img.mem, img.base
    i = mem.find(b"\xff\x25", lo - base, hi - base)
    while i >= 0:
        va = base + i
        if img.reloc[i + 2] and struct.unpack_from("<I", mem, i + 2)[0] in iat:
            out.append((va, iat[struct.unpack_from("<I", mem, i + 2)[0]]))
        i = mem.find(b"\xff\x25", i + 1, hi - base)
    return out


def _bytes_equal(ours, orig, va, n):
    """Bytes equal at [va, va+n) in both images, outside relocated operands: (equal, compared, sites
    that are relocated in one image only)."""
    a, b = ours.off(va), orig.off(va)
    ra, rb = ours.reloc[a:a + n], orig.reloc[b:b + n]
    skip = bytearray(n + 4)
    odd = 0
    for k in range(n):
        if ra[k] or rb[k]:
            skip[k:k + 4] = b"\1\1\1\1"
            if ra[k] != rb[k]:
                odd += 1
    ma, mb = ours.mem[a:a + n], orig.mem[b:b + n]
    eq = cmp = 0
    for k in range(n):
        if skip[k]:
            continue
        cmp += 1
        eq += ma[k] == mb[k]
    return eq, cmp, odd


def _layout(cfg, out_dir, mapfile):
    """Per segment: [(our va, our length, key, original va or None)] in map order, the segment bases."""
    tokens = link.read_tokens(out_dir)
    _, bystem = link.member_index(cfg)
    names = link.Names(tokens, bystem)
    segs, bases = link.read_map(mapfile)
    nonsrc = {k: p for k, w, p in tokens if w in ("assembly", "prebuilt") and os.path.exists(p)}
    orig = {"_TEXT": link.original_places(cfg, link.nonsrc_places(cfg, nonsrc)), "_DATA": {}, "_BSS": {}}
    srcrel = {os.path.splitext(link._rel(cfg, s))[0]: link._rel(cfg, s) for s in cfg.sources()}
    with open(os.path.join(cfg.state, "data.tsv")) as f:
        for line in f:
            r = line.rstrip("\n").split("\t")
            if r[2] in srcrel and r[3] in orig:
                orig[r[3]][srcrel[r[2]]] = int(r[0], 16)
    rows = {}
    for seg in ("_TEXT", "_DATA", "_BSS"):
        rows[seg] = [(va, ln, names.key(m), orig[seg].get(names.key(m))) for va, ln, m in segs.get(seg, [])]
    return rows, bases, len(tokens) > 0


def data_account(io, ig, rows, seg0, sizes):
    """The .data bytes, split by cause.  Each _DATA module with an original address is compared with the
    original's bytes at ITS address there (wherever ours sits), so a module that moved is told apart from
    one whose content differs:
      moved      a relocated operand in both images whose value differs, and whose target is the same
                 module's item at the same offset from its start (`with`: the module was placed alike),
                 or a place inside the original's extent of the module ours points into (`inside`: the
                 module's own layout differs before that item): comes right when the module sizes do;
      other      a relocated operand in both whose target lies elsewhere than ours (another module, or
                 nothing ours places): a different pointer;
      one        a relocation site one image has and the other lacks (with the module and offset);
      content    a byte outside relocated operands that differs: the module's data itself;
    and `shifted`: the placed modules not at the original's address (by how much, and the size
    differences before them in the segment that add up to it).  Bytes of .data in no placed module
    (the _INIT_/_EXIT_ tables, modules with no original address, padding) are counted at the same
    address in both images."""
    import bisect
    where = {}                                         # our segment rows sorted by address, for targets
    for seg in ("_TEXT", "_DATA", "_BSS"):
        rs = sorted((va, ln, k, og) for va, ln, k, og in rows.get(seg, []) if ln)
        ext = {}
        placed = sorted((og, k) for va, ln, k, og in rs if og is not None)
        for (og, k), nxt in zip(placed, placed[1:] + [(None, None)]):
            ext[k] = (og, nxt[0])
        where[seg] = (rs, [r[0] for r in rs], ext)

    def locate(v):
        for seg, (rs, starts, ext) in where.items():
            i = bisect.bisect_right(starts, v) - 1
            if i >= 0 and rs[i][0] <= v < rs[i][0] + rs[i][1]:
                return seg, rs[i][2], v - rs[i][0], rs[i][3], ext.get(rs[i][2])
        return None
    acc = {"modules": 0, "bytes": 0, "moved_with": 0, "moved_inside": 0, "other": [], "one": [], "content": [],
           "content_bytes": 0, "shifted": [], "unplaced_bytes": 0, "unplaced_differ": 0, "moved_code": [], "clipped": []}
    s0, g0 = seg0["_DATA"]
    covered = []
    for va, ln, k, og in rows.get("_DATA", []):
        if not ln:
            continue
        if og is None:
            acc["unplaced_bytes"] += ln
            continue
        covered.append((og, og + ln))
        acc["modules"] += 1
        acc["bytes"] += ln
        if va != og:
            before = [(d, k2) for d, k2, og2, _ in sizes if og2 < og]
            acc["shifted"].append((k, (va - s0) - (og - g0), before))
        # compared only over the original's extent of the module (to the next placed module): past it the original's
        # bytes are the next module's (ssSPMainDelegate, ssSaveLoadDelegate: content runs past their extents)
        oe = where["_DATA"][2].get(k)
        if oe and oe[1] is not None and oe[1] - og < ln:
            acc["clipped"].append((k, ln, oe[1] - og))
            ln = max(0, oe[1] - og)
        a, b = io.off(va), ig.off(og)
        ra, rb = io.reloc[a:a + ln], ig.reloc[b:b + ln]
        ma, mb = io.mem[a:a + ln], ig.mem[b:b + ln]
        skip = bytearray(ln + 4)
        for j in range(ln):
            if ra[j] or rb[j]:
                skip[j:j + 4] = b"\1\1\1\1"
                if j + 4 > ln:
                    continue
                vo, vg = struct.unpack_from("<I", ma, j)[0], struct.unpack_from("<I", mb, j)[0]
                if ra[j] != rb[j]:
                    acc["one"].append((k, j, "ours" if ra[j] else "original", vo if ra[j] else vg))
                elif vo != vg:
                    t = locate(vo)
                    if t and t[3] is not None and t[3] + t[2] == vg:
                        acc["moved_with"] += 1
                    elif t and t[4] and t[4][0] <= vg < (t[4][1] if t[4][1] is not None else 1 << 32):
                        acc["moved_inside"] += 1
                    else:
                        acc["other"].append((k, j, vo, vg, "%s %s+0x%x" % (t[0], t[1], t[2]) if t else "nothing of ours",
                                             (t[0], t[1]) if t else None))
        run = None
        for j in range(ln):
            if not skip[j] and ma[j] != mb[j]:
                acc["content_bytes"] += 1
                if run and j <= run[1] + 4:
                    run[1] = j
                else:
                    run = [j, j]
                    acc["content"].append((k, run, va, og))
    # .data outside the placed modules, at the same address in both
    dlo, dhi = seg0["_DATA"][1], max((e for _, e in covered), default=seg0["_DATA"][1])
    covered.sort()
    pos = dlo
    gaps = []
    for lo, hi in covered:
        if lo > pos:
            gaps.append((pos, lo))
        pos = max(pos, hi)
    for lo, hi in gaps:
        n = hi - lo
        x, y = io.mem[io.off(lo):io.off(lo) + n], ig.mem[ig.off(lo):ig.off(lo) + n]
        acc["unplaced_differ"] += sum(1 for p, q in zip(x, y) if p != q)
    acc["content"] = [(k, a_, b_ - a_ + 1, bytes(io.bytes_at(va + a_, b_ - a_ + 1)), bytes(ig.bytes_at(og + a_, b_ - a_ + 1)))
                      for k, (a_, b_), va, og in acc["content"]]
    # a target module whose code (or data) sits N bytes off as a whole: every pointer into it differs by the same N
    # (ssHudCloseBox's table and the three that point into it): its target moved, by the target's own displacement
    by = {}
    for x in acc["other"]:
        if x[5] is not None:
            by.setdefault(x[5], []).append(x)
    keep = []
    for x in acc["other"]:
        grp = by.get(x[5]) if x[5] is not None else None
        if grp and len(grp) >= 2 and len({g[3] - g[2] for g in grp}) == 1:
            continue
        keep.append(x)
    for tk, grp in by.items():
        if len(grp) >= 2 and len({g[3] - g[2] for g in grp}) == 1:
            acc["moved_code"].append((tk, grp[0][3] - grp[0][2], len(grp), sorted({g[0] for g in grp})))
    acc["other"] = keep
    return acc


def data_account_lines(acc, full=False):
    lines = ["data account: %d placed _DATA modules (%d bytes), each against the original's bytes at its own address: "
             "%d pointers differ because their target moved (%d with its module, %d inside a module whose layout differs, "
             "%d into a module that sits off as a whole), "
             "%d point elsewhere, %d relocation sites in one image only, %d content bytes differ in %d runs; "
             "%d modules shifted; %d bytes in modules with no original address; %d bytes of .data outside the placed modules differ at the same address" % (
                 acc["modules"], acc["bytes"], acc["moved_with"] + acc["moved_inside"] + sum(m[2] for m in acc.get("moved_code", [])),
                 acc["moved_with"], acc["moved_inside"], sum(m[2] for m in acc.get("moved_code", [])), len(acc["other"]), len(acc["one"]), acc["content_bytes"], len(acc["content"]),
                 len(acc["shifted"]), acc["unplaced_bytes"], acc["unplaced_differ"])]
    if not full:
        return lines
    for k, d, before in acc["shifted"]:
        lines.append("  shifted %+d  %s  (size differences before it: %s)" % (
            d, k, ", ".join("%s %+d" % (k2, d2) for d2, k2 in before[:6]) or "none in _DATA"))
    for (sg, tk), d, n, frm in acc.get("moved_code", []):
        lines.append("  target moved  %d pointers into %s %s, all %+d bytes off (the module sits off as a whole), from %s"
                     % (n, sg, tk, d, ", ".join(frm[:4])))
    for k, ln, lim in acc.get("clipped", []):
        lines.append("  compared to its extent  %s: ours 0x%x bytes, the original's room 0x%x (the rest is the next "
                     "module's)" % (k, ln, lim))
    for k, j, vo, vg, t, _ in acc["other"]:
        lines.append("  points elsewhere  %s +0x%x: ours 0x%08x (%s), original 0x%08x" % (k, j, vo, t, vg))
    for k, j, who, v in acc["one"]:
        lines.append("  relocated in %s only  %s +0x%x: 0x%08x" % (who, k, j, v))
    for k, off, n, x, y in acc["content"]:
        lines.append("  content  %s +0x%x, %d bytes: ours %s  original %s" % (k, off, n, x[:24].hex(" "), y[:24].hex(" ")))
    return lines


def compare(cfg, exe, full=False, functions=True):
    """Everything `ssm image` prints, as a dict (scripts/test_link.py reads it)."""
    out_dir = os.path.dirname(os.path.abspath(exe))
    o, g = PE(exe), PE(cfg.exe)
    r = {"exe": exe}
    imp_o, iat_o = o.imports()
    imp_g, iat_g = g.imports()
    exp_o, exp_g = o.exports(), g.exports()
    res_o, res_g = o.resources(), g.resources()
    # (a) the noise fields ilink32 fills with a time or with buffer contents: `ssm link` stamps them
    pairs = stamp.all_pairs(cfg, exe, cfg.exe)
    noise_o = {x: f.key for f, _ in pairs for x in range(f.off, f.off + f.size)}
    noise_g = {x: f.key for f, h in pairs if h for x in range(h.off, h.off + h.size)}
    differ = [f.key for f, h in pairs if h and o.raw[f.off:f.off + f.size] != g.raw[h.off:h.off + h.size]]
    dset, paired = set(differ), {f.key for f, h in pairs if h}

    def noise(xo, xg):
        """A byte that differs where it sits, at a noise field of either file: (a) when the field
        differs from its counterpart, (b) when it does not (the field sits elsewhere), else None."""
        k = noise_o.get(xo) or noise_g.get(xg)
        return None if k is None else "a" if k in dset or k not in paired else "b"
    stamped = "unknown"                                 # what link.json next to it says: "yes", "no-stamp"
    rep = os.path.join(out_dir, link.REPORT)
    if os.path.exists(rep) and os.path.basename(exe) == link.EXE:
        with open(rep) as f:
            j = json.load(f)
        if "stamp" in j:
            stamped = "no-stamp" if j["stamp"] is None else "refused" if "refused" in j["stamp"] else "yes"
    r["noise"] = {"fields": len(pairs), "bytes": sum(f.size for f, _ in pairs), "differ": differ,
                  "differ_bytes": sum(f.size for f, h in pairs if f.key in dset),
                  "unpaired": [f.key for f, h in pairs if h is None], "stamped": stamped,
                  "kinds": dict(collections.Counter(f.kind for f, _ in pairs))}
    # headers, field by field and byte by byte; (b) a field that holds a size or an address
    gf = {n: v for n, _, _, v in g.fields}
    diff, nfields = [], 0
    for n, off, sz, v in o.fields:
        nfields += 1
        if off in noise_o:
            continue
        w = gf.get(n)
        if w is None or w != v:
            diff.append((n, v, w, "b" if layout_field(n) else "c"))
    hdr_o, hdr_g = o.header_size(), g.header_size()
    r["headers"] = {"fields": nfields, "differ": diff, "stub_equal": o.stub == g.stub,
                    "after_section_table_equal": o.raw[o.header_end:hdr_o] == g.raw[g.header_end:hdr_g]}
    fo = {x: n for n, off, sz, _ in o.fields for x in range(off, off + sz)}
    lay_o, lay_g = o.layout_sites(), g.layout_sites()
    groups = {"a": collections.Counter(), "b": collections.Counter(), "c": collections.Counter()}
    for x in _diff_at(o.raw[:hdr_o], g.raw[:hdr_g]):
        if noise(x, x):
            groups[noise(x, x)]["headers"] += 1
        elif x in fo:
            groups["b" if layout_field(fo[x]) else "c"]["headers"] += 1
        else:
            groups["c"]["headers"] += 1
    sec_g = dict(g.sections)
    for name, v in o.sections:
        w = sec_g.get(name)
        po, no = v["PointerToRawData"], v["SizeOfRawData"]
        pg, ng = (w["PointerToRawData"], w["SizeOfRawData"]) if w else (0, 0)
        a_, b_ = o.raw[po:po + no], g.raw[pg:pg + ng]
        if name in (".text", ".data"):
            # the modules' bytes: split by the map below; here the noise fields among them that differ
            n = sum(1 for x in set(noise_o) | {x - pg + po for x in noise_g} if po <= x < po + no and x - po < ng
                    and a_[x - po] != b_[x - po] and noise(x, x - po + pg) == "a")
            groups["a"][name] += n
            groups.setdefault("module", {})[name] = _count_diff(a_, b_) - n
            continue
        for i in _diff_at(a_, b_):
            if noise(po + i, pg + i):
                groups[noise(po + i, pg + i)][name] += 1
            elif po + i in lay_o or (w and pg + i in lay_g):
                groups["b"][name] += 1
            else:
                groups["c"][name] += 1
    r["groups"] = groups
    r["sections"] = {"ours": [(n, v["Characteristics"], v["VirtualAddress"], v["VirtualSize"]) for n, v in o.sections],
                     "original": [(n, v["Characteristics"], v["VirtualAddress"], v["VirtualSize"]) for n, v in g.sections]}
    r["sections"]["names_equal"] = [s[0] for s in r["sections"]["ours"]] == [s[0] for s in r["sections"]["original"]]
    r["sections"]["flags_equal"] = [s[:2] for s in r["sections"]["ours"]] == [s[:2] for s in r["sections"]["original"]]
    r["imports"] = {"dlls": [d for d, _ in imp_o], "dlls_original": [d for d, _ in imp_g],
                    "names_equal": imp_o == imp_g, "count": len(iat_o), "count_original": len(iat_g),
                    "differ": [d for (d, n), (d2, n2) in zip(imp_o, imp_g) if (d, n) != (d2, n2)]}
    io, ig = pe.Image(exe), pe.Image(cfg.exe)
    th_o, th_g = thunks(io, iat_o), thunks(ig, iat_g)
    r["thunks"] = {"count": len(th_o), "count_original": len(th_g),
                   "order_equal": [t for _, t in th_o] == [t for _, t in th_g],
                   "first": th_o[0][0] if th_o else None, "first_original": th_g[0][0] if th_g else None,
                   "last_end": th_o[-1][0] + 6 if th_o else None, "last_end_original": th_g[-1][0] + 6 if th_g else None}
    r["exports"] = {"names": exp_o[1], "names_equal": exp_o[1] == exp_g[1], "dll": exp_o[0], "dll_original": exp_g[0]}
    r["resources"] = compare_resources(o, g, res_o, res_g)
    rl_o, rl_g = o.relocs(), g.relocs()
    r["relocs"] = {"blocks": len(rl_o), "blocks_original": len(rl_g),
                   "equal": sum(1 for p, e in rl_o.items() if rl_g.get(p) == e),
                   "entries": sum(len(e) for e in rl_o.values()), "entries_original": sum(len(e) for e in rl_g.values())}
    # the entries' ORDER inside each block: what the original's says about its objects (ssm/relocs.py)
    r["relocs"]["order"] = None
    if os.path.exists(os.path.join(out_dir, link.MAP)) and os.path.exists(os.path.join(out_dir, link.TOKENS)):
        at, defined = relocs.sites(cfg, out_dir)
        to, tg = relocs.table(o), relocs.table(g)
        res = relocs.analyse(to, tg, at, relocs.segments(cfg, out_dir, exe=exe), relocs.symbol_addrs(cfg))
        r["relocs"]["order"] = {"blocks": dict(res["blocks"]), "pages": res["order"], "other": res["entries_other"],
                                "lines": relocs.lines(res, defined), "all_lines": relocs.lines(res, defined, full=True),
                                "modules": sorted(res["findings"]), "unknown": res["unknown"]}
    # modules, from the map
    mapfile = os.path.splitext(exe)[0] + ".map"
    if not os.path.exists(mapfile):
        mapfile = os.path.join(out_dir, link.MAP)
    r["modules"] = None
    if os.path.exists(mapfile):
        rows, bases, have_tokens = _layout(cfg, out_dir, mapfile)
        # the data segments: the original's base by imgdata's evidence; a flagged base is no place
        ev, lay = imgdata.collect(cfg, out_dir, ig, g, {s: [r[2] for r in rows[s]] for s in imgdata.SEGS})
        for seg in imgdata.SEGS:
            rows[seg] = [(va, ln, k, ev[seg][k].start if k in ev[seg] else None) for va, ln, k, og in rows[seg]]
        gtext = g.section(".text")
        gdata = g.section(".data")
        seg0 = {"_TEXT": (bases["_TEXT"][0], g.base + gtext["VirtualAddress"]),
                "_DATA": (bases["_DATA"][0], g.base + gdata["VirtualAddress"])}
        # the original's _BSS starts where the first module of ours that has an original BSS address says
        b = next(((va - bases["_BSS"][0], og) for va, ln, k, og in rows["_BSS"] if og), None)
        if b:
            seg0["_BSS"] = (bases["_BSS"][0], b[1] - b[0])
        mods = {}
        for seg, rs in rows.items():
            both = [x for x in rs if x[3] is not None]
            at = [x for x in both if x[0] == x[3]]
            s0, g0 = seg0.get(seg, (0, 0))
            part = next(((k, va - s0, og - g0) for va, ln, k, og in both if va - s0 != og - g0), None)
            sizes = []
            hints = {}
            for x, y in zip(both, both[1:]):
                d = (y[0] - x[0]) - (y[3] - x[3])
                if d:
                    between = [z[2] for z in rs if x[0] < z[0] < y[0] and z[3] is None]
                    sizes.append((d, x[2], x[3], between))
                    if seg in imgdata.SEGS:
                        hints[x[2]] = imgdata.hint(ev[seg].get(x[2]), ev[seg].get(y[2]), d)
            sizes.sort(key=lambda t: (-abs(t[0]), t[1]))
            seq = [x[3] for x in both]
            inv = sum(1 for p, q in zip(seq, seq[1:]) if q < p)
            mods[seg] = {"modules": len(rs), "placed": len(both), "at_address": len(at), "first_part": part,
                         "sizes": sizes, "inversions": inv, "net": sum(t[0] for t in sizes), "hints": hints,
                         "differ": len(sizes)}
            if seg in imgdata.SEGS:
                order = {k: i for i, (va, ln, k, og) in enumerate(rs)}
                mods[seg]["flagged"] = sorted(((e.key, e.flag) for e in ev[seg].values() if e.flag),
                                              key=lambda t: order.get(t[0], 1 << 30))
                mods[seg]["fits"] = sum(1 for e in ev[seg].values() if e.fits and e.start is not None)
                mods[seg]["evidence"] = sum(1 for e in ev[seg].values() if e.start is not None)
        # bytes, where a module sits at the original's address
        eq = cmp_ = odd = nmod = 0
        for seg, sec in (("_TEXT", ".text"), ("_DATA", ".data")):
            for va, ln, k, og in rows[seg]:
                if og is not None and va == og and ln:
                    e, c, d = _bytes_equal(io, ig, va, ln)
                    eq, cmp_, odd, nmod = eq + e, cmp_ + c, odd + d, nmod + 1
            # While a segment's layout differs (a module away from the original's address, or of another
            # size), a byte of it cannot be told from a moved one: a call's displacement to code that
            # moved differs in a module that has not.  Its bytes are (b) until then, all (c) after.
            x = mods[seg]
            x["layout_equal"] = x["modules"] == x["placed"] == x["at_address"] and not x["sizes"]
            if sec in groups.get("module", {}):
                groups["c" if x["layout_equal"] else "b"][sec] += groups["module"][sec]
        mods["bytes"] = {"modules": nmod, "equal": eq, "compared": cmp_, "reloc_sites_in_one_only": odd}
        mods["data_account"] = data_account(io, ig, rows, seg0, mods["_DATA"]["sizes"])
        # each module against the original at ITS original address, wherever ours sits, and the functions not
        # at their place inside it (`place`)
        if functions:
            r["placement"] = placement(cfg, exe, rows, None, io, ig)
        dlen = bases["_DATA"][1]
        mods["data_delta"] = dlen - (seg0["_BSS"][1] - seg0["_DATA"][1]) if "_BSS" in seg0 else None
        r["modules"] = mods
        r["tokens"] = have_tokens
    else:                                               # no map: nothing proves a module byte is layout
        for sec, n in groups.get("module", {}).items():
            groups["c"][sec] += n
    r["text_delta"] = (r["thunks"]["first"] - r["thunks"]["first_original"]) if th_o and th_g else None
    # the whole file, as it is: byte for byte at the same offsets
    regions = [("headers", 0, hdr_o)] + [(n, v["PointerToRawData"], v["PointerToRawData"] + v["SizeOfRawData"])
                                         for n, v in o.sections if v["SizeOfRawData"]]
    common = min(len(o.raw), len(g.raw))
    per = collections.OrderedDict()
    done = 0
    for name, lo, hi in sorted(regions, key=lambda t: t[1]):
        lo, hi = max(lo, done), min(hi, common)
        if lo < hi:
            per[name] = per.get(name, 0) + _count_diff(o.raw[lo:hi], g.raw[lo:hi])
            if lo > done:
                per["between sections"] = per.get("between sections", 0) + _count_diff(o.raw[done:lo], g.raw[done:lo])
            done = hi
    if done < common:
        per["after the last section"] = _count_diff(o.raw[done:common], g.raw[done:common])
    r["file"] = {"size": len(o.raw), "size_original": len(g.raw), "differ": per,
                 "sha256": hashlib.sha256(o.raw).hexdigest(), "sha256_original": hashlib.sha256(g.raw).hexdigest()}
    r["file"]["identical"] = o.raw == g.raw
    r["unresolved"] = None
    if os.path.exists(rep):
        with open(rep) as f:
            r["unresolved"] = len(json.load(f).get("unresolved", []))
    return r


def res_name(k):
    """(type, name, language) -> 'DIALOG ABOUTBOX 1033'."""
    return " ".join(str(x) for x in k)


def compare_resources(o, g, res_o, res_g):
    """The resources of ours (o) against the original's (g): which are present, which have the
    original's data bytes, whether the directory lists them in the original's order, whether each
    one's data sits at the original's offset into .rsrc, and whether the section's size and its whole
    content (RVAs taken relative to the section) are the original's."""
    so, sg = o.section(".rsrc"), g.section(".rsrc")
    base_o, base_g = o.dirs[2][0], g.dirs[2][0]
    mine = {k: (size, rva - base_o, data) for k, size, rva, data in res_o}
    rows = []                                          # (name, original size, offset; ours size, offset; data equal)
    for k, size, rva, data in res_g:
        m = mine.get(k)
        rows.append((res_name(k), size, rva - base_g, m[0] if m else None, m[1] if m else None,
                     m is not None and m[2] == data))
    keys_o, keys_g = [k for k, *_ in res_o], [k for k, *_ in res_g]
    present = [k for k in keys_g if k in mine]
    rsrc_o, rsrc_g = o.rsrc_normal(), g.rsrc_normal()
    return {"count": len(res_o), "count_original": len(res_g),
            "present": [res_name(k) for k in present],
            "equal": [n for n, *_, eq in rows if eq],
            "missing": [res_name(k) for k in keys_g if k not in mine],
            "extra": [res_name(k) for k in keys_o if k not in set(keys_g)],
            "differ": [n for n, _, _, s, _, eq in rows if s is not None and not eq],
            "order_equal": keys_o == keys_g,
            "offsets_equal": all(off_g == off_o for _, _, off_g, _, off_o, _ in rows) and len(res_o) == len(res_g),
            "size": (so["VirtualSize"], so["SizeOfRawData"]) if so else None,
            "size_original": (sg["VirtualSize"], sg["SizeOfRawData"]) if sg else None,
            "section_equal": rsrc_o is not None and rsrc_o == rsrc_g,
            "rows": rows, "ours": [(res_name(k), size, rva - base_o) for k, size, rva, _ in res_o]}


def summary_line(r):
    m = r["modules"] or {}
    t = m.get("_TEXT", {})
    parts = []
    if t:
        parts.append("%d of %d modules at the original's address" % (t["at_address"], t["placed"]))
        parts.append("%d order inversions" % t["inversions"])
    if r["text_delta"] is not None:
        parts.append(".text %+d bytes" % r["text_delta"])
    if m.get("data_delta") is not None:
        parts.append(".data %+d bytes" % m["data_delta"])
    for seg in ("_DATA", "_BSS"):
        x = m.get(seg)
        if x and "flagged" in x:
            parts.append("%s: %d modules differ in size (%d bases set aside)" % (seg, x["differ"], len(x["flagged"])))
    p = r.get("placement")
    if p:
        n = sum(len(rec["listed"]) for rec in p["recs"].values())
        e = p["even"]
        parts.append("%d functions not at their place inside their modules, .text %d bytes and .data %d differ at the "
                     "modules' original addresses (%d and %d with the open functions at their size)" % (
                         n, sum(p["as_is"]["total"].values()), sum(p["as_is"]["data"]["total"].values()),
                         sum(e["total"].values()), sum(e["data"]["total"].values())))
    ro = r["relocs"].get("order")
    if ro:
        parts.append("%d relocation blocks in another order" % ro["blocks"].get("order", 0))
    if r["unresolved"] is not None:
        parts.append("%d unresolved" % r["unresolved"])
    rs = r["resources"]
    parts.append("%d resources (%d present, %d equal; order %s, .rsrc %s)" % (
        rs["count_original"], len(rs["present"]), len(rs["equal"]), "equal" if rs["order_equal"] else "differs",
        "equal" if rs["section_equal"] else "size equal" if rs["size"] == rs["size_original"] else "size differs"))
    return "image: " + ", ".join(parts)


def noise_line(r):
    """(a): the fields `ssm link` stamps, and whether they now hold the original's values."""
    n = r["noise"]
    head = "(a) stamped fields (time stamps and uninitialised bytes ilink32 leaves): %d fields, %d bytes (%s)" % (
        n["fields"], n["bytes"], ", ".join("%d %s" % (c, k) for k, c in sorted(n["kinds"].items())))
    if not n["differ"]:
        tail = "; all equal the original's"
    else:
        tail = "; %d differ (%d bytes): %s" % (len(n["differ"]), n["differ_bytes"],
                                              "this PE was linked with --no-stamp" if n["stamped"] == "no-stamp" else
                                              "stamped by `ssm link`, and still differs" if n["stamped"] == "yes" else
                                              "`ssm link` refused to stamp it (see its output)" if n["stamped"] == "refused" else
                                              "not stamped (no link.json beside it says it was)")
    if n["unpaired"]:
        tail += "; %d with no counterpart in the original" % len(n["unpaired"])
    return head + tail


def _bysec(c):
    return ", ".join("%s %d" % (k, v) for k, v in c.items() if v) or "none"


def group_lines(r):
    """(b) and (c): the differing bytes outside the stamped fields, by where they are."""
    g = r["groups"]
    nb, nc = sum(g["b"].values()), sum(g["c"].values())
    m = r["modules"] or {}
    held = [s for seg, s in (("_TEXT", ".text"), ("_DATA", ".data")) if m.get(seg) and not m[seg]["layout_equal"]]
    return ["(b) layout (sizes, addresses, RVAs, the relocation table%s): %d bytes: %s" % (
                "; all of %s while the module layout there differs from the original's" % " and ".join(held) if held else "",
                nb, _bysec(g["b"])),
            "(c) anything else (header fields that are not sizes or addresses, the tables' contents%s): %d bytes: %s" % (
                "".join(", the module bytes of %s" % s for s in (".text", ".data") if s not in held and m), nc,
                _bysec(g["c"]))]


def file_line(r):
    f = r["file"]
    if f["identical"]:
        return "file: identical (%d bytes, sha256 %s)" % (f["size"], f["sha256"])
    return "file: ours %d bytes, original %d; differing bytes: %s; sha256 ours %s, original %s" % (
        f["size"], f["size_original"], ", ".join("%s %d" % kv for kv in f["differ"].items()), f["sha256"],
        f["sha256_original"])


def _h(v):
    return "0x%x" % v if isinstance(v, int) else str(v)


def _align(n):
    return (n + 3) // 4 * 4


def module_key(cfg, what):
    """A source path (src/game/code/main.cpp, a path under src/, with or without .cpp) or a
    link.order key -> the link.order key."""
    p = os.path.abspath(what)
    if os.path.exists(p) and p.startswith(cfg.src + os.sep):
        return link._rel(cfg, p)
    if what.startswith("src/") and os.path.exists(os.path.join(cfg.root, what)):
        return what[4:]
    for ext in ("", ".cpp", ".asm", ".obj"):
        if os.path.exists(os.path.join(cfg.src, what + ext)):
            return what + ext
    return what


def why(cfg, exe, what, out=None):
    """`ssm image MODULE --why`: one module's size difference in .text, item by item.  The original's
    range runs from the module's place to the next placed module's, as the size list measures it;
    ours from the map.  Each item is ours minus the original's, so the items add up to the
    difference, less what cannot be attributed (said in the total line)."""
    import bisect
    import sys
    from . import cli, scan as scanmod
    from .units import plain_name, series_names
    out = out or sys.stdout
    w = out.write
    out_dir = os.path.dirname(os.path.abspath(exe))
    mapfile = os.path.join(out_dir, link.MAP)
    if not os.path.exists(mapfile):
        w("ssm image --why: no map next to %s; run `ssm link`\n" % exe)
        return 2
    key = module_key(cfg, what)
    rows, bases, _ = _layout(cfg, out_dir, mapfile)
    text = rows["_TEXT"]
    at = [i for i, r in enumerate(text) if r[2] == key]
    if not at:
        w("ssm image --why: %s is not in the last link's .text (a link.order key or a source path)\n" % key)
        return 2
    i = at[0]
    seg_end = bases["_TEXT"][0] + bases["_TEXT"][1]
    ours_lo = text[i][0]
    ours_hi = text[i + 1][0] if i + 1 < len(text) else seg_end
    og = text[i][3]
    j = next((k for k in range(i + 1, len(text)) if text[k][3] is not None), None)
    placed = sorted({r[3]: r[2] for r in text if r[3] is not None}.items())
    orig_hi = nxt = None
    if og is not None:
        if j is not None and text[j][3] > og:
            orig_hi, nxt = text[j][3], text[j][2]
        else:                                           # order inverted here: the next place in the original
            k = bisect.bisect_right([p for p, _ in placed], og)
            if k < len(placed):
                orig_hi, nxt = placed[k]
    between = [(r[2], (text[k + 1][0] if k + 1 < len(text) else seg_end) - r[0])
               for k, r in enumerate(text) if i < k < (j if j is not None else len(text))]
    # --- ours: the object as linked
    tokens = {k: p for k, _, p in link.read_tokens(out_dir)}
    path = tokens.get(key)
    if path and not os.path.exists(path):              # a staged library member: taken out again
        lib, mem = key.split(":", 1)
        blob = next((b for lp, rt in link.libraries(cfg) if os.path.basename(lp) == lib
                     for n, b in link.lib_members(lp) if n == mem), None)
        path = None
        if blob:
            path = os.path.join(out_dir, "why-member.obj")
            with open(path, "wb") as f:
                f.write(blob)
    srcs = {link._rel(cfg, s): s for s in cfg.sources()}
    image = scanmod.pe.Image(cfg.exe)
    label = os.path.splitext(key)[0]
    stale, mine = False, []
    if path:
        stale = path.startswith(cfg.obj + os.sep) and os.path.getmtime(path) > os.path.getmtime(exe)
        res = scanmod.scan(cfg.exe, [path], seeds=cli.load_symbols(cfg), root=cfg.obj, image=image,
                           sources={label: srcs[key]} if key in srcs else None)
        mine = [u for u in res["units"] if u.is_code and os.path.normpath(u.obj.path) == os.path.normpath(path)]
    items = []                                          # [ours ext, our va or None, status, name, kind]
    lead = 0
    bysec = collections.defaultdict(list)
    for u in mine:
        if not u.sec.virtual:
            bysec[u.sec.index].append(u)
    for idx, us in bysec.items():
        us.sort(key=lambda u: u.off)
        sec = us[0].sec
        lead += us[0].off
        for u, v in zip(us, us[1:] + [None]):
            ext = (v.off if v else _align(sec.size)) - u.off
            items.append([ext, u.va, u.status, asm.demangle(u.name), "function", u])
    virt = {u.gname: u for u in mine if u.sec.virtual}
    inst = link.emitted(cfg, out_dir).get(key, [])
    where = {}
    for k_, lst in link.emitted(cfg, out_dir).items():
        for n, _ in lst:
            where[n] = k_
    items.sort(key=lambda x: x[5].off)
    for n, size in inst:
        u = virt.get(n)
        kind = "type descriptor" if n.startswith("@$xt$") else "instance"
        items.append([_align(size), u.va if u else None, u.status if u else "?", asm.demangle(n), kind, u])
    ours_items = sum(x[0] for x in items) + lead
    unattributed = (ours_hi - ours_lo) - ours_items
    # --- the original: function starts in the range, each up to the next
    state = cli.read_state(os.path.join(cfg.state, "functions.tsv"))
    at_va = collections.defaultdict(list)
    for r in state:
        if r[0] is not None:
            at_va[r[0]].append(r)
    lines = []                                          # (delta, text)
    same = nser = 0
    if og is not None and orig_hi is not None:
        # A type descriptor has no start of its own in the original's function list, so its bytes would
        # count with the function before it there: where ours has an address for it, it starts a piece
        # of its own on both sides; one with no address counts with the item laid out before it.
        kept = []
        for x in items:
            if x[4] == "type descriptor" and x[1] is None and kept:
                kept[-1][0] += x[0]
                continue
            kept.append(x)
        items = kept
        tds = {x[1] for x in items if x[4] == "type descriptor" and x[1] is not None}
        # a start from the function list inside a function whose bytes agree there (ours, or another
        # module's in state/: an assembly entry label, the pieces of a vtable segment) is not one of its own
        spans = [(x[1], x[1] + x[5].size) for x in items if x[2] in ("MATCH", "REF") and x[1] is not None and x[5] is not None]
        spans += [(r[0], r[0] + r[2]) for rs in at_va.values() for r in rs[:1] if r[1] in ("MATCH", "REF") and og <= r[0] < orig_hi]
        inside = lambda s: s not in at_va and any(a < s < b for a, b in spans)
        starts = sorted(s for s in set(scanmod.load_starts(cfg.functions)) | set(at_va) | tds
                        if og <= s < orig_hi and not inside(s))
        ext_o = {s: (t if t else orig_hi) - s for s, t in zip(starts, starts[1:] + [None])}
        if not starts or starts[0] > og:
            lines.append((-((starts[0] if starts else orig_hi) - og), "original: bytes before its first function start (0x%08x)" % og))
        ours_at = collections.defaultdict(list)
        for x in items:
            if x[1] is not None and og <= x[1] < orig_hi:
                ours_at[x[1]].append(x)
        # By content, where state/ has no row: (1) an item of ours with no address (a virtual-thunk set, an
        # out-of-line inline nothing of state/ places) whose bytes match at exactly one unclaimed start of
        # the range takes it, and the starts inside its extent; (2) an unclaimed start right after a
        # function of ours placed at the start before it, whose bytes equal that function's last bytes (a
        # constant pool the function list calls a function), is that function's.
        from . import match as matchmod
        unclaimed = [s for s in starts if not at_va.get(s) and not ours_at.get(s)]
        bycontent, swallow = {}, set()
        for x in items:
            u = x[5]
            if x[1] is None and u is not None and u.size >= 4:
                hits = [s for s in unclaimed if s + u.size <= orig_hi and s not in bycontent
                        and matchmod.check(image, u, s)]
                if len(hits) == 1:
                    bycontent[hits[0]] = x
                    swallow.update(t for t in starts if hits[0] < t < hits[0] + u.size)
        for p, s in zip(starts, starts[1:]):
            if s in unclaimed and s not in bycontent and s not in swallow and ours_at.get(p) and ours_at[p][0][5] is not None:
                u, n = ours_at[p][0][5], ext_o[s]
                if 0 < n <= 64 and n < u.size:
                    tail = bytes(u.data()[u.size - n:])
                    fixed = all(not (u.size - n - 4 < o < u.size) for o, _, _, _ in u.fixups())
                    theirs = bytes(image.bytes_at(s, n))
                    # a DIFF function's pool may hold one constant that differs (onRender's 0.06): at
                    # most one byte in eight, over at least eight
                    if fixed and n >= 8 and sum(1 for a_, b_ in zip(tail, theirs) if a_ != b_) <= n // 8:
                        swallow.add(s)
        if swallow:
            starts = [s for s in starts if s not in swallow]
            ext_o = {s: (t if t else orig_hi) - s for s, t in zip(starts, starts[1:] + [None])}
        for s, x in bycontent.items():
            ours_at[s].append(x)
            x[2] = "%s, paired by content" % x[2]
        label_key = {os.path.splitext(k_)[0]: k_ for k_ in srcs}
        series = series_names(cfg)
        model = link.series_model(state, series)
        for s in starts:
            if ours_at.get(s):
                x = ours_at[s].pop(0)
                x.append("paired")
                d = x[0] - ext_o[s]
                if d == 0:
                    same += 1
                    continue
                note = "  (alignment)" if abs(d) < 4 and x[2] == "MATCH" else ""
                lines.append((d, "%-5s 0x%08x %s %s: ours %d, original %d%s" % (x[2], s, x[4], x[3], x[0], ext_o[s], note)))
                continue
            rs = at_va.get(s, [])
            if all(r[1] != "MATCH" and plain_name(r[4]) in series for r in rs):
                # a header-static series function the scan could not place: ours by its name, the
                # original's by its bytes
                ps = link.series_at(image, model, s)
                x = next((x for x in items if len(x) == 6 and x[5] is not None and plain_name(x[5].name) in ps
                          and (x[1] is None or not og <= x[1] < orig_hi)), None)
                if x is not None:
                    x.append("paired")
                    d = x[0] - ext_o[s]
                    nser += 1
                    if d:
                        lines.append((d, "%-5s 0x%08x series %s (recognised by its bytes): ours %d, original %d"
                                      % (x[2], s, x[3], x[0], ext_o[s])))
                    continue
            if not rs:
                ps = link.series_at(image, model, s)
                who = ("unclaimed: the code of header static %s, a series copy no object of ours emits here "
                       "(a series opens the unit it belongs to)" % "/".join(sorted(ps)) if ps else
                       "unclaimed: nothing of ours has this address")
            else:
                best = sorted(rs, key=lambda r: -cli.RANK.get(r[1], 0))
                r = best[0]
                if r[3] == "-":
                    names = sorted({x[4] for x in rs}, key=lambda n: (n not in where, n))   # one ours lays out first
                    homes = sorted({where[n] for n in names if n in where})
                    who = "template instance %s%s: %s" % (
                        asm.demangle(names[0]), " (+%d types with these bytes)" % (len(names) - 1) if len(names) > 1 else "",
                        "ours lays it out in %s" % ", ".join(homes[:3]) if homes else "not laid out in our link")
                elif r[3] == label:
                    who = "%s %s of this module: our object does not have it now" % (r[1], asm.demangle(r[4]))
                elif "/" in r[3]:
                    who = "%s %s: ours is in %s" % (r[1], asm.demangle(r[4]), label_key.get(r[3], r[3]))
                else:
                    who = "%s %s: library member %s" % (r[1], asm.demangle(r[4]), r[3])
            lines.append((-ext_o[s], "orig  0x%08x %s" % (s, who)))
    for x in items:
        if x[-1] == "paired":
            continue
        if x[1] is None:
            lines.append((x[0], "%-5s %s %s %s: no address in the original" % (x[2], " " * 10, x[4], x[3])))
        else:
            k = bisect.bisect_right([p for p, _ in placed], x[1]) - 1
            home = placed[k][1] if k >= 0 else "?"
            lines.append((x[0], "%-5s 0x%08x %s %s: the original has it in %s's range" % (x[2], x[1], x[4], x[3], home)))
    if lead:
        lines.append((lead, "ours: bytes before the first function"))
    for k_, n in between:
        lines.append((n, "module %s, linked between this and the next, has no original address" % k_))
    if unattributed:
        lines.append((unattributed, "ours: not attributed (the module's extent in the map less the items above)" if path else
                      "ours: the whole module (a runtime library member: ilink32 takes it from the library, there is no "
                      "staged object to itemise)"))
    w("%s in .text%s\n" % (key, "  (its object is newer than the link: run `ssm link` again)" if stale else ""))
    if og is None or orig_hi is None:
        w("  original: no address (state/ places nothing of it)\n")
    else:
        w("  original 0x%08x..0x%08x %7d bytes  (to %s)\n" % (og, orig_hi, orig_hi - og, nxt))
    span = ours_hi - ours_lo + sum(n for _, n in between)
    w("  ours     0x%08x..0x%08x %7d bytes  (the map)%s\n" % (ours_lo, ours_lo + span, span,
      "; %d bytes of it in %d module%s between" % (sum(n for _, n in between), len(between), "" if len(between) == 1 else "s")
      if between else ""))
    if og is not None and orig_hi is not None:
        w("  difference %+d\n" % (span - (orig_hi - og)))
    lines.sort(key=lambda t: (-abs(t[0]), t[1]))
    for d, t in lines:
        w("  %+7d  %s\n" % (d, t))
    if same:
        w("  %+7d  %d functions at their original address, of the original's extent\n" % (0, same))
    if nser:
        w("  %+7d  %d header-static series functions the scan did not place here, recognised in the range by their bytes%s\n"
          % (0, nser, " (those of another extent are listed)" if any("recognised by its bytes" in t for _, t in lines) else ""))
    total = sum(d for d, _ in lines)
    if og is not None and orig_hi is not None:
        w("total %+d over %d item%s%s\n" % (total, len(lines), "" if len(lines) == 1 else "s", "" if not unattributed else
          " (%+d of it not attributed)" % unattributed))
    return 0


def _data_rows(cfg, out_dir, rows, ig=None, g=None):
    """`_layout`'s rows with each data segment's original base from imgdata's evidence (as `compare`)."""
    ig = ig or pe.Image(cfg.exe)
    g = g or PE(cfg.exe)
    ev, _ = imgdata.collect(cfg, out_dir, ig, g, {s: [r[2] for r in rows[s]] for s in imgdata.SEGS})
    for seg in imgdata.SEGS:
        rows[seg] = [(va, ln, k, ev[seg][k].start if k in ev[seg] else None) for va, ln, k, og in rows[seg]]
    return rows


def placement(cfg, exe, rows, keys=None, io=None, ig=None):
    """The functions not at their place inside their modules (`place.analyse`) and the byte accounts of .text
    and .data at the modules' original addresses, as they are and with the open functions given their
    original size (`place.account`)."""
    from . import place
    out_dir = os.path.dirname(os.path.abspath(exe))
    io = io or pe.Image(exe)
    ig = ig or pe.Image(cfg.exe)
    recs = place.analyse(cfg, out_dir, keys, rows=rows)
    blank = place.unwritten(cfg, out_dir, rows)
    return {"recs": recs, "as_is": place.account(io, ig, rows, recs, False, blank),
            "even": place.account(io, ig, rows, recs, True, blank)}


def placement_lines(p, full=False):
    """The summary of `placement`: items per cause, and the two byte accounts."""
    from . import place
    recs = p["recs"]
    c, b = collections.Counter(), collections.Counter()
    mods = collections.defaultdict(set)
    for k, rec in recs.items():
        for it in rec["listed"]:
            c[it.cause] += 1
            b[it.cause] += it.size
            mods[it.cause].add(k)
    lines = ["functions inside their modules: %d items not at their place in %d of %d modules: %s" % (
        sum(c.values()), len({k for k, r in recs.items() if r["listed"]}), len(recs),
        ", ".join("%s %d (%d bytes, %d modules)" % (k, c[k], b[k], len(mods[k])) for k in place.CAUSES if c[k]) or "none")]

    def acc(name, a):
        t = a["total"]
        d = a["data"]["total"]
        return ["%s: .text at the modules' original addresses: %d of %d bytes differ: %s" % (
                    name, sum(t.values()), a["compared"], ", ".join("%s %d" % kv for kv in t.most_common()) or "none"),
                "%s: .data at the modules' original addresses: %d of %d bytes differ (%d of them in modules placed by "
                "inference): %s" % (name, sum(d.values()), a["data"]["compared"], a["data"]["inferred"],
                                    ", ".join("%s %d" % kv for kv in d.most_common()) or "none")]
    lines += acc("as linked", p["as_is"])
    lines += acc("open functions at their original size", p["even"])
    if full:
        for (key, cause, name), n in sorted(p["even"]["detail"].items(), key=lambda kv: (kv[0][0], str(kv[0][2]))):
            if cause == "content" or cause.startswith("pointer:elsewhere") or cause == "pointer:unplaced":
                lines.append("  .text %s %s: %s, %d bytes" % (key, asm.demangle(name) if name else "?", cause, n))
        for s in p["even"]["data"]["sites"]:
            lines.append("  .data %s ours 0x%08x original 0x%08x: %s (ours 0x%x, original 0x%x)" % s)
    return lines


def cmd_functions(cfg, a, exe):
    """`ssm image --functions [MODULE]`: every function and virtual segment of ours not at its place inside its
    module, with its cause and fix; tree-wide the totals per cause and the byte accounts, and a TSV."""
    from . import place
    out_dir = os.path.dirname(os.path.abspath(exe))
    mapfile = os.path.join(out_dir, link.MAP)
    if not os.path.exists(mapfile):
        print("ssm image --functions: no map next to %s; run `ssm link`" % exe)
        return 2
    rows, _, _ = _layout(cfg, out_dir, mapfile)
    keys = [module_key(cfg, a.exe)] if a.exe else None
    if keys and keys[0] not in {r[2] for r in rows["_TEXT"]}:
        print("ssm image --functions: %s is not in the last link's .text" % keys[0])
        return 2
    io, ig = pe.Image(exe), pe.Image(cfg.exe)
    rows = _data_rows(cfg, out_dir, rows, ig)
    p = placement(cfg, exe, rows, keys, io, ig)
    recs = p["recs"]
    for key in sorted(recs, key=lambda k: recs[k]["g0"]):
        rec = recs[key]
        if not rec["listed"] and not keys:
            continue
        print("%s  original 0x%08x, %d bytes; ours %d bytes as laid out%s" % (
            key, rec["g0"], rec["orig_size"], rec["size"], "; %d items after them shifted" % rec["shifted"]
            if rec["shifted"] else ""))
        for line in place.item_lines(rec, every=bool(keys)):
            print(line)
    for line in placement_lines(p, a.full):
        print(line)
    tsv = a.out or os.path.join(out_dir, "functions.tsv")
    if not keys or a.out:
        with open(tsv, "w") as f:
            f.write("\t".join(place.TSV_HEAD) + "\n")
            for r in place.tsv_rows(recs):
                f.write("\t".join(r) + "\n")
        print("written: %s" % tsv)
    return 0


DISTANCE = "image.json"                 # the last `ssm image` of the checkout's link, for the scan's totals


def distance(r):
    """The image's own distance from the original, from `compare`'s result: the bytes of .text and .data
    that differ at the modules' original addresses with the open functions at their original size (what
    else differs) and as linked, and the whole file's differing bytes at the same offsets."""
    out = {"file_differ": sum(r["file"]["differ"].values()), "identical": r["file"]["identical"],
           "sha256": r["file"]["sha256"]}
    p = r.get("placement")
    if p:
        for name, acc in (("even", p["even"]), ("linked", p["as_is"])):
            out["text_" + name] = sum(acc["total"].values())
            out["data_" + name] = sum(acc["data"]["total"].values())
        out["open_items"] = sum(1 for rec in p["recs"].values() for it in rec["listed"] if it.cause == "size")
        out["other_items"] = sum(1 for rec in p["recs"].values() for it in rec["listed"] if it.cause != "size")
    return out


def write_distance(exe, r):
    """`image.json` beside the linked PE: `distance` and the PE's size and time, so a reader can tell it
    belongs to the PE there."""
    st = os.stat(exe)
    d = distance(r)
    d["exe"] = [st.st_size, st.st_mtime_ns]
    with open(os.path.join(os.path.dirname(exe), DISTANCE), "w") as f:
        json.dump(d, f, indent=1)


def read_distance(cfg):
    """The last `ssm image` of the checkout's link (`distance`), or None when there is none or the PE
    beside it is not the one it measured."""
    out_dir = link.link_dir(cfg)
    exe = os.path.join(out_dir, link.EXE)
    try:
        with open(os.path.join(out_dir, DISTANCE)) as f:
            d = json.load(f)
        st = os.stat(exe)
    except (OSError, ValueError):
        return None
    return d if d.get("exe") == [st.st_size, st.st_mtime_ns] else None


def cmd_relocs(cfg, a, exe):
    """`ssm image --relocs [MODULE]`: the relocation blocks in another order than the original's, what the
    original's order says per module, and (with a MODULE) its blocks side by side."""
    out_dir = os.path.dirname(os.path.abspath(exe))
    to, tg = relocs.table(PE(exe)), relocs.table(PE(cfg.exe))
    if getattr(a, "one", None):
        groups = [[n.strip() for n in g.split(",") if n.strip()] for g in a.one]
        linked = relocs.differing(to, tg)
        pred = relocs.predict(cfg, out_dir, exe=exe)
        joined = relocs.differing(relocs.predict_joined(cfg, out_dir, groups, exe=exe), tg)

        def pages(ps):
            return "%d%s" % (len(ps), (": " + " ".join("0x%x" % p for p in ps)) if ps else "")
        print("relocation blocks that differ from the original's (%d blocks in the original):" % len(tg))
        print("  as linked:                 %s" % pages(linked))
        print("  predicted, as linked:      %s%s" % (pages(relocs.differing(pred, tg)), "" if pred == to else
                                                     "  (the prediction is NOT the linked table: %d blocks differ)"
                                                     % len(relocs.differing(pred, to))))
        for g in groups:
            print("  one target:                %s" % ", ".join(g))
        print("  predicted, joined:         %s" % pages(joined))
        return 0
    at, defined = relocs.sites(cfg, out_dir)
    res = relocs.analyse(to, tg, at, relocs.segments(cfg, out_dir, exe=exe), relocs.symbol_addrs(cfg))
    mod = module_key(cfg, a.exe) if a.exe else None
    print("relocation blocks: %s" % relocs.summary(res))
    if res["entries_other"]:
        print("  with other entries (a module off its address: the open functions' sizes): %s" % " ".join(
            "0x%x" % p for p in res["entries_other"][:12]) + (" .." if len(res["entries_other"]) > 12 else ""))
    print("  in another order: %s" % " ".join("0x%x" % p for p in res["order"]))
    for line in relocs.lines(res, defined, mod, full=True):
        print(line)
    if mod:
        pages = sorted({p for p in res["order"] for v in dict(to)[p] if v in at and at[v].module == mod})
        for line in relocs.block_lines(to, tg, at, pages):
            print(line)
    return 0


def cmd_image(cfg, a):
    if getattr(a, "state", None):
        cfg.state = os.path.abspath(a.state)
    if getattr(a, "relocs", False):
        return cmd_relocs(cfg, a, os.path.join(link.link_dir(cfg), link.EXE))
    if getattr(a, "functions", False):
        if a.exe and a.exe.lower().endswith(".exe"):           # a linked PE (its map beside it), not a module
            exe, a.exe = os.path.abspath(a.exe), None
            return cmd_functions(cfg, a, exe)
        return cmd_functions(cfg, a, os.path.join(link.link_dir(cfg), link.EXE))
    if getattr(a, "why", False):
        if not a.exe:
            print("ssm image --why: name a module (a source path or a link.order key)")
            return 2
        exe = os.path.join(link.link_dir(cfg), link.EXE)
        segs = [a.seg] if getattr(a, "seg", None) else ["_TEXT", "_DATA", "_BSS"]
        rc = 0
        if "_TEXT" in segs:
            rc = why(cfg, exe, a.exe)
            if rc:
                return rc
        data = [s for s in segs if s in imgdata.SEGS]
        if data:
            if "_TEXT" in segs:
                print()
            rc = imgdata.why_data(cfg, exe, module_key(cfg, a.exe), data)
        return rc
    if a.exe and (a.exe.lower().endswith((".cpp", ".asm", ".obj")) or
                  (not os.path.isabs(a.exe) and not os.path.isfile(a.exe) and os.path.exists(os.path.join(cfg.src, a.exe)))):
        print("ssm image: %s is a module, not a PE; `ssm image %s --why` accounts for its size" % (a.exe, a.exe))
        return 2
    exe = a.exe or os.path.join(link.link_dir(cfg), link.EXE)
    if not os.path.exists(exe):
        print("ssm image: no %s; run `ssm link` first or name a PE" % exe)
        return 2
    r = compare(cfg, exe, a.full)
    if os.path.dirname(os.path.abspath(exe)) == os.path.abspath(link.link_dir(cfg)):
        write_distance(exe, r)
    h = r["headers"]
    print("%s against %s" % (exe, cfg.exe))
    print(noise_line(r))
    for k in r["noise"]["differ"] if a.full else r["noise"]["differ"][:8]:
        print("  differs: %s" % k)
    if not a.full and len(r["noise"]["differ"]) > 8:
        print("  ... %d more (--full)" % (len(r["noise"]["differ"]) - 8))
    nb = sum(1 for *_, grp in h["differ"] if grp == "b")
    print("headers: %d fields, %d differ (%d layout, %d other) besides the stamped ones; DOS stub %s; header slack %s"
          % (h["fields"], len(h["differ"]), nb, len(h["differ"]) - nb, "equal" if h["stub_equal"] else "differs",
             "equal" if h["after_section_table_equal"] else "differs"))
    for n, v, w, grp in h["differ"] if a.full else h["differ"][:24]:
        print("  %-36s ours %-12s original %-12s %s" % (n, _h(v), _h(w), "(b) layout" if grp == "b" else "(c)"))
    if not a.full and len(h["differ"]) > 24:
        print("  ... %d more (--full)" % (len(h["differ"]) - 24))
    for line in group_lines(r):
        print(line)
    s = r["sections"]
    print("sections: %s; names and order %s, flags %s" % (" ".join(n for n, *_ in s["ours"]),
          "equal" if s["names_equal"] else "differ", "equal" if s["flags_equal"] else "differ"))
    i = r["imports"]
    print("imports: %d DLLs (%s), %d names; %s" % (len(i["dlls"]), "order equal" if i["dlls"] == i["dlls_original"] else
          "order differs", i["count"], "every DLL's names equal the original's" if i["names_equal"] else
          "names differ in " + ", ".join(i["differ"])))
    t = r["thunks"]
    print("import thunks: %d (original %d), order %s, first at 0x%08x (original 0x%08x)" % (
        t["count"], t["count_original"], "equal" if t["order_equal"] else "differs", t["first"] or 0, t["first_original"] or 0))
    e = r["exports"]
    print("exports: %d names, %s; module name %r (original %r)" % (len(e["names"]), "equal" if e["names_equal"] else "differ",
                                                                  e["dll"], e["dll_original"]))
    rs = r["resources"]
    print("resources: %d (original %d), %d present, %d with the original's data, %d missing, %d not in the original; "
          "directory order %s, data offsets %s; .rsrc %s (0x%x/0x%x, original 0x%x/0x%x)" % (
              rs["count"], rs["count_original"], len(rs["present"]), len(rs["equal"]), len(rs["missing"]), len(rs["extra"]),
              "equal" if rs["order_equal"] else "differs", "equal" if rs["offsets_equal"] else "differ",
              "equal (RVAs relative to the section)" if rs["section_equal"] else "differs",
              *(rs["size"] or (0, 0)), *(rs["size_original"] or (0, 0))))
    for what in ("missing", "differ", "extra"):
        if rs[what]:
            print("  %s: %s" % (what if what != "differ" else "data differs", ", ".join(rs[what]) if a.full else
                                ", ".join(rs[what][:6]) + (" ... (--full)" if len(rs[what]) > 6 else "")))
    if a.full:
        ours = {n: (s, off) for n, s, off in rs["ours"]}
        print("  %-34s %6s %8s   %6s %8s  %s" % ("original's directory order", "size", "offset", "ours", "offset", ""))
        for n, size, off, s, o_, eq in rs["rows"]:
            print("  %-34s %6d %8s   %6s %8s  %s" % (n, size, "+0x%x" % off, s if s is not None else "-",
                                                    "+0x%x" % o_ if o_ is not None else "-",
                                                    "equal" if eq else "missing" if s is None else "data differs"))
        for n, s, off in rs["ours"]:
            if n in rs["extra"]:
                print("  %-34s %6s %8s   %6d %8s  not in the original" % (n, "-", "-", s, "+0x%x" % off))
    rl = r["relocs"]
    print("relocations: %d blocks (original %d), %d with the same entries; %d entries (original %d)" % (
        rl["blocks"], rl["blocks_original"], rl["equal"], rl["entries"], rl["entries_original"]))
    ro = rl.get("order")
    if ro:
        b = ro["blocks"]
        print("relocation order: %d blocks equal as sequences, %d hold the same entries in another order, %d other entries"
              "%s; what the original's order says, per module (`ssm image --relocs [MODULE]`):" % (
                  b.get("equal", 0), b.get("order", 0), b.get("entries", 0),
                  " (modules off their original address: the open functions' sizes hide those blocks)"
                  if b.get("entries") else ""))
        ls = ro["all_lines"] if a.full else ro["lines"]
        for line in ls if a.full else ls[:24]:
            print(line)
        if not a.full and len(ls) > 24:
            print("  ... %d more (--full)" % (len(ls) - 24))
    m = r["modules"]
    if m is None:
        print("modules: no map next to the PE")
    else:
        if not r.get("tokens"):
            print("modules: no %s next to the PE: staged objects are not named" % link.TOKENS)
        for seg in ("_TEXT", "_DATA", "_BSS"):
            x = m[seg]
            print("%s: %d modules, %d with an original address, %d at it; %d order inversions; net %+d bytes; "
                  "%d differ in size%s" % (
                      seg, x["modules"], x["placed"], x["at_address"], x["inversions"], x["net"], x["differ"],
                      "; %d bases set aside, %d of %d placed modules fit our bytes at their start" % (
                          len(x["flagged"]), x["fits"], x["evidence"]) if "flagged" in x else ""))
            if x["first_part"]:
                k, ov, gv = x["first_part"]
                print("  layouts part at %s: +0x%x into the segment, original +0x%x (%+d)" % (k, ov, gv, ov - gv))
            n = len(x["sizes"]) if a.full else min(20, len(x["sizes"]))
            for d, k, og, between in x["sizes"][:n]:
                h = x["hints"].get(k)
                print("  %+8d  %s (original 0x%08x)%s%s" % (d, k, og, "  [no address between: %s]" % ", ".join(between[:4])
                                                           if between else "", "\n              " + h if h and a.full else ""))
            if len(x["sizes"]) > n:
                print("  ... %d more (--full)" % (len(x["sizes"]) - n))
            for k, why_ in x.get("flagged", []) if a.full else x.get("flagged", [])[:6]:
                print("  set aside  %s: %s" % (k, why_))
            if not a.full and len(x.get("flagged", [])) > 6:
                print("  ... %d more set aside (--full)" % (len(x["flagged"]) - 6))
        b = m["bytes"]
        print("bytes of the %d modules at the original's address: %d of %d equal outside relocated operands%s" % (
            b["modules"], b["equal"], b["compared"], ("; %d relocation sites in one image only" % b["reloc_sites_in_one_only"])
            if b["reloc_sites_in_one_only"] else ""))
        if m.get("data_account"):
            for line in data_account_lines(m["data_account"], a.full):
                print(line)
        if r.get("placement"):
            for line in placement_lines(r["placement"], a.full):
                print(line)
            print("  (`ssm image --functions` lists the items with cause and fix)")
    print(summary_line(r))
    print(file_line(r))
    return 0
