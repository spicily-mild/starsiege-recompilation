"""ssm -- match Borland-compiled C++ against the original executable without linking.

  ssm tu FILE.cpp [--watch]     compile one file, verdict per function (about a second)
  ssm diff FILE.cpp NAME|0xVA   instruction diff of one function against the original
                                --layout: without stack offsets, labels, addresses; --arms: per switch arm;
                                prints the first 6 hunks; --hunks N, --full, --summary (the score only)
  ssm try FILE.cpp NAME ...     compile variants of a function from copies and rank them
                                (--sub OLD NEW, --alt OLD NEW..., --variants FILE, --combine, --permute FIRST-LAST, --apply LABEL)
                                --show N [--layout] [--hunks K]: also the diff of variant N (the # column), nothing applied
                                --with ALTFILE: a whole alternative file; --each REGEX REPL: every match in turn; --probe: which variable the original uses more
                                --live N: also variant N's `ssm live` listing
  ssm live FILE.cpp NAME|0xVA   bcc32 -S's register occupants per statement, weights by the documented model, `slot:` and
                                `inside:` lines; --sub OLD NEW / --variants F --pick L / --with ALT: a variant's, file untouched;
                                --against: the original's register for each occupant; --code: the instructions
  ssm sweep RULE|REGEX REPL     one rewrite at every site in the functions that do not match yet, tree-wide
  ssm scan [--check]            build what is stale, verify everything, write state/
  ssm after FILE PRED [--write] FILE compiled alone and after PRED in one bcc32 run: each function that changes;
                                "accept" when one gets better and none worse (--write: add it to ssm.json's `after`)
  ssm scan --quick              check only the files changed since state/ was written; writes nothing
  ssm lesson ["text"]           print, or add a line to, the lessons inbox all checkouts share
  ssm next [-n N]               what to work on: near misses first, then unwritten ranges
  ssm target 0xVA [SIZE]        the original's code at an address
  ssm data 0xVA [SIZE]          the original's data at an address: hex, text, and which words are pointers
  ssm data FILE.cpp             this file's data segments beside the original's: where the layout departs
                                --why [ALTFILE]: each item with the line and #include chain that emitted it, and why it differs
  ssm outline FILE.cpp [--json] the file's top-level items in source order: lines, kind, address, verdict, size, name
                                --order: the `ssm move FILE FILE` commands that put it in address order
                                --emitted: the template instances and compiler-generated code its object emits
  ssm map 0xLO 0xHI [--fresh]   what of ours sits in that range of the original, by address: gaps, series, unit ends
  ssm move SRC DEST NAME...     move whole functions (NAME, 0xVA or LO-HI) to DEST in address order and check both
                                files (SRC = DEST: reorder within it); --with NAME... carries file-local helpers too;
                                --after NAME / --at-end place them instead, --dry-run writes nothing
  ssm link [--out DIR]          link the cached objects (and the .asm sources, assembled) with ilink32 in
                                link.order's order into a PE outside the repository; reports unresolved
                                externals, duplicate publics, pulled library members, whether the order held
                                --derive-order: (re)write link.order from state/ first; --full: list everything
                                then stamps the link-time and uninitialised fields with the original's values
                                (--no-stamp: leave them as ilink32 wrote them)
  ssm image MODULE --why        one module's .text size difference in the last link, item by item
  ssm image [EXE]               a linked PE (default: the last `ssm link`) beside the original, nothing masked:
                                differences as (a) stamped fields, (b) layout, (c) other; sections, imports,
                                thunks, exports, resources, relocations, module layout per segment from the
                                map, bytes of modules at their address; the whole file, ending "identical"
  ssm stop                      stop the background wineservers

Verdicts: MATCH  bytes, relocation sites and every referenced symbol's address agree with the original
          REF    bytes agree but a call or data reference goes somewhere else than the original's
          DIFF   the address is known and the code there differs
          LOST   no address known: write `//@ 0xVA` above the definition
          EXTRA  not in the original: the matched code around it leaves no room for it there
          COPY   (state/ only) DIFF or REF at an address another module matches: not the original's, not counted
          UNUSED a virtual code segment nothing the link lays out refers to: ilink32 discards it, not counted
"""
import argparse
import json
import bisect
import os
import re
import sys
import time
from collections import Counter, defaultdict

from . import after, alloc, asm, bcc, live, scan as scanmod, xref
from .config import Config
from .match import MATCH, REF, DIFF, LOST, EXTRA, UNUSED, claimed as match_claimed

_HEX = re.compile(r"\b0x(00[4-6][0-9a-fA-F]{5})\b")
# COPY: a DIFF or REF row at an address another module MATCHes (a prebuilt library's copy of a file
# we have in src/, or a stand-in file): not the original's code, not open work.  A state/ status only;
# the resolver never gives it.
COPY = "COPY"
RANK = {MATCH: 3, REF: 2, DIFF: 1, COPY: 1, LOST: 0, EXTRA: 0, UNUSED: 0}


def copy_note(mod):
    return "address already matched by %s: this copy is not the original's" % (
        mod if mod != "-" else "a virtual segment (a template instance, an inline, an assembler `segment virtual`)")


def _pick(mods):
    """Of the modules matching one address, the one to name: our own source first."""
    return sorted(mods, key=lambda m: ("/" not in m, m))[0]


def mark_copies(state):
    """The rows of state/functions.tsv with each DIFF or REF row at an address a different module
    MATCHes turned into COPY, the matching module named in the last column."""
    matched = defaultdict(set)
    for r in state:
        if r[1] == MATCH and r[0] is not None:
            matched[r[0]].add(r[3])
    out = []
    for r in state:
        va, st, size, mod, name, why = r
        others = matched.get(va, set()) - {mod} if st in (DIFF, REF) and va is not None else None
        out.append((va, COPY, size, mod, name, copy_note(_pick(others))) if others else r)
    return out


def state_copies(cfg, label):
    """va -> the module that MATCHes it in state/, for the addresses some other file matches: where a
    DIFF or REF function of `label` is a copy, not the original's (`ssm tu`, `ssm diff`).  `.names`:
    symbol -> (va, module) for this file's own functions the last scan placed at such an address, since
    checked alone (no neighbours to place it) such a function is often LOST."""
    out = defaultdict(set)
    own = []
    dirs = {}

    def live(mod):
        d, b = os.path.split(os.path.join(cfg.src, mod))
        if d not in dirs:
            try:
                dirs[d] = {os.path.splitext(n)[0] for n in os.listdir(d) if n.lower().endswith(".cpp")}
            except OSError:
                dirs[d] = set()
        return b in dirs[d]
    for va, st, size, mod, name, why in read_state(os.path.join(cfg.state, "functions.tsv")):
        if st == MATCH and va is not None and mod != label:
            if "/" in mod and not live(mod) and not xref.linked_object(cfg, mod):
                continue                               # deleted since the last scan
            out[va].add(mod)
        elif mod == label and va is not None and st in (DIFF, REF, COPY):
            own.append((name, va))
    res = Copies((va, _pick(m)) for va, m in out.items())
    res.names = {name: (va, res[va]) for name, va in own if va in res}
    # `.placed`: symbol -> va for this file's DIFF and REF functions that the last whole scan gave an address
    # nobody else matches.  Checked alone such a function can be LOST (the scan placed it by a caller in
    # another file, by resemblance, or among neighbours this file's own code does not pin): `tu` says where
    # the scan had it and `diff` and `try` compare it there.
    res.placed = {name: va for name, va in own if va not in res}
    return res


class Copies(dict):
    names = {}
    placed = {}


def load_symbols(cfg):
    p = os.path.join(cfg.state, "symbols.tsv")
    sym = {}
    if os.path.exists(p):
        with open(p) as f:
            for line in f:
                va, name = line.rstrip("\n").split("\t", 1)
                sym[name] = int(va, 16)
    # The import thunks are named by the image itself, whether or not matched code calls them; a name
    # the matched code put on a thunk that is another entry's is dropped (the resolver calls it REF).
    if os.path.exists(cfg.exe):
        thunks = scanmod.pe.Image(cfg.exe).thunk_names()
        at = set(thunks.values())
        sym = {n: va for n, va in sym.items() if va not in at or thunks.get(n) == va}
        sym.update(thunks)
    return xref.Seeds(cfg, sym)


def read_state(path):
    """state/functions.tsv as rows (va or None, status, size, module, symbol, why).  A function is keyed
    by its original address; one without an address is keyed by (module, symbol).  `why` is the reason
    an EXTRA function is held to be absent from the original, or what is known about where a LOST
    one could sit; empty otherwise."""
    out = []
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) < 5:
                    continue
                if not (p[0].startswith("0x") or p[0] == "-"):
                    p[0], p[1] = p[1], p[0]                    # the layout before the address became the key
                out.append((int(p[0], 16) if p[0] != "-" else None, p[1], int(p[2]), p[3], p[4], p[5] if len(p) > 5 else ""))
    return out


def by_key(state):
    """key -> (best status, the rows there).  Several functions can sit at one address (a template
    instantiated for many types, a duplicate body); the address is as good as its best one."""
    out = {}
    for row in state:
        va, st, size, mod, name = row[:5]
        k = va if va is not None else (mod, name)
        if k not in out:
            out[k] = [st, []]
        elif RANK[st] > RANK[out[k][0]]:
            out[k][0] = st
        out[k][1].append(row)
    return out


def _who(rows, n=2):
    names = sorted({asm.pretty(r[4]) for r in rows})
    return ", ".join(names[:n]) + (" (+%d more)" % (len(names) - n) if len(names) > n else "")


def badref(b):
    o, key, got, want = b
    if want is None:
        return "+0x%x refers to <%s>: the original's data at 0x%x is not ours" % (o, key, got)
    if key.startswith(("_DATA+", "_BSS+")):
        return "+0x%x refers to <%s>: the original refers to 0x%x; by this function's other operands ours is 0x%x" % (o, key, got, want)
    return "+0x%x refers to <%s>: original has 0x%x, symbol is at 0x%x" % (o, asm.pretty(key), got, want)


def label_of(cfg, source):
    return os.path.splitext(os.path.relpath(os.path.abspath(source), cfg.src))[0]


def rows(units, kept=None):
    """One row per distinct function: the best copy of each (a template lives in many objects).
    `kept` (a whole scan with a link order: `Resolver.kept`): of a virtual segment's copies only the one
    the link lays out, the first definition in link order, speaks: a library member's copy of an inline
    that our source replaces can MATCH where the copy linked does not (HazeTriCache::emitFan, 1.004)."""
    best = {}
    for u in units:
        if not u.is_code or (u.sec.virtual and u.sec.name.startswith("@$xt$")):
            continue
        if kept and u.sec.virtual and kept.get(u.sec.name, u.sec) is not u.sec:
            continue
        k = u.key
        if k not in best or RANK[u.status] > RANK[best[k].status]:
            best[k] = u
        elif (RANK[u.status] == RANK[best[k].status] and getattr(u.obj, "exact", None) is True
              and getattr(best[k].obj, "exact", None) is not True):
            best[k] = u                                # of equal copies, one of our own files' (a library's says nothing about the source)
    return best


def print_units(units, show_all=False, out=sys.stdout, copies=None):
    """`copies`: va -> the other module that matches it (state_copies); a DIFF or REF function there
    is said to be a copy.  Counted under COPY as well as under its own verdict."""
    n = Counter()
    copies = copies if copies is not None else Copies()
    for u in sorted(units, key=lambda u: (u.sec.virtual, u.off)):
        n[u.status] += 1
        if u.status == MATCH and not show_all:
            continue
        if u.status == LOST and u.sec.virtual:
            continue
        if u.status == LOST and u.name in copies.names:
            n[COPY] += 1
            va, mod = copies.names[u.name]
            out.write("%-5s %s %5d  %s  (the last scan put it at 0x%08x; %s)\n" % (
                u.status, "    ?     ", u.size, asm.pretty(u.name), va, copy_note(mod)))
            continue
        if u.status == LOST and u.name in copies.placed:
            out.write("%-5s %s %5d  %s  (no address when checked alone; the last scan put it at 0x%08x and "
                      "`ssm diff` compares it there)\n" % (u.status, "    ?     ", u.size, asm.pretty(u.name),
                                                          copies.placed[u.name]))
            continue
        if u.status == LOST and u.how:
            out.write("%-5s %s %5d  %s  (%s)\n" % (u.status, "    ?     ", u.size, asm.pretty(u.name), u.how))
            continue
        if u.status == EXTRA:
            out.write("%-5s %s %5d  %s  (%s)\n" % (u.status, "    -     ", u.size, asm.pretty(u.name), u.how))
            continue
        where = "0x%08x" % u.va if u.va is not None else "    ?     "
        extra = ""
        if u.status == REF:
            extra = "  " + badref(u.badrefs[0])
        if u.status in (DIFF, REF) and u.va in copies:
            n[COPY] += 1
            extra = "  (%s)" % copy_note(copies[u.va]) + extra
        out.write("%-5s %s %5d  %s%s\n" % (u.status, where, u.size, asm.pretty(u.name), extra))
    return n


def after_notes(cfg, src, what):
    """The lines that say how `ssm.json`'s `after` touches a file: compiled after a predecessor, or
    itself the predecessor of files whose verdicts `what` (this command) does not re-judge."""
    out = []
    pre = bcc.chain(cfg, src)
    if pre:
        out.append("note: compiled after %s in one bcc32 run (ssm.json `after`)" % ", ".join(
            os.path.relpath(p, cfg.src) for p in pre))
    for d in bcc.dependents(cfg, src):
        out.append("note: %s is compiled after this file: its verdicts are not re-judged by %s "
                   "(`ssm scan --quick` rebuilds and gates it)" % (os.path.relpath(d, cfg.src), what))
    return out


def place_line(cfg, src, obj, units=None, rec_out=None):
    """`tu`'s and `outline`'s line on the linked image: the functions of this file not at their place inside
    its module (`place.file_check`, no link needed), or None when all are."""
    from . import place
    try:
        rec = place.file_check(cfg, src, obj, units)
    except Exception as e:                       # a report, never a reason for tu to fail
        return "placement: not checked (%s)" % e
    if rec_out is not None:
        rec_out.append(rec)
    return place.summary_line(rec, os.path.relpath(src, cfg.root))


def cmd_tu(cfg, a):
    src = os.path.abspath(a.file)
    for l in after_notes(cfg, src, "`ssm tu`"):
        print(l)
    prefix = [bcc.prefix_up(cfg, 0), bcc.prefix_up(cfg, 1)]
    out = os.path.join(cfg.work, "tu", label_of(cfg, src) + ".obj")
    symbols = load_symbols(cfg)
    image = scanmod.pe.Image(cfg.exe)
    last = None
    while True:
        st = os.stat(src).st_mtime_ns
        if st != last:
            last = st
            t = time.time()
            obj, log, dt = bcc.compile_pair(cfg, src, prefix, out=out)
            if obj is None:
                print(log.strip() or "compile failed")
                rc = 2
            else:
                res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=os.path.join(cfg.work, "tu"), image=image,
                                   sources={label_of(cfg, src): src})
                mine = [u for u in res["units"] if not u.sec.virtual and u.is_code]
                n = print_units(mine, a.all, copies=state_copies(cfg, label_of(cfg, src)))
                xref.report_lost(cfg, label_of(cfg, src), mine)
                print("%s: %d MATCH, %d REF, %d DIFF, %d LOST, %d EXTRA%s   (compile %.2fs, total %.2fs)"
                      % (os.path.basename(src), n[MATCH], n[REF], n[DIFF], n[LOST], n[EXTRA],
                         " (%d of them copies of another file's match)" % n[COPY] if n[COPY] else "",
                         dt, time.time() - t))
                if any(o.exact is False for o in res["objs"]):
                    print("note: debug flags change this file's code, so function boundaries are inferred, not exact")
                line = place_line(cfg, src, obj, res["units"])
                if line:
                    print(line)
                if log.strip():
                    print(log.strip())
                rc = 0                                  # the compile worked: open functions are a result, not an error
            if not a.watch:
                return rc
        time.sleep(0.15)


_DECL_LINE = re.compile(r"^\s*(?:const\s+|static\s+|unsigned\s+)*[A-Za-z_][\w:]*(?:\s*<[^;=(){}]*>)?[\s*&]+[*&\s]*"
                        r"[A-Za-z_]\w*\s*(?:=|;|\[|,)")
_NOT_DECL = re.compile(r"^\s*(?:return|delete|else|case|goto|throw)\b")


def _same_decl_note(rows, bodies, group, text, rel, what):
    """The variants whose function bytes are those of the source as it is (or of another variant) while they add,
    remove or change a declaration: the code is the same, the allocator's table need not be -> a line suggesting
    `ssm live` and `ssm alloc` on them, or ''."""
    import difflib
    base_sig = rows[0][9] if len(rows[0]) > 9 else None
    same = []
    for sig, ks in group.items():
        for k in ks[1:] if sig != base_sig else ks:
            if k == 0 or bodies[k][1] is None:
                continue
            changed = [l[1:] for l in difflib.unified_diff(text.split("\n"), bodies[k][1].split("\n"), n=0, lineterm="")
                       if l[:1] in "+-" and not l.startswith(("+++", "---"))]
            if any(_DECL_LINE.match(l) and not _NOT_DECL.match(l) for l in changed):
                same.append((k, ks[0] if ks[0] != k else 0))
    if not same:
        return ""
    same.sort()
    words = ", ".join("#%d (as #%d)" % kv for kv in same[:6]) + (" .." if len(same) > 6 else "")
    return ("same object, another declaration: %s change a declaration and give the same function bytes; the "
            "allocator's table (weights, ranks, homes) can still differ and decide the next step: `ssm live %s %s "
            "--sub OLD NEW` / `--variants F --pick LABEL`, `ssm alloc %s %s --sub OLD NEW`" % (words, rel, what, rel, what))


def _find_unit(res, cfg, src, what):
    mine = [u for u in res["units"] if u.is_code]
    if what.lower().startswith("0x"):
        va = int(what, 16)
        hit = [u for u in mine if u.va == va]
    else:
        hit = [u for u in mine if what in asm.pretty(u.name) or what in u.name]
        exact = [u for u in hit if asm.pretty(u.name).split("::")[-1] == what]
        hit = exact or hit
    return hit


def cmd_diff(cfg, a):
    src = os.path.abspath(a.file)
    prefix = [bcc.prefix_up(cfg, 0), bcc.prefix_up(cfg, 1)]
    out = os.path.join(cfg.work, "tu", label_of(cfg, src) + ".obj")
    obj, log, dt = bcc.compile_pair(cfg, src, prefix, out=out)
    if obj is None:
        print(log.strip() or "compile failed")
        return 2
    symbols = load_symbols(cfg)
    image = scanmod.pe.Image(cfg.exe)
    res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=os.path.join(cfg.work, "tu"), image=image,
                       sources={label_of(cfg, src): src})
    r = res["resolver"]
    hit = _find_unit(res, cfg, src, a.what)
    if not hit:
        print("no function matching %r in %s" % (a.what, os.path.basename(src)))
        return 2
    rev = {}
    for name, va in symbols.items():
        rev.setdefault(va, asm.pretty(name))
    copies = state_copies(cfg, label_of(cfg, src))
    for u in hit[:a.max]:
        va = int(a.at, 16) if a.at else u.va
        if va is None and u.name in copies.names:
            print("%s: no address when checked alone; the last scan put it at 0x%08x: %s"
                  % (asm.pretty(u.name), copies.names[u.name][0], copy_note(copies.names[u.name][1])))
            va = copies.names[u.name][0]
        if va is None and u.name in copies.placed:
            va = copies.placed[u.name]
            print("%s: no address when checked alone; compared where the last scan put it, 0x%08x (--at 0xVA for "
                  "another place)" % (asm.pretty(u.name), va))
        if va is None:
            if u.sec.virtual:
                print("%s: no address known -- pass --at 0xVA%s" % (asm.pretty(u.name), " (%s)" % u.how if u.how else
                      " (a template instance: a `//@` marker cannot place it, a matched caller can)"))
            else:
                print("%s: no address known -- pass --at 0xVA, or put `//@ 0xVA` above the definition" % asm.pretty(u.name))
            continue
        r.ends = scanmod.load_starts(cfg.functions)
        tsize = u.size if u.status in (MATCH, REF) else r.extent(va)
        d = asm.diff(res["image"], u, va, r.symbols, r, tsize, a.context, rev, a.layout,
                     0 if a.full else (a.hunks or DIFF_HUNKS))
        print("%s %s at 0x%08x: %d of %d original instructions reproduced%s"
              % (u.status, asm.pretty(u.name), va, d["same"], d["orig_insns"],
                 "" if d["shape"] == d["same"] else " (%d ignoring stack offsets, labels and addresses)" % d["shape"]))
        if u.status in (DIFF, REF) and va in copies:
            print("  %s" % copy_note(copies[va]))
        if u.status == REF:
            for b in u.badrefs:
                print("  " + badref(b))
        if a.cls:
            from . import classify
            c = classify.classify(*d["lines"])
            (theirs, da, _, _), (ours, db, _, osize) = asm._sides(res["image"], u, va, r.symbols, r, tsize, rev)
            print("  shape distance %d (instructions that differ with registers masked too; 0: allocation only)"
                  % d["regdist"])
            print("  wall: %s -- %s" % (c["wall"], c["wall_why"]))
            print("  effective: %s -- %s" % (c["effective"], c["effective_why"]))
            print("  computations: %s -- %s" % (c["computations"], c["computations_why"]))
            for t in classify.tables(theirs, da, ours, db, va, tsize, osize) or ["jump tables: none, or the same "
                                                                               "case-to-arm mapping"]:
                print("  " + t)
            for t in classify.stepping_report(da, db, va):
                print("  " + t)
        if getattr(a, "flow", False):
            from . import flow
            flow.report(cfg, res["image"], u, va, tsize, r, r.symbols, rev, d["lines"], src)
        elif a.arms or a.arm is not None:
            print("\n".join(asm.arms(res["image"], u, va, r.symbols, r, tsize, rev, a.arm, a.context)))
        elif not a.summary:
            print(d["text"] or "  (no instruction differs%s)" % (" apart from layout" if a.layout else ""))
        if getattr(a, "unscheduled", False):
            unscheduled(cfg, a, src, u, va, tsize, res["image"], r, rev)
    if len(hit) > a.max:
        # overloads share a name: say what was left out, never drop it silently
        print("%d more named %r, not shown (name one by its address, or raise --max): %s"
              % (len(hit) - a.max, a.what, ", ".join("%s 0x%08x" % (u.status, u.va) if u.va is not None else "%s ?" % u.status
                                                    for u in hit[a.max:])))
    return 0


def unscheduled(cfg, a, src, u, va, tsize, image, r, rev):
    """`ssm diff --unscheduled`: ours compiled with `#pragma option -O-S` above the function (the Pentium scheduler
    off: the code generator's own order), diffed against the original as `diff` does; then each hunk of the normal
    diff read with it: emission (the unscheduled code has ours's order there) or the scheduler (it has another)."""
    import difflib
    from . import trial, units
    with open(src) as f:
        text = f.read()
    name = asm.pretty(u.name)
    its = [i for i in units.items(text) if i.kind == "func" and i.name and
           (name == i.name or name.endswith("::" + i.name))]
    if len(its) != 1:
        print("--unscheduled: %s is not one function of the text (%d found by name): not compiled" % (name, len(its)))
        return
    lines = text.split("\n")
    first = its[0].first
    lines.insert(first - 1, "#pragma option -O-S")
    base = os.path.join(cfg.work, "tu-unscheduled")
    copy, at, out = trial.layout(cfg, src, "\n".join(lines), base, label_of)
    obj, log, _ = bcc.compile_pair(cfg, src, [bcc.prefix_up(cfg, 0), bcc.prefix_up(cfg, 1)], out=out, at=at)
    if obj is None:
        print("--unscheduled: the copy does not compile: %s" % log.strip()[:300])
        return
    res = scanmod.scan(cfg.exe, [obj], seeds=load_symbols(cfg), root=os.path.join(base, "obj"), image=image,
                       sources={label_of(cfg, src): copy})
    r2 = res["resolver"]
    hit = [x for x in res["units"] if x.is_code and x.name == u.name]
    if not hit:
        print("--unscheduled: no %s in the unscheduled object" % name)
        return
    u2 = hit[0]
    d2 = asm.diff(image, u2, va, r2.symbols, r2, tsize, a.context, rev, a.layout, 0 if a.full else (a.hunks or DIFF_HUNKS))
    print("\nunscheduled (#pragma option -O-S above it, the code generator's order) at 0x%08x: %d of %d original "
          "instructions reproduced (%d ignoring stack offsets, labels and addresses)" % (va, d2["same"], d2["orig_insns"], d2["shape"]))
    if not a.summary:
        print(d2["text"] or "  (no instruction differs%s)" % (" apart from layout" if a.layout else ""))
    (_, da, ta, _), (_, _, tb, _) = asm._sides(image, u, va, r.symbols, r, tsize, rev)
    (_, _, _, _), (_, _, tu, _) = asm._sides(image, u2, va, r2.symbols, r2, tsize, rev)
    # register-blind (an instruction scheduled elsewhere often has another register too); the hunks as `diff` groups them
    mk = lambda xs: [asm.masked(asm._shape(x)) for x in xs]
    na, nb, nu = mk(ta), mk(tb), mk(tu)
    if len(nb) != len(nu):
        print("  (the unscheduled code has %d instructions, ours %d: the hunks are not read with it)" % (len(nu), len(nb)))
        return
    groups = list(difflib.SequenceMatcher(None, [asm._shape(x) for x in ta], [asm._shape(x) for x in tb],
                                          autojunk=False).get_grouped_opcodes(a.context))
    print("the hunks of the normal diff, read with the unscheduled code:")
    if not groups:
        print("  none (ours is the original's, layout aside)")
    for k, g in enumerate(groups):
        ch = [x for x in g if x[0] != "equal"]
        i1, i2 = min(x[1] for x in ch), max(x[2] for x in ch)
        j1, j2 = min(x[3] for x in ch), max(x[4] for x in ch)
        if j2 == j1:
            j1, j2 = max(j1 - 1, 0), min(j2 + 1, len(nb))
        at_ = "original 0x%08x" % da[i1][0] if i1 < len(da) else "the end"
        if (i2 - i1) != (j2 - j1) or sorted(na[i1:i2]) != sorted(nb[j1:j2]):
            why = "not order alone (other instructions: %d against %d); the unscheduled code %s ours's order here" % (
                i2 - i1, j2 - j1, "has" if nb[j1:j2] == nu[j1:j2] else "has another than")
        elif nb[j1:j2] == nu[j1:j2]:
            why = "emission (the unscheduled code has ours's order here)"
        elif nu[j1:j2] == na[i1:i2]:
            why = "scheduler (the unscheduled code is in the original's order here: our scheduler moved it; a window " \
                  "boundary or a cost decides; `ssm live FILE NAME --scope` shows the scope labels)"
        else:
            why = "scheduler (the unscheduled code is in a third order here: a window boundary or a cost decides; " \
                  "`ssm live FILE NAME --scope`)"
        print("  hunk %d (%s, ours +%d..+%d): %s" % (k + 1, at_, j1, j2 - 1, why))


def old_newlines(old, text):
    """A --sub's or --alt's OLD as the file has it: as written when the file has that, else with each `\\n` outside
    quotes read as a newline (as NEW is: sub_newlines)."""
    if old in text:
        return old
    return sub_newlines(old)


def sub_newlines(new):
    """A --sub's NEW with each `\\n` outside a string or character literal read as a newline (`--sub "void f(" "#pragma
    option -O-S\\nvoid f("`); a `\\n` inside quotes stays as written."""
    out, i, q = [], 0, None
    while i < len(new):
        c = new[i]
        if q:
            out.append(c)
            if c == "\\" and i + 1 < len(new):
                out.append(new[i + 1])
                i += 2
                continue
            if c == q:
                q = None
        elif c in "\"'":
            q = c
            out.append(c)
        elif c == "\\" and new[i + 1:i + 2] == "n":
            out.append("\n")
            i += 2
            continue
        else:
            out.append(c)
        i += 1
    return "".join(out)


def function_span(cfg, src, text, what):
    """Where the function `what` (a name or 0xVA) is in `text`: its first line record from a compile as it is, back
    to the line that opens it and on to its closing brace -> ((first, last), its name, None) or (None, None, why).
    `ssm try`, `live` and `alloc` look for a --sub's OLD that occurs more than once in the file in these lines."""
    from . import trial
    base = trial.run(cfg, src, None, [("as it is", text, "")], None, label_of, load_symbols, _find_unit, 1, set())
    per = base[0][1] or {}
    if what.lower().startswith("0x"):
        hit = [n for n in per if per[n][6] == int(what, 16)]
    else:
        hit = [n for n in per if what in asm.pretty(n) or what in n]
        hit = [n for n in hit if asm.pretty(n).split("::")[-1] == what] or hit
    if len(hit) != 1 or not per[hit[0]][5]:
        return None, None, "%s for %r; name it by its address (0xVA) or give --within FIRST-LAST" % (
            "no single function" if len(hit) != 1 else "no line record", what)
    return trial.body_span(text, per[hit[0]][5]), asm.pretty(hit[0]), None


def cmd_try(cfg, a):
    from . import trial, shapes
    src = os.path.abspath(a.file)
    for l in after_notes(cfg, src, "this trial"):
        print(l)
    if a.text and a.apply:
        print("ssm try: --apply writes the file; with --text the variants come from another text: not both")
        return 2
    if a.text and not os.path.exists(a.text):
        # a revision: the file as committed there
        import subprocess
        rel = os.path.relpath(src, cfg.root)
        r = subprocess.run(["git", "-C", cfg.root, "show", "%s:%s" % (a.text, rel)], capture_output=True, text=True)
        if r.returncode:
            print("ssm try: --text %s is neither a file nor a revision holding %s: %s" % (a.text, rel, r.stderr.strip()))
            return 2
        text = r.stdout
    else:
        with open(a.text or src) as f:
            text = f.read()
    kinds = None
    if a.shapes:
        kinds = []
        for k in (x.strip() for x in a.shapes.split(",")):
            for kk in (shapes.DEFAULT if k == "all" else shapes.SWEEP if k == "sweep" else [k] if k else []):
                if kk not in kinds:
                    kinds.append(kk)
        bad = [k for k in kinds if k not in shapes.KINDS]
        if bad:
            print("ssm try: --shapes: no kind %s (the kinds: %s)" % (", ".join(bad), ", ".join(shapes.KINDS)))
            return 2
    variants, groups = [], []                      # groups: which --sub, grid or `==` block each variant comes from
    for old, new in a.sub or []:
        old, new = old_newlines(old, text), sub_newlines(new)
        variants.append((("%s -> %s" % (old.strip(), new.strip().replace("\n", " ")))[:60], [(old, new)]))
        groups.append(("sub", len(groups)))
    if a.alt:
        grid = [(old_newlines(x[0], text), [sub_newlines(y) for y in x[1:]]) for x in a.alt]
        if any(not alts for _, alts in grid):
            print("ssm try: --alt takes the text as it is and at least one alternative")
            return 2
        got = trial.expand("alt", grid, True)
        variants += got
        groups += [("alt",)] * len(got)
        for n, (old, alts) in enumerate(grid):
            print("position %d: %r -> %s" % (n + 1, old.strip()[:40], ", ".join("%s=%r" % (chr(97 + k), x.strip()[:40]) for k, x in enumerate(alts))))
    ambiguous = {}
    if a.variants:
        # every block of every file; a label two files share is prefixed with the file's basename
        blocks, ambiguous = trial.read_variant_files(a.variants)
        for n, (name, subs, _) in enumerate(blocks):
            got = trial.expand(name, subs)
            variants += got
            groups += [("block", n)] * len(got)
        if len(a.variants) > 1:
            print("--variants: %s" % ", ".join("%s %d blocks" % (os.path.basename(p), sum(1 for b in blocks if b[2] == k))
                                               for k, p in enumerate(a.variants))
                  + ("; labels in more than one file prefixed with the file's name: %s"
                     % ", ".join(sorted(ambiguous)) if ambiguous else ""))
    nsingle = len(variants)                        # bodies 1..nsingle are the blocks alone, the combinations follow
    if a.combine:
        # across blocks only: two alternatives of one block replace the same text and cannot both apply
        variants += trial.combos(variants, groups)
    span = tuple(int(x) for x in a.within.split("-")) if a.within else None
    bodies = [("as it is", text, "")]
    retry = []                                     # variants whose text occurs more than once in the file
    for name, subs in variants:
        body, why = trial.apply(text, subs, span)
        if body is None and not span:
            retry.append((len(bodies), subs))      # also when it is not there: the hint then names the function's text
        bodies.append((name, body, why or ""))
    for alt in a.with_ or []:
        try:
            with open(alt) as f:
                bodies.append((os.path.basename(alt), f.read(), ""))
        except OSError as e:
            bodies.append((os.path.basename(alt), None, str(e)))
    if a.permute:
        first, last = (int(x) for x in a.permute.split("-"))
        bodies += [(n, b, "") for n, b in trial.permutations(text, first, last)]
    if a.probe or a.probe_address or a.probe_accessor or (a.each and not span) or retry or (kinds and not span):
        span, name, why = function_span(cfg, src, text, a.what)
        if span is None:
            print("ssm try: %s" % why)
            return 2
        print("%s is lines %d-%d" % (name, span[0], span[1]))
        for k, subs in retry:                      # the function is named: look for the text in its lines
            body, why = trial.apply(text, subs, span)
            bodies[k] = (bodies[k][0], body, why or "")
    if a.probe:
        bodies += [(n, b, "") for n, b in trial.probes(text, span[0], span[1])]
    elif a.probe_address:
        bodies += [(n, b, "") for n, b in trial.address_probes(text, span[0], span[1])]
    if a.probe or a.probe_address:
        for pn, pty in trial.reference_params(text, span[0], span[1]):
            print(trial.reference_note(pn, pty))
    accessors = {}
    if a.probe_accessor:
        got = trial.accessor_probes(text, span[0], span[1], cfg)
        accessors = {n: info for n, b, info in got}
        bodies += [(n, b, "") for n, b, info in got]
        print("--probe-accessor: %d sites (the first %d in source order: reads, stores, element reads of another "
              "object's scalar or pointer members; then the first %d calls with arguments on another object)"
              % (len(got), trial.ACCESSOR_CAP, trial.CALL_CAP))
    if a.each:
        got = trial.each(text, a.each[0], a.each[1], span[0], span[1])
        if not got:
            print("ssm try: --each %r matches nowhere in lines %d-%d (or only where REPL changes nothing): %s"
                  % (a.each[0], span[0], span[1], trial.each_hint(text, a.each[0], span[0], span[1])))
        bodies += [(n, b, "") for n, b, _, _ in got]
    shaped = None
    if kinds:
        # the function's own lines, signature included: the outline item that holds the span
        from . import units
        core = next((it.core for it in units.items(text) if it.kind == "func" and it.core[0] <= span[0] <= it.core[1]), span)
        try:
            vs, refused, dup = shapes.generate(text, core[0], core[1], kinds, a.depth, cfg)
        except (shapes.ParseError, IndexError) as e:
            print("ssm try: --shapes: lines %d-%d do not parse as one function (%s)" % (core[0], core[1], e))
            return 2
        if a.within:
            # --within FIRST-LAST: only the rewrites whose changed lines all lie in the range (the climb keeps to it)
            n0 = len(vs)
            vs = shapes.within(text, vs, span[0], span[1])
            print("--within %d-%d: %d of %d rewrites change only those lines" % (span[0], span[1], len(vs), n0))
        shaped = (len(bodies), vs, refused, dup)
        if not a.climb:                                # the climb compiles the single rewrites itself, lazily
            bodies += [(shapes.label(v), shapes.apply_edits(text, v[3]), "") for v in vs]
        print("--shapes: %d variants at %d sites of lines %d-%d (%s)%s" % (
            len(vs), len({(v[0], v[1]) for v in vs}), core[0], core[1],
            ", ".join("%s %d" % (k, sum(1 for v in vs if v[0] == k)) for k in kinds),
            "; %d duplicates dropped" % dup if dup else ""))
    if len(bodies) == 1 and not (kinds and a.climb):
        print("ssm try: nothing to try -- give --sub, --alt, --variants, --with, --permute, --each, --probe, "
              "--probe-accessor or --shapes")
        return 2
    t = time.time()
    show = None
    later = shaped is not None and a.depth > 1           # numbers past the first round are known after it
    if a.live is not None and not (0 <= a.live < len(bodies) or later and a.live >= 0):
        print("ssm try: --live %d: the variants are numbered 1 to %d in input order (0 is the file as it is)"
              % (a.live, len(bodies) - 1))
        return 2
    if a.show is not None:
        if not (0 <= a.show < len(bodies) or later and a.show >= 0):
            print("ssm try: --show %d: the variants are numbered 1 to %d in input order (0 is the file as it is)"
                  % (a.show, len(bodies) - 1))
            return 2
        rev = {}
        for name_, va_ in load_symbols(cfg).items():
            rev.setdefault(va_, asm.pretty(name_))
        show = {"k": a.show, "context": a.context, "rev": rev, "layout": a.layout,
                "hunks": 0 if a.full else (a.hunks or DIFF_HUNKS)}
    at = int(a.at, 16) if a.at else None
    ext = {}
    rows = trial.run(cfg, src, a.what, bodies, at, label_of, load_symbols, _find_unit, a.jobs,
                     show=show if show is None or show["k"] < len(bodies) else None, extent=ext)
    combo_report = []
    if later:
        # depth 2 and 3: the best single shape variants taken together
        more, combo_report = shapes.combine(rows, ext, shaped[0], shaped[1], a.depth, text,
                                            {b[1] for b in bodies if b[1] is not None})
        if more:
            off = len(bodies)
            show2 = dict(show, k=show["k"] - off) if show is not None and show["k"] >= off else None
            ext2 = {}
            rows += trial.run(cfg, src, a.what, more, at, label_of, load_symbols, _find_unit, a.jobs, show=show2, extent=ext2)
            ext.update({k + off: v for k, v in ext2.items()})
            bodies += more
            if show2 is not None:
                show.update({k: v for k, v in show2.items() if k in ("unit", "va", "diff")})
        for which, n in ((a.show, "--show"), (a.live, "--live")):
            if which is not None and which >= len(bodies):
                print("ssm try: %s %d: the variants are numbered 1 to %d (0 is the file as it is)" % (n, which, len(bodies) - 1))
                return 2
    base = rows[0]
    # a variant whose score rises while it adds instructions the original lacks at its own lines: a locator
    # (search.locator; from the rows, no compile); at an equal score it ranks below one that is not
    from . import search
    locs = {}
    for k in range(1, len(rows)):
        if bodies[k][1] is not None and rows[k][2] >= 0:
            n = search.locator(rows[k], base, text, bodies[k][1], ext.get(0))
            if n:
                locs[k] = n
    order = sorted(range(len(rows)), key=lambda k: (rows[k][1] != MATCH, -rows[k][3], -rows[k][2], k in locs,
                                                    _dist(rows[k]), k))
    print("%-5s %4s %9s %9s %6s %6s %6s  %s" % ("", "#", "exact", "layout", "bytes", "file", "dist", "variant   (of %d original "
          "instructions; layout = ignoring stack offsets, labels, addresses; file = functions matched in the file; "
          "dist = graded distance, a register-only difference 1, another 3, an extra or missing instruction 4; "
          "# = the number --show and --apply take)" % base[4]))
    shown = 0
    hits = []                                              # address probes that raise the layout-blind score
    group = {}                                             # one compiler output, one line: the variants that give it
    for k in order:
        sig = rows[k][9] if len(rows[k]) > 9 and rows[k][9] else None
        if sig:
            group.setdefault(sig, []).append(k)
    needs = trial.needs_another(rows, bodies, nsingle, len(variants)) if a.combine else []
    if needs:
        print("needs another block (does not compile alone, compiles combined): %s" % ", ".join(rows[k][0] for k in needs))
    for k in order:
        name, st, same, shape, orig, size, nm, note = rows[k][:8]
        if k in needs:
            continue
        if (a.probe or a.probe_address) and k and name.startswith("(void) &") and same >= 0 and shape > base[3]:
            hits.append((shape - base[3], same - base[2], name, k))
        if (a.probe or a.probe_address) and k and name.startswith("(void)") and (same < 0 or (same, shape, st) == (base[2], base[3], base[1])):
            continue                                       # a probe that does not compile or changes nothing says nothing
        if k and name in accessors and (same < 0 or (same, shape, st) == (base[2], base[3], base[1])):
            continue
        sig = rows[k][9] if len(rows[k]) > 9 and rows[k][9] else None
        if sig and group[sig][0] != k:
            continue                                       # the same function bytes as a variant above
        if sig and len(group[sig]) > 1:
            note = (note + "; " if note else "") + "the same output as #%s" % ",".join(str(j) for j in group[sig][1:9]) \
                + ("..." if len(group[sig]) > 9 else "")
        if k in locs:
            note = search.locator_words(locs[k]) + ("; " + note if note else "")
        shown += 1
        if shown > a.n:
            break
        if same < 0:
            print("%-5s %4d %9s %9s %6s %6s %6s  %s   [%s]" % (st, k, "-", "-", size or "-", nm or "-", "-", name, note))
            continue
        d = lambda v, b: "%d%s" % (v, "" if k == 0 or b < 0 else " (%+d)" % (v - b))
        print("%-5s %4d %9s %9s %6d %6s %6s  %s%s" % (st, k, d(same, base[2]), d(shape, base[3]), size, d(nm, base[6]),
                                                      _dist(rows[k]), name, "   [%s]" % note if note else ""))
    distinct = len(order) - sum(len(g) - 1 for g in group.values())
    if distinct > a.n:
        print("... %d more distinct outputs (-n to see them)" % (distinct - a.n))
    if not a.climb:
        line = _same_decl_note(rows, bodies, group, text, os.path.relpath(src), a.what)
        if line:
            print(line)
    for gain, egain, name, k in sorted(hits, reverse=True):
        var = re.match(r"\(void\) &(\w+);", name).group(1)
        print("address probe #%d: %s raises the layout-blind score by %d (exact %+d): the original takes %s's address "
              "(or binds a reference to it), which keeps it in its stack slot; a locator, not a fix (`--apply` refuses it)"
              % (k, name.split(" after")[0].split(" at ")[0], gain, egain, var))
    if accessors:
        for line in trial.accessor_report(rows, accessors, base, ext):
            print(line)
    print("%d variants in %.1fs; the source file was not changed" % (len(rows) - 1, time.time() - t))
    print(throughput())
    if shaped is not None and not a.climb:
        # the shape variants come last in the first round; the combinations follow them
        print(shapes.summary(rows, list(range(shaped[0], len(rows))), shaped[2], combo_report))
    if shaped is not None and a.climb:
        climbed = _search(cfg, a, src, text, core[0], kinds, rows[0], at, ext.get(0), shaped)
        if a.apply == "climb":
            if climbed is None:
                print("ssm try: --apply climb: the climb found nothing better; the file was not changed")
                return 2
            with open(src, "w") as f:
                f.write(climbed)
            print("applied the climb's result to %s" % os.path.relpath(src))
            return 0
    if show is not None:
        name = rows[a.show][0]
        if "diff" not in show:
            print("\nvariant %d (%s): no diff to show: %s" % (a.show, name, rows[a.show][7] or "it does not compile"))
        else:
            u, d_ = show["unit"], show["diff"]
            print("\nvariant %d (%s): %s %s at 0x%08x: %d of %d original instructions reproduced%s"
                  % (a.show, name, u.status, asm.pretty(u.name), show["va"], d_["same"], d_["orig_insns"],
                     "" if d_["shape"] == d_["same"] else " (%d ignoring stack offsets, labels and addresses)" % d_["shape"]))
            if u.status == REF:
                for b in u.badrefs:
                    print("  " + badref(b))
            print(d_["text"] or "  (no instruction differs%s)" % (" apart from layout" if a.layout else ""))
    if a.live is not None:
        if bodies[a.live][1] is None:
            print("\nvariant %d (%s): no listing: %s" % (a.live, bodies[a.live][0], bodies[a.live][2] or "it does not apply"))
        else:
            print("\nvariant %d (%s), as `ssm live` lists it:" % (a.live, bodies[a.live][0]))
            live.show(cfg, src, a.what, bodies[a.live][1] if a.live or a.text else None)
    if a.apply:
        pick = [k for k in range(1, len(rows)) if rows[k][0] == a.apply or str(k) == a.apply]
        amb = trial.ambiguous_label(a.apply, ambiguous) if not pick else None
        if amb:
            print("ssm try: --apply %r: more than one --variants file has a block of that label; name one of: %s"
                  % (a.apply, ", ".join(repr(x) for x in amb)))
            return 2
        if not pick:                                   # a grid's choice letters alone ("ba"), when one variant ends with them
            pick = [k for k in range(1, len(rows)) if rows[k][0].endswith(" " + a.apply)]
        if len(pick) == 1 and rows[pick[0]][0].startswith("(void) &"):
            print("ssm try: --apply %r: an address probe is a locator, never a fix: it says the original keeps the "
                  "variable in its stack slot because its address is taken or a reference is bound to it; find that "
                  "use (an `( x = e ) == 0` condition, a `&x` argument, a reference parameter) and try it" % a.apply)
            return 2
        if len(pick) == 1 and rows[pick[0]][0].startswith(trial.ACCESSOR):
            print("ssm try: --apply %r: an accessor probe is a locator, never a fix: it says the original went through "
                  "an inline there; use the class's own accessor, or write one where the studio would" % a.apply)
            return 2
        if len(pick) == 1 and shapes.is_locator(rows[pick[0]][0]):
            print("ssm try: --apply %r: a [locator] variant is never source: it shows where the original differs, "
                  "it is not what the original wrote" % a.apply)
            return 2
        if len(pick) != 1 or bodies[pick[0]][1] is None or rows[pick[0]][2] < 0:
            print("ssm try: --apply %r names no single variant that compiled; give a label or the variant's number "
                  "in input order (1 is the first): %s"
                  % (a.apply, ", ".join("%d %r" % (k, rows[k][0]) for k in range(1, min(len(rows), 9)))))
            return 2
        with open(src, "w") as f:
            f.write(bodies[pick[0]][1])
        print("applied %r to %s" % (rows[pick[0]][0], os.path.relpath(src)))
    return 0


def throughput():
    """What `ssm try` has compiled so far in this process, and what it did not have to."""
    from . import trial
    s = trial.STATS
    return ("throughput: %d bodies, %d the same text as another (compiled once), %d from the cache, %d compiled%s, "
            "%d distinct function outputs" % (s["bodies"], s["same text"], s["cached"], s["compiled"],
                                               " (precompiled headers)" if s["pch"] else "", len(trial.SIGS)))


def _dist(row):
    """A trial row's graded distance (asm.distance), for sorting: unknown sorts last."""
    return row[8] if len(row) > 8 and row[8] >= 0 else 1 << 30


def _search(cfg, a, src, text, first, kinds, base_row, at, orig_size, shaped):
    """`ssm try --shapes --climb`: ssm/search.py; prints the chain, the bounds' cuts, the minimal chain."""
    import difflib
    from . import search, trial
    a._extent = orig_size
    if base_row[2] < 0:
        print("climb: the file as it is does not score (%s)" % base_row[7])
        return None

    def compile_rows(pairs):
        return trial.run(cfg, src, a.what, [(l, t, "") for l, t in pairs], at, label_of, load_symbols, _find_unit, a.jobs)
    cur, s, rep = search.run(cfg, a, src, text, first, kinds, base_row, at, compile_rows)
    best = s.best.row
    print("shapes: %d variants compiled, %d did not; %d MATCH; lazy order, %d single rewrites in focus first" % (
        rep["compiled"], s.failed, 1 if best[1] == MATCH else 0, rep["focus"]))
    if s.failed:
        print("  failed to compile (a tool bug unless the cause is outside the rewrite), e.g. %s" % s.failed_note)
    print("kinds: " + ", ".join("%s %d/%d/%d" % (k, c[0], c[1], c[2]) for k, c in sorted(s.counts.items()) if c[0])
          + "  (compiled/raised/in a MATCH chain)")
    print("bounds: " + ("; ".join("%d cut by %s" % (n, why) for why, n in s.cut.items() if n) or "nothing cut"))
    chain = s.best.chain
    print("climb result: before %d exact %d layout, best %d exact %d layout %d bytes, %s, %d steps, %d variants compiled, "
          "%d cut by the bound, beam %d, distance %s -> %s, %.1fs; chain: %s" % (
              base_row[2], base_row[3], best[2], best[3], best[5], "MATCH" if best[1] == MATCH else best[1],
              len(chain), rep["compiled"], sum(s.cut.values()), max(1, a.beam or 1), base_row[8], best[8], rep["seconds"],
              " | ".join(chain) or "-"))
    print("best: class %s, shape distance %s, seed %s, distinct outputs %d" % (
        best[13] if len(best) > 13 else "-", best[11] if len(best) > 11 else "-", rep["seed"], len(trial.SIGS)))
    if rep["minimal"] is not None:
        print("minimal chain (%d of %d steps): %s%s" % (len(rep["minimal"]), len(chain), " | ".join(rep["minimal"]),
                                                       "; written to %s" % a.chain_out if a.chain_out else ""))
    if rep.get("locator"):
        print(rep["locator"])
    if cur is None:
        return None
    diff = list(difflib.unified_diff(text.split("\n"), cur.split("\n"), "as it is", "climbed", lineterm="", n=1))
    print("\n".join(diff[:120]) + ("\n... %d more lines of diff" % (len(diff) - 120) if len(diff) > 120 else ""))
    print("(nothing written; `--apply climb` writes it)")
    return cur


def cmd_lesson(cfg, a):
    """The inbox every checkout on this machine shares, so workers running side by side see each
    other's findings.  The coordinator moves it into lessons/ between rounds."""
    path = os.path.join(os.path.dirname(cfg.work), "inbox.md")
    if a.text:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "a") as f:
            f.write("- %s  [%s %s]\n" % (" ".join(a.text).strip(), time.strftime("%Y-%m-%d %H:%M"),
                                         os.path.basename(cfg.root)))
        print("noted in %s" % path)
        return 0
    for p_ in (os.path.join(cfg.root, "lessons", "inbox.md"), path):
        if os.path.exists(p_):
            with open(p_) as f:
                body = [l.rstrip() for l in f if l.startswith("- ")]
            if body:
                print("\n".join(body))
    return 0


def _rules(cfg):
    """lessons/rules.tsv: name, regex, replacement, what it is for."""
    out = {}
    p_ = os.path.join(cfg.root, "lessons", "rules.tsv")
    if os.path.exists(p_):
        with open(p_) as f:
            for line in f:
                q = line.rstrip("\n").split("\t")
                if len(q) >= 3 and not line.startswith("#"):
                    out[q[0]] = (q[1], q[2], q[3] if len(q) > 3 else "")
    return out


def cmd_sweep(cfg, a):
    """Try one rewrite at every place it applies in the functions that do not match yet, across the
    tree, and say where it helps.  Each site is tried alone."""
    from . import trial
    rules = _rules(cfg)
    if a.list or not a.rule:
        for n, (pat, rep, note) in rules.items():
            print("%-18s %s\n%-18s   %s  ->  %s" % (n, note, "", pat, rep))
        return 0
    if len(a.rule) == 1 and a.rule[0] in rules:
        pattern, repl = rules[a.rule[0]][:2]
    elif len(a.rule) == 2:
        pattern, repl = a.rule
    else:
        print("ssm sweep: give a rule name from lessons/rules.tsv (ssm sweep --list), or REGEX REPL")
        return 2
    state = mark_copies(read_state(os.path.join(cfg.state, "functions.tsv")))
    open_ = {}
    for va, st, size, mod, name, why in state:
        if st in (DIFF, REF) and va is not None:
            open_.setdefault(mod, set()).add(name)
    t0, found, tried, nfiles = time.time(), [], 0, 0
    for src in cfg.sources():
        label = label_of(cfg, src)
        if label not in open_ or (a.module and a.module not in label):
            continue
        with open(src) as f:
            text = f.read()
        sites = trial.each(text, pattern, repl, limit=a.max_sites)
        if not sites:
            continue
        base = trial.run(cfg, src, None, [("as it is", text, "")], None, label_of, load_symbols, _find_unit, 1, open_[label])
        per = base[0][1]
        if not per:
            continue
        starts = sorted((v[5], n) for n, v in per.items() if v[5])

        def owner(line):
            k = [n for (l, n) in starts if l <= line]
            return k[-1] if k else None
        sites = [s_ for s_ in sites if owner(s_[2]) in open_[label] and per[owner(s_[2])][1] >= 0]
        if not sites:
            continue
        nfiles += 1
        tried += len(sites)
        rows = trial.run(cfg, src, None, [(s_[0], s_[1], "") for s_ in sites], None, label_of, load_symbols,
                         _find_unit, a.jobs, open_[label])
        for s_, row in zip(sites, rows):
            if row[1] is None:
                continue
            fn = owner(s_[2])
            was, now = per[fn], row[1].get(fn)
            if now is None:
                continue
            # a site helps when the function matches, or scores higher with layout ignored and no
            # lower with it counted, and no function of the file stops matching
            gain = (now[2] - was[2]) if now[0] != MATCH else (was[3] - was[2]) + 1
            lost = base[0][2] - row[2] + (1 if now[0] == MATCH else 0)
            # ... and its size does not move away from the original's: in a large function a rewrite
            # that adds an instruction can raise the score by shifting the frame while its own arm gets worse
            nearer = abs(now[4] - now[7]) <= abs(was[4] - was[7])
            if gain > 0 and lost <= 0 and (now[0] == MATCH or (now[1] >= was[1] and nearer)):
                found.append((gain, now[0], src, s_, fn, was, now))
    found.sort(key=lambda r: (r[1] != MATCH, -r[0]))
    for gain, st, src, s_, fn, was, now in found[:a.n]:
        print("%-5s %+5d layout  %s:%d  %s  (%d -> %s of %d)\n        %s" % (
            st if st == MATCH else "", gain, os.path.relpath(src, cfg.root), s_[2], asm.pretty(fn),
            was[2], "MATCH" if st == MATCH else now[2], was[3], s_[0].split(": ", 1)[1]))
    print("%d sites in %d files tried in %.0fs: %d help (%d reach MATCH); each site was tried alone"
          % (tried, nfiles, time.time() - t0, len(found), sum(1 for r in found if r[1] == MATCH)))
    if a.apply and found:
        # One at a time, best first, each on top of the ones kept so far: a rewrite stays only if
        # its function still scores no lower both ways and the file matches no fewer functions.
        kept = nkept = 0
        by = {}
        for r in found:
            by.setdefault(r[2], []).append(r)
        for src, group in by.items():
            with open(src) as f:
                text = f.read()
            label = label_of(cfg, src)
            cur = trial.run(cfg, src, None, [("as it is", text, "")], None, label_of, load_symbols, _find_unit, 1, open_[label])[0]
            done = []                                   # (start, end, new) in the original text's offsets
            for gain, st, _, s_, fn, was, now in group:
                start, end, new = s_[3]
                if any(not (end <= a_ or start >= b_) for a_, b_, _ in done):
                    continue
                shift = sum(len(n_) - (b_ - a_) for a_, b_, n_ in done if b_ <= start)
                cand = text[:start + shift] + new + text[end + shift:]
                row = trial.run(cfg, src, None, [("candidate", cand, "")], None, label_of, load_symbols, _find_unit, 1, open_[label])[0]
                if row[1] is None or fn not in row[1] or fn not in cur[1]:
                    continue
                o, n_ = cur[1][fn], row[1][fn]
                better = n_[0] == MATCH or (n_[1] >= o[1] and n_[2] >= o[2] and (n_[1], n_[2]) != (o[1], o[2])
                                            and abs(n_[4] - n_[7]) <= abs(o[4] - o[7]))
                if better and row[2] >= cur[2]:
                    text, cur = cand, row
                    done.append((start, end, new))
            if done:
                with open(src, "w") as f:
                    f.write(text)
                kept += len(done)
                nkept += 1
        print("kept %d of %d rewrites, in %d files: each was added to the ones before it and kept only if its "
              "function scored no lower" % (kept, len(found), nkept))
    return 0


DIFF_HUNKS = 6          # what `ssm diff` prints unless asked for more
QUICK_MAX = 40          # more changed files than this and the whole scan is as fast


def _quick(cfg, a, built, pending, t0):
    """The gate for one edit: only the files compiled since state/ was last written, each judged
    against the symbol addresses of the last scan, as `ssm tu` does.  Writes nothing.  It cannot see
    a function in an untouched file that now refers to something that moved; the full scan can."""
    fp = os.path.join(cfg.state, "functions.tsv")
    old = _git_state(cfg, a.base) if a.base else read_state(fp)
    labels = {label_of(cfg, s_): s_ for s_ in pending}
    symbols = load_symbols(cfg)
    image = scanmod.pe.Image(cfg.exe)
    now, vnow, bad = {}, {}, []

    def judge(label, src, obj):
        res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=cfg.obj, image=image, sources={label: src})
        n = Counter()
        for u in res["units"]:
            if not u.is_code:
                continue
            # a virtual segment holds an address for the gate too (not for the count of gains): a function
            # moved from the .cpp into its class body, an inline the unit does not inline, is matched there
            # as the full scan says
            d = vnow if u.sec.virtual else now
            if not u.sec.virtual:
                n[u.status] += 1
            if u.va is not None and RANK[u.status] > RANK[d.get(u.va, LOST)]:
                d[u.va] = u.status
        return n
    for label in sorted(labels):
        src = labels[label]
        obj = built[src][0]
        if obj is None:
            bad.append(label)
            print("  FAILED %s: %s" % (label, (built[src][1].strip().splitlines() or ["no object"])[0][:160]))
            continue
        n = judge(label, src, obj)
        print("  %-44s %d MATCH, %d REF, %d DIFF, %d LOST, %d EXTRA" % (label, n[MATCH], n[REF], n[DIFF], n[LOST], n[EXTRA]))
    # A file deleted since (its functions folded into another) holds nothing now: its addresses are
    # owed by the files that changed, not held by an untouched one.
    live = set(xref.live_sources(cfg))
    gone = {r[3] for r in old if "/" in r[3] and r[3] not in live and not xref.linked_object(cfg, r[3])}
    owed = labels.keys() | gone
    for label in sorted(gone):
        print("  %-44s deleted since the last scan: its matched addresses must be matched by the file that has its functions now" % label)
    elsewhere = {r[0] for r in old if r[1] == MATCH and r[3] not in owed}
    was = {r[0]: r for r in old if r[1] == MATCH and r[3] in owed and r[0] is not None}
    held = lambda va: now.get(va) == MATCH or vnow.get(va) == MATCH
    regress = sorted(va for va in was if not held(va) and va not in elsewhere)
    if regress:
        # The full scan judges by address: an address that something else matches now is not lost.  A
        # function of a deleted file, or one moved out of a changed file, may sit in a file that did not
        # change (a copy that was DIFF or COPY beside it, or a destination compiled before): judge, as
        # the changed files are judged, the untouched files with a row at such an address in the last
        # scan and those whose object names such a function.
        srcs = xref.live_sources(cfg)
        cand = {r[3] for r in old if r[0] in regress and r[3] in srcs and r[3] not in owed}
        cand |= _defining(cfg, {was[va][4] for va in regress}, {k: v for k, v in srcs.items() if k not in owed})
        for label in sorted(cand)[:QUICK_MAX]:
            src = srcs[label]
            obj = built[src][0] if src in built else cfg.obj_for(src)
            if obj and os.path.exists(obj):
                had = {va for va in regress if held(va)}
                judge(label, src, obj)
                got = [va for va in regress if held(va) and va not in had]
                print("  %-44s unchanged, judged too: %s" % (label, "holds %s now" % ", ".join("0x%08x" % va for va in got)
                                                             if got else "holds none of them"))
        regress = [va for va in regress if not held(va)]
    before = {r[0] for r in old if r[1] == MATCH}
    gained = sorted(va for va, st in now.items() if st == MATCH and va not in before)
    print("quick check of %d files in %.1fs against %s: +%d addresses matched, -%d regressed; nothing written"
          % (len(labels), time.time() - t0, a.base or "the last scan", len(gained), len(regress)))
    for va in regress[:40]:
        print("  REGRESSED 0x%08x  %s  %s -> %s" % (va, was[va][3], asm.pretty(was[va][4]), now.get(va, "nothing at this address")))
    return 1 if regress or bad else 0


def _defining(cfg, names, srcs):
    """The labels (of `srcs`, label -> source) whose cached object names one of these functions: its
    mangled public, or a static's name in the debug twin's function list (.procs)."""
    keys = [n.encode("latin1") for n in names if n and len(n) > 3]
    out = set()
    for label, src in srcs.items():
        obj = cfg.obj_for(src)
        for p in (obj, obj + ".procs"):
            try:
                with open(p, "rb") as f:
                    b = f.read()
            except OSError:
                continue
            if any(k in b for k in keys):
                out.add(label)
                break
    return out


def changed_since_state(cfg, built):
    """The sources compiled since state/ was last written (recorded in the scratch, so a later
    `scan --quick` or `map` still knows them), with the record's path."""
    pend_path = os.path.join(cfg.work, "pending.json")
    try:
        with open(pend_path) as f:
            pending = set(json.load(f))
    except (OSError, ValueError):
        pending = set()
    pending = {s_ for s_ in pending | {s_ for s_, r_ in built.items() if r_[2] > 0} if s_ in built}
    os.makedirs(cfg.work, exist_ok=True)
    with open(pend_path, "w") as f:
        json.dump(sorted(pending), f)
    return pending, pend_path


def _after_pairs(cfg, image):
    """A pair of ssm.json's `after` under which no function of the file changes any more (compiled alone
    and after its predecessor, judged as `ssm tu` judges): a note, not an error -- the pair may go."""
    if not cfg.after:
        return
    prefix = bcc.prefix_up(cfg, bcc.lane_prefix(0))
    symbols, starts = load_symbols(cfg), scanmod.load_starts(cfg.functions)
    for f in sorted(cfg.after):
        rows, accept, err = after.evidence(cfg, f, cfg.after[f], prefix, image, symbols, starts, label_of)
        rel = (os.path.relpath(f, cfg.src), os.path.relpath(cfg.after[f], cfg.src))
        if err:
            print("note: ssm.json `after`: %s after %s could not be checked: %s" % (rel + (err.splitlines()[0][:160],)))
        elif not rows:
            print("note: ssm.json `after`: no function of %s changes when it is compiled after %s any more "
                  "(the pair may go)" % rel)
        elif not accept:
            print("note: ssm.json `after`: %s after %s: %d functions change, not all for the better "
                  "(`ssm after %s %s`)" % (rel + (len(rows),) + rel))


def state_rows(cfg, best):
    """state/functions.tsv's rows from a whole-tree scan's best unit per function, by address;
    functions without one last, by module and symbol."""
    state = []
    for u in best.values():
        if u.status == UNUSED:
            # listed (module `-`, no address) where its bytes occur in the original, so the row says why it
            # is not there: the instances a content hit would otherwise put on another one's bytes
            if u.cands:
                state.append((None, UNUSED, u.size, "-", u.name, u.how))
            continue
        owed = u.sec.virtual and u.how.startswith("template instance") and u.obj.path.startswith(cfg.obj)
        if u.status in (LOST, EXTRA) and not owed and (u.sec.virtual or u.obj.path in cfg.libs or not u.obj.path.startswith(cfg.obj)):
            continue                                   # an unreferenced template or library member is not owed
        # a template instance without an address is listed under a file that instantiates it, so `ssm next` shows it
        state.append((u.va, u.status, u.size, u.obj.label if not u.sec.virtual or (owed and u.va is None) else "-", u.name,
                      u.how if u.status in (EXTRA, LOST) else ""))
    state.sort(key=lambda r: (r[0] is None, r[0] or 0, r[3], r[4]))
    return state


def _image_distance(cfg, built, res):
    """The linked image's own distance (`image.distance`) from the last `ssm image` of the last `ssm link`,
    when that link linked the objects just scanned -> (dict or None, the line to print)."""
    from . import image as imagemod, link as linkmod
    objs = {linkmod._rel(cfg, s): r[0] for s, r in built.items() if r[0]}
    objs.update(res.get("linked") or {})
    fresh, why = linkmod.freshness(cfg, objs)
    if not fresh:
        return None, "image: not measured (%s): `ssm link` and `ssm image` measure it" % why
    d = imagemod.read_distance(cfg)
    if d is None:
        return None, "image: the last link is current, but no `ssm image` of it: run `ssm image`"
    if "text_even" not in d:
        return d, "image (the last link): the file differs from the original in %d bytes%s" % (
            d["file_differ"], " (identical)" if d["identical"] else "")
    return d, ("image (the last link, current): .text %d and .data %d bytes differ with the open functions at their "
               "original size (%d open functions of another size, %d items of other causes); as linked .text %d, "
               ".data %d; the file %s" % (d["text_even"], d["data_even"], d["open_items"], d["other_items"],
                                          d["text_linked"], d["data_linked"], "is identical" if d["identical"] else
                                          "differs in %d bytes" % d["file_differ"]))


def cmd_scan(cfg, a):
    t0 = time.time()
    if a.out and not a.check:
        print("ssm scan: --out goes with --check (the would-be state, written to DIR; state/ is left alone)")
        return 2
    if cfg.donor and not a.check and not a.quick:
        # a worktree of the main checkout: state/ is written where branches are merged, never here
        print("ssm scan: this is a worktree; state/ is written at the merge, on the main checkout.\n"
              "  bin/ssm scan --check --base HEAD       everything against where you are; writes nothing\n"
              "  bin/ssm scan --check --out DIR         the same, and the would-be state/ files in DIR\n"
              "  bin/ssm scan --quick                   the files you changed, in seconds")
        return 2
    sources = cfg.sources()
    failed = []

    def progress(s, r):
        if r[0] is None:
            failed.append((s, r[1]))
    built = bcc.build(cfg, sources, a.jobs, a.force, progress)
    ncomp = sum(1 for r in built.values() if r[2] > 0)
    t1 = time.time()
    pending, pend_path = changed_since_state(cfg, built)
    if a.quick:
        if len(pending) <= QUICK_MAX:
            return _quick(cfg, a, built, pending, t0)
        print("%d files changed since the last full scan: checking everything" % len(pending))
        a.check = True
    image = scanmod.pe.Image(cfg.exe)
    srcmap = {label_of(cfg, s): s for s in sources}
    objs = [r[0] for r in built.values() if r[0]]
    # with what link.order links besides the sources and the libraries: its assembled and prebuilt objects
    res, left_out = scanmod.whole(cfg, objs, a.jobs, image=image, sources=srcmap)
    t2 = time.time()
    r = res["resolver"]
    best = rows(res["units"], r.kept)
    os.makedirs(cfg.state, exist_ok=True)
    fp = os.path.join(cfg.state, "functions.tsv")
    old = by_key(_git_state(cfg, a.base) if a.base else read_state(fp))
    state = mark_copies(state_rows(cfg, best))
    now = by_key(state)
    # The gate is on addresses, not names: an address that was matched must still be matched, whatever
    # the function there is called now and whichever file it lives in.
    regress = sorted(k for k, v in old.items() if v[0] == MATCH and now.get(k, (None,))[0] != MATCH)
    # An address that no longer starts a function is still matched when a matched function now covers it:
    # a static constructor that was matched from its second half on and now matches whole starts earlier.
    spans = sorted((r[0], r[0] + r[2]) for r in state if r[1] == MATCH and r[0] is not None)
    starts_ = [a_ for a_, _ in spans]

    def covered(k):
        if not isinstance(k, int) or k in now:
            return False
        i = bisect.bisect_right(starts_, k) - 1
        return i >= 0 and spans[i][0] <= k < spans[i][1]
    regress = [k for k in regress if not covered(k)]
    gained = sorted(k for k, v in now.items() if v[0] == MATCH and old.get(k, (None,))[0] != MATCH)
    s = scanmod.summary(res)
    fn = Counter(r[1] for r in state)
    print("compiled %d of %d files in %.1fs (%d failed); verified %d objects in %.1fs"
          % (ncomp, len(sources), t1 - t0, len(failed), s["objects"], t2 - t1))
    nopen = fn[REF] + fn[DIFF] + fn[LOST] + fn[EXTRA]
    print("functions: %d MATCH  %d REF  %d DIFF  %d LOST  %d EXTRA  (%d open)" % (fn[MATCH], fn[REF], fn[DIFF], fn[LOST],
                                                                         fn[EXTRA], nopen))
    if fn[COPY]:
        print("copies: %d more REF/DIFF rows sit at an address a different module matches (COPY; %d of them in src/, "
              "the rest prebuilt library members): not counted above" % (fn[COPY], sum(1 for r in state if r[1] == COPY and "/" in r[3])))
    if fn[UNUSED]:
        print("unused: %d template instances, thunk sets and inline copies nothing the link lays out refers to "
              "(UNUSED; ilink32 discards them): not counted above" % fn[UNUSED])
    for k, why_ in left_out:
        print("note: link.order's %s is not scanned: %s" % (k, why_))
    c_ = s["claimed"]
    print(".text: %d of %d bytes are ours (%.2f%%): functions %d, padding %d, import thunks %d, section fill %d" % (
        s["text_bytes_matched"], s["text_bytes"], s["pct"], c_.get("functions", 0), c_.get("padding", 0),
        c_.get("thunks", 0), c_.get("fill", 0)))
    img_, img_note = _image_distance(cfg, built, res)
    print(img_note)
    inexact = sorted(o.label for o in res["objs"] if o.exact is False)
    if inexact:
        print("boundaries inferred, not exact (debug flags change the code) in %d files: %s"
              % (len(inexact), ", ".join(inexact[:8])))
    if old:
        print("since %s: +%d addresses matched, -%d regressed" % (a.base or "last scan", len(gained), len(regress)))
        for k in regress[:40]:
            was = old[k][1]
            print("  REGRESSED 0x%08x  %s  %s -> %s" % (k, was[0][3], _who(was),
                  "%s %s" % (now[k][0], _who(now[k][1])) if k in now else "nothing at this address"))
    for s_, log in failed[:a.show_failed]:
        print("  FAILED %s: %s" % (os.path.relpath(s_, cfg.src), (log.strip().splitlines() or ["no object"])[0][:160]))
    _after_pairs(cfg, image)
    if a.check and not a.out:
        return 1 if regress else 0
    dest = cfg.state
    if a.check:
        # --check --out DIR: the would-be state, written somewhere else (a worker's current function
        # table, for a map of an address range, without touching state/)
        dest = os.path.abspath(a.out)
        os.makedirs(dest, exist_ok=True)
        print("would-be state written to %s" % dest)
    elif os.path.exists(pend_path):
        os.unlink(pend_path)
    with open(os.path.join(dest, "functions.tsv"), "w") as f:
        for va, st, size, mod, name, why in state:
            f.write("%s\t%s\t%d\t%s\t%s%s\n" % ("0x%08x" % va if va is not None else "-", st, size, mod, name,
                                                 "\t" + why if why else ""))
    with open(os.path.join(dest, "data.tsv"), "w") as f:
        # where each file's data segments sit in the original, by its functions' references: base,
        # size, file, segment, references agreeing with that base, references in all
        out = []
        for o_ in res["objs"]:
            if o_.label not in srcmap:
                continue
            for sec in o_.sections:
                c = r.segbase.get((o_.label, sec.name))
                if c and not sec.virtual and not sec.is_code and sec.size:
                    base, n = c.most_common(1)[0]
                    out.append((base, sec.size, o_.label, sec.name, n, sum(c.values())))
        for row in sorted(out):
            f.write("0x%08x\t%d\t%s\t%s\t%d\t%d\n" % row)
    with open(os.path.join(dest, "symbols.tsv"), "w") as f:
        for name, va in sorted(r.symbols.items(), key=lambda kv: (kv[1], kv[0])):
            if "|" not in name:
                f.write("0x%08x\t%s\n" % (va, name))
    with open(os.path.join(dest, "progress.json"), "w") as f:
        json.dump({"functions": dict(fn), "open": nopen, "text_bytes_matched": s["text_bytes_matched"],
                   "text_bytes": s["text_bytes"], "pct": round(s["pct"], 3), "claimed": s["claimed"],
                   "image": {k: v for k, v in (img_ or {}).items() if k != "exe"} or None, "image_note": img_note},
                  f, indent=1)
        f.write("\n")
    # the uncovered ranges of .text: what nobody has written (or matched) yet
    lo, hi = image.text
    seen, _ = match_claimed(image, res["units"], (MATCH, REF))
    with open(os.path.join(dest, "gaps.tsv"), "w") as f:
        k = 0
        n = hi - lo
        while k < n:
            if seen[k]:
                k += 1
                continue
            j = k
            while j < n and not seen[j]:
                j += 1
            blob = image.bytes_at(lo + k, j - k)
            if j - k >= 4 and blob.strip(b"\x90\x00\xcc"):
                f.write("0x%08x\t%d\n" % (lo + k, j - k))
            k = j
    return 1 if (regress and not (a.accept and not a.check)) else 0


def cmd_next(cfg, a):
    fp = os.path.join(cfg.state, "functions.tsv")
    if not os.path.exists(fp):
        print("run `ssm scan` first")
        return 2
    if a.classes:
        return _classes(cfg, a)
    if a.flow:
        return _flow(cfg, a)
    near, extra, lost, copies = [], [], [], []
    for va, st, size, mod, name, why in mark_copies(read_state(fp)):
        if mod == "-" or "/" not in mod or (a.module and a.module not in mod):
            continue                                   # templates, and members of the prebuilt libraries, are not source work
        if st == COPY:
            copies.append((mod, va, size, name, why))
        elif st in (REF, DIFF):
            near.append((st != REF, size, mod, "0x%08x" % va, name))
        elif st == EXTRA:
            extra.append((mod, name, size, why))
        elif st == LOST:
            lost.append((why.split(":")[0].split(";")[0].split(",")[0] or "no evidence either way", -size, mod, name, why))
    near.sort()
    print("near misses (already written, not yet identical): %d" % len(near))
    for _, size, mod, va, name in near[:a.n]:
        print("  %-4s %s %5d  %s  %s" % ("REF" if not _ else "DIFF", va, size, mod, asm.pretty(name)))
    if copies:
        print("copies of another file's match (not open work: delete them, or fold into that file): %d" % len(copies))
        for mod, va, size, name, why in sorted(copies)[:a.n]:
            print("  COPY 0x%08x %5d  %s  %s\n                          %s" % (va, size, mod, asm.pretty(name), why))
    if extra:
        print("not in the original (remove, or fold into the callers): %d" % len(extra))
        for mod, name, size, why in sorted(extra)[:a.n]:
            print("  EXTRA            %5d  %s  %s\n                          %s" % (size, mod, asm.pretty(name), why))
    if lost:
        kinds = Counter(l[0] for l in lost)
        print("no address yet: %d" % len(lost))
        for k, n in kinds.most_common():
            print("  %5d  %s" % (n, k))
        for kind, title in (("real", "real: the original has unclaimed functions where they would sit (look there, write `//@ 0xVA`):"),
                            ("room", "room where they would sit, for fewer functions than we have (some are real):"),
                            ("template instance", "template instances whose bytes are in the original, at no address that can be "
                             "told theirs (a matched caller places one; a `//@` marker cannot, it is the template's for every type):")):
            some = sorted((l for l in lost if l[0] == kind), key=lambda l: l[1])
            if some:
                print("  " + title)
                for _, nsize, mod, name, why in some[:a.n]:
                    print("  LOST             %5d  %s  %s\n                          %s" % (-nsize, mod, asm.pretty(name), why))
    gp = os.path.join(cfg.state, "gaps.tsv")
    if os.path.exists(gp) and not a.module:
        gaps = [l.split("\t") for l in open(gp).read().splitlines()]
        total = sum(int(g[1]) for g in gaps)
        print("uncovered .text: %d ranges, %d bytes; largest:" % (len(gaps), total))
        for va, n in sorted(gaps, key=lambda g: -int(g[1]))[:a.n]:
            print("  %s %7s bytes" % (va, n))
    return 0


def _classes(cfg, a):
    """`ssm next --classes`: the class table of every open function."""
    import csv
    from . import classify
    bcc.build(cfg, sorted({os.path.join(cfg.src, m + ".cpp") for _, st, _, m, _, _ in read_state(
        os.path.join(cfg.state, "functions.tsv")) if st == DIFF and "/" in m
        and os.path.exists(os.path.join(cfg.src, m + ".cpp"))}))
    rows = classify.table(cfg, a.module)
    if a.classes != "-":
        with open(a.classes, "w", newline="") as f:
            w = csv.DictWriter(f, classify.COLS, delimiter="\t", extrasaction="ignore")
            w.writeheader()
            for r in rows:
                w.writerow({c: r.get(c, "") for c in classify.COLS})
        print("wrote %d rows to %s" % (len(rows), a.classes))
    print("open DIFF functions: %d" % len(rows))
    for col in ("wall", "effective", "computations"):
        c = Counter(r.get(col) or "(%s)" % (r.get("note") or "none")[:40] for r in rows)
        print("  by %-12s %s" % (col + ":", ", ".join("%s %d" % kv for kv in c.most_common())))
    alloc = [r for r in rows if classify.allocation_only(r)]
    print("allocation only by the effective-match classifier: %d" % len(alloc))
    for r in alloc[:a.n]:
        print("  %s  %-40s %s  (%s)" % (r["address"], asm.pretty(r["function"])[:40], r["file"], r["effective"]))
    return 0


def _flow(cfg, a):
    """`ssm next --flow`: same computation or not, for every open DIFF function."""
    from . import flow
    why = flow.missing(cfg)
    if why:
        print("ssm next --flow: " + why)
        return 2
    t0 = time.time()
    bcc.build(cfg, sorted({os.path.join(cfg.src, m + ".cpp") for _, st, _, m, _, _ in read_state(
        os.path.join(cfg.state, "functions.tsv")) if st == DIFF and "/" in m
        and os.path.exists(os.path.join(cfg.src, m + ".cpp"))}))
    rows = flow.collect(cfg, a.module)
    t1 = time.time()
    stats = {}
    rows = flow.table(cfg, rows, stats=stats)
    t2 = time.time()
    if a.flow != "-":
        flow.write_tsv(a.flow, rows)
        print("wrote %d rows to %s" % (len(rows), a.flow))
    c = Counter(r.get("flow") or "(%s)" % (r.get("note") or "none")[:40] for r in rows)
    print("open DIFF functions: %d: %s" % (len(rows), ", ".join("%s %d" % kv for kv in c.most_common())))
    print("time: %.1fs collecting ours, %.1fs signing (original %.1fs, ours %.1fs in %d images), %.2fs per function"
          % (t1 - t0, t2 - t1, stats.get("orig_seconds", 0), stats.get("ours_seconds", 0), stats.get("images", 0),
             (t2 - t0) / max(1, len(rows))))
    same = [r for r in rows if (r.get("flow") or "").startswith("same computation")]
    print("same computation (what is left is allocation, schedule or layout): %d" % len(same))
    for r in same[:a.n]:
        print("  0x%08x  %-40s %s  (%s, %s)" % (r["address"], asm.pretty(r["function"])[:40], r["file"], r.get("wall"),
                                              r.get("effective")))
    diff = sorted((r for r in rows if (r.get("flow") or "").startswith("differs")), key=lambda r: r["only_orig"] + r["only_ours"] + r["counted"])
    print("differs, fewest differing features first: %d" % len(diff))
    for r in diff[:a.n]:
        print("  0x%08x  %-40s %s  orig %d, ours %d, counted %d" % (r["address"], asm.pretty(r["function"])[:40], r["file"],
                                                                    r["only_orig"], r["only_ours"], r["counted"]))
        for k in ("top1", "top2", "top3"):
            if r.get(k):
                print("      " + r[k][:160])
    # members the original reads more often than ours (a local of ours holds the one load): shape kind `reread`
    rr = sorted((r for r in rows if r.get("reread")), key=lambda r: (-r["reread_locals"], -r["reread"], r["address"]))
    print("members the original reads more often than ours (reread: those a local of ours holds / all): %d functions"
          % len(rr))
    for r in rr[:a.n]:
        print("  0x%08x  %-40s %s  %d / %d" % (r["address"], asm.pretty(r["function"])[:40], r["file"], r["reread_locals"],
                                              r["reread"]))
        if r.get("reread_hint"):
            print("      " + r["reread_hint"][:200])
    return 0


def _similar(cfg, a):
    from . import similar
    a.min_run = max(a.min_run, similar.KGRAM)
    return similar.cmd_similar(cfg, a)


def cmd_target(cfg, a):
    image = scanmod.pe.Image(cfg.exe)
    rev = {}
    for name, va in load_symbols(cfg).items():
        rev.setdefault(va, asm.pretty(name))
    va = int(a.va, 16)
    print(asm.listing(image, va, a.size, rev))
    return 0


def _our_data(cfg, a):
    """`ssm data FILE.cpp`: this file's own data segments beside the original's.  A file's data has
    one base in the image; where its functions' references imply several, the layout departs from
    the original's between them, and that is where to look."""
    src = os.path.abspath(a.va)
    prefix = [bcc.prefix_up(cfg, 0), bcc.prefix_up(cfg, 1)]
    out = os.path.join(cfg.work, "tu", label_of(cfg, src) + ".obj")
    obj, log, dt = bcc.compile_pair(cfg, src, prefix, out=out)
    if obj is None:
        print(log.strip() or "compile failed")
        return 2
    label = label_of(cfg, src)
    image = scanmod.pe.Image(cfg.exe)
    res = scanmod.scan(cfg.exe, [obj], seeds=load_symbols(cfg), root=os.path.join(cfg.work, "tu"), image=image,
                       sources={label: src})
    print("\n".join(data_report(cfg, label, res, image, a.all, a.size)))
    return 0


def data_report(cfg, label, res, image, show_all=False, size=64):
    """`ssm data FILE.cpp`'s lines for a file already compiled and judged (`ssm move` compares them)."""
    r = res["resolver"]
    o = [x for x in res["objs"] if x.label == label][0]
    lines = []
    say = lines.append
    dmap = _data_map(cfg)
    for sec in o.sections:
        if sec.virtual or sec.is_code or not sec.size:
            continue
        refs = sorted(r.segrefs.get((label, sec.name), []))
        if not refs:
            continue
        bases = Counter(v for _, v, _ in refs)
        most = bases.most_common(1)[0][0]
        # runs of consecutive references (by offset) that agree on a base
        runs = []
        for off, v, by in refs:
            if runs and runs[-1][0] == v:
                runs[-1][2] = off
            else:
                runs.append([v, off, off, by])
        # Where the data STARTS is what its first references say, not what most say: when the original has four
        # bytes more after the file's first static, every reference past it implies a base four higher, and
        # that majority is not the start (simTed.cpp against 1.004, 2026-12-12: 174 of 185 said 0x7370e4, the
        # data is at 0x7370e0 and a static was missing at +0x10).  A lone stray reference is no start: the
        # first run whose base two references share, else the majority's.
        base = next((v for v, lo, hi, by in runs if bases[v] >= 2), most)
        say("%s: %d bytes, %d references; starts at 0x%08x by its first references (%d of all agree)%s"
            % (sec.name, sec.size, len(refs), base, bases[base],
               "" if most == base else "; most (%d) imply 0x%08x, %+d: from +0x%04x on the layout differs, see below"
               % (bases[most], most, most - base, next(lo for v, lo, hi, by in runs if v == most))))
        for v in bases:
            for line in _owners(dmap, v, v + sec.size, label)[:6]:
                say("  base 0x%08x: the original's data there is also claimed by %s" % (v, line))
        if len(bases) > 1:
            say("  the references do not agree on where this data starts:")
            for v, lo, hi, by in runs[:24]:
                say("    +0x%04x..+0x%04x  base 0x%08x (%+d)   first: %s" % (lo, hi, v, v - base, asm.pretty(by)))
                if abs(v - base) >= 64:
                    for line in _owners(dmap, v + lo, v + hi + 1, label)[:3]:
                        say("        the original has that at 0x%08x, in the data of %s: it may belong in that file"
                              % (v + lo, line))
            say("  (+N) against the start: from that offset on the original has N more bytes before it (a static or a "
                "literal we lack);\n  (-N): we have N bytes the original has not.  The first offset of each run is "
                "where to look.  The bytes below are compared run by run, each at its own base.")
        if sec.cls == "BSS" or not any(sec.data):
            continue
        ours = bytes(sec.data)
        shown = 0
        for row in range(0, len(ours), 16):
            mine = ours[row:row + 16]
            # each row at the base of the run it lies in (a lone stray reference moves nothing)
            at = base
            for v, lo, hi, by in runs:
                if lo <= row and bases[v] >= 2:
                    at = v
            theirs = bytes(image.bytes_at(at + row, len(mine))) if image.in_image(at + row) else b""
            reloc = any(image.is_reloc(at + row + k) for k in range(len(mine)))
            if (mine == theirs or reloc) and not show_all:
                continue
            txt = lambda b: "".join(chr(c) if 32 <= c < 127 else "." for c in b)
            say("  +0x%04x ours %-47s %s\n          orig %-47s %s%s" % (row, mine.hex(" "), txt(mine), theirs.hex(" "), txt(theirs),
                                                                    "   (holds addresses)" if reloc else ""))
            shown += 1
            if shown >= size // 16 * 4:
                say("  ... (give a larger size to see more rows)")
                break
        if not shown:
            say("  content equals the original's at that base")
    return lines


def _data_map(cfg):
    out = []
    p_ = os.path.join(cfg.state, "data.tsv")
    if os.path.exists(p_):
        with open(p_) as f:
            for line in f:
                q = line.rstrip("\n").split("\t")
                if len(q) >= 6:
                    out.append((int(q[0], 16), int(q[1]), q[2], q[3], int(q[4]), int(q[5])))
    return out


def _owners(dmap, lo, hi, skip=None):
    """The files whose data, by the last scan, lies in [lo, hi) of the original."""
    return ["%s %s 0x%08x..0x%08x" % (lab, seg, b, b + n) for b, n, lab, seg, k, t in dmap
            if b < hi and b + n > lo and lab != skip]


def cmd_data(cfg, a):
    if a.why is not None and os.path.exists(a.va):
        from . import why
        return why.cmd(cfg, a, label_of, load_symbols, _data_map)
    if os.path.exists(a.va):
        return _our_data(cfg, a)
    image = scanmod.pe.Image(cfg.exe)
    rev = {}
    for name, va in load_symbols(cfg).items():
        rev.setdefault(va, asm.pretty(name))
    va = int(a.va, 16)
    for line in _owners(_data_map(cfg), va, va + a.size):
        print("in the data of: " + line)
    for row in range(va, va + a.size, 16):
        b = image.bytes_at(row, min(16, va + a.size - row))
        text = "".join(chr(c) if 32 <= c < 127 else "." for c in b)
        ptrs = ["+%x -> 0x%08x%s" % (k, image.u32(row + k), " <%s>" % rev[image.u32(row + k)] if image.u32(row + k) in rev else "")
                for k in range(0, len(b) - 3) if image.is_reloc(row + k)]
        name = "  <%s>" % rev[row] if row in rev else ""
        print("%08x  %-47s  %-16s%s%s" % (row, b.hex(" "), text, name, ("  " + ", ".join(ptrs)) if ptrs else ""))
    return 0


def _git_state(cfg, rev):
    """state/functions.tsv as committed at rev, for comparing a scan with a commit instead of the last scan."""
    import subprocess, tempfile
    rel = os.path.relpath(os.path.join(cfg.state, "functions.tsv"), cfg.root)
    r = subprocess.run(["git", "-C", cfg.root, "show", "%s:%s" % (rev, rel)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("ssm: cannot read %s at %s: %s" % (rel, rev, r.stderr.strip()))
    with tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False) as f:
        f.write(r.stdout)
    try:
        return read_state(f.name)
    finally:
        os.unlink(f.name)


def cmd_stop(cfg, a):
    from . import link
    bcc.prefixes_down(cfg)
    link.prefix_down(cfg)
    return 0


DASH_VALUED = ("--rewrite",)      # options whose value may start with `-` (a SPEC `-c41,-c42`)


def join_dash_values(argv):
    """`--rewrite -c41,-c42` -> `--rewrite=-c41,-c42`: argparse takes a value that starts with `-` for an option
    and refuses the spelling; joined here, every position of the option and several of it work alike."""
    out, k = [], 0
    while k < len(argv):
        x = argv[k]
        if (x in DASH_VALUED and k + 1 < len(argv) and argv[k + 1].startswith("-")
                and not argv[k + 1].startswith("--")):
            out.append("%s=%s" % (x, argv[k + 1]))
            k += 2
            continue
        out.append(x)
        k += 1
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(prog="ssm", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config")
    ap.add_argument("--build", metavar="NAME", help="the build of the game to measure against, a key of ssm.json's "
                    "`builds` (1004): its original, state directory, link order, scratch and `//@NAME 0xVA` markers; "
                    "default: SSM_BUILD, else the default build")
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("tu"); p.add_argument("file"); p.add_argument("--watch", action="store_true")
    p.add_argument("--all", action="store_true", help="list matching functions too")
    p = sub.add_parser("diff"); p.add_argument("file"); p.add_argument("what")
    p.add_argument("--at"); p.add_argument("--context", type=int, default=3); p.add_argument("--max", type=int, default=3)
    p.add_argument("--summary", action="store_true", help="the score lines only")
    p.add_argument("--class", dest="cls", action="store_true",
                   help="what kind of difference it is, with the evidence: the shape distance, the wall (calls, branches, "
                        "registers, spills, referents, order), the effective match (renaming, operand swaps, moved "
                        "instructions, or a different computation), the computations, the jump tables' case-to-arm mapping")
    p.add_argument("--layout", action="store_true", help="diff with stack offsets, labels and addresses taken out")
    p.add_argument("--hunks", type=int, default=0, metavar="N", help="show N hunks (default %d)" % DIFF_HUNKS)
    p.add_argument("--full", action="store_true", help="show every hunk")
    p.add_argument("--arms", action="store_true", help="compare a switch one case arm at a time")
    p.add_argument("--arm", type=int, metavar="CASE", help="the layout-blind diff of the arm this case value reaches")
    p.add_argument("--unscheduled", action="store_true",
                   help="also ours compiled with `#pragma option -O-S` above the function (the scheduler off: the code "
                        "generator's order) against the original, and each hunk of the normal diff read with it: "
                        "emission (the unscheduled code has ours's order there) or the scheduler (it has another)")
    p.add_argument("--flow", action="store_true",
                   help="whether ours computes what the original computes (BSim feature hashes by `kuna signatures`, ours "
                        "signed at the original's address): the values one side computes and the other does not or computes "
                        "a different number of times, the blocks one side has, or `same computation` and the class")
    p = sub.add_parser("scan"); p.add_argument("-j", "--jobs", type=int); p.add_argument("--force", action="store_true")
    p.add_argument("--check", action="store_true", help="write nothing; exit 1 if a matched function no longer matches")
    p.add_argument("--quick", action="store_true",
                   help="check only the files changed since state/ was last written; fast, writes nothing")
    p.add_argument("--accept", action="store_true", help="record the new state even though something regressed")
    p.add_argument("--out", metavar="DIR", help="with --check: also write the would-be state files to DIR (not state/)")
    p.add_argument("--show-failed", type=int, default=10)
    p.add_argument("--base", metavar="REV", help="compare with state/ as committed at REV (e.g. HEAD), not with the last scan")
    p = sub.add_parser("try", help="compile variants of a function and rank them; the source is not touched")
    p.add_argument("file"); p.add_argument("what")
    p.add_argument("--sub", nargs=2, action="append", metavar=("OLD", "NEW"), help="one variant: replace OLD (must occur once in the file) by NEW")
    p.add_argument("--alt", nargs="+", action="append", metavar="TEXT",
                   help="a position: OLD then one or more alternatives; several --alt give every combination (a grid)")
    p.add_argument("--variants", metavar="FILE", action="append", help="variants file: `== label`, then <<<< old ==== new "
                   "[|||| new2] >>>> blocks; repeat for several (a label two files share is prefixed `file.txt:label`)")
    p.add_argument("--each", nargs=2, metavar=("REGEX", "REPL"), help="one variant per match of REGEX in the function, that match replaced by REPL (\\1 for groups)")
    p.add_argument("--probe", action="store_true", help="`(void) x;` for each variable in turn: one that matches is used once "
                   "more in the original; and `(void) &x;` after each declaration: one that raises the score is a variable "
                   "whose address the original takes (a locator, never applied)")
    p.add_argument("--probe-accessor", action="store_true", help="each direct access to another object's member "
                   "through an injected one-line inline (get, set, element): one that raises the score says the original "
                   "went through the class's inline there; a locator, never applied")
    p.add_argument("--probe-address", action="store_true", help="only the `(void) &x;` address probes of --probe")
    p.add_argument("--with", dest="with_", action="append", metavar="ALTFILE",
                   help="a whole alternative version of the file (written any way you like); repeat for several")
    p.add_argument("--within", metavar="FIRST-LAST", help="look for OLD only in these source lines (the function); with "
                   "--shapes: only the rewrites whose changed lines all lie in them (--climb too, the range followed "
                   "through each step's moved lines)")
    p.add_argument("--combine", action="store_true", help="also try the variants together, in every combination")
    p.add_argument("--permute", metavar="FIRST-LAST", help="every order of these source lines (2 to 6 whole statements)")
    p.add_argument("--at", metavar="0xVA"); p.add_argument("-n", type=int, default=30); p.add_argument("-j", "--jobs", type=int)
    p.add_argument("--apply", metavar="LABEL", help="write this variant (its label, or its number in input order) to the file")
    p.add_argument("--show", type=int, metavar="N",
                   help="after the ranking, the instruction diff of variant N (the # column; 0 = as it is), as `ssm diff` prints it")
    p.add_argument("--layout", action="store_true", help="with --show: the diff with stack offsets, labels and addresses taken out")
    p.add_argument("--hunks", type=int, default=0, metavar="K", help="with --show: show K hunks (default %d)" % DIFF_HUNKS)
    p.add_argument("--full", action="store_true", help="with --show: every hunk")
    p.add_argument("--context", type=int, default=3, help="with --show: lines of context")
    p.add_argument("--live", type=int, metavar="N",
                   help="after the ranking, variant N's `ssm live` listing (registers per statement, weights, slots)")
    p.add_argument("--shapes", nargs="?", const="all", metavar="KIND,...",
                   help="generate the function's equivalent source forms: ifchain, earlyret, ternary, structcopy, "
                        "compound, loopvar, decl, cache, inttype, retternary, loopform, emptysize, indexwalk, asgncond, "
                        "onceuse, swapstmt, splitasgn, commute, chainasgn, splitvar, mergevar, movetouse, callternary, "
                        "retvar, elsereturn and the rest of `shapes.DEFAULT` (`all`, the default); `sweep` adds the kinds "
                        "that may change meaning (cacheunsafe, swapunsafe: check the result by hand); the kinds measured "
                        "byte-identical on this compiler (`shapes.INERT`) and the locators (`shapes.LOCATORS`, never "
                        "applied) only by name")
    p.add_argument("--depth", type=int, default=1, choices=(1, 2, 3),
                   help="with --shapes: also the best single variants two (and three) at a time")
    p.add_argument("--climb", action="store_true",
                   help="with --shapes: apply the best single rewrite, generate again on the result, repeat while the "
                        "layout-blind score rises; prints the chain (`--apply climb` writes the result)")
    p.add_argument("--budget", type=int, metavar="N", help="with --climb: at most N compiles in all (seeds, steps, walks, "
                   "minimising)")
    p.add_argument("--patience", type=int, metavar="N", help="with --climb: stop after N compiles without a better body")
    p.add_argument("--walks", type=int, default=0, metavar="N",
                   help="with --climb: after the steps stall, N compiles of random walks from the seeds (keep probability 0.6)")
    p.add_argument("--metropolis", type=float, metavar="T",
                   help="with --walks: accept a worse body with probability exp(-delta / T) instead of the permuter's walk")
    p.add_argument("--occupancy", action="store_true",
                   help="with --climb: order bodies that tie on the counts by register occupancy (`ssm live --against`)")
    p.add_argument("--seed", metavar="CHAIN.txt", help="with --climb: also start from this chain file (a previous best)")
    p.add_argument("--chain-out", metavar="FILE", help="with --climb: write the minimal chain as a variants file "
                   "(`ssm try FILE NAME --variants FILE --apply min` applies it)")
    p.add_argument("--beam", type=int, default=1, metavar="K",
                   help="with --climb: keep the K best bodies at each step (neutral steps that lower the graded distance "
                        "or bring the length closer count), up to 4 steps, at most %d compiles a step" % 160)
    p.add_argument("--text", metavar="ALTFILE",
                   help="take the file's text from ALTFILE, or from a revision (`--text HEAD~3`: the file as committed "
                        "there), and try variants of that; compiled in the real file's place, which is not changed")
    p = sub.add_parser("sweep", help="try one rewrite at every site in the functions that do not match yet")
    p.add_argument("rule", nargs="*", help="a rule name from lessons/rules.tsv, or REGEX REPL")
    p.add_argument("--list", action="store_true"); p.add_argument("--module", help="only files whose name contains this")
    p.add_argument("--apply", action="store_true", help="write the rewrites that help into the source")
    p.add_argument("--max-sites", type=int, default=60, help="per file"); p.add_argument("-n", type=int, default=40)
    p.add_argument("-j", "--jobs", type=int)
    p = sub.add_parser("live", help="what the compiler kept in which register after each statement (bcc32 -S)")
    p.add_argument("file"); p.add_argument("what", help="a function name, or parts of one")
    p.add_argument("--code", action="store_true", help="the instructions too")
    p.add_argument("--sub", nargs=2, action="append", metavar=("OLD", "NEW"),
                   help="the listing of a variant: OLD (once in the file, or in the function's lines) replaced by NEW; "
                        "repeat for several, applied together; the file is not changed")
    p.add_argument("--variants", metavar="FILE", action="append", help="a variants file as `ssm try` reads it (repeat for "
                   "several); --pick names the variant")
    p.add_argument("--pick", metavar="LABEL", help="with --variants: the variant's label (a grid's: \"label ab\") or number")
    p.add_argument("--with", dest="with_", metavar="ALTFILE", help="a whole alternative version of the file")
    p.add_argument("--within", metavar="FIRST-LAST", help="with --sub: look for OLD only in these source lines")
    p.add_argument("--text", dest="text_rev", metavar="REV|ALTFILE",
                   help="the file's text as committed at REV (or ALTFILE's), compiled in the real file's place; --sub "
                        "applies to it")
    p.add_argument("--scope", action="store_true",
                   help="only the `scope labels:` section: each label of our listing that no jump targets (a declaring "
                        "block's start or end: the scheduler moves nothing across it), its source line and construct, "
                        "and where the original's order crosses it (the label is not in the original), or a window "
                        "of ours the scheduler reordered where the original kept source order (it may have a label)")
    p.add_argument("--against", action="store_true",
                   help="per statement, the original's register for each occupant, from the instructions the "
                        "register-blind alignment pairs (`original: EBX = e [ours ECX]`); a register of the "
                        "original that holds what ours keeps in a stack slot, and the reverse; temporaries in "
                        "another register (`inside:`); the same instructions in another order (`order:`)")
    p = sub.add_parser("alloc", help="the register allocator's own table for a function (bcc32 under a debugger)")
    p.add_argument("file"); p.add_argument("what", help="a function name, or parts of one")
    p.add_argument("--against", action="store_true",
                   help="beside each candidate, the original's register (as `ssm live --against` pairs them)")
    p.add_argument("--solve", action="store_true",
                   help="rewrite the sorted table in the compiler's memory (one candidate moved, or taken out; then "
                        "pairs), score each object as `ssm try` does, and say which priorities give the original")
    p.add_argument("--sub", nargs=2, action="append", metavar=("OLD", "NEW"),
                   help="the table of a variant (as `ssm live --sub`); the file is not changed")
    p.add_argument("--scratch", action="store_true",
                   help="the scratch registers instead of the table: every request of the code generator's picker "
                        "(0x412464) in code order, compiled with -O-S (the same picks, before the scheduler), with the "
                        "round before and after, the instruction that uses it, its source line and the original's "
                        "register there; then the first request where ours and the original part and what the round "
                        "says about it (a candidate to name, one request more or fewer, a restart), and the later "
                        "independent ones (reference/BCC32-ALLOCATOR.md, \"The scratch registers\"); NAME `*`: every "
                        "request of every function of the file checked against the rule")
    p.add_argument("--sched", action="store_true",
                   help="with --scratch '*': the Pentium scheduler on (the picks are the same; the check of that)")
    p.add_argument("--frame", action="store_true",
                   help="the stack frame instead of the table: every home in allocation order (its offset, size, record, "
                        "why it lives in memory: address-taken, an aggregate, a float, an evicted candidate, BELOW THE CUT), "
                        "the expression temporaries (depth, size, lines), the frame's total, each beside the original's "
                        "offset (as `ssm live --against` pairs them); then the first slot where the layouts part and what "
                        "it means (reference/BCC32-ALLOCATOR.md, \"The frame (stack slots)\")")
    p.add_argument("--source", action="store_true",
                   help="search the source for a target table: combinations of weight-only rewrites (elsebreak, "
                        "elsereturn, earlyret, gatenest, reversecond, forwhile, zeroinit, mergevar, splitcounter, bodydecl, "
                        "...) scored by the live model (no compile; the compiler's table is the base, the model's difference "
                        "the change), kept while they move the target's entries toward it and change no other ordering; the "
                        "best --compile K compiled; the target from --target, --target-from-rewrite or (with --solve) "
                        "--solve's answer; nothing applied (ssm/wsolve.py)")
    p.add_argument("--target", metavar="T",
                   help="with --source: the table wanted, a comma list (all of them; `|` between lists: any): `X>Y` X "
                        "above Y, `X<Y` below, `X>@P` above position P, `X<@P` at P or below, `X@P` at P, `-X` out of the "
                        "colouring, `+N@P` N entries more at P (a pad's source); X a name with one entry, cN or @tempK: "
                        "'self>n', 'clientId>message,mode<@3', 'c56<c58|+1@30' (one that starts with `-`: "
                        "`--target=-c56`)")
    p.add_argument("--target-from-rewrite", metavar="SPEC",
                   help="with --source: the target is the table a --rewrite SPEC gives (one that scored MATCH): every "
                        "ordering it changes, nothing else; a SPEC that starts with `-` goes after `=`: "
                        "`--target-from-rewrite=-c104,-c56`")
    p.add_argument("--depth", type=int, help="with --source: rewrites combined at most (default 4)")
    p.add_argument("--compile", type=int, help="with --source: this many best combinations compiled (default 12)")
    p.add_argument("--beam", type=int, help="with --source: combinations kept per depth (default 300)")
    p.add_argument("--model-budget", type=int, help="with --source: model evaluations at most (default 60000)")
    p.add_argument("--loose", action="store_true",
                   help="with --source: keep combinations that also change orderings the target does not name")
    p.add_argument("--chain-out", metavar="F", help="with --source: the best combination as a variants file "
                                                    "(`ssm try FILE NAME --variants F --apply solve-source`)")
    p.add_argument("--source-rewrites", action="store_true",
                   help="with --solve: the search before --target (one rewrite of every shape kind at a time that moves "
                        "the answer's candidates' counts, compiled and ranked; the best written as a variants file)")
    p.add_argument("--out", metavar="DIR", help="with --source-rewrites: where the variants file goes (default: the scratch directory)")
    p.add_argument("--limit", type=int, default=400, help="with --solve: at most this many compiles")
    p.add_argument("--solve-budget", type=int, metavar="N",
                   help="with --solve: the bound for large tables: the original's registers are paired first (as "
                        "--against), the changes about candidates whose register differs and their neighbours in priority "
                        "order go first, at most N compiles (a quarter kept for pairs once a single change improves); each better change is printed as "
                        "`best so far` as it is found")
    p.add_argument("--table", action="store_true",
                   help="the table in creation order: each entry's creation index (cN) and how it was made (loop pass, "
                        "record list, counting), weight, rank after the sort, the cut at 31, its register and the "
                        "original's; the tie group the cut falls in, in creation order; a full table's records with no "
                        "entry; each named candidate's weight chain by the live model (case arm of k, if, loop)")
    p.add_argument("--rewrite", action="append", metavar="SPEC",
                   help="the sorted table rewritten in the debugged compiler, the object scored (several allowed, each "
                        "scored): SPEC is a comma list of items: `cN` or a NAME (the new first positions, in order), "
                        "`cN@P` (to position P), `-cN` / `-NAME` (out: just below the cut), `pad@P` (one entry more at P "
                        "that takes no register: the entries from P on move one place down, the cut by one); proves a "
                        "target table before the source is sought.  A SPEC may start with `-`: `--rewrite -c41,-c42` "
                        "and `--rewrite=-c41,-c42` are the same")
    p.add_argument("--cut", action="store_true",
                   help="the cut test in one batch: every positive entry inside the 31-entry cut taken out alone (`-cN`), "
                        "one and two pads at the head, the middle and the cut's last place, and the first entries below "
                        "the cut brought in at its last place, each compiled and scored; says ONE ENTRY FEWER / MORE / A "
                        "TIE when any of a group gives MATCH (else the best three), then the merge candidates from the "
                        "ranges log: pairs of locals of one type whose lives are apart (one register first), sibling "
                        "loops' counters, a first parameter cast once into a local (a member function); writes the pairs "
                        "as hints `ssm try --shapes samereg` takes first.  Stops at once when the cut does not bind (-j: "
                        "compiles at once, default 4)")
    p.add_argument("--propose", action="store_true",
                   help="from the frame log and the paired instructions: the records the original keeps in registers "
                        "that ours homes (in) and the reverse (out), as --rewrite SPECs, each run: one from the strong "
                        "evidence (two uses or more, a slot's loads followed to their use), one adding the single uses "
                        "(a slot stored once and loaded once: weaker); outs that are the last above the cut as pads")
    p.add_argument("--ranges", action="store_true",
                   help="the colouring's input under the debugger: each entry's live range in source lines, conflicts, "
                        "constraint word (registers refused, demand), its register beside the model's and the original's, "
                        "and why the first one that differs from the original's got its register")
    p.add_argument("--text", dest="text_rev", metavar="REV|ALTFILE",
                   help="the file's text as committed at REV (or ALTFILE's), compiled in the real file's place; --sub "
                        "applies to it")
    p.add_argument("--with", dest="with_", metavar="ALTFILE", help="a whole alternative version of the file")
    p.add_argument("--variants", metavar="FILE", action="append", help="a variants file as `ssm try` reads it (repeat for "
                   "several); --pick names the variant whose table (or log, in every mode) is shown; the file is not "
                   "changed")
    p.add_argument("--pick", metavar="LABEL", help="with --variants: the variant's label (a grid's: \"label ab\") or number")
    p.add_argument("--within", metavar="FIRST-LAST", help="with --sub: look for OLD only in these source lines")
    p.add_argument("--show", type=int, metavar="N", help="with --rewrite: print the diff of SPEC N (0: as it is)")
    p.add_argument("--layout", action="store_true", help="with --show: the layout-blind diff")
    p.add_argument("--hunks", type=int, help="with --show: this many hunks (default 6)")
    p.add_argument("-n", type=int, default=8, help="with --solve: list this many best changes")
    p.add_argument("-j", "--jobs", type=int)
    p = sub.add_parser("similar", help="the matched functions whose original code is most like an open function's "
                                       "(the original's code on both sides), and the runs of instructions it shares with them")
    p.add_argument("file"); p.add_argument("what", help="a function of FILE by name, or its address (0xVA)")
    p.add_argument("-n", type=int, default=5, help="this many most similar matched functions")
    p.add_argument("--min-run", type=int, default=8, help="list shared runs of at least this many instructions (6 or more)")
    p.add_argument("--runs", type=int, default=15, help="list at most this many shared runs")
    p.add_argument("--by", choices=("runs", "features", "both", "flow"), default="both",
                   help="rank by shared rare runs, by the register- and order-blind feature bags, or list both top lists; "
                        "`flow`: by the rare expression features (BSim hashes by `kuna signatures`) a matched function "
                        "computes too, each with the source lines that compute it there")
    p = sub.add_parser("lesson", help="with text: add a line to the shared inbox; without: print the inbox")
    p.add_argument("text", nargs="*")
    p = sub.add_parser("next"); p.add_argument("-n", type=int, default=20); p.add_argument("--module")
    p.add_argument("--classes", nargs="?", const="-", metavar="OUT.tsv",
                   help="classify every open DIFF function (`ssm diff --class` for each, from the cached objects) and print "
                        "the totals and the allocation-only functions; with a path, write the table there")
    p.add_argument("--flow", nargs="?", const="-", metavar="OUT.tsv",
                   help="for every open DIFF function, whether ours computes what the original computes (`ssm diff "
                        "--flow` for each): the counts, and the top differences in words; with a path, write the table")
    p = sub.add_parser("target"); p.add_argument("va"); p.add_argument("size", type=lambda v: int(v, 0), nargs="?", default=96)
    p = sub.add_parser("data"); p.add_argument("va", help="0xVA: the original's data there; FILE.cpp: this file's data beside the original's")
    p.add_argument("size", type=lambda v: int(v, 0), nargs="?", default=64); p.add_argument("--all", action="store_true")
    p.add_argument("--why", nargs="?", const="", metavar="ALTFILE",
                   help="each item of _DATA with the line (and include chain) that emitted it, beside the original's; ALTFILE: of that version of the file")
    sub.add_parser("stop", help="stop the compile workers' wineservers")
    p = sub.add_parser("outline", help="a file's top-level items in source order, with address and verdict")
    p.add_argument("file"); p.add_argument("--json", action="store_true")
    p.add_argument("--order", action="store_true", help="print the `ssm move FILE FILE` commands that put it in address order")
    p.add_argument("--placement", action="store_true", help="only the items not at their place inside the module "
                   "(with --emitted: the virtual segments among them; with --json: as JSON)")
    p.add_argument("--emitted", action="store_true", help="instead: the code its object emits besides its own functions "
                   "(header and compiler-generated functions, template instances), with size, address and verdict")
    p = sub.add_parser("map", help="what of ours sits in a range of the original, in address order")
    p.add_argument("lo"); p.add_argument("hi")
    p.add_argument("--fresh", action="store_true", help="from a whole-tree scan now (about 25 s), not state/ plus the files changed since")
    p.add_argument("-j", "--jobs", type=int)
    p = sub.add_parser("move", help="move whole functions to another file (or, SRC = DEST, to their place in one), in address order, and check")
    p.add_argument("src"); p.add_argument("dest")
    p.add_argument("what", nargs="+", metavar="NAME", help="function names (as `ssm tu` prints them), 0xVA, or 0xLO-0xHI (inclusive)")
    p.add_argument("--with", dest="with_", nargs="+", metavar="NAME",
                   help="also carry these file-local items (static helpers, macros, types, statics), each before the first moved "
                        "function that uses it; copied when SRC still uses it")
    p.add_argument("--after", metavar="NAME", help="put them after this function of DEST (a name or 0xVA) instead of in address order")
    p.add_argument("--at-end", action="store_true", help="put them at the end of DEST instead of in address order")
    p.add_argument("--dry-run", action="store_true", help="print the plan and the resulting outlines; write nothing")
    p = sub.add_parser("link", help="link the cached objects with ilink32 in link.order's order into a PE (not into the repository)")
    p.add_argument("--out", metavar="DIR", help="where the exe, map and ilink32 log go (default: link/ in the checkout's scratch)")
    p.add_argument("--derive-order", action="store_true", help="(re)write link.order from state/ first, keeping hand-edited lines")
    p.add_argument("--no-stamp", action="store_true", help="leave the time stamps and uninitialised fields as ilink32 "
                   "wrote them (by default they are set to the original's values: ssm/stamp.py)")
    p.add_argument("--full", action="store_true", help="list every unresolved external, duplicate and pulled member")
    p.add_argument("--state", metavar="DIR", help="derive from DIR (what `ssm scan --check --out DIR` wrote), not state/")
    p.add_argument("-j", "--jobs", type=int)
    p = sub.add_parser("image", help="the linked PE beside the original: headers, imports, resources, module layout, bytes")
    p.add_argument("exe", nargs="?", help="a linked PE (default: the last `ssm link` output); with --why, the module")
    p.add_argument("--full", action="store_true", help="every module with a size difference, every differing field")
    p.add_argument("--why", action="store_true", help="with a MODULE (source path or link.order key) in place of EXE: that "
                   "module's size difference in _TEXT, _DATA and _BSS, item by item")
    p.add_argument("--seg", choices=["_TEXT", "_DATA", "_BSS"], help="with --why: that segment's account only")
    p.add_argument("--relocs", action="store_true", help="the relocation blocks whose entries stand in another order "
                   "than the original's and what that order says per module (with a MODULE in place of EXE: its "
                   "findings and its blocks side by side)")
    p.add_argument("--one", action="append", metavar="A,B,..", help="with --relocs: predict our table with these "
                   "externals (linker names, `_g_x`) as ONE target, as if one object; repeatable (each list one "
                   "target); prints the blocks that differ from the original's as linked and with them joined")
    p.add_argument("--functions", action="store_true", help="every function and virtual segment not at its place "
                   "INSIDE its module (with a MODULE in place of EXE: that module's items, all), with cause and fix; "
                   "the totals per cause, the byte accounts of .text and .data at the modules' original addresses, a TSV")
    p.add_argument("--out", metavar="TSV", help="with --functions: where the TSV goes (default: functions.tsv beside the link)")
    p.add_argument("--state", metavar="DIR", help="read the original's module places from DIR, not state/: the directory "
                   "`ssm scan --check --out DIR` wrote, so uncommitted work can be measured")
    p = sub.add_parser("after", help="compile FILE alone and after PRED in one bcc32 run: what changes, and whether "
                       "ssm.json's `after` may list the pair")
    p.add_argument("file"); p.add_argument("pred")
    p.add_argument("--write", action="store_true", help="add the pair to ssm.json's `after` when the rule accepts it")
    a = ap.parse_args(join_dash_values(sys.argv[1:] if argv is None else argv))
    if a.build:
        os.environ["SSM_BUILD"] = a.build              # the pools' processes read it as this one does
    cfg = Config(a.config)
    from . import units, link, image
    # a source named from src/ (`game/code/main.cpp`) is the file under src/; a name that is neither a
    # file nor an address is refused here, not by a traceback further on
    for attr in {"tu": ["file"], "diff": ["file"], "try": ["file"], "outline": ["file"], "data": ["va"], "after": ["file", "pred"],
                 "move": ["src", "dest"]}.get(a.cmd, []):
        v = getattr(a, attr, None)
        if not v or os.path.exists(v):
            continue
        if os.path.exists(os.path.join(cfg.src, v)):
            setattr(a, attr, os.path.join(cfg.src, v))
        elif attr == "data" or a.cmd == "data":
            try:
                int(v, 16)
            except ValueError:
                print("ssm data: %s is neither an address (0xVA) nor a file (a path, or one under src/)" % v)
                return 2
        elif not (a.cmd == "move" and attr == "dest"):      # move may create its destination
            print("ssm %s: no such file: %s (a path, or one under src/)" % (a.cmd, v))
            return 2
    return {"tu": cmd_tu, "diff": cmd_diff, "try": cmd_try, "lesson": cmd_lesson, "live": live.cmd_live, "alloc": alloc.cmd_alloc, "similar": _similar, "sweep": cmd_sweep, "scan": cmd_scan, "next": cmd_next, "target": cmd_target,
            "data": cmd_data, "stop": cmd_stop, "outline": units.cmd_outline, "map": units.cmd_map,
            "move": units.cmd_move, "link": link.cmd_link, "image": image.cmd_image,
            "after": lambda c, a_: after.cmd(c, a_, label_of, load_symbols)}[a.cmd](cfg, a)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except BrokenPipeError:                            # piped into `head`
        sys.exit(0)
