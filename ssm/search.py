"""`ssm try --shapes --climb`: the machine search over a function's source shapes.

What it does, in order (reference/SWEEP-TECHNIQUES.md, rows of kind B and C):

  seeds      the file as it is, the same with its stand-ins taken out (`(void) x;` and `(void) &x;`
             lines in the function: a probe kept to match can be the minimum the climb cannot leave),
             and a previous sweep's best body (`--seed CHAIN.txt`, a chain file this search wrote);
             each is a state of the first frontier (row 34).
  lazy steps each step generates the single rewrites of every state in the frontier and compiles
             them a chunk at a time, best first: rewrites on or next to the source lines whose
             instructions differ (from the object's line records; row 13), then the rest; within that,
             kinds in the learned order (reference/shapes/kinds.tsv; rows 3 and 33), then the state's
             rank.  It stops at the first MATCH (row 3).  Up to BEAM_STEPS steps keep the K best
             distinct outputs (`--beam`); a body that keeps the score and lowers the graded distance
             is a neutral step.  States that compile to the same function bytes are one state (row 31).
  walks      once the steps stall, random walks from the seeds: each walk step a random single
             rewrite of the current body, kept with the permuter's keep probability 0.6 (otherwise the
             walk starts again from a seed; row 5), or with `--metropolis T` accepted when not worse
             and otherwise with probability exp(-delta / T) (row 49).
  occupancy  with `--occupancy`, candidates that tie on the counts are ordered by how many
             (statement, register) pairs hold the occupant the original has there (`ssm live
             --against`; row 4).
  minimise   the best chain with each step left out in turn, until no step can go without losing
             the result (row 17); written as a variants file (`--chain-out`) that `ssm try FILE NAME
             --variants FILE --apply min` applies.
  bounds     `--budget N` compiles, `--patience N` compiles without a better body, and a function
             under 70% layout-blind gets the single rewrites and no climb (row 32).  Every bound says
             what it cut.
"""
import difflib
import math
import os
import random
import re
import time

from . import shapes, trial, units
from .match import MATCH

BEAM_STEPS = 4
CLIMB_STEPS = 8
CHUNK = 2                  # a lazy chunk is CHUNK x the worker count
KEEP_PROB = 0.6            # decomp-permuter's DEFAULT_RAND_KEEP_PROB
FAR = 0.70                 # below this layout-blind fraction a function is structural: single rewrites only
KINDS_FILE = os.path.join("reference", "shapes", "kinds.tsv")


# ---------------------------------------------------------------------------------------------
# the learned order of the kinds

def kind_table(root, path=None):
    """{kind: [compiled, raised, matched]} from reference/shapes/kinds.tsv; where it does not exist
    yet, counted from the sweeps' chains (each kind in a MATCH chain, each in an improving chain)."""
    p = path or os.path.join(root, KINDS_FILE)
    out = {}
    if os.path.exists(p):
        with open(p) as f:
            for line in f.read().splitlines()[1:]:
                r = line.split("\t")
                if len(r) >= 4 and r[1].isdigit():
                    out[r[0]] = [int(r[1]), int(r[2]), int(r[3])]
        return out
    import csv
    d = os.path.join(root, "reference", "shapes")
    for n in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        if not n.startswith("sweep-") or not n.endswith(".tsv"):
            continue
        with open(os.path.join(d, n)) as f:
            for r in csv.DictReader(f, delimiter="\t"):
                chain = r.get("chain") or ""
                better = (r.get("best_layout") or "0").isdigit() and (r.get("before_layout") or "0").isdigit() and \
                    int(r["best_layout"] or 0) > int(r["before_layout"] or 0)
                for k in set(re.findall(r"L\d+ (\w+):", chain)):
                    t = out.setdefault(k, [0, 0, 0])
                    t[1] += better
                    t[2] += r.get("status") == "MATCH"
    return out


def kind_order(root, kinds):
    """The kinds, best first: by MATCH chains, then by the rate of raising the score.  A kind the
    table does not know yet goes before the kinds known to raise nothing (it has to be tried)."""
    t = kind_table(root)

    def rate(k):
        c, r, m = t.get(k, (0, 0, 0))
        known = k in t
        return (-m, -(r / c if c else r), 0 if known and (r or m) else 1 if not known else 2)
    return sorted(kinds, key=lambda k: (rate(k)[2], rate(k)[0], rate(k)[1]))


def update_kinds(root, counts, path=None):
    """Add one run's per-kind counts {kind: [compiled, raised, matched]} to reference/shapes/kinds.tsv
    (made from the sweeps' chains first, where it does not exist yet)."""
    t = kind_table(root, path)
    for k, v in counts.items():
        cur = t.setdefault(k, [0, 0, 0])
        for i in range(3):
            cur[i] += v[i]
    p = path or os.path.join(root, KINDS_FILE)
    with open(p + ".tmp", "w") as f:
        f.write("kind\tcompiled\traised\tmatched\n")
        for k, (c, r, m) in sorted(t.items(), key=lambda kv: (-kv[1][2], -kv[1][1], kv[0])):
            f.write("%s\t%d\t%d\t%d\n" % (k, c, r, m))
    os.replace(p + ".tmp", p)


# ---------------------------------------------------------------------------------------------
# steps as substitutions, for minimising and for chain files

def substitution(before, after):
    """The change from one text to the next as (old, new): the changed lines widened by context until
    the old block occurs once in `before`."""
    a, b = before.split("\n"), after.split("\n")
    ops = [o for o in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes() if o[0] != "equal"]
    if not ops:
        return None
    i1, i2, j1, j2 = ops[0][1], ops[-1][2], ops[0][3], ops[-1][4]
    for ctx in range(0, 40):
        lo, hi = max(0, i1 - ctx), min(len(a), i2 + ctx)
        old = "\n".join(a[lo:hi])
        if old and before.count(old) == 1:
            new = "\n".join(a[lo:i1] + b[j1:j2] + a[i2:hi])
            return old, new
    return None


def replay(text, subs):
    """text with the substitutions made in order -> text or None (one no longer fits)."""
    for old, new in subs:
        if text.count(old) != 1:
            return None
        text = text.replace(old, new)
    return text


def write_chain(path, label, subs, header=None):
    """A variants file of the chain; `header`: comment lines before it (read_variants skips them)."""
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w") as f:
        for h in header or []:
            f.write("# %s\n" % h)
        f.write("== %s\n" % label)
        for old, new in subs:
            f.write("<<<<\n%s\n====\n%s\n>>>>\n" % (old, new))


# ---------------------------------------------------------------------------------------------
# stand-ins

_STANDIN = re.compile(r"^[ \t]*\(void\)\s*&?\s*\w+\s*;[ \t]*(//.*)?\n", re.M)


def strip_standins(text, first, last):
    """The function's `(void) x;` and `(void) &x;` lines removed (lines first..last)."""
    lines = text.split("\n")
    body = "\n".join(lines[first - 1:last]) + "\n"
    new = _STANDIN.sub("", body)
    if new == body:
        return None
    return "\n".join(lines[:first - 1]) + ("\n" if first > 1 else "") + new + "\n".join(lines[last:])


# ---------------------------------------------------------------------------------------------
# the search

def _dist(row):
    return row[8] if len(row) > 8 and row[8] >= 0 else 1 << 30


def key(row, occ=None):
    """Higher is better: MATCH, the layout-blind count, the exact count, the occupancy where it was
    measured, the graded distance (lower is better)."""
    return (row[1] == MATCH, row[3], row[2], occ if occ is not None else -1, -_dist(row))


def off(row, orig):
    """How far the function's length is from the original's (0 when the original's is not known)."""
    return abs(row[5] - orig) if orig else 0


def improves(row, prev, orig=None):
    """Whether `row` is a better body than `prev` (the body it came from, or the best so far).  A MATCH is, and so
    is a higher exact count with the layout-blind count not lower.  A rise of the layout-blind count alone is
    not enough: it needs a lower graded distance (asm.distance, which charges a conditional jump of the inverse
    condition) and a length no further from the original's (`orig`), else it is labels lining up by
    coincidence after the code moved (the chains reviewers refused on 2026-12-01).  Where the length moves
    further away, an exact rise larger than the layout-blind one is that coincidence too (an instruction equal
    exactly is equal with the layout taken out: the excess is addresses and offsets that happen to agree;
    GuiPilotSummaryCtrl::load's refused splitvar: exact +23, layout-blind +6, 2244 -> 2258 bytes against 2241),
    and counts as a layout-blind rise."""
    if row[1] == MATCH:
        return prev[1] != MATCH
    if key(row)[:3] <= key(prev)[:3]:
        return False
    further = off(row, orig) > off(prev, orig)
    if row[2] > prev[2] and not (further and row[2] - prev[2] > row[3] - prev[3]):
        return True
    return _dist(row) < _dist(prev) and not further


def _changed_lines(before, after):
    """The lines (1-based) of `before` and of `after` that a rewrite changed -> (set, set); a pure insertion or
    deletion names the line on each side of it."""
    a, b = before.split("\n"), after.split("\n")
    la, lb = set(), set()
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        la.update(range(i1 + 1, max(i2, i1 + 1) + 1))
        lb.update(range(j1 + 1, max(j2, j1 + 1) + 1))
    return la, lb


def _added_at(row, lines):
    """Our instructions the original lacks (trial row[14]) at those source lines."""
    if len(row) <= 14 or not row[14]:
        return 0
    return sum(n for ln, n in row[14] if ln in lines)


def locator(row, prev, before, after, orig=None):
    """A rewrite whose score rises (improves() on the body it came from) while it ADDS instructions the original
    lacks on its own lines: the gain is elsewhere, the extra table entry (a named copy's record) moving the cut
    (readlocal's `float z; z = delta.z;` on Flyer::updateGroundNavigationState, 627 -> 774 exact: a float copied
    through a register before the compare, which the original does not have there).  -> the number of
    instructions it adds at its site (0: not a locator).  Read from the scored rows: no compile."""
    if row[2] < 0 or prev[2] < 0 or not improves(row, prev, orig):
        return 0
    la, lb = _changed_lines(before, after)
    n = _added_at(row, lb) - _added_at(prev, la)
    return n if n > 0 else 0


def locator_words(n):
    return ("locator: the rewrite adds %d instruction%s at its own site; the gain is elsewhere (an extra table entry)"
            % (n, "" if n == 1 else "s"))


class State:
    __slots__ = ("text", "row", "chain", "subs", "occ", "seed", "loc")

    def __init__(self, text, row, chain, subs, seed):
        self.text, self.row, self.chain, self.subs, self.seed = text, row, chain, subs, seed
        self.occ = None
        self.loc = 0                # instructions the last step added at its own site, when it is a locator

    @property
    def sig(self):
        return self.row[9] if len(self.row) > 9 and self.row[9] else ("text", self.text)


class Search:
    def __init__(self, cfg, a, src, first, kinds, at, compile_rows, log=print, rng=None):
        self.cfg, self.a, self.src, self.first, self.kinds, self.at = cfg, a, src, first, kinds, at
        self.compile_rows = compile_rows       # [(label, text)] -> rows (trial.run)
        self.log = log
        self.rng = rng or random.Random(0)
        self.order = kind_order(cfg.root, kinds)
        self.compiled = 0
        self.cut = {}                          # bound -> variants it cut
        self.best = None
        self.since = 0                         # compiles since the best last improved
        self.seen = set()                      # texts already compiled
        self.known = {}                        # text -> its State, for the walks
        self.sigs = {}                         # function output -> its best state
        self.counts = {k: [0, 0, 0] for k in kinds}
        self.stopped = None
        self.failed, self.failed_note = 0, ""
        self.jobs = max(1, a.jobs or os.cpu_count() or 2)
        self.fname = None                      # the function's name in the outline, to find it after lines move
        self.within = None                     # (the text, (first, last)) of --within: rewrites only in those lines
        self.prefer = set()                    # locals one dead definition could lift (alloc.near_misses): first

    # bounds --------------------------------------------------------------------------------
    def room(self):
        if self.stopped:
            return 0
        if self.a.budget and self.compiled >= self.a.budget:
            self.stopped = "the budget of %d compiles" % self.a.budget
            return 0
        if self.a.patience and self.since >= self.a.patience:
            self.stopped = "%d compiles without a better body (--patience)" % self.a.patience
            return 0
        return (self.a.budget - self.compiled) if self.a.budget else 1 << 30

    def note_cut(self, why, n):
        if n > 0:
            self.cut[why] = self.cut.get(why, 0) + n

    # compiling -----------------------------------------------------------------------------
    def score(self, cands):
        """cands: [(label, text, parent State, kind, subs)] -> [State] of those that compiled."""
        n = self.room()
        if len(cands) > n:
            self.note_cut(self.stopped or "the budget", len(cands) - n)
            cands = cands[:n]
        if not cands:
            return []
        rows = self.compile_rows([(c[0], c[1]) for c in cands])
        self.compiled += len(cands)
        out = []
        for c, r in zip(cands, rows):
            label, text, parent, kind, subs = c
            if kind in self.counts:
                self.counts[kind][0] += 1
            if r[2] < 0:
                self.failed += 1
                self.failed_note = self.failed_note or "%s: %s" % (label, r[7])
                continue
            orig = getattr(self.a, "_extent", None)
            loc = locator(r, parent.row, parent.text, text, orig) if parent is not None else 0
            if loc:
                label = "%s [locator +%d]" % (label, loc)
            st = State(text, r, (parent.chain if parent else []) + [label], subs, parent.seed if parent else label)
            st.loc = loc
            if parent is not None and kind in self.counts and improves(r, parent.row, orig):
                self.counts[kind][1] += 1
            out.append(st)
            self.known[text] = st
            self.since += 1
            b = self.best.row if self.best is not None else None
            if b is None or improves(r, b, orig) or (key(r)[:3] == key(b)[:3] and _dist(r) < _dist(b)
                                                     and off(r, orig) <= off(b, orig) and (st.loc <= 0 or self.best.loc)) \
                    or (key(r)[:3] == key(b)[:3] and self.best.loc and not st.loc):
                self.best, self.since = st, 0
        return out

    def neighbours(self, st, fresh=True):
        """[(label, text, parent, kind, subs, in focus)] of a state's single rewrites."""
        items = [it for it in units.items(st.text) if it.kind == "func"]
        core = next((it.core for it in items if it.core[0] == self.first), None)
        if core is None or (self.fname and not any(it.core == core and it.name == self.fname for it in items)):
            # a rewrite above the function (retlocal edits an inline there) moves its lines: find it by name
            named = [it.core for it in items if it.name == self.fname] if self.fname else []
            core = named[0] if len(named) == 1 else None
        if core is None:
            return []
        try:
            vs, _, _ = shapes.generate(st.text, core[0], core[1], self.kinds, 1, self.cfg)
        except (shapes.ParseError, IndexError):
            return []
        if self.within is not None:
            # --within FIRST-LAST: the range in this body's lines (earlier steps may have moved them)
            t0, (f, l) = self.within
            vs = shapes.within(st.text, vs, *shapes.map_span(t0, st.text, f, l))
        focus = set(st.row[12]) if len(st.row) > 12 and st.row[12] else set()
        out = []
        for v in vs:
            body = shapes.apply_edits(st.text, v[3])
            if fresh and body in self.seen:
                continue
            lines = {st.text.count("\n", 0, s) + 1 for s, e, _ in v[3]} | {st.text.count("\n", 0, e) + 1 for s, e, _ in v[3]}
            lo, hi = min(lines), max(lines)
            near = bool(focus) and any(lo - 2 <= f <= hi + 2 for f in focus)
            sub = substitution(st.text, body)
            pref = bool(self.prefer) and any(re.search(r"\b%s\b" % re.escape(x), shapes.label(v) + " " +
                                                       " ".join(new for _, _, new in v[3])) for x in self.prefer)
            out.append((shapes.label(v), body, st, v[0], st.subs + ([sub] if sub else [None]), near, pref))
        return out

    def ordered(self, frontier):
        """Every neighbour of the frontier in the lazy order: in focus first (when the state has a
        focus), then those naming a local one dead definition could lift (`prefer`: alloc.near_misses),
        then the kind's learned rank, then the state's rank."""
        pool = []
        for rank, st in enumerate(frontier):
            for n in self.neighbours(st):
                pool.append((not n[5], not n[6], self.order.index(n[3]) if n[3] in self.order else len(self.order),
                             rank, n[:5]))
        pool.sort(key=lambda x: x[:4])
        return [p[4] for p in pool], sum(1 for p in pool if not p[0])

    def lazy(self, frontier, cap):
        """Compile the frontier's neighbours a chunk at a time, best first, until a MATCH or `cap`."""
        todo, nfocus = self.ordered(frontier)
        got, k = [], 0
        chunk = CHUNK * self.jobs
        while k < len(todo) and k < cap:
            part = []
            while k < len(todo) and k < cap and len(part) < chunk:
                if todo[k][1] not in self.seen:
                    self.seen.add(todo[k][1])
                    part.append(todo[k])
                k += 1
            new = self.score(part)
            got += new
            if any(s.row[1] == MATCH for s in new):
                self.note_cut("the first MATCH (lazy stop)", len(todo) - k)
                return got, nfocus
            if self.stopped:
                self.note_cut(self.stopped, len(todo) - k)
                return got, nfocus
        self.note_cut("the step cap of %d compiles" % cap, max(0, len(todo) - k))
        return got, nfocus

    def occupancy(self, sts):
        """`ssm live --against` for each state: the (statement, register) pairs whose occupant sits in
        the original's register."""
        from . import live
        for st in sts:
            if st.occ is None:
                st.occ = live.occupancy(self.cfg, self.src, self.a.what, st.text)

    def select(self, cands, parents, beam):
        """The next frontier: distinct outputs that improve on their parent (or, in a beam, keep its
        counts and lower the graded distance or the length difference)."""
        orig = getattr(self.a, "_extent", None)

        def better(st):
            p = st_parent[id(st)]
            if key(st.row)[:3] != key(p.row)[:3]:
                return improves(st.row, p.row, orig)
            # a neutral step: the same counts, nearer by the graded distance or the length, and no further by the other
            d, pd, o, po = _dist(st.row), _dist(p.row), off(st.row, orig), off(p.row, orig)
            return beam > 1 and ((d < pd and o <= po) or (o < po and d <= pd))
        st_parent = {id(s): parents.get(id(s)) for s in cands}
        ok = [s for s in cands if st_parent[id(s)] is not None and better(s)]
        # at an equal score a variant that is no locator first
        ok.sort(key=lambda s: key(s.row)[:3] + (not s.loc,) + key(s.row)[3:], reverse=True)
        if self.a.occupancy and len(ok) > 1:
            top = key(ok[0].row)[:3]
            tied = [s for s in ok if key(s.row)[:3] == top][:beam + 2]
            if len(tied) > 1:
                self.occupancy(tied)
                ok.sort(key=lambda s: key(s.row, s.occ)[:3] + (not s.loc,) + key(s.row, s.occ)[3:], reverse=True)
        keep, sigs = [], set()
        for s in ok:
            if s.sig in sigs or s.sig in self.sigs:
                continue
            sigs.add(s.sig)
            keep.append(s)
            if len(keep) >= beam:
                break
        for s in keep:
            self.sigs[s.sig] = s
        return keep

    def walks(self, seeds, budget):
        """Random walks from the seeds (row 5), or Metropolis (row 49) with --metropolis T."""
        if budget <= 0:
            return
        temp = self.a.metropolis
        walkers = [None] * self.jobs              # current state per walker (None: at a seed)
        spent = 0
        while spent < budget and self.room():
            cands = []
            for w in range(len(walkers)):
                cur = walkers[w]
                if cur is None or (temp is None and self.rng.random() > KEEP_PROB):
                    cur = walkers[w] = self.rng.choice(seeds)
                n = None
                for hop in range(8):                  # through bodies already scored, without compiling them again
                    ns = self.neighbours(cur, fresh=False)
                    if not ns:
                        break
                    n = self.rng.choice(ns)
                    if n[1] not in self.known:
                        break
                    cur, n = self.known[n[1]], None
                if n is None or n[1] in self.seen:
                    walkers[w] = None
                    continue
                self.seen.add(n[1])
                cands.append((w, n[:5]))
            if not cands:
                break
            got = self.score([c[1] for c in cands])
            spent += len(cands)
            bytext = {s.text: s for s in got}
            for w, c in cands:
                st = bytext.get(c[1])
                if st is None:
                    continue
                if temp is None:
                    walkers[w] = st                   # the permuter's walk: the next edit builds on this one
                else:
                    cur = c[2]
                    delta = (cur.row[3] - st.row[3]) + (_dist(st.row) - _dist(cur.row)) / 10.0
                    if delta <= 0 or self.rng.random() < math.exp(-delta / temp):
                        walkers[w] = st
                if st.row[1] == MATCH:
                    return
        if spent >= budget:
            self.note_cut("the walk budget of %d compiles" % budget, 0)

    def minimise(self, base_text, st):
        """The chain with each step left out in turn, while the result holds -> (subs, labels)."""
        subs, labels = list(st.subs), list(st.chain[len(st.chain) - len(st.subs):])
        if any(s is None for s in subs) or len(subs) < 2:
            return subs, labels
        want = key(st.row)[:3]
        changed = True
        while changed and len(subs) > 1:
            changed = False
            cands = []
            for i in range(len(subs)):
                t = replay(base_text, subs[:i] + subs[i + 1:])
                if t is not None:
                    cands.append((i, t))
            if not cands:
                break
            rows = self.compile_rows([("without step %d" % (i + 1), t) for i, t in cands])
            self.compiled += len(cands)
            for (i, t), r in zip(cands, rows):
                if r[2] >= 0 and key(r)[:3] >= want:
                    self.log("minimise: step %d (%s) is not needed" % (i + 1, labels[i]))
                    del subs[i]
                    del labels[i]
                    changed = True
                    break
        return subs, labels


PREFER_KINDS = {"zeroinit", "bodydecl"}


def prefer_locals(cfg, src, what, text, at, log=print):
    """The locals a dead definition could lift into the original's register (alloc.near_misses, under the
    debugger: about 10 s), whose zeroinit and bodydecl variants the climb compiles first; empty when the
    debugger or the pairing is not there."""
    from . import alloc
    if not alloc.debugger_ok():
        return set()
    try:
        with open(src, errors="replace") as f:
            same = f.read() == text
        got, why = alloc.near_misses(cfg, src, what, None if same else text)
    except Exception as ex:                       # an ordering aid: never stops the search
        got, why = [], "%s" % ex
    if not got:
        log("order: no local within one definition of its original register's holder%s" % (" (%s)" % why[:200] if why else ""))
        return set()
    log("order: first the variants naming %s" % ", ".join(
        "%s (%s, held by %s, is %s short; a definition weighs %s)" % (n, r, h, "%.2f" % (g / 256.0), "%.2f" % (d / 256.0))
        for n, g, h, r, d in got))
    return {n for n, g, h, r, d in got}


def run(cfg, a, src, text, first, kinds, base_row, at, compile_rows, log=print):
    """The search; returns (best text or None, report dict)."""
    t0 = time.time()
    s = Search(cfg, a, src, first, kinds, at, compile_rows, log)
    if getattr(a, "within", None):
        s.within = (text, tuple(int(x) for x in a.within.split("-")))
    if set(kinds) & PREFER_KINDS and base_row[1] != MATCH and not getattr(a, "no_table_order", False):
        s.prefer = prefer_locals(cfg, src, a.what, text, at, log)
    base = State(text, base_row, [], [], "as it is")
    s.best = base
    s.seen.add(text)
    seeds = [base]
    s.sigs[base.sig] = base
    item = next((it for it in units.items(text) if it.kind == "func" and it.core[0] == first), None)
    core = item.core if item else None
    if core and "samereg" in kinds:
        # `ssm alloc --cut`'s pairs (one register, lives apart): their samereg variants first
        try:
            hints = shapes.cut_hints(cfg, shapes.Fn(text, core[0], core[1]))
        except (shapes.ParseError, IndexError):
            hints = []
        if hints:
            s.prefer |= {x for p in hints for x in p}
            log("order: first the variants naming `alloc --cut`'s pairs: %s" % ", ".join("%s+%s" % p for p in hints[:6]))
    if item is not None and sum(1 for it in units.items(text) if it.kind == "func" and it.name == item.name) == 1:
        s.fname = item.name
    extra = []
    if core:
        t = strip_standins(text, core[0], core[1])
        if t:
            extra.append(("seed: stand-ins removed", t))
    if getattr(a, "seed", None):
        for name, subs in trial.read_variants(a.seed):
            t = replay(text, [(o, alts[0]) for o, alts in subs])
            if t is not None and t != text:
                extra.append(("seed: " + os.path.basename(a.seed), t))
            else:
                log("seed %s: does not apply to the text as it is now" % a.seed)
    for label, t in extra:
        s.seen.add(t)
        got = s.score([(label, t, None, None, [substitution(text, t)])])
        if got:
            got[0].seed = label
            got[0].chain = [label]
            seeds.append(got[0])
            s.sigs.setdefault(got[0].sig, got[0])
            log("seed %s: %d exact, %d layout" % (label, got[0].row[2], got[0].row[3]))
    beam = max(1, a.beam or 1)
    far = base_row[4] > 0 and base_row[3] < FAR * base_row[4]
    steps_max = 1 if far else (CLIMB_STEPS if beam == 1 else BEAM_STEPS)
    if far:
        log("search: %d of %d layout-blind (under %d%%): structural; single rewrites only, no climb, no walks"
            % (base_row[3], base_row[4], FAR * 100))
    cap = getattr(a, "step_cap", None) or 160
    frontier, steps, focused = list(seeds), 0, 0
    parents = {}
    while frontier and steps < steps_max and s.room():
        got, nf = s.lazy(frontier, cap if steps else 1 << 30)
        focused += nf
        for g in got:
            parents[id(g)] = _parent_of(g, frontier)
        steps += 1
        nxt = s.select(got, parents, beam)
        for st in nxt:
            log("climb step %d: %d exact, %d layout, %d bytes, dist %s  %s" % (
                steps, st.row[2], st.row[3], st.row[5], st.row[8], " | ".join(st.chain)))
        if s.best.row[1] == MATCH or not nxt:
            break
        frontier = nxt
    if steps >= steps_max and frontier and s.best.row[1] != MATCH:
        s.note_cut("the step limit (%d)" % steps_max, 1)
    walk = 0 if far or s.best.row[1] == MATCH else (a.walks or 0)
    if walk:
        n0 = s.compiled
        s.walks(seeds, walk)
        log("walks: %d compiles%s" % (s.compiled - n0, ", Metropolis T=%g" % a.metropolis if a.metropolis else
                                     ", keep probability %.1f" % KEEP_PROB))
    best = s.best
    report = {"compiled": s.compiled, "cut": s.cut, "steps": steps, "seconds": time.time() - t0, "focus": focused,
              "counts": s.counts, "seed": best.seed, "minimal": None, "locator": chain_locator(best.chain)}
    if best is base:
        return None, s, report
    if best.row[1] == MATCH:
        for k in set(re.findall(r"L\d+ (\w+):", " | ".join(best.chain))):
            if k in s.counts:
                s.counts[k][2] += 1
    subs, labels = s.minimise(text, best) if not getattr(a, "no_minimise", False) else (best.subs, best.chain)
    if subs and all(x is not None for x in subs):
        report["minimal"] = labels
        if getattr(a, "chain_out", None):
            write_chain(a.chain_out, "min", subs, [report["locator"]] if report["locator"] else None)
    return best.text, s, report


def chain_locator(chain):
    """The words for a chain one of whose steps is a locator (its label ends `[locator +N]`), or None."""
    ns = [int(m.group(1)) for c in chain for m in [re.search(r"\[locator \+(\d+)\]$", c)] if m]
    if not ns:
        return None
    return locator_words(sum(ns)) + (" (%d of the chain's steps)" % len(ns) if len(ns) > 1 else "")


def _parent_of(st, frontier):
    for p in frontier:
        if st.chain[:-1] == p.chain:
            return p
    return frontier[0]
