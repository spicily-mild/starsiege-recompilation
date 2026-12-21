"""The original executable as a flat, VA-addressed image plus its exact set of relocation sites.

The .reloc table is ground truth for which four-byte fields hold absolute addresses, so an operand
never has to be guessed at: a site is an address if and only if the linker recorded it.
"""
import os
import struct

# The import library whose IMPDEF records give each imported entry the name our objects call it by
# (config.Config sets it: BC5/LIB/import32.lib).  Without it an import is named by its entry name.
IMPORT_LIB = None
_IMPDEFS = {}

class Image:
    def __init__(self, path):
        with open(path, "rb") as f:
            raw = f.read()
        pe = struct.unpack_from("<I", raw, 0x3C)[0]
        nsec = struct.unpack_from("<H", raw, pe + 6)[0]
        opt = pe + 24
        optsize = struct.unpack_from("<H", raw, pe + 20)[0]
        self.base = struct.unpack_from("<I", raw, opt + 28)[0]
        self.sections = []
        hi = 0
        for k in range(nsec):
            h = opt + optsize + 40 * k
            name = raw[h:h + 8].rstrip(b"\0").decode()
            vsize, rva, rsize, roff = struct.unpack_from("<IIII", raw, h + 8)
            self.sections.append((name, self.base + rva, vsize, rsize, roff))
            hi = max(hi, rva + max(vsize, rsize))
        self.lo = self.base
        self.hi = self.base + hi
        mem = bytearray(hi)
        for name, va, vsize, rsize, roff in self.sections:
            mem[va - self.base:va - self.base + rsize] = raw[roff:roff + rsize]
        self.mem = bytes(mem)
        sec = {s[0]: s for s in self.sections}
        self.text = (sec[".text"][1], sec[".text"][1] + sec[".text"][2])
        self.import_dir = struct.unpack_from("<I", raw, opt + 96 + 8)[0]   # data directory 1: the imports
        self._thunks = None
        self.data = (sec[".data"][1], sec[".data"][1] + sec[".data"][2])
        # relocation sites: a byte flag per image byte and a prefix count for O(1) range queries
        flag = bytearray(hi)
        _, rva, vsize, rsize, roff = sec[".reloc"]
        j, end = roff, roff + min(vsize, rsize)
        while j + 8 <= end:
            page, size = struct.unpack_from("<II", raw, j)
            if size < 8:
                break
            for k in range(j + 8, j + size, 2):
                e = struct.unpack_from("<H", raw, k)[0]
                if e >> 12 == 3:
                    flag[page + (e & 0xFFF)] = 1
            j += size
        self.reloc = bytes(flag)
        self.nreloc = flag.count(1)

    def off(self, va):
        return va - self.base

    def bytes_at(self, va, n):
        return self.mem[va - self.base:va - self.base + n]

    def u32(self, va):
        return struct.unpack_from("<I", self.mem, va - self.base)[0]

    def i32(self, va):
        return struct.unpack_from("<i", self.mem, va - self.base)[0]

    def relocs_in(self, va, n):
        o = va - self.base
        return self.reloc.count(1, o, o + n)

    def is_reloc(self, va):
        return self.reloc[va - self.base] == 1

    def in_text(self, va):
        return self.text[0] <= va < self.text[1]

    def in_image(self, va):
        return self.lo <= va < self.hi

    def imports(self):
        """{IAT slot va: (DLL, entry name or `#ordinal`)} from the import directory."""
        out = {}
        d = self.import_dir
        while d:
            ilt, _, _, name, first = struct.unpack_from("<IIIII", self.mem, d)
            if not name:
                break
            dll = self.mem[name:self.mem.index(0, name)].decode("latin1")
            k = 0
            while True:
                e = struct.unpack_from("<I", self.mem, (ilt or first) + 4 * k)[0]
                if not e:
                    break
                if e & 0x80000000:
                    entry = "#%d" % (e & 0xFFFF)
                else:
                    entry = self.mem[e + 2:self.mem.index(0, e + 2)].decode("latin1")
                out[self.base + first + 4 * k] = (dll, entry)
                k += 1
            d += 20
        return out

    def import_thunks(self):
        """{thunk va: (DLL, entry, [linker names])}: each `jmp dword ptr [IAT slot]` in .text whose operand is a
        relocation site holding an IAT slot (ilink32 emits one per imported entry).  The linker names are
        those the import library gives the entry (`SearchPathA`; `_wsprintfA` for USER32's wsprintfA), first
        the one equal to the entry, then the entry name itself: the names our objects' calls carry, so both
        sides print alike."""
        if self._thunks is not None:
            return self._thunks
        iat = self.imports()
        names = {}
        if IMPORT_LIB and os.path.exists(IMPORT_LIB):
            if IMPORT_LIB not in _IMPDEFS:
                from .omf import impdefs
                _IMPDEFS[IMPORT_LIB] = impdefs(IMPORT_LIB)
            for internal, (dll, entry) in _IMPDEFS[IMPORT_LIB].items():
                names.setdefault((dll.lower(), entry), []).append(internal)
        out = {}
        lo, hi = self.text
        mem, base = self.mem, self.base
        i = mem.find(b"\xff\x25", lo - base, hi - base)
        while i >= 0:
            slot = struct.unpack_from("<I", mem, i + 2)[0]
            if self.reloc[i + 2] and slot in iat:
                dll, entry = iat[slot]
                known = sorted(names.get((dll.lower(), entry), []), key=lambda n: (n != entry, n))
                if entry not in known and not entry.startswith("#"):
                    known.append(entry)            # an object naming the entry itself (a .asm source's `wsprintfA`)
                out[base + i] = (dll, entry, known)
            i = mem.find(b"\xff\x25", i + 1, hi - base)
        self._thunks = out
        return out

    def thunk_names(self):
        """{linker name: thunk va} for every import thunk (several names may share one thunk)."""
        return {n: va for va, (_, _, ns) in self.import_thunks().items() for n in ns}
