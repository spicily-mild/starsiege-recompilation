"""Readable instruction-level diffs between a compiled unit and the original bytes at its address."""
import difflib
from collections import defaultdict
import os
import re
import struct
import subprocess
import tempfile

from .omf import ABS, REL

_FAKE = 0xE0000000


def pretty(name):
    """Light Borland demangle: enough to read a symbol, not to round-trip it."""
    if not name or name[0] != "@":
        return name
    m = re.match(r"@(.*?)\$(q.*|b[cd]tr.*|x[t]?.*)?$", name)
    body, tail = (m.group(1), m.group(2) or "") if m else (name[1:], "")
    body = body.rstrip("@").replace("@", "::")
    if tail.startswith("bctr"):
        body += "::<ctor>"
    elif tail.startswith("bdtr"):
        body += "::<dtor>"
    return body or name


_BASIC = {"v": "void", "c": "char", "zc": "signed char", "uc": "unsigned char", "s": "short", "us": "unsigned short",
          "i": "int", "ui": "unsigned int", "l": "long", "ul": "unsigned long", "j": "__int64", "uj": "unsigned __int64",
          "f": "float", "d": "double", "g": "long double", "o": "bool", "b": "wchar_t", "e": "..."}
_OPS = {"asg": "=", "eql": "==", "neq": "!=", "lss": "<", "gtr": ">", "leq": "<=", "geq": ">=", "add": "+", "sub": "-",
        "mul": "*", "div": "/", "mod": "%", "rplu": "+=", "rmin": "-=", "rmul": "*=", "rdiv": "/=", "rmod": "%=",
        "rand": "&=", "ror": "|=", "rxor": "^=", "rlsh": "<<=", "rrsh": ">>=", "lsh": "<<", "rsh": ">>", "inc": "++",
        "dec": "--", "subs": "[]", "call": "()", "ind": "*", "adr": "&", "and": "&", "or": "|", "xor": "^", "not": "!",
        "cmp": "~", "land": "&&", "lor": "||", "arow": "->", "new": " new", "dele": " delete", "nwa": " new[]",
        "dla": " delete[]"}


def _dm_name(s, i, end):
    """A qualified name s[i:end] (`TS@Shape@Node`, `%Vector$tpv%`) -> text."""
    out, cur = [], ""
    while i < end:
        ch = s[i]
        if ch == "%":
            j = s.index("$", i)
            base = s[i + 1:j]
            args, i = _dm_targs(s, j + 1)
            cur += base + "<" + ",".join(args) + ">"
            continue
        if ch == "@":
            out.append(cur)
            cur = ""
        else:
            cur += ch
        i += 1
    out.append(cur)
    return "::".join(x for x in out if x)


def _dm_targs(s, i):
    """Template arguments from s[i] up to the closing `%` -> ([text], index past it)."""
    args = []
    while s[i] != "%":
        k = s[i]
        if k == "t":
            t, i = _dm_type(s, i + 1)
            args.append(t)
        elif k == "i":
            j = s.index("$", i)
            args.append(s[i + 1:j])
            i = j + 1
        else:
            raise ValueError(s[i:])
        if s[i] == "$":
            i += 1
    return args, i + 1


def _dm_type(s, i):
    """One type at s[i] -> (text, index past it)."""
    pre = ""
    while s[i] in "xw":
        pre += "const " if s[i] == "x" else "volatile "
        i += 1
    if s[i] in "pr":
        t, j = _dm_type(s, i + 1)
        return pre + t + ("*" if s[i] == "p" else "&"), j
    if s[i] == "a":                                     # array: a<n>$<type>
        j = s.index("$", i)
        t, k = _dm_type(s, j + 1)
        return pre + "%s[%s]" % (t, s[i + 1:j]), k
    if s[i].isdigit():
        j = i
        while s[j].isdigit():
            j += 1
        n = int(s[i:j])
        if j + n > len(s):
            raise ValueError("short name")
        return pre + _dm_name(s, j, j + n), j + n
    for code in sorted(_BASIC, key=len, reverse=True):
        if s.startswith(code, i):
            return pre + _BASIC[code], i + len(code)
    raise ValueError(s[i:])


def demangle(name):
    """A Borland symbol as text with its template arguments and parameter types
    (`@%Vector$tpv%@$bctr$qqrs` -> `Vector<void*>::Vector(short)`); falls back to `pretty`."""
    if not name or name[0] != "@":
        return name
    try:
        k = 1
        depth = 0
        while k < len(name):                            # the qualified name ends at the first `$` outside a template
            if name[k] == "%":
                depth ^= 1
            elif name[k] == "$" and not depth:
                break
            k += 1
        qual = _dm_name(name, 1, k).rstrip(":")
        rest = name[k + 1:]
        depth, cut = 0, 0                               # the last component, `::` inside <...> not counted
        for k, ch in enumerate(qual):
            depth += ch == "<"
            depth -= ch == ">"
            if not depth and qual.startswith("::", k):
                cut = k + 2
        last = qual[cut:].split("<")[0]
        if rest.startswith("b"):                        # $bctr, $bdtr, $basg ...: a special member
            m = re.match(r"b([a-z]+)", rest)
            code = m.group(1)
            rest = rest[m.end():].lstrip("$")
            if code == "ctr":
                qual += "::" + last
            elif code == "dtr":
                qual += "::~" + last
            else:
                qual += "::operator" + _OPS.get(code, code)
        const = ""
        args = []
        if rest:
            j = 0
            while rest[j] in "xw":
                const += " const" if rest[j] == "x" else " volatile"
                j += 1
            if rest[j] != "q":
                return pretty(name)                     # $vsn and the like: not a function
            j += 1
            if rest.startswith("qr", j):
                j += 2
            while j < len(rest):
                if rest[j] == "t" and j + 1 < len(rest) and rest[j + 1].isdigit() and int(rest[j + 1]) <= len(args):
                    args.append(args[int(rest[j + 1]) - 1])     # `t1`: the first parameter's type again
                    j += 2
                    continue
                t, j = _dm_type(rest, j)
                args.append(t)
            if args == ["void"]:
                args = []
        return "%s(%s)%s" % (qual, ",".join(args), const) if rest else qual
    except (ValueError, IndexError):
        return pretty(name)


def disasm(blob, va):
    with tempfile.NamedTemporaryFile(prefix="ssm-", suffix=".bin", delete=False) as f:
        f.write(blob)
        p = f.name
    try:
        r = subprocess.run(["objdump", "-D", "-b", "binary", "-m", "i386", "-M", "intel",
                            "--adjust-vma=0x%x" % va, "--no-show-raw-insn", p], capture_output=True, text=True)
    finally:
        os.unlink(p)
    out = []
    for line in r.stdout.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s+(.*)$", line)
        if m:
            out.append((int(m.group(1), 16), re.sub(r"\s+", " ", m.group(2)).strip()))
    return out


def linked(unit, va, symbols, resolver=None):
    """The unit's bytes as they would be at va, every fixup filled from the symbol table.  Unknown
    symbols get a private fake address so they still print by name.  Returns (bytes, {addr: name})."""
    d = bytearray(unit.data())
    names = {}
    fake = [_FAKE]
    for (o, kind, target, addend) in unit.fixups():
        if kind not in (ABS, REL):
            continue
        base = None
        if isinstance(target, str):
            key = target
        elif target.virtual:
            key = target.name
        else:
            key = None
            if resolver is not None and target.is_code:
                t = resolver.at.get((unit.obj.label, target.index, addend))
                if t is not None:
                    key = t.name
                    base = (t.va - addend) if t.va is not None else None
                elif target is unit.sec and unit.off <= addend < unit.off + unit.size:
                    base = va - unit.off                       # our own jump table
            elif resolver is not None:
                c = resolver.segbase.get((unit.obj.label, target.name))
                if c:
                    base = c.most_common(1)[0][0]
            if key is None:
                key = "%s+0x%x" % (target.name, addend)
        if base is None:
            base = symbols.get(key)
            if base is None and isinstance(key, str):
                # a DIFF or REF callee: state/functions.tsv places it though no matched code vouches for it
                base = (getattr(resolver, "placed", None) or {}).get(key)
            if base is None:
                fake[0] += 0x1000
                base = fake[0] - addend
        dest = (base + addend) & 0xFFFFFFFF
        names.setdefault(dest, pretty(key) if isinstance(key, str) else key)
        val = dest if kind == ABS else (dest - (va + o + 4)) & 0xFFFFFFFF
        struct.pack_into("<I", d, o, val)
    return bytes(d), names


def _render(lines, names, lo, hi):
    out = []
    for addr, text in lines:
        def sub(m):
            v = int(m.group(0), 16)
            if v in names:
                return "<%s>" % names[v]
            if lo <= v < hi:
                return "L%x" % (v - lo)                         # a label inside the function
            return m.group(0)
        out.append(re.sub(r"0x[0-9a-f]{5,8}", sub, text))
    return out


_STACK = re.compile(r"\[(esp|ebp)(?:[+-]0x[0-9a-f]+)?\]")


def _shape(text):
    """An instruction with what moves when a frame changes size or a function changes length taken
    out: stack offsets, labels, addresses.  Two functions that agree in shape differ only in layout."""
    text = _STACK.sub(r"[\1+S]", text)
    text = re.sub(r"\bL[0-9a-f]+\b|<[^>]*>|0x[0-9a-f]{5,8}", "A", text)
    return re.sub(r"(add|sub)\s+esp,0x[0-9a-f]+", r"\1 esp,S", text)


def _sides(image, unit, va, symbols, resolver, target_size, rev):
    ours, names = linked(unit, va, symbols, resolver)
    tsize = target_size or unit.size
    theirs = image.bytes_at(va, tsize)
    allnames = dict(rev or {})
    allnames.update(names)
    da, db = disasm(theirs, va), disasm(ours, va)
    # Two addresses this function's two sides refer to that print alike (overloads: `@strstr$qpxct1` and
    # `@strstr$qpcpxc` are both `strstr`) would hide a different callee: those print with their address.
    used = defaultdict(set)
    for _, text in da + db:
        for m in re.finditer(r"0x[0-9a-f]{5,8}", text):
            v = int(m.group(0), 16)
            if v in allnames:
                used[allnames[v]].add(v)
    for name, vas in used.items():
        if len(vas) > 1:
            for v in vas:
                allnames[v] = "%s@0x%x" % (name, v)
    a = _render(da, allnames, va, va + tsize)
    b = _render(db, allnames, va, va + unit.size)
    return (theirs, da, a, tsize), (ours, db, b, unit.size)


def _hunks(a, b, head_a, head_b, context, hunks):
    out, n = [], 0
    for line in difflib.unified_diff(a, b, head_a, head_b, n=context, lineterm=""):
        if line.startswith("@@"):
            n += 1
        if not hunks or n <= hunks:
            out.append(line)
    if hunks and n > hunks:
        out.append("... %d more hunks (--hunks N for more, --full for all)" % (n - hunks))
    return "\n".join(out)


def diff(image, unit, va, symbols, resolver=None, target_size=None, context=3, rev=None, layout=False, hunks=0):
    """Unified diff (original -> ours) of instruction text, references shown by name.  With `layout`
    the diff is of the instructions with stack offsets, labels and addresses taken out, so only what
    a frame or a length change cannot explain is shown."""
    (theirs, da, a, tsize), (ours, db, b, osize) = _sides(image, unit, va, symbols, resolver, target_size, rev)
    same = sum(blk.size for blk in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks())
    na, nb = [_shape(t) for t in a], [_shape(t) for t in b]
    sm = difflib.SequenceMatcher(None, na, nb, autojunk=False)
    shape = sum(blk.size for blk in sm.get_matching_blocks())
    text = _hunks(na if layout else a, nb if layout else b, "original 0x%08x (%d bytes)" % (va, tsize),
                  "ours (%d bytes)" % osize, context, hunks)
    ops = sm.get_opcodes()
    # the shape distance: instructions that differ once registers are masked too (0: allocation only)
    ma, mb = [masked(t) for t in na], [masked(t) for t in nb]
    msame = sum(blk.size for blk in difflib.SequenceMatcher(None, ma, mb, autojunk=False).get_matching_blocks())
    return {"text": text, "same": same, "shape": shape, "orig_insns": len(a), "our_insns": len(b),
            "dist": distance(na, nb, ops), "regdist": max(len(ma), len(mb)) - msame,
            "bad": sorted({db[j][0] - va for tag, i1, i2, j1, j2 in ops if tag != "equal" for j in range(j1, j2)
                           if j < len(db)}),
            # our instructions the original lacks: an inserted run, and what a replaced run has beyond the original's
            "ins": sorted({db[j][0] - va for tag, i1, i2, j1, j2 in ops if tag in ("insert", "replace")
                           for j in range(j1 + (i2 - i1 if tag == "replace" else 0), j2) if j < len(db)}),
            "lines": (a, b)}


def masked(text):
    """A layout-blind instruction with every register replaced by its width class."""
    return _MASK.sub(lambda m: _WIDTH[m.group(1)], text)


_WIDTH = {}
for _w, _rs in (("r32", "eax ebx ecx edx esi edi ebp esp"), ("r16", "ax bx cx dx si di bp sp"),
                ("r8", "al ah bl bh cl ch dl dh")):
    for _r in _rs.split():
        _WIDTH[_r] = _w
_MASK = re.compile(r"\b(%s)\b" % "|".join(sorted(_WIDTH, key=len, reverse=True)))


_REG = re.compile(r"\b(e?[abcd]x|[abcd][lh]|e?[sd]i|e?bp)\b")
DIST_REG, DIST_OTHER, DIST_INDEL = 1, 3, 4
# a conditional jump whose condition is the inverse of the original's at the aligned place: the blocks after it are
# laid out the other way round (`if( a ) X else Y` for `if( !a ) Y else X`), whatever the counts around it say.  Chain
# reviewers refused climbs whose score rose by such a flip and labels lining up by coincidence (2026-12-01)
DIST_FLIP = 2 * DIST_INDEL
_INVERSE = {}
for _a, _b in (("je", "jne"), ("jz", "jnz"), ("jb", "jae"), ("jc", "jnc"), ("jnae", "jnb"), ("jbe", "ja"), ("jna", "jnbe"),
               ("jl", "jge"), ("jnge", "jnl"), ("jle", "jg"), ("jng", "jnle"), ("js", "jns"), ("jp", "jnp"), ("jpe", "jpo"),
               ("jo", "jno")):
    _INVERSE[_a], _INVERSE[_b] = _b, _a
_SAME_JCC = {"jz": "je", "jnz": "jne", "jc": "jb", "jnae": "jb", "jnc": "jae", "jnb": "jae", "jna": "jbe", "jnbe": "ja",
             "jnge": "jl", "jnl": "jge", "jng": "jle", "jnle": "jg", "jpe": "jp", "jpo": "jnp"}


def flipped(x, y):
    """Whether instructions x and y are conditional jumps with inverse conditions (`jbe` against `ja`)."""
    a = x.split(" ", 1)[0].lower()
    b = y.split(" ", 1)[0].lower()
    a, b = _SAME_JCC.get(a, a), _SAME_JCC.get(b, b)
    return _INVERSE.get(a) == b


def distance(na, nb, opcodes):
    """A graded distance between two layout-blind instruction lists (0: the same; lower is closer), in
    the manner of decomp-permuter's scorer: where a run of instructions is replaced, the pairs that
    differ only in which registers they name cost DIST_REG each, a conditional jump paired with the
    inverse condition DIST_FLIP, other pairs DIST_OTHER, and an instruction with no counterpart
    (inserted, deleted, or the longer side of a replacement) DIST_INDEL.  It ranks variants with the
    same count of equal instructions: one whose remaining difference is register choice is nearer than
    one with an instruction too many."""
    d = 0
    for tag, i1, i2, j1, j2 in opcodes:
        if tag == "equal":
            continue
        n, m = i2 - i1, j2 - j1
        for k in range(min(n, m)):
            x, y = na[i1 + k], nb[j1 + k]
            d += DIST_REG if _REG.sub("R", x) == _REG.sub("R", y) else DIST_FLIP if flipped(x, y) else DIST_OTHER
        d += abs(n - m) * DIST_INDEL
    return d


_JMPTAB = re.compile(r"jmp DWORD PTR \[\w+\*4\+0x([0-9a-f]+)\]")


def _tables(blob, lines, va, size):
    """The jump tables of a function: [(table address, [target address per case])]."""
    out = []
    for _, text in lines:
        m = _JMPTAB.search(text)
        if not m:
            continue
        t = int(m.group(1), 16)
        if not va <= t < va + size or any(t == x[0] for x in out):
            continue
        targets = []
        while t + 4 * len(targets) + 4 <= va + size:
            v = struct.unpack_from("<I", blob, t - va + 4 * len(targets))[0]
            if not va <= v < va + size:
                break
            targets.append(v)
        if targets:
            out.append((t, targets))
    return out


def _arm_lines(lines, text, tables, va, size):
    """address of each arm -> its instructions (text), cut at every arm start and table."""
    cuts = sorted({x for _, ts in tables for x in ts} | {t for t, _ in tables} | {va, va + size})
    skip = [(t, t + 4 * len(ts)) for t, ts in tables]
    out = {}
    for k, c in enumerate(cuts[:-1]):
        if any(lo <= c < hi for lo, hi in skip):
            continue
        arm = [tx for (addr, _), tx in zip(lines, text) if c <= addr < cuts[k + 1]]
        if cuts[k + 1] == va + size:
            # The function's constants (floats, a switch's value table) follow its last instruction and
            # disassemble as nonsense: the last arm ends at its last `ret` or `jmp`.
            ends = [i for i, tx in enumerate(arm) if tx.split(" ", 1)[0] in ("ret", "jmp")]
            if ends:
                arm = arm[:ends[-1] + 1]
        out[c] = arm
    return out


def arms(image, unit, va, symbols, resolver=None, target_size=None, rev=None, case=None, context=3):
    """Compare a function one `switch` arm at a time.  Case bodies are laid out in source order, so
    each arm of the original is compared with the arm our build reaches for the same case value.
    Returns report lines; with `case`, the layout-blind diff of the arm that case reaches."""
    (theirs, da, a, tsize), (ours, db, b, osize) = _sides(image, unit, va, symbols, resolver, target_size, rev)
    ta, tb = _tables(theirs, da, va, tsize), _tables(ours, db, va, osize)
    if not ta:
        return ["no jump table in the original function"]
    if len(ta) != len(tb):
        return ["the original has %d jump tables, ours has %d" % (len(ta), len(tb))]
    la, lb = _arm_lines(da, a, ta, va, tsize), _arm_lines(db, b, tb, va, osize)
    out = []
    for n, ((_, xa), (_, xb)) in enumerate(zip(ta, tb)):
        if len(xa) != len(xb):
            out.append("table %d: %d cases in the original, %d in ours" % (n + 1, len(xa), len(xb)))
            continue
        by = {}
        for i, t in enumerate(xa):
            by.setdefault(t, []).append(i)
        exact = lay = 0
        rows, last, breaks = [], -1, []
        for t in sorted(by):
            ids = by[t]
            o = xb[ids[0]]
            sa, sb = la.get(t, []), lb.get(o, [])
            names = ",".join(str(i) for i in ids[:4]) + ("..." if len(ids) > 4 else "")
            if o < last:
                breaks.append(names)
            last = max(last, o)
            if case is not None and case in ids:
                na, nb = [_shape(x) for x in sa], [_shape(x) for x in sb]
                return ["case %s: original +0x%x (%d instructions), ours +0x%x (%d)" % (names, t - va, len(sa), o - va, len(sb)),
                        _hunks(na, nb, "original", "ours", context, 0) or "  (the same apart from layout)"]
            if sa == sb:
                exact += 1
                continue
            na, nb = [_shape(x) for x in sa], [_shape(x) for x in sb]
            if na == nb:
                lay += 1
                continue
            same = sum(k.size for k in difflib.SequenceMatcher(None, na, nb, autojunk=False).get_matching_blocks())
            rows.append("  case %-14s original +0x%05x  %4d of %4d instructions, ours has %d" % (names, t - va, same, len(sa), len(sb)))
        out.append("table %d: %d arms: %d the same, %d the same apart from layout, %d differ"
                   % (n + 1, len(by), exact, lay, len(by) - exact - lay))
        if breaks:
            out.append("  our arms are in another order than the original's at case " + "; ".join(breaks[:12])
                       + "  (case bodies are laid out in source order)")
        out += rows
    if case is not None:
        out.append("no arm for case %d" % case)
    return out


def listing(image, va, size, rev=None):
    return "\n".join("%08x  %s" % (a, t) for (a, _), t in
                     zip(disasm(image.bytes_at(va, size), va),
                         _render(disasm(image.bytes_at(va, size), va), rev or {}, va, va + size)))
