"""`ssm data FILE --why`: each item of a file's _DATA, where it came from, and the original's beside it.

A unit's _DATA is its initialised statics in definition order, then its string pool in order of
first use; the literals at the head of the pool are default arguments of headers, emitted when the
declaration is parsed, so their order is include order.  When ours departs from the original's,
`ssm data FILE` shows where; this says why.

The items are read from our object: every offset something refers to, every variable the debug
records name (statics inside functions too), and the NUL-terminated strings between them.  Their
origins come from the compiler's own preprocessor (cpp32), run on the file exactly as it is
compiled: its output marks every line with the file and line it came from, in the order the compiler
reads them, so it gives the literal's line and, through the file transitions, the chain of
`#include`s that first reached each header.  A string item is paired with the first literal of equal
content after the one its predecessor was paired with (the pool is in textual order of first use);
an unused inline's literal that happens to come first can steal a pairing, so read the origin of a
literal that occurs many times with care.  A named item is paired with its definition."""
import bisect
import os
import re
import shutil
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

from . import asm, bcc, omf, scan as scanmod

_LINE = re.compile(r"^/\* (.+?) (\d+): \*/")
_TOKEN = re.compile(r'(L?)"((?:\\.|[^"\\\n])*)"|\'(?:\\.|[^\'\\\n])*\'')
_ESC = {"n": 10, "t": 9, "r": 13, "a": 7, "b": 8, "f": 12, "v": 11, "\\": 92, '"': 34, "'": 39, "?": 63}
REACH = 256             # bytes either side of where the references put an item in which its copy may sit
SHIFT = 8               # what a change of displacement costs an alignment, in bytes lined up


def _unescape(s):
    """The bytes a C string literal's text stands for."""
    out, i = bytearray(), 0
    while i < len(s):
        c = s[i]
        if c != "\\" or i + 1 >= len(s):
            out += c.encode("latin1", "replace")
            i += 1
            continue
        n = s[i + 1]
        if n in "01234567":
            j = i + 1
            while j < len(s) and j < i + 4 and s[j] in "01234567":
                j += 1
            out.append(int(s[i + 1:j], 8) & 0xFF)
            i = j
        elif n == "x":
            j = i + 2
            while j < len(s) and s[j] in "0123456789abcdefABCDEF":
                j += 1
            out.append(int(s[i + 2:j] or "0", 16) & 0xFF)
            i = j
        else:
            out.append(_ESC.get(n, ord(n) & 0xFF))
            i += 2
    return bytes(out)


class Pre:
    """The preprocessed text: lines as (file, line, text), the literals in order, and for every file
    the chain of includes that first reached it."""

    def __init__(self, path, cwd, main, shown):
        self.lines, self.lits, self.chain = [], [], {}
        host = lambda f: (f[2:].replace("\\", "/") if f[1:2] == ":" else os.path.normpath(os.path.join(cwd, f.replace("\\", "/"))))
        stack, last, names, spelt = [], {}, {}, {}
        with open(path, errors="replace") as fh:
            for raw in fh:
                m = _LINE.match(raw)
                if not m:
                    continue
                f = names.get(m.group(1))
                if f is None:                          # one file however its includes spell it (wine ignores case)
                    f = shown(host(m.group(1)))
                    f = names[m.group(1)] = spelt.setdefault(f.lower(), f)
                n = int(m.group(2))
                if not stack:
                    stack, self.chain[f] = [f], []
                elif f != stack[-1]:
                    if f in stack:
                        del stack[stack.index(f) + 1:]
                    else:
                        if f not in self.chain:
                            self.chain[f] = self.chain[stack[-1]] + [(stack[-1], last.get(stack[-1], 0))]
                        stack.append(f)
                last[f] = n
                self.lines.append((f, n, raw[m.end():].rstrip("\n")))
        self.main = self.lines[0][0] if self.lines else main
        self._literals()

    def _literals(self):
        """String literals in reading order; adjacent ones joined, as the compiler joins them."""
        open_ = None                                   # index of a literal that ends its line: the next may continue it
        for k, (f, n, text) in enumerate(self.lines):
            if text.lstrip().startswith("#"):
                open_ = None
                continue
            pos = 0
            for m in _TOKEN.finditer(text):
                gap = text[pos:m.start()]
                pos = m.end()
                if m.group(2) is None or m.group(1):   # a character constant, a wide string
                    open_ = None
                    continue
                if re.search(r"\b(extern|asm|__asm)\s*$", gap):
                    open_ = None
                    continue
                b = _unescape(m.group(2))
                if open_ is not None and not gap.strip():
                    self.lits[open_][0] += b
                else:
                    self.lits.append([b, f, n, k])
                    open_ = len(self.lits) - 1
            if text[pos:].strip():
                open_ = None

    def definition(self, name):
        """(file, line) of the definition of a variable, by its name in the debug records."""
        parts = asm.pretty(name).split("::")               # `@Glide@idle` is Glide::idle
        tail = r"\s*(\[[^\]]*\]\s*)*(=|\(|;|,|\{)"
        # a class's static member is defined by its qualified name; anything else after a type
        qual = re.compile(r"(?<![\w.>])%s%s" % (re.escape("::".join(parts[-2:])), tail)) if len(parts) > 1 else None
        plain = re.compile(r"(?<![\w.>:])%s%s" % (re.escape(parts[-1]), tail))
        for pat in ([qual] if qual else []) + [plain]:
            first = None
            for f, n, text in self.lines:
                m = pat.search(text)
                if not m or re.search(r"\b(extern|typedef)\b", text[:m.start()]):
                    continue
                before = text[:m.start()].rstrip()
                if pat is plain and (not re.search(r"[\w*&>]$", before) or re.search(r"\b(return|case|delete|goto)$", before)):
                    continue                           # a use (`idle = !idle;`), not a declaration
                if m.group(2) in "=({":
                    return f, n
                first = first or (f, n)
            if first:
                return first
        return None

    def top(self, f):
        """The header this file includes itself on the way to f (f, when it includes f directly)."""
        c = self.chain.get(f, [])
        return c[1][0] if len(c) > 1 else f

    def via(self, f):
        """`a.cpp:4 > b.h:9`: how the file was first reached; '' for the file itself."""
        return " > ".join("%s:%d" % (os.path.basename(x), n) for x, n in self.chain.get(f, []))


class Item:
    __slots__ = ("off", "size", "data", "kind", "name", "origin", "order", "at")

    def __init__(self, off, data, kind, name=None):
        self.off, self.data, self.kind, self.name = off, bytes(data), kind, name
        self.size = len(data)
        self.origin, self.order, self.at = None, "", None     # source (file, line); the original's copy's address


def items(obj, sec):
    """Our data segment as items: named variables, string literals, other runs of bytes."""
    names, sizes = {}, {}
    types = omf.Types(obj.types)
    for s, off, name, local, ti in obj.datasyms:
        if s is sec and off not in names:
            names[off], sizes[off] = name, types.size(ti)
    for name, (s, off) in obj.publics.items():
        if s is sec:
            names.setdefault(off, name)
    refd = set()
    for s in obj.sections:
        for (o, kind, t, addend) in s.fixups:
            if t is sec and 0 <= addend < sec.size:
                refd.add(addend)
    inside = set()                                     # a reference into a variable (a field, an element) is not an item
    for off, n in sizes.items():
        if n:
            inside.update(x for x in refd | set(names) if off < x < off + n)
    cuts = sorted((set(names) | refd | {0, sec.size}) - inside)
    d = sec.data
    out = []
    for c, e in zip(cuts, cuts[1:]):
        p = c
        if c in names:
            # a variable runs to its type's size; what follows before the next cut is the pool
            n = min(sizes.get(c) or e - c, e - c)
            out.append(Item(c, d[c:c + n], "object", names[c]))
            p = c + n
        while p < e:
            k = d.find(b"\0", p, e)
            if k < 0:
                out.append(Item(p, d[p:e], "bytes"))
                break
            s = d[p:k]
            if s and all(32 <= x < 127 or x in (9, 10, 13) or x >= 0xA0 for x in s):
                out.append(Item(p, d[p:k + 1], "string"))
            elif not s and p in refd:
                out.append(Item(p, b"\0", "string"))
            elif s:
                out.append(Item(p, d[p:e], "bytes"))
                break
            p = k + 1                                  # an unreferenced NUL is padding
    return out


def attribute(its, pre):
    """Pair each item with the source line that emitted it."""
    pos, used = -1, set()
    for it in its:
        if it.kind == "object":
            it.origin = pre.definition(it.name)
            continue
        if it.kind != "string":
            continue
        want = it.data[:-1]
        hit = next((k for k in range(pos + 1, len(pre.lits)) if pre.lits[k][0] == want), None)
        if hit is None:
            hit = next((k for k in range(len(pre.lits)) if pre.lits[k][0] == want and k not in used), None)
            if hit is not None:
                it.order = "out of textual order"
        if hit is None:
            continue
        used.add(hit)
        if not it.order:
            pos = hit
        it.origin = (pre.lits[hit][1], pre.lits[hit][2])


def _show(b, string):
    if string:
        s = b[:-1] if b.endswith(b"\0") else b
        t = "".join(chr(c) if 32 <= c < 127 and c not in (34, 92) else "\\" + chr(c) if c in (34, 92) else
                    {9: "\\t", 10: "\\n", 13: "\\r"}.get(c, "\\x%02x" % c) for c in s)
        return '"%s"' % (t if len(t) <= 26 else t[:24] + "..")
    h = b[:10].hex(" ")
    return h + (" .." if len(b) > 10 else "")


def _same(image, va, it, holes):
    """Our item's bytes equal the original's at va, pointer fields aside: where ours holds an
    address the original must too, and nowhere else."""
    if not (image.in_image(va) and image.in_image(va + it.size - 1)):
        return False
    theirs = image.bytes_at(va, it.size)
    ptr = set()
    for j in range(-3, it.size):
        if image.is_reloc(va + j):
            ptr.update(range(j, j + 4))
    return all((j in ptr) if holes[it.off + j] else (j not in ptr and theirs[j] == it.data[j]) for j in range(it.size))


def align(image, base, its, holes, floor=None):
    """Give each item the address of its copy in the original (it.at), or None.

    The base the references imply is right only where they were made: an extra or missing item
    before them moves everything else.  So the items are lined up with the original's bytes the way
    a diff lines up lines: each string of three bytes or more may sit wherever its bytes occur near
    its offset, and the chain that keeps the order and covers the most bytes, the least moved, wins.
    The other items (named objects, short strings) are then checked where their aligned neighbours
    put them."""
    cands = []
    for i, it in enumerate(its):
        it.at = None
        if it.kind == "string" and it.size >= 3:
            lo = max(image.lo, base + it.off - REACH, floor if floor is not None else image.lo)
            blob = image.bytes_at(lo, it.size + 2 * REACH)
            for m in re.finditer(re.escape(it.data), blob):
                cands.append((i, lo + m.start()))
    # The best chain ending in each candidate, (bytes covered less SHIFT per change of displacement,
    # -displacement, previous): a predecessor must end before this one starts (a prefix-maximum tree
    # over where candidates end), and one at the same displacement costs no shift.  A run of the
    # original that lines up as a whole is believed over pieces nearer to where the references say.
    ends = sorted({va + its[i].size for i, va in cands})
    tree = [None] * (len(ends) + 1)
    same = {}                                          # displacement -> best chain ending at it
    best, k = [None] * len(cands), 0
    while k < len(cands):
        j = k
        while j < len(cands) and cands[j][0] == cands[k][0]:
            j += 1
        for c in range(k, j):                          # one item's candidates see only earlier items
            i, va = cands[c]
            d = va - its[i].off
            own = (its[i].size, -abs(d - base))
            b = own + (None,)
            p, q = None, bisect.bisect_right(ends, va)
            while q > 0:
                if tree[q] is not None and (p is None or tree[q][:2] > p[:2]):
                    p = tree[q]
                q -= q & -q
            for prev, cost in ((p, SHIFT), (same.get(d), 0)):
                if prev is not None and (prev[0] + own[0] - cost, prev[1] + own[1]) > b[:2]:
                    b = (prev[0] + own[0] - cost, prev[1] + own[1], prev[2])
            best[c] = b
        for c in range(k, j):
            i, va = cands[c]
            v = best[c][:2] + (c,)
            if same.get(va - its[i].off) is None or v[:2] > same[va - its[i].off][:2]:
                same[va - its[i].off] = v
            q = bisect.bisect_left(ends, va + its[i].size) + 1
            while q <= len(ends):
                if tree[q] is None or v[:2] > tree[q][:2]:
                    tree[q] = v
                q += q & -q
        k = j
    if best:
        k = max(range(len(best)), key=lambda k: best[k][:2])
        while k is not None:
            its[cands[k][0]].at = cands[k][1]
            k = best[k][2]
    for i, it in enumerate(its):
        if it.at is not None:
            continue
        prev = next((x for x in reversed(its[:i]) if x.at is not None), None)
        nxt = next((x for x in its[i + 1:] if x.at is not None), None)
        for d in [x.at - x.off for x in (prev, nxt) if x is not None] + [base]:
            if _same(image, d + it.off, it, holes) and (prev is None or d + it.off >= prev.at + prev.size) \
                    and (nxt is None or d + it.off + it.size <= nxt.at):
                it.at = d + it.off
                break


def start_of(its, base, pre):
    """Where the original's data starts, by the first item of ours that has a copy there.  When what
    comes before that item is all from headers, it is header data the original does not have here (or
    has later): the original starts at that copy.  Otherwise our first items are the original's
    with other content, and they keep their room."""
    k = next((k for k, x in enumerate(its) if x.at is not None), None)
    if k is None:
        return base
    if all(_header(pre, x) for x in its[:k]):
        return its[k].at - its[0].off
    return its[k].at - its[k].off


def _theirs(image, va, string, size):
    """The original's item at va, shown as ours is."""
    if va is None or not image.in_image(va):
        return "-"
    if string:
        b = image.bytes_at(va, 64)
        k = b.find(b"\0")
        if k >= 0 and all(32 <= x < 127 or x in (9, 10, 13) for x in b[:k]):
            return _show(b[:k + 1], True)
    return _show(image.bytes_at(va, size), False)


def _where(pre, it):
    if not it.origin:
        return "?"
    f, n = it.origin
    v = pre.via(f)
    return "%s:%d" % (os.path.basename(f), n) + ("  via " + v if v else "")


def _header(pre, it):
    return it.origin is not None and it.origin[0] != pre.main


def _expected(its, k, base):
    """Where the original would hold item k if nothing between it and its aligned predecessor differed."""
    prev = next((x for x in reversed(its[:k]) if x.at is not None), None)
    return (prev.at - prev.off if prev is not None else base) + its[k].off


def first_difference(its, base):
    """The first item that has no copy in the original, or whose copy has moved against the one before."""
    d = base
    for k, it in enumerate(its):
        if it.at is None or it.at - it.off != d:
            return k
        d = it.at - it.off
    return None


def diagnose(image, base, its, k, pre, size, name):
    """One plain sentence on the first item that differs: the known causes first."""
    it = its[k]
    want = _expected(its, k, base)
    show = lambda x: _show(x.data, x.kind == "string")
    src = lambda x: _where(pre, x)
    if it.at is not None:
        # aligned, but moved: the original has bytes here that ours lacks (or ours has some it lacks)
        n = it.at - want
        theirs = image.bytes_at(want, n) if n > 0 else b""
        later = [x for x in its[k + 1:] if x.at is None and x.size <= n and theirs.startswith(x.data)] if n > 0 else []
        if later:
            # the bytes are an item of ours further on with no copy of its own: the same items in another order
            x = later[0]
            return ("the original has %s first, then %s: ours has %s at +%04x, after it (%s): the same items in "
                    "another order; the include or declaration that emits %s comes earlier in the original's unit"
                    % (show(x), show(it), show(x), x.off, src(x), show(x)))
        if n > 0:
            return ("the original has %d byte%s here that ours lacks, before %s (%s): %s -- a literal or static of "
                    "the original's unit that ours does not emit" % (n, "s" if n > 1 else "", show(it), src(it),
                                                                    _theirs(image, want, True, min(n, 16))))
        return "ours has %d byte%s before %s (%s) that the original has not" % (-n, "s" if n < -1 else "", show(it), src(it))
    if it.kind == "object" and _header(pre, it):
        return ("%s is a header object in %s, defined at %s: the original has no such data here.  A header's "
                "`const long double` or `static const` lands in the %s of every file that includes it; make it a "
                "#define or an enum, or drop the include (lessons/data.md)" % (asm.pretty(it.name), name, src(it), name))
    lo = base
    blob = image.bytes_at(lo, size + 64)
    elsewhere = [lo + m.start() for m in re.finditer(re.escape(it.data), blob)] if it.size >= 3 else []
    elsewhere = [v for v in elsewhere if v != want]
    nxt = next((x for x in its[k + 1:] if x.at is not None), None)
    if elsewhere and it.kind == "object" and it.size >= 8 and it.data.count(0) * 2 < it.size:   # a value worth finding
        p = min(elsewhere, key=lambda v: abs(v - want))
        return ("the original has %s's value (%s) at 0x%08x, not here: it is another unit's variable or sits "
                "elsewhere in this one (`ssm data 0x%08x`); defined at %s" % (asm.pretty(it.name), show(it), p, p, src(it)))
    if elsewhere and it.kind == "string":
        p = min(elsewhere, key=lambda v: abs(v - want))
        theirs = next((x for x in its[k + 1:] if x.at is not None and x.at <= p), None)   # what the original has first
        if p > want and theirs is not None:
            if _header(pre, it) and _header(pre, theirs) and theirs.origin[0] != it.origin[0]:
                a, b = theirs.origin[0], it.origin[0]
                ta, tb = pre.top(a), pre.top(b)
                inc = lambda h, t: os.path.basename(t) + ("" if t == h else " (which reaches %s)" % os.path.basename(h))
                return ("the original has %s (%s) before %s (%s): header literals (default arguments) are emitted in "
                        "include order, so %s must be included before %s; ours reads %s first (%s)" % (
                            show(theirs), os.path.basename(a), show(it), os.path.basename(b), inc(a, ta), inc(b, tb),
                            os.path.basename(b), pre.via(b) or "this file"))
            return ("%s (%s) is first used later in the original, after %s (%s): the code or declaration that "
                    "uses it comes earlier in ours" % (show(it), src(it), show(theirs), src(theirs)))
        if p < want:
            return ("%s (%s) is first used earlier in the original (at 0x%08x): what ours has before it is not "
                    "in the original, or comes later there" % (show(it), src(it), p))
    if nxt is not None and nxt.at - nxt.off < want - it.off:
        # after it the original's items sit nearer: the room this one takes is not in the original
        if _header(pre, it):
            f = it.origin[0]
            return ("ours has %s and the original has not: it comes from %s:%d, which this file reaches by %s; the "
                    "original's unit did not include %s (or not this declaration of it): drop that include" % (
                        show(it), os.path.basename(f), it.origin[1], pre.via(f) or os.path.basename(f), os.path.basename(f)))
        lo_, hi_ = image.data
        far = image.mem.find(it.data, lo_ - image.base, hi_ - image.base) if it.size >= 4 else -1
        if far >= 0:
            return ("ours has %s (%s) and the original's unit has not; the image has it at 0x%08x, in other data: "
                    "a named array another unit owns (refer to it) or a literal of another unit (`ssm data 0x%08x`)"
                    % (show(it), src(it), far + image.base, far + image.base))
        return "ours has %s (%s) and the original has not" % (show(it), src(it))
    if it.kind == "object":
        return "%s (%s) has another value than the original's (%s)" % (
            asm.pretty(it.name), src(it), _theirs(image, want, False, it.size))
    return "the original has %s here, ours %s (%s): a literal of another content or length" % (
        _theirs(image, want, it.kind == "string", it.size), show(it), src(it))


def lead(pre, its):
    """The header literals at the head of the pool: the run of strings that come from headers."""
    out = []
    for it in its:
        if it.kind == "object":
            continue
        if it.kind != "string" or not _header(pre, it):
            break
        out.append(it)
    return out


def _build(cfg, src, alt, label):
    """Compile and preprocess the file (or ALTFILE laid out as the file) side by side."""
    from . import trial
    prefix = [bcc.prefix_up(cfg, 0), bcc.prefix_up(cfg, 1)]
    work = os.path.join(cfg.work, "why")
    if os.path.isdir(work):                             # the preprocessed text stays, one per unit (pre/LABEL.i)
        for n in os.listdir(work):
            if n != "pre":
                p = os.path.join(work, n)
                shutil.rmtree(p, ignore_errors=True) if os.path.isdir(p) else os.unlink(p)
    at, copy, root = None, src, os.path.join(cfg.work, "tu")
    out = os.path.join(root, label + ".obj")
    if alt:
        with open(alt) as f:
            copy, at, out = trial.layout(cfg, src, f.read(), work, lambda c, s: label)
        root = os.path.join(work, "obj")
    pre_out = os.path.join(work, "pre", label + (".alt" if alt else "") + ".i")
    with ThreadPoolExecutor(1) as ex:
        fp = ex.submit(bcc.preprocess, cfg, src, prefix[1], pre_out, at)
        obj, log, _ = bcc.compile_pair(cfg, src, prefix, out=out, at=at)
        pre, plog = fp.result()
    cwd = at[0] if at else cfg.libdir(src)
    return obj, log, pre, plog, copy, cwd, root


def cmd(cfg, a, label_of, load_symbols, data_map):
    """`ssm data FILE --why [ALTFILE]`."""
    src = os.path.abspath(a.va)
    label = label_of(cfg, src)
    alt = a.why or None
    obj, log, pre_path, plog, copy, cwd, oroot = _build(cfg, src, alt, label)
    if obj is None:
        print(log.strip() or "compile failed")
        return 2
    if pre_path is None:
        print("the preprocessor failed: %s" % (plog.strip() or "no output"))
        return 2

    def shown(p):
        if os.path.normpath(p) == os.path.normpath(copy):
            p = src
        return os.path.relpath(p, cfg.src)
    pre = Pre(pre_path, cwd, shown(copy), shown)
    image = scanmod.pe.Image(cfg.exe)
    omf.KEEP_TYPES = True                              # one object, loaded in this process: the variables' sizes
    res = scanmod.scan(cfg.exe, [obj], seeds=load_symbols(cfg), root=oroot, image=image, sources={label: copy})
    r = res["resolver"]
    o = ([x for x in res["objs"] if x.label == label] or res["objs"])[0]
    for sec in o.sections:
        if sec.virtual or sec.cls != "DATA" or not sec.size:
            continue                                   # _BSS has no content; _INIT_/_EXIT_ are the static constructor tables
        refs = r.segrefs.get((label, sec.name), [])
        c = Counter(v for _, v, _ in refs)
        if c:
            base, n = c.most_common(1)[0]
            how = "by %d of %d references from matched code" % (n, len(refs))
        else:
            base = next((b for b, n, lab, seg, k, t in data_map(cfg) if lab == label and seg == sec.name), None)
            how = "by the last scan's data.tsv"
        its = items(o, sec)
        attribute(its, pre)
        if base is None:
            print("%s of %s: %d bytes, %d items; nothing that refers to it matches, so the original's is not located"
                  % (sec.name, label, sec.size, len(its)))
            for it in its:
                print("   +%04x %4d  %-30s %s" % (it.off, it.size, _show(it.data, it.kind == "string")[:30], _where(pre, it)))
            continue
        holes = bytearray(sec.size + 4)
        for (off, kind, t, addend) in sec.fixups:
            holes[off:off + 4] = b"\1\1\1\1"
        # the module's placed address (state/data.tsv) wins over where later items line up: an item out of order
        # at the head (`.sae` after `.dtb .dtf` in ssHudDlgChat, ssVehLabDelegate) is then said as another order,
        # not as an item the original lacks
        placed = next((b for b, n, lab, seg, k, t in data_map(cfg) if lab == label and seg == sec.name), None)
        if placed is not None and placed != base:
            how += "; the module's placed address 0x%08x (state/data.tsv) taken" % placed
            base = placed
        align(image, base, its, holes, placed)              # not before the placed module's start
        start = base if placed is not None else start_of(its, base, pre)
        k0 = first_difference(its, start)
        print("%s of %s: %d bytes, %d items; the original's at 0x%08x (%s%s)" % (
            sec.name, label, sec.size, len(its), start, how,
            "" if start == base else "; they imply 0x%08x, the items line up from 0x%08x" % (base, start)))
        print("     offset size  %-30s %-30s from" % ("ours", "original"))
        for k, it in enumerate(its):
            ours = (asm.pretty(it.name) + " " if it.kind == "object" else "") + _show(it.data, it.kind == "string")
            if it.at is None:
                theirs = "(none) " + _theirs(image, _expected(its, k, start), it.kind == "string", it.size)
            elif it.at == start + it.off:
                theirs = "="
            else:
                theirs = "= at %+d" % (it.at - start - it.off)
            print("%s +%04x %4d  %-30s %-30s %s%s" % (
                ">>  " if k == k0 else "    ", it.off, it.size, ours[:30], theirs[:30], _where(pre, it),
                "  (%s)" % it.order if it.order else ""))
        hl = lead(pre, its)
        if hl:
            span = sum(x.size for x in hl)
            at0 = hl[0].at if hl[0].at is not None else start + hl[0].off
            theirs = [s for s in image.bytes_at(at0, span).split(b"\0") if s][:len(hl)]
            print("  the pool opens with header literals: ours %s, the original %s" % (
                " ".join(_show(x.data, True) for x in hl), " ".join(_show(s + b"\0", True) for s in theirs)))
        if k0 is None:
            print("  every item equals the original's")
        else:
            print("  first difference at +%04x: %s" % (its[k0].off, diagnose(image, start, its, k0, pre, sec.size, sec.name)))
    return 0
