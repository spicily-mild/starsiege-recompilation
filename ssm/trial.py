"""`ssm try`: compile variants of one function and say which is closest, without touching the source.

Each variant is the file with some text replaced.  It is compiled from a copy laid out like the
real file (same name, same directory depth, the real directory on the include path), so the object
is what the real file would give.
"""
import itertools
import os
import re
import shutil
from collections import Counter, OrderedDict
from concurrent.futures import ThreadPoolExecutor

from . import asm, bcc, classify, match, scan as scanmod
from .match import MATCH, REF

PERM_MAX = 720          # 6 statements
COMBO_MAX = 64


GRID_MAX = 256


def read_variants(path):
    """A variants file -> [(label, [(old, [new, ...]), ...])].

        == label
        <<<<
        text as it is in the file
        ====
        text to try instead
        ||||
        another text to try in the same place
        >>>>

    A variant may hold several <<<< blocks.  With one alternative in each, all are applied together.
    When a block lists several alternatives (separated by ||||), the variant is a grid: every
    combination of one choice per block, the text as it is being one of the choices."""
    out, label, subs, part, old, alts = [], None, [], None, [], []
    with open(path) as f:
        for raw in f.read().split("\n"):
            # A marker may carry stray blanks or a CR (a file written by a heredoc or an editor); text lines are kept as they are.
            mark = raw.strip()
            line = mark if mark in ("==", "<<<<", "====", "||||", ">>>>") or mark.startswith("== ") else raw.rstrip("\r")
            if line.startswith("== ") or line == "==":
                if label is not None:
                    out.append((label, subs))
                label, subs = line[3:].strip() or "variant %d" % (len(out) + 1), []
            elif line == "<<<<":
                part, old, alts = "old", [], []
            elif line == "====" and part == "old":
                part = "new"
                alts.append([])
            elif line == "||||" and part == "new":
                alts.append([])
            elif line == ">>>>" and part == "new":
                if label is None:
                    label = "variant 1"
                subs.append(("\n".join(old), ["\n".join(x) for x in alts]))
                part = None
            elif part == "old":
                old.append(line)
            elif part == "new":
                alts[-1].append(line)
    if part is not None:
        raise SystemExit("ssm try: %s ends inside a block (a <<<< without its ==== and >>>>)" % path)
    if label is not None:
        out.append((label, subs))
    if not any(subs for _, subs in out):
        raise SystemExit("ssm try: %s holds no <<<< old ==== new >>>> block" % path)
    return out


def read_variant_files(paths):
    """Several variants files (`--variants A --variants B`) -> ([(label, subs, file index)], ambiguous): every block
    of every file.  A label that blocks of two files share is prefixed with each file's basename (`chain.txt:min`);
    `ambiguous` maps such a bare label to its prefixed forms, for `--apply`/`--pick` to say which to name."""
    if isinstance(paths, str):
        paths = [paths]
    got = [(p, read_variants(p)) for p in paths]
    owners = {}
    for k, (_, vs) in enumerate(got):
        for name, _ in vs:
            owners.setdefault(name, set()).add(k)
    out, ambiguous = [], {}
    for k, (p, vs) in enumerate(got):
        for name, subs in vs:
            if len(owners[name]) > 1:
                full = "%s:%s" % (os.path.basename(p), name)
                ambiguous.setdefault(name, []).append(full)
                name = full
            out.append((name, subs, k))
    return out, ambiguous


def ambiguous_label(label, ambiguous):
    """The prefixed forms of a bare label two variants files share (or a grid's `label ab` of one), else None."""
    for bare, full in ambiguous.items():
        if label == bare:
            return full
        if label.startswith(bare + " "):
            rest = label[len(bare):]
            return [f + rest for f in full]
    return None


def expand(label, subs, grid=False):
    """One variant of the file -> the list of (label, [(old, new), ...]) it stands for.  A grid gives
    one entry per combination; its labels say which alternative (a, b, ...) each block takes, `-`
    for the text as it is."""
    if not grid and all(len(alts) == 1 for _, alts in subs):
        return [(label, [(old, alts[0]) for old, alts in subs])]
    out = []
    for pick in itertools.product(*[range(-1, len(alts)) for _, alts in subs]):
        if all(k < 0 for k in pick):
            continue
        name = "%s %s" % (label, "".join("-" if k < 0 else chr(ord("a") + k) for k in pick))
        out.append((name, [(old, alts[k]) for (old, alts), k in zip(subs, pick) if k >= 0]))
        if len(out) > GRID_MAX:
            raise SystemExit("ssm try: the grid %r has more than %d combinations; split it" % (label, GRID_MAX))
    return out


def permutations(text, first, last):
    """Every order of the lines first..last (1-based, inclusive) of the file."""
    lines = text.split("\n")
    block = lines[first - 1:last]
    if not 2 <= len(block) <= 6:
        raise SystemExit("ssm try: --permute takes 2 to 6 lines (%d given); each line must be a whole statement" % len(block))
    out = []
    for order in itertools.permutations(range(len(block))):
        if order == tuple(range(len(block))):
            continue
        body = "\n".join(lines[:first - 1] + [block[k] for k in order] + lines[last:])
        out.append(("order " + ",".join(str(first + k) for k in order), body))
    return out


def apply(text, subs, span=None):
    """text with each (old, new) applied; None and the reason when one does not fit.  `span` =
    (first, last) limits where `old` is looked for to those lines, so text that occurs elsewhere in
    the file can still be used."""
    head = tail = ""
    if span:
        lines = text.split("\n")
        head = "\n".join(lines[:span[0] - 1]) + ("\n" if span[0] > 1 else "")
        tail = ("\n" if span[1] < len(lines) else "") + "\n".join(lines[span[1]:])
        text = "\n".join(lines[span[0] - 1:span[1]])
    for old, new in subs:
        n = text.count(old)
        if n != 1:
            k = old.strip().count("\n") + 1
            hint = ""
            if n == 0:
                h = nearest(text, old, span[0] if span else 1)
                hint = "; " + h if h else ""
            return None, "%r%s occurs %d times %s (need exactly 1%s)%s" % (
                old.strip().split("\n")[0][:50], " (the whole %d-line text)" % k if k > 1 else "", n,
                "in those lines" if span else "in the file",
                "" if span or n == 0 else "; --within FIRST-LAST limits the search to the function's lines", hint)
        text = text.replace(old, new)
    return head + text + tail, None


def _clip(s, n=40):
    return repr(s if len(s) <= n else s[:n] + "...")


def nearest(text, old, first_line=1):
    """Why OLD (that occurs nowhere in text) is not there: the longest start of OLD (its leading blanks aside) that
    the text has, where (line and column, first_line being text's first line), and the first character where the
    two part, with what the difference is when it is a common one: a `//` comment at a line's end that OLD leaves
    out or adds, a different run of blanks, a `\\n` written where the file has a line break.  When OLD matches with
    blanks and end-of-line comments ignored, the text as the file has it."""
    body = old.lstrip(" \t")
    if not body:
        return ""
    lo, hi = 0, len(body)                          # the longest prefix of body that occurs: occurrence is monotone
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if body[:mid] in text:
            lo = mid
        else:
            hi = mid - 1
    L = lo

    def where(p):
        ln = text.count("\n", 0, p)
        col = p - (text.rfind("\n", 0, p) + 1)
        return first_line + ln, col + 1

    out = []
    loose = _loose_find(text, body)
    if L == 0:
        out.append("no part of its start is there")
    else:
        p = text.find(body[:L])
        q = p + L
        ln, col = where(q)
        have, want = text[q:q + 40], body[L:L + 40]
        why = ""
        mc = re.match(r"[ \t]*//[^\n]*", have)
        if mc and (want[:1] in ("\n", "") or re.match(r"[ \t]*\n", want) or want.startswith("\\n")):
            why = " (the line ends in a `//` comment OLD leaves out: copy it, or end OLD before the line's end)"
        elif re.match(r"[ \t]*//", want) and have[:1] in ("\n", ""):
            why = " (OLD has a `//` comment the file has not there)"
        elif want.startswith("\\n") and have[:1] == "\n":
            why = " (OLD has `\\n` where the file has a line break: write the lines as they are)"
        elif have[:1] in " \t" or want[:1] in " \t":
            run = len(body[:L]) - len(body[:L].rstrip(" \t"))      # the blanks both have before the split
            nh = run + len(have) - len(have.lstrip(" \t"))
            nw = run + len(want) - len(want.lstrip(" \t"))
            why = " (%d blank%s in the file, %d in OLD)" % (nh, "" if nh == 1 else "s", nw)
        out.append("nearest: OLD's first %d characters are at line %d, then at line %d column %d the file has %s where "
                   "OLD has %s%s" % (L, where(p)[0], ln, col, _clip(have), _clip(want), why))
    if loose is not None:
        out.append("with blanks and `//` comments ignored OLD matches line %d, which reads %s"
                   % (where(loose[0])[0], _clip(text[loose[0]:loose[1]], 160)))
    return "; ".join(out)


def _loose_find(text, old):
    """(start, end) of the one place text matches old when runs of blanks and `//` comments to a line's end count as
    any blanks (a `\\n` in old as a line break), else None."""
    parts = re.split(r"(?:[ \t]*//[^\n]*)?\s+|\\n", old.strip())
    parts = [re.escape(x) for x in parts if x]
    if not parts:
        return None
    pat = r"(?:(?:[ \t]*//[^\n]*)?\s+)?".join(parts)
    hits = [m.span() for m in re.finditer(pat, text)]
    return hits[0] if len(hits) == 1 else None


def combos(variants, groups=None):
    """The variants taken together, two or more at a time, at most one from each group: `groups[k]`
    names variant k's source (one `==` block, one --alt grid, one --sub), whose alternatives replace
    the same text and so cannot both apply.  Without `groups` every variant is its own."""
    groups = list(range(len(variants))) if groups is None else groups
    by = OrderedDict()
    for v, g in zip(variants, groups):
        by.setdefault(g, []).append(v)
    sets = list(by.values())
    out = []
    for k in range(2, len(sets) + 1):
        for chosen in itertools.combinations(sets, k):
            for group in itertools.product(*chosen):
                out.append((" + ".join(g[0] for g in group), [s for g in group for s in g[1]]))
                if len(out) >= COMBO_MAX:
                    return out
    return out


def needs_another(rows, bodies, nsingle, nvariants):
    """--combine: the blocks alone (rows 1..nsingle) whose text applies but does not compile, while some
    combination naming them (rows nsingle+1..nvariants, labels joined by ` + `) compiles: a block that only
    makes sense with another (a definition and its use).  -> their row numbers, reported in one line, not as
    errors."""
    ok = set()
    for j in range(nsingle + 1, min(nvariants, len(rows) - 1) + 1):
        if rows[j][2] >= 0:
            ok.update(rows[j][0].split(" + "))
    return [k for k in range(1, min(nsingle, len(rows) - 1) + 1)
            if rows[k][2] < 0 and bodies[k][1] is not None and rows[k][0] in ok]


def layout(cfg, src, text, base, label_of):
    """Write `text` as a copy of src under base, laid out like the real file (same name, same depth
    below its library directory), so it compiles as src would.  -> (copy, `at` for bcc, object path).
    The copy's own directory is searched first for "x.h"; the real one is on the include path."""
    rel = os.path.relpath(src, cfg.src)
    lib = os.path.relpath(cfg.libdir(src), cfg.src)
    copy = os.path.join(base, "src", rel)
    os.makedirs(os.path.dirname(copy), exist_ok=True)
    with open(copy, "w") as f:
        f.write(text)
    at = (os.path.join(base, "src", lib), os.path.relpath(copy, os.path.join(base, "src", lib)))
    return copy, at, os.path.join(base, "obj", label_of(cfg, src) + ".obj")


CACHE_VERSION = 3                # 3: rows carry the lines of our inserted instructions (row[14])
DIFF_VERSION = 4                # the scored diffs (asm.distance): 3 charges a flipped conditional jump; 4 keeps `ins`
PCH = not os.environ.get("SSM_NO_PCH")          # variants compile against a precompiled header where the file's headers allow
STATS = Counter()           # what the runs of this process did: bodies, text duplicates, cache hits, compiles
SIGS = set()                # the distinct function outputs they scored


def normalise(text):
    """A file's text with comments blanked and blanks inside each line collapsed, its line structure
    kept (a line number can reach the code: __LINE__ in a macro), string and character literals
    untouched.  Two variants that normalise alike compile alike."""
    def sub(m):
        s = m.group(0)
        if s[0] in "\"'":
            return s
        return "\n" * s.count("\n") if s.startswith("/*") else ""
    lit = r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\''
    t = re.sub(lit + r'|//[^\n]*|/\*.*?\*/', sub, text, flags=re.S)
    parts = re.split("(%s)" % lit, t)
    t = "".join(p if k % 2 else re.sub(r"[ \t\r\f\v]+", " ", p) for k, p in enumerate(parts))
    return "\n".join(l.strip(" ") for l in t.split("\n"))


_STATE_VA = {}


def _state_va(cfg, label):
    """symbol -> va of `label`'s DIFF and REF rows in state/functions.tsv: the address the last whole scan gave a
    function that has none when its file is checked alone."""
    key = (cfg.state, label)
    if key not in _STATE_VA:
        out = {}
        try:
            with open(os.path.join(cfg.state, "functions.tsv")) as f:
                for line in f:
                    p = line.rstrip("\n").split("\t")
                    if len(p) >= 5 and p[3] == label and p[1] in ("DIFF", "REF") and p[0].startswith("0x"):
                        out[p[4]] = int(p[0], 16)
        except OSError:
            pass
        _STATE_VA[key] = out
    return _STATE_VA[key]


def _cache_key(cfg, src, text, what, at_va, wanted):
    """The key of a variant's row in the persistent cache: the variant's normalised text, the content
    of the headers the file's last compile read and of the compiler recipe, the state/ files the
    scoring reads, what is scored.  None when the file has no cache record to take its headers from."""
    import hashlib
    import json
    deps = bcc.deps(cfg, src)
    if deps is None:
        return None
    h = hashlib.sha1()
    for part in (str(CACHE_VERSION), bcc.recipe(cfg, src), bcc._stamp(deps), bcc.after_key(cfg, src),
                 bcc._content(os.path.join(cfg.state, "symbols.tsv")),
                 bcc._content(os.path.join(cfg.state, "functions.tsv")), bcc._content(cfg.functions or ""),
                 os.path.relpath(src, cfg.root), str(what), str(at_va), repr(sorted(wanted) if wanted else wanted),
                 normalise(text)):
        h.update(part.encode("utf-8", "replace") + b"\0")
    return h.hexdigest()


def _cache_get(cfg, key):
    import json
    if key is None:
        return None
    try:
        with open(os.path.join(cfg.work, "trycache", key[:2], key)) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def _cache_put(cfg, key, row):
    import json
    if key is None:
        return
    d = os.path.join(cfg.work, "trycache", key[:2])
    os.makedirs(d, exist_ok=True)
    tmp = os.path.join(d, key + ".%d" % os.getpid())
    with open(tmp, "w") as f:
        json.dump(row, f)
    os.replace(tmp, os.path.join(d, key))


# One pool process: its wine prefix, and what scoring reads, loaded before the fork.
_W = {}


def _winit(q):
    _W["prefix"] = q.get()


def _diff_cached(image, u, va, rr, size):
    """asm.diff's numbers for unit u at va, by the function's linked bytes: two variants whose
    function links to the same bytes are diffed once (in this run or an earlier one)."""
    import hashlib
    import json
    cfg = _W["cfg"]
    ours, names = asm.linked(u, va, rr.symbols, rr)
    h = hashlib.sha1(ours + repr(sorted(names.items())).encode() + b"%x %x %d" % (va, size, DIFF_VERSION)).hexdigest()
    p = os.path.join(cfg.work, "trydiff", h[:2], h)
    try:
        with open(p) as f:
            return json.load(f), h
    except (OSError, ValueError):
        pass
    d = asm.diff(image, u, va, rr.symbols, rr, size, 0)
    c = classify.classify(*d["lines"])
    if any("jmp DWORD PTR [" in t for t in d["lines"][0]):
        # a case that reaches another arm is a real difference, whatever the counts say (row 48)
        (theirs, da, _, _), (ob, db, _, osize) = asm._sides(image, u, va, rr.symbols, rr, size, None)
        bad = classify.tables(theirs, da, ob, db, va, size, osize)
        d["dist"] += asm.DIST_OTHER * len(bad)
    d = {k: d[k] for k in ("same", "shape", "orig_insns", "dist", "regdist", "bad", "ins")}
    d.update(wall=c["wall"], effective=c["effective"])
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p + ".%d" % os.getpid(), "w") as f:
        json.dump(d, f)
    os.replace(p + ".%d" % os.getpid(), p)
    return d, h


def _focus(objs, u, bad):
    """The source lines (of the file itself, not of an inline from a header) whose instructions are in
    the differing runs of the layout-blind diff, from the object's -y line records."""
    import bisect
    recs = sorted((off, f, line) for o in objs for (sec, off, f, line) in o.lines
                  if sec is u.sec and u.off <= off < u.off + u.size)
    if not recs:
        return []
    main = Counter(f for _, f, _ in recs).most_common(1)[0][0]
    recs = [(off, line) for off, f, line in recs if f == main]
    offs = [r[0] for r in recs]
    out = set()
    for b in bad:
        k = bisect.bisect_right(offs, u.off + b) - 1
        if k >= 0:
            out.add(recs[k][1])
    return sorted(out)


def _added(objs, u, ins):
    """{source line: our instructions there the original lacks} (`ins`: asm.diff's offsets of an inserted run and of
    a replaced run's excess), from the object's -y line records, the file's own lines only (as _focus) ->
    [[line, n], ..] (a JSON-able row field)."""
    import bisect
    recs = sorted((off, f, line) for o in objs for (sec, off, f, line) in o.lines
                  if sec is u.sec and u.off <= off < u.off + u.size)
    if not recs or not ins:
        return []
    main = Counter(f for _, f, _ in recs).most_common(1)[0][0]
    recs = [(off, line) for off, f, line in recs if f == main]
    offs = [r[0] for r in recs]
    out = Counter()
    for b in ins:
        k = bisect.bisect_right(offs, u.off + b) - 1
        if k >= 0:
            out[recs[k][1]] += 1
    return sorted([ln, n] for ln, n in out.items())


def separated_marker(text, what, line=None):
    """A variant that put a `}` (a helper's body, a closed block) between a `//@ 0xVA` marker and its function: the
    scan reads markers back from a definition only to the previous `}` (match.py), so the function loses its
    address -> the words, or None.  The marker is the one naming `what` (an address, or a name on the marker line),
    or, given the definition's line, the nearest one above it."""
    lines = text.split("\n")
    marks = [(n, match._MARK.search(t)) for n, t in enumerate(lines)]
    marks = [(n, int(m.group(1), 16)) for n, m in marks if m]
    if what and what.lower().startswith("0x"):
        try:
            want = int(what, 16)
        except ValueError:
            return None
        cands = [n for n, va in marks if va == want]
    elif line:
        cands = [n for n, _ in marks if n < line - 1][-1:]
    else:
        cands = [n for n, _ in marks if what and what in lines[n]]
    for n in cands:
        tail = lines[n][match._MARK.search(lines[n]).end():].split()
        short = tail[0].split("::")[-1] if tail else None   # the marker's own name for its function, if it has one
        close = None
        for j in range(n + 1, min(len(lines), n + 400)):
            t = lines[j]
            if t.startswith("}"):
                close = close if close is not None else j
                continue
            if t and not t[0].isspace() and not t.startswith(("//", "/*", "#", "*")) and "(" in t:
                if short and not re.search(r"\b%s\s*\(" % re.escape(short), t):
                    continue                          # a helper's head: the named definition is further down
                if close is not None:
                    return ("the `//@` marker (line %d) is separated from its function (line %d): the variant puts "
                            "text ending in `}` at line %d between them, and a marker is read back from a definition "
                            "only to the previous `}`: put the new text above the marker"
                            % (n + 1, j + 1, close + 1))
                break                                 # the definition the marker stands above
    return None


def _score(job):
    """Compile one body in this process's prefix and score it -> (k, row, show or None)."""
    k, name, text, note, want_show = job
    cfg, src, what, at_va, label_of, find_unit, wanted, root = (_W[x] for x in (
        "cfg", "src", "what", "at_va", "label_of", "find_unit", "wanted", "root"))
    base = os.path.join(root, "%d" % k)
    copy, at, out = layout(cfg, src, text, base, label_of)
    obj, log, _ = bcc.compile_pair(cfg, src, [_W["prefix"]], out=out, at=at, extra=_W.get("extra"))
    if obj is None:
        lines = log.strip().split("\n")              # the first error line, not the banner
        note = next((l.strip() for l in lines if l.lstrip().startswith("Error")), lines[0])[:160]
        shutil.rmtree(base, ignore_errors=True)
        return k, ((name, None, 0, note or "does not compile") if what is None
                   else (name, "-", -1, -1, 0, 0, 0, note or "does not compile", -1, "")), None
    image, starts = _W["image"], _W["starts"]
    res = scanmod.scan(cfg.exe, [obj], seeds=_W["symbols"], root=os.path.join(base, "obj"), image=image,
                       sources={_W["label"]: copy})
    shutil.rmtree(base, ignore_errors=True)
    mine = [u for u in res["units"] if u.is_code and not u.sec.virtual]
    nmatch = sum(1 for u in mine if u.status == MATCH)
    rr = res["resolver"]
    rr.ends = starts
    if what is None:                                   # every function of the file, by symbol
        per = {}
        for u in mine:
            if u.va is None or (wanted is not None and u.name not in wanted):
                per[u.name] = (u.status, -1, -1, 0, u.size, u.line[1] if u.line else 0, u.va, u.size)
                continue
            size = u.size if u.status in (MATCH, REF) else rr.extent(u.va)
            d = _diff_cached(image, u, u.va, rr, size)[0] if u.status != MATCH else None
            per[u.name] = (u.status, d["same"] if d else 0, d["shape"] if d else 0, d["orig_insns"] if d else 0,
                           u.size, u.line[1] if u.line else 0, u.va, size)
        return k, (name, per, nmatch, note or ""), None
    hit = find_unit(res, cfg, src, what)
    if not hit:
        sep = separated_marker(text, what)
        return k, (name, "-", -1, -1, 0, 0, nmatch, sep or "no function matching %r" % what, -1, ""), None
    u = hit[0]
    va = at_va if at_va is not None else u.va
    if va is None:
        va = _state_va(cfg, label_of(cfg, src)).get(u.name)     # where the last whole scan placed it (cli.state_copies)
    if va is None:
        sep = separated_marker(text, what, u.line[1] if u.line else None)
        return k, (name, u.status, -1, -1, 0, u.size, nmatch, sep or "no address known: pass --at 0xVA", -1, ""), None
    size = u.size if u.status in (MATCH, REF) else rr.extent(va)
    d, sig = _diff_cached(image, u, va, rr, size)
    row = (name, u.status, d["same"], d["shape"], d["orig_insns"], u.size, nmatch, note or "", d["dist"],
           "%s %s" % (u.status, sig), size, d["regdist"], _focus(res["objs"], u, d["bad"]), d["wall"],
           _added(res["objs"], u, d.get("ins") or []))
    sh = None
    if want_show:
        s = want_show
        dd = asm.diff(image, u, va, rr.symbols, rr, size, s["context"], s["rev"], s["layout"], s["hunks"])
        sh = {"va": va, "diff": dd, "status": u.status, "name": u.name, "badrefs": list(u.badrefs)}
    return k, row, sh


_POOL = {}


def _pool(cfg, src, what, at_va, label_of, find_unit, wanted, root, label, load_symbols, jobs, base_text):
    """The process pool for scoring variants of one function: made once per (file, function, address,
    worker count) and kept for the next `run` of the same (a climb's steps, a walk's rounds, the
    chunks of a lazy search), so its processes, prefixes and precompiled header are set up once."""
    import atexit
    import multiprocessing as mp
    from concurrent.futures import ProcessPoolExecutor
    jobs = max(1, jobs or os.cpu_count() or 2)
    key = (src, what, at_va, tuple(sorted(wanted)) if wanted else wanted, jobs, root)
    if _POOL.get("key") == key:
        return _POOL["ex"]
    if _POOL.get("ex"):
        _POOL["ex"].shutdown()
    prefixes = list(ThreadPoolExecutor(jobs).map(lambda n: bcc.prefix_up(cfg, bcc.lane_prefix(n)), range(jobs)))
    extra = (bcc.pch(cfg, src, prefixes[0], base_text, lambda t, d: layout(cfg, src, t, d, label_of)[:2])
             if PCH and base_text is not None else [])
    STATS["pch"] += bool(extra)
    ctx = mp.get_context("fork")
    q = ctx.Queue()
    for p in prefixes:
        q.put(p)
    _W.update(extra=extra, cfg=cfg, src=src, what=what, at_va=at_va, label_of=label_of, find_unit=find_unit, wanted=wanted,
              root=root, label=label, symbols=load_symbols(cfg), image=scanmod.pe.Image(cfg.exe),
              starts=scanmod.load_starts(cfg.functions))
    ex = ProcessPoolExecutor(jobs, mp_context=ctx, initializer=_winit, initargs=(q,))
    if not _POOL:
        atexit.register(lambda: _POOL.get("ex") and _POOL["ex"].shutdown())
    _POOL.update(key=key, ex=ex)
    return ex


def run(cfg, src, what, bodies, at_va, label_of, load_symbols, find_unit, jobs=None, wanted=None, show=None, extent=None):
    """bodies: [(label, file text or None, note)].  Returns rows
    (label, status, same, shape, original instructions, size, matched in file, note, graded distance
    (asm.distance, layout-blind; -1 when there is no diff), signature (the status and the function's
    linked bytes: two rows with one signature are one compiler output), the original's extent).
    With what=None a row is (label, {symbol: (status, same, shape, original instructions, size,
    source line, address)}, matched in file, note) for every function of the file; `wanted` limits
    the scoring (not the listing) to those symbols.  `show`: {k, context, rev, layout, hunks}; the
    diff of body k's function is put in it (unit, va, diff), as `ssm diff` would compute it.
    `extent`: a dict; extent[k] is set to the original's size in bytes of the function body k compiled.

    Each body is compiled once, in a pool of processes, each with its own wine prefix, which also
    scan and diff (the scoring is Python, and threads would share one interpreter).  Bodies whose
    text normalises alike (`normalise`) are compiled once; a body scored before, in this run or an
    earlier one, with the same headers and state/, is taken from the cache (cfg.work/trycache); a
    function that links to the same bytes as one already diffed is not diffed again (trydiff).
    The debug twin is never compiled: the project's flags carry -v, so each object has its own
    function list (bcc._own_procs)."""
    src = os.path.abspath(src)
    root = os.path.join(cfg.work, "try" if not bcc.lane(cfg) else "try-%d" % bcc.lane())
    shutil.rmtree(root, ignore_errors=True)
    label = label_of(cfg, src)
    rows = [None] * len(bodies)
    shown = {}
    first = {}                         # normalised text -> the body compiled for it
    keys = {}
    todo = []
    for k, (name, text, note) in enumerate(bodies):
        STATS["bodies"] += 1
        if text is None:
            rows[k] = ((name, None, 0, note or "does not compile") if what is None
                       else (name, "-", -1, -1, 0, 0, 0, note or "does not compile", -1, ""))
            continue
        want_show = show if show is not None and show["k"] == k else None
        nt = normalise(text)
        if nt in first and not want_show:
            STATS["same text"] += 1
            continue
        first.setdefault(nt, k)
        key = _cache_key(cfg, src, text, what, at_va, wanted) if what is not None else None
        got = _cache_get(cfg, key) if not want_show else None
        if got is not None:
            STATS["cached"] += 1
            rows[k] = tuple([name] + got[1:])
            continue
        keys[k] = key
        todo.append((k, name, text, note, want_show))
    if todo:
        ex = _pool(cfg, src, what, at_va, label_of, find_unit, wanted, root, label, load_symbols, jobs,
                   next((b[1] for b in bodies if b[1] is not None), None))
        for k, row, sh in ex.map(_score, todo):
            STATS["compiled"] += 1
            rows[k] = row
            if sh is not None:
                shown[k] = sh
            if keys.get(k) and row[2] >= 0:
                _cache_put(cfg, keys[k], list(row))
    for k, (name, text, note) in enumerate(bodies):
        if rows[k] is None:                                # the same text as an earlier body
            j = first[normalise(text)]
            rows[k] = tuple([name] + list(rows[j][1:]))
    if what is not None:
        SIGS.update(r[9] for r in rows if len(r) > 9 and r[9])
        if extent is not None:
            for k, r in enumerate(rows):
                if len(r) > 10 and r[2] >= 0:
                    extent[k] = r[10]
    if show is not None and show["k"] in shown:
        sh = shown[show["k"]]
        show.update(unit=_Shown(sh), va=sh["va"], diff=sh["diff"])
    shutil.rmtree(root, ignore_errors=True)
    return rows


class _Shown:
    """What `--show` prints of a unit scored in another process."""
    def __init__(self, sh):
        self.status, self.name, self.badrefs = sh["status"], sh["name"], sh["badrefs"]


_KEYWORDS = set("""if else for while do switch case default break continue return goto sizeof new delete
this true false const static inline virtual void int float double char short long unsigned signed bool
struct class union enum typedef public private protected template operator try catch throw NULL
register volatile extern friend typename namespace using dynamic_cast static_cast const_cast
reinterpret_cast""".split())


def _plain(line):
    """A source line with strings, character constants and // comments blanked."""
    return re.sub(r'"(\\.|[^"\\])*"|\'(\\.|[^\'\\])\'|//.*', lambda m: " " * len(m.group(0)), line)


def body_span(text, line):
    """(first, last) source lines of the function whose first statement is at `line`: back to the
    line that opens it, forward to its closing brace."""
    lines = text.split("\n")
    k = min(line, len(lines)) - 1
    while k > 0 and not (lines[k].startswith("{") or (lines[k][:1] not in " \t{}#/" and "(" in lines[k])):
        k -= 1
    first = k
    depth, seen = 0, False
    for n in range(first, len(lines)):
        t = _plain(lines[n])
        depth += t.count("{") - t.count("}")
        seen = seen or "{" in t
        if seen and depth <= 0:
            return first + 1, n + 1
    return first + 1, len(lines)


def probes(text, first, last):
    """Variants with one `(void) x;` each, per variable of the function: just before the function's
    closing brace, after the statement that first mentions x (its declaration, usually) and after
    the statement that last mentions it.  The end alone says nothing about a variable declared in
    a loop or an inner block (it does not compile there), and where the mention sits can matter:
    one that helps only after a call says the original keeps x alive past that call.  A variant
    that matches says the original uses x once more than the source does."""
    lines = text.split("\n")
    plain = [_plain(l) for l in lines[first - 1:last]]
    count, where = {}, {}
    for k, l in enumerate(plain):
        for m in re.finditer(r"(?<![.>:\w])([a-z_]\w*)\b(?!\s*(\(|::))", l):
            w = m.group(1)
            if w not in _KEYWORDS:
                count[w] = count.get(w, 0) + 1
                where.setdefault(w, []).append(first + k)        # 1-based source line
    names = ["this"] + sorted((w for w, n in count.items() if n >= 2), key=lambda w: -count[w])[:40]
    close = last - 1
    pad = re.match(r"\s*", lines[close - 1] if close > first else "   ").group(0) or "   "

    def after(n):
        """Whether a statement can follow source line n: it ends one, outside a `for(` header."""
        t = _plain(lines[n - 1]).strip()
        return t.endswith(";") and not t.startswith("for") and t.count("(") == t.count(")") and n < close

    out = []
    for w in names:
        out.append(("(void) %s;" % w, "\n".join(lines[:close] + ["%s(void) %s;" % (pad, w)] + lines[close:])))
        at = where.get(w, [])
        spots = []
        if at and after(at[0]):
            spots.append(("after line %d (first mention)" % at[0], at[0]))
        if at and at[-1] != at[0] and after(at[-1]):
            spots.append(("after line %d (last mention)" % at[-1], at[-1]))
        for label, n in spots:
            ind = re.match(r"\s*", lines[n - 1]).group(0)
            out.append(("(void) %s; %s" % (w, label), "\n".join(lines[:n] + ["%s(void) %s;" % (ind, w)] + lines[n:])))
    return out + address_probes(text, first, last)


def address_probes(text, first, last):
    """The address locator: one variant per pointer or scalar local or parameter with `(void) &x;`
    after its declaration (a parameter: at the top of the body).  Taking the address keeps x in its
    stack slot for the whole function; a variant that raises the score says the original does the
    same: it takes x's address (`&x` passed on, `( x = e ) == 0` in a condition, a reference bound to
    it).  Not `this`, not arrays, references or class objects (their address says nothing about a
    register).  Never applied: it is a locator."""
    from . import shapes, units
    core = next((it.core for it in units.items(text) if it.kind == "func" and it.core[0] <= first <= it.core[1]), None)
    if core is None:
        return []
    try:
        fn = shapes.Fn(text, core[0], core[1])
    except (shapes.ParseError, IndexError):
        return []
    t = fn.t

    def plain(ty):
        ty = ty.replace("const", "").strip()
        if ty.endswith("*"):
            return True
        return not ty.endswith(("&", "]")) and all(w in shapes.SCALARS for w in ty.split())

    lines = text.split("\n")
    out, seen = [], set()
    top = fn.line(t[fn.body.t0].s)                         # the body's `{`
    if not fn.text[t[fn.body.t0].e:fn.lend(t[fn.body.t0].s)].strip():
        ind = fn.indent(fn.body.kids[0]) if fn.body.kids and fn.region(fn.body.kids[0]) else "   "
        for name, ty in fn.params.items():
            if name in seen or not plain(ty):
                continue
            seen.add(name)
            out.append(("(void) &%s; at the top (a parameter, %s; an address locator, never applied)" % (name, ty),
                        "\n".join(lines[:top] + ["%s(void) &%s;" % (ind, name)] + lines[top:])))
    elif fn.text == text:
        # a body that goes on after its `{` on the same line (`{ return x; }`): the probe right after the brace
        e = t[fn.body.t0].e
        for name, ty in fn.params.items():
            if name in seen or not plain(ty):
                continue
            seen.add(name)
            out.append(("(void) &%s; at the top (a parameter, %s; an address locator, never applied)" % (name, ty),
                        text[:e] + " (void) &%s;" % name + text[e:]))
    for n in fn.nodes:
        if not n.decl or n.parent is None or n.parent.kind != "block" or fn.region(n) is None:
            continue
        for d in n.decl.decls:
            name = t[d[0]].text
            ty = shapes.norm(fn.tx(n.decl.a, n.decl.b) + " " + d[1]) + ("[]" if d[4] else "")
            if name in seen or not plain(ty):
                continue
            seen.add(name)
            at = fn.line(fn.E(n))
            out.append(("(void) &%s; after line %d (its declaration, %s)" % (name, at, ty),
                        "\n".join(lines[:at] + ["%s(void) &%s;" % (fn.indent(n), name)] + lines[at:])))
    return out


def reference_params(text, first, last):
    """The function's reference parameters, [(name, type)], for --probe-address's note: no statement marks a
    reference parameter's own record (`&p` is its value; reference/BCC32-ALLOCATOR.md, "Every address
    node"), so it gets no `(void) &p;` variant; a reference the original homes and reloads at each use was a
    pointer there, and the pointer form is the thing to try by hand."""
    from . import shapes, units
    core = next((it.core for it in units.items(text) if it.kind == "func" and it.core[0] <= first <= it.core[1]), None)
    if core is None:
        return []
    try:
        fn = shapes.Fn(text, core[0], core[1])
    except (shapes.ParseError, IndexError):
        return []
    head = "\n".join(text.split("\n")[core[0] - 1:core[1]]).split("{")[0]
    out = []
    for name, ty in fn.params.items():
        if not ty.replace(" ", "").endswith("&"):
            continue
        m = re.search(r"([\w:<>\s\*]*?)&\s*%s\b" % re.escape(name), head)   # the declared spelling, `const` kept
        out.append((name, " ".join(m.group(1).split()) + " &" if m and m.group(1).strip() else ty))
    return out


def reference_note(name, ty):
    base = re.sub(r"\s*&$", "", ty.strip())
    return ("--probe-address: %s (%s) is a reference parameter: nothing in the source marks its own record, so no "
            "variant is compiled for it; if the original reloads it from a stack home at each use, try the pointer "
            "form by hand (`%s *%s`, `*%s` or `%s->` at its uses, `&` at the callers) and then `(void) &%s;`"
            % (name, ty, base, name, name, name, name))


ACCESSOR_CAP = 30
ACCESSOR = "accessor probe"          # the label's head: a locator, never applied


def _chain_start(t, j, lo):
    """The first token of the postfix chain that ends at token j (`p`, `a->b`, `x[ i ]`, `f( .. )`, `( e )`), or
    None (a qualified name, nothing a chain starts with)."""
    from . import shapes
    while j >= lo:
        x = t[j]
        if x.text in (")", "]"):
            d, o = 0, j
            while o >= lo:
                if t[o].text in (")", "]"):
                    d += 1
                elif t[o].text in ("(", "["):
                    d -= 1
                    if d == 0:
                        break
                o -= 1
            if o < lo:
                return None
            if x.text == "]" or (o - 1 >= lo and t[o - 1].kind == "id" and t[o - 1].text not in shapes._NOT_TYPE):
                j = o - 1
                continue
            start = o
        elif x.kind == "id":
            start = j
        else:
            return None
        if start - 1 >= lo and t[start - 1].text == "::":
            return None
        if start - 1 >= lo and t[start - 1].text in (".", "->"):
            j = start - 2
            continue
        return start
    return None


def class_accessor(types, cname, member, how, seen=None):
    """The class's own one-line inline that does what the probe does to `member` (how: get, set, at), searched
    in the class body and its bases -> its name, or None."""
    from . import shapes
    if types is None or not cname:
        return None
    seen = seen or set()
    base = shapes.norm(cname).rstrip("&*").split("<")[0].split("::")[-1]
    if base in seen:
        return None
    seen.add(base)
    hit = types._class(base)
    if hit is None:
        return None
    text, brace = hit[0], hit[1]
    body = shapes._strip_comments(text[brace:shapes._brace_end(text, brace)])
    m_ = r"(?:this\s*->\s*)?%s" % re.escape(member)
    pat = {"get": r"\b(\w+)\s*\(\s*(?:void\s*)?\)\s*(?:const\s*)?\{\s*return\s*\(?\s*%s\s*\)?\s*;\s*\}" % m_,
           "set": r"\b(\w+)\s*\(\s*[^(),]+\)\s*\{\s*%s\s*=\s*\w+\s*;\s*\}" % m_,
           "at": r"\b(\w+)\s*\(\s*[^(),]+\)\s*(?:const\s*)?\{\s*return\s*\(?\s*%s\s*\[\s*\w+\s*\]\s*\)?\s*;\s*\}" % m_}[how]
    g = re.search(pat, body)
    if g:
        return g.group(1)
    for b in hit[3]:
        r = class_accessor(types, b, member, how, seen)
        if r:
            return r
    return None


def method_decl(types, cname, m, seen=None):
    """The one declaration of member function m in class cname or a base -> (result type, [parameter types]) as
    the class body writes them, or None (not in view, static, overloaded, a parameter this cannot read)."""
    from . import shapes
    if types is None or not cname:
        return None
    seen = seen or set()
    base = shapes.norm(cname).rstrip("&*").split("<")[0].split("::")[-1]
    if base in seen:
        return None
    seen.add(base)
    hit = types._class(base)
    if hit is None:
        return None
    text, brace = hit[0], hit[1]
    body = shapes._strip_comments(text[brace:shapes._brace_end(text, brace)])
    found = []
    for g in re.finditer(r"(?:^|[;{}:])\s*((?:virtual\s+|static\s+|inline\s+)*)((?:const\s+)?[\w:]+(?:\s*<[^;{}()]*>)?"
                         r"[\s*&]*?)\s*\b%s\s*\(([^(){};]*)\)" % re.escape(m), body):
        if "static" in g.group(1) or shapes.norm(g.group(2)) in ("return", "else", "new", "delete", ""):
            return None
        params = []
        for part in [x.strip() for x in g.group(3).split(",")] if g.group(3).strip() not in ("", "void") else []:
            part = part.split("=")[0].strip()
            q = re.match(r"^(.*?[\w>*&])\s*\b(\w+)$", part)
            # `T name`, `T *name`: the last word is the name unless the type is one word (`Int32`)
            if q and (re.search(r"[*&>]\s*$", q.group(1)) or re.search(r"\w\s+\w|^\w[\w:]*$", q.group(1))) \
                    and q.group(2) not in shapes.SCALARS:
                part = q.group(1).strip()
            if not part or "[" in part or "(" in part:
                return None
            params.append(part)
        found.append((" ".join(g.group(2).split()), params))
    if len(found) > 1:
        return None
    if found:
        return found[0]
    for b in hit[3]:
        r = method_decl(types, shapes.norm(b), m, seen)
        if r:
            return r
    return None


CALL_CAP = 30


def accessor_probes(text, first, last, cfg=None, cap=ACCESSOR_CAP):
    """The accessor locator: for each direct access in the function to a data member of another object (`p->m`,
    `p->m[ i ]`, `r.m` through a reference; not `this`'s, not a member function call), the access through a
    one-line member inline of a class derived from the member's, injected above the function (`struct ssmProbe_m :
    C { T get() const { return m; } };`): a read `p->m` -> `static_cast<const ssmProbe_m *>( p )->get()`, a store
    `p->m = e;` -> `..->set( e );`, an element read `p->v[ i ]` -> `..->at( i )`.  A member inline, not a free
    function: a free `static inline` setter of two parameters gives addHudElement a stack slot more (419 bytes
    against 409), the member form gives the original's (MATCH, as `setWatchedVehicle` does).  An inline's parameter
    and result are candidates (reference/BCC32-ALLOCATOR.md, "The scratch registers"): a variant that raises the
    score says the original went through an inline there.  The first `cap` sites in source order; scalar and pointer
    members whose type is in view.  -> [(label, file text, info)] (info: line, how, class, member, the class's own
    accessor or None).  Never applied: it is a locator."""
    from . import shapes, units
    item = next((it for it in units.items(text) if it.kind == "func" and it.core[0] <= first <= it.core[1]), None)
    if item is None:
        return []
    core = item.core
    try:
        fn = shapes.Fn(text, core[0], core[1], cfg)
    except (shapes.ParseError, IndexError):
        return []
    fn.types = shapes.Types(cfg, text)
    t = fn.t
    b0, b1 = fn.body.t0, fn.body.t1
    head = fn.starts[item.first - 1]                     # the helper goes above the function and its comments

    def scalar(ty):
        if not ty:
            return False
        ty = ty.replace("const", "").strip()
        if ty.endswith("*"):
            return True
        if all(w in shapes.SCALARS for w in ty.split()):
            return True
        td = fn.types.local[1].get(ty) or fn.types.typedefs.get(ty)
        return bool(td) and all(w in shapes.SCALARS for w in shapes.norm(td).split())

    stmt_of = {}
    for n in fn.nodes:
        if n.kind == "simple":
            stmt_of[n.t0] = n
    out, calls = [], []
    for i in range(b0, b1 - 1):
        if t[i].text not in ("->", ".") or t[i + 1].kind != "id":
            continue
        e = i + 2
        if e < b1 and t[e].text == "::":
            continue
        a = _chain_start(t, i - 1, b0 + 1)
        if a is None or t[a].text == "this":
            continue
        if e < b1 and t[e].text == "(":
            # a member function's call on another object: through a pass-through inline of the object's class
            # whose parameters take the arguments by value (each a record of its own: Damage::applyAmount)
            if len(calls) >= CALL_CAP:
                continue
            c = shapes.match_close(t, e)
            if t[a].text == "(" and a + 3 == i - 1 and t[a + 1].text == "&" and t[a + 2].kind == "id":
                oty = (fn.type_of(a + 2, a + 3) or "").rstrip("&").strip()
                oty = oty + " *" if oty and not oty.endswith("*") else None
            else:
                oty = fn.type_of(a, i)
            if not oty:
                continue
            cls = (shapes._deref(oty) if t[i].text == "->" else oty.rstrip("&")).strip()
            if not cls or cls.endswith("*") or (t[i].text == "->" and not oty.endswith("*")):
                continue
            member = t[i + 1].text
            decl = method_decl(fn.types, cls, member)
            if decl is None:
                continue
            ret, ptypes = decl
            commas = [k for k, op, lv in shapes.top_ops(t, e + 1, c) if op == ","] if c > e + 1 else []
            nargs = 0 if c == e + 1 else len(commas) + 1
            if nargs != len(ptypes) or not nargs:
                continue
            obj = fn.tx(a, i)
            objarg = obj if t[i].text == "->" else "&" + obj
            names = ["a%d" % k for k in range(nargs)]
            helper = "struct ssmProbe_%s : %s { %s call( %s ) { %s%s( %s ); } };" % (
                member, cls, ret, ", ".join("%s %s" % (ty, nm) for ty, nm in zip(ptypes, names)),
                "" if shapes.norm(ret) == "void" else "return ", member, ", ".join(names))
            call = "static_cast<ssmProbe_%s *>( %s )->call( %s )" % (member, objarg, fn.tx(e + 1, c))
            line = fn.line(t[a].s)
            body = text[:head] + helper + "\n" + text[head:t[a].s] + call + text[t[c].e:]
            what = "%s%s%s( .. ) called" % (obj, t[i].text, member)
            calls.append(("%s: line %d %s -> an inline taking its %d argument%s by value" % (
                ACCESSOR, line, what, nargs, "" if nargs == 1 else "s"), body,
                {"line": line, "how": "call", "class": cls, "member": member, "what": what, "has": None}))
            continue
        if t[i].text == ".":
            # only through a reference: a local struct's member is no other object's
            if e - a != 3 or t[a].kind != "id" or not (fn.type_of_name(t[a].text, a) or "").endswith("&"):
                continue
        if a - 1 >= b0 and t[a - 1].text in ("&", "++", "--"):
            continue
        oty = fn.type_of(a, i)
        if oty is None:
            continue
        cls = shapes._deref(oty) if t[i].text == "->" else oty
        if not cls or cls.endswith("*") or t[i].text == "->" and not oty.endswith("*"):
            continue
        member = t[i + 1].text
        obj = fn.tx(a, i)
        objarg = obj if t[i].text == "->" else "&" + obj
        mty = fn.type_of(a, e)
        how, s, endpos, call, helper, ty = None, t[a].s, None, None, None, None
        if e < b1 and t[e].text == "[":
            c = shapes.match_close(t, e)
            if c + 1 < b1 and (t[c + 1].text in shapes._ASSIGN or t[c + 1].text in ("++", "--", "[", ".", "->")):
                continue
            ty = fn.type_of(a, c + 1)
            how, endpos = "at", t[c].e
            call = "static_cast<const ssmProbe_%s *>( %s )->at( %s )" % (member, objarg, fn.tx(e + 1, c))
            helper = "struct ssmProbe_%s : %s { %s at( int i ) const { return %s[ i ]; } };" % (member, cls, ty, member)
        elif e < b1 and t[e].text == "=":
            st = stmt_of.get(a)
            if st is None or st.decl or t[st.t1 - 1].text != ";":
                continue
            if next((k for k, op, lv in shapes.top_ops(t, st.t0, st.t1 - 1) if op == "="), None) != e:
                continue
            ty = mty
            how, endpos = "set", t[st.t1 - 2].e
            call = "static_cast<ssmProbe_%s *>( %s )->set( %s )" % (member, objarg, fn.tx(e + 1, st.t1 - 1))
            helper = "struct ssmProbe_%s : %s { void set( %s v ) { %s = v; } };" % (member, cls, ty, member)
        elif e < b1 and (t[e].text in shapes._ASSIGN or t[e].text in ("++", "--")):
            continue
        else:
            ty = mty
            if ty and ty.endswith("]"):
                continue                                     # an array's value
            how, endpos = "get", t[i + 1].e
            call = "static_cast<const ssmProbe_%s *>( %s )->get()" % (member, objarg)
            helper = "struct ssmProbe_%s : %s { %s get() const { return %s; } };" % (member, cls, ty, member)
        if not scalar(ty):
            continue
        if len(out) >= cap:
            break
        line = fn.line(s)
        body = text[:head] + helper + "\n" + text[head:s] + call + text[endpos:]
        what = {"get": "%s->%s read" % (obj, member) if t[i].text == "->" else "%s.%s read" % (obj, member),
                "set": "%s%s%s written" % (obj, t[i].text, member),
                "at": "%s%s%s[ .. ] read" % (obj, t[i].text, member)}[how]
        label = "%s: line %d %s -> %s" % (ACCESSOR, line, what, call if len(call) < 60 else call[:57] + "...")
        out.append((label, body, {"line": line, "how": how, "class": cls, "member": member, "what": what,
                                  "has": class_accessor(fn.types, cls, member, how)}))
    return out + calls


def accessor_report(rows, infos, base, extent):
    """What --probe-accessor found: the sites that raise the layout-blind (or the exact) score, best first, each with
    how much, whether the function's size moves toward the original's, and whether the class already has the
    inline -> lines."""
    out, hits = [], []
    orig = extent.get(0) if extent else None
    for k, r in enumerate(rows):
        info = infos.get(r[0])
        if not k or info is None or r[2] < 0:
            continue
        if r[1] == "MATCH" or r[3] > base[3] or (r[3] == base[3] and r[2] > base[2]):
            hits.append((r[1] != "MATCH", -(r[3] - base[3]), -(r[2] - base[2]), k))
    for _, _, _, k in sorted(hits):
        r, info = rows[k], infos[rows[k][0]]
        size = ""
        if orig:
            d0, d1 = abs(base[5] - orig), abs(r[5] - orig)
            size = "; %d -> %d bytes (the original's %d: %s)" % (base[5], r[5], orig, "nearer" if d1 < d0 else
                                                                  "further" if d1 > d0 else "no nearer")
        has = ("the class has `%s()`: use it" % info["has"]) if info["has"] else \
            "no accessor in the class: a new one is a judgement: look for it in Tribes"
        if info["how"] == "call":
            has = ("the original calls %s::%s through an inline of that class whose parameters take the arguments "
                   "by value (each a register candidate: below the cut it is stored before the call and loaded as "
                   "the argument); constants among the arguments may be the inline's own (Damage::applyAmount( "
                   "entry, amount ) { apply( entry, 0, amount, 0, 1 ); }): look for it in the class and in the "
                   "other callers that pass the same constants" % (info["class"], info["member"]))
        out.append("accessor probe #%d: line %d, %s%s: the layout-blind score %+d (exact %+d)%s; %s" % (
            k, info["line"], info["what"], " (MATCH)" if r[1] == "MATCH" else "", r[3] - base[3], r[2] - base[2], size, has))
    if not hits:
        out.append("accessor probes: none of %d raises the score" % len(infos))
    return out


def each_hint(text, pattern, first=1, last=None):
    """Why --each's REGEX matches nowhere in lines first..last: where it matches outside them, or the longest start of
    the pattern that compiles and matches there and the text that follows that match (where the rest fails)."""
    lines = text.split("\n")
    last = last or len(lines)
    lo = sum(len(l) + 1 for l in lines[:first - 1])
    hi = sum(len(l) + 1 for l in lines[:last])
    try:
        out = [text.count("\n", 0, m.start()) + 1 for m in re.finditer(pattern, text, re.M)]
    except re.error as e:
        return "the pattern does not compile: %s" % e
    if out:
        return "it matches outside lines %d-%d only, at line %s" % (first, last, ", ".join(map(str, out[:6])))
    seg = text[lo:hi]
    for k in range(len(pattern) - 1, 0, -1):
        try:
            m = re.search(pattern[:k], seg, re.M)
        except re.error:
            continue
        if m and m.end() > m.start():
            ln = first + seg.count("\n", 0, m.start())
            return ("nearest: its first %d characters %s match at line %d %s; the text after that is %s, where the "
                    "pattern goes on %s (a trailing `//` comment, blanks and line breaks count)"
                    % (k, _clip(pattern[:k]), ln, _clip(m.group(0)), _clip(seg[m.end():m.end() + 40]), _clip(pattern[k:])))
    return "no part of its start matches there"


def each(text, pattern, repl, first=1, last=None, limit=200):
    """One variant per place the pattern matches in lines first..last: that match replaced, the
    rest left alone.  -> [(label, file text, line, (start, end, new text))]"""
    lines = text.split("\n")
    last = last or len(lines)
    lo = sum(len(l) + 1 for l in lines[:first - 1])
    hi = sum(len(l) + 1 for l in lines[:last])
    out = []
    for m in re.finditer(pattern, text, re.M):
        if not lo <= m.start() < hi:
            continue
        new = m.expand(repl)
        if new == m.group(0):
            continue
        n = text.count("\n", 0, m.start()) + 1
        out.append(("line %d: %s" % (n, " ".join(m.group(0).split())[:56]), text[:m.start()] + new + text[m.end():], n,
                    (m.start(), m.end(), new)))
        if len(out) >= limit:
            break
    return out
