"""`ssm outline`, `ssm map`, `ssm move`: regrouping source files into the original's translation units.

A worker who folds functions from one file into another needs three things the compiler does not
say: what a file holds, item by item, with addresses; what of ours sits in a range of the original;
and a way to carry a function to another file whole, with its comments and its marker, without
touching a byte of it.  Every script written for these by hand had its own bugs (files scrambled,
comments left behind, a `#pragma` split from its function), so the cutting rules live here once.

The file is cut at top level only, by a light reading of the text: comments and strings are blanked,
braces and parentheses counted, `namespace` and `extern "C"` blocks entered.  Which top-level
statement is a compiled function comes from the object's line records, as `ssm try` finds a function:
a statement holding a function's first line record is that function.
"""
import os
import re
from collections import Counter

from . import asm, bcc, match, scan as scanmod
from .match import MATCH, REF, DIFF, LOST, EXTRA

# The headers whose static functions every includer carries its own copy of: a run of them opens a
# unit in the image (lessons/structure.md, "series").
SERIES_HEADERS = ("ssSubsystemQueries.h", "ssControlAxisQueries.h", "ssSensorQueries.h", "ssEcmQueries.h",
                  "ssThermalQueries.h", "ssRunTimer.h", "ssChatFlood.h")
REGISTRATION = re.compile(r"\s*IMPLEMENT_PERSISTENT\w*\s*\(")
_ID = re.compile(r"[A-Za-z_]\w*")


class ParseError(Exception):
    pass


def plain_lines(text):
    """The file's lines with comments, strings and character constants blanked (block comments
    across lines too), so braces and parentheses can be counted and identifiers found."""
    out, cur = [], []
    i, n, state = 0, len(text), None
    while i < n:
        c = text[i]
        if c == "\n":
            out.append("".join(cur))
            cur = []
            if state == "line":
                state = None
            i += 1
            continue
        if state == "block":
            if text.startswith("*/", i):
                cur.append("  ")
                state = None
                i += 2
            else:
                cur.append(" ")
                i += 1
            continue
        if state == "line":
            cur.append(" ")
            i += 1
            continue
        if state in ('"', "'"):
            if c == "\\" and i + 1 < n and text[i + 1] != "\n":
                cur.append("  ")
                i += 2
                continue
            cur.append(" ")
            if c == state:
                state = None
            i += 1
            continue
        if text.startswith("//", i):
            state = "line"
            cur.append("  ")
            i += 2
        elif text.startswith("/*", i):
            state = "block"
            cur.append("  ")
            i += 2
        elif c in "\"'":
            state = c
            cur.append(" ")
            i += 1
        else:
            cur.append(c)
            i += 1
    out.append("".join(cur))
    return out


class Seg:
    """One top-level piece of the file: lines first..last (1-based, inclusive)."""
    __slots__ = ("first", "last", "kind", "name", "ns", "static")

    def __init__(self, first, last, kind, name="", ns=(), static=False):
        self.first, self.last, self.kind, self.name, self.ns, self.static = first, last, kind, name, ns, static


def _head_name(head):
    """The declared name of a function head: the qualified name before its parameter list."""
    k = head.find("(")
    m = re.search(r"((?:[\w~]+\s*::\s*)*(?:operator\s*[^\s(]+|~?\w+))\s*$", head[:k] if k >= 0 else head)
    return re.sub(r"\s+", "", m.group(1)) if m else head.strip()[:40]


def _is_prototype(inside):
    """Whether the text between a declaration's parentheses is a parameter list (a prototype), not
    constructor arguments (a global with a constructor)."""
    t = inside.strip()
    if not t or t == "void" or "..." in t:
        return True
    for part in t.split(","):
        p = part.strip()
        if re.match(r"(const\s+|unsigned\s+|signed\s+|struct\s+|class\s+)*[A-Za-z_][\w:<>]*[\s*&]+[A-Za-z_]\w*(\s*\[[^\]]*\])?(\s*=.*)?$", p):
            return True
        if re.match(r"(const\s+)?(int|char|float|double|long|short|bool|unsigned|void|[A-Z]\w*)\s*[*&]*$", p):
            return True
    return False


def _data_name(text):
    """The declared name of a variable definition: the identifier before its initialiser."""
    t = text
    if re.match(r"\s*(static\s+|const\s+)*(struct|class|union|enum)\b", t) and "{" in t:
        depth = 0                                       # `struct { ... } name[ 4 ] = ...`: after the type
        for j in range(t.find("{"), len(t)):
            depth += {"{": 1, "}": -1}.get(t[j], 0)
            if depth == 0:
                t = t[j + 1:]
                break
    m = re.search(r"[=(\[;{]", t)
    ids = _ID.findall(t[:m.start()] if m else t)
    return ids[-1] if ids else ""


def _top_eq(h):
    """Whether h has an assignment `=` outside parentheses (an initialiser, not a default argument
    or an `operator=`)."""
    h = re.sub(r"operator\s*[^\s(]+", "operator", h)
    depth = 0
    for j, c in enumerate(h):
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == "=" and depth == 0 and h[j - 1:j] not in ("=", "!", "<", ">") and h[j + 1:j + 2] != "=":
            return True
    return False


def segments(text):
    """The file's top-level pieces in order, covering every line.  Kinds: blank, comment, include,
    pragma, pp (other preprocessor lines), func, reg (registration macro), data, decl (prototypes,
    types, typedefs, `using`), open / close (a namespace or extern "C" block)."""
    raw = text.split("\n")
    plain = plain_lines(text)
    n = len(raw)
    if raw and raw[-1] == "":                          # the empty piece after the final newline is not a line
        n -= 1
    out, ns, i = [], [], 0
    while i < n:
        p, r = plain[i].strip(), raw[i].strip()
        if not r:
            out.append(Seg(i + 1, i + 1, "blank", ns=tuple(ns)))
            i += 1
            continue
        if not p:
            out.append(Seg(i + 1, i + 1, "comment", ns=tuple(ns)))
            i += 1
            continue
        if p.startswith("#"):
            j = i
            while plain[j].rstrip().endswith("\\") and j + 1 < n:
                j += 1
            word = re.match(r"#\s*(\w*)", p).group(1)
            if word in ("if",) and re.match(r"#\s*if\s+0\b", p):
                d, j = 1, i + 1                         # `#if 0`: one dead block, never parsed
                while j < n and d:
                    q = plain[j].strip()
                    if re.match(r"#\s*if", q):
                        d += 1
                    elif re.match(r"#\s*endif", q):
                        d -= 1
                    j += 1
                j -= 1
                out.append(Seg(i + 1, j + 1, "pp", "#if 0", tuple(ns)))
            else:
                kind = "include" if word == "include" else "pragma" if word == "pragma" else "pp"
                name = raw[i].strip() if kind != "pp" or word != "define" else "#define " + (_ID.findall(p[p.find("define") + 6:]) or [""])[0]
                out.append(Seg(i + 1, j + 1, kind, name, tuple(ns)))
            i = j + 1
            continue
        if p.startswith("}") and ns:
            out.append(Seg(i + 1, i + 1, "close", "} " + ns[-1], tuple(ns)))
            ns.pop()
            i += 1
            continue
        i = _statement(raw, plain, n, i, ns, out)
    return out


def _statement(raw, plain, n, i, ns, out):
    """One top-level statement from line i; appends its Seg and returns the next line."""
    start, head, mode, depth, paren = i, [], None, 0, 0
    macro = re.match(r"\s*[A-Za-z_]\w*\s*\(", plain[i]) is not None     # `DeclareLink(x)`, `IMPLEMENT_...(...)`
    while i < n:
        line = plain[i]
        if line.strip().startswith("#") and i > start:
            if re.match(r"#\s*(else|elif)\b", line.strip()):
                d = 1                                   # count the first branch only: the others repeat its braces
                while i + 1 < n and d:
                    i += 1
                    q = plain[i].strip()
                    d += 1 if re.match(r"#\s*if", q) else -1 if re.match(r"#\s*endif", q) else 0
            while plain[i].rstrip().endswith("\\") and i + 1 < n:
                i += 1                                  # a preprocessor line inside a statement: not code
            i += 1
            continue
        for col, c in enumerate(line):
            if mode is None and depth == 0:
                if c == "{" and paren == 0:
                    h = "".join(head)
                    hr = " ".join(raw[start:i] + [raw[i][:col]])          # the head as written, strings kept
                    m = re.match(r"\s*(namespace\b[^;()=]*|extern\s*\"C\")\s*$", hr)
                    if m:
                        name = " ".join(m.group(1).split())
                        out.append(Seg(start + 1, i + 1, "open", name + " {", tuple(ns)))
                        ns.append(name)
                        return i + 1
                    if _top_eq(h):
                        mode = "init"
                    elif re.search(r"\b(struct|class|union|enum)\b", h) and "(" not in h:
                        mode = "type"
                    else:
                        mode = "body"
                    depth = 1
                    continue
                head.append(c)
            if c == "(":
                paren += 1
            elif c == ")":
                paren -= 1
            elif c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if mode == "body" and depth == 0:
                    h = "".join(head)
                    static = re.match(r"\s*(static\b|inline\s+static\b)", h) is not None
                    out.append(Seg(start + 1, i + 1, "func", _head_name(h), tuple(ns), static))
                    return i + 1
            elif c == ";" and depth == 0 and paren == 0:
                out.append(_classify(" ".join(plain[start:i + 1]), start, i, mode, ns))
                return i + 1
        if macro and mode is None and paren == 0 and depth == 0 and "(" in "".join(head):
            # a macro call with no `;` after it (a registration macro written without one)
            nxt = plain[i + 1].strip() if i + 1 < n else ""
            if not nxt.startswith(("{", ";", ":")):
                out.append(_classify(" ".join(plain[start:i + 1]), start, i, None, ns))
                return i + 1
        head.append("\n")
        i += 1
    raise ParseError("line %d: a statement that never ends (unbalanced braces or parentheses)" % (start + 1))


def _classify(t, start, end, mode, ns):
    s = t.strip()
    if REGISTRATION.match(s):
        args = re.match(r"[^(]*\(\s*([^,)]*)", s).group(1).split(",")
        return Seg(start + 1, end + 1, "reg", "%s( %s )" % (s[:s.find("(")].strip(), args[0].strip()), tuple(ns))
    if re.match(r"(typedef|using|friend|template\s*<[^>]*>\s*(class|struct)\b|namespace)\b", s):
        return Seg(start + 1, end + 1, "decl", s[:60], tuple(ns))
    if mode == "type":
        depth, after = 0, ""
        for j in range(s.find("{"), len(s)):
            depth += {"{": 1, "}": -1}.get(s[j], 0)
            if depth == 0:
                after = s[j + 1:]                      # what follows the type: a declarator makes it a variable
                break
        if _ID.search(after.replace(";", "")):
            return Seg(start + 1, end + 1, "data", _data_name(s), tuple(ns), s.startswith("static"))
        return Seg(start + 1, end + 1, "decl", " ".join(s.split()[:3]), tuple(ns))
    if mode == "init":
        return Seg(start + 1, end + 1, "data", _data_name(s), tuple(ns), s.startswith("static"))
    if re.match(r"(class|struct|union|enum)\s+\w+\s*;", s) or s.startswith("extern"):
        return Seg(start + 1, end + 1, "decl", " ".join(s.split())[:60], tuple(ns))
    k = s.find("(")
    if _top_eq(s):
        return Seg(start + 1, end + 1, "data", _data_name(s), tuple(ns), s.startswith("static"))
    if k >= 0:
        inside = s[k + 1:s.rfind(")")]
        if _is_prototype(inside) or re.match(r"\s*[A-Z_][A-Z0-9_]*\s*\(", s):
            return Seg(start + 1, end + 1, "decl", " ".join(s.split())[:60], tuple(ns))
        return Seg(start + 1, end + 1, "data", _data_name(s), tuple(ns), s.startswith("static"))
    if len(_ID.findall(s)) >= 2:
        return Seg(start + 1, end + 1, "data", _data_name(s), tuple(ns), s.startswith("static"))
    return Seg(start + 1, end + 1, "decl", s[:60], tuple(ns))


class Item:
    """An outline row: lines first..last, a kind (func, data, reg, include, other), the compiled
    functions it holds, and the namespace it sits in."""
    __slots__ = ("first", "last", "kind", "name", "ns", "units", "static", "core")

    def __init__(self, first, last, kind, name, ns, static=False):
        self.first, self.last, self.kind, self.name, self.ns, self.static = first, last, kind, name, ns, static
        self.units = []
        self.core = (first, last)        # the statement itself, without its comments and trailing blanks


_LEAD = ("comment", "pragma")


def _pragma_pairs(raw, seg):
    """A `#pragma` that sets something until it is set back (not `argsused`, which is for the next
    function only): its other half follows the function."""
    t = raw[seg.first - 1].strip()
    return seg.kind == "pragma" and "argsused" not in t


def _brackets_pragma(segs, j, raw):
    """An `#ifdef __BORLANDC__` or `#endif` line next to a `#pragma`: part of it."""
    if segs[j].kind != "pp" or not re.match(r"#\s*(if|ifdef|ifndef|else|endif)\b", raw[segs[j].first - 1].strip()):
        return False
    return any(0 <= q < len(segs) and segs[q].kind == "pragma" for q in (j - 1, j + 1))


def items(text):
    """The file as outline items, in source order, covering every line exactly once."""
    raw = text.split("\n")
    segs = segments(text)
    taken = [None] * len(segs)
    out = []
    # the include block: from the first #include to the last one before any code
    inc = [k for k, s in enumerate(segs) if s.kind == "include"]
    if inc:
        a = inc[0]
        b = a
        k = a
        while k < len(segs) and segs[k].kind in ("include", "pp", "pragma", "comment", "blank"):
            if segs[k].kind == "include":
                b = k
            k += 1
        for k in range(a, b + 1):
            taken[k] = "include"
        it = Item(segs[a].first, segs[b].last, "include", "%d includes" % sum(1 for s in segs[a:b + 1] if s.kind == "include"), segs[a].ns)
        it.core = (it.first, it.last)
        out.append((a, b, it))
    for k, s in enumerate(segs):
        if s.kind not in ("func", "reg", "data") or taken[k]:
            continue
        # back over the comment block, `//@` marker, `#pragma` lines and single blank lines above it
        a = k
        j = k - 1
        while j >= 0 and not taken[j] and segs[j].ns == s.ns:
            if segs[j].kind in _LEAD or _brackets_pragma(segs, j, raw):
                a = j
            elif segs[j].kind == "blank" and j > 0 and segs[j - 1].kind != "blank":
                pass                                    # one blank line inside the block; two end it
            else:
                break
            j -= 1
        while a < k and segs[a].kind == "blank":
            a += 1
        lead_pragma = any(_pragma_pairs(raw, segs[q]) for q in range(a, k))
        b = k
        if lead_pragma:
            # the closing half of a pragma pair: right after the closing brace (a blank line allowed)
            j, seen = k + 1, False
            while j < len(segs) and not taken[j]:
                if segs[j].kind == "pragma" or _brackets_pragma(segs, j, raw):
                    seen = seen or segs[j].kind == "pragma"
                    b = j
                elif segs[j].kind == "blank" and not seen:
                    pass
                else:
                    break
                j += 1
            if not seen:
                b = k
        kind = {"func": "func", "reg": "reg", "data": "data"}[s.kind]
        it = Item(segs[a].first, segs[b].last, kind, s.name, s.ns, s.static)
        it.core = (s.first, s.last)
        for q in range(a, b + 1):
            taken[q] = kind
        out.append((a, b, it))
    # what is left: "other", namespace lines kept on their own
    k = 0
    while k < len(segs):
        if taken[k]:
            k += 1
            continue
        if segs[k].kind in ("open", "close"):
            it = Item(segs[k].first, segs[k].last, "other", segs[k].name, segs[k].ns)
            taken[k] = "other"
            out.append((k, k, it))
            k += 1
            continue
        j = k
        if segs[k].kind == "blank":                     # blank lines: the spacing after the item before
            while j + 1 < len(segs) and not taken[j + 1] and segs[j + 1].kind == "blank":
                j += 1
        else:
            while j + 1 < len(segs) and not taken[j + 1] and segs[j + 1].kind not in ("open", "close"):
                j += 1
        names = [s.name for s in segs[k:j + 1] if s.kind in ("func", "decl", "pp", "data", "include") and s.name]
        bodies = [s.name for s in segs[k:j + 1] if s.kind == "func"]
        name = ", ".join((bodies or names)[:3]) + (" ..." if len(bodies or names) > 3 else "")
        if not name:
            name = "(comment)" if any(s.kind == "comment" for s in segs[k:j + 1]) else "(%s)" % segs[k].kind
        it = Item(segs[k].first, segs[j].last, "other", name, segs[k].ns)
        it.static = any(s.static for s in segs[k:j + 1])
        if all(s.kind == "blank" for s in segs[k:j + 1]):
            it.kind = "blank"
        for q in range(k, j + 1):
            taken[q] = "other"
        out.append((k, j, it))
        k = j + 1
    out.sort(key=lambda r: r[0])
    # blank lines left over join the item before them, so every item ends with its own spacing
    merged = []
    for a, b, it in out:
        if it.kind == "blank" and merged:
            merged[-1].last = it.last
            continue
        if it.kind == "blank":
            it.kind, it.name = "other", "(blank)"
        merged.append(it)
    return merged


def attach(its, units, path):
    """Give each item the compiled functions whose first line record lies in its statement.  Returns
    the functions that lie in no item's text (from headers, or with no line record)."""
    path = os.path.abspath(path)
    starts = [it.first for it in its]
    import bisect
    rest = []
    for u in units:
        if not u.line or not u.line[0] or os.path.abspath(u.line[0]) != path:
            rest.append(u)
            continue
        k = bisect.bisect_right(starts, u.line[1]) - 1
        if k < 0 or its[k].last < u.line[1]:
            rest.append(u)
            continue
        its[k].units.append(u)
    for it in its:
        it.units.sort(key=lambda u: (u.line[1], u.off))
        if it.kind in ("other", "data", "include") and it.units:
            it.kind = "macro"                           # a macro that emits code where it stands (`ForceLink(x);`)
        elif it.kind == "func" and not it.units:
            it.kind = "other"                           # an inline helper: no code of its own
            it.name = "%s%s (no code of its own)" % ("static " if it.static else "", it.name)
    return rest


# --- compiling a file the way `ssm tu` does ------------------------------------------------------


def compile_file(cfg, src, slot, label_of):
    """Compile one file into the tu scratch (as `ssm tu`).  -> (object or None, log)."""
    prefix = [bcc.prefix_up(cfg, 2 * slot), bcc.prefix_up(cfg, 2 * slot + 1)]
    out = os.path.join(cfg.work, "tu", label_of(cfg, src) + ".obj")
    obj, log, _ = bcc.compile_pair(cfg, src, prefix, out=out)
    return obj, log


def judge(cfg, src, obj, image, symbols, label_of):
    """The `ssm tu` verdicts for one compiled file: its scan result."""
    match.forget_files()                                # the text may have changed since it was last read here
    return scanmod.scan(cfg.exe, [obj], seeds=symbols, root=os.path.join(cfg.work, "tu"), image=image,
                        sources={label_of(cfg, src): src})


def own_units(res):
    return [u for u in res["units"] if u.is_code and not u.sec.virtual]


def _va(u):
    return "0x%08x" % u.va if u.va is not None else "    ?     "


def format_outline(its, rest, path, out, near=None):
    """The outline as text lines; returns the address-run count.  `near`: show only the items within
    three of these (by index), the rest as `...`."""
    rows = []                                           # per item, its lines
    prev, runs, nf, behind = None, 0, 0, 0
    for it in its:
        u = it.units[0] if it.units else None
        mark = ""
        if it.kind in ("func", "reg") and u is not None and u.va is not None:
            nf += 1
            if prev is None or u.va < prev:
                runs += 1
                if prev is not None:
                    mark = "   < out of address order (after 0x%08x)" % prev
                    behind += 1
            prev = u.va
        ns = "".join("%s::" % n.split()[-1] for n in it.ns if n.split()[-1] not in ("namespace", "\"C\""))
        if u is not None:
            name = asm.pretty(u.name)
            if it.kind == "reg":
                name = "%s -> %s" % (it.name, name)
            row = ["%5d-%-5d %-7s %s %-5s %5d  %s%s" % (it.first, it.last, it.kind, _va(u), u.status, u.size, name, mark)]
            row += ["%11s %-7s %s %-5s %5d  %s" % ("", "", _va(v), v.status, v.size, asm.pretty(v.name)) for v in it.units[1:]]
        else:
            label = (it.name if len(it.name) <= 90 else it.name[:87] + "...") + (" (static)" if it.static and it.kind == "data" else "")
            row = ["%5d-%-5d %-7s %s %-5s %5s  %s%s" % (it.first, it.last, it.kind, " " * 10, "", "", ns, label)]
        rows.append(row)
    show = None if near is None else {k + d for k in near for d in range(-3, 4)}
    lines = []
    for k, row in enumerate(rows):
        if show is None or k in show:
            lines += row
        elif lines[-1:] != ["  ..."]:
            lines.append("  ...")
    here = lambda u: u.line and u.line[0] and u.line[1] and os.path.abspath(u.line[0]) != os.path.abspath(path)
    hdr = [u for u in rest if here(u)]
    none = [u for u in rest if not here(u)]
    if hdr:
        by = Counter(os.path.basename(u.line[0]) for u in hdr)
        vas = [u.va for u in hdr if u.va is not None]
        lines.append("from headers: %d functions%s (%s)" % (len(hdr), " at 0x%08x..0x%08x" % (min(vas), max(vas)) if vas else "",
                                                          ", ".join("%s %d" % kv for kv in sorted(by.items()))))
    if none:
        lines.append("no source line: " + ", ".join("%s %s %s" % (asm.pretty(u.name), _va(u).strip(), u.status) for u in none[:8])
                     + (" (+%d more)" % (len(none) - 8) if len(none) > 8 else ""))
    lines.append("%s: %d items, %d functions with an address in %d address run%s (%d out of order)"
                 % (os.path.basename(path), len(its), nf, runs, "" if runs == 1 else "s", behind))
    out.write("\n".join(lines) + "\n")
    return runs


def outline_json(its, rest):
    row = lambda u: {"va": u.va, "status": u.status, "size": u.size, "name": u.name, "pretty": asm.pretty(u.name),
                     "line": u.line[1] if u.line else None}
    return {"items": [{"first": it.first, "last": it.last, "kind": it.kind, "name": it.name, "ns": list(it.ns),
                       "static": it.static, "functions": [row(u) for u in it.units]} for it in its],
            "elsewhere": [dict(row(u), file=u.line[0] if u.line else None) for u in rest]}


# --- the map: what of ours sits in a range of the original ---------------------------------------


def series_names(cfg):
    """The functions the header-static headers define, by plain name (`ssAxisSample`, `SSRunTimer::start`)."""
    names = set()
    for d in cfg.include:
        for h in SERIES_HEADERS:
            p = os.path.join(d, h)
            if not os.path.exists(p):
                continue
            with open(p, errors="replace") as f:
                try:
                    for s in segments(f.read()):
                        if s.kind == "func":
                            names.add(s.name)
                except ParseError:
                    pass
    return names


def plain_name(name):
    """A symbol as the series list names it: no anonymous namespace, `X::X` for a constructor."""
    p = re.sub(r"__UNNS__\w+::", "", asm.pretty(name))
    p = re.sub(r"(\w+)::<ctor>", r"\1::\1", p)
    return p.split("(")[0]


def same_code(image, a, b, size, own_data=False):
    """The original's bytes at a and b agree over size, relocated words and call targets compared by
    what they point at (a call's displacement depends on where it sits).  `own_data`: a relocated
    word may point elsewhere when both sides have one there (a header static's copy in another unit
    refers to that unit's own data: its constants, its timer, a constant laid after the function)."""
    if not (image.in_text(a) and image.in_text(b + size - 1)):
        return False
    x, y = image.bytes_at(a, size), image.bytes_at(b, size)
    k = 0
    while k < size:
        if image.is_reloc(a + k) or image.is_reloc(b + k):
            u, v = image.u32(a + k), image.u32(b + k)
            if u != v and not (own_data and image.is_reloc(a + k) and image.is_reloc(b + k)
                               and (not image.in_text(u) or u - a == v - b)):
                return False
            k += 4
            continue
        if x[k] in (0xE8, 0xE9) and k + 5 <= size and y[k] == x[k]:
            if a + k + 5 + image.i32(a + k + 1) == b + k + 5 + image.i32(b + k + 1):
                k += 5
                continue
        if x[k] != y[k]:
            return False
        k += 1
    return True


# --- the commands --------------------------------------------------------------------------------


def _tools():
    from . import cli                                   # cli imports this module; the helpers live there
    return cli


def _read(path):
    with open(path, newline="", encoding="latin-1") as f:
        return f.read()


def _lines(text):
    """The file as lines with their newlines, one per line `items` counts."""
    parts = text.split("\n")
    out = [p + "\n" for p in parts[:-1]]
    if parts[-1]:
        out.append(parts[-1])                            # a last line without a newline
    return out


class Judged:
    """One file compiled and judged as `ssm tu` judges it, read into outline items."""

    def __init__(self, cfg, path, obj, log, image, symbols):
        t = _tools()
        self.path, self.log, self.res, self.error, self.obj, self.cfg = path, log, None, None, obj, cfg
        self.text = _read(path)
        self.label = t.label_of(cfg, path)
        try:
            self.items = items(self.text)
        except ParseError as e:
            self.items, self.error = [], str(e)
        self.rest = []
        if obj is not None:
            self.res = judge(cfg, path, obj, image, symbols, t.label_of)
            self.units = own_units(self.res)
            self.rest = attach(self.items, self.units, path) if self.items else []
        else:
            self.units = []

    def verdicts(self):
        """symbol -> (status, address) for every function of the file."""
        return {u.name: (u.status, u.va) for u in self.units}

    def counts(self):
        return Counter(u.status for u in self.units)

    def summary(self):
        n = self.counts()
        return "%s: %d MATCH, %d REF, %d DIFF, %d LOST, %d EXTRA" % (
            os.path.basename(self.path), n[MATCH], n[REF], n[DIFF], n[LOST], n[EXTRA])


def judge_files(cfg, paths):
    """Compile files side by side (two wine prefixes each) and judge each in turn."""
    from concurrent.futures import ThreadPoolExecutor
    t = _tools()
    with ThreadPoolExecutor(len(paths)) as ex:
        built = list(ex.map(lambda kv: compile_file(cfg, kv[1], kv[0], t.label_of), enumerate(paths)))
    image = scanmod.pe.Image(cfg.exe)
    symbols = t.load_symbols(cfg)
    return [Judged(cfg, p, obj, log, image, symbols) for p, (obj, log) in zip(paths, built)], image


def reached_instances(o):
    """The virtual code segments (template instances, out-of-line inlines, compiler-generated
    members) an object's own code reaches, directly or through other instances of it: the ones it
    needs a copy of somewhere in the link.  The rest it defines only because a header declares them."""
    byname = {s.name: s for s in o.sections if s.virtual}
    seen, stack = set(), [s for s in o.sections if not s.virtual]
    while stack:
        for _, _, t, _ in stack.pop().fixups:
            n = t if isinstance(t, str) else (t.name if t.virtual else None)
            if n in byname and n not in seen:
                seen.add(n)
                stack.append(byname[n])
    return seen


def format_emitted(j, out):
    """`ssm outline FILE --emitted`: what the file's object emits besides the functions written in it:
    code from headers or with no line of its own (`_STCON0_`, a header's statics), and the template
    instances and compiler-generated members its code needs, each with size, and address and verdict
    where placed.  Which module of the link lays an instance out is link order (`ssm image FILE --why`)."""
    units = [u for u in j.res["units"] if u.is_code]
    objs = {id(u.obj): u.obj for u in units}
    reached = set()
    for o in objs.values():
        reached |= reached_instances(o)
    virt = [u for u in units if u.sec.virtual]
    td = [u for u in virt if u.name.startswith("@$xt$")]
    need = [u for u in virt if u.gname in reached and u not in td]
    spare = [u for u in virt if u.gname not in reached and u not in td]
    here = lambda u: u.line and u.line[0] and u.line[1] and os.path.abspath(u.line[0]) != os.path.abspath(j.path)
    rows = lambda us: sorted(us, key=lambda u: (u.va is None, u.va or 0, asm.demangle(u.name)))
    w = out.write
    if j.rest:
        w("code of its own segment with no line in %s (headers, compiler-generated): %d, %d bytes\n"
          % (os.path.basename(j.path), len(j.rest), sum(u.size for u in j.rest)))
        for u in rows(j.rest):
            w("  %s %-5s %5d  %s%s\n" % (_va(u), u.status, u.size, asm.demangle(u.name),
                                        "  (%s)" % os.path.basename(u.line[0]) if here(u) else ""))
    w("template instances and compiler-generated members its code reaches: %d, %d bytes\n"
      % (len(need), sum(u.size for u in need)))
    paired = by_content(j, [u for u in need if u.va is None])
    for u in rows(need):
        if u in paired:
            w("  0x%08x %-5s %5d  %s  (by content: the one unclaimed start of the unit's range with these bytes; "
              "state/ has no row)\n" % (paired[u], "BYTES", u.size, asm.demangle(u.name)))
            continue
        w("  %s %-5s %5d  %s\n" % (_va(u), u.status, u.size, asm.demangle(u.name)))
    w("also defined, reached by nothing of it (laid out only if another module needs them): %d, %d bytes; "
      "type descriptors: %d, %d bytes\n" % (len(spare), sum(u.size for u in spare), len(td), sum(u.size for u in td)))
    for line in destructor_check(j, need):
        w(line + "\n")


def by_content(j, units, cfg=None):
    """{unit: va} for the units of `units` (instances with no address: a virtual-thunk set, an out-of-line
    inline) whose bytes match at exactly one original function start that no row of state/ claims, inside
    the unit's range in state/ (its first placed function to the next function of another source module;
    template instances between count with it).  A report only: state/ is not changed."""
    from .config import Config
    from .match import check
    if not units:
        return {}
    cfg = cfg or Config()
    rows = _state_rows(cfg)
    mine = [r for r in rows if r[3] == j.label]
    if not mine:
        return {}
    lo, end = min(r[0] for r in mine), max(r[0] + r[2] for r in mine)
    # to the next function of another module: the instances a module keeps follow its code
    hi = min([r[0] for r in rows if r[0] >= end and r[3] not in (j.label, "-")] + [end + 0x1000])
    claimed = {r[0] for r in rows}
    free = [s for s in scanmod.load_starts(cfg.functions) if lo <= s < hi and s not in claimed]
    img = j.res["image"]
    out, used = {}, set()
    for u in units:
        if u.size < 4:
            continue
        hits = [s for s in free if s not in used and check(img, u, s)]
        if len(hits) == 1:
            out[u] = hits[0]
            used.add(hits[0])
    return out


_CDTOR = re.compile(r"\$b(dtr|ctr)\$")


def _state_rows(cfg):
    """state/functions.tsv's placed rows -> [(va, status, size, module, symbol)], or []."""
    fp = os.path.join(cfg.state, "functions.tsv")
    if not os.path.exists(fp):
        return []
    return [r[:5] for r in _tools().read_state(fp) if r[0] is not None]


def _empty_body(text, it):
    """Whether item `it` (a function) has an empty body: `{}` with nothing but blanks and comments inside."""
    body = "".join(_lines(text)[it.first - 1:it.last])
    if "{" not in body:
        return False
    inner = body[body.index("{") + 1:body.rindex("}")] if "}" in body else ""
    inner = re.sub(r"//[^\n]*|/\*.*?\*/", "", inner, flags=re.S)
    return not inner.strip()


def destructor_check(j, need, cfg=None, rows=None, starts=None):
    """The explicit-destructor question (15 fixes of the history added or removed `X::~X() {}`): for each constructor or
    destructor the object emits as compiler-generated or header inline code that its own code reaches, whether the
    original has code where it would sit; for each destructor the source defines explicitly and empty, whether its
    matched neighbours leave room for it.  From the object and state/ only -> [lines]."""
    from .config import Config
    cfg = cfg or Config()
    rows = _state_rows(cfg) if rows is None else rows
    starts = scanmod.load_starts(cfg.functions) if starts is None else starts
    claimed = {r[0] for r in rows}
    mine = [r for r in rows if r[3] == j.label]
    out = ["constructors and destructors (the explicit-destructor question):"]
    lo = min((r[0] for r in mine), default=None)
    hi = max((r[0] + r[2] for r in mine), default=None)
    if lo is not None:
        free = [s for s in starts if lo <= s < hi + 0x40 and s not in claimed]
        out.append("  this unit in state/: 0x%08x-0x%08x (%d functions); original function starts no module claims in it "
                   "(and 0x40 bytes past its end): %s" % (lo, hi, len(mine), ", ".join("0x%08x" % s for s in free[:8])
                                                           + (" .." if len(free) > 8 else "") if free else "none"))
    else:
        free = []
        out.append("  this unit has no placed function in state/: where its code sits is not known")
    gen = [u for u in need if _CDTOR.search(u.name)]
    if not gen:
        out.append("  generated or inline constructors and destructors its code reaches: none")
    for u in sorted(gen, key=lambda u: asm.demangle(u.name)):
        what = ("no line record: compiler-generated or a template's" if not u.line or not u.line[0]
                else "an inline of %s" % os.path.basename(u.line[0]))
        if u.va is not None:
            inside = lo is not None and lo <= u.va < hi + 0x40
            out.append("  %s (%s, %d bytes): %s at 0x%08x: the original has this code there (%s)" % (
                asm.demangle(u.name), what, u.size, u.status, u.va, "in this unit's range" if inside else
                "another module's place: laid out by the first module in link order that needs it"))
        elif free:
            out.append("  %s (%s, %d bytes): not placed; unclaimed original code in the unit's range (%s): look there "
                       "(`ssm target 0x%08x`): if it is this body, the original emits it in this unit"
                       % (asm.demangle(u.name), what, u.size, ", ".join("0x%08x" % s for s in free[:3]), free[0]))
        else:
            out.append("  %s (%s, %d bytes): not placed, and no unclaimed original code in the unit's range: the "
                       "original lays it out in another module (the first in link order that needs it) or has an "
                       "explicit one elsewhere" % (asm.demangle(u.name), what, u.size))
    by_item = {}
    for it in j.items:
        if it.kind == "func" and "~" in (it.name or "") and _empty_body(j.text, it):
            by_item[it] = it.units
    if not by_item:
        out.append("  destructors defined explicitly and empty in the source: none")
    funcs = sorted([(u.va, u.size, u.name) for u in j.units if u.va is not None])
    for it, us in by_item.items():
        u = us[0] if us else None
        if u is None:
            out.append("  %s (lines %d-%d, explicit and empty): no code of its own in the object" % (it.name, it.first, it.last))
            continue
        if u.va is not None and u.status in (MATCH, REF):
            out.append("  %s (lines %d-%d, explicit and empty): %s at 0x%08x: the original has it as written"
                       % (it.name, it.first, it.last, u.status, u.va))
            continue
        # the matched neighbours in the file's order
        k = j.units.index(u) if u in j.units else -1
        prev = next((x for x in reversed(j.units[:k]) if x.va is not None and x.status == MATCH), None) if k >= 0 else None
        nxt = next((x for x in j.units[k + 1:] if x.va is not None and x.status == MATCH), None) if k >= 0 else None
        if prev is not None and nxt is not None and nxt.va > prev.va:
            room = nxt.va - (prev.va + prev.size)
            say = ("%d bytes between %s (ends 0x%08x) and %s (0x%08x): %s" % (
                room, asm.pretty(prev.name), prev.va + prev.size, asm.pretty(nxt.name), nxt.va,
                "room for its %d bytes" % u.size if room >= u.size else "no room for its %d bytes: the original has no "
                "explicit destructor here (remove it; the compiler generates one where it is needed)" % u.size))
        else:
            say = "no matched neighbour on %s: the room cannot be told" % ("either side" if prev is None and nxt is None
                                                                            else "one side")
        out.append("  %s (lines %d-%d, explicit and empty): %s%s; %s" % (
            it.name, it.first, it.last, u.status, " at 0x%08x" % u.va if u.va is not None else "", say))
    out.append("  not told by this: whether the original wrote a destructor at all where the bytes agree (an explicit "
               "empty one and the generated one compile alike), nor which module lays out a generated one (link order: "
               "`ssm image FILE --why`)")
    return out


def cmd_outline(cfg, a):
    src = os.path.abspath(a.file)
    (j,), _ = judge_files(cfg, [src])
    if j.error:
        print("ssm outline: cannot read %s: %s" % (os.path.relpath(src), j.error))
        return 2
    if j.res is None:
        print(j.log.strip() or "compile failed")
        print("(no addresses: the file does not compile)")
    if getattr(a, "placement", False):
        # only the items not at their place inside the module (with --emitted: the virtual segments among
        # them; with --json: as JSON)
        from . import place
        recs = []
        line = _tools().place_line(cfg, src, j.obj, j.res["units"], recs) if j.res is not None else None
        rec = recs[0] if recs and recs[0] is not None else None
        listed = [it for it in (rec["listed"] if rec else []) if not getattr(a, "emitted", False) or it.kind == "virt"]
        if a.json:
            import json
            print(json.dumps({"file": os.path.relpath(src, cfg.root), "placement": [
                {"name": it.name, "pretty": it.pretty, "kind": it.kind, "cause": it.cause, "fix": it.fix, "size": it.size,
                 "our_offset": it.off, "original_offset": it.oo, "original": it.va} for it in listed]}, indent=1))
            return 0
        if not listed:
            print("%s: every %sitem at its place inside the module" % (
                os.path.basename(src), "virtual " if getattr(a, "emitted", False) else ""))
            return 0
        print(line)
        for l in place.item_lines(dict(rec, listed=listed)):
            print("  " + l)
        return 0
    if getattr(a, "emitted", False) and j.res is not None:
        import sys
        format_emitted(j, sys.stdout)
        return 0
    if a.json:
        import json
        print(json.dumps(dict(outline_json(j.items, j.rest), file=os.path.relpath(src, cfg.root)), indent=1))
        return 0
    import sys
    format_outline(j.items, j.rest, src, sys.stdout)
    rel = os.path.relpath(src, cfg.root)
    if j.res is not None:
        from . import place
        recs = []
        line = _tools().place_line(cfg, src, j.obj, j.res["units"], recs)
        if line:
            print(line)
            if recs and recs[0] is not None:
                for l in place.item_lines(recs[0]):
                    print("  " + l)
    limit = stcon(j) if j.res is not None else None
    cmds = order_moves(j.items, rel, limit)
    past = past_stcon(j.items, limit)
    if a.order:
        if not cmds:
            print("%s is in address order: nothing to move" % os.path.basename(src))
        else:
            print("the moves that put it in address order (the longest run already in order stays; run them in this order,"
                  " reading each one's report):")
            for c, name in cmds:
                print("  %-80s # %s" % (c, name))
            print("or all at once: bin/ssm move %s %s %s" % (rel, rel, " ".join(c.split()[4] for c, _ in cmds)))
            print("the plan is for the file as it is now: a move that needs --with (statics carried) or changes a verdict "
                  "can change the rest; each `ssm move FILE FILE` prints the next step after it runs")
    elif cmds:
        print("%d function%s to move for address order: `bin/ssm outline %s --order` prints the commands"
              % (len(cmds), "" if len(cmds) == 1 else "s", rel))
    for va, it in past:
        print("not by a move: %s (0x%08x, lines %d-%d) %s" % (asm.pretty(it.units[0].name), va, it.first, it.last,
                                                             PAST_STCON % limit))
    return 0


PAD = 4                 # bytes between two functions that are only alignment


def _ago(t):
    import time
    s = int(time.time() - t)
    return "%dm" % (s // 60) if s < 3600 else "%dh %02dm" % (s // 3600, s % 3600 // 60) if s < 86400 else "%dd" % (s // 86400)


def current_rows(cfg, fresh, jobs=None):
    """(rows, how): every function of ours with an address, as (va, status, size, file, symbol).

    By default state/functions.tsv with the files compiled since it was written judged again as
    `ssm tu` judges them (a second or two); `fresh` is the whole-tree scan `scan --check` makes."""
    import time
    t = _tools()
    t0 = time.time()
    sources = cfg.sources()
    built = bcc.build(cfg, sources, jobs)
    labels = {t.label_of(cfg, s): s for s in sources}
    if fresh:
        image = scanmod.pe.Image(cfg.exe)
        objs = [r[0] for r in built.values() if r[0]]
        res, _ = scanmod.whole(cfg, objs, jobs, image=image, sources=labels)
        state = t.state_rows(cfg, t.rows(res["units"]))
        return [r[:5] for r in state if r[0] is not None], "a whole-tree scan just now (%.0fs)" % (time.time() - t0)
    fp = os.path.join(cfg.state, "functions.tsv")
    if not os.path.exists(fp):
        raise SystemExit("ssm map: no state/functions.tsv; run `ssm map --fresh` (or `ssm scan`)")
    pending, _ = t.changed_since_state(cfg, built)
    changed = {t.label_of(cfg, s): s for s in pending}
    out = [r[:5] for r in t.read_state(fp) if r[0] is not None and r[3] not in changed
           and ("/" not in r[3] or r[3] in labels)]                # a file since deleted has nothing here
    image = scanmod.pe.Image(cfg.exe)
    symbols = t.load_symbols(cfg)
    for label, src in sorted(changed.items()):
        obj = built[src][0]
        if obj is None:
            continue
        res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=cfg.obj, image=image, sources={label: src})
        best = {}
        for u in own_units(res):
            if u.va is not None and (u.va not in best or t.RANK[u.status] > t.RANK[best[u.va].status]):
                best[u.va] = u
        out += [(u.va, u.status, u.size, label, u.name) for u in best.values()]
    how = "state/functions.tsv (written %s ago)" % _ago(os.path.getmtime(fp))
    if changed:
        how += " and %d file%s compiled since, judged now: %s" % (len(changed), "" if len(changed) == 1 else "s",
                                                              ", ".join(sorted(changed)[:6]) + (" ..." if len(changed) > 6 else ""))
    else:
        how += "; no file changed since"
    return sorted(out), how


def cmd_map(cfg, a):
    lo, hi = int(a.lo, 16), int(a.hi, 16)
    if hi <= lo:
        print("ssm map: give LO below HI")
        return 2
    t = _tools()
    allrows, how = current_rows(cfg, a.fresh, a.jobs)
    image = scanmod.pe.Image(cfg.exe)
    starts = scanmod.load_starts(cfg.functions)
    series = series_names(cfg)
    rank = t.RANK
    by = {}
    for va, st, size, mod, name in allrows:
        by.setdefault(va, []).append((rank[st], st, size, mod, name))
    vas = sorted(by)
    # one matched copy of each series function, to recognise the unclaimed ones by their bytes
    model = {}
    for va in vas:
        for _, st, size, mod, name in by[va]:
            p = plain_name(name)
            if st == MATCH and p in series and p not in model:
                model[p] = (va, size)
    import bisect
    known = sorted(set(vas) | set(starts))

    def orig_end(va, size, st):
        if st == MATCH:
            return va + size
        k = bisect.bisect_right(known, va)                  # the original's function: up to the next start
        return known[k] if k < len(known) else va + size

    def show_gap(a_, b_, prev_series):
        """An unclaimed stretch: its size and the original's function starts in it, a series function
        among them recognised by its bytes.  Returns whether it ends in a series."""
        blob = image.bytes_at(a_, b_ - a_)
        if b_ - a_ < PAD or not blob.strip(b"\x90\xcc\x00"):
            return prev_series                              # alignment only
        inside = [s for s in starts if a_ <= s < b_]
        kinds = [(s, ([p for p, (mva, msize) in model.items() if same_code(image, s, mva, msize, True)] or [None])[0]) for s in inside]
        ser = [p for _, p in kinds if p]
        tag = ("  series: %s" % ", ".join(ser) + ("  <- unit start" if not prev_series else "")) if ser else ""
        what = ("%d function start%s: %s" % (len(kinds), "" if len(kinds) == 1 else "s",
                                             ", ".join("0x%08x" % s for s, _ in kinds[:6]) + (" ..." if len(kinds) > 6 else ""))
                if kinds else "no function starts in it (the tail of the function before, or data)")
        print("%-10s %5d  %-5s  unclaimed: %s%s" % ("0x%08x" % a_, b_ - a_, "----", what, tag))
        return bool(kinds) and len(ser) == len(kinds)

    print("map 0x%08x..0x%08x from %s" % (lo, hi, how))
    print("%-10s %5s  %-5s  %-40s %s" % ("address", "size", "", "file", "function"))
    k = bisect.bisect_left(vas, lo)
    if k > 0 and orig_end(vas[k - 1], by[vas[k - 1]][0][2], max(by[vas[k - 1]])[1]) > lo:
        k -= 1                                              # a function that starts before the range and runs into it
    labels = {t.label_of(cfg, s): s for s in cfg.sources()}
    reached = {}

    def instances_of(label):
        """(the template instances a file's object reaches, those it defines), by symbol."""
        if label not in reached:
            from . import omf
            reached[label] = (set(), set())
            if label in labels:
                try:
                    for o in omf.load(cfg.obj_for(labels[label])):
                        reached[label][0].update(reached_instances(o))
                        reached[label][1].update(s.name for s in o.sections if s.virtual)
                except (OSError, ValueError, IndexError):
                    pass
        return reached[label]

    last_tpl = [None]                                    # the template class of the last instance named
    cursor, prev_series, files, order = lo, False, Counter(), []
    while k < len(vas) and vas[k] < hi:
        va = vas[k]
        row = sorted(by[va], reverse=True)
        if row[0][3] == "-" and len({r[4] for r in row if r[0] == row[0][0]}) > 1:
            # one template body matched for many types: name it by the type the file around it instantiates
            near = next((r[3] for q in range(k - 1, max(-1, k - 400), -1) for r in by[vas[q]] if "/" in r[3]), None)
            reach, defs = instances_of(near)
            cands = [r for r in row if r[0] == row[0][0]]
            cls = lambda n: n.split("%@")[0]
            # the file's code calls it; else it defines it (the first definer in link order keeps an
            # instance another file calls), of the class named just before; else any it defines
            pick = (next((r for r in cands if r[4] in reach), None)
                    or next((r for r in cands if r[4] in defs and cls(r[4]) == last_tpl[0]), None)
                    or next((r for r in cands if r[4] in defs), None))
            if pick is not None:
                row.remove(pick)
                row.insert(0, pick)
        _, st, size, mod, name = row[0]
        if mod == "-":
            last_tpl[0] = name.split("%@")[0]
        if va > cursor:
            prev_series = show_gap(cursor, va, prev_series)
        p = plain_name(name)
        is_series = p in series
        tag = ""
        if is_series:
            tag = "  series" + ("  <- unit start" if not prev_series else "")
        elif name in ("_STCON0_", "_STDES0_"):
            tag = "  <- unit end"
        more = "  (+%d at this address: %s)" % (len(row) - 1, ", ".join(sorted({r[3] for r in row[1:]}))[:60]) if len(row) > 1 else ""
        print("0x%08x %5d  %-5s  %-40s %s%s%s" % (va, size, st, mod, asm.pretty(name), tag, more))
        prev_series = is_series
        files[mod] += 1
        if not order or order[-1] != mod:
            order.append(mod)
        cursor = max(cursor, orig_end(va, size, st))
        k += 1
    if cursor < hi:
        show_gap(cursor, hi, prev_series)
    runs = Counter(order)
    print("per file (a run is a stretch of the range no other file's function interrupts):")
    for mod, n in sorted(files.items(), key=lambda kv: -kv[1]):
        print("  %-48s %4d function%s  %d run%s" % (mod, n, " " if n == 1 else "s", runs[mod], "" if runs[mod] == 1 else "s"))
    return 0


# --- move ----------------------------------------------------------------------------------------


class Block:
    """An item with its text, as it is carried from one file to another (or to another place in one)."""
    __slots__ = ("item", "text", "moved", "lead", "notes", "glue")

    def __init__(self, item, text, moved=False):
        self.item, self.text, self.moved = item, text, moved
        self.lead = False                  # place() put a blank line in front of it
        self.notes = []                    # what travels with it, for the plan
        self.glue = None                   # [(open|close, name)]: namespace lines place() wrote around a moved block

    def va(self):
        u = self.item.units[0] if self.item.units else None
        return u.va if u is not None and self.item.kind == "func" else None

    def describe(self):
        it = self.item
        if it.units:
            return asm.pretty(it.units[0].name)
        what = {"include": "the include block"}.get(it.kind, "%s %s" % (it.kind, " ".join(it.name.split())))
        return what if len(what) <= 60 else what[:57] + "..."


def blocks_of(j, its=None):
    its = j.items if its is None else its
    L = _lines(j.text)
    out = [Block(it, "".join(L[it.first - 1:it.last])) for it in its]
    if "".join(b.text for b in out) != j.text:
        raise ParseError("the items of %s do not add up to the file" % os.path.basename(j.path))
    return out


def _named(u, what):
    if what.lower().startswith("0x"):
        try:
            return u.va == int(what, 16)
        except ValueError:
            return False
    p = asm.pretty(u.name)
    return what in (u.name, p, p.split("::")[-1], plain_name(u.name))


def select(j, whats):
    """The items of SRC the arguments name -> (items, problems).  A name must name one function."""
    picked, problems = [], []
    funcs = [it for it in j.items if it.units]
    for w in whats:
        m = re.fullmatch(r"(?:0x)?([0-9a-fA-F]{6,8})-(?:0x)?([0-9a-fA-F]{6,8})", w)
        if m:
            lo, hi = int(m.group(1), 16), int(m.group(2), 16)
            hit = [it for it in funcs if it.kind == "func" and it.units[0].va is not None and lo <= it.units[0].va <= hi]
            if not hit:
                problems.append("no function of %s starts in %s" % (os.path.basename(j.path), w))
            picked += hit
            continue
        if w.lower().startswith("0x"):
            va = int(w, 16)
            hit = [it for it in funcs if any(u.va == va for u in it.units)]
            other = [u for u in j.rest if u.va == va]
        else:
            hit = [it for it in funcs if any(_named(u, w) for u in it.units)]
            other = [u for u in j.rest if _named(u, w)]
        if not hit:
            problems.append("%r names no function of %s%s" % (w, os.path.basename(j.path), (
                ": %s comes from %s, not from this file's text" % (asm.pretty(other[0].name), os.path.basename(other[0].line[0])
                                                                    if other[0].line and other[0].line[1] else "the compiler"))
                if other else ""))
        elif len(hit) > 1:
            problems.append("%r names %d functions (name one by its address): %s" % (w, len(hit), "; ".join(
                "%s %s lines %d-%d" % (asm.pretty(it.units[0].name), _va(it.units[0]).strip(), it.first, it.last) for it in hit)))
        elif hit[0].kind not in ("func", "reg"):
            problems.append("%s is emitted by the %s at lines %d-%d (%s): move that by hand"
                            % (w, "registration macro" if hit[0].kind == "reg" else "macro", hit[0].first, hit[0].last, hit[0].name))
        else:
            picked += hit
    seen, out = set(), []
    for it in picked:
        if id(it) not in seen:
            seen.add(id(it))
            out.append(it)
    return out, problems


def _ends_blank(text):
    ls = text.split("\n")
    return len(ls) >= 3 and ls[-1] == "" and not ls[-2].strip()


# --- namespace blocks around a moved function ---------------------------------------------------
# Every item's `ns` is the namespace in effect just before it: for the line that opens a block that is
# the outer one, for the line that closes it the inner one.  A glue block (written by place()) keeps
# the same rule.


_OPEN = re.compile(r'(namespace\b.*|extern "C") \{$')
_CLOSE = re.compile(r'\} (namespace\b.*|extern "C")$')


def ns_ops(b):
    """The namespace lines a block is: [("open"|"close", name)], [] for anything else."""
    if b.glue is not None:
        return b.glue
    it = b.item
    if it.kind != "other" or it.units:
        return []
    m = _OPEN.match(it.name)
    if m:
        return [("open", m.group(1))]
    m = _CLOSE.match(it.name)
    if m and it.ns and it.ns[-1] == m.group(1):
        return [("close", m.group(1))]
    return []


def _ns_after(b):
    ns = b.item.ns
    for op, name in ns_ops(b):
        ns = ns + (name,) if op == "open" else ns[:-1]
    return ns


def _ns_at(blocks, idx):
    """The namespace in effect at a place in the list (before blocks[idx])."""
    if idx < len(blocks):
        return blocks[idx].item.ns
    return _ns_after(blocks[-1]) if blocks else ()


def _glue_text(ops, lead):
    return ("\n" if lead else "") + "".join(("} // %s\n\n" % n) if op == "close" else ("%s {\n\n" % n) for op, n in ops)


def _glue(ns_from, ns_to, lead=False):
    """A block of namespace lines that goes from one namespace to another, or None when they are the same."""
    k = 0
    while k < min(len(ns_from), len(ns_to)) and ns_from[k] == ns_to[k]:
        k += 1
    ops = [("close", n) for n in reversed(ns_from[k:])] + [("open", n) for n in ns_to[k:]]
    if not ops:
        return None
    b = Block(Item(0, 0, "other", " ".join("%s %s" % (op, n) for op, n in ops), ns_from), _glue_text(ops, lead), True)
    b.glue, b.lead = ops, lead
    return b


def tidy_ns(blocks, before):
    """Namespace lines that a move left meaningless, taken out: a block closed and opened again with
    nothing between (`} // namespace X` then `namespace X {`), and a block opened and closed with
    nothing in it.  Lines that stood back to back before the move (`before`: pairs of item ids) are left
    as they were.  -> the blocks of the file's own text that were taken out (glue blocks are rewritten)."""
    out, removed = [], []
    k = 0
    while k < len(blocks):
        if not ns_ops(blocks[k]):
            out.append(blocks[k])
            k += 1
            continue
        j = k
        while j < len(blocks) and ns_ops(blocks[j]):
            j += 1
        run = blocks[k:j]
        stack, dead = [], set()                       # stack of (block index in run, op index); dead: those cancelled
        for bi, b in enumerate(run):
            for oi, (op, name) in enumerate(ns_ops(b)):
                if stack:
                    pb, po = stack[-1]
                    pop, pname = ns_ops(run[pb])[po]
                    old = run[pb].glue is None and b.glue is None and (id(run[pb].item), id(b.item)) in before
                    if pname == name and pop != op and not old:
                        stack.pop()
                        dead.update({(pb, po), (bi, oi)})
                        continue
                stack.append((bi, oi))
        for bi, b in enumerate(run):
            ops = ns_ops(b)
            left = [o for oi, o in enumerate(ops) if (bi, oi) not in dead]
            if len(left) == len(ops):
                out.append(b)
            elif b.glue is not None:
                if left:
                    b.glue, b.item.name = left, " ".join("%s %s" % o for o in left)
                    b.text = _glue_text(left, b.lead)
                    out.append(b)
            else:
                removed.append(b)
        k = j
    blocks[:] = out
    return removed


def adjacent(blocks):
    """The pairs of items that stand back to back in a list (for tidy_ns)."""
    return {(id(a.item), id(b.item)) for a, b in zip(blocks, blocks[1:])}


def place(dest, moving, after=None, at_end=False):
    """Insert the moving blocks into dest's list.  -> problems (the caller writes nothing when there are any)."""
    problems = []
    inc = [k for k, b in enumerate(dest) if b.item.kind == "include"]
    anchor = None
    if after:
        hit = [k for k, b in enumerate(dest) if b.item.units and any(_named(u, after) for u in b.item.units)]
        if len(hit) != 1:
            return ["--after %r names %d functions of DEST; it must name one (a name, or 0xVA)" % (after, len(hit))]
        anchor = hit[0]
    order = sorted(moving, key=lambda b: (b.va() is None, b.va() or 0)) if not (after or at_end) else list(moving)
    for b in order:
        if after:
            idx = anchor + 1
            anchor = idx                                   # the next one goes after this one: SRC's order is kept
        elif at_end:
            idx = len(dest)
        elif b.va() is None:
            problems.append("%s has no address: give --after NAME or --at-end" % b.describe())
            continue
        else:
            idx = next((k for k, d in enumerate(dest) if d.va() is not None and d.va() > b.va()), None)
            if idx is None:
                fn = [k for k, d in enumerate(dest) if d.item.kind == "func"]
                idx = fn[-1] + 1 if fn else len(dest)
        if b.item.kind == "reg" and not at_end:
            # a registration macro defines a static as well (the class's TaggedClass): it goes after the
            # statics that follow the function before it, which keep their place in _DATA (ssShellScreens.cpp)
            while idx < len(dest) and dest[idx].item.kind == "data" and not dest[idx].moved:
                idx += 1
            if after:
                anchor = idx
        if inc and idx <= inc[0]:
            idx = inc[0] + 1                               # never above the include block
        # Between two functions there can be namespace lines (`}` then `namespace X {`): every place
        # among them is the same place in the code, so take the one in the function's own namespace;
        # failing that, the same just after the function before it (by address, or the --after one).
        # With none in its namespace, the place that needs the fewest namespace lines written around it.
        def cost(p):
            ns, mine, c = _ns_at(dest, p), b.item.ns, 0
            while c < min(len(ns), len(mine)) and ns[c] == mine[c]:
                c += 1
            return len(ns) + len(mine) - 2 * c

        def fits(at):
            lo = hi = at
            while lo > 0 and ns_ops(dest[lo - 1]) and not (inc and lo - 1 <= inc[0]):
                lo -= 1
            while hi < len(dest) and ns_ops(dest[hi]):
                hi += 1
            return min((cost(p), abs(p - at), p) for p in range(lo, hi + 1))
        fit = fits(idx)
        if fit[0] and not at_end:
            k = idx - 1
            while k >= 0 and dest[k].item.kind != "func":
                k -= 1
            if k >= 0 and k + 1 != idx:
                alt = fits(k + 1)
                if alt[0] < fit[0]:                        # only when it needs fewer lines
                    fit = alt
        idx = fit[2]
        ns = _ns_at(dest, idx)
        if not b.text.endswith("\n"):
            b.text += "\n"
        if (idx < len(dest) or ns != b.item.ns) and not _ends_blank(b.text):
            b.text += "\n"                                 # a blank line between it and what follows
        lead = False
        if idx > 0:
            prev = dest[idx - 1]
            if not prev.text.endswith("\n"):
                prev.text += "\n"
            lead = not _ends_blank(prev.text) and not prev.moved
        pre = _glue(ns, b.item.ns, lead)
        if pre is not None:
            # it leaves the namespace it lands in, and enters its own, and goes back after it
            post = _glue(b.item.ns, ns)
            dest.insert(idx, pre)
            idx += 1
            dest.insert(idx, post)                         # b goes in front of it
            b.notes.append("namespace lines around it: %s, then %s" % (
                ", ".join("%s %s" % o for o in pre.glue), ", ".join("%s %s" % o for o in post.glue)))
        elif lead:
            b.text = "\n" + b.text
            b.lead = True
        dest.insert(idx, b)
        if after:
            anchor = idx
    return problems


def _split(its, a, b, kind, name):
    """Lines a..b, inside one item, made an item of their own (the rest of that item stays as one or
    two items) -> the new item, or a problem (a string)."""
    k = next((k for k, it in enumerate(its) if it.first <= a <= it.last), None)
    if k is None or its[k].last < b:
        return "lines %d-%d are not inside one item" % (a, b)
    it = its[k]
    if it.units:
        return "lines %d-%d are part of %s, which emits code" % (a, b, it.name)

    def piece(f, l, kd, nm):
        p = Item(f, l, kd, nm, it.ns, it.static)
        p.core = it.core if f <= it.core[0] and it.core[1] <= l else (f, l)
        return p
    out = []
    if a > it.first:
        out.append(piece(it.first, a - 1, it.kind if it.core[1] < a else "other", it.name))
    mid = piece(a, b, kind, name)
    out.append(mid)
    if b < it.last:
        out.append(piece(b + 1, it.last, it.kind if it.core[0] > b else "other", it.name))
    its[k:k + 1] = out
    return mid


_MARKISH = re.compile(r"//\s*@|//\s*OPEN:")


def peel(j, its, picked):
    """A function's comment block cut off from it by a helper defined in between (a static inline, a
    `#define`, a struct, a static table): `items` gives the comment to the helper, the statement it
    stands above, so a move would carry the function and leave its comment.  The block is the
    function's when it holds a `//@` marker or an `// OPEN:` line or names the function; it then
    becomes an item of its own, which travels on the function.  The helper is a separate item
    (`--with NAME` carries it).  -> {id(function item): (comment item, helper item)}; `its` is cut."""
    raw, plain = j.text.split("\n"), plain_lines(j.text)
    out = {}
    for f in picked:
        k = next(k for k, it in enumerate(its) if it is f)
        if k == 0:
            continue
        p = its[k - 1]
        if p.units or p.kind in ("include", "func", "reg", "macro"):
            continue
        n = 0
        while p.first + n <= p.last and not (raw[p.first + n - 1].strip() and plain[p.first + n - 1].strip()):
            n += 1
        if n == 0 or p.first + n > p.last:
            continue                                   # no comment above it, or nothing but comment
        blocks, cur = [], None                         # comment blocks, each with the blank lines after it
        for ln in range(p.first, p.first + n):
            if raw[ln - 1].strip():
                if cur is None or cur[2]:
                    cur = [ln, ln, False]
                    blocks.append(cur)
                else:
                    cur[1] = ln
            elif cur is not None:
                cur[1], cur[2] = ln, True
        full = re.escape(re.sub(r"__UNNS__\w+::", "", asm.pretty(f.units[0].name)).split("(")[0])
        q = [i for i, (a_, b_, _) in enumerate(blocks)
             if re.search(r"%s|(?<![\w:])%s\b" % (_MARKISH.pattern, full), "\n".join(raw[a_ - 1:b_]))]
        if not q:
            continue
        c = _split(its, p.first, blocks[q[-1]][1], "comment", "the comment of " + f.name)
        if isinstance(c, str):
            continue
        out[id(f)] = (c, its[its.index(c) + 1])
    return out


def _enumerators(t):
    """The values an `enum { .. }` statement (comments taken out) defines, in order."""
    m = re.match(r"\s*(?:typedef\s+)?enum\b[^{;]*\{(.*)\}", t, re.S)
    if not m:
        return []
    return [x.group(1) for x in (re.match(r"\s*([A-Za-z_]\w*)", p) for p in m.group(1).split(",")) if x]


def _defines(s, raw, name, plain=None):
    """Whether top-level statement s defines name (a function, a variable, a macro, a type, an enum's value)."""
    if s.kind == "func":
        return s.name.split("::")[-1] == name
    if s.kind == "data":
        return s.name == name
    if s.kind == "pp":
        return s.name == "#define " + name
    if s.kind == "decl":
        t = "\n".join(raw[s.first - 1:s.last])
        m = _TYPE.match(t)
        if m and m.group(1) == name:
            return True
        if plain is not None and name in _enumerators("\n".join(plain[s.first - 1:s.last])):
            return True
        if re.match(r"\s*typedef\b", t):
            return re.search(r"\b%s\s*(\[[^\]]*\])?\s*;\s*$" % re.escape(name), t.strip()) is not None
    return False


def find_with(j, its, names):
    """`--with NAME...`: the file-local items to carry along, each cut out of the item that holds it
    with the comment lines right above it -> ([(name, item)], problems)."""
    raw, plain = j.text.split("\n"), plain_lines(j.text)
    segs = segments(j.text)
    out, problems = [], []
    for name in names:
        hit = [s for s in segs if _defines(s, raw, name, plain)]
        if len(hit) != 1:
            problems.append("--with %s: %s" % (name, "SRC defines no %s at top level" % name if not hit else
                                                "defined %d times (lines %s): move it by hand"
                                                % (len(hit), ", ".join(str(s.first) for s in hit))))
            continue
        s = hit[0]
        it = next(it for it in its if it.first <= s.first <= it.last)
        if it.units:
            problems.append("--with %s: lines %d-%d emit code (%s): name it as a function to move"
                            % (name, it.first, it.last, asm.pretty(it.units[0].name)))
            continue
        if it.core == (s.first, s.last):
            w = it                                     # an item of its own: with its comment and spacing
        else:
            a, b = s.first, s.last
            while a - 1 >= it.first and raw[a - 2].strip() and not plain[a - 2].strip():
                a -= 1                                 # the comment lines right above it
            while b + 1 <= it.last and not raw[b].strip():
                b += 1                                 # the blank lines after it
            w = _split(its, a, b, "with", name)
            if isinstance(w, str):
                problems.append("--with %s: %s" % (name, w))
                continue
        if any(w is x for _, x in out):
            continue
        out.append((name, w))
    return sorted(out, key=lambda nw: nw[1].first), problems            # in SRC's order, whatever the arguments'


_TYPE = re.compile(r"^\s*(?:typedef\s+)?(?:struct|class|union|enum)\s+(\w+)[^;]*\{", re.S)


def local_names(text):
    """name -> (what, line) for what a file defines for itself: static functions and data, #defines, types."""
    out = {}
    raw, plain = text.split("\n"), plain_lines(text)
    for s in segments(text):
        if s.kind in ("func", "data") and s.static and s.name:
            out[s.name.split("::")[-1]] = ("static " + ("function" if s.kind == "func" else "variable"), s.first)
        elif s.kind == "pp" and s.name.startswith("#define "):
            out[s.name.split()[1]] = ("#define", s.first)
        elif s.kind == "decl":
            m = _TYPE.match("\n".join(raw[s.first - 1:s.last]))
            if m:
                out[m.group(1)] = ("type", s.first)
            for v in _enumerators("\n".join(plain[s.first - 1:s.last])):
                out.setdefault(v, ("enum value", s.first))
    return out


def _calls(text, name):
    """Whether code text calls the free function `name` (comments and strings out)."""
    return re.search(r"(?<![\w.:>])%s\s*\(" % re.escape(name), "\n".join(plain_lines(text))) is not None


def _prototype(text, name):
    return re.search(r"(?<![\w:])%s\s*\([^;{}]*\)\s*;" % re.escape(name), "\n".join(plain_lines(text))) is not None


def callee_below(blocks, before=None):
    """The calls a reorder leaves going down the file to a free function nothing declares above the caller:
    [(caller block, callee name, callee block)].  `before`: the same file's blocks in their old order; a
    pair already in that order compiled before (a header or a prototype declares it) and is left out.
    Without it (another file's blocks put in), a callee with no prototype above the caller counts."""
    fns = [(k, b) for k, b in enumerate(blocks) if b.item.kind == "func" and b.item.name and "::" not in b.item.name]
    if not fns:
        return []
    old = {id(b.item): k for k, b in enumerate(before)} if before is not None else None
    out = []
    for i, b in enumerate(blocks):
        if b.item.kind != "func":
            continue
        for k, f in fns:
            if k <= i or not _calls(b.text, f.item.name.split()[-1]):
                continue
            n = f.item.name.split()[-1]
            if old is not None and id(b.item) in old and id(f.item) in old and old[id(b.item)] < old[id(f.item)]:
                continue                               # the caller was above it before too: it compiled, so declared
            if any(_prototype(x.text, n) for x in blocks[:i]):
                continue
            out.append((b, n, f))
    return out


def _signature(b):
    """A function block's head as a prototype: `static int f( int x );`."""
    t = "\n".join(l for l in plain_lines(b.text) if not l.strip().startswith("#"))
    k = t.find("{")
    head = " ".join(t[:k].split()) if k >= 0 else b.item.name
    return head + ";"


def _idents(text):
    return set(_ID.findall("\n".join(plain_lines(text))))


def hints(src_text, dest_text, moved_text):
    """What the moved text uses that SRC defines for itself and DEST does not: a hint list from
    identifiers, not a guarantee."""
    used = _idents(moved_text)
    mine, theirs, own = local_names(src_text), local_names(dest_text), local_names(moved_text)
    return sorted((v[1], k, v[0]) for k, v in mine.items() if k in used and k not in theirs and k not in own)


# --- what a moved function needs that DEST has not: headers, configuration macros, data ------------


_INC = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
_DECLS = (re.compile(r"\b(?:class|struct|union|enum|namespace)\s+(\w+)"),
          re.compile(r"^\s*#\s*define\s+(\w+)", re.M),
          re.compile(r"\btypedef\b[^;{}]*?(\w+)\s*(?:\[[^\]]*\])?\s*;"),
          re.compile(r"^\}\s*(\w+)\s*;", re.M),
          re.compile(r"^(?:[\w:<>*&]+[ \t]+)+[*&]*(\w+)\s*\(", re.M))
_dirs, _decl_cache = {}, {}


def _header(cfg, name, here):
    """The path of `#include <name>` as the compiler finds it (the file's directory, the include
    path, Borland's own), case-insensitively; or None."""
    name = name.replace("\\", "/")
    for d in [here] + list(cfg.include) + [os.path.join(cfg.bc, "INCLUDE")]:
        if "/" in name:
            p = os.path.join(d, name)
            if os.path.isfile(p):
                return p
            continue
        if d not in _dirs:
            try:
                _dirs[d] = {n.lower(): os.path.join(d, n) for n in os.listdir(d)}
            except OSError:
                _dirs[d] = {}
        if name.lower() in _dirs[d]:
            return _dirs[d][name.lower()]
    return None


def _declared(path=None, text=None):
    """Names a text declares at a glance: types, macros, typedefs, functions at the left margin."""
    if path is not None and path in _decl_cache:
        return _decl_cache[path]
    if text is None:
        try:
            text = _read(path)
        except OSError:
            text = ""
    p = "\n".join(plain_lines(text))
    out = set()
    for rx in _DECLS:
        out.update(rx.findall(p))
    if path is not None:
        _decl_cache[path] = out
    return out


def include_hints(cfg, src, dest, src_text, dest_text, moved_text):
    """The include lines of SRC that DEST lacks -> (lines for the plan: the headers that declare
    something the moved text uses, the series headers, SRC's configuration macros; lines for when
    DEST does not compile: every one of them)."""
    have = {n.lower().replace("\\", "/") for n in _INC.findall(dest_text)}
    missing, seen = [], set()
    for m in _INC.finditer(src_text):
        n = m.group(1).lower().replace("\\", "/")
        if n not in have and n not in seen:
            seen.add(n)
            missing.append((m.group(0).strip(), m.group(1)))
    used = _idents(moved_text)
    known = set(_declared(text=dest_text))
    for n in _INC.findall(dest_text):
        p = _header(cfg, n, os.path.dirname(dest))
        if p:
            known |= _declared(p)
    named, every = [], []
    for line, n in missing:
        p = _header(cfg, n, os.path.dirname(src))
        hits = sorted((used & _declared(p)) - known) if p else []
        if hits:
            named.append("    %-40s declares %s" % (line, ", ".join(hits[:5]) + (" ..." if len(hits) > 5 else "")))
        elif os.path.basename(n) in SERIES_HEADERS:
            named.append("    %-40s a series header: SRC's unit opens with its static functions (lessons/structure.md)" % line)
        every.append("    %s%s" % (line, "" if p else "   (not found on the include path)"))
    lines = src_text.split("\n")
    last = max([k for k, l in enumerate(lines) if _INC.match(l)] or [-1])
    defs = []
    for l in lines[:max(last, 0)]:
        m = re.match(r"\s*#\s*define\s+(\w+)", l)
        if m and not re.search(r"^\s*#\s*define\s+%s\b" % m.group(1), dest_text, re.M):
            defs.append("    %-40s above SRC's includes, not in DEST: a header that tests it compiles otherwise without it"
                        % l.strip()[:40])
    warn = "    (an extra header can add literals to DEST's pool: `ssm data DEST --why` shows it)"
    plan = ["  SRC has what DEST has not, and the moved text may need it:"] + named + defs + [warn] if named or defs else []
    fail = ["  the include lines of SRC that DEST lacks (add the ones the errors ask for):"] + every + defs + [warn] \
        if every or defs else []
    return plan, fail


def _obj(j):
    o = [x for x in j.res["objs"] if x.label == j.label] if j.res else []
    return o[0] if o else None


def data_hints(cfg, t, sj, dj, moved_text):
    """The file-scope variables of SRC the moved text uses, with where SRC's copy sits in the original
    (by SRC's data base) and whose data the last scan has there: a table in another unit's range
    belongs to that unit, not to DEST."""
    used = _idents(moved_text)
    theirs = {s.name for s in segments(dj.text) if s.kind == "data"} if dj is not sj else set()
    defs = [s for s in segments(sj.text) if s.kind == "data" and s.name in used and s.name not in theirs]
    o = _obj(sj)
    if not defs or o is None:
        return []
    r = sj.res["resolver"]
    dmap = t._data_map(cfg)
    from . import omf
    types = omf.Types(o.types)                         # kept when cmd_move loads the objects
    syms = {}
    for sec, off, name, local, ti in o.datasyms:
        syms.setdefault(asm.pretty(name).split("::")[-1], (sec, off, ti))
    for name, (sec, off) in o.publics.items():
        if not sec.is_code:
            syms.setdefault(asm.pretty(name).split("::")[-1], (sec, off, None))
    out = []
    for s in defs:
        what = "%s%s (SRC lines %d-%d)" % ("static " if s.static else "", s.name, s.first, s.last)
        hit = syms.get(s.name)
        if hit is None:
            out.append("  uses %s: no storage in SRC's object (a constant the compiler folded in)" % what)
            continue
        sec, off, ti = hit
        size = (types.size(ti) if ti is not None else None) or \
            min([x for s2, x, *_ in o.datasyms if s2 is sec and x > off] + [sec.size]) - off
        c = Counter(v for _, v, _ in r.segrefs.get((sj.label, sec.name), []))
        base = c.most_common(1)[0][0] if c else next((b for b, n, lab, seg, k, tt in dmap if lab == sj.label and seg == sec.name), None)
        if base is None:
            out.append("  uses %s: SRC's %s+0x%04x; where SRC's %s sits in the original is not known" % (what, sec.name, off, sec.name))
            continue
        owners = t._owners(dmap, base + off, base + off + size)
        out.append("  uses %s: SRC's %s+0x%04x, the original's 0x%08x..0x%08x, in the data of %s"
                   % (what, sec.name, off, base + off, base + off + size, "; ".join(owners) or "no file, by the last scan"))
    if any(" the original's " in l for l in out):
        mine = ["%s 0x%08x..0x%08x" % (seg, b, b + n) for b, n, lab, seg, k, tt in dmap if lab == dj.label]
        out.append("    DEST's data: %s" % (", ".join(mine) or "not located by the last scan"))
    return out


def pool(j):
    """The strings of the file's _DATA pool as (offset, text), in first-use order: what a reorder can change."""
    from . import why
    o = _obj(j)
    if o is None:
        return None
    for sec in o.sections:
        if sec.name == "_DATA" and not sec.virtual and sec.size and sec.data:
            return [(it.off, why._show(it.data, True)) for it in why.items(o, sec) if it.kind == "string"]
    return []


def pool_change(before, after, n=6):
    """Where two pools' order first differs -> (offset, n strings before, n strings after), or None."""
    if before is None or after is None or [s for _, s in before] == [s for _, s in after]:
        return None
    k = next((k for k, (x, y) in enumerate(zip(before, after)) if x[1] != y[1]), min(len(before), len(after)))
    at = (before[k:k + 1] or after[k:k + 1])[0][0]
    return at, [s for _, s in before[k:k + n]], [s for _, s in after[k:k + n]]


# --- address order within one file ---------------------------------------------------------------


def _lis(xs):
    """The indices of a longest strictly increasing run (not necessarily contiguous) of xs."""
    import bisect
    tails, at, prev = [], [], [None] * len(xs)
    for i, x in enumerate(xs):
        k = bisect.bisect_left(tails, x)
        if k == len(tails):
            tails.append(x)
            at.append(i)
        else:
            tails[k], at[k] = x, i
        prev[i] = at[k - 1] if k else None
    out, i = set(), at[-1] if at else None
    while i is not None:
        out.add(i)
        i = prev[i]
    return out


STATIC_CDTORS = ("_STCON0_", "_STDES0_")


def stcon(j):
    """The address of the unit's `_STCON0_`/`_STDES0_` (the lower one) where the file has one placed, else
    None (then state/'s row for the file's label, if any).  The original emits them right after the file's
    last function, so a function the original has past them is none of the file's text order."""
    vas = [u.va for u in j.units if u.name in STATIC_CDTORS and u.va is not None]
    if not vas:
        try:
            vas = [r[0] for r in _state_rows(j.cfg) if r[3] == j.label and r[4] in STATIC_CDTORS and r[0] is not None]
        except Exception:
            vas = []
    return min(vas) if vas else None


def past_stcon(its, limit):
    """The functions whose address lies past the unit's `_STCON0_`/`_STDES0_`: [(va, item)]."""
    if limit is None:
        return []
    return sorted((it.units[0].va, it) for it in its if it.kind == "func" and it.units and it.units[0].va is not None
                  and it.units[0].va > limit and it.units[0].name not in STATIC_CDTORS)


PAST_STCON = ("lies past the unit's _STCON0_/_STDES0_ (0x%08x), which the original emits right after the file's last "
              "function: no place in the source puts it there. The original made it after the unit's own code, among "
              "the virtual segments: an inline (in the class body, or `inline` in a header), or another object's code")


def order_moves(its, rel, limit=None):
    """The `ssm move FILE FILE` commands that put a file's functions in address order: the longest
    run already in order stays, each other function goes after the one before it by address,
    lowest first, so each command's anchor is already in its place when it runs.  `limit`: the
    unit's `_STCON0_` address; a function past it is no source order's (`past_stcon`) and is left out."""
    import bisect
    fn = [(it.units[0].va, it) for it in its if it.kind in ("func", "reg") and it.units and it.units[0].va is not None
          and (limit is None or it.units[0].va < limit or it.units[0].name in STATIC_CDTORS)]
    keep = _lis([va for va, _ in fn])
    placed = sorted(fn[i][0] for i in keep)
    cmds = []
    for va, it in sorted(fn[i] for i in range(len(fn)) if i not in keep):
        k = bisect.bisect_left(placed, va)
        cmds.append(("bin/ssm move %s %s 0x%08x%s" % (rel, rel, va, " --after 0x%08x" % placed[k - 1] if k else ""),
                     asm.pretty(it.units[0].name)))
        bisect.insort(placed, va)
    return cmds


def cmd_move(cfg, a):
    import sys
    t = _tools()
    src, dest = os.path.abspath(a.src), os.path.abspath(a.dest)
    same = src == dest
    for p in (src, dest):
        if not os.path.isfile(p):
            print("ssm move: no file %s (create DEST first, with its includes); nothing written" % os.path.relpath(p))
            return 2
    if a.after and a.at_end:
        print("ssm move: give --after or --at-end, not both; nothing written")
        return 2
    from . import omf
    omf.KEEP_TYPES = True                              # the sizes of SRC's variables, for data_hints
    judged, image = judge_files(cfg, [src] if same else [src, dest])
    sj, dj = judged[0], judged[-1]
    for j in judged:
        if j.error:
            print("ssm move: cannot read %s: %s; nothing written" % (os.path.relpath(j.path), j.error))
            return 2
        if j.res is None:
            print("ssm move: %s does not compile as it is; nothing written\n%s" % (os.path.relpath(j.path), j.log.strip()[:2000]))
            return 2
    picked, problems = select(sj, a.what)
    if same and not problems:
        limit = stcon(sj)
        for va, it in past_stcon(picked, limit):
            problems.append("%s (0x%08x) %s; moved after the last function it would take _STCON0_/_STDES0_ off their "
                            "place (GONE)" % (asm.pretty(it.units[0].name), va, PAST_STCON % limit))
    its = list(sj.items)
    peeled = {} if problems else peel(sj, its, picked)
    withs = []
    if not problems and a.with_:
        withs, more = find_with(sj, its, a.with_)
        problems += more
    try:
        sb = blocks_of(sj, its)
        db = None if same else blocks_of(dj)
    except ParseError as e:
        print("ssm move: %s; nothing written" % e)
        return 2
    by = {id(b.item): b for b in sb}
    moving = [b for b in sb if any(b.item is it for it in picked)]
    carried = {id(w) for _, w in withs}
    for b in moving:
        b.moved = True
        if id(b.item) in peeled:
            c, helper = peeled[id(b.item)]
            cb = by[id(c)]
            cb.moved = True                            # it travels inside the function's block
            b.text = cb.text.rstrip("\n") + "\n" + b.text
            b.notes.append("its comment block, lines %d-%d, comes along from above %s (%s)" % (
                c.first, c.last, by[id(helper)].describe(),
                "carried too: --with" if id(helper) in carried else "which stays: --with NAME carries it"))
    for _, w in withs:
        by[id(w)].moved = True
    target = [b for b in sb if not b.moved] if same else db
    back_to_back = adjacent(sb) | (adjacent(db) if db else set())
    if not problems:
        problems = place(target, moving, a.after, a.at_end)
    # --with: each goes just before the first moved function that uses it; copied when SRC still uses it
    withrows = []
    for name, w in withs:
        if problems:
            break
        wb = by[id(w)]
        at = [k for k, b in enumerate(target) if b in moving]
        users = [k for k in at if name in _idents(target[k].text)]
        k = min(users or at)
        f = target[k]
        # a preprocessor line knows no namespace: a `#define` goes anywhere
        pp = all(l.strip().startswith("#") for l in plain_lines(wb.text) if l.strip())
        if f.item.ns != wb.item.ns and not pp:
            problems.append("--with %s sits in %s, the function it goes before in %s: move it by hand"
                            % (name, " ".join(wb.item.ns) or "no namespace", " ".join(f.item.ns) or "no namespace"))
            continue
        still = [b for b in (target[:k] if same else sb) if not b.moved and name in _idents(b.text)]
        if same and still:
            problems.append("--with %s: line %d, above where it would go, uses it: leave it where it is" % (name, still[0].item.first))
            continue
        ins = wb
        if still:
            ins = Block(wb.item, wb.text, True)        # SRC keeps its own: a copy goes to DEST
            wb.moved = False
        if not ins.text.endswith("\n"):
            ins.text += "\n"
        if not _ends_blank(ins.text):
            ins.text += "\n"
        if f.lead:
            f.text, f.lead = f.text[1:], False
            ins.text, ins.lead = "\n" + ins.text, True
        target.insert(k, ins)
        withrows.append((name, wb, ins, f, "%s, lines %d-%d" % (still[0].describe(), still[0].item.first, still[0].item.last)
                         if still else None))
    if problems or not moving:
        print("ssm move: refused, nothing written:\n  " + "\n  ".join(problems or ["nothing to move"]))
        return 2
    rest = [b for b in sb if not b.moved]
    # namespace lines the move left with nothing between them: a block closed and opened again, or emptied
    dropped = tidy_ns(target, back_to_back)
    if same:
        rest = target
    else:
        dropped += tidy_ns(rest, back_to_back)
    glued = [b for b in target if b.glue is not None]
    # Each file ends as it ended (one newline, as a rule), whichever block is last now: the blank lines a
    # block carried from the middle of a file are not left at the end of one
    tail = lambda x: len(x) - len(x.rstrip("\n"))
    ending = lambda x, like: x.rstrip("\n") + "\n" * tail(like) if x.strip() else x
    new_src, new_dest = ending("".join(b.text for b in rest), sj.text), ending("".join(b.text for b in target), dj.text)
    # what was carried: every line that is not blank once, in the files together, plus the copies
    lines_of = lambda *texts: Counter(l for x in texts for l in x.split("\n") if l.strip())
    before = lines_of(sj.text) if same else lines_of(sj.text, dj.text)
    before += lines_of(*(ins.text for _, wb, ins, _, used in withrows if used))
    before += lines_of(*(b.text for b in glued))
    before -= lines_of(*(b.text for b in dropped))
    after = lines_of(new_dest) if same else lines_of(new_src, new_dest)
    if before != after or any(b.text.strip("\n") not in new_dest for b in moving):
        print("ssm move: internal check failed (the texts do not add up); nothing written")
        return 2
    if same and new_dest == sj.text:
        print("ssm move: %s already stand%s where %s puts %s; nothing written" % (
            ", ".join(b.describe() for b in moving), "s" if len(moving) == 1 else "",
            "--after" if a.after else "--at-end" if a.at_end else "address order", "it" if len(moving) == 1 else "them"))
        return 0
    rel = lambda p: os.path.relpath(p, cfg.root)
    n = len(moving)
    print(("reorder %d function%s within %s" % (n, "" if n == 1 else "s", rel(src))) if same else
          ("move %d function%s from %s to %s" % (n, "" if n == 1 else "s", rel(src), rel(dest))))
    lines_at = {id(b): it.first for b, it in zip(target, _relocated(target))}
    for b in moving:
        k = target.index(b)
        while k and target[k - 1].glue is not None:
            k -= 1                                     # name what it follows, not the namespace lines written for it
        u = b.item.units[0]
        first = peeled[id(b.item)][0].first if id(b.item) in peeled else b.item.first
        print("  %s %-5s %-40s %s:%d-%d (%d lines) -> %s:%d %s" % (
            _va(u), u.status, asm.pretty(u.name), os.path.basename(src), first, b.item.last,
            b.item.last - first + 1, os.path.basename(dest), lines_at[id(b)] + (1 if b.lead else 0),
            "after %s" % target[k - 1].describe() if k else "at the top"))
        for note in b.notes:
            print("      " + note)
    for name, wb, ins, f, used in withrows:
        print("  with %-44s %s:%d-%d -> %s:%d, before %s%s" % (
            wb.describe(), os.path.basename(src), wb.item.first, wb.item.last, os.path.basename(dest),
            lines_at[id(ins)] + (1 if ins.lead else 0), f.describe(),
            "   (copied: SRC keeps it, %s uses it)" % used if used else ""))
    moved_text = "".join(b.text for b in moving) + "".join(ins.text for _, _, ins, _, _ in withrows)
    on_fail = []
    for b, name, f in callee_below(target, sb if same else db):
        print("  %s calls %s, which is below it now and declared nowhere above it: add a declaration (`%s`) above "
              "the caller, or move %s too" % (b.describe(), name, _signature(f), name))
    if same:
        defs = local_names(sj.text)
        for b in moving:
            for name in sorted(_idents(b.text) & set(defs)):
                d = next((x for x in target if x.item.first <= defs[name][1] <= x.item.last and not x.moved), None)
                if d is not None and target.index(d) > target.index(b):
                    print("  %s uses %s %s, defined at line %d, below its new place: --with %s carries it up"
                          % (b.describe(), defs[name][0], name, defs[name][1], name))
    else:
        taken = {name for name, *_ in withrows}
        hs = [h for h in hints(sj.text, dj.text, moved_text) if h[1] not in taken]
        for line, name, what in hs:
            print("  uses %s %s, defined at %s:%d and not in DEST: bring it (--with), or a declaration"
                  % (what, name, os.path.basename(src), line))
        if hs:
            print("  to carry them, add: --with %s" % " ".join(sorted({h[1] for h in hs})))
        plan, on_fail = include_hints(cfg, src, dest, sj.text, dj.text, moved_text)
        for l in plan + data_hints(cfg, t, sj, dj, moved_text):
            print(l)
    if a.dry_run:
        print("\n%s after the move, around the moved functions:" % rel(dest))
        format_outline(_relocated(target), dj.rest, dest, sys.stdout,
                       [k for k, b in enumerate(target) if b.moved or any(b is ins for _, _, ins, _, _ in withrows)])
        if not same:
            gap = [k for k, b in enumerate(sb) if b.moved]
            print("\n%s after the move, around where they were:" % rel(src))
            format_outline(_relocated(rest), sj.rest, src, sys.stdout, [k - n for n, k in enumerate(gap)])
            if not any(b.item.kind == "func" for b in rest):
                print("%s would have no functions left: delete it if nothing else in it is needed" % rel(src))
        print("dry run: nothing written")
        return 0
    data_before = {j.path: _data_sig(t.data_report(cfg, j.label, j.res, image)) for j in judged}
    pool_before = {j.path: pool(j) for j in judged}
    for p, text in ((dest, new_dest),) if same else ((dest, new_dest), (src, new_src)):
        with open(p, "w", newline="", encoding="latin-1") as f:
            f.write(text)
    news, image = judge_files(cfg, [src] if same else [src, dest])
    bad = [n for n in news if n.res is None]
    if bad:
        # a move that leaves a file not compiling is not made: the files go back as they were
        for j in judged:
            with open(j.path, "w", newline="", encoding="latin-1") as f:
                f.write(j.text)
        print()
        for n in bad:
            errs = [l for l in n.log.splitlines() if l.startswith(("Error", "Fatal"))] or n.log.strip().splitlines()
            print("%s does not compile after the move; the compiler's first error%s:\n  %s"
                  % (rel(n.path), "s" if len(errs) > 1 else "", "\n  ".join(errs[:8])))
        if on_fail and any(n.path == dest for n in bad):
            print("\n".join(on_fail))
        print("ssm move: refused, %s restored as %s: nothing written"
              % (" and ".join(os.path.basename(j.path) for j in judged), "it was" if len(judged) == 1 else "they were"))
        return 2
    rc = _after(cfg, t, judged, news, moving, data_before, pool_before, image, on_fail)
    if same:
        nxt = order_moves(news[0].items, rel(src), stcon(news[0]))
        print("address order: %s" % ("%d move%s left; next: %s   # %s" % (len(nxt), "" if len(nxt) == 1 else "s", nxt[0][0], nxt[0][1])
                                     if nxt else "the file is in address order now"))
    return rc


def _data_sig(lines):
    """Per data segment of `ssm data FILE`'s report: whether its content equals the original's."""
    sig = []
    for l in "\n".join(lines).split("\n"):
        if l and not l.startswith(" "):
            sig.append([l.split(":")[0], False])
        elif "content equals" in l and sig:
            sig[-1][1] = True
    return [tuple(x) for x in sig]


def _relocated(blocks):
    """The blocks' items with the line numbers they have in the joined text."""
    out, line = [], 1
    for b in blocks:
        n = b.text.count("\n") + (0 if b.text.endswith("\n") else 1)
        it = Item(line, line + n - 1, b.item.kind, b.item.name, b.item.ns, b.item.static)
        it.units = b.item.units
        out.append(it)
        line += n
    return out


def report_gone(cfg, *judged):
    """`scan --quick` over the files a move touched: the addresses the last scan matched for any of
    them (or for a file they emptied) that none of them matches now.  -> 1 when there are any."""
    from . import xref
    ok = [j for j in judged if j.res is not None]
    seen, lines = set(), []
    for j in ok:
        also = [u for o in ok if o is not j for u in o.units]
        gone, moved = xref.owed(cfg, j.label, j.units, also, with_unseen=True)
        for va, name, mod in gone + moved:              # every file involved is judged here: a moved one is owed too
            if va in seen:
                continue
            seen.add(va)
            lines.append("  GONE 0x%08x %-40s MATCH for %s in the last scan; nothing of %s matches there now"
                         % (va, asm.pretty(name), mod, " or ".join(sorted({os.path.basename(o.path) for o in ok}))))
    if lines:
        print("\n".join(sorted(lines)))
        bad = [os.path.basename(j.path) for j in judged if j.res is None]
        print("  (a GONE address is a regression the full scan will report: a header-static series cut off from"
              " the unit's first function, or a _STCON0_ that moved; lessons/tool.md, \"What tu does not show\")"
              + ("\n  (%s does not compile, so what it would match is not counted)" % " or ".join(bad) if bad else ""))
    return 1 if lines else 0


def _after(cfg, t, olds, news, moving, data_before, pool_before, image, on_fail):
    """What the move did to the files: compiles, verdicts that changed, GONE addresses, data and pool
    head that changed."""
    rel = lambda p: os.path.relpath(p, cfg.root)
    rc = 0
    print()
    for old, new in zip(olds, news):
        if new.res is None:
            rc = 1
            errs = [l for l in new.log.splitlines() if l.startswith(("Error", "Fatal"))] or new.log.strip().splitlines()
            print("%s does not compile now; first errors (add the declarations it needs):\n  %s" % (rel(new.path), "\n  ".join(errs[:8])))
            if new is news[-1] and on_fail:
                print("\n".join(on_fail))
            continue
        print("%s   (before: %s)" % (new.summary(), old.summary().split(": ", 1)[1]))
    src, dest = olds[0].path, olds[-1].path
    gone = {b.item.units[0].name for b in moving}
    now = {(n.path, k): v for n in news for k, v in n.verdicts().items()}
    after = {n.path: n for n in news}
    for old in olds:
        for name, (st, va) in sorted(old.verdicts().items(), key=lambda kv: kv[1][1] or 0):
            moved = name in gone and old is olds[0]
            where = dest if moved else old.path
            if after[where].res is None:
                continue
            v = now.get((where, name))
            if moved:
                print("  moved %-40s %s -> %s" % (asm.pretty(name), st, v[0] if v else "missing from %s" % os.path.basename(dest)))
            elif v is None or v[0] != st:
                print("  %s %-40s %s -> %s" % (os.path.basename(where), asm.pretty(name), st, v[0] if v else "gone"))
                if name in STATIC_CDTORS and st == MATCH and va is not None:
                    print("      the original emits %s right after the file's last function (0x%08x): a function now last "
                          "that the original does not have there (or one that is no longer last) takes it off its place: "
                          "a regression the scan counts (GONE)" % (name, va))
    rc = max(rc, report_gone(cfg, *news))
    for old, new in zip(olds, news):
        if new.res is None:
            continue
        rep = t.data_report(cfg, new.label, new.res, image)
        if _data_sig(rep) != data_before[old.path]:
            print("data of %s changed (`ssm data %s` for all of it):\n  %s"
                  % (os.path.basename(new.path), rel(new.path),
                     "\n  ".join("\n".join(rep).split("\n")[:12]) if rep else "(no function of it refers to its data now)"))
        ch = pool_change(pool_before[old.path], pool(new))
        if ch:
            print("the order of %s's string pool changed from _DATA+0x%04x (first use decides it; `ssm data %s --why`):\n"
                  "  before: %s\n  after:  %s" % (os.path.basename(new.path), ch[0], rel(new.path),
                                                 " ".join(ch[1]) or "(none)", " ".join(ch[2]) or "(none)"))
    if len(news) > 1:
        sa = news[0]
        left = [it for it in sa.items if it.kind == "func"] if sa.res is not None else \
            [s for s in segments(sa.text) if s.kind == "func"]
        if not left:
            print("%s has no functions left: delete it if nothing else in it is needed" % rel(src))
    return rc
