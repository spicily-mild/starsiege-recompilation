#!/usr/bin/env python3
"""omf2coff.py - convert Borland/TASM OMF-386 objects (or OMF library members) to COFF i386 objects
that lld (MinGW flavour, i686-w64-mingw32) links.  Self-contained, stdlib only.

Usage
  omf2coff.py IN.obj -o OUT.o                    one object
  omf2coff.py LIB.lib:member -o OUT.o            one library member (THEADR name, path and extension
                                                 ignored, case-insensitive: rbml.lib:m_matf)
  omf2coff.py LIB.lib --all -d OUTDIR            every member of a library, OUTDIR/<member>.o
  omf2coff.py IN --dump                          print segments, groups, publics, externals, fixups
  options: --writable-code   mark the code sections writable (self-modifying code; see port/notes/OMF2COFF.md)
           --code-name NAME  COFF section name for CODE segments (default .text)

What it keeps
  * every segment as one COFF section, in SEGDEF order: CODE -> .text, DATA/CONST/other -> .data,
    BSS/STACK -> .bss (uninitialised); alignment from SEGDEF's A field (byte 1, word 2, para 16,
    dword 4, page 4096 as Borland's ilink32 reads it);
  * the bytes of LEDATA and LIDATA (iterated data expanded); bytes no record writes are zero (ilink32
    leaves them as its buffer held them; TASM's `dd ?`);
  * FIXUPP (threads included), location type 9/13 (offset32) only:
      M=1 segment-relative -> IMAGE_REL_I386_DIR32, M=0 self-relative -> IMAGE_REL_I386_REL32.
    The frame (FLAT group, segment, target, location) is ignored as a flat Win32 linker does; the
    frames seen are counted in --dump.  The addend is the fixup's displacement plus the value stored
    at the site (Borland/TASM emit P=1, displacement 0, value stored at the site), written back into
    the site as COFF's implicit addend.  A segment target becomes the section symbol of that
    segment; an external target the external symbol; a group target is refused.
  * PUBDEF -> external symbols, LPUBDEF -> static symbols, EXTDEF -> undefined externals, LEXTDEF ->
    the module's own LPUBDEF of that name, COMDEF (near/far) -> COFF communal (undefined, value =
    size).  Names are copied unchanged (TASM's cdecl names already carry the leading underscore that
    MinGW's i386 C names have), except Borland register-convention names `@name`, which become
    `_name` (see coff_name; --keep-names turns that off).
What it refuses (error): 16-bit location types, fixups inside LIDATA, group targets, Borland's
virtual-segment flavour of record 0xB0 (bcc32 objects; TASM objects do not use it), COMDAT.
Debug records (COMENT, LINNUM, $$ segments) are dropped.

Gate (port/test_omf2coff.py): the 24 assembly objects of builds/1004/link.order, checked with
llvm-readobj/llvm-objdump against ssm's own OMF reader, and a console exe that calls the math.
"""
import argparse
import os
import struct
import sys

# ----------------------------------------------------------------------------------------- OMF reader

_ALIGN = {0: 1, 1: 1, 2: 2, 3: 16, 4: 4096, 5: 4, 6: 4096}


class OmfError(Exception):
    pass


class Segment:
    def __init__(self, name, cls, size, align, use32):
        self.name, self.cls, self.size, self.align, self.use32 = name, cls, size, align, use32
        self.data = bytearray(size)
        self.fixups = []        # (site, kind 'dir32'|'rel32', target, addend, frame); target ('seg', Segment) | ('ext', idx)

    @property
    def kind(self):
        c = (self.cls or "").upper()
        if c == "CODE" or c.endswith("CODE"):
            return "code"
        if c in ("BSS", "STACK"):
            return "bss"
        return "data"


class Module:
    def __init__(self, name):
        self.name = name
        self.segs = []          # Segment, SEGDEF order
        self.groups = []        # (name, [Segment])
        self.exts = []          # (name, local, comdef size or None)
        self.pubs = []          # (name, Segment or None, offset, local)
        self.frames = {}        # frame description -> count
        self.debug = 0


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
    raise OmfError("bad communal length byte 0x%02x" % v)


def _lidata(b, j, big):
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


def split_modules(data):
    """[(theadr name, module bytes)] of an .obj (one) or a Borland/Microsoft OMF library (0xF0)."""
    if not data:
        return []
    if data[0] != 0xF0:
        return [(_name(data, 3)[0] if data[0] == 0x80 else "?", data)]
    page = struct.unpack_from("<H", data, 1)[0] + 3
    out, i = [], page
    while i < len(data) and data[i] == 0x80:
        s = i
        while True:
            t = data[i]
            ln = struct.unpack_from("<H", data, i + 1)[0]
            i += 3 + ln
            if t in (0x8A, 0x8B):
                break
            if i >= len(data):
                raise OmfError("library member without MODEND")
        out.append((_name(data, s + 3)[0], data[s:i]))
        i = (i + page - 1) // page * page
    return out


def member_base(theadr):
    return theadr.replace("\\", "/").rsplit("/", 1)[-1].rsplit(".", 1)[0]


def _is_debug(s):
    return s.name.startswith("$$") or (s.cls or "").upper().startswith("DEB")


def parse(data, name="?"):
    m = Module(name)
    lnames = [None]
    segs = [None]
    grps = [None]
    exts = [None]               # index -> position in m.exts
    last = None                 # (Segment, offset, is_lidata)
    threads = {}
    i = 0
    while i + 3 <= len(data):
        t = data[i]
        ln = struct.unpack_from("<H", data, i + 1)[0]
        b = data[i + 3:i + 2 + ln]          # without the checksum
        i += 3 + ln
        if t == 0x80:
            m.name = _name(b, 0)[0]
        elif t in (0x96, 0xCA):
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                lnames.append(s)
        elif t in (0x98, 0x99):
            acbp = b[0]; j = 1
            a = acbp >> 5
            if a == 0:
                j += 3
            if t == 0x99:
                size = struct.unpack_from("<I", b, j)[0]; j += 4
            else:
                size = struct.unpack_from("<H", b, j)[0]; j += 2
            if acbp & 2:
                size = 1 << (32 if t == 0x99 else 16)
            ni, j = _index(b, j)
            ci, j = _index(b, j)
            s = Segment(lnames[ni], lnames[ci], size, _ALIGN.get(a, 1), bool(acbp & 1))
            segs.append(s)
            m.segs.append(s)
        elif t == 0x9A:
            ni, j = _index(b, 0)
            members = []
            while j < len(b):
                if b[j] != 0xFF:
                    raise OmfError("GRPDEF component type 0x%02x" % b[j])
                si, j = _index(b, j + 1)
                members.append(segs[si])
            grps.append((lnames[ni], members))
            m.groups.append((lnames[ni], members))
        elif t in (0x8C, 0xB4):
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                _, j = _index(b, j)
                exts.append(len(m.exts))
                m.exts.append((s, t == 0xB4, None))
        elif t in (0xB0, 0xB8):
            j = 0
            while j < len(b):
                s, j = _name(b, j)
                _, j = _index(b, j)
                dt = b[j]; j += 1
                if dt == 0x61:
                    cnt, j = _comlen(b, j)
                    el, j = _comlen(b, j)
                    size = cnt * el
                elif dt == 0x62:
                    size, j = _comlen(b, j)
                else:
                    raise OmfError("record 0x%02X data type 0x%02x: Borland virtual segment, not TASM COMDEF" % (t, dt))
                exts.append(len(m.exts))
                m.exts.append((s, t == 0xB8, size))
        elif t in (0x90, 0x91, 0xB6, 0xB7):
            _, j = _index(b, 0)
            si, j = _index(b, j)
            if si == 0:
                j += 2
            sec = segs[si] if si else None
            while j < len(b):
                s, j = _name(b, j)
                if t & 1:
                    off = struct.unpack_from("<I", b, j)[0]; j += 4
                else:
                    off = struct.unpack_from("<H", b, j)[0]; j += 2
                _, j = _index(b, j)
                m.pubs.append((s, sec, off, t in (0xB6, 0xB7)))
        elif t in (0xA0, 0xA1, 0xA2, 0xA3):
            si, j = _index(b, 0)
            sec = segs[si]
            if t & 1:
                off = struct.unpack_from("<I", b, j)[0]; j += 4
            else:
                off = struct.unpack_from("<H", b, j)[0]; j += 2
            if t in (0xA0, 0xA1):
                payload = bytes(b[j:])
            else:
                parts = []
                while j < len(b):
                    part, j = _lidata(b, j, t == 0xA3)
                    parts.append(part)
                payload = b"".join(parts)
            end = off + len(payload)
            if end > sec.size:
                raise OmfError("data past the end of segment %s" % sec.name)
            sec.data[off:end] = payload
            last = (sec, off, t in (0xA2, 0xA3))
        elif t in (0x9C, 0x9D):
            j = 0
            while j < len(b):
                first = b[j]
                if not first & 0x80:                         # THREAD subrecord
                    is_frame = bool(first & 0x40)
                    method = (first >> 2) & 7
                    j += 1
                    idx = None
                    if method < 3:
                        idx, j = _index(b, j)
                    elif method == 3:
                        idx = struct.unpack_from("<H", b, j)[0]; j += 2
                    threads[(is_frame, first & 3)] = (method, idx)
                    continue
                locat = (first << 8) | b[j + 1]; j += 2
                segrel = bool(locat & 0x4000)
                loc = (locat >> 10) & 0xF
                roff = locat & 0x3FF
                fixdat = b[j]; j += 1
                if fixdat & 0x80:
                    fmethod, fidx = threads[(True, (fixdat >> 4) & 3)]
                else:
                    fmethod = (fixdat >> 4) & 7
                    fidx = None
                    if fmethod < 3:
                        fidx, j = _index(b, j)
                    elif fmethod == 3:
                        fidx = struct.unpack_from("<H", b, j)[0]; j += 2
                if fixdat & 0x08:
                    tmethod, tidx = threads[(False, fixdat & 3)]
                    tmethod &= 3
                else:
                    tmethod = fixdat & 3
                    tidx, j = _index(b, j)
                disp = 0
                if not fixdat & 0x04:
                    if t == 0x9D:
                        disp = struct.unpack_from("<i", b, j)[0]; j += 4
                    else:
                        disp = struct.unpack_from("<h", b, j)[0]; j += 2
                if last is None:
                    raise OmfError("FIXUPP without data record")
                sec, base, lid = last
                if _is_debug(sec):
                    continue
                if lid:
                    raise OmfError("fixup inside LIDATA (segment %s)" % sec.name)
                if loc not in (9, 13):
                    raise OmfError("location type %d at %s+0x%x (only offset32 handled)" % (loc, sec.name, base + roff))
                if tmethod == 0:
                    target = ("seg", segs[tidx])
                elif tmethod == 2:
                    target = ("ext", exts[tidx])
                else:
                    raise OmfError("target method %d (group/frame number) at %s+0x%x" % (tmethod, sec.name, base + roff))
                fdesc = {0: lambda: "seg " + segs[fidx].name, 1: lambda: "group " + grps[fidx][0],
                         2: lambda: "ext", 4: lambda: "location", 5: lambda: "target"}.get(fmethod, lambda: "method%d" % fmethod)()
                m.frames[fdesc] = m.frames.get(fdesc, 0) + 1
                site = base + roff
                stored = struct.unpack_from("<i", sec.data, site)[0]
                sec.fixups.append((site, "dir32" if segrel else "rel32", target, stored + disp, fdesc))
        elif t == 0x88:
            pass
        elif t in (0x94, 0x95):
            pass
        elif t in (0xC2, 0xC3):
            raise OmfError("COMDAT records are not handled")
        elif t in (0x8A, 0x8B):
            break
    debug = [s for s in m.segs if _is_debug(s)]
    if debug:
        m.debug = len(debug)
        m.segs = [s for s in m.segs if s not in debug]
        for s in m.segs:
            for f in s.fixups:
                if f[2][0] == "seg" and f[2][1] in debug:
                    raise OmfError("code/data fixup into a debug segment")
    for s in m.segs:
        s.fixups.sort(key=lambda f: f[0])
        for a, c in zip(s.fixups, s.fixups[1:]):
            if c[0] < a[0] + 4:
                raise OmfError("overlapping fixups in %s at 0x%x" % (s.name, c[0]))
    return m

# ----------------------------------------------------------------------------------------- COFF writer

SCN_CODE, SCN_IDATA, SCN_UDATA = 0x20, 0x40, 0x80
SCN_X, SCN_R, SCN_W = 0x20000000, 0x40000000, 0x80000000
REL_DIR32, REL_REL32 = 0x0006, 0x0014


def _align_flag(a):
    a = min(max(a, 1), 8192)
    return (a.bit_length()) << 20         # 1 -> 1, 2 -> 2, 4 -> 3, ... (log2 + 1)


def coff_name(name, rename=True):
    """Borland's register-convention (__fastcall) C names are `@name`; clang has no such convention,
    the same registers are clang's regparm(3) (eax, edx, ecx), whose cdecl-style name is `_name`.
    Every `@identifier` (no `$`, so no C++ mangling) is renamed to `_identifier` (RENAMES)."""
    if rename and name.startswith("@") and "$" not in name and name[1:].replace("_", "a").isalnum():
        return "_" + name[1:]
    return name


def to_coff(m, writable_code=False, code_name=".text", rename=True):
    secs = m.segs
    names = {"code": code_name, "data": ".data", "bss": ".bss"}
    strtab = bytearray(b"\0\0\0\0")

    def short(name):
        raw = name.encode("latin1")
        if len(raw) <= 8:
            return raw.ljust(8, b"\0")
        off = len(strtab)
        strtab.extend(raw + b"\0")
        return b"\0\0\0\0" + struct.pack("<I", off)

    # symbols: section symbols (2 entries each), then publics, then externals
    syms = []                   # raw 18-byte entries
    sec_sym = {}
    for k, s in enumerate(secs):
        sec_sym[id(s)] = len(syms)
        syms.append(short(names[s.kind]) + struct.pack("<IhHBB", 0, k + 1, 0, 3, 1))
        nrel = len(s.fixups)
        syms.append(struct.pack("<IHHIHB", s.size, nrel, 0, 0, 0, 0) + b"\0\0\0")
    local_pub = {}
    pub_sym = {}
    pubnames = set()
    for (name, sec, off, local) in m.pubs:
        if sec is None:
            raise OmfError("absolute public %s not handled" % name)
        if local:
            local_pub[name] = len(syms)
        pubnames.add(name)
        pub_sym[name] = len(syms)
        syms.append(short(coff_name(name, rename)) + struct.pack("<IhHBB", off, secs.index(sec) + 1, 0, 3 if local else 2, 0))
    ext_sym = {}
    for k, (name, local, comsize) in enumerate(m.exts):
        if local:
            if name not in local_pub:
                raise OmfError("LEXTDEF %s without LPUBDEF" % name)
            ext_sym[k] = local_pub[name]
            continue
        if name in pubnames and comsize is None:
            # TASM's GLOBAL in a shared include: an EXTDEF of a name the module itself makes public
            # (g_contxt's _gfxPRC); the references go to the public, no undefined symbol is made
            ext_sym[k] = pub_sym[name]
            continue
        ext_sym[k] = len(syms)
        syms.append(short(coff_name(name, rename)) + struct.pack("<IhHBB", comsize or 0, 0, 0, 2, 0))

    hdr_size, sh_size = 20, 40
    pos = hdr_size + sh_size * len(secs)
    shdrs, blobs = [], []
    for k, s in enumerate(secs):
        data = bytearray(s.data)
        rel = bytearray()
        for (site, kind, target, addend, _) in s.fixups:
            struct.pack_into("<i", data, site, addend)
            symi = sec_sym[id(target[1])] if target[0] == "seg" else ext_sym[target[1]]
            rel += struct.pack("<IIH", site, symi, REL_DIR32 if kind == "dir32" else REL_REL32)
        if s.kind == "code":
            flags = SCN_CODE | SCN_X | SCN_R | (SCN_W if writable_code else 0)
        elif s.kind == "bss":
            flags = SCN_UDATA | SCN_R | SCN_W
        else:
            flags = SCN_IDATA | SCN_R | SCN_W
        flags |= _align_flag(s.align)
        if s.kind == "bss":
            if s.fixups or any(s.data):
                raise OmfError("BSS segment %s has data or fixups" % s.name)
            praw, prel = 0, 0
            blob = b""
        else:
            praw = pos if s.size else 0
            blob = bytes(data)
            pos += len(blob)
            prel = pos if rel else 0
            blob += bytes(rel)
            pos += len(rel)
        if len(s.fixups) > 0xFFFF:
            raise OmfError("more than 65535 relocations")
        shdrs.append(short(names[s.kind]) + struct.pack("<IIIIIIHHI", 0, 0, s.size, praw, prel, 0,
                                                         len(s.fixups), 0, flags))
        blobs.append(blob)
    symtab_off = pos
    out = bytearray(struct.pack("<HHIIIHH", 0x14C, len(secs), 0, symtab_off, len(syms), 0, 0))
    for h in shdrs:
        out += h
    for bl in blobs:
        out += bl
    for e in syms:
        assert len(e) == 18
        out += e
    struct.pack_into("<I", strtab, 0, len(strtab))
    out += strtab
    return bytes(out)

# ----------------------------------------------------------------------------------------- CLI


def load_input(spec):
    """'file' or 'file.lib:member' -> [(theadr, bytes)]"""
    path, member = spec, None
    if not os.path.exists(spec) and ":" in spec:
        path, member = spec.rsplit(":", 1)
    with open(path, "rb") as f:
        data = f.read()
    mods = split_modules(data)
    if member is not None:
        want = member_base(member).lower()
        mods = [mm for mm in mods if member_base(mm[0]).lower() == want]
        if not mods:
            raise OmfError("no member %s in %s" % (member, path))
    return mods


def dump(m):
    print("module", m.name, "(%d debug segments dropped)" % m.debug)
    for s in m.segs:
        print("  seg %-10s class %-8s size 0x%05x align %-4d use32=%d fixups %d (dir32 %d, rel32 %d)" % (
            s.name, s.cls, s.size, s.align, s.use32, len(s.fixups),
            sum(f[1] == "dir32" for f in s.fixups), sum(f[1] == "rel32" for f in s.fixups)))
    for g, mem in m.groups:
        print("  group", g, [s.name for s in mem])
    print("  frames", m.frames)
    for (n, sec, off, local) in m.pubs:
        print("  %s %-34s %s+0x%x" % ("lpub" if local else "pub ", n, sec.name if sec else "abs", off))
    for (n, local, com) in m.exts:
        print("  %s %s%s" % ("lext" if local else "ext ", n, "" if com is None else " communal %d" % com))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("input")
    ap.add_argument("-o", "--output")
    ap.add_argument("-d", "--outdir")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--dump", action="store_true")
    ap.add_argument("--writable-code", action="store_true")
    ap.add_argument("--code-name", default=".text")
    ap.add_argument("--keep-names", action="store_true", help="do not rename Borland @fastcall names")
    a = ap.parse_args(argv)
    mods = load_input(a.input)
    if len(mods) > 1 and not (a.all or a.dump):
        raise SystemExit("%d modules: name a member (lib:member) or use --all" % len(mods))
    for theadr, data in mods:
        m = parse(data, theadr)
        if a.dump:
            dump(m)
            continue
        coff = to_coff(m, a.writable_code, a.code_name, not a.keep_names)
        out = a.output if not a.all else os.path.join(a.outdir or ".", member_base(theadr) + ".o")
        if not out:
            raise SystemExit("-o OUT needed")
        with open(out, "wb") as f:
            f.write(coff)
    return 0


if __name__ == "__main__":
    sys.exit(main())
