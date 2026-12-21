"""`ssm link`: the cached objects linked into a PE by Borland's own ilink32, in the original's module order.

The order comes from `link.order` at the repository root: one module per line, in link order.

    c0w32.obj                     the startup object (BC5/LIB), always first
    game/code/main.cpp            a source under src/: its cached object (compiled first if stale)
    game/code/stdlib.asm          an assembly source under src/: assembled with TASM32 into the same cache
    engine/Ml/obj/rbobj/x.obj     a prebuilt object under src/, as it is
    rbml.lib:m_trig.asm           a member of one of ssm.json's prebuilt libraries, taken out and staged as an object
    cw32mt.lib:memchr.ASM         a member of the runtime library: not staged (ilink32 searches the library
                                  itself); the line says where the original has it

`#` starts a comment.  Lines starting `##`, and a trailing `# 0xVA` or `# no address`, are written by
`ssm link --derive-order` and rewritten by it; every other line and comment is kept where it stands
(after the module line it follows).

Resources: the .rc scripts of ssm.json's `resources` list, compiled by brcc32 into the object cache
(`compile_rc`) and given to ilink32 in that order, which does not decide the result: ilink32 sorts
the resource directory and lays the data out in its order.

Objects are staged under fixed-width names (c:\\l\\NNNN.obj): ilink32 reorders objects depending on
the total length of the names it is given, and with names of one length the response file's order holds.
Everything runs in a private wine prefix under the checkout's scratch (`<work>/link/wine-0`); the
staging is deleted after the run and the prefix's wineserver stopped.
"""
import collections
import fcntl
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import time

from . import bcc, omf

ORDER = "link.order"
# stable build: -S:0x2000000 = 32 MB stack reserve (retail and the original 1.003 link: 1 MB, SizeOfStackReserve 0x100000);
# the script call-depth limit (console/inc/consoleInternal.h SCRIPT_MAX_CALL_FRAMES) depends on it.  Only address space is used.
FLAGS = ["-c", "-Tpe", "-aa", "-V4.0", "-m", "-s", "-S:0x2000000"]
ASM_FLAGS = ["/ml", "/m9"]             # case-sensitive publics, up to nine passes (the old project's recipe)
EXE = "xrBStarsiege.exe"               # ilink32 writes the output name as the export directory's module
                                       # name: the original's is this, so its length and place follow too
MAP = "Starsiege.map"
LOG = "ilink32.log"
TOKENS = "link.tsv"                    # staged name, module key, what it is, host path
REPORT = "link.json"


# ---------------------------------------------------------------------------------------------- places

def link_dir(cfg):
    return os.path.join(cfg.work, "link")


def tasm_dir(cfg):
    t = cfg.raw.get("tasm")
    if t:
        return os.path.normpath(os.path.join(cfg.root, os.path.expanduser(t)))
    return os.path.join(os.path.dirname(cfg.bc), "TASM")


def _rel(cfg, p):
    return os.path.relpath(p, cfg.src).replace(os.sep, "/")


def _walk(cfg, exts):
    out = []
    for root, dirs, names in os.walk(cfg.src):
        dirs.sort()
        for n in sorted(names):
            if n.lower().endswith(exts):
                p = os.path.join(root, n)
                if not any(e in _rel(cfg, p) for e in cfg.exclude):
                    out.append(p)
    return out


def asm_sources(cfg):
    return _walk(cfg, (".asm",))


def prebuilt_objs(cfg):
    return _walk(cfg, (".obj",))


def res_files(cfg):
    return _walk(cfg, (".res",))


def resources(cfg):
    """The resource inputs, in the order they are given to ilink32: [(key, source path, extra include
    directories)].  From ssm.json's `resources` list (a path under src/ to an .rc script, compiled by
    brcc32, or to a prebuilt .res; or {"rc": path, "include": [directories under src/]}); without
    that key, every .res file under src/."""
    if "resources" not in cfg.raw:
        return [(_rel(cfg, p), p, []) for p in res_files(cfg)]
    out = []
    for e in cfg.raw["resources"]:
        if isinstance(e, str):
            e = {"rc": e}
        key = e["rc"].replace("\\", "/")
        out.append((key, os.path.join(cfg.src, *key.split("/")),
                    [os.path.join(cfg.src, *d.replace("\\", "/").split("/")) for d in e.get("include", [])]))
    return out


def libraries(cfg):
    """(path, runtime?) of the .lib files in ssm.json; a library of the compiler's own is the runtime,
    which ilink32 searches by itself."""
    bc = os.path.normpath(cfg.bc) + os.sep
    return [(p, os.path.normpath(p).startswith(bc)) for p in cfg.libs if p.lower().endswith(".lib")]


def startup(cfg):
    return os.path.join(cfg.bc, "LIB", "c0w32.obj")


# ---------------------------------------------------------------------------------------- assembling

def _asm_obj(cfg, s):
    return os.path.join(cfg.obj, _rel(cfg, s) + ".obj")          # obj/game/code/stdlib.asm.obj


def _asm_include(cfg):
    """/i options: the include directories of ssm.json that hold an assembler include file (.inc).
    TASM32 takes a command line of about 128 characters, so all 22 directories do not fit."""
    out = []
    for d in cfg.include:
        if os.path.abspath(d).startswith(cfg.src + os.sep) and os.path.isdir(d) and \
                any(n.lower().endswith(".inc") for n in os.listdir(d)):
            out.append("/ic:\\src\\" + os.path.relpath(d, cfg.src).replace(os.sep, "\\"))
    return out


def _asm_recipe(cfg):
    return hashlib.sha1(json.dumps([ASM_FLAGS, _asm_include(cfg), tasm_dir(cfg), "asm", 1]).encode()).hexdigest()


def asm_fresh(cfg, s):
    obj = _asm_obj(cfg, s)
    try:
        with open(obj + ".json") as f:
            m = json.load(f)
    except (OSError, ValueError):
        return False
    return os.path.exists(obj) and m.get("recipe") == _asm_recipe(cfg) and \
        m.get("stamp") == bcc._stamp([s] + m.get("deps", []))


def file_sha1(path):
    with open(path, "rb") as f:
        return hashlib.sha1(f.read()).hexdigest()


def freshness(cfg, objs, out_dir=None):
    """Whether the last link (`out_dir`, default the checkout's) linked these objects: {module key: object
    path} of what a link would stage now (the sources' objects, the assembled and prebuilt ones), each the
    same bytes as when it was linked, and link.order unchanged.  -> (True, "") or (False, why)."""
    out_dir = out_dir or link_dir(cfg)
    try:
        with open(os.path.join(out_dir, REPORT)) as f:
            rep = json.load(f)
    except (OSError, ValueError):
        return False, "no `ssm link` in %s" % out_dir
    if not rep.get("exe") or "objects" not in rep:
        return False, "the last link wrote no PE" if not rep.get("exe") else "the last link predates its object record"
    have = rep["objects"]
    p = cfg.order
    if os.path.exists(p) and rep.get("order") != file_sha1(p):
        return False, "link.order changed since the last link"
    changed = [k for k, path in objs.items() if k not in have or not os.path.exists(path) or file_sha1(path) != have[k]]
    gone = [k for k in have if k not in objs and k != "c0w32.obj"]
    if changed or gone:
        return False, "%d object%s changed since the last link (%s)" % (
            len(changed) + len(gone), "" if len(changed) + len(gone) == 1 else "s", ", ".join((changed + gone)[:3]))
    return True, ""


def order_objects(cfg):
    """The objects `link.order` names besides the C++ sources and the library members, for the scan:
    {key: object path} of its assembly sources (assembled into the cache when stale and TASM32 is there)
    and its prebuilt objects under src/, and [(key, why)] of those left out.  The scan judges what the
    link links: without these, the original's code they give (stdlib.asm's __ftol and _stricmp, mipBlit's
    _MipBlt) is unclaimed, or claimed by a runtime member the link does not pull."""
    p = cfg.order
    if not os.path.exists(p):
        return {}, []
    out, left, asm = {}, [], []
    for key, _, _ in parse_order(p):
        if not key or ":" in key or key == "c0w32.obj":            # library members, the startup object
            continue
        ext = os.path.splitext(key)[1].lower()
        path = os.path.join(cfg.src, *key.split("/"))
        if ext == ".obj":
            if os.path.exists(path):
                out[key] = path
            else:
                left.append((key, "no such object"))
        elif ext == ".asm":
            if not os.path.exists(path):
                left.append((key, "no such source"))
            elif asm_fresh(cfg, path):
                out[key] = _asm_obj(cfg, path)
            else:
                asm.append((key, path))
    if asm:
        os.makedirs(link_dir(cfg), exist_ok=True)
        lock = open(os.path.join(link_dir(cfg), ".lock"), "w")
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            left += [(k, "stale, and a link is running: not assembled") for k, _ in asm]
            return out, left
        try:
            prefix = prefix_up(cfg)
            try:
                done = assemble(cfg, prefix, [s for _, s in asm])
            finally:
                prefix_down(cfg)
        finally:
            lock.close()
        for key, s in asm:
            o, log = done.get(s, (None, "not assembled"))
            if o:
                out[key] = o
            else:
                left.append((key, (log.strip().splitlines() or ["did not assemble"])[0][:120]))
    return out, left


def prefix_up(cfg):
    """The link's private wine prefix (made as bcc makes its compile prefixes), with c:\\TASM and c:\\src
    linked in: TASM, like the other Borland tools, splits a path on '-', so include directories are
    given as c:\\src\\... and never as the checkout's own path."""
    class C:
        pass
    c = C()
    c.work, c.wine_template, c.bc = link_dir(cfg), cfg.wine_template, cfg.bc
    p = bcc.prefix_up(c, 0)
    for name, target in (("TASM", tasm_dir(cfg)), ("src", cfg.src)):
        l = os.path.join(p, "drive_c", name)
        if os.path.islink(l) and os.readlink(l) != target:
            os.unlink(l)
        if not os.path.lexists(l):
            os.symlink(target, l)
    return p


def prefix_down(cfg):
    p = os.path.join(link_dir(cfg), "wine-0")
    if os.path.isdir(p):
        subprocess.run(["wineserver", "-k"], env=bcc._env(p), stdin=subprocess.DEVNULL,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def assemble(cfg, prefix, sources):
    """Assemble the stale .asm sources into the object cache, keyed by content as the C++ objects are.
    Run from the module's library directory with the source relative to it (`code\\stdlib.asm`), as
    the compiles are.  Returns {source: (object or None, log)}."""
    out = {}
    if not os.path.exists(os.path.join(tasm_dir(cfg), "BIN", "TASM32.EXE")):
        return {s: (None, "no TASM32.EXE under %s" % tasm_dir(cfg)) for s in sources}
    inc = _asm_include(cfg)
    tmpdir = os.path.join(prefix, "drive_c", "asm")
    for s in sources:
        obj = _asm_obj(cfg, s)
        if asm_fresh(cfg, s):
            out[s] = (obj, "")
            continue
        shutil.rmtree(tmpdir, ignore_errors=True)
        os.makedirs(tmpdir)
        cwd = cfg.libdir(s)
        rel = os.path.relpath(s, cwd).replace(os.sep, "\\")
        cmd = ["wine", "c:\\TASM\\BIN\\TASM32.EXE"] + ASM_FLAGS + inc + [rel, "c:\\asm\\out.obj"]
        r = subprocess.run(cmd, cwd=cwd, env=bcc._env(prefix), stdin=subprocess.DEVNULL, capture_output=True,
                           text=True, errors="replace")
        produced = os.path.join(tmpdir, "out.obj")
        log = "\n".join(l for l in (r.stdout + r.stderr).splitlines()
                        if ("Error" in l or "Fatal" in l) and "messages:" not in l)
        if r.returncode or not os.path.exists(produced) or not os.path.getsize(produced):
            out[s] = (None, log or (r.stdout + r.stderr)[-600:])
            continue
        os.makedirs(os.path.dirname(obj), exist_ok=True)
        shutil.move(produced, obj)
        deps = []
        for d in omf.load(obj)[0].deps:
            d = d.replace("/", "\\")
            if d.lower().startswith("c:\\src\\"):
                h = os.path.join(cfg.src, *d[7:].split("\\"))
            elif len(d) > 1 and d[1] == ":":
                h = None
            else:
                h = os.path.join(cwd, *d.split("\\"))
            if h and os.path.normpath(h) != os.path.normpath(s):
                deps.append(os.path.normpath(h))
        deps = sorted(set(deps))
        with open(obj + ".json", "w") as f:
            json.dump({"recipe": _asm_recipe(cfg), "deps": deps, "stamp": bcc._stamp([s] + deps), "source": s}, f)
        out[s] = (obj, "")
    shutil.rmtree(tmpdir, ignore_errors=True)
    return out


# ----------------------------------------------------------------------------------------- resources

RC_FLAGS = []                          # brcc32 as the studio ran it: no defines, US English by default
_RC_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
_RC_FILE = re.compile(r'^\s*\w+\s+(?:ICON|BITMAP|CURSOR|FONT|RCDATA)\b[^"\n]*"([^"]+)"', re.M | re.I)


def _rc_res(cfg, rc):
    return os.path.join(cfg.obj, _rel(cfg, rc) + ".res")          # obj/game/res/starsiege.rc.res


def _rc_dirs(cfg, extra):
    """The include directories brcc32 is given for one script: the compiler's, ssm.json's, the entry's own."""
    return [os.path.join(cfg.bc, "INCLUDE")] + list(cfg.include) + list(extra)


def _rc_win(cfg, p):
    """A host path -> the path brcc32 is given: c:\\src\\... or c:\\BC5\\... (the Borland tools split a
    path on '-', so the checkout's own path is never named)."""
    p = os.path.normpath(p)
    for host, win in ((cfg.src, "c:\\src"), (os.path.normpath(cfg.bc), "c:\\BC5")):
        if p == host or p.startswith(host + os.sep):
            return win + "\\" + os.path.relpath(p, host).replace(os.sep, "\\") if p != host else win
    return p


def _rc_find(name, dirs):
    for d in dirs:
        p = bcc._real(os.path.normpath(os.path.join(d, *name.replace("\\", "/").split("/"))))
        if os.path.isfile(p):
            return p
    return None


def rc_deps(cfg, rc, extra):
    """What a script is compiled from besides itself: the files it includes that lie under src/ (the
    compiler's own headers do not change), recursively, and the icons, bitmaps and cursors it names,
    each found as brcc32 finds it: beside the file that names it, then along the include path.
    A name that is not found is left out (brcc32 then fails, and says so)."""
    dirs = _rc_dirs(cfg, extra)
    out, todo, seen = set(), [rc], set()
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        try:
            with open(f, errors="replace") as h:
                text = h.read()
        except OSError:
            continue
        here = [os.path.dirname(f), os.path.dirname(rc)]
        for name in _RC_INCLUDE.findall(text):
            p = _rc_find(name, here + dirs)
            if p and p.startswith(cfg.src + os.sep):
                out.add(p)
                todo.append(p)
        for name in _RC_FILE.findall(text):
            p = _rc_find(name, here + dirs)
            if p:
                out.add(p)
    out.discard(rc)
    return sorted(out)


def _rc_recipe(cfg, extra):
    return hashlib.sha1(json.dumps([RC_FLAGS, [_rc_win(cfg, d) for d in _rc_dirs(cfg, extra)], "brcc32", 1]).encode()).hexdigest()


def rc_fresh(cfg, rc, extra):
    res = _rc_res(cfg, rc)
    try:
        with open(res + ".json") as f:
            m = json.load(f)
    except (OSError, ValueError):
        return False
    return os.path.exists(res) and m.get("recipe") == _rc_recipe(cfg, extra) and \
        m.get("deps") == rc_deps(cfg, rc, extra) and m.get("stamp") == bcc._stamp([rc] + m["deps"])


def compile_rc(cfg, prefix, entries):
    """Compile the stale .rc scripts of [(key, path, extra include dirs)] into the object cache with
    brcc32, keyed by content as the objects are; a .res entry is taken as it is.  Each runs in the
    script's directory, given as c:\\src\\...  Returns {key: (.res path or None, log)}."""
    out = {}
    tmp = os.path.join(prefix, "drive_c", "rc")
    for key, p, extra in entries:
        if not p.lower().endswith(".rc"):
            out[key] = (p, "") if os.path.exists(p) else (None, "no such file")
            continue
        if not os.path.exists(p):
            out[key] = (None, "no such script")
            continue
        res = _rc_res(cfg, p)
        if rc_fresh(cfg, p, extra):
            with open(res + ".json") as f:
                out[key] = (res, json.load(f).get("log", ""))      # its warnings, as when it was compiled
            continue
        shutil.rmtree(tmp, ignore_errors=True)
        os.makedirs(tmp)
        inc = ";".join(_rc_win(cfg, d) for d in _rc_dirs(cfg, extra))
        cmd = ["wine", "c:\\BC5\\BIN\\brcc32.exe"] + RC_FLAGS + ["-i" + inc, "-foc:\\rc\\out.res", _rc_win(cfg, p)]
        r = subprocess.run(cmd, cwd=os.path.dirname(p), env=bcc._env(prefix), stdin=subprocess.DEVNULL,
                           capture_output=True, text=True, errors="replace")
        produced = os.path.join(tmp, "out.res")
        log = "\n".join(l for l in (r.stdout + r.stderr).splitlines() if l.startswith(("Error", "Fatal", "Warning")))
        # brcc32 writes a bare 32-byte header when it could not read the script
        if r.returncode or not os.path.exists(produced) or os.path.getsize(produced) <= 32:
            out[key] = (None, log or (r.stdout + r.stderr)[-600:] or "brcc32 wrote nothing")
            continue
        os.makedirs(os.path.dirname(res), exist_ok=True)
        shutil.move(produced, res)
        deps = rc_deps(cfg, p, extra)
        with open(res + ".json", "w") as f:
            json.dump({"recipe": _rc_recipe(cfg, extra), "deps": deps, "stamp": bcc._stamp([p] + deps), "source": p,
                       "log": log}, f)
        out[key] = (res, log)
    shutil.rmtree(tmp, ignore_errors=True)
    return out


def read_res(path):
    """The resources of a .res file: [(type, name, language, data)] in file order (the leading empty
    entry left out)."""
    with open(path, "rb") as f:
        b = f.read()

    def name(o):
        if struct.unpack_from("<H", b, o)[0] == 0xFFFF:
            return struct.unpack_from("<H", b, o + 2)[0], o + 4
        e = o
        while struct.unpack_from("<H", b, e)[0]:
            e += 2
        return b[o:e].decode("utf-16le"), e + 2
    o, out = 0, []
    while o + 8 <= len(b):
        ds, hs = struct.unpack_from("<II", b, o)
        t, p = name(o + 8)
        n, p = name(p)
        p = (p + 3) & ~3
        lang = struct.unpack_from("<H", b, p + 6)[0]
        if ds or t != 0:
            out.append((t, n, lang, b[o + hs:o + hs + ds]))
        o = (o + hs + ds + 3) & ~3
    return out


# ------------------------------------------------------------------------------------ library members

def lib_members(lib):
    """[(member name, the member's bytes)] of a Borland library, in library order."""
    with open(lib, "rb") as f:
        data = f.read()
    page = int.from_bytes(data[1:3], "little") + 3
    out, i = [], page
    while i < len(data) and data[i] == 0x80:
        o, end = omf.parse(data, lib, start=i)
        out.append(((o.source or "?").replace("\\", "/").rsplit("/", 1)[-1], data[i:end]))
        i = (end + page - 1) // page * page
    return out


def member_index(cfg):
    """{member name: (lib path, runtime?)}, the first library holding a member of that name;
    and {(lib basename lower, member stem lower): member key} for reading a map."""
    first, bystem = {}, {}
    for lib, rt in libraries(cfg):
        for name, _ in lib_members(lib):
            first.setdefault(name, (lib, rt))
            bystem.setdefault((os.path.basename(lib).lower(), os.path.splitext(name)[0].lower()),
                              "%s:%s" % (os.path.basename(lib), name))
    return first, bystem


def _stem(key):
    return os.path.splitext(key.rsplit("/", 1)[-1].rsplit(":", 1)[-1])[0].lower()


# --------------------------------------------------------------------------------------------- order

def parse_order(path):
    """link.order -> [(module key or None, the line's comment or '', the line as written)]."""
    out = []
    with open(path) as f:
        for line in f:
            line = line.rstrip("\n")
            body, _, comment = line.partition("#")
            body = body.strip()
            out.append((body or None, ("#" + comment).strip() if _ else "", line))
    return out


_GEN = re.compile(r"^# (0x[0-9a-f]{8}|no address)$")


def _generated(comment):
    return bool(_GEN.match(comment))


def original_places(cfg, extra=None):
    """Each module's place in the original's .text, by link.order key: the start of its principal
    run, the longest stretch (in bytes) of consecutive addressed functions that belong to it, so a
    stray function far from the rest does not decide where the module goes.  Library members count
    only where their bytes are the original's, MATCH or REF (a member's DIFF row is a resemblance, not
    a placement; its REF row has the original's bytes and differs in the content of data it refers
    to).  Where two modules' rows share an address (two library members with an identical function:
    rn_nontx.asm's _GFXRenderSpanC is rn_filln.asm's _gfx_draw_fill_span_new), the module whose run
    the address continues has it.  `extra`: places of the objects state/ does not cover (assembled and
    prebuilt ones), from `nonsrc_places`."""
    srcrel = {os.path.splitext(_rel(cfg, s))[0]: _rel(cfg, s) for s in cfg.sources()}
    members, _ = member_index(cfg)
    byaddr = collections.defaultdict(list)
    with open(os.path.join(cfg.state, "functions.tsv")) as f:
        for line in f:
            r = line.rstrip("\n").split("\t")
            if not r[0].startswith("0x") or r[1] in ("COPY", "LOST", "EXTRA"):
                continue
            if "/" not in r[3] and r[3] not in ("-", "c0w32.obj") and r[1] not in ("MATCH", "REF"):
                continue
            byaddr[int(r[0], 16)].append((r[1] != "MATCH", "/" not in r[3], r[3], int(r[2])))
    runs = []
    for va in sorted(byaddr):
        cands = sorted(byaddr[va])
        _, _, mod, size = cands[0]
        if runs and len(cands) > 1:
            cont = [c for c in cands if c[2] == runs[-1][0] and c[:2] == cands[0][:2]]
            if cont:
                _, _, mod, size = cont[0]
        if mod == "-":                       # a template or inline instance belongs to the run it sits in
            if runs:
                runs[-1][2] += size
            continue
        if runs and runs[-1][0] == mod:
            runs[-1][2] += size
        else:
            runs.append([mod, va, size])
    best, first = {}, {}
    for mod, va, n in runs:
        if n > best.get(mod, -1):
            best[mod], first[mod] = n, va
    places = {}
    for mod, va in first.items():
        if mod in srcrel:
            places[srcrel[mod]] = va
        elif mod == "c0w32.obj":
            places[mod] = va
        elif mod in members:
            places["%s:%s" % (os.path.basename(members[mod][0]), mod)] = va
    places.update(extra or {})
    for k, va in series_starts(cfg, places).items():
        places[k] = va
    return places


def _object_names(path):
    """The plain names (`units.plain_name`) of the functions an object defines, statics included
    (from its debug twin's function list)."""
    from .units import plain_name
    out = set()
    try:
        objs = omf.load(path)
    except (OSError, ValueError, IndexError, struct.error):
        return out
    for o in objs:
        bcc.load_procs(path, o)
        out |= {plain_name(n) for n in o.publics}
        out |= {plain_name(n) for _, _, _, n in o.procs}
    return out


def series_model(rows, series):
    """{series function's plain name: (va, size)} of one matched copy of each, from state/ rows."""
    from .units import plain_name
    model = {}
    for va, st, size, mod, name, _ in rows:
        if va is not None and st == "MATCH":
            p = plain_name(name)
            if p in series and p not in model:
                model[p] = (va, size)
    return model


def series_at(image, model, va):
    """The series functions whose code the original has at va (a header static's copy refers to its
    own unit's data, so relocated words may differ)."""
    from .units import same_code
    return {p for p, (mva, msize) in model.items() if same_code(image, va, mva, msize, True)}


def series_starts(cfg, places, state_rows=None):
    """{module key: earlier start} for each source module whose place in the original is preceded,
    back to back, by unclaimed function starts that are the header-static series its own object
    emits (recognised by their bytes against a matched copy of each series function, as `ssm map`
    does): the series opens that module's unit, so it starts there (ssBeam / esDropPointGroup:
    the series at 0x0048cce0 is esDropPointGroup's).  A module whose first function is a matched
    series member needs nothing: the series is already its own."""
    from . import pe
    from .units import series_names, plain_name
    from .cli import read_state
    rows = state_rows if state_rows is not None else read_state(os.path.join(cfg.state, "functions.tsv"))
    series = series_names(cfg)
    # a start counts as unclaimed when nothing is there, or only a series function placed there by
    # resemblance (DIFF: the copies of one header static look alike in every unit)
    claimed = {r[0] for r in rows if r[0] is not None and (r[1] == "MATCH" or plain_name(r[4]) not in series)}
    from .scan import load_starts
    starts = sorted(set(load_starts(cfg.functions)) | {r[0] for r in rows if r[0] is not None})
    if not starts:
        return {}
    model = series_model(rows, series)
    if not model:
        return {}
    srcs = {_rel(cfg, s): s for s in cfg.sources()}
    image = None
    import bisect
    out = {}
    for key, va in places.items():
        if key not in srcs:
            continue
        i = bisect.bisect_left(starts, va)
        run = []
        while i > 0 and starts[i - 1] not in claimed:
            i -= 1
            run.append(starts[i])                       # nearest first
        if not run:
            continue
        if image is None:
            image = pe.Image(cfg.exe)
        found = []                                      # (start, the series names whose code is there)
        for s in run:
            ps = series_at(image, model, s)
            if not ps:
                break
            found.append((s, ps))
        if not found:
            continue
        own = _object_names(cfg.obj_for(srcs[key]))
        if own and all(ps & own for _, ps in found):
            out[key] = found[-1][0]
    return out


def nonsrc_places(cfg, objs):
    """{key: original address} for assembled and prebuilt objects ({key: object path}): where their
    code matches, judged as `ssm tu` judges one file against state/'s symbols."""
    from . import cli, scan
    if not objs:
        return {}
    seeds = cli.load_symbols(cfg)
    res = scan.scan(cfg.exe, list(objs.values()), seeds=seeds)
    bypath = {os.path.normpath(p): k for k, p in objs.items()}
    out = {}
    for u in res["units"]:
        if u.is_code and not u.sec.virtual and u.status in ("MATCH", "REF") and u.va is not None:
            k = bypath.get(os.path.normpath(u.obj.path))
            if k and u.va < out.get(k, 1 << 32):
                out[k] = u.va
    return out


def _needed(cfg, path, others):
    """True when some other object refers to one of this object's publics (by name in its bytes)."""
    try:
        pubs = [p for o in omf.load(path) for p in o.publics]
    except Exception:
        return False
    keys = [bytes([len(p)]) + p.encode("latin1") for p in pubs if len(p) < 256]
    for q in others:
        if os.path.normpath(q) == os.path.normpath(path):
            continue
        with open(q, "rb") as f:
            b = f.read()
        if any(k in b for k in keys):
            return True
    return False


HEADER = """\
## The original's module order, for `ssm link`: one module per line, in link order.
##   path.cpp / path.asm / path.obj    a source or prebuilt object under src/
##   LIB:MEMBER                         a member of a prebuilt library (staged as an object), or of the
##                                      runtime library (not staged: the line says where the original has it)
## Written by `ssm link --derive-order` from state/: each module at the start of its principal run of
## functions in the original's .text (trailing `# 0xVA`).  Lines starting `##` and the trailing
## `# 0xVA` / `# no address` are rewritten on every derive; any other line or comment is kept after
## the module line it follows, so a module moved by hand with a comment of its own stays where it is.
## A module state/ has no address for stays where a hand put it among the placed ones (`# no address`).
"""


def derive(cfg, path, asm_objs):
    """(Re)write link.order from state/.  Returns a short summary."""
    srcs = {_rel(cfg, s): s for s in cfg.sources()}
    nonsrc = dict(asm_objs)
    for p in prebuilt_objs(cfg):
        nonsrc[_rel(cfg, p)] = p
    extra = nonsrc_places(cfg, nonsrc)
    places = original_places(cfg, extra)
    members, _ = member_index(cfg)
    stems = {_stem(k) for k in srcs}
    taken = {va: k for k, va in places.items() if ":" not in k}
    drop = {}
    for k, va in list(places.items()):
        if ":" in k and not members.get(k.split(":", 1)[1], (None, True))[1]:
            if va in taken:
                drop[k] = "%s stands in for it" % taken[va]
            elif _stem(k) in stems:
                drop[k] = "a source of the same name stands in for it"
    for k in drop:
        del places[k]
    old = parse_order(path) if os.path.exists(path) else []
    # hand lines: comments of one '#', module lines with a comment of their own, module lines that
    # derive would not write; each kept after the module line it followed
    after = collections.defaultdict(list)
    held = set()
    anchor = None
    trailer = False                                   # past the generated "no address" list at the end
    kept_here = []                                    # modules with no address kept where a hand put them
    for key, comment, line in old:
        if key is None:
            if line.startswith("## no address"):
                trailer = True
            if line.strip() and not line.lstrip().startswith("##"):
                after[anchor].append(line)
            continue
        if comment and not _generated(comment):
            after[anchor].append(line)
            held.add(key)
            continue
        if key in places:
            anchor = key
            continue
        if not _exists(cfg, key, members):
            continue
        if not comment:
            after[anchor].append(line)
            held.add(key)
        elif not trailer:
            # placed by hand among the addressed modules (with a `# 0xVA` copied from a neighbour, or
            # a `# no address` a derive wrote there): state/ has no address for it, so the hand's place
            # stands until it has one
            after[anchor].append("%-56s # no address" % key)
            held.add(key)
            kept_here.append(key)
    nhand = sum(len(v) for v in after.values())
    lines = [HEADER.rstrip("\n")]
    lines += after.pop(None, [])
    order = sorted((k for k in places if k not in held), key=lambda k: (places[k], k))
    for k in order:
        lines.append("%-56s # 0x%08x" % (k, places[k]))
        lines += after.pop(k, [])
    for rest in after.values():                       # anchors that are gone: keep the lines at the end
        lines += rest
    named = set(order) | held
    nowhere = [k for k in srcs if k not in named]
    others = [cfg.obj_for(s) for s in srcs.values() if os.path.exists(cfg.obj_for(s))]
    others += [lib for lib, rt in libraries(cfg) if not rt] + list(nonsrc.values())
    nolink = []
    for k in sorted(nonsrc):
        if k in named:
            continue
        if _needed(cfg, nonsrc[k], others):
            nowhere.append(k)
        else:
            nolink.append(k)
    if nowhere:
        lines.append("## no address in the original that state/ can derive: linked after everything else")
        for k in nowhere:
            lines.append("%-56s # no address" % k)
    if nolink:
        lines.append("## not linked: no address, and no object refers to them")
        for k in nolink:
            lines.append("##   " + k)
    if drop:
        lines.append("## library members not staged: an object of ours stands in for them")
        for k in sorted(drop):
            lines.append("##   %s: %s" % (k, drop[k]))
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    kinds = collections.Counter(_kind(cfg, k, members) for k in order)
    out = ("link.order: %d modules placed (%s), %d hand lines kept, %d with no address, %d not linked"
           % (len(order), ", ".join("%d %s" % (n, w) for w, n in sorted(kinds.items())),
              nhand, len(nowhere), len(nolink)))
    if kept_here:
        out += "\n  kept where they were put by hand, no address in state/: %s" % ", ".join(kept_here)
    before = [k for k, _, _ in old if k]
    now = [k for k, _, _ in parse_order(path) if k]
    if before and before != now:
        pos = {k: i for i, k in enumerate(before)}
        added = [k for k in now if k not in pos]
        gone = [k for k in before if k not in set(now)]
        seq = [pos[k] for k in now if k in pos]
        moved = sum(1 for a_, b_ in zip(seq, seq[1:]) if b_ < a_)
        out += ("\n  the link order changed: %d module%s new to link.order (%s), %d gone, %d places where the old order breaks; "
                "commit link.order with the change that caused it"
                % (len(added), "" if len(added) == 1 else "s", ", ".join(added[:4]) + (" ..." if len(added) > 4 else "") or "-",
                   len(gone), moved))
    return out


def _kind(cfg, key, members):
    if key == "c0w32.obj":
        return "startup"
    if ":" in key:
        return "runtime" if members.get(key.split(":", 1)[1], (None, False))[1] else "library member"
    return {".cpp": "C++", ".asm": "assembly", ".obj": "prebuilt"}.get(os.path.splitext(key)[1].lower(), "?")


def _exists(cfg, key, members):
    if key == "c0w32.obj":
        return True
    if ":" in key:
        return key.split(":", 1)[1] in members
    return os.path.exists(os.path.join(cfg.src, key))


# ---------------------------------------------------------------------------------------- the link

def _clean_name(m):
    """A map or log module name (C:\\L\\0042.OBJ, C:\\L\\0410.OBJ|ts_fast, C:\\L\\CW32MT.LIB|memchr) ->
    ('tok', 42) or ('lib', (lib lower, member stem lower))."""
    m = m.replace("/", "\\").rsplit("\\", 1)[-1]
    head, _, mem = m.partition("|")
    if head.upper().endswith(".OBJ") and head[:-4].isdigit():
        return "tok", int(head[:-4])
    if head.upper().endswith(".LIB") and mem:
        return "lib", (head.lower(), mem.lower())
    return "?", m


class Names:
    """Map and log module names -> link.order keys."""

    def __init__(self, tokens, bystem):
        self.tok = {i: key for i, (key, _, _) in enumerate(tokens)}
        self.bystem = bystem

    def key(self, m):
        kind, v = _clean_name(m)
        if kind == "tok":
            return self.tok.get(v, m)
        if kind == "lib":
            return self.bystem.get(v, "%s:%s" % v)
        return v


def read_map(path):
    """The -s map: {segment name: [(va, length, module name as written)]} in map order, and the
    segment bases."""
    base, segs = {}, collections.defaultdict(list)
    pat_seg = re.compile(r"\s*(\d{4}):([0-9A-F]{8}) ([0-9A-F]{9})H (\S+)\s+(\S+)")
    pat_mod = re.compile(r"\s*(\d{4}):([0-9A-F]{8}) ([0-9A-F]{8}) C=(\S+)\s+S=(\S+)\s+G=\S+\s+M=(\S+)")
    with open(path, errors="replace") as f:
        for line in f:
            if "Publics by" in line:
                break
            m = pat_mod.match(line)
            if m:
                s, off, ln, cls, seg, mod = m.groups()
                segs[seg].append((int(s), int(off, 16), int(ln, 16), mod))
                continue
            m = pat_seg.match(line)
            if m:
                base[int(m.group(1))] = (m.group(4), int(m.group(2), 16), int(m.group(3), 16))
    out = {}
    for seg, rows in segs.items():
        out[seg] = [(base[s][1] + off, ln, mod) for s, off, ln, mod in rows]
    return out, {name: (va, ln) for name, va, ln in base.values()}


EMITTED = "emitted.json"                # the template instances each module of the last link emits (`emitted`)


def read_tokens(out_dir):
    """link.tsv next to a link's output -> [(module key, what, host path)] in link order."""
    tokens = []
    tp = os.path.join(out_dir, TOKENS)
    if os.path.exists(tp):
        with open(tp) as f:
            for line in f:
                n, key, what, path = line.rstrip("\n").split("\t")
                tokens.append((key, what, path))
    return tokens


def emitted(cfg, out_dir):
    """Which module of the last link holds each template instance (each virtual code segment), as
    ilink32 lays them out: of the definitions of one instance, the first module in link order keeps
    it, and only an instance that something reaches is laid out at all (reached from the modules'
    own segments, directly or through other instances); each starts 4-aligned after the module's
    own code.  A reference from a discarded copy reaches nothing.  Checked against the map: the module extents.
    -> {module key: [(instance, size)] in layout order}, cached next to the link by the exe's stamp."""
    exe = os.path.join(out_dir, EXE)
    st = os.stat(exe)
    stamp = [st.st_size, st.st_mtime_ns, 2]               # 2: discarded copies reach nothing
    cp = os.path.join(out_dir, EMITTED)
    try:
        with open(cp) as f:
            c = json.load(f)
        if c.get("stamp") == stamp:
            return {k: [tuple(x) for x in v] for k, v in c["modules"].items()}
    except (OSError, ValueError):
        pass
    blobs = {}
    for lib, rt in libraries(cfg):
        if not rt:
            for name, blob in lib_members(lib):
                blobs.setdefault("%s:%s" % (os.path.basename(lib), name), blob)
    objs = []
    for key, what, path in read_tokens(out_dir):
        try:
            if key in blobs and not os.path.exists(path):          # a staged member: deleted after the link
                objs.append((key, [omf.parse(blobs[key], key)[0]]))
            else:
                objs.append((key, omf.load(path)))
        except (OSError, ValueError, IndexError, struct.error):
            continue
    defs = collections.defaultdict(list)
    for key, os_ in objs:
        for o in os_:
            for s in o.sections:
                if s.virtual:
                    defs[s.name].append(s)
    reached, stack = set(), []

    def visit(t):
        name = t if isinstance(t, str) else (t.name if t.virtual else None)
        if name is None or name in reached:
            return
        reached.add(name)
        stack.extend(defs.get(name, ())[:1])     # only the kept copy's references count: a discarded copy
                                                 # reaches nothing (ts_partInstance's ~Resource<MaterialList>
                                                 # calls an out-of-line unlock the link does not lay out)
    for key, os_ in objs:
        for o in os_:
            for s in o.sections:
                if not s.virtual:
                    for f in s.fixups:
                        visit(f[2])
    while stack:
        for f in stack.pop().fixups:
            visit(f[2])
    out, seen = {}, set()
    for key, os_ in objs:
        rows = []
        for o in os_:
            for s in o.sections:
                if s.virtual and s.cls == "CODE" and s.name in reached and s.name not in seen:
                    seen.add(s.name)
                    rows.append((s.name, s.size))
        out[key] = rows
    try:
        with open(cp, "w") as f:
            json.dump({"stamp": stamp, "modules": out}, f)
    except OSError:
        pass
    return out


def _link_objects(cfg, out_dir):
    """[(module key, [Obj])] of the last link, in link order (a staged library member taken out of its
    library again)."""
    blobs = {}
    for lib, rt in libraries(cfg):
        if not rt:
            for name, blob in lib_members(lib):
                blobs.setdefault("%s:%s" % (os.path.basename(lib), name), blob)
    objs = []
    for key, what, path in read_tokens(out_dir):
        try:
            if key in blobs and not os.path.exists(path):
                objs.append((key, [omf.parse(blobs[key], key)[0]]))
            else:
                objs.append((key, omf.load(path)))
        except (OSError, ValueError, IndexError, struct.error):
            continue
    return objs


def _align4(n):
    return (n + 3) & ~3


def data_layout(cfg, out_dir, objs=None):
    """What each module of the last link puts in _DATA and _BSS, as ilink32 lays it out:
    {module key: {"_DATA": [(kind, name, size, section)], "_BSS": [...]}} in layout order.

    The rules (checked against the map: they give every module's extent but a handful, which
    `image` reports as not attributed):
      * a module's _DATA is its object's _DATA segment, then the virtual DATA segments it owns (the
        virtual tables: the first module in link order that defines one keeps it), each piece taken
        to a multiple of 4; its _BSS is its _BSS segment, likewise.
      * a segment nothing reaches is not laid out at all: a pool of header literals (`.sae .dtb
        .dtf`) that no code of the unit uses leaves no bytes.  Reached means referred to by a fixup
        from a segment that is itself laid out (code segments and the static-initialiser tables
        always are; a virtual segment only in its owner), directly or through a public name.
      * the _INIT_/_EXIT_ records (6 bytes per static constructor or destructor) are not in any
        module's range: the linker gathers them at the head of .data.
    `objs`: `_link_objects`'s result, when the caller has it already."""
    objs = objs if objs is not None else _link_objects(cfg, out_dir)
    owner, pubs = {}, {}
    for key, os_ in objs:
        for o in os_:
            for s in o.sections:
                if s.virtual:
                    owner.setdefault(s.name, s)
            for name, (s, off) in o.publics.items():
                if not s.virtual:
                    pubs.setdefault(name, s)
    kept, stack = set(), []

    def keep(s):
        if id(s) not in kept:
            kept.add(id(s))
            stack.append(s)
    for key, os_ in objs:
        for o in os_:
            for s in o.sections:
                if not s.virtual and s.cls in ("CODE", "INITDATA", "EXITDATA", "TLS"):
                    keep(s)
    while stack:
        for f in stack.pop().fixups:
            t = f[2]
            if isinstance(t, str):
                t = owner.get(t) or pubs.get(t)
            elif t.virtual:
                t = owner.get(t.name)
            if t is not None:
                keep(t)
    out = {}
    for key, os_ in objs:
        d, b = [], []
        for o in os_:
            for s in o.sections:
                if id(s) not in kept or not s.size:
                    continue
                if not s.virtual and s.cls == "DATA":
                    d.insert(sum(1 for x in d if x[0] == "segment"), ("segment", s.name, _align4(s.size), s))
                elif s.virtual and s.cls == "DATA" and owner.get(s.name) is s:
                    d.append(("virtual table" if s.name.endswith("@3") else "virtual segment", s.name, _align4(s.size), s))
                elif not s.virtual and s.cls == "BSS":
                    b.append(("segment", s.name, _align4(s.size), s))
        out[key] = {"_DATA": d, "_BSS": b}
    return out


def read_log(path, names):
    """ilink32's messages: (unresolved [(symbol, referencing key)], duplicates {symbol: {keys}}, other)."""
    unres, dups, other = [], collections.defaultdict(set), []
    pu = re.compile(r"Error: Unresolved external '(.*)' referenced from (\S+)")
    pd = re.compile(r"Warning: Public symbol '(.*)' defined in both module (\S+) and (\S+)")
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip()
            m = pu.match(line)
            if m:
                unres.append((m.group(1), names.key(m.group(2))))
                continue
            m = pd.match(line)
            if m:
                dups[m.group(1)] |= {names.key(m.group(2)), names.key(m.group(3))}
                continue
            if line.startswith(("Error", "Fatal", "Warning")):
                other.append(line)
    return unres, dups, other


def unresolved_kind(sym):
    if re.match(r"_(IID|CLSID|GUID)_", sym):
        return "GUID data"
    if "(" in sym:
        return "functions"
    if re.search(r"[0-9A-F]{6}$", sym):
        return "address-named"
    return "data"


def cmd_link(cfg, a):
    if getattr(a, "state", None):
        cfg.state = os.path.abspath(a.state)
    t0 = time.time()
    out = os.path.abspath(a.out) if a.out else link_dir(cfg)
    if os.path.abspath(out).startswith(cfg.root + os.sep) or os.path.abspath(out) == cfg.root:
        print("ssm link: --out must be outside the repository")
        return 2
    os.makedirs(link_dir(cfg), exist_ok=True)
    os.makedirs(out, exist_ok=True)
    lock = open(os.path.join(link_dir(cfg), ".lock"), "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        print("ssm link: another link is running in this checkout")
        return 2
    sources = cfg.sources()
    built = bcc.build(cfg, sources, getattr(a, "jobs", None))
    failed = sorted(_rel(cfg, s) for s, r in built.items() if r[0] is None)
    ncomp = sum(1 for r in built.values() if r[2] > 0)
    t1 = time.time()
    prefix = prefix_up(cfg)
    stage = os.path.join(prefix, "drive_c", "l")
    try:
        asm = assemble(cfg, prefix, asm_sources(cfg))
        asm_bad = {_rel(cfg, s): log for s, (o, log) in asm.items() if o is None}
        asm_objs = {_rel(cfg, s): o for s, (o, _) in asm.items() if o}
        res_entries = resources(cfg)
        rc_built = compile_rc(cfg, prefix, res_entries)
        rc_bad = {k: log for k, (p, log) in rc_built.items() if p is None}
        rc_warn = {k: log for k, (p, log) in rc_built.items() if p and log}
        t2 = time.time()
        order_path = cfg.order
        if a.derive_order:
            print(derive(cfg, order_path, asm_objs))
        if not os.path.exists(order_path):
            print("ssm link: no %s; `ssm link --derive-order` writes one from state/" % ORDER)
            return 2
        members, bystem = member_index(cfg)
        blobs = {}
        for lib, rt in libraries(cfg):
            if not rt:
                for name, blob in lib_members(lib):
                    blobs.setdefault("%s:%s" % (os.path.basename(lib), name), blob)
        srcs = {_rel(cfg, s): s for s in sources}
        tokens, named, problems = [], set(), []
        tokens.append(("c0w32.obj", "startup", startup(cfg)))
        named.add("c0w32.obj")
        mdir = os.path.join(link_dir(cfg), "members")
        shutil.rmtree(mdir, ignore_errors=True)
        for key, comment, line in parse_order(order_path):
            if key is None or key in named:
                continue
            named.add(key)
            if ":" in key:
                lib, mem = key.split(":", 1)
                if key in blobs:
                    p = os.path.join(mdir, "%04d.obj" % len(tokens))
                    os.makedirs(mdir, exist_ok=True)
                    with open(p, "wb") as f:
                        f.write(blobs[key])
                    tokens.append((key, "library member", p))
                elif mem not in members:
                    problems.append("%s: no such library member" % key)
                continue                                    # a runtime member: searched by ilink32
            ext = os.path.splitext(key)[1].lower()
            if ext == ".cpp":
                if key not in srcs:
                    problems.append("%s: no such source (or excluded)" % key)
                elif built[srcs[key]][0] is None:
                    problems.append("%s: did not compile; left out" % key)
                else:
                    tokens.append((key, "C++", built[srcs[key]][0]))
            elif ext == ".asm":
                if key in asm_objs:
                    tokens.append((key, "assembly", asm_objs[key]))
                else:
                    problems.append("%s: %s; left out" % (key, "did not assemble: " + asm_bad[key].splitlines()[0][:120]
                                                         if key in asm_bad else "no such source"))
            elif ext == ".obj":
                p = os.path.join(cfg.src, key)
                if os.path.exists(p):
                    tokens.append((key, "prebuilt", p))
                else:
                    problems.append("%s: no such object" % key)
            else:
                problems.append("%s: not a module line" % key)
        unnamed = [k for k in sorted(srcs) if k not in named and built[srcs[k]][0]]
        for k in unnamed:
            tokens.append((k, "C++ (not in link.order)", built[srcs[k]][0]))
        # stage
        shutil.rmtree(stage, ignore_errors=True)
        os.makedirs(stage)
        names = []
        hashes = {}
        for i, (key, what, p) in enumerate(tokens):
            shutil.copy(p, os.path.join(stage, "%04d.obj" % i))
            names.append("c:\\l\\%04d.obj" % i)
            if what != "library member":
                hashes[key] = file_sha1(p)
        libs = []
        for lib, _ in libraries(cfg):
            shutil.copy(lib, os.path.join(stage, os.path.basename(lib)))
            libs.append("c:\\l\\" + os.path.basename(lib))
        libs.append("c:\\BC5\\LIB\\import32.lib")
        res = []
        for i, (key, path) in enumerate((k, rc_built[k][0]) for k, _, _ in res_entries if rc_built[k][0]):
            shutil.copy(path, os.path.join(stage, "r%03d.res" % i))
            res.append("c:\\l\\r%03d.res" % i)
        rsp = (" ".join(FLAGS) + " -Lc:\\BC5\\LIB " + " +\r\n".join(names) + ", c:\\l\\%s, c:\\l\\%s, " % (EXE, MAP)
               + " +\r\n".join(libs) + ", , " + " +\r\n".join(res) + "\r\n")
        with open(os.path.join(stage, "ilink.rsp"), "w") as f:
            f.write(rsp)
        t3 = time.time()
        r = subprocess.run(["wine", "c:\\BC5\\BIN\\ilink32.exe", "@c:\\l\\ilink.rsp"], cwd=stage, env=bcc._env(prefix),
                           stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace", timeout=900)
        t4 = time.time()
        with open(os.path.join(out, LOG), "w") as f:
            f.write(r.stdout + r.stderr)
        for n in (EXE, MAP):
            p = os.path.join(stage, n)
            if os.path.exists(os.path.join(out, n)):
                os.unlink(os.path.join(out, n))
            if os.path.exists(p):
                shutil.copy(p, os.path.join(out, n))
        with open(os.path.join(out, TOKENS), "w") as f:
            for i, (key, what, p) in enumerate(tokens):
                f.write("%04d.obj\t%s\t%s\t%s\n" % (i, key, what, p))
    finally:
        shutil.rmtree(stage, ignore_errors=True)
        shutil.rmtree(os.path.join(link_dir(cfg), "members"), ignore_errors=True)
        prefix_down(cfg)
    exe = os.path.join(out, EXE)
    ok = os.path.exists(exe) and os.path.getsize(exe) > 0
    # the stamp: the fields ilink32 fills with the link time or buffer contents, set to the original's
    # (stamp.py); nothing else is written
    stamped, stamp_line = None, "stamp: skipped (--no-stamp)"
    if ok and not getattr(a, "no_stamp", False):
        from . import stamp
        try:
            stamped = stamp.stamp(exe, cfg.exe, cfg)
            stamp_line = stamp.line(stamped)
        except stamp.Refused as e:
            stamped = {"refused": str(e)}
            stamp_line = "stamp: refused, nothing written: %s" % e
    names_ = Names(tokens, bystem)
    unres, dups, other = read_log(os.path.join(out, LOG), names_)
    pulled, held, nbad = [], True, 0
    if os.path.exists(os.path.join(out, MAP)):
        segs, _ = read_map(os.path.join(out, MAP))
        seen = set()
        for seg in ("_TEXT", "_DATA", "_BSS"):
            for va, ln, m in segs.get(seg, []):
                kind, v = _clean_name(m)
                if kind == "lib":
                    k = names_.key(m)
                    if k not in named and k not in seen:
                        seen.add(k)
                        pulled.append(k)
        seq = [v for va, ln, m in segs.get("_TEXT", []) for kind, v in [_clean_name(m)] if kind == "tok"]
        nbad = sum(1 for x, y in zip(seq, seq[1:]) if y < x)
        held = nbad == 0
    rep = {"exe": exe if ok else None, "exit": r.returncode, "unresolved": unres,
           "duplicates": {k: sorted(v) for k, v in dups.items()}, "pulled": pulled, "order_held": held,
           "order_breaks": nbad, "tokens": len(tokens), "unnamed": unnamed, "problems": problems,
           "failed": failed, "asm_failed": asm_bad, "other": other,
           "resources": [k for k, _, _ in res_entries if rc_built[k][0]], "rc_failed": rc_bad, "rc_warnings": rc_warn,
           "stamp": stamped, "objects": hashes, "order": file_sha1(order_path)}
    with open(os.path.join(out, REPORT), "w") as f:
        json.dump(rep, f, indent=1)
    kinds = collections.Counter(w.split(" (")[0] for _, w, _ in tokens)
    print("link: %d objects (%s); ilink32 exit %d; %s" % (
        len(tokens), ", ".join("%d %s" % (n, w) for w, n in kinds.most_common()), r.returncode,
        "PE written: " + exe if ok else "no PE written"))
    if ok:
        print(stamp_line)
    for p in problems:
        print("  %s" % p)
    for k in failed:
        print("  did not compile: %s" % k)
    for k, log in sorted(asm_bad.items()):
        print("  did not assemble, left out: %s: %s" % (k, (log.strip().splitlines() or ["?"])[0][:140]))
    nres = len(rep["resources"])
    print("resources: %d file%s given to ilink32%s" % (nres, "" if nres == 1 else "s",
          " (%s)" % ", ".join(rep["resources"]) if a.full or nres <= 8 else ""))
    for k, log in sorted(rc_bad.items()):
        print("  did not compile, left out: %s: %s" % (k, (log.strip().splitlines() or ["?"])[0][:140]))
    for k, log in sorted(rc_warn.items()):
        for line in log.splitlines():
            print("  brcc32: %s: %s" % (k, line[:140]))
    if unnamed:
        print("  %d sources not in %s, linked last: %s" % (len(unnamed), ORDER, ", ".join(unnamed[:6]) +
                                                          (" ..." if len(unnamed) > 6 else "")))
    byk = collections.defaultdict(list)
    for sym, who in unres:
        byk[unresolved_kind(sym)].append((sym, who))
    print("unresolved externals: %d%s" % (len(unres), " (%s)" % ", ".join(
        "%d %s" % (len(v), k) for k, v in sorted(byk.items(), key=lambda kv: -len(kv[1]))) if unres else ""))
    for k, v in sorted(byk.items(), key=lambda kv: -len(kv[1])):
        if a.full:
            for sym, who in v:
                print("  %-14s %s  (from %s)" % (k, sym, who))
        else:
            print("  %-14s %s%s" % (k, ", ".join(s for s, _ in v[:3]), ", ..." if len(v) > 3 else ""))
    groups = collections.defaultdict(list)
    for sym, mods in dups.items():
        groups[tuple(sorted(mods))].append(sym)
    print("duplicate publics: %d symbols in %d groups of modules" % (len(dups), len(groups)))
    for mods, syms in sorted(groups.items(), key=lambda kv: (-len(kv[1]), kv[0])):
        print("  %s: %d (%s)" % (" = ".join(mods), len(syms), ", ".join(sorted(syms)) if a.full else
                                 ", ".join(sorted(syms)[:2]) + (", ..." if len(syms) > 2 else "")))
    print("library members pulled that %s does not name: %d%s" % (ORDER, len(pulled), (": " + ", ".join(pulled))
                                                                    if pulled and (a.full or len(pulled) <= 12) else ""))
    print("staged order: %s" % ("held (the map's .text follows %s)" % ORDER if held
                                else "broken in %d places along the map's .text" % nbad))
    for line in other[:10]:
        print("  ilink32: %s" % line)
    print("time: %.1fs (compile %.1fs, assemble and resources %.1fs, ilink32 %.1fs)" % (time.time() - t0, t1 - t0, t2 - t1, t4 - t3))
    print("output: %s" % out)
    return 0 if ok else 1
