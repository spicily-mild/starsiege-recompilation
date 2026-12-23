"""`ssm alloc FILE NAME --source --target T`: the source for a proven table, found by the weight model.

A table rewrite (`--rewrite SPEC`) proves what the original's candidate table is ("x must outrank y", "one entry more
above z"); the source that gives it is usually a few rewrites that change no code alone, only which ifs fold, at what
loop level a mention is, how many definitions or entries there are (reference/BCC32-ALLOCATOR.md, "Which ifs are
halved: the fold", "Phantom entries").  Each such rewrite compiles to the same object by itself, so a climb over
compiled scores never takes it; matches have needed two to five together.  This module scores COMBINATIONS of them with
the live model (ssm/live.py `weigh`: no compile), keeps those that move the target's entries toward the target and
change no other ordering of the table, and hands the best few to `ssm try`'s compiler.

The base is the compiler's own table (alloc.table: weights, creation indices); a variant's table is the base's with
each named entry moved by the model's DIFFERENCE between the variant's text and the base's (so where the model and the
compiler disagree on an entry's weight, the compiler's weight is kept and only the change is the model's), entries a
variant removes (a merged local) dropped, entries it adds (a split local, a counter of its own) put in at the model's
weight, and the table sorted as bcc32 sorts it (priority descending, the entry made first ahead on a tie).  Locals of
one name in different scopes are separate records: the model splits their mentions by the declaration in scope
(`name`, `name#2`, ..) and pairs them with the table's entries of that name in creation order; a name a variant renames
(bodydecl's `v2`) is paired back.  A temporary (an inline's records: no name, no line) is placed at a call its creation
neighbours bound (`Model.anchor`) and scaled by that call's block weight: a guess, judged with TEMP_SLACK.

The search (`explore`): each variant weighed once; combinations to --depth by adding the members' changes; the best
weighed whole; ranked (reaching the target with no other ordering changed, the fewest rewrites and the least moved table
first); compiled; then rounds that add one rewrite of any kind to the best compiled ones (a code change the model does
not see: a branch sense), the lines whose code still differs first.

Targets (`--target`, a comma list of items, all required; `|` between lists: any of them):

    X>Y      X ranks above Y              X<Y      X ranks below Y
    X>@P     X ranks above position P     X<@P     X at position P or below (0 is the first)
    X@P      X at position P              -X       X out of the colouring (position 31 or below)
    +N@P     N entries more, at positions P..P+N-1 (the source of `--rewrite pad@P`)

X, Y: a name the table gives one entry, `cN` (its creation index, as `--table` prints it) or `@tempK`.
"""
import itertools
import os
import re

from . import live

CAP = 31
SEEDS = 4                       # compiled combinations each round extends
# the rewrites that change weights, folds, definitions or entries and keep the meaning (ssm/shapes.py)
WEIGHT_KINDS = ("elsebreak", "elsereturn", "earlyret", "earlyblock", "gatenest", "ifchain", "reversecond", "forwhile",
                "zeroinit", "mergevar", "splitvar", "sharedcounter", "splitcounter", "bodydecl", "movetouse", "casesink")
INF = 1 << 40


class TEntry:
    """One entry of a table: key (("c", cN) for the compiler's, ("new", name) for one a variant adds), its label,
    counted uses, priority, creation (a float: an added entry sits between two made ones), whether it is a temporary
    and whether its address is taken."""
    __slots__ = ("key", "name", "count", "prio", "c", "temp", "addr", "made", "guess", "rord")

    def __init__(self, key, name, count, prio, c, temp=False, addr=False, made="list"):
        self.key, self.name, self.count, self.prio, self.c, self.temp, self.addr = key, name, count, prio, c, temp, addr
        self.made = made                                # loop pass, list or counting (alloc.creation)
        self.guess = None                               # a temporary scaled by its call (Model.anchor): the factor
        self.rord = None                                # (its place among the records of its name, how many there are)

    def copy(self):
        x = TEntry(self.key, self.name, self.count, self.prio, self.c, self.temp, self.addr, self.made)
        x.guess, x.rord = self.guess, self.rord
        return x

    def __repr__(self):
        return "%s:%s %s" % (cname(self), self.name, live.fmt_uses(self.prio) if self.prio > 0 else self.prio)


def cname(e):
    return "c%d" % e.key[1] if e.key[0] == "c" else "new %s" % e.key[1]


def order(entries):
    """bcc32's sort: priority descending, stable in creation order (reference/BCC32-ALLOCATOR.md, 0x411a60)."""
    return sorted(entries, key=lambda e: (-e.prio, e.c))


def from_alloc(t):
    """The compiler's table (alloc.table's dump) -> [TEntry] in its sorted order."""
    from . import alloc
    d = t["dump"]
    sorted_ = d.get("SORTED") or []
    counted = {e.rec: e for e in d.get("COUNTED") or []}
    made = alloc.creation(t)
    # the record list (declaration order, every record, those with no entry too): a local's place among the records
    # of its name pairs it with the model's instance of that declaration (`instances`), even in a full table
    rord, seen = {}, {}
    for r in d.get("R") or []:
        nm = r[-1]
        rec = int(r[0], 16)
        rord[rec] = (nm, seen.get(nm, 0))
        seen[nm] = seen.get(nm, 0) + 1
    out = []
    for e in sorted_:
        c, how = made.get(e.rec, (1 << 20, "counting"))
        cnt = counted[e.rec].w if e.rec in counted else e.w
        x = TEntry(("c", c), alloc.label(sorted_, e), cnt, e.w, float(c), e.temp or e.name.startswith("<"),
                   bool(e.flags & 0x20), how)
        if e.rec in rord and rord[e.rec][0] == x.name:
            x.rord = (rord[e.rec][1], seen[x.name])
        out.append(x)
    return out


def _ckey(w):
    return (not w.looped, w.first)


# ---------------------------------------------------------------------------------------------
# the model of a text

_DECL_NEXT = ("=", ";", ",", "[", "(", ")")


class Model:
    """The live model over the base text's function and over any variant of it: parse nothing but tokens, so a
    variant costs one `live.weigh` (milliseconds).  `names`: the candidates to weigh (the table's names, the function's
    declared locals and parameters, `this`); `members`: `this`'s members when the class's type records are known."""

    def __init__(self, text, first, last, names, members=None, agg=(), globals_=()):
        self.text, self.first, self.last = text, first, last
        self.members, self.agg, self.globals = members, set(agg), globals_
        self.names = list(dict.fromkeys(names))
        lines = text.split("\n")[first - 1:last]
        self.toks = set(live.tokens(lines))
        self.base = self.weigh_lines(lines, self.names)

    def weigh_lines(self, lines, names):
        return live.weigh(lines, names, self.members, self.agg, self.globals)

    def lines_of(self, body):
        d = body.count("\n") - self.text.count("\n")
        return body.split("\n")[self.first - 1:self.last + d]

    def of(self, body):
        """A variant's text -> {name: live.Weighed}, the names it adds included (an identifier the base function does
        not have, declared: a split local, a counter of its own)."""
        from . import shapes, trial
        lines = self.lines_of(body)
        toks = live.tokens(lines)
        new = []
        for k, x in enumerate(toks):
            if x in self.toks or x in new or not re.match(r"[A-Za-z_]\w*$", x) or x in trial._KEYWORDS:
                continue
            p = toks[k - 1] if k else ""
            if k + 1 < len(toks) and toks[k + 1] in _DECL_NEXT and (p in ("*", "&") or (
                    re.match(r"[A-Za-z_]\w*$", p) and (p not in trial._KEYWORDS or p in live._TYPEWORDS))):
                if not shapes.VALUE_CLASS.match(p):
                    new.append(x)
        return self.weigh_lines(lines, self.names + new)

    def anchor(self, base):
        """Each temporary of the table (an inline's records, made on the record list or by the loop pass) placed at a
        call of the base text: the first call after the named entry made just before it (by the same pass) and before
        the one made just after; its weight then follows that call's block weight in a variant (`predict`).  The
        table does not say which inline made a temporary, so this is the model's guess: the neighbours in creation
        order bound where the expansion was met.  Sets base weights' `anchors` {entry key: (callee, occurrence)}."""
        mb = self.base
        toks = mb.toks
        calls, seen = [], {}
        body = next((k for k, t in enumerate(toks) if t == "{"), len(toks))
        for k in range(body, len(toks) - 1):
            t = toks[k]
            if toks[k + 1] == "(" and (t, seen.get(t, 0)) in mb.calls:
                calls.append((k, (t, seen.get(t, 0))))
                seen[t] = seen.get(t, 0) + 1
        inst = instances(base, mb)
        named = sorted((e.c, e.made, mb[inst[e.key]].first if e.made == "loop pass" else mb[inst[e.key]].decl)
                       for e in base if e.key in inst and e.name != "this")
        mb.anchors = {}
        for e in base:
            if not e.temp or e.made not in ("list", "loop pass"):
                continue
            mine = [x for x in named if x[1] == e.made]
            lo = max((p for c, _, p in mine if c < e.c), default=-1)
            hi = min((p for c, _, p in mine if c > e.c), default=len(toks))
            hit = next((key for k, key in calls if lo < k < hi), None)
            if hit is not None:
                mb.anchors[e.key] = hit


def instances(base, mb):
    """{entry key: the model's name for it}: a name one entry has is itself; a name several entries have (locals of
    one name in different scopes) pairs the entries in creation order with the model's `name`, `name#2`, .. in the
    model's creation order, when there are as many of each; else those entries are not moved.  Cached on mb."""
    cache = getattr(mb, "inst", None)
    if cache is not None and cache[0] is base:
        return cache[1]
    groups = {}
    for e in base:
        if not e.temp:
            groups.setdefault(e.name, []).append(e)
    out = {}
    for name, es in groups.items():
        if len(es) == 1:
            if name in mb:
                out[es[0].key] = name
            continue
        ms = sorted((n for n in mb if n == name or n.startswith(name + "#")), key=lambda n: _ckey(mb[n]))
        md = sorted(ms, key=lambda n: mb[n].decl)
        if all(e.rord is not None for e in es) and es[0].rord[1] == len(md):
            # by the record list: the k-th record of the name is the k-th declaration
            for e in es:
                out[e.key] = md[e.rord[0]]
        elif len(ms) == len(es):
            for e, n in zip(sorted(es, key=lambda e: e.c), ms):
                out[e.key] = n
    mb.inst = (base, out)
    return out


def predict(base, mb, mv):
    """The table a variant gives: base (the compiler's sorted table) with each named entry moved by the model's
    difference (mv - mb), entries whose name the variant no longer mentions dropped, names it adds entered at the
    model's weight in the model's creation order -> (sorted [TEntry], {name: change in uses}, notes)."""
    inst = instances(base, mb)
    out, moved = [], {}
    anchors = getattr(mb, "anchors", None) or {}
    # a record renamed by the variant (bodydecl's `v2` for the second `v`, a split's new name for an instance the
    # model called `v#2`): the base's names the variant lacks paired with the names it adds, in creation order, by stem
    gone = [n for n in mb if n not in mv]
    added = [n for n in mv if n not in mb and mv[n].prio is not None]
    ren = {}
    for stem in {n.split("#")[0] for n in gone}:
        # the instances renumber when one is renamed (`ev#3` becomes `ev#2`): pair every instance of the stem, in
        # declaration order, with the variant's (its renamed ones included)
        a = sorted((n for n in mb if n.split("#")[0] == stem), key=lambda n: mb[n].decl)
        b = sorted((n for n in mv if n.split("#")[0] == stem or (n in added and re.match(re.escape(stem) + r"\d+$", n))),
                   key=lambda n: mv[n].decl)
        if len(a) == len(b) and any(n in added for n in b):
            ren.update((x, y) for x, y in zip(a, b) if x != y)
    new_names = [n for n in added if n not in ren.values()]
    for e in base:
        if e.temp and e.key in anchors and mb.calls and mv.calls:
            # a temporary follows its call's block weight (Model.anchor)
            a = anchors[e.key]
            wb, wv = mb.calls.get(a), mv.calls.get(a)
            if wb and wv and wb != wv:
                x = e.copy()
                x.count = max(1, (e.count * wv + wb // 2) // wb)
                x.guess = wv / wb
                if e.prio > 0:
                    x.prio = max(1, (e.prio * wv + wb // 2) // wb)
                moved["(%s)" % cname(e)] = x.count - e.count
                out.append(x)
                continue
        mn = inst.get(e.key)
        if mn is None:
            out.append(e)
            continue
        w = mv.get(ren.get(mn, mn))
        if w is None:
            moved[mn] = None                            # merged away: no record, no entry
            continue
        d = w.uses - mb[mn].uses
        if d == 0:
            out.append(e)
            continue
        moved[mn] = d
        x = e.copy()
        x.count = max(0, e.count + d)
        if e.addr or w.addr:
            p = (x.count >> 2) - 0x2ff
            x.prio = -1 if p <= 0 else p
        elif e.prio == e.count or e.prio > 0:
            x.prio = x.count
        out.append(x)
    # creation: the model's order of the named entries; where it differs from the base's, the made indices of the
    # names that survive are dealt out again in the variant's order, and an added name sits after the one before it
    named = [e for e in out if e.key in inst]
    new = new_names
    if named or new:
        back = {v: k for k, v in ren.items()}
        vorder = [back.get(n, n) for n in sorted([ren.get(inst[e.key], inst[e.key]) for e in named] + new,
                                                 key=lambda n: _ckey(mv[n]))]
        border = sorted([inst[e.key] for e in named], key=lambda n: _ckey(mb[n]))
        surv = [n for n in vorder if n not in new]
        cs = sorted(e.c for e in named)
        byname = {inst[e.key]: e for e in named}
        if surv != border:
            where = {id(e): k for k, e in enumerate(out)}
            for n, c in zip(surv, cs):
                if byname[n].c != c:
                    x = byname[n].copy()
                    x.c = c
                    out[where[id(byname[n])]] = x
                    byname[n] = x
        prev = -0.5
        k = 0
        for n in vorder:
            if n in new:
                k += 1
                w = mv[n]
                out.append(TEntry(("new", n), n, w.uses, w.prio, prev + k * 1e-3, False, w.addr))
                moved[n] = w.uses
            else:
                prev, k = byname[n].c, 0
    return order(out), moved


# ---------------------------------------------------------------------------------------------
# targets

class Target:
    """Alternatives, each a list of items: ("above", X, Y), ("lt", X, P) (rank < P), ("ge", X, P) (rank >= P),
    ("pad", N, P).  X, Y are entry keys."""

    def __init__(self, alts, text):
        self.alts, self.text = alts, text

    def keys(self, alt=None):
        """The entries the target names (of one alternative when `alt` is given)."""
        out = set()
        for items in (self.alts if alt is None else [self.alts[alt]]):
            for it in items:
                if it[0] == "above":
                    out |= {it[1], it[2]}
                elif it[0] in ("lt", "ge"):
                    out.add(it[1])
        return out

    def pads(self, alt=None):
        return max((sum(it[1] for it in items if it[0] == "pad")
                    for items in (self.alts if alt is None else [self.alts[alt]])), default=0)


def resolve(item, table):
    """A name, cN or @tempK -> the key of the one entry it names; ValueError with the choices when unclear."""
    m = re.match(r"c(\d+)$", item)
    if m:
        hit = [e for e in table if e.key == ("c", int(m.group(1)))]
        if not hit:
            raise ValueError("no entry %s" % item)
        return hit[0].key
    m = re.match(r"@temp(\d+)$", item)
    if m:
        k = int(m.group(1))
        if k >= len(table):
            raise ValueError("no entry %s" % item)
        return table[k].key
    hit = [e for e in table if e.name == item]
    if len(hit) == 1:
        return hit[0].key
    if not hit:
        raise ValueError("no entry named %r" % item)
    raise ValueError("%r names %d entries (%s): say which by its creation index" % (
        item, len(hit), ", ".join("%s #%d" % (cname(e), table.index(e)) for e in hit)))


_ITEM = re.compile(r"^(?:(?P<pad>\+(?P<n>\d+)@(?P<pp>\d+))|-(?P<out>[\w@<>]+)|(?P<x>[\w@]+?)\s*(?P<op>>@|<@|>|<|@)\s*(?P<y>[\w@]+))$")


def parse_target(text, table):
    """The --target grammar (the module's doc) -> Target; ValueError on a bad item."""
    alts = []
    for alt in text.split("|"):
        items = []
        for raw in [x.strip() for x in alt.split(",") if x.strip()]:
            m = _ITEM.match(raw)
            if not m:
                raise ValueError("cannot read %r (X>Y, X<Y, X>@P, X<@P, X@P, -X, +N@P)" % raw)
            if m.group("pad"):
                items.append(("pad", int(m.group("n")), int(m.group("pp"))))
            elif m.group("out"):
                items.append(("ge", resolve(m.group("out"), table), CAP))
            else:
                x, op, y = m.group("x"), m.group("op"), m.group("y")
                kx = resolve(x, table)
                if op in (">", "<"):
                    ky = resolve(y, table)
                    items.append(("above", kx, ky) if op == ">" else ("above", ky, kx))
                else:
                    p = int(y)
                    if op == ">@":
                        items.append(("lt", kx, p))
                    elif op == "<@":
                        items.append(("ge", kx, p))
                    else:
                        items += [("lt", kx, p + 1), ("ge", kx, p)]
        if items:
            alts.append(items)
    if not alts:
        raise ValueError("an empty target")
    return Target(alts, text)


def target_from_order(table, final):
    """A target table as positions: `final` a list of the base's positions (None for a pad) -> Target: every pair of
    entries the new order puts the other way round (where one of them is above the cut in either), entries into and
    out of the cut, the pads.  With the freeze (no other ordering changes) it asks for exactly that table."""
    n = len(table)
    real = [k for k in final if k is not None]
    rank = {k: j for j, k in enumerate(final)}
    items = []
    for a, b in itertools.combinations(real, 2):
        if rank[a] < rank[b] and a > b and (min(a, b) < CAP or rank[a] < CAP):
            items.append(("above", table[a].key, table[b].key))
    for k in real:
        if k < CAP <= rank[k]:
            items.append(("ge", table[k].key, CAP))
        elif rank[k] < CAP <= k:
            items.append(("lt", table[k].key, CAP))
    pads = [j for j, k in enumerate(final) if k is None]
    for p, grp in itertools.groupby(enumerate(pads), key=lambda x: x[1] - x[0]):
        g = list(grp)
        items.append(("pad", len(g), g[0][1]))
    # a pair implied by the cut (one in, one out) is kept: it is the same ask
    return Target([items], "from the table")


def say_item(it, table):
    by = {e.key: e for e in table}

    def nm(k):
        e = by.get(k)
        return "%s %s" % (cname(e), e.name) if e else str(k)
    if it[0] == "above":
        return "%s > %s" % (nm(it[1]), nm(it[2]))
    if it[0] == "lt":
        return "%s above #%d" % (nm(it[1]), it[2])
    if it[0] == "ge":
        return "%s at #%d or below" % (nm(it[1]), it[2])
    return "%d entr%s more at #%d" % (it[1], "y" if it[1] == 1 else "ies", it[2])


TEMP_SLACK = 2       # a scaled temporary's weight is a guess: its uses may multiply with the change too (the strnew
                     # temporaries of buildScoreboardColumns: x4 by their call's loop, x8 in the compiler's table)


def _opt(e, up):
    """e's priority as the target is judged: a scaled temporary's (e.guess, its factor) taken the way that favours the
    target, up to TEMP_SLACK further in the direction it moved (the compiler decides; this only ranks)."""
    if e.guess is None or e.prio <= 0:
        return e.prio
    # only where the call changed loop level (x4 or more): a halving's guess is taken as it is (HercPlugin's
    # cameraLockFocus temporaries tie to 1/256: a slack there would call every rewrite near them an answer)
    if up and e.guess >= 3.5:
        return e.prio * TEMP_SLACK
    if not up and e.guess <= 1 / 3.5:
        return e.prio // TEMP_SLACK
    return e.prio


def _gap(x, y):
    """Units x needs to rank above y (0 when it does)."""
    px, py = _opt(x, True), _opt(y, False)
    if (-px, x.c) < (-py, y.c):
        return 0
    return py - px + (1 if x.c > y.c else 0)


def evaluate(target, base, pred, all_=False):
    """-> (missing units of the nearest alternative (INF where an entry is gone), its index, [(item, missing)]);
    with all_, that for every alternative."""
    by = {e.key: e for e in pred}
    rank = {e.key: k for k, e in enumerate(pred)}
    best = None
    every = []
    for ai, items in enumerate(target.alts):
        tot, parts = 0, []
        for it in items:
            m = 0
            if it[0] == "above":
                x, y = by.get(it[1]), by.get(it[2])
                # an entry that must rank below and is gone (merged away) is below everything
                m = INF if x is None else 0 if y is None else _gap(x, y)
            elif it[0] in ("lt", "ge"):
                x = by.get(it[1])
                if x is None:
                    m = INF if it[0] == "lt" else 0
                else:
                    rest = [e for e in pred if e.key != it[1]]
                    p = it[2]
                    if it[0] == "lt" and rank[it[1]] >= p:
                        m = _gap(x, rest[p - 1]) if p - 1 < len(rest) else 0
                    elif it[0] == "ge" and rank[it[1]] < p and p - 1 < len(rest):
                        m = _gap(rest[p - 1], x)
            else:
                n, p = it[1], it[2]
                b = [e.key for e in base]
                hi = b[p] if p < len(b) else None          # the base entry the new ones go above
                lo = b[p - 1] if p > 0 else None           # and below
                have = 0
                for k, e in enumerate(pred):
                    if e.key[0] != "new":
                        continue
                    if (hi is None or k < rank.get(hi, len(pred))) and (lo is None or k > rank.get(lo, -1)):
                        have += 1
                m = max(0, n - have) * live.UNIT
            tot += m
            parts.append((it, m))
        every.append((tot, ai, parts))
        if best is None or tot < best[0]:
            best = (tot, ai, parts)
    return every if all_ else best


def frozen(target, base, pred, loose=False, alt=None):
    """The orderings a variant changes that the target does not name -> [words] (empty: none).  Compared: the
    entries the target does not name, in the colouring's part of the table (the first 31, or all of a smaller
    table), and whether an added entry lands among them when the target asks for none.  `alt`: the alternative the
    variant is judged by (`-c56` asks nothing of c58, `c56<c58` does; `+1@30` allows an entry more)."""
    if loose:
        return []
    named = target.keys(alt)
    pk = {e.key for e in pred}
    bf = [e.key for e in base if e.key not in named and e.key in pk]
    vf = [e.key for e in pred if e.key in set(bf)]
    span = min(len(pred), CAP)
    inside = [e.key for e in pred[:span] if e.key in set(bf)]
    out = []
    k = len(inside)
    if vf[:k] != bf[:k]:
        j = next(i for i in range(k) if vf[i] != bf[i])
        by = {e.key: e for e in pred}
        out.append("%s now ranks where %s did" % (by[vf[j]].name, by[bf[j]].name))
    gone = [e for e in base[:span] if e.key not in pk and e.key not in named]
    if gone:
        out.append("%s gone from the table" % ", ".join(e.name for e in gone))
    if not target.pads(alt):
        # an entry more among the candidates moves every index after it (the colouring's ties go by index)
        last = max((k for k, e in enumerate(pred[:span]) if e.key[0] != "new" and e.prio > 0), default=-1)
        added = [e for k, e in enumerate(pred[:span]) if e.key[0] == "new" and e.prio > 0 and k < last]
        if added:
            out.append("an entry more among the candidates (%s)" % ", ".join(e.name for e in added))
    return out


# ---------------------------------------------------------------------------------------------
# the search

def overlap(ea, eb):
    """shapes.overlap, except that two insertions at one place combine (both inserted: zeroinit's and bodydecl's
    declarations at the function's top, the onRender case)."""
    from . import shapes
    for x in ea:
        for y in eb:
            if x[0] == x[1] == y[0] == y[1]:
                continue
            if shapes.overlap([x], [y]):
                return True
    return False


class Cand:
    """A combination (variant indices) as the model sees it: its text (None until built), table, the names it moved,
    the target's verdict (units missing, the alternative, per item), the orderings it changes that the target does not
    name, its slack toward the target, and `sig`: the table and the declaration order of every weighed name (the
    record list's order, which also lays out the homes of floats and objects) -- two combinations of one `sig` are one
    to the model."""
    __slots__ = ("idx", "body", "pred", "moved", "missing", "alt", "parts", "broken", "signed", "sig")

    def __init__(self, idx, body, pred, moved, ev, broken, signed, homes=()):
        self.idx, self.body, self.pred, self.moved, self.broken, self.signed = idx, body, pred, moved, broken, signed
        self.missing, self.alt, self.parts = ev
        self.sig = (signature(pred), homes)

    def key(self):
        return (bool(self.broken), self.missing, -self.signed, len(self.idx))


def homes(mv):
    """The weighed names in declaration order."""
    return tuple(sorted(mv, key=lambda n: (mv[n].decl, n)))


def make(idx, body, base, mb, mv, target, loose):
    """A combination judged: its table, and the alternative of the target it comes nearest, by the units missing and
    then by the orderings it changes that that alternative does not name."""
    pred, moved = predict(base, mb, mv)
    best = None
    for ev in evaluate(target, base, pred, True):
        br = frozen(target, base, pred, loose, ev[1])
        if best is None or (ev[0], len(br)) < (best[0][0], len(best[1])):
            best = (ev, br)
    return Cand(idx, body, pred, moved, best[0], best[1], signed(target, pred), homes(mv))


def signed(target, pred):
    """Toward-the-target slack, summed over the items of every alternative: a priority gap in units, so a move
    toward the target is seen before it closes."""
    by = {e.key: e for e in pred}
    s = 0
    for items in target.alts:
        for it in items:
            if it[0] == "above" and it[1] in by and it[2] in by:
                s += by[it[1]].prio - by[it[2]].prio
            elif it[0] == "pad":
                s += sum(e.prio for e in pred if e.key[0] == "new" and e.prio > 0)
    return s


def reorders(mb, singles_mv):
    """{variant: (whether it reorders the creation, whether it reorders the declarations)}, computed once per search
    (cached on the dict of singles)."""
    got = getattr(reorders, "_cache", None)
    if got is not None and got[0] is singles_mv and got[1] == len(singles_mv):
        return got[2]
    base_c = sorted(mb, key=lambda n: _ckey(mb[n]))
    base_d = homes(mb)
    out = {}
    for i, mv in singles_mv.items():
        c = [n for n in sorted(mv, key=lambda n: _ckey(mv[n])) if n in mb] != [n for n in base_c if n in mv]
        d = [n for n in homes(mv) if n in mb] != [n for n in base_d if n in mv]
        out[i] = (c, d)
    reorders._cache = (singles_mv, len(singles_mv), out)
    return out


def joined(mb, singles_mv, idx):
    """The model's weights of a combination, assumed additive: each name's change in uses summed over the members,
    a name any member drops dropped, the names they add added, a member's loop and first-mention reading where it
    changed one.  Exact while the members' folds do not meet; `explore` confirms every combination it keeps.
    Positions are tokens of each member's own text, so an order is taken whole from one member: the first that
    reorders the creation (or the declarations) gives every name's place."""
    out = live.WeighedMap()
    reo = reorders(mb, singles_mv)
    src_c = next((i for i in idx if reo[i][0]), None)
    src_d = next((i for i in idx if reo[i][1]), None)
    for n, w in mb.items():
        uses, looped, addr, gone = w.uses, w.looped, w.addr, False
        first = singles_mv[src_c][n].first if src_c is not None and n in singles_mv[src_c] else w.first
        decl = singles_mv[src_d][n].decl if src_d is not None and n in singles_mv[src_d] else w.decl
        for i in idx:
            v = singles_mv[i].get(n)
            if v is None:
                gone = True
                break
            uses += v.uses - w.uses
            if v.looped != w.looped:
                looped = v.looped
            addr = addr or v.addr
        if gone:
            continue
        if w.prio is None:
            prio = None
        elif addr:
            prio = (uses >> 2) - 0x2ff
            prio = -1 if prio <= 0 else prio
        else:
            prio = uses
        out[n] = live.Weighed(uses, prio, looped, first, addr, w.hits, decl)
    for i in idx:
        for n, v in singles_mv[i].items():
            if n not in mb and n not in out:
                out[n] = v
    out.calls = dict(mb.calls or {})
    for i in idx:
        for a, w in (singles_mv[i].calls or {}).items():
            if a in out.calls and w != mb.calls.get(a):
                out.calls[a] += w - mb.calls[a]
    return out


def explore(model, base, target, variants, text, depth=4, beam=300, loose=False, budget=60000, log=None, exact=1500):
    """Combinations of `variants` (shapes' (kind, line, label, edits) over `text`) scored by the model.  Each variant is
    weighed once (one `live.weigh`); a variant the model sees change nothing is no part of a combination.  Then, depth
    by depth, the `beam` best combinations of d-1 are extended by every other variant whose edits do not overlap,
    scored by adding the members' changes (`joined`: no text built, no weighing), and the best kept by (orderings the
    target does not name changed, units missing, slack toward the target).  Last, the `exact` best of all (every one
    that reaches the target first) are built and weighed whole, so a fold two members change together is counted as
    the compiler would.  -> (the combinations weighed whole [Cand], the base Cand, evaluations, the depth reached)."""
    from . import shapes
    mb = model.base
    start = make((), text, base, mb, mb, target, loose)
    evals = 0
    singles, smv = [], {}
    for i, v in enumerate(variants):
        try:
            body = shapes.apply_edits(text, v[3])
        except ValueError:
            continue
        mv = model.of(body)
        evals += 1
        c = make((i,), body, base, mb, mv, target, loose)
        if c.sig == start.sig:
            continue                                     # the model sees no change: no part of a combination
        smv[i] = mv
        singles.append(c)
    pool = [c.idx[0] for c in singles]
    lap = {(a, b) for a, b in itertools.combinations(pool, 2) if overlap(variants[a][3], variants[b][3])}
    approx = {c.idx: c for c in singles}
    level = sorted(singles, key=Cand.key)[:beam]
    reached = 1 if singles else 0
    for d in range(2, depth + 1):
        nxt = []
        seen = set()
        for c in level:
            if c.missing == 0 and not c.broken:
                continue                                  # reached: a longer combination is not wanted
            for i in pool:
                if i in c.idx or any((min(i, j), max(i, j)) in lap for j in c.idx):
                    continue
                s = tuple(sorted(c.idx + (i,)))
                if s in seen or s in approx:
                    continue
                seen.add(s)
                x = make(s, None, base, mb, joined(mb, smv, s), target, loose)
                approx[s] = x
                nxt.append(x)
                if len(approx) >= budget:
                    break
            if len(approx) >= budget:
                break
        if not nxt:
            break
        reached = d
        level = sorted(nxt, key=Cand.key)[:beam]
        if log:
            log("   depth %d: %d combinations scored by the model (members' changes added), %d reach the target"
                % (d, len(nxt), sum(1 for x in nxt if x.missing == 0 and not x.broken)))
        if len(approx) >= budget:
            if log:
                log("   the model budget (%d combinations) is spent at depth %d" % (budget, d))
            break
    # confirm: the text built and weighed whole
    multi = [c for c in approx.values() if len(c.idx) > 1]
    first = sorted([c for c in multi if c.missing == 0], key=lambda c: (len(c.broken), len(c.idx), -c.signed))
    rest = sorted([c for c in multi if c.missing], key=Cand.key)
    every = list(singles)
    bodies = {c.body for c in singles}
    for c in (first + rest)[:exact]:
        try:
            body = shapes.apply_edits(text, [e for j in c.idx for e in variants[j][3]])
        except ValueError:
            continue
        if body in bodies:
            continue
        bodies.add(body)
        evals += 1
        every.append(make(c.idx, body, base, mb, model.of(body), target, loose))
    return every, start, evals + len(approx) - len(singles), reached


def ranked(every, start):
    """The combinations that reach the target (none missing, nothing else broken), fewest rewrites first; then the
    nearest ones."""
    rank0 = {e.key: k for k, e in enumerate(start.pred)}

    def moved(c):
        """How far the table moved: the entries' places summed (the least moved is the likeliest weight-only)."""
        return sum(abs(k - rank0[e.key]) for k, e in enumerate(c.pred[:CAP]) if e.key in rank0)
    good = sorted([c for c in every if c.missing == 0 and not c.broken], key=lambda c: (len(c.idx), moved(c)))
    near = sorted([c for c in every if c.missing and not c.broken and c.missing < start.missing], key=Cand.key)
    # reaching it, but also changing an ordering it does not name: last (a code change may need that), the least moved
    # table first
    other = sorted([c for c in every if c.missing == 0 and c.broken], key=lambda c: (len(c.broken), moved(c), len(c.idx)))
    return unique(good), unique(near), unique(other)


def minimal(cands):
    """The combinations none of whose earlier ones is a part of it (a superset adds a rewrite the rounds try anyway),
    the order kept: the compile budget goes to different answers, not one answer with passengers."""
    out = []
    for c in cands:
        s = set(c.idx)
        if not any(set(o.idx) <= s for o in out):
            out.append(c)
    return out


def signature(pred):
    """A table as the model gives it: each entry's priority and creation, in order (two texts with one signature are
    one table to the model)."""
    return tuple((e.key, e.prio, e.c) for e in pred)


def unique(cands):
    """One combination per table (the first: the fewest rewrites), the order kept."""
    seen, out = set(), []
    for c in cands:
        s = c.sig
        if s not in seen:
            seen.add(s)
            out.append(c)
    return out


def missing_words(c, base):
    """What a combination still lacks, in units: `this 3.09 against argc 3.20: 0.11 short`."""
    out = []
    by = {e.key: e for e in c.pred}
    for it, m in c.parts:
        if not m:
            continue
        if it[0] == "above":
            x, y = by.get(it[1]), by.get(it[2])
            if x is None or y is None:
                out.append("%s: an entry is gone" % say_item(it, base))
                continue
            out.append("%s %s against %s %s: %s short" % (x.name, live.fmt_uses(x.prio), y.name, live.fmt_uses(y.prio),
                                                           _units(m)))
        elif it[0] == "pad":
            out.append("%s: %d missing" % (say_item(it, base), m // live.UNIT))
        else:
            out.append("%s: %s short" % (say_item(it, base), _units(m)))
    return "; ".join(out)


def _units(m):
    return "%d/256 of a use" % m if m < 3 else "%.2f uses" % (m / live.UNIT)


def chain(text, variants, idx):
    """The combination as substitutions, one per rewrite in order -> [(old, new)] (search.write_chain's input)."""
    from . import search, shapes
    subs, cur, done = [], text, []
    for i in idx:
        done.append(i)
        body = shapes.apply_edits(text, [e for j in done for e in variants[j][3]])
        s = search.substitution(cur, body)
        if s is not None:
            subs.append(s)
        cur = body
    return subs


# ---------------------------------------------------------------------------------------------
# the command

def function_range(t, text):
    """The lines first..last of the function whose table `t` is, in `text` -> (first, last) or None."""
    from . import units
    fn = t["fn"]
    lines_at = [s.line for s in fn.segs if s.line]
    if not lines_at:
        return None
    lo = min(lines_at)
    return next((it.core for it in units.items(text) if it.kind == "func" and it.core[0] <= lo <= it.core[1]), None)


def model_for(t, text, first, last, base):
    """The Model of the base text with the table's names, the function's declarations and `this`."""
    from . import shapes
    fn = t["fn"]
    names = [e.name for e in base if not e.temp and not e.name.startswith(("<", "@"))]
    try:
        names += list(shapes.Fn(text, first, last).declared())
    except (shapes.ParseError, IndexError):
        pass
    names += [v for v in fn.vars if v not in names]
    agg = {v for v, a in fn.agg.items() if a}
    m = Model(text, first, last, names, fn.members, agg, fn.globals)
    m.anchor(base)
    return m


def disagreements(model, base, target):
    """The entries a target names whose weight the model gives otherwise than the compiler's table."""
    by = {e.key: e for e in base}
    out = []
    for k in sorted(target.keys(), key=str):
        e = by.get(k)
        if e is None or e.temp:
            continue
        inst = instances(base, model.base)
        w = model.base.get(inst.get(e.key, e.name))
        same = [x for x in base if x.name == e.name and not x.temp]
        if len(same) > 1 and e.key not in inst:
            out.append("%s %s: %d entries have that name (locals of one name in different scopes) and the model "
                       "does not tell them apart: neither is moved" % (cname(e), e.name, len(same)))
        elif w is None:
            out.append("%s %s: the table counts %s, the model does not weigh it (an inline's or a hidden record)"
                       % (cname(e), e.name, live.fmt_uses(e.count)))
        elif abs(w.uses - e.count) > 2:
            out.append("%s %s: the table counts %s, the model %s" % (cname(e), e.name, live.fmt_uses(e.count),
                                                                    live.fmt_uses(w.uses)))
    return out


def _w(p):
    return live.fmt_uses(p) if p > 0 else str(p)


def weights_line(c, base, target):
    """The target's entries' priorities in a combination's table, base -> now, and the entries it adds."""
    by0 = {e.key: e for e in base}
    by = {e.key: e for e in c.pred}
    rk0 = {e.key: i for i, e in enumerate(base)}
    rk = {e.key: i for i, e in enumerate(c.pred)}
    parts = []
    for k in sorted(target.keys(), key=lambda k: by0[k].c if k in by0 else 0):
        a, b = by0.get(k), by.get(k)
        if a is None:
            continue
        parts.append("%s %s -> %s (#%d -> %s)" % (a.name, _w(a.prio), _w(b.prio) if b else "gone", rk0[k],
                                                 "#%d" % rk[k] if k in rk else "-"))
    for e in c.pred:
        if e.key[0] == "new":
            parts.append("new %s %s (#%d)" % (e.name, _w(e.prio), rk[e.key]))
    return ", ".join(parts)


def run(cfg, src, what, t, target_text, text=None, depth=4, compile_k=12, chain_out=None, loose=False, jobs=None,
        beam=300, budget=60000, spec=None, final=None, log=print, rounds=3, round_k=48):
    """`--source --target`: the model's search, then the best combinations compiled -> a summary dict (one row
    per function).  `final`: the target as a table (the base's positions, None for a pad:
    --target-from-rewrite and --solve's verdict) instead of `target_text`."""
    from . import cli, search, shapes, trial
    if text is None:
        with open(src, errors="replace") as f:
            text = f.read()
    base = from_alloc(t)
    res = {"target": target_text or spec or "", "depth": 0, "scored": 0, "compiled": 0, "best": "", "combination": "",
           "missing": ""}
    if [e.key for e in order(base)] != [e.key for e in base]:
        log("   note: the table's order is not priority-then-creation everywhere; the model's sort is used for variants")
    try:
        if final is not None:
            target = target_from_order(base, final)
            target.text = spec or "from --solve"
        else:
            target = parse_target(target_text, base)
    except ValueError as e:
        log("   --target: %s" % e)
        res["missing"] = str(e)
        return res
    rng = function_range(t, text)
    if rng is None:
        log("   --source: no function of the file holds the table's lines")
        return res
    first, last = rng
    model = model_for(t, text, first, last, base)
    log("   target (%s): %s" % (target.text, " | ".join("; ".join(say_item(it, base) for it in items)
                                                       for items in target.alts)))
    for w in disagreements(model, base, target):
        log("   the model and the compiler disagree: %s (the table's weight is the base, the model's difference the change)" % w)
    kinds = [k for k in WEIGHT_KINDS if k in shapes.KINDS]
    try:
        vs, _, _ = shapes.generate(text, first, last, kinds, 1, cfg)
    except (shapes.ParseError, IndexError, ValueError) as e:
        log("   --source: the function does not parse (%s)" % e)
        return res
    vs = [v for v in vs if not shapes.is_locator(shapes.label(v))]
    every, start, evals, reached = explore(model, base, target, vs, text, depth, beam, loose, budget, log)
    res["depth"], res["scored"] = reached, evals
    log("   as it is, by the model: %s%s" % ("the target holds" if start.missing == 0 else missing_words(start, base),
                                           "; also changed: " + "; ".join(start.broken) if start.broken else ""))
    good, near, other = ranked(every, start)
    log("   %d weight-only rewrites of lines %d-%d (%s), %d seen to change the table by the model; %d combinations scored "
        "(depth %d reached), %d reach the target and change nothing else, %d reach it changing another ordering too"
        % (len(vs), first, last, ", ".join(kinds[:6]) + ", ..", sum(1 for c in every if len(c.idx) == 1), evals, reached,
           len(good), len(other)))
    pick = minimal(good + near[:max(2, compile_k // 4)] + other)[:compile_k]
    if not pick and start.missing == 0:
        log("   the target holds in the base text by the model: nothing to combine")
    if not good and other:
        log("   none reaches the target without changing another ordering of the table; %d do changing one (compiled "
            "after the nearest)" % len(other))
    elif not good:
        if near:
            log("   no combination within depth %d reaches the target; the nearest:" % depth)
            for c in near[:3]:
                log("     %s  [%s]" % (missing_words(c, base), " + ".join(shapes.label(vs[i]) for i in c.idx)))
            res["missing"] = "no weight-only rewrite within depth %d gives it; the closest leaves %s" % (
                depth, missing_words(near[0], base))
        elif start.missing:
            res["missing"] = "no weight-only rewrite moves it toward the target (%s)" % missing_words(start, base)
            log("   " + res["missing"])
            # what the rewrites do to the target's entries, so the OPEN line can say why none helps
            keys = target.keys()
            by0 = {e.key: e for e in base}
            shown = 0
            for c in every:
                if len(c.idx) != 1:
                    continue
                by = {e.key: e for e in c.pred}
                ch = ["%s %+.2f" % (by0[k].name, (by[k].prio - by0[k].prio) / live.UNIT) if k in by else "%s gone" % by0[k].name
                      for k in keys if k in by0 and (k not in by or by[k].prio != by0[k].prio)]
                if ch:
                    log("     %s: %s%s" % (shapes.label(vs[c.idx[0]])[:110], ", ".join(ch),
                                           "; also: " + "; ".join(c.broken) if c.broken else ""))
                    shown += 1
                    if shown >= 8:
                        break
            if not shown:
                log("     no rewrite of the family changes the target's entries' weights")
    if not pick:
        return res
    name = t.get("pname") or what
    done = {}                                       # combination -> its compiled row

    def compile_(cands, title):
        bodies = [("as it is", text, "")] + [(" + ".join(shapes.label(vs[i]) for i in c.idx), c.body, "") for c in cands]
        log("   %s: compiling %d (as `ssm try` compiles)" % (title, len(cands)))
        rows = trial.run(cfg, src, name, bodies, None, cli.label_of, cli.load_symbols, cli._find_unit, jobs)
        res["compiled"] += len(cands)
        b0 = rows[0]
        log("   %-6s %13s %13s %6s  %s" % ("", "exact", "layout", "bytes", "combination; the model: the target's entries before -> after"))
        log("   %-6s %13d %13d %6s  as it is" % (b0[1], b0[2], b0[3], b0[5]))
        order_ = sorted(range(1, len(rows)), key=lambda k: (rows[k][1] != "MATCH", -rows[k][3], -rows[k][2], k))
        for n_, k in enumerate(order_):
            r, c = rows[k], cands[k - 1]
            done[c.idx] = (r, c)
            if n_ >= 16:
                continue
            if r[2] < 0:
                log("   %-6s %13s %13s %6s  %s   [%s]" % (r[1], "-", "-", "-", r[0], (r[7] or "")[:80]))
                continue
            log("   %-6s %13s %13s %6s  %s" % (r[1], "%d (%+d)" % (r[2], r[2] - b0[2]), "%d (%+d)" % (r[3], r[3] - b0[3]),
                                                r[5], r[0]))
            log("   %-6s %13s %13s %6s    %s%s%s" % ("", "", "", "", weights_line(c, base, target),
                                                   "; missing: " + missing_words(c, base) if c.missing else "",
                                                   "; also: " + "; ".join(c.broken) if c.broken else ""))
        if len(order_) > 16:
            log("   .. %d more" % (len(order_) - 16))
        return b0

    def best_():
        ok = [v for v in done.values() if v[0][2] >= 0]
        return max(ok, key=lambda v: (v[0][1] == "MATCH", v[0][3], v[0][2], -len(v[1].idx))) if ok else None

    res["compiled"] = 0
    b0 = compile_(pick, "the model's best")
    # then rounds: the best compiled combination with one rewrite more of any kind (one the model sees as no change
    # included: a branch sense, a declaration's place), kept where the model still gives the target; compiled, the
    # best taken on while the score rises (the code's part of the difference that the table does not show)
    extended = set()
    for rnd in range(1, rounds + 1):
        top = best_()
        if top is None or top[0][1] == "MATCH":
            break
        if (top[0][3], top[0][2]) < (b0[3], b0[2]) and top[1].missing:
            log("   no round: the best compiled (%d/%d) is below the text as it is and short of the target" % (
                top[0][2], top[0][4]))
            break
        # the seeds: the best compiled combinations of different scores, not yet extended
        ranked_ = sorted((v for v in done.values() if v[0][2] >= 0 and v[1].idx not in extended),
                         key=lambda v: (-v[0][3], -v[0][2], len(v[1].idx)))
        seeds, scores = [], set()
        for r, c in ranked_:
            if (r[3], r[2]) in scores or len(c.idx) >= depth + rounds:
                continue
            scores.add((r[3], r[2]))
            seeds.append((r, c))
            if len(seeds) >= SEEDS:
                break
        ext = []
        for r, c0 in seeds:
            extended.add(c0.idx)
            # the source lines where the seed's code still differs (trial's row 12), as lines of the base text: a
            # rewrite there goes first (a branch sense, a declaration: the model sees no change in such a one)
            focus = set()
            for f in (r[12] if len(r) > 12 and r[12] else ()):
                lo_, hi_ = shapes.map_span(c0.body, text, f, f)
                focus |= {lo_, hi_}

            def near(x, i):
                lines = {text.count("\n", 0, s) + 1 for s, e, _ in vs[i][3]} | \
                        {text.count("\n", 0, e) + 1 for s, e, _ in vs[i][3]}
                return any(min(lines) - 2 <= f <= max(lines) + 2 for f in focus)
            mine = []
            for i in range(len(vs)):
                if i in c0.idx or any(overlap(vs[i][3], vs[j][3]) for j in c0.idx):
                    continue
                idx2 = tuple(sorted(c0.idx + (i,)))
                if idx2 in done or any(idx2 == x.idx for x in ext):
                    continue
                try:
                    body = shapes.apply_edits(text, [e for j in idx2 for e in vs[j][3]])
                except ValueError:
                    continue
                x = make(idx2, body, base, model.base, model.of(body), target, loose)
                res["scored"] += 1
                if x.missing > c0.missing or len(x.broken) > len(c0.broken):
                    continue
                mine.append((not near(x, i), x.missing, len(x.broken), x.sig == c0.sig, len(mine), x))
            ext += [m[-1] for m in sorted(mine, key=lambda m: m[:5])][:max(1, round_k // len(seeds))]
        if not ext:
            break
        before = (top[0][3], top[0][2])
        compile_(ext, "round %d (%s, each with one rewrite more)" % (
            rnd, ", ".join("%s %d/%d" % (r[1], r[2], r[4]) for r, _ in seeds)))
        now = best_()
        if (now[0][3], now[0][2]) <= before and now[0][1] != "MATCH" and rnd > 1:
            break
    top = best_()
    if top is not None:
        r, c = top
        res["best"] = "%s %d/%d (layout %d; as it is %d/%d, layout %d)" % (r[1], r[2], r[4], r[3], b0[2], b0[4], b0[3])
        res["combination"] = " + ".join(shapes.label(vs[i]) for i in c.idx)
        if chain_out and r[1] != "MATCH" and (r[3], r[2]) <= (b0[3], b0[2]):
            log("   nothing compiled beats the text as it is: %s not written" % chain_out)
        elif chain_out:
            search.write_chain(chain_out, "solve-source", chain(text, vs, c.idx),
                               ["ssm alloc %s %s --source --target '%s': %s" % (os.path.relpath(src, cfg.root), what,
                                                                             target.text, res["best"])])
            log("   the best (%s) written to %s: `ssm try FILE NAME --variants %s --apply solve-source`"
                % (r[1], chain_out, chain_out))
        if r[1] == "MATCH":
            res["missing"] = ""
        elif good or other:
            res["missing"] = ("the model's target is reached; the code still differs (%d of %d): the target is not the "
                              "whole difference, or the model and the compiler disagree on an entry" % (r[2], r[4]))
    return res
