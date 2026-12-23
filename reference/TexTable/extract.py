"""Extract what Dynamix's TexTable.exe (1999-05-06, Borland C++ 5.02, asserts compiled in) says about
the engine's source: every assert with its message, the source file and line it stood on, and the
address of the code that raises it.

    python3 reference/TexTable/extract.py <game>/TexTable.exe reference/TexTable

Writes asserts.tsv (code VA, file, line, message), sources.txt (source paths named in the image) and
strings.txt (every other printable string of 6 characters or more)."""
import re, struct, sys, os

exe, out = sys.argv[1], sys.argv[2]
d = open(exe, "rb").read()
pe = struct.unpack_from("<I", d, 0x3c)[0]
nsec = struct.unpack_from("<H", d, pe + 6)[0]
opt = struct.unpack_from("<H", d, pe + 20)[0]
base = struct.unpack_from("<I", d, pe + 24 + 28)[0]
secs = []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    name = d[o:o + 8].rstrip(b"\0").decode()
    vs, va, rs, ro = struct.unpack_from("<IIII", d, o + 8)
    secs.append((name, base + va, max(vs, rs), ro, rs))
def off(va):
    for n, a, s, ro, rs in secs:
        if a <= va < a + rs:
            return ro + va - a
def va_of(o):
    for n, a, s, ro, rs in secs:
        if ro <= o < ro + rs:
            return a + o - ro
def cstr(va):
    o = off(va)
    if o is None:
        return None
    e = d.find(b"\0", o)
    s = d[o:e]
    return s.decode("latin-1") if 3 < len(s) < 300 and all(32 <= c < 127 for c in s) else None

tname, ta, ts, tro, trs = secs[0]
text = d[tro:tro + trs]
strs = {}
for m in re.finditer(rb"[ -~]{6,}\0", d):
    v = va_of(m.start())
    if v is not None:
        strs[v] = m.group(0)[:-1].decode("latin-1")
is_path = lambda s: re.search(r"\.(cpp|h|c|asm)$", s, re.I) is not None
is_msg = lambda s: re.match(r"^[A-Za-z_~<>:0-9]+(::[A-Za-z_~<>0-9 =+\-\[\]()*!]+)+:\s", s) is not None

rows = []
for m in re.finditer(rb"[\xb8-\xbf\x68]....", text, re.S):          # mov r32,imm32 / push imm32
    v = struct.unpack_from("<I", text, m.start() + 1)[0]
    s = strs.get(v)
    if not s or not is_msg(s):
        continue
    at = m.start()
    lo, hi = max(0, at - 28), min(len(text), at + 28)
    fil, line = "", ""
    for k in range(lo, hi - 4):
        b = text[k]
        if b in range(0xb8, 0xc0) or b == 0x68:
            w = struct.unpack_from("<I", text, k + 1)[0]
            t = strs.get(w)
            if t and is_path(t):
                fil = t
            elif 0 < w < 20000 and k != at and not line:
                line = str(w)
    rows.append((ta + at, fil, line, s))
rows.sort()
os.makedirs(out, exist_ok=True)
with open(os.path.join(out, "asserts.tsv"), "w") as f:
    f.write("code_va\tfile\tline\tmessage\n")
    for a, fil, line, s in rows:
        f.write("0x%08x\t%s\t%s\t%s\n" % (a, fil, line, s))
paths = sorted({s for s in strs.values() if is_path(s)}, key=str.lower)
open(os.path.join(out, "sources.txt"), "w").write("\n".join(paths) + "\n")
rest = sorted({s for s in strs.values() if not is_path(s) and not is_msg(s)})
open(os.path.join(out, "strings.txt"), "w").write("\n".join(rest) + "\n")
print("%d assert sites (%d with a file, %d with a line), %d distinct messages, %d source paths, %d other strings"
      % (len(rows), sum(1 for r in rows if r[1]), sum(1 for r in rows if r[2]), len({r[3] for r in rows}), len(paths), len(rest)))
