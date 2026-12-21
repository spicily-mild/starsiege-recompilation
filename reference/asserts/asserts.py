"""Assert sites of Borland (Phoenix/Darkstar asserts on) and MSVC builds.

Borland debug-ish pattern (checked on texTable.exe 0x40186f):
    push msg ; push line ; push file ; push type ; push offset Assert ; call Assert::process
MSVC: same argument order, any of push imm32 / push imm8; msg may be `push eax` (avar()).
Every `push imm32` whose target is a path string is a candidate file push; we look back for the
line push (68 imm32 / 6a imm8) right before it and the msg push before that, and forward for the
type push.  Also records file pushes in other shapes (e.g. MSVC _CrtDbgReport / _assert) with
any string pushes nearby, so expressions of `assert()` are captured.

usage: python3 -I asserts.py OUT.tsv EXE...
"""
import re, struct, sys, os

def load(path):
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt = struct.unpack_from("<H", d, pe + 20)[0]
    base = struct.unpack_from("<I", d, pe + 24 + 28)[0]
    secs = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = d[o:o + 8].rstrip(b"\0").decode("latin-1")
        vs, va, rs, ro = struct.unpack_from("<IIII", d, o + 8)
        ch = struct.unpack_from("<I", d, o + 36)[0]
        secs.append((name, base + va, vs, ro, rs, ch))
    return d, base, secs

def main():
    out = sys.argv[1]
    rows = []
    for exe in sys.argv[2:]:
        d, base, secs = load(exe)
        def off(va):
            for n, a, vs, ro, rs, ch in secs:
                if a <= va < a + min(rs, max(vs, rs)):
                    return ro + va - a
        def cstr(va):
            o = off(va)
            if o is None: return None
            e = d.find(b"\0", o, o + 600)
            if e < 0: return None
            s = d[o:e]
            if len(s) < 2 or not all(32 <= c < 127 or c in (9, 10, 13) for c in s): return None
            return s.decode("latin-1")
        is_path = lambda s: s is not None and re.search(r"\.(cpp|h|c|hpp|cc|asm|inl)$", s, re.I) is not None and len(s) < 200
        name = os.path.basename(exe)
        for n, a, vs, ro, rs, ch in secs:
            if not (ch & 0x20000000): continue          # executable
            t = d[ro:ro + rs]
            for m in re.finditer(rb"\x68(....)", t, re.S):
                k = m.start()
                v = struct.unpack_from("<I", t, k + 1)[0]
                f = cstr(v)
                if not is_path(f): continue
                line = ""; msg = ""; typ = ""; kind = ""
                # line push before
                j = k
                if j >= 5 and t[j - 5] == 0x68:
                    line = str(struct.unpack_from("<I", t, j - 4)[0]); j -= 5
                elif j >= 2 and t[j - 2] == 0x6a:
                    line = str(t[j - 1]); j -= 2
                else:
                    kind = "noline"
                if line:
                    if j >= 5 and t[j - 5] == 0x68:
                        mv = struct.unpack_from("<I", t, j - 4)[0]
                        msg = cstr(mv) or ("?0x%x" % mv)
                    elif j >= 1 and 0x50 <= t[j - 1] <= 0x57:
                        msg = "<reg: computed>"
                        for b in range(j - 6, max(0, j - 60), -1):     # avar( fmt, ... ): the format push nearest before
                            if t[b] == 0x68:
                                s2 = cstr(struct.unpack_from("<I", t, b + 1)[0])
                                if s2 and not is_path(s2):
                                    msg = "avar:" + s2; break
                    else:
                        msg = "<other: %s>" % t[max(0, j - 6):j].hex()
                    # type push after file
                    q = k + 5
                    if t[q] == 0x6a: typ = str(t[q + 1])
                    elif t[q] == 0x68: typ = str(struct.unpack_from("<I", t, q + 1)[0])
                if kind == "noline":
                    # MSVC _assert(expr, file, line): push line ; push file ; push expr   (cdecl right to left: line pushed first)
                    q = k + 5
                    if t[q] == 0x68:
                        ev = struct.unpack_from("<I", t, q + 1)[0]
                        e = cstr(ev)
                        if e: msg = e; kind = "after"
                    if k >= 2 and t[k - 2] == 0x6a: line = str(t[k - 1])
                rows.append((name, "0x%08x" % (a + k), f, line, typ, kind, msg))
    with open(out, "w") as fo:
        fo.write("binary\tva\tfile\tline\ttype\tshape\tmessage\n")
        for r in rows:
            fo.write("\t".join(x.replace("\t", " ").replace("\n", "\\n") for x in r) + "\n")
    print(len(rows), "rows")

main()
