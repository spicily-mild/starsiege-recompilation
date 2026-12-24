#!/usr/bin/env python3
"""Direct3D 5 for Starsiege 1.004: compile it, put it into a copy of Starsiege_4GB.exe, and show what changed.

    python3 d3d5/d3d5.py compile  --bcc "C:/BC5/BIN/bcc32.exe" --obj OBJDIR
    python3 d3d5/d3d5.py link     --base Starsiege_4GB.exe --obj OBJDIR --out Starsiege_4GB_D3D5.exe
    python3 d3d5/d3d5.py compare  --base Starsiege_4GB.exe --exe Starsiege_4GB_D3D5.exe [--bytes]
    python3 d3d5/d3d5.py selftest --base Starsiege_4GB.exe --obj OBJDIR

Python 3 and nothing else; every path is an argument. `link` never writes to the exe it reads.
This file holds no code of the game: what it compares or replaces is read from your own exe, which must be the
Starsiege_4GB.exe with the size and sha256 below. Every other exe is refused.

link: a small linker for Borland's objects (read with this tree's own reader, ssm/omf.py). The nine gD3D*.obj and gdmanag.obj
are put into a new section `.d3d5` after the last one. What they call in the game is called at its address in the exe
(builds/1004/state/symbols.tsv, the address table of the byte-equal 1.004 build). No game code moves. The game reaches the new
section by the places in HOOKS below:
  * GetDeviceManager, FreeDeviceManager, GFXDeviceManager::enumerateDevices and ::allocateDevice each start with a jump to the
    new copy (gdmanag.cpp with the Direct3D lines). The new copy uses the game's own variables. GetDeviceManager goes by a stub
    that runs the two static constructors of the Direct3D files once: the start-up code of the exe does not know them.
  * OptionsDelegate::populateDisplayModeLists: two numbers, 2 and 3, change places, so that the device ids 0, 1 and 2
    (Software, Glide, Direct3D) go to the full-screen list. This is `case GFX_D3D_DEVICE:` of dlgOptions.cpp.
  * LensFlare::render: a jump to a stub where the smaller side of the picture is stored. On a Direct3D picture wider than 4:3
    it stores 0.75 x the width, so the flare reaches as far as on a 4:3 picture, and keeps it round. For every other renderer
    and shape it stores what the game stores.
The exe always loads at its own base address, so the new section has no relocations. The two relocation entries that lie under
a jump are switched off.

selftest: lays out five modules of the game from their objects at their address in the exe, with the same code that `link`
uses, and compares them with the exe. 0 bytes may differ. (compile --selftest makes their objects.)
"""
import argparse
import hashlib
import json
import os
import shlex
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
from ssm import omf                                                                     # noqa: E402

BASE_SIZE = 3615232
BASE_SHA256 = "e1bf97e4e6d2a7645b81f6d634e921d2c3e94a9c3f72101f5622fa5424c26288"        # Starsiege_4GB.exe
RELEASES = {"e13d3f88bfa4b281601e5632e2f933c0259eff8a71a3a4d6c540de45bc9b463a": "release 1",      # Starsiege_4GB_D3D5.exe; release 2 was never given out
            "1f2620e872d2d576b40d56375121b7c6446a1366bf2a286b133f3dff69828849": "release 3"}
RELEASE_SHA256 = "1f2620e872d2d576b40d56375121b7c6446a1366bf2a286b133f3dff69828849"     # what this source makes: release 3

MODULES = ["gD3DDev", "gD3DFn", "gD3DHCache", "gD3DPQueue", "gD3DSfc", "gD3DSfc2", "gD3DTxCache", "gD3DTxMng", "gD3DTxTrans",
           "gdmanag"]
SELFTEST = ["gOGLDev", "gsdevice", "g_surfac", "gOGLSfc", "g_ddraw"]
DEFINE = "-DSTARSIEGE_D3D5"                 # the changed lines of the game's own files are compiled only with it

GDM_DATA = 0x7296EC                         # gdmanag.cpp's variables in the exe: manager, referenceCount
GDM_BSS = 0x78D5D4                          # its device list
OPT_SUB1, OPT_SUB2 = 0x53E5B1, 0x53E5B6     # populateDisplayModeLists: the two numbers
FLARE, FLARE_BACK = 0x6B41CC, 0x6B41D2      # LensFlare::render: scrSize = min(width, height)
JUMPS = ["@GetDeviceManager$qqrp6HWND__", "@FreeDeviceManager$qqrv",
         "@GFXDeviceManager@enumerateDevices$qqrrlrp19GFXDeviceDescriptor",
         "@GFXDeviceManager@allocateDevice$qqrllp6HWND__t3"]
HOOKS = [                                   # the changed places of .text: (address, bytes, what)
    (0x53E5B1, 1, "OptionsDelegate::populateDisplayModeLists: lists Direct3D"),
    (0x53E5B6, 1, "OptionsDelegate::populateDisplayModeLists: the same"),
    (0x645394, 5, "GetDeviceManager: jump to .d3d5"),
    (0x6453BC, 5, "FreeDeviceManager: jump to .d3d5"),
    (0x6453D0, 5, "GFXDeviceManager::enumerateDevices: jump to .d3d5"),
    (0x64542C, 5, "GFXDeviceManager::allocateDevice: jump to .d3d5"),
    (0x6B41CC, 6, "LensFlare::render: jump to .d3d5"),
]
STUB = 0x80                                 # room for the stubs at the start of the section


def read_base(path):
    data = open(path, "rb").read()
    got = hashlib.sha256(data).hexdigest()
    if got != BASE_SHA256:
        sys.exit("refused: %s\n  %d bytes, sha256 %s\n  This is made for Starsiege_4GB.exe of the SSPDEV 26-29 install only:\n"
                 "  %d bytes, sha256 %s" % (path, len(data), got, BASE_SIZE, BASE_SHA256))
    return data


def load_syms():
    syms = {}
    for line in open(os.path.join(ROOT, "builds", "1004", "state", "symbols.tsv")):
        p = line.rstrip("\n").split("\t")
        if len(p) >= 2:
            syms.setdefault(p[1], int(p[0], 16))
    return syms


class PE:
    def __init__(self, data):
        self.b = bytearray(data)
        self.pe = struct.unpack_from("<I", self.b, 0x3C)[0]
        self.op = self.pe + 24
        self.ns = struct.unpack_from("<H", self.b, self.pe + 6)[0]
        self.st = self.op + struct.unpack_from("<H", self.b, self.pe + 20)[0]
        self.base = struct.unpack_from("<I", self.b, self.op + 28)[0]
        self.secs = []                      # (name, virtual size, rva, raw size, file offset)
        for i in range(self.ns):
            n, vs, va, rs, rp = struct.unpack_from("<8sIIII", self.b, self.st + 40 * i)
            self.secs.append((n.rstrip(b"\0").decode(), vs, va, rs, rp))

    def off(self, va):
        rva = va - self.base
        for n, vs, a, rs, rp in self.secs:
            if a <= rva < a + max(vs, rs) and rva - a < rs:
                return rp + rva - a
        raise ValueError(hex(va))

    def where(self, off):
        """(section, address) of a file offset."""
        for n, vs, a, rs, rp in self.secs:
            if rp <= off < rp + rs:
                return n, self.base + a + off - rp
        return "header", off

    def read(self, va, n):
        o = self.off(va)
        return bytes(self.b[o:o + n])

    def write(self, va, data):
        o = self.off(va)
        self.b[o:o + len(data)] = data

    def relocs(self):
        """[(file offset of the entry, address)] of every relocation that is switched on."""
        rva, size = struct.unpack_from("<II", self.b, self.op + 96 + 8 * 5)
        o = o0 = self.off(self.base + rva)
        out = []
        while o < o0 + size:
            page, bs = struct.unpack_from("<II", self.b, o)
            if bs < 8:
                break
            for k in range(8, bs, 2):
                e = struct.unpack_from("<H", self.b, o + k)[0]
                if e >> 12 == 3:
                    out.append((o + k, self.base + page + (e & 0xFFF)))
            o += bs
        return out


def checksum(b, csum_off):
    """The PE checksum."""
    s = 0
    data = bytes(b) + (b"\0" if len(b) & 1 else b"")
    for i in range(0, len(data), 2):
        if i in (csum_off, csum_off + 2):
            continue
        s += struct.unpack_from("<H", data, i)[0]
        s = (s & 0xFFFF) + (s >> 16)
    s = (s & 0xFFFF) + (s >> 16)
    return (s + len(b)) & 0xFFFFFFFF


def fixup(buf, sec_va, s, resolve):
    """Write section s's fixups into buf (the bytes of s, laid out at sec_va)."""
    for off, kind, target, addend in s.fixups:
        t = resolve(target)
        if kind == omf.ABS:
            v = t + addend
        elif kind == omf.REL:
            v = t + addend - (sec_va + off + 4)
        else:
            raise ValueError("fixup kind %s in %s" % (kind, s.name))
        struct.pack_into("<I", buf, off, v & 0xFFFFFFFF)


# ---------------------------------------------------------------------------------------------------------------- compile
def compile_(args):
    """bcc32 with the flags and include folders of ssm.json (build 1004) and -DSTARSIEGE_D3D5."""
    conf = json.load(open(os.path.join(ROOT, "ssm.json")))
    lib = os.path.join(ROOT, conf["src"], "engine", "Dgfx")         # bcc32 runs in the library's folder, as for the game
    flags = conf["flags"].split() + conf["builds"]["1004"]["flags+"].split()
    inc = ["-I" + os.path.relpath(os.path.join(ROOT, conf["src"], d), lib).replace(os.sep, "\\") for d in conf["include"]]
    bcc = [args.bcc] if os.path.exists(args.bcc) else shlex.split(args.bcc, posix=os.name != "nt")
    os.makedirs(args.obj, exist_ok=True)
    out = os.path.relpath(os.path.abspath(args.obj), lib).replace(os.sep, "\\")
    for m in MODULES + (SELFTEST if args.selftest else []):
        define = [DEFINE] if m in MODULES else []
        obj = os.path.join(args.obj, m + ".obj")
        if os.path.exists(obj):
            os.remove(obj)
        r = subprocess.run(bcc + ["-c"] + flags + define + inc + ["-Icode", "-n" + out, "-y", "code\\%s.cpp" % m],
                           cwd=lib, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
        if r.returncode or not os.path.exists(obj):
            sys.exit("%s does not compile:\n%s" % (m, (r.stdout + r.stderr)[-3000:]))
        print("compiled %s.cpp" % m)


# ------------------------------------------------------------------------------------------------------------------- link
def link(args):
    pe = PE(read_base(args.base))
    syms = load_syms()
    objs = [o for m in MODULES for o in omf.load(os.path.join(args.obj, m + ".obj"))]
    size0 = len(pe.b)
    new_rva = (max(a + vs for n, vs, a, rs, rp in pe.secs) + 0xFFF) & ~0xFFF
    new_va = pe.base + new_rva
    assert max(rp + rs for n, vs, a, rs, rp in pe.secs) == size0

    # which sections come in: templates and inline functions that the exe has already are not taken a second time
    ours, first, alias, inits, lay = {}, {}, {}, [], []
    for o in objs:
        gdm = o.label.lower().startswith("gdmanag")
        for s in o.sections:
            if s.virtual:
                if s.name in syms:
                    alias[id(s)] = syms[s.name]
                elif s.name in first:
                    alias[id(s)] = first[s.name]
                else:
                    first[s.name] = s
                    lay.append(s)
            elif gdm and s.name == "_DATA":
                alias[id(s)] = GDM_DATA
            elif gdm and s.name == "_BSS":
                alias[id(s)] = GDM_BSS
            elif s.name in ("_INIT_", "_EXIT_"):
                if s.name == "_INIT_" and not gdm:
                    inits.append(s)
            elif s.size or s.data:
                lay.append(s)
        for n, (s, off) in o.publics.items():
            if not s.virtual:
                ours.setdefault(n, (s, off))

    lay.sort(key=lambda s: {"CODE": 0, "DATA": 1, "BSS": 2}.get(s.cls, 1))
    place, pos = {}, STUB
    for s in lay:
        al = max(4, s.align)
        pos = (pos + al - 1) & ~(al - 1)
        place[id(s)] = new_va + pos
        pos += s.size
    raw_end = max(place[id(s)] - new_va + s.size for s in lay if s.cls != "BSS")
    flag_va = new_va + ((pos + 3) & ~3)                             # 0 until the static constructors have run
    vsize = flag_va - new_va + 4

    def addr(s):
        a = alias.get(id(s))
        return place[id(s)] if a is None else a if isinstance(a, int) else addr(a)

    used = {}

    def resolve(t):
        if not isinstance(t, str):
            return addr(t)
        if t in ours:
            return addr(ours[t][0]) + ours[t][1]
        if t in first:
            return addr(first[t])
        if t not in syms:
            sys.exit("not found in the game: " + t)
        used[t] = syms[t]
        return syms[t]

    img = bytearray(vsize)
    for s in lay:
        if s.cls != "BSS":
            buf = bytearray(s.data) + bytes(s.size - len(s.data))
            fixup(buf, addr(s), s, resolve)
            img[addr(s) - new_va:addr(s) - new_va + len(buf)] = buf

    def rel(after, to):
        return struct.pack("<i", to - after)

    def vtable(ctor):
        """The address that a constructor stores as its object's vtable (mov dword [ebx], imm32)."""
        o = resolve(ctor) - new_va
        v = [struct.unpack_from("<I", img, o + i + 2)[0] for i in range(0x1A) if img[o + i:o + i + 2] == b"\xC7\x03"]
        assert len(v) == 1 and new_va <= v[0] < new_va + vsize
        return v[0]

    # stub 1, GetDeviceManager: the static constructors once, then the new GetDeviceManager
    st = bytearray(b"\x80\x3D" + struct.pack("<I", flag_va) + b"\x00")                  # cmp byte [flag], 0
    fns = [resolve(t) + a for s in inits for off, kind, t, a in s.fixups]
    st += b"\x75" + bytes([7 + 3 + 5 * len(fns) + 3])                                   # jne done
    st += b"\xC6\x05" + struct.pack("<I", flag_va) + b"\x01" + b"\x50\x52\x51"          # mov byte [flag], 1; push eax, edx, ecx
    for f in fns:
        st += b"\xE8" + rel(new_va + len(st) + 5, f)                                    # call the constructor
    st += b"\x59\x5A\x58"                                                               # pop ecx, edx, eax
    st += b"\xE9" + rel(new_va + len(st) + 5, resolve(JUMPS[0]))                        # done: jmp GetDeviceManager
    st += b"\xCC" * (-len(st) % 16)

    # stub 2, LensFlare::render: [edx] = min(width, height), [esp+8] = the surface, [esp+18h] = width, [esp+1Ch] = height,
    # [esp+28h], [esp+2Ch] = the picture's width and height scale, [esp+38h] = scrSize
    fl = new_va + len(st)
    fs = bytes.fromhex("8B0A 8B542408 813A") + struct.pack("<I", vtable("@Direct3D@Surface@$bctr$qqrl"))
    #    mov ecx,[edx]; mov edx,[esp+8]; cmp dword [edx], the vtable of Direct3D::Surface
    fs += bytes.fromhex("7527 D9442418 D80D") + struct.pack("<I", fl + 62)              # jne store; fld width; fmul 0.75
    fs += bytes.fromhex("D95C2438 D9442438 D85C241C DFE09E 760C")                       # not above the height: store
    fs += bytes.fromhex("8B4C242C 894C2428 8B4C2438 894C2438")                          # width scale = height scale; store:
    fs += b"\xE9" + rel(fl + len(fs) + 5, FLARE_BACK)                                   #   scrSize = ecx; jmp back
    assert len(fs) == 62
    st += fs + struct.pack("<f", 0.75)
    assert len(st) <= STUB
    img[:len(st)] = st

    # the changed places
    changes = [(syms[n], b"\xE9" + rel(syms[n] + 5, new_va if n == JUMPS[0] else resolve(n))) for n in JUMPS]
    n1, n2 = pe.read(OPT_SUB1, 1), pe.read(OPT_SUB2, 1)
    changes += [(OPT_SUB1, n2), (OPT_SUB2, n1), (FLARE, b"\xE9" + rel(FLARE + 5, fl) + b"\x90")]
    assert sorted((va, len(b)) for va, b in changes) == [h[:2] for h in HOOKS]
    changed = set()
    for va, new in changes:
        pe.write(va, new)
        changed.update(range(va, va + len(new)))
    for eo, va in pe.relocs():
        if changed & set(range(va, va + 4)):
            struct.pack_into("<H", pe.b, eo, struct.unpack_from("<H", pe.b, eo)[0] & 0x0FFF)        # type 0: skipped

    # the new section and the header
    al = struct.unpack_from("<I", pe.b, pe.op + 36)[0]
    rsize = (raw_end + al - 1) & ~(al - 1)
    ho = pe.st + 40 * pe.ns
    assert ho + 40 <= pe.secs[0][4] and not any(pe.b[ho:ho + 40])
    struct.pack_into("<8sIIIIIIHHI", pe.b, ho, b".d3d5", vsize, new_rva, rsize, size0, 0, 0, 0, 0, 0xE0000060)
    struct.pack_into("<H", pe.b, pe.pe + 6, pe.ns + 1)                                              # number of sections
    struct.pack_into("<I", pe.b, pe.op + 56, (new_rva + vsize + 0xFFF) & ~0xFFF)                    # size of the image
    if ho + 40 > struct.unpack_from("<I", pe.b, pe.op + 60)[0]:
        struct.pack_into("<I", pe.b, pe.op + 60, (ho + 40 + al - 1) & ~(al - 1))                    # size of the headers
    pe.b += bytes(img[:raw_end]) + bytes(rsize - raw_end)
    struct.pack_into("<I", pe.b, pe.op + 64, checksum(pe.b, pe.op + 64))
    if os.path.exists(args.out) and os.path.samefile(args.out, args.base):
        sys.exit("--out is the exe that is read: choose another name")
    open(args.out, "wb").write(pe.b)

    got = hashlib.sha256(pe.b).hexdigest()
    print("section .d3d5 at %08x: %d bytes in the file, %d in memory" % (new_va, rsize, vsize))
    print("%s: %d bytes\nsha256 %s" % (args.out, len(pe.b), got))
    print("this is release 3, byte for byte" if got == RELEASE_SHA256 else "NOT release 3 (%s)" % RELEASE_SHA256)
    if args.calls:
        print("what the new section uses of the game (%d names):" % len(used))
        for n in sorted(used, key=lambda n: (used[n], n)):
            print("  %08x %s" % (used[n], n))


# ---------------------------------------------------------------------------------------------------------------- compare
def compare(args):
    """Every changed place of the exe; each must be one of those that README.md lists."""
    a, b = PE(read_base(args.base)), PE(open(args.exe, "rb").read())
    print("%s\n  sha256 %s%s" % (args.exe, hashlib.sha256(b.b).hexdigest(),
                                 "  (%s)" % RELEASES[hashlib.sha256(b.b).hexdigest()] if hashlib.sha256(b.b).hexdigest() in RELEASES else ""))
    if len(b.b) < len(a.b):
        sys.exit("shorter than Starsiege_4GB.exe")
    ho = a.st + 40 * a.ns
    places = [(a.pe + 6, 2, "header: number of sections"), (a.op + 56, 4, "header: size of the image"),
              (a.op + 60, 4, "header: size of the headers"), (a.op + 64, 4, "header: checksum"),
              (ho, 40, "header: the entry of the section .d3d5")]
    places += [(a.off(va), n, what) for va, n, what in HOOKS]
    under = [h for h in HOOKS if h[1] >= 5]
    for eo, va in a.relocs():
        for hva, n, what in under:
            if hva - 4 < va < hva + n:
                places.append((eo + 1, 1, "relocation entry under the jump at %06x, switched off" % hva))
    left = {i for i in range(len(a.b)) if a.b[i] != b.b[i]}
    total = len(left)
    print("changed bytes in the part of the file that is Starsiege_4GB.exe: %d of %d" % (total, len(a.b)))
    for o, n, what in sorted(places):
        d = [i for i in range(o, o + n) if i in left]
        left -= set(d)
        sec, va = a.where(o)
        more = "   %s -> %s" % (a.b[o:o + n].hex(" "), b.b[o:o + n].hex(" ")) if args.bytes and n < 40 else ""
        print("  %-7s %06x  %2d changed  %s%s" % (sec, va, len(d), what, more))
    for i in sorted(left):
        print("  NOT EXPECTED: %s %06x" % a.where(i))
    print("changed bytes at any other place: %d" % len(left))
    same = all(a.b[a.op + 96 + 8 * k:a.op + 104 + 8 * k] == b.b[a.op + 96 + 8 * k:a.op + 104 + 8 * k] for k in range(16))
    print("table of imported DLLs and functions: %s" % ("the same" if same and not left else "CHANGED"))
    print("added at the end: %d bytes, the section %s" % (len(b.b) - len(a.b), ", ".join(s[0] for s in b.secs[a.ns:])))
    sys.exit(1 if left or not same or [s[0] for s in b.secs[a.ns:]] != [".d3d5"] else 0)


# --------------------------------------------------------------------------------------------------------------- selftest
def selftest(args):
    """Modules of the game, laid out by fixup() at their address, against the exe."""
    pe, syms, bad = PE(read_base(args.base)), load_syms(), 0
    for m in SELFTEST:
        for o in omf.load(os.path.join(args.obj, m + ".obj")):
            at = {id(s): syms[n] - off for n, (s, off) in o.publics.items() if n in syms}
            s = [s for s in o.sections if s.name == "_TEXT" and not s.virtual][0]
            base = at[id(s)]
            # the module's own unnamed data has no name to look up: those four bytes are left out and counted
            skip = {i for off, k, t, a in s.fixups if not isinstance(t, str) and id(t) not in at for i in range(off, off + 4)}
            buf = bytearray(s.data)
            fixup(buf, base, s, lambda t: syms[t] if isinstance(t, str) else at.get(id(t), 0))
            d = sum(1 for i, (x, y) in enumerate(zip(buf, pe.read(base, len(buf)))) if x != y and i not in skip)
            bad += d
            print("%-9s %5d bytes at %08x: %d differ (%d left out)" % (m, len(buf), base, d, len(skip)))
    print("selftest: %d bytes differ" % bad)
    sys.exit(1 if bad else 0)


def main():
    ap = argparse.ArgumentParser(description="Direct3D 5 for Starsiege 1.004; see d3d5/README.md")
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("compile", help="compile the ten source files with Borland C++ 5.02")
    p.add_argument("--bcc", required=True, help="bcc32.exe, or the command that starts it")
    p.add_argument("--obj", required=True, help="folder for the objects")
    p.add_argument("--selftest", action="store_true", help="also the five modules of the selftest")
    p = sub.add_parser("link", help="add the objects to a copy of Starsiege_4GB.exe")
    p.add_argument("--base", required=True, help="your Starsiege_4GB.exe (only read)")
    p.add_argument("--obj", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--calls", action="store_true", help="list every function and variable of the game that the new section uses")
    p = sub.add_parser("compare", help="print every changed place")
    p.add_argument("--base", required=True)
    p.add_argument("--exe", required=True)
    p.add_argument("--bytes", action="store_true", help="show the bytes too")
    p = sub.add_parser("selftest", help="check the linker against the game's own modules")
    p.add_argument("--base", required=True)
    p.add_argument("--obj", required=True)
    a = ap.parse_args()
    {"compile": compile_, "link": link, "compare": compare, "selftest": selftest}[a.cmd](a)


if __name__ == "__main__":
    main()
