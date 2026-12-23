"""The import thunks, named from the image's import directory (`pe.Image.import_thunks`), and how the
resolver holds a call into one to OUR symbol.

    PYTHONPATH=. python3 scripts/test_imports.py

- the image: 314 thunks, one per IAT slot; 0x006c5e28 is KERNEL32's SearchPathA (the call of
  ESBasePlugin::consoleCallback no matched code made before), USER32's wsprintfA is `_wsprintfA` (cdecl:
  import32.lib's name for it, the one our objects call);
- `load_symbols` names every thunk and drops a name the matched code put on another entry's thunk;
- `TheTeamDelegate::onNewContentControl` (ssTheTeamDelegate.cpp, calls GetTickCount) judged alone with
  seeds that know no thunk: MATCH, its call settled at the GetTickCount thunk by the image;
- its call renamed in the loaded object to another import (GetVersion): REF, the thunk is another
  entry's; renamed to a name no import has: REF (before: MATCH, the call voted the name onto the thunk)."""
import os
import sys

from ssm import bcc, scan as scanmod
from ssm.cli import load_symbols, label_of
from ssm.config import Config
from ssm.match import Resolver, MATCH, REF

FILE = "game/code/ssTheTeamDelegate.cpp"
FUNC = 0x0054d320


def judge(cfg, image, obj, src, seeds, rename=None):
    scanmod._IMG, scanmod._ROOT, scanmod._SOURCES = image, cfg.obj, {label_of(cfg, src): src}
    path, err, loaded = scanmod._load(obj)
    assert err is None, err
    units = [u for _, us in loaded for u in us]
    if rename:
        for o, _ in loaded:
            for s in o.sections:
                s.fixups = [(f, k, rename if t == "GetTickCount" else t, a) for (f, k, t, a) in s.fixups]
    r = Resolver(image, units, dict(seeds), None)
    r.placed = {}
    r.run()
    u = next(u for u in units if u.va == FUNC and u.is_code)
    return u, r


def main():
    cfg = Config()
    image = scanmod.pe.Image(cfg.exe)
    bad = 0

    def check(ok, text):
        nonlocal bad
        print("%s %s" % ("ok  " if ok else "FAIL", text))
        bad += not ok

    th = image.import_thunks()
    names = image.thunk_names()
    check(len(th) == 314, "%d import thunks" % len(th))
    check(th.get(0x006c5e28, (None, None, []))[:2] == ("KERNEL32.dll", "SearchPathA")
          and names.get("SearchPathA") == 0x006c5e28, "0x006c5e28 is SearchPathA")
    check(names.get("_wsprintfA") == 0x006c6348 and th[0x006c6348][2][0] == "_wsprintfA",
          "USER32's wsprintfA is `_wsprintfA` (import32.lib's name)")
    check(all(image.bytes_at(va, 2) == b"\xff\x25" for va in th), "every thunk is `jmp dword ptr [slot]`")

    sym = load_symbols(cfg)
    check(all(sym.get(n) == va for n, va in names.items()), "load_symbols names every thunk")
    check(not any(va in set(names.values()) and names.get(n) != va for n, va in sym.items()),
          "load_symbols: no other name on a thunk")

    src = os.path.join(cfg.src, FILE)
    built = bcc.build(cfg, [src])
    obj = built[src][0]
    assert obj, built[src][1]
    at = set(names.values())
    bare = {n: va for n, va in sym.items() if va not in at}       # the seeds of a scan that knows no thunk
    u, r = judge(cfg, image, obj, src, bare)
    check(u.status == MATCH and r.symbols.get("GetTickCount") == names["GetTickCount"],
          "onNewContentControl alone, no thunk in the seeds: %s, GetTickCount at %s"
          % (u.status, hex(r.symbols.get("GetTickCount", 0))))
    u, r = judge(cfg, image, obj, src, bare, "GetVersion")
    check(u.status == REF and any(b[1] == "GetVersion" for b in u.badrefs),
          "the call renamed GetVersion: %s %s" % (u.status, u.badrefs))
    u, r = judge(cfg, image, obj, src, bare, "_ssmNotAnImport")
    check(u.status == REF and any(b[1] == "_ssmNotAnImport" and b[2] == names["GetTickCount"] for b in u.badrefs),
          "the call renamed to no import's name: %s %s" % (u.status, u.badrefs))
    print("FAILED %d" % bad if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
