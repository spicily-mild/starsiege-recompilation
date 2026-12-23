"""What a file checked alone may take on trust from the last scan.

`ssm tu`, `ssm diff`, `ssm try`, `ssm data FILE` and `scan --quick` judge one object against the
symbol addresses the last full scan wrote (state/symbols.tsv).  Those seeds stand in for the other
files' references, which a single object cannot see.  For a function the checked file itself defines,
a seed is evidence only when some other file refers to it: otherwise the last scan's address came
from this file's own content, references and neighbours, which are exactly what is being checked, and
believing it would carry the old layout over a change that broke it.  (Moving
IMPLEMENT_PERSISTENT_TAG above ssSoundTrigger's header-static series left the series' SSRunTimer
members seeded at their old addresses; the neighbours then chained the whole series back into place,
where the full scan found nothing.)

Who refers to whom comes from the external declarations (EXTDEF) of every cached object and library,
read once and remembered by file size and time."""
import json
import os
import struct

from . import asm


def _externs(path):
    """Names an OMF object or library declares as external, i.e. refers to."""
    with open(path, "rb") as f:
        d = f.read()
    out, i, n = set(), 0, len(d)
    if d[:1] == b"\xf0":                                   # a library: modules from its first page on
        i = struct.unpack_from("<H", d, 1)[0] + 3
    while i + 3 <= n:
        t = d[i]
        ln = struct.unpack_from("<H", d, i + 1)[0]
        if t == 0x8C:
            b, j = d[i + 3:i + 2 + ln], 0
            while j < len(b):
                k = b[j]
                out.add(b[j + 1:j + 1 + k].decode("latin1"))
                j += 1 + k
                j += 2 if b[j] & 0x80 else 1                 # type index
        elif t == 0xF1:                                    # library dictionary: the end
            break
        i += 3 + ln
        if t in (0x8A, 0x8B) and d[:1] == b"\xf0":         # MODEND of a member: the next one starts on a page
            page = struct.unpack_from("<H", d, 1)[0] + 3
            i = (i + page - 1) // page * page
    return out


def referrers(cfg, paths):
    """{name: [label, ...]}: which of these objects refer to each external name.  Cached in the
    scratch directory, per file, by size and modification time."""
    cache_p = os.path.join(cfg.work, "xref.json")
    try:
        with open(cache_p) as f:
            cache = json.load(f)
    except (OSError, ValueError):
        cache = {}
    out, changed = {}, False
    for p in paths:
        try:
            st = os.stat(p)
        except OSError:
            continue
        stamp = [st.st_size, st.st_mtime_ns]
        c = cache.get(p)
        if c is None or c[0] != stamp:
            try:
                c = cache[p] = [stamp, sorted(_externs(p))]
            except (OSError, IndexError, struct.error):
                continue
            changed = True
        label = os.path.splitext(os.path.relpath(p, cfg.obj))[0] if p.startswith(cfg.obj + os.sep) else p
        for name in c[1]:
            out.setdefault(name, []).append(label)
    if changed:
        os.makedirs(cfg.work, exist_ok=True)
        tmp = cache_p + ".%d" % os.getpid()
        with open(tmp, "w") as f:
            json.dump(cache, f)
        os.replace(tmp, cache_p)
    return out


def objects(cfg):
    """The cached objects of every source, and the libraries: what a full scan loads."""
    return [cfg.obj_for(s) for s in cfg.sources()] + list(cfg.libs)


def live_sources(cfg):
    """label -> path of every source the tree has now."""
    return {os.path.splitext(os.path.relpath(s, cfg.src))[0]: s for s in cfg.sources()}


def linked_object(cfg, mod):
    """Whether a module of state/ is an assembly source or prebuilt object under src/ that `link.order` names
    (`game/code/stdlib.asm`: the scan judges it, `link.order_objects`): it is no C++ source, so `live_sources`
    does not list it, and it is not a file deleted since the last scan."""
    return os.path.splitext(mod)[1].lower() in (".asm", ".obj") and os.path.exists(os.path.join(cfg.src, *mod.split("/")))


def emptied(path):
    """Whether a source defines no function of its own any more (what is left after its functions
    were moved out: includes, statics, perhaps a header's series)."""
    from . import units
    try:
        with open(path, newline="", encoding="latin-1") as f:
            segs = units.segments(f.read())
    except (OSError, units.ParseError):
        return False
    return not any(s.kind in ("func", "reg") for s in segs)


def owed(cfg, label, units, also=(), state=None, with_unseen=False):
    """The addresses the last scan matched that this file is now answerable for, and that nothing
    of it (or of `also`, other units judged with it) matches now -> [(va, symbol, module)].
    `with_unseen`: also, as a second list, the rows it (or a gone file next to it) matched for a
    function it no longer has: moved out, so another file may have it now.

    Its own rows, and the rows of a file that is gone (deleted, or left with no function of its own)
    when they sit next to this file's addresses and this file now has a function of that name: the
    functions it took in.  Folding a file whose header-static series opened the unit leaves the
    series' addresses with the file that was emptied; checked by itself, the file that took the
    functions in would otherwise never hear of them."""
    from .cli import read_state
    from .match import MATCH
    from .units import plain_name
    rows = state if state is not None else read_state(os.path.join(cfg.state, "functions.tsv"))
    matched = sorted((r[0], r[4], r[3]) for r in rows if r[1] == MATCH and r[0] is not None)
    live, gone_mod = None, {}

    def is_gone(mod):
        nonlocal live
        if mod == label or "/" not in mod or linked_object(cfg, mod):
            return False
        if mod not in gone_mod:
            if live is None:
                live = live_sources(cfg)
            gone_mod[mod] = mod not in live or emptied(live[mod])
        return gone_mod[mod]
    names = {plain_name(u.name) for u in units}
    mine = [r for r in matched if r[2] == label]
    anchor = [r[0] for r in mine] + [u.va for u in units if u.va is not None]
    # a function of its own it no longer has was moved out (or deleted): whoever has it now answers for it
    want = [r for r in mine if plain_name(r[1]) in names]
    unseen = [r for r in mine if plain_name(r[1]) not in names]
    if anchor:
        lo, hi = min(anchor), max(anchor)
        import bisect
        vas = [r[0] for r in matched]
        k = bisect.bisect_left(vas, lo)
        while k > 0 and (matched[k - 1][2] == label or is_gone(matched[k - 1][2])):
            k -= 1                                     # down over the run of this file's and gone files' rows
        j = bisect.bisect_right(vas, hi)
        while j < len(matched) and (matched[j][2] == label or is_gone(matched[j][2])):
            j += 1
        theirs = [r for r in matched[k:j] if r[2] != label and is_gone(r[2])]
        want += [r for r in theirs if plain_name(r[1]) in names]
        unseen += [r for r in theirs if plain_name(r[1]) not in names]
    spans = [(u.va, u.va + u.size) for u in list(units) + list(also) if u.status == MATCH and u.va is not None]
    out = lambda rs: sorted({r for r in rs if not any(a <= r[0] < b for a, b in spans)})
    return (out(want), out(unseen)) if with_unseen else out(want)


def report_lost(cfg, label, units, out=None, also=()):
    """`ssm tu`: the addresses the last scan matched for this file (or for a file it took functions in
    from, see `owed`) that nothing of it matches now.  A verdict per function cannot show them: a
    static constructor that matches one instruction later, or a header-static series that no longer
    places, leaves every listed function MATCH or LOST with no address to compare.  The gate
    (`scan --quick`, `scan --check`) counts these."""
    import sys
    out = out or sys.stdout
    gone, unseen = owed(cfg, label, units, also, with_unseen=True)
    for va, name, mod in gone:
        out.write("GONE  0x%08x        %s  (MATCH there in the last scan%s; nothing of this file matches there now)\n"
                  % (va, asm.pretty(name), "" if mod == label else ", for %s, deleted or left with no functions" % mod))
    by = {}
    for va, name, mod in unseen:
        by.setdefault(mod, []).append((va, name))
    for mod, rs in sorted(by.items()):
        out.write("note: %d address%s the last scan matched for %s%s, for functions this file no longer has: %s; "
                  "`bin/ssm scan --quick` says whether the file that has them now matches them\n"
                  % (len(rs), "" if len(rs) == 1 else "es", mod, "" if mod == label else " (deleted or left with no functions)",
                     ", ".join("0x%08x %s" % (va, asm.pretty(n)) for va, n in rs[:4]) + (" ..." if len(rs) > 4 else "")))
    return len(gone)


class Seeds(dict):
    """state/symbols.tsv, as the seeds of a single-file check.  `trim` takes out the addresses of the
    checked objects' own functions that no other file refers to."""

    def __init__(self, cfg, sym):
        dict.__init__(self, sym)
        self.cfg = cfg
        self.refs = None

    def placed(self):
        """{linker name: address} of every function state/functions.tsv places at one address, the DIFF
        and REF ones included: where a call to an open function goes, for the instruction diffs."""
        from . import flow
        return flow.state_functions(self.cfg)

    def trim(self, objs):
        own = {}
        for o in objs:
            for name, (sec, off) in o.publics.items():
                if not sec.virtual and sec.is_code and name in self:
                    own[name] = o.label
        if not own:
            return self
        if self.refs is None:                          # once per load: `ssm try` scans many variants
            self.refs = referrers(self.cfg, objects(self.cfg))
        refs = self.refs
        out = dict(self)
        for name, label in own.items():
            if not any(l != label for l in refs.get(name, ())):
                del out[name]
        return out
