"""`ssm after FILE PRED`: does compiling FILE after PRED in one bcc32 run change FILE's verdicts?

bcc32's instruction scheduler never clears its decoded-instruction records, so a scheduling window
that does not end in a barrier reads state a longer window left, in an earlier function or an earlier
file of the same run (reference/BCC32-ALLOCATOR.md, "The state across windows, functions and files").
ssm.json's `after` lists the files the tool compiles after a predecessor (bcc.chain); a pair goes in
only on this evidence: FILE compiled alone and after PRED, every function judged as `ssm tu` judges
it, and at least one function better after PRED and none worse.
"""
import copy
import json
import os
import shutil
from collections import OrderedDict

from . import asm, bcc, match
from . import scan as scanmod

MATCH = match.MATCH
RANK = {match.MATCH: 3, match.REF: 2, match.DIFF: 1, match.LOST: 0, match.EXTRA: 0}


def with_after(cfg, src, pred):
    """cfg with FILE -> PRED as the only change to `after` (PRED None: FILE compiled alone)."""
    c = copy.copy(cfg)
    c.after = dict(cfg.after)
    c.after.pop(os.path.abspath(src), None)
    if pred:
        c.after[os.path.abspath(src)] = os.path.abspath(pred)
    return c


def compile_to(cfg, src, prefix, root, label):
    """Compile src (after whatever cfg's `after` says) into root/<label>.obj -> (object or None, log)."""
    out = os.path.join(root, label + ".obj")
    obj, log, _ = bcc.compile_pair(cfg, src, [prefix], out=out)
    return obj, log


def verdicts(cfg, src, obj, root, label, image, symbols, starts):
    """Every code unit of the object as `ssm tu` judges it -> OrderedDict name -> (status, va, same, of)."""
    res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=root, image=image, sources={label: src})
    rr = res["resolver"]
    rr.ends = starts
    out = OrderedDict()
    for u in res["units"]:
        if not u.is_code or u.sec.virtual:
            continue
        same, of = 0, 0
        if u.status == MATCH:
            same = of = -1                       # whole
        elif u.va is not None:
            try:
                d = asm.diff(image, u, u.va, rr.symbols, rr, rr.extent(u.va), 0)
                same, of = d["same"], d["orig_insns"]
            except Exception:
                pass
        k, n = u.name, 2
        while k in out:
            k, n = "%s #%d" % (u.name, n), n + 1
        out[k] = (u.status, u.va, same, of)
    return out


def score(v):
    """A verdict's place in the order better/worse: the status, then the instructions that agree."""
    st, va, same, of = v
    return (RANK.get(st, 0), 1.0 if same == -1 else (same / of if of else 0.0))


def show(v):
    st, va, same, of = v
    return st if same == -1 else ("%s %d/%d" % (st, same, of) if of else st)


def compare(alone, after):
    """-> (rows of (name, alone verdict or None, after verdict or None, +1 better / -1 worse / 0), accept)."""
    rows = []
    for k in list(alone) + [k for k in after if k not in alone]:
        a, b = alone.get(k), after.get(k)
        if a is not None and b is not None and a == b:
            continue
        if a is None or b is None:
            way = 0
        else:
            way = (score(b) > score(a)) - (score(b) < score(a))
        if a is not None and b is not None and way == 0 and a[:2] == b[:2]:
            continue
        rows.append((k, a, b, way))
    better = sum(1 for r in rows if r[3] > 0)
    worse = sum(1 for r in rows if r[3] < 0 or r[1] is None or r[2] is None)
    return rows, better > 0 and worse == 0


def evidence(cfg, src, pred, prefix, image, symbols, starts, label_of, work=None, alone_obj=None):
    """FILE alone and after PRED -> (rows, accept, error or None).  `alone_obj`: an object of FILE
    compiled alone already (the scan's cache), else it is compiled here."""
    label = label_of(cfg, src)
    work = work or os.path.join(cfg.work, "after", "%d" % os.getpid())
    roots = {w: os.path.join(work, w) for w in ("alone", "after")}
    for r in roots.values():
        shutil.rmtree(r, ignore_errors=True)
    if alone_obj:
        o_alone = os.path.join(roots["alone"], label + ".obj")
        os.makedirs(os.path.dirname(o_alone), exist_ok=True)
        shutil.copy(alone_obj, o_alone)
        if os.path.exists(alone_obj + ".procs"):
            shutil.copy(alone_obj + ".procs", o_alone + ".procs")
        log = ""
    else:
        o_alone, log = compile_to(with_after(cfg, src, None), src, prefix, roots["alone"], label)
    if o_alone is None:
        return [], False, "alone: " + (log.strip() or "compile failed")
    o_after, log = compile_to(with_after(cfg, src, pred), src, prefix, roots["after"], label)
    if o_after is None:
        return [], False, "after: " + (log.strip() or "compile failed")
    match.forget_files()
    a = verdicts(cfg, src, o_alone, roots["alone"], label, image, symbols, starts)
    b = verdicts(cfg, src, o_after, roots["after"], label, image, symbols, starts)
    rows, accept = compare(a, b)
    for r in roots.values():
        shutil.rmtree(r, ignore_errors=True)
    return rows, accept, None


def report(rows, accept, src_label, pred_label):
    out = []
    for name, a, b, way in rows:
        out.append("  %-6s %-10s %-14s -> %-14s %s" % ({1: "better", -1: "WORSE", 0: "?"}[way],
                                                      "0x%08x" % (a or b)[1] if (a or b)[1] else "-",
                                                      show(a) if a else "(absent)", show(b) if b else "(absent)",
                                                      asm.pretty(name)))
    if not rows:
        out.append("  no function of %s changes when it is compiled after %s" % (src_label, pred_label))
    better = sum(1 for r in rows if r[3] > 0)
    worse = len(rows) - better
    out.append("%s after %s: %d better, %d worse or not comparable: %s" % (
        src_label, pred_label, better, worse, "accept" if accept else "reject"))
    return out


def write_pair(cfg, src, pred):
    """Add FILE -> PRED to ssm.json's `after`, keeping the file's layout (json, indent 1)."""
    with open(cfg.path) as f:
        c = json.load(f, object_pairs_hook=OrderedDict)
    after = c.get("after", OrderedDict())
    after[os.path.relpath(os.path.abspath(src), cfg.src)] = os.path.relpath(os.path.abspath(pred), cfg.src)
    if "after" not in c:
        items = list(c.items())
        k = next((i for i, (n, _) in enumerate(items) if n == "exclude"), len(items))
        items.insert(k, ("after", after))
        c = OrderedDict(items)
    else:
        c["after"] = after
    with open(cfg.path, "w") as f:
        json.dump(c, f, indent=1)
        f.write("")


def cmd(cfg, a, label_of, load_symbols):
    src, pred = os.path.abspath(a.file), os.path.abspath(a.pred)
    for p in (src, pred):
        if not os.path.exists(p):
            print("ssm after: %s does not exist" % p)
            return 2
    trial = with_after(cfg, src, pred)
    try:
        bcc.chain(trial, src)
    except SystemExit as e:
        print("ssm after: %s" % e)
        return 2
    prefix = bcc.prefix_up(cfg, bcc.lane_prefix(0))
    image = scanmod.pe.Image(cfg.exe)
    rows, accept, err = evidence(cfg, src, pred, prefix, image, load_symbols(cfg), scanmod.load_starts(cfg.functions),
                                 label_of)
    if err:
        print("ssm after: " + err)
        return 2
    sl, pl = os.path.relpath(src, cfg.src), os.path.relpath(pred, cfg.src)
    if cfg.after.get(src) not in (None, pred):
        print("note: ssm.json has %s after %s now" % (sl, os.path.relpath(cfg.after[src], cfg.src)))
    print("\n".join(report(rows, accept, sl, pl)))
    if a.write:
        if not accept:
            print("not written: the rule is at least one function better and none worse")
            return 1
        write_pair(cfg, src, pred)
        print("written to %s: %s after %s" % (os.path.basename(cfg.path), sl, pl))
    return 0 if accept else 1
