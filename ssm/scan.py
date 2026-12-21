"""Whole-tree scan: load objects in parallel, search, resolve, summarise."""
import os
import time
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

from . import bcc, omf, pe
from .match import Resolver, split_units, search, coverage, claimed, attach_lines, MATCH, REF, DIFF, LOST, EXTRA, UNUSED

_IMG = None
_ROOT = None
_SOURCES = {}


def _init(exe, root=None, sources=None):
    global _IMG, _ROOT, _SOURCES
    _IMG = pe.Image(exe)
    _ROOT = root
    _SOURCES = sources or {}


def _resolver(label):
    """Compiler-recorded file name -> host path, for one object."""
    src = _SOURCES.get(label)

    def resolve(name):
        n = name.replace("\\", "/")
        if len(n) > 2 and n[1] == ":":
            return n[2:] if n[0] in "zZ" else None
        if src and os.path.basename(n).lower() == os.path.basename(src).lower():
            return src
        return os.path.join(os.path.dirname(os.path.dirname(src)), n) if src else None
    return resolve


def _load(path):
    out = []
    try:
        objs = omf.load(path)
    except Exception as e:                       # a malformed object is reported, never fatal
        return path, repr(e), []
    for o in objs:
        if _ROOT and not o.member and path.startswith(_ROOT + os.sep):
            o.member = os.path.splitext(os.path.relpath(path, _ROOT))[0]      # label = source path, no extension
        if not o.member or path.lower().endswith(".obj"):
            o.exact = bcc.load_procs(path, o)
        # a member of a prebuilt library (or an object nobody compiles here, c0w32.obj): its bytes are fixed
        o.prebuilt = path.lower().endswith(".lib") or bool(_ROOT and not path.startswith(_ROOT + os.sep))
        units = split_units(o)
        attach_lines(o, units, _resolver(o.label))
        for u in units:
            u.cands = search(_IMG, u)
        out.append((o, units))
    return path, None, out


def collect(paths):
    files = []
    for p in paths:
        if os.path.isdir(p):
            for root, _, names in os.walk(p):
                files += [os.path.join(root, n) for n in names if n.lower().endswith((".obj", ".lib"))]
        else:
            files.append(p)
    return sorted(files)


def load_starts(path):
    """Original function starts from a text file (one hex address per line), sorted; [] without one."""
    if not path or not os.path.exists(path):
        return []
    with open(path) as f:
        return sorted({int(l.split()[0], 16) for l in f if l.strip() and not l.startswith("#")})


class LinkOrder:
    """The modules `link.order` names, in link order, and each scanned object's module key: what `ssm link`
    links.  `pos(obj)`: the object's place in link order, None when the link does not link it (a library
    member link.order does not name, a source it does not list)."""

    def __init__(self, cfg, pathkey):
        from . import link
        p = cfg.order
        self.index = {}
        if os.path.exists(p):
            for key, _, _ in link.parse_order(p):
                if key and ":" in key:
                    lib, mem = key.split(":", 1)
                    key = "%s:%s" % (lib.lower(), mem)
                if key and key not in self.index:
                    self.index[key] = len(self.index)
        self.pathkey = pathkey
        self.runtime = {os.path.basename(p).lower() for p, rt in link.libraries(cfg) if rt}

    def staged(self, o):
        """True for an object the link stages (a source's, an assembled or prebuilt one, a prebuilt library's
        member link.order names, the startup object); a runtime member is searched by ilink32 itself."""
        k = self.key(o)
        return self.pos(o) is not None and not (":" in k and k.split(":", 1)[0] in self.runtime)

    def __bool__(self):
        return bool(self.index)

    def key(self, o):
        k = self.pathkey.get(os.path.normpath(o.path))
        if k is None and o.member and o.path.lower().endswith(".lib"):
            k = "%s:%s" % (os.path.basename(o.path).lower(), o.member)
        return k

    def pos(self, o):
        k = self.key(o)
        if k is None:
            return None
        i = self.index.get(k)
        if i is None and ":" not in k and k.lower().endswith(".cpp"):
            i = len(self.index)                        # a source link.order does not list yet: linked, last
        return i


def whole(cfg, objs, jobs=None, image=None, sources=None):
    """The whole-tree scan (`ssm scan`): the sources' objects `objs`, the assembled and prebuilt objects
    link.order names, the libraries, judged together with the link order.  -> (scan result, [(link.order
    key, why it is not scanned)])."""
    from . import link
    extra, left = link.order_objects(cfg)
    pathkey = {os.path.normpath(cfg.obj_for(s)): link._rel(cfg, s) for s in cfg.sources()}
    pathkey.update({os.path.normpath(p): k for k, p in extra.items()})
    pathkey[os.path.normpath(link.startup(cfg))] = "c0w32.obj"
    paths, seen = [], set()
    for p in list(objs) + sorted(extra.values()) + cfg.libs:
        if os.path.normpath(p) not in seen:
            seen.add(os.path.normpath(p))
            paths.append(p)
    res = scan(cfg.exe, paths, jobs, sources=sources, root=cfg.obj,
               image=image, starts=load_starts(cfg.functions), order=LinkOrder(cfg, pathkey))
    res["linked"] = extra
    return res, left


def scan(exe, paths, jobs=None, seeds=None, sources=None, root=None, image=None, starts=None, order=None):
    t0 = time.time()
    files = collect(paths)
    image = image or pe.Image(exe)
    units, objs, errors = [], [], []
    if len(files) <= 2:
        globals()["_IMG"], globals()["_ROOT"], globals()["_SOURCES"] = image, root, sources or {}
        loaded_all = [_load(f) for f in files]
    else:
        loaded_all = None
    with ProcessPoolExecutor(max_workers=jobs or os.cpu_count(), initializer=_init, initargs=(exe, root, sources)) as ex:
        for path, err, loaded in (loaded_all if loaded_all is not None else ex.map(_load, files, chunksize=4)):
            if err:
                errors.append((path, err))
            for o, us in loaded:
                objs.append(o)
                units += us
    t1 = time.time()
    placed = seeds.placed() if hasattr(seeds, "placed") else {}
    if hasattr(seeds, "trim"):
        seeds = seeds.trim(objs)                 # one file alone: its own functions are not taken on trust
    r = Resolver(image, units, seeds, starts, order if order else None)
    r.placed = placed                            # for display only (asm.linked): never a vote
    r.all_objs = objs                            # every object loaded, units or not: what the link defines
    r.run()
    t2 = time.time()
    return {"image": image, "units": units, "objs": objs, "resolver": r, "errors": errors,
            "times": {"load+search": t1 - t0, "resolve": t2 - t1}, "files": files}


def summary(res):
    image, units = res["image"], res["units"]
    by = Counter(u.status for u in units)
    code = [u for u in units if u.is_code]
    # one verdict per distinct function: a virtual segment appears in many objects
    sym = {}
    rank = {MATCH: 3, REF: 2, DIFF: 1, LOST: 0, EXTRA: 0, UNUSED: 0}
    for u in code:
        k = u.key
        if k not in sym or rank[u.status] > rank[sym[k].status]:
            sym[k] = u
    fn = Counter(u.status for u in sym.values())
    seen, kinds = claimed(image, units)
    cov, total = sum(seen), image.text[1] - image.text[0]
    return {"units": dict(by), "functions": dict(fn), "distinct_functions": len(sym),
            "text_bytes_matched": cov, "text_bytes": total, "pct": 100.0 * cov / total, "claimed": dict(kinds),
            "symbols": len(res["resolver"].symbols), "conflicts": len(res["resolver"].conflicts),
            "objects": len(res["objs"]), "errors": len(res["errors"]), "times": res["times"]}
