"""`ssm link` and `ssm image` on the tree as it is: the invariants that hold today.

    PYTHONPATH=. python3 scripts/test_link.py

Links into a scratch directory under the checkout's /dev/shm scratch (never the repository), runs
`ssm image` on the result, and checks: a PE is written; image base, entry point and section names,
order and flags are the original's; the 11 import DLLs in the original's order with the original's
names; 314 import thunks in the original's order; the 31 resources, compiled from the .rc scripts, with
the original's data, directory order and .rsrc layout; no order inversion along .text; two links of the
same objects give the same report (apart from the time and the output path) and, stamped, the same
bytes; every stamped field holds the original's value and the export module name is the original's;
a --no-stamp link differs from the stamped one only inside the stamped fields.  It prints the
summary line.  The numbers that are expected to move (modules at their address, size differences,
unresolved externals) are reported by `ssm image`, not asserted here."""
import os
import re
import shutil
import subprocess
import sys

from ssm import image, link, pe, stamp
from ssm.config import Config

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DLLS = ["ADVAPI32.dll", "KERNEL32.dll", "WSOCK32.dll", "COMCTL32.dll", "COMDLG32.dll", "GDI32.dll", "SHELL32.dll",
        "USER32.dll", "WINMM.dll", "DSOUND.dll", "OLE32.dll"]


def run(*args):
    r = subprocess.run([os.path.join(ROOT, "bin", "ssm")] + list(args), cwd=ROOT, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def stable(text):
    return [l for l in text.splitlines() if not l.startswith(("time:", "output:", "link: "))] + \
        [re.sub(r"PE written: \S+", "PE written", l) for l in text.splitlines() if l.startswith("link: ")]


HAND = "engine/Window/Code/gwLog.cpp"                  # a module state/ has no address for


def test_derive(cfg, out, check):
    """`link --derive-order` on a copy of link.order: a module with no address, put by hand among the
    placed ones (as a worker put ssForceScopeHandler.cpp after editCamera.cpp, with a `# 0xVA`),
    keeps its place; a module with no line is appended and the report says the order changed; a
    second derive changes nothing and says nothing of a change."""
    asm_objs = {link._rel(cfg, s): link._asm_obj(cfg, s) for s in link.asm_sources(cfg) if link.asm_fresh(cfg, s)}
    order = os.path.join(out, "link.order")
    with open(os.path.join(ROOT, link.ORDER)) as f:
        text = f.read()
    lines = [l for l in text.splitlines() if not l.startswith(HAND + " ")]
    assert len(lines) == len(text.splitlines()) - 1, "%s is not in link.order's no-address list" % HAND
    k = next(i for i, l in enumerate(lines) if l.startswith("game/code/editCamera.cpp "))
    lines.insert(k + 1, "%-56s # 0x0040d9cc" % HAND)
    gone = next(l for l in lines if l.startswith("engine/Window/Code/gwEditProxy.cpp ")).split()[0]
    lines = [l for l in lines if not l.startswith(gone + " ")]
    with open(order, "w") as f:
        f.write("\n".join(lines) + "\n")
    rep = link.derive(cfg, order, asm_objs)
    keys = [key for key, _, _ in link.parse_order(order) if key]
    check(keys[keys.index("game/code/editCamera.cpp") + 1] == HAND and "kept where they were put by hand" in rep,
          "derive: a hand-placed module with no address keeps its place (%s)" % rep.splitlines()[-1])
    check(gone in keys and "the link order changed" in rep and gone in rep,
          "derive: a module with no line is appended, and the report says the order changed")
    with open(order) as f:
        first = f.read()
    rep2 = link.derive(cfg, order, asm_objs)
    with open(order) as f:
        second = f.read()
    check(first == second and "the link order changed" not in rep2, "derive: a second derive changes nothing")


def _account(cfg, exe, key, seg):
    """(total, not attributed) of `ssm image KEY --why`'s account of one data segment."""
    import io
    from ssm import imgdata
    buf = io.StringIO()
    imgdata.why_data(cfg, exe, key, [seg], out=buf)
    m = re.search(r"^%s total ([+-]\d+) over \d+ items?(?: \(([+-]\d+) not attributed\))?$" % seg, buf.getvalue(), re.M)
    return (int(m.group(1)), int(m.group(2) or 0)) if m else (None, buf.getvalue()[-300:])


def test_data(cfg, exe, r, check):
    """The data segments: the link's layout model gives every source module's extent in the map; a
    module whose data is the original's shows no difference, in the list or in its account; the
    accounts of three modules add up to their line in the list with nothing unattributed; a _BSS
    base among the original's initialised data (as ssHudMtrChatRecieve's and ssPlayDelegate's were,
    which made pairs of about +-300000) is set aside and listed, and makes no pair."""
    out_dir = os.path.dirname(exe)
    segs, bases = link.read_map(os.path.join(out_dir, link.MAP))
    _, bystem = link.member_index(cfg)
    names = link.Names(link.read_tokens(out_dir), bystem)
    lay = link.data_layout(cfg, out_dir)
    bad = []
    for seg in ("_DATA", "_BSS"):
        rows = [(va, names.key(m)) for va, ln, m in segs[seg]]
        end = bases[seg][0] + bases[seg][1]
        for i, (va, k) in enumerate(rows):
            ext = (rows[i + 1][0] if i + 1 < len(rows) else end) - va
            if k.endswith(".cpp") and sum(p[2] for p in lay.get(k, {}).get(seg, [])) != ext:
                bad.append("%s %s" % (seg, k))
    check(not bad, "the link's data layout gives every source module's _DATA and _BSS extent in the map (differ: %s)" % bad[:4])
    sizes = {seg: {k: d for d, k, og, between in r["modules"][seg]["sizes"]} for seg in ("_DATA", "_BSS")}
    for key in ("game/code/main.cpp", "game/code/PlayerManager.cpp", "game/code/ssHercPlugin.cpp"):
        total, left = _account(cfg, exe, key, "_DATA")
        check(key not in sizes["_DATA"] and total == 0 and left == 0,
              "%s: its _DATA is the original's size, in the list and in its account (%s, %s)" % (key, total, left))
    for key, seg in (("game/code/ssSquadCommand.cpp", "_DATA"), ("game/code/ssFootprints.cpp", "_DATA"),
                     ("engine/SimGui/code/simGuiTagsEngine.cpp", "_BSS")):
        total, left = _account(cfg, exe, key, seg)
        check(total == sizes[seg].get(key, 0) and left == 0,
              "image %s --why: the %s account adds up to %+d with nothing unattributed (%s, %s)" % (
                  key, seg, sizes[seg].get(key, 0), total, left))
    # the formerly bogus pairs, rebuilt: two modules whose _BSS base state/ puts among initialised data
    tmp = os.path.join(cfg.work, "test-link-state")
    shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    fake = {"game/code/ssDamageCtor": 0x006f3200, "engine/SimGui/code/simGuiTagsEngine": 0x006f938c}
    for n in ("symbols.tsv", "progress.json"):
        shutil.copy(os.path.join(cfg.state, n), tmp)
    with open(os.path.join(cfg.state, "functions.tsv")) as f, open(os.path.join(tmp, "functions.tsv"), "w") as g:
        for line in f:                                 # no matched operand: the base is data.tsv's
            p = line.split("\t")
            if p[3] in fake and p[1] in ("MATCH", "REF"):
                p[1] = "DIFF"
            g.write("\t".join(p))
    with open(os.path.join(cfg.state, "data.tsv")) as f, open(os.path.join(tmp, "data.tsv"), "w") as g:
        for line in f:
            p = line.split("\t")
            if p[2] in fake and p[3] == "_BSS":
                p[0] = "0x%08x" % fake[p[2]]
            g.write("\t".join(p))
    keep = cfg.state
    cfg.state = tmp
    try:
        r2 = image.compare(cfg, exe, functions=False)
    finally:
        cfg.state = keep
    shutil.rmtree(tmp, ignore_errors=True)
    flagged = dict(r2["modules"]["_BSS"]["flagged"])
    check(all(("initialised in the original: in _DATA at 0x%08x" % va) in flagged.get(k + ".cpp", "") for k, va in fake.items()),
          "a _BSS base among initialised data is set aside as initialised in the original (%s)" % sorted(flagged))
    big = [(d, k) for seg in ("_DATA", "_BSS") for d, k, og, between in r2["modules"][seg]["sizes"] if abs(d) >= 100000]
    check(not big and r2["modules"]["_BSS"]["differ"] == r["modules"]["_BSS"]["differ"],
          "and it makes no size pair (no line of 100000 bytes or more: %s; _BSS modules that differ: %d, as before)" % (
              big, r2["modules"]["_BSS"]["differ"]))
    rc, text = run("image", "src/game/code/main.cpp")
    check(rc == 2 and "Traceback" not in text, "image FILE.cpp without --why refuses cleanly (%s)" % text.strip()[:80])
    for cmd in ("outline", "data"):
        rc, text = run(cmd, "game/code/main.cpp")
        check(rc == 0 and "Traceback" not in text, "%s takes a path under src/ without the prefix" % cmd)


def test_stamp(cfg, out, exe, stamped, check):
    """The stamp: every field it sets holds the original's value; the export module name is the
    original's without patching; a --no-stamp link of the same objects differs from the stamped one
    only inside the stamped fields (and does differ there: the time stamps at least)."""
    pairs = stamp.all_pairs(cfg, exe, cfg.exe)
    with open(cfg.exe, "rb") as f:
        g = f.read()
    bad = [f.key for f, h in pairs if (h is None and not f.key.startswith("unwritten "))
           or (h is not None and stamped[f.off:f.off + f.size] != g[h.off:h.off + h.size])]
    kinds = {f.key.split(" ")[0] for f, _ in pairs}
    check(not bad and {"coff.TimeDateStamp", "export", "resource", "import", "hint/name", "thunk", "unwritten"} <= kinds,
          "every stamped field (%d) equals the original's (differ or unpaired: %s)" % (len(pairs), bad[:4]))
    # the unwritten bytes of the assembled modules' _DATA: each run is bytes no record of ours writes
    # (place.unwritten), and the three modules the original holds buffer copies in are paired
    from ssm import place
    rows, _, _ = image._layout(cfg, out, os.path.join(out, link.MAP))
    blank = place.unwritten(cfg, out, rows)
    io = pe.Image(exe)
    buf = [(f, h) for f, h in pairs if f.key.startswith("unwritten ")]
    sec = next(s for s in io.sections if s[0] == ".data")
    va = {f.key: sec[1] + f.off - sec[4] for f, _ in buf}                            # .data: VA from file offset
    outside = [f.key for f, _ in buf if not all(v in blank for v in range(va[f.key], va[f.key] + f.size))]
    mods = {f.key.split(" ")[1] for f, h in buf if h is not None}
    check(not outside and {"rbgfx.lib:p_scane.asm", "rbgfx.lib:p_rastdc.asm", "rbgfx.lib:g_timer.asm"} <= mods,
          "the buffer runs (%d, %d bytes) are bytes no record writes (outside: %s), paired in p_scane, p_rastdc, "
          "g_timer (%s)" % (len(buf), sum(f.size for f, _ in buf), outside[:3], sorted(mods)))
    r = image.compare(cfg, exe, functions=False)
    check(r["exports"]["dll"] == r["exports"]["dll_original"] == "xrBStarsiege.exe",
          "the export module name is the original's (%r)" % r["exports"]["dll"])
    check(not r["noise"]["differ"] and r["noise"]["stamped"] == "yes", "ssm image: (a) no stamped field differs")
    raw = os.path.join(out, "no-stamp")
    shutil.rmtree(raw, ignore_errors=True)
    rc, text = run("link", "--out", raw, "--no-stamp")
    unst = os.path.join(raw, link.EXE)
    check(rc == 0 and os.path.exists(unst) and "stamp: skipped (--no-stamp)" in text, "ssm link --no-stamp writes a PE")
    if os.path.exists(unst):
        with open(unst, "rb") as f:
            u = f.read()
        inside = {x for f, _ in stamp.all_pairs(cfg, unst, cfg.exe) for x in range(f.off, f.off + f.size)}
        d = [i for i in range(len(u)) if u[i] != stamped[i]] if len(u) == len(stamped) else None
        check(d is not None and d and all(i in inside for i in d),
              "--no-stamp output differs from the stamped one only in the stamped fields (%s bytes differ, %s outside)" % (
                  len(d) if d is not None else "size", sum(1 for i in d if i not in inside) if d else "-"))
        r2 = image.compare(cfg, unst, functions=False)
        check(r2["noise"]["differ"] and r2["noise"]["stamped"] == "no-stamp",
              "ssm image says a --no-stamp PE was not stamped (%d fields differ)" % len(r2["noise"]["differ"]))
    shutil.rmtree(raw, ignore_errors=True)


class _Img:
    """A stand-in image for image.data_account: memory and relocation flags from 0x1000."""
    def __init__(self, mem, relocs):
        self.mem = bytearray(mem)
        self.reloc = bytearray(len(mem))
        for off in relocs:
            self.reloc[off] = 1

    def off(self, va):
        return va - 0x1000

    def bytes_at(self, va, n):
        return bytes(self.mem[va - 0x1000:va - 0x1000 + n])


def test_data_account(check):
    """The data account clips each module to its extent in the original (content past it is the next module's) and
    calls pointers into a module that sits off as a whole `target moved`, not `elsewhere` (synthetic images)."""
    import struct
    from ssm import image
    og = bytearray(0x40)
    ours = bytearray(0x40)
    og[0:8] = b"AAAAAAAA"                       # A: 8 bytes in the original, then B
    og[8:16] = b"BBBBBBBB"
    ours[0:8] = b"AAAAAAAA"                     # ours A: 12 bytes (4 more), then B
    ours[8:12] = b"aaaa"
    ours[12:20] = b"BBBBBBBB"
    # C at 0x1020 in both: two pointers into T (ours T at 0x1030, no original address); the original's 8 further on
    for j, (vo, vg) in enumerate(((0x1032, 0x103a), (0x1034, 0x103c))):
        struct.pack_into("<I", ours, 0x20 + 4 * j, vo)
        struct.pack_into("<I", og, 0x20 + 4 * j, vg)
    io, ig = _Img(ours, (0x20, 0x24)), _Img(og, (0x20, 0x24))
    rows = {"_DATA": [(0x1000, 12, "A", 0x1000), (0x100c, 8, "B", 0x1008), (0x1020, 8, "C", 0x1020)],
            "_TEXT": [(0x1030, 0x10, "T", None)], "_BSS": []}
    acc = image.data_account(io, ig, rows, {"_DATA": (0x1000, 0x1000)}, [])
    check(not acc["content"] and acc["clipped"] == [("A", 12, 8)],
          "data account: a module longer than its room in the original is compared to its extent (%s; %s)"
          % (acc["content"], acc["clipped"]))
    check(not acc["other"] and acc["moved_code"] and acc["moved_code"][0][1:3] == (8, 2),
          "data account: pointers into a module that sits 8 bytes off are `target moved` (%s; %s)"
          % (acc["other"], acc["moved_code"]))
    lines = "\n".join(image.data_account_lines(acc, True))
    check("2 into a module that sits off as a whole" in lines and "points elsewhere" not in lines,
          "data account: the lines say so")


def test_placement(cfg, out, exe, r, itext, check):
    """The functions inside their modules (ssm/place.py): ours laid out as the map says, each item out of the
    original's order given a cause and a fix; the byte accounts at the modules' original addresses add up and
    the open functions at their size take bytes off, never add; `image --functions` writes the TSV; and the
    per-file check with no link (`tu`, `outline`) lists what the link lists for the modules named here."""
    from ssm import place
    p = r.get("placement")
    check(p is not None and "functions not at their place inside their modules" in image.summary_line(r),
          "ssm image measures the functions inside their modules")
    if p is None:
        return
    recs = p["recs"]
    listed = [(k, it) for k, rec in recs.items() for it in rec["listed"]]
    check(len(recs) > 500 and all(it.cause in place.CAUSES and it.fix for _, it in listed),
          "every item out of its place has a cause and a fix (%d items in %d modules)" % (len(listed), len(recs)))
    for k, rec in recs.items():
        if k in ("game/code/PlayerManager.cpp", "game/code/main.cpp"):
            check(not rec["listed"], "%s: every item at its place (fixed by source; %s)"
                  % (k, sorted(it.pretty for it in rec["listed"])))
        if k == "engine/Ts3/Code/ts_partInstance.cpp":
            # Resource<MaterialList>::unlock is reached only from the discarded copy of ~Resource (not laid out:
            # link.emitted), and Vector<TS::Face>::resize is ts_template.cpp's, a module with no address that
            # starts where that instance puts it (place.analyse)
            check(not rec["listed"] and rec["g1"] - rec["g0"] == rec["size"],
                  "ts_partInstance.cpp: nothing out of its place, its extent the original's (%s)"
                  % sorted((it.cause, it.pretty) for it in rec["listed"]))
    for name in ("as_is", "even"):
        a = p[name]
        check(sum(a["detail"].values()) == sum(a["total"].values()) <= a["compared"],
              "%s: .text bytes by module add up to the total by cause (%d of %d compared)" % (
                  name, sum(a["total"].values()), a["compared"]))
    check(sum(p["even"]["total"].values()) <= sum(p["as_is"]["total"].values()),
          "the open functions at their original size never add .text bytes (%d <= %d)" % (
              sum(p["even"]["total"].values()), sum(p["as_is"]["total"].values())))
    blank = sum(v for k, v in p["even"]["data"]["total"].items() if "ilink32" in k)
    check(blank == 0, ".data: the asm modules' unwritten bytes, stamped, differ nowhere (%d bytes)" % blank)
    check("functions inside their modules:" in itext, "ssm image prints the placement lines")
    tsv = os.path.join(out, "functions-test.tsv")
    rc, text = run("image", exe, "--functions", "--out", tsv)
    with open(tsv) as f:
        rows = f.read().split("\n")
    check(rc == 0 and rows[0] == "\t".join(place.TSV_HEAD) and len([x for x in rows[1:] if x]) == len(listed),
          "image --functions writes one TSV row per item out of its place (%d)" % len(listed))
    for k in ("game/code/PlayerManager.cpp", "engine/SimGui/code/ssGuiTabCtrl.cpp", "game/code/ssDatPlugin.cpp"):
        src = os.path.join(cfg.src, k)
        nl = place.file_check(cfg, src, cfg.obj_for(src))
        a = sorted((it.cause, it.name) for it in recs[k]["listed"] if it.cause in place.LOCAL) if k in recs else None
        b = sorted((it.cause, it.name) for it in nl["listed"]) if nl else None
        check(a is not None and a == b, "%s: the check with no link lists what the link lists (%s)" % (k, b))


def link_va(out, name):
    """A public's address in a link's map."""
    _, bases = link.read_map(os.path.join(out, link.MAP))
    text = bases["_TEXT"][0] if "_TEXT" in bases else None
    with open(os.path.join(out, link.MAP), errors="replace") as f:
        for line in f:
            m = re.match(r"\s*0001:([0-9A-F]{8})\s+(\S+)\s*$", line)
            if m and m.group(2) == name:
                return text + int(m.group(1), 16)
    return None


def test_scan_claims(cfg, out, exe, check):
    """The scan against the link (README, "Verdicts", "The linked image"): what the scan calls UNUSED the link
    does not lay out, and every virtual code segment the link lays out is not UNUSED; a module the scan places by
    link order (`_order_neighbours`) is where the map puts it; every byte the scan claims besides functions
    (alignment padding, the import thunks, the section fill) is the original's in the linked image, taken back
    by its module's distance, outside the modules of the open functions (whose size moves what follows them);
    the scan claims nothing of the open functions."""
    import bisect
    from ssm import bcc, match, place
    from ssm import scan as scanmod
    from ssm.cli import label_of
    sources = cfg.sources()
    built = bcc.build(cfg, sources)
    res, _ = scanmod.whole(cfg, [r[0] for r in built.values() if r[0]], sources={label_of(cfg, s): s for s in sources})
    units = res["units"]
    laid = {n for lst in link.emitted(cfg, out).values() for n, _ in lst}
    unused = {u.name for u in units if u.status == match.UNUSED}
    virt = {u.name for u in units if u.sec.virtual and u.is_code and u.status != match.UNUSED}
    check(unused and not unused & laid, "UNUSED: %d virtual code segments, none of them laid out by the link (%s)" % (
        len(unused), sorted(unused & laid)[:3]))
    check(not (laid & {u.name for u in units if u.sec.virtual and u.is_code}) - virt,
          "every virtual code segment the link lays out is judged, none UNUSED")
    # of a virtual segment's copies the row is the one the link lays out: a discarded copy that MATCHes (a
    # library member our source replaces) must not hide the linked copy's verdict
    from types import SimpleNamespace as NS
    from ssm.cli import rows as scan_rows
    kept = res["resolver"].kept or {}
    off = [u.name for u in scan_rows(units, kept).values()
           if u.sec.virtual and u.sec.name in kept and kept[u.sec.name] is not u.sec]
    check(kept and not off, "each virtual segment's row is the copy the link lays out (%d names; %s)" % (len(kept), off[:3]))
    s1, s2 = NS(virtual=True, name="@X@f$qv"), NS(virtual=True, name="@X@f$qv")
    u1 = NS(is_code=True, sec=s1, key="@X@f$qv", status=match.DIFF, obj=NS(exact=True))
    u2 = NS(is_code=True, sec=s2, key="@X@f$qv", status=match.MATCH, obj=NS(exact=None))
    check(scan_rows([u1, u2], {"@X@f$qv": s1})["@X@f$qv"] is u1 and scan_rows([u1, u2])["@X@f$qv"] is u2,
          "a discarded copy's MATCH does not stand for the linked copy's DIFF")
    for name in ("@%Vector$t10MountPoint%@increment$qqrv", "@%Resource$t15TS@MaterialList%@unlock$qqri"):
        check(name in unused and name not in laid, "%s: UNUSED, and not in the link" % name)
    for name, va in (("@SimGame@3$vsn", 0x0059dcfc), ("@TedPlugin@3$vsn", 0x0066d448), ("__ftol", 0x00684010),
                     ("_stricmp", 0x00684024)):
        got = {(u.va, u.status) for u in units if u.name == name}
        check(got == {(va, match.MATCH)}, "%s MATCHes at 0x%08x, where the link has it (%s)" % (
            name, va, sorted((hex(v or 0), s) for v, s in got)))
    rows, _, _ = image._layout(cfg, out, os.path.join(out, link.MAP))
    io_, ig = pe.Image(exe), pe.Image(cfg.exe)
    mp = place.Mapper(rows, place.thunk_span(io_, ig))
    order_placed = [u for u in units if u.how == "order"]
    bad = []
    ours = {r[2]: r[0] for r in rows["_TEXT"]}
    keyof = scanmod.LinkOrder(cfg, {})
    for u in order_placed:
        k = keyof.key(u.obj)
        k = next((x for x in ours if x.lower() == (k or "").lower()), k)
        if k not in ours or mp.orig(ours[k] + u.off) != u.va:
            bad.append("%s %s" % (k, u.name))
    check(order_placed and not bad, "%d functions placed by link order sit where the map puts them (differ: %s)" % (
        len(order_placed), bad[:3]))
    # the claimed bytes that are no function's
    lo, hi = ig.text
    fn = bytearray(hi - lo)
    for u in units:
        if u.status == match.MATCH and u.is_code and u.va is not None and lo <= u.va < hi:
            fn[u.va - lo:u.va - lo + u.size] = b"\1" * u.size
    seen, kinds = match.claimed(ig, units)
    inv = sorted((r[3], r[0], r[1], r[2]) for r in mp.rows if r[3] is not None)
    starts = [r[0] for r in inv]
    open_mods = {link._rel(cfg, s) for s in sources for u in units
                 if u.status == match.DIFF and not u.sec.virtual and u.obj.label == label_of(cfg, s)}
    differ, skipped, n = 0, 0, 0
    for x in range(hi - lo):
        if not seen[x] or fn[x]:
            continue
        v = lo + x
        i = bisect.bisect_right(starts, v) - 1
        if i < 0:
            continue
        og, va, ln, key = inv[i]
        if key in open_mods:
            skipped += 1
            continue
        n += 1
        if io_.mem[io_.off(va + (v - og))] != ig.mem[ig.off(v)]:
            differ += 1
    check(n and not differ, "the %d claimed bytes besides functions (padding %d, thunks %d, fill %d) are the original's "
          "in the link (%d differ; %d in the open functions' modules not compared)" % (
              n, kinds.get("padding", 0), kinds.get("thunks", 0), kinds.get("fill", 0), differ, skipped))
    at = {u.va for u in units if u.status == match.MATCH}
    opened = [u for u in units if u.status == match.DIFF and u.va is not None and lo <= u.va < hi and u.va not in at
              and u.obj.path.startswith(cfg.obj)]
    if opened:
        check(not any(seen[u.va - lo + k] for u in opened for k in range(u.size)),
              "no byte of the %d open functions is claimed" % len(opened))
    else:                                                # 2026-12-09: nothing is open, so nothing may be left out
        check(all(seen[x] for x in range(hi - lo)), "no function is open and every byte of .text is claimed")


def test_relocs_synthetic(check):
    """ssm/relocs.py's reading of an order, on made-up blocks: interleaved targets are one in the original,
    a group in two places is two, the last entries at the head of their own group are a rotation."""
    from ssm import relocs, omf
    A, R = omf.ABS, omf.REL
    # the rule: groups by target in the order of their last fixup, each in record order; a fixup of the
    # other kind closes a target's group
    check(relocs.group_order([("a", False), ("b", False), ("a", False), ("c", False)]) == [1, 0, 2, 3],
          "relocs: groups stand at their last fixup (b, a a, c)")
    check(relocs.group_order([("a", False), ("b", False), ("a", True), ("a", False)]) == [0, 1, 3],
          "relocs: a self-relative fixup closes the target's group")
    vs = list(range(0x401000, 0x401000 + 130 * 2, 2))
    t = relocs.write_pages(vs)
    check(t[0][1][:2] == vs[128:] and relocs.unchunk(t[0][1]) == vs,
          "relocs: a page's chunks of 64 are written newest first (130 entries start with the last two)")
    D = omf.Section("_DATA", "DATA", False, 0x100, 2)
    s = omf.Section("_TEXT", "CODE", False, 0x100, 1)
    s.records = ((0x10, A, D, 0), (0x20, A, "_x", 0), (0x30, A, D, 4), (0x40, A, "_y", 0), (0x50, A, D, 8))
    P = 0x401000
    S = relocs.Site
    at = {P + o: S("m", "_TEXT", t if isinstance(t, str) else t.name, not isinstance(t, str), i, P + o,
                   "v%x" % a if not isinstance(t, str) else None) for i, (o, k, t, a) in enumerate(s.records)}
    ours = [P + o for o in relocs.segment_order(s)]
    check(ours == [P + 0x20, P + 0x40, P + 0x10, P + 0x30, P + 0x50], "relocs: a segment's order (_x, _y, _DATA)")
    steps, ok = relocs.explain(s, P, {P: [P + 0x10, P + 0x20, P + 0x40, P + 0x30, P + 0x50]}, at)
    check(ok and [x[0] for x in steps] == ["split"] and steps[0][2] == ["v0"],
          "relocs: the own _DATA's first site standing apart is another target there (%s)" % steps)
    segs = [(P, "m", s, ours)]
    res = relocs.analyse([(P, ours)], [(P, [P + 0x40, P + 0x10, P + 0x20, P + 0x30, P + 0x50])], at, segs)
    f = res["findings"].get("m", [])
    check(res["blocks"]["order"] == 1 and f and f[0]["reproduced"] and f[0]["steps"][0][0] == "joined",
          "relocs: _x inside the own _DATA group in the original's order is one target with it there")
    res = relocs.analyse([(P, ours)], [(P, ours)], at, segs)
    check(res["blocks"]["equal"] == 1 and not res["findings"], "relocs: a table against itself is equal")
    # two externals of one object, the partner's only fixup on the NEXT page (ssVehicleModule, page 0x46e000:
    # _g_ssTeamsEnabled with _g_ssAllowMixedTech at 0x47b661): its group stands at the partner's fixup
    s2 = omf.Section("_TEXT", "CODE", False, 0x2000, 1)
    s2.records = ((0x10, A, "_te", 0), (0x20, A, "_q", 0), (0x30, A, "_r", 0), (0x1040, A, "_amt", 0),
                  (0x1050, A, "_far", 0))
    at2 = {P + o: S("m", "_TEXT", t, False, i, P + o, None) for i, (o, k, t, a) in enumerate(s2.records)}
    orig = {P: [P + 0x20, P + 0x30, P + 0x10]}
    addrs = {"_te": 0x6cace8, "_amt": 0x6cacea, "_far": 0x6d0000, "_q": 0x700000, "_r": 0x710000}
    steps, ok = relocs.explain(s2, P, orig, at2, addrs=addrs)
    check(ok and steps and steps[0][0] == "joined" and steps[0][1] == ("_te", "_amt"),
          "relocs: a group ending on another page is joined with a close external there (%s)" % steps)
    # the own segment's group goes on to the next page; one site (its last on this page) stands FIRST in the
    # original: that site is the other target (ssHudMtrIntDamage's `push offset Slot::Slot`, a generated
    # constructor in a virtual segment), not the run before it
    s3 = omf.Section("_TEXT", "CODE", False, 0x2000, 1)
    s3.records = ((0x10, A, D, 0), (0x20, A, D, 4), (0x30, A, D, 8), (0x40, A, D, 12), (0x1010, A, D, 16))
    at3 = {P + o: S("m", "_TEXT", t.name, True, i, P + o, "v%x" % a) for i, (o, k, t, a) in enumerate(s3.records)}
    steps, ok = relocs.explain(s3, P, {P: [P + 0x40, P + 0x10, P + 0x20, P + 0x30], P + 0x1000: [P + 0x1010]}, at3)
    check(ok and [x[0] for x in steps] == ["split"] and steps[0][2] == ["vc"],
          "relocs: the one site standing before its own segment's run is the other target (%s)" % steps)
    try:
        relocs.JOIN.update({"_te": ("one", 0), "_amt": ("one", 0)})
        got = [P + o for o in relocs.segment_order(s2)]
    finally:
        relocs.JOIN.clear()
    check(got[:3] == [P + 0x20, P + 0x30, P + 0x10], "relocs: --one's targets joined order the page as one group")
    check(relocs.differing([(1, [1, 2]), (2, [3])], [(1, [2, 1]), (2, [3])]) == [1], "relocs: differing blocks")


def test_relocs(cfg, out, exe, r, check):
    """The relocation order on the real link: every entry of a placed segment annotated, the table equal to
    itself, the object's record order a permutation of its fixups."""
    from ssm import relocs
    at, defined = relocs.sites(cfg, out)
    to = relocs.table(image.PE(exe))
    n = sum(len(es) for _, es in to)
    have = sum(1 for _, es in to for v in es if v in at)
    check(have >= n * 0.97, "relocs: %d of %d entries of our table are fixups placed from the objects and the map"
          % (have, n))
    pred = relocs.predict(cfg, out, exe=exe)
    same = sum(1 for (p, e), (q, f) in zip(to, pred) if p == q and e == f)
    check(len(pred) == len(to) and same == len(to),
          "relocs: the rule predicts our own table entry for entry: %d of %d blocks" % (same, len(to)))
    res = relocs.analyse(to, to, at, relocs.segments(cfg, out, exe=exe))
    check(res["blocks"]["equal"] == len(to), "relocs: our table against itself: every block equal")
    ro = r["relocs"].get("order")
    check(ro is not None and sum(ro["blocks"].values()) == r["relocs"]["blocks"],
          "image: the relocation blocks counted as sequences (%s)" % (ro and ro["blocks"]))
    objs = link._link_objects(cfg, out)
    ok = all(sorted(s.records, key=lambda f: f[0]) == sorted(s.fixups, key=lambda f: f[0])
             for _, os_ in objs[:40] for o in os_ for s in o.sections)
    check(ok, "omf: each section's record order holds the same fixups as its sorted list")


def main():
    cfg = Config(os.environ.get("SSM_CONFIG") or os.path.join(ROOT, "ssm.json"))
    out = os.path.join(cfg.work, "test-link")
    shutil.rmtree(out, ignore_errors=True)
    fails = []

    def check(ok, what):
        print("%s  %s" % ("ok  " if ok else "FAIL", what))
        if not ok:
            fails.append(what)

    rc, text1 = run("link", "--out", out)
    exe = os.path.join(out, link.EXE)
    check(rc == 0 and os.path.exists(exe), "ssm link exits 0 and writes a PE")
    if fails:
        print(text1)
        return 1
    with open(exe, "rb") as f:
        first = f.read()
    rc2, text2 = run("link", "--out", out)
    check(stable(text1) == stable(text2), "two links in a row give the same report")
    with open(exe, "rb") as f:
        second = f.read()
    check(first == second, "two links in a row are byte-identical after stamping")
    test_stamp(cfg, out, exe, second, check)
    test_data_account(check)
    rc, itext = run("image", exe)
    check(rc == 0, "ssm image exits 0")
    r = image.compare(cfg, exe)
    o, g = image.PE(exe), image.PE(cfg.exe)
    for f in ("opt.ImageBase", "opt.AddressOfEntryPoint", "opt.SectionAlignment", "opt.FileAlignment",
              "opt.Subsystem", "coff.Characteristics", "opt.MajorLinkerVersion", "opt.MinorLinkerVersion"):
        check(o.get(f) == g.get(f), "%s is the original's (0x%x)" % (f, g.get(f)))
    check(r["sections"]["names_equal"] and r["sections"]["flags_equal"], "section names, order and flags are the original's")
    check(r["imports"]["dlls"] == DLLS and r["imports"]["dlls_original"] == DLLS, "11 import DLLs in the original's order")
    check(r["imports"]["names_equal"], "every DLL imports the original's names in the original's order")
    check(r["thunks"]["count"] == 314 and r["thunks"]["count_original"] == 314, "314 import thunks")
    check(r["thunks"]["order_equal"], "the thunks in the original's order")
    check(r["exports"]["names_equal"], "the original's export names")
    check(r["modules"] is not None and r["modules"]["_TEXT"]["inversions"] == 0, "0 order inversions along .text")
    check(r["headers"]["stub_equal"], "the original's DOS stub")
    rs = r["resources"]
    check(len(rs["present"]) == rs["count_original"] == 31 and not rs["extra"],
          "the original's 31 resources, no other (%d present, extra: %s)" % (len(rs["present"]), rs["extra"]))
    check(len(rs["equal"]) == 31, "every resource's data bytes are the original's (differ: %s)" % rs["differ"])
    check(rs["order_equal"] and rs["offsets_equal"], "the resource directory's order and each data offset are the original's")
    check(rs["section_equal"] and rs["size"] == rs["size_original"],
          ".rsrc is the original's, byte for byte with RVAs relative to the section")
    entries = link.resources(cfg)
    check(entries and all(link.rc_fresh(cfg, p, extra) for k, p, extra in entries if p.lower().endswith(".rc")),
          "each resource script is in the object cache, fresh after the link")
    deps = [os.path.relpath(p, cfg.src).lower() for p in link.rc_deps(cfg, os.path.join(cfg.src, "engine/Ted/res/ted.rc"), [])]
    check(deps == ["engine/ted/inc/tedresource.h", "engine/ted/res/toolbar.bmp"],
          "a script's cache key covers the header it includes and the bitmap it names (%s)" % deps)
    check(image.summary_line(r) in itext, "ssm image prints the summary line")
    # the series rule: esDropPointGroup's unit opens with the header-static series at 0x0048cce0, which
    # nothing claims; ssBeam, the module before it, does not end with it
    places = link.original_places(cfg)
    check(places.get("game/code/esDropPointGroup.cpp") == 0x0048cce0,
          "esDropPointGroup.cpp starts at its series, 0x0048cce0 (0x%08x)" % places.get("game/code/esDropPointGroup.cpp", 0))
    # an address two library members match (identical functions) belongs to the run it continues: rn_nontx's
    # _GFXRenderSpanC/S are rn_filln's first two; SPLITPTH's __splitpath is FNMERGE's, WSPLTPTH's, WFNMERGE's
    for key, va in (("rbgfx.lib:rn_nontx.asm", 0x0064efa0), ("cw32mt.lib:SPLITPTH.C", 0x006bd54c)):
        check(places.get(key) == va, "%s starts at 0x%08x (0x%08x)" % (key, va, places.get(key, 0)))
    check("rbgfx.lib:rn_filln.asm" not in places and "cw32mt.lib:FNMERGE.C" not in places,
          "rn_filln.asm and FNMERGE.C have no place: the original links neither")
    # a library member's REF row has the original's bytes (its data's content differs): a placement
    check(places.get("rbgfx.lib:p_rastdc.asm") == 0x006527cc,
          "p_rastdc.asm starts at its REF _DeltaCalcTriUVQWS, 0x006527cc (0x%08x)" % places.get("rbgfx.lib:p_rastdc.asm", 0))
    # ilink32 does not write a code segment's iterated data (the runtime's `xchg bx,bx` pad in a LIDATA
    # record): RAND.C's _srand ends with 87 db in the object, 00 00 in the original and in our link
    from ssm import match, omf, pe
    lib = [l for l in cfg.raw["libs"] if l.lower().endswith("cw32mt.lib")][0]
    rand = [o for o in omf.load(os.path.expanduser(lib)) if o.member == "RAND.C"][0]
    srand = [u for u in match.split_units(rand) if u.name == "_srand"][0]
    text = [s for s in rand.sections if s.name == "_TEXT"][0]
    check(text.unwritten == ((0x1a, 0x1c),) and bytes(text.data[0x1a:0x1c]) == b"\x87\xdb",
          "RAND.C's _TEXT has one range no LEDATA gives, 0x1a..0x1c, 87 db by LIDATA (%s)" % (text.unwritten,))
    check(match._gaps(srand)[-1][1] == 0x1a and match.check(pe.Image(cfg.exe), srand, 0x006c1038),
          "_srand's compared bytes stop at its LIDATA pad, and it matches at 0x006c1038")
    check(bytes(pe.Image(exe).bytes_at(link_va(out, "_srand") + 0x1a, 2)) == b"\0\0",
          "our link leaves 00 00 where the object's LIDATA says 87 db")
    # data: g_timer.asm's _DATA has one LEDATA record (4 bytes) of 176; the original holds "Noise" at +0x64
    gt = [o for o in omf.load([p for p in cfg.libs if os.path.basename(p) == "rbgfx.lib"][0]) if o.member == "g_timer.asm"][0]
    gd = [s for s in gt.sections if s.name == "_DATA"][0]
    check(gd.unwritten == ((4, 176),) and bytes(pe.Image(cfg.exe).bytes_at(0x00725ee8 + 0x64, 5)) == b"Noise",
          "g_timer.asm's _DATA: bytes 4..176 no LEDATA gives; the original has ilink32's leftover 'Noise' there")
    bcc_objs = [o for k, os_ in link._link_objects(cfg, out) if k.endswith(".cpp") for o in os_]
    check(bcc_objs and not any(s.unwritten for o in bcc_objs for s in o.sections if not s.virtual),
          "every byte of bcc32's objects' segments is given by an LEDATA record (%d objects)" % len(bcc_objs))
    # the data account: every placed _DATA module compared at its own address; a module at its address is
    # not "shifted"; each content run lies inside its module; the account is printed by `ssm image`
    acc = r["modules"]["data_account"]
    dm = r["modules"]["_DATA"]
    check(0 < acc["modules"] <= dm["placed"],
          "data account: %d placed modules compared (of %d placed; those with no bytes are not)" % (acc["modules"], dm["placed"]))
    check(len(acc["shifted"]) <= dm["placed"] - dm["at_address"],
          "data account: %d shifted modules, %d placed modules not at their address" % (
              len(acc["shifted"]), dm["placed"] - dm["at_address"]))
    check(all(n > 0 and len(x) == n == len(y) and x != y for k, off, n, x, y in acc["content"]),
          "data account: each content run differs and has both sides' bytes")
    check("data account: " in itext, "ssm image prints the data account")
    test_placement(cfg, out, exe, r, itext, check)
    # the object cache: a source rewritten while bcc32 runs leaves the object unstamped (not fresh), so an
    # object built from a mutant's text is never taken for the restored file's (scripts/mutate.py beside
    # another command once left 328 such objects)
    from ssm import bcc
    src_ = os.path.join(cfg.src, "engine/Landscape/code/LS_Fill.cpp")
    real_run = bcc.subprocess.run

    def run_and_touch(*a, **k):
        r_ = real_run(*a, **k)
        os.utime(src_)
        return r_
    obj_ = cfg.obj_for(src_)
    bcc.subprocess.run = run_and_touch
    try:
        o_, log_, _ = bcc.compile_one(cfg, src_, bcc.prefix_up(cfg, 0))
    finally:
        bcc.subprocess.run = real_run
    check(o_ is not None and not os.path.exists(obj_ + ".json") and not bcc.fresh(cfg, src_),
          "a source touched while bcc32 compiles it: the object is written, not stamped, not fresh")
    o_, log_, _ = bcc.compile_one(cfg, src_, bcc.prefix_up(cfg, 0))
    check(o_ is not None and bcc.fresh(cfg, src_), "compiled again undisturbed: stamped and fresh")
    # --why: the items add up to the module's difference in the size list, every byte attributed
    sizes = {k: d for d, k, og, between in r["modules"]["_TEXT"]["sizes"]}
    import io
    for key in ("game/code/main.cpp", "game/code/esDropPointGroup.cpp", "game/code/ssTurbineBoostSubsystem.cpp",
                # its thunk set paired by content, the constant pool counted with onRender
                "engine/SimGui/code/ssHudMtrRadar.cpp"):
        buf = io.StringIO()
        image.why(cfg, exe, key, out=buf)
        m = re.search(r"^total ([+-]\d+) over \d+ items?(.*)$", buf.getvalue(), re.M)
        check(m is not None and int(m.group(1)) == sizes.get(key, 0) and not m.group(2),
              "image %s --why: items add up to %+d with nothing unattributed (%s)" % (key, sizes.get(key, 0),
                                                                                    m.group(0) if m else buf.getvalue()[-300:]))
        if key.endswith("ssHudMtrRadar.cpp") and sizes.get(key, 0):        # +0 since its open functions matched
            check("unclaimed" not in buf.getvalue() and "ours 2560, original 2552" in buf.getvalue(),
                  "ssHudMtrRadar --why: the nine thunks at 0x0051b52c paired by content, onRender's pool at "
                  "0x0051a564 counted with it")
    test_data(cfg, exe, r, check)
    test_relocs_synthetic(check)
    test_relocs(cfg, out, exe, r, check)
    test_scan_claims(cfg, out, exe, check)
    print(image.summary_line(r))
    test_derive(cfg, out, check)
    shutil.rmtree(out, ignore_errors=True)
    print("%d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
