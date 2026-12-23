"""A header-static series placed from the DIFF function that follows it (`Resolver._series_before_diff`).

    PYTHONPATH=. python3 scripts/test_series.py

`ssHudMtrRadar.cpp` opens with the ten `static` functions of the query headers, and the original has
the same ten, byte for byte, at 0x00516af0 .. 0x00516bc8, immediately before the `HudMtrRadar`
constructor at 0x00516be4, which is DIFF.  The file is judged alone (as `ssm tu` judges it):

- positive: the ten are placed at the original's addresses and MATCH;
- negative: one fixed byte of one function of the run changed in the loaded object (the first, a
  middle one and the last, each alone) and nothing of the run is placed by the rule;
- negative: a marker on one function of the run that disagrees with the walk, and nothing is placed."""
import os
import sys

from ssm import bcc, scan as scanmod
from ssm.cli import load_symbols, label_of
from ssm.config import Config
from ssm.match import Resolver, MATCH, DIFF, _gaps, search

FILE = "engine/SimGui/code/ssHudMtrRadar.cpp"
CTOR = 0x00516be4
WANT = [0x00516af0, 0x00516b08, 0x00516b10, 0x00516b20, 0x00516b48, 0x00516b64, 0x00516b8c, 0x00516ba8,
        0x00516bbc, 0x00516bc8]


def judge(cfg, image, obj, src, change=None):
    """Load the object afresh, let `change(units)` alter it, resolve it alone; the code units in order."""
    scanmod._IMG, scanmod._ROOT, scanmod._SOURCES = image, cfg.obj, {label_of(cfg, src): src}
    path, err, loaded = scanmod._load(obj)
    assert err is None, err
    objs = [o for o, _ in loaded]
    units = [u for _, us in loaded for u in us]
    if change:
        change(units)
    seeds = load_symbols(cfg)
    r = Resolver(image, units, seeds.trim(objs), None)
    r.placed = {}
    r.run()
    row = sorted((u for u in units if u.is_code and not u.sec.virtual), key=lambda u: (u.sec.index, u.off))
    return row


def flip(k):
    """A change that alters the first fixed byte of the k-th code unit (and searches it again)."""
    def change(units):
        row = sorted((u for u in units if u.is_code and not u.sec.virtual), key=lambda u: (u.sec.index, u.off))
        u = row[k]
        a, b = _gaps(u)[0]
        d = bytearray(u.sec.data)
        d[u.off + a] ^= 0x01
        u.sec.data = bytes(d) if isinstance(u.sec.data, bytes) else d
        u.cands = search(scanmod._IMG, u)
    return change


def mark(k, va):
    def change(units):
        row = sorted((u for u in units if u.is_code and not u.sec.virtual), key=lambda u: (u.sec.index, u.off))
        row[k].mark = va
    return change


def main():
    cfg = Config()
    src = os.path.join(cfg.src, FILE)
    built = bcc.build(cfg, [src])
    obj = built[src][0]
    assert obj, built[src][1]
    image = scanmod.pe.Image(cfg.exe)
    bad = 0

    row = judge(cfg, image, obj, src)
    ctor = row[len(WANT)]
    assert ctor.va == CTOR and ctor.status == DIFF, (ctor.name, ctor.va, ctor.status)
    got = [(u.va, u.status, u.how) for u in row[:len(WANT)]]
    ok = all(va == w and st == MATCH and how == "series" for (va, st, how), w in zip(got, WANT))
    print("%s positive: %s" % ("ok  " if ok else "FAIL", ", ".join("%s %s" % ("0x%08x" % v if v else "-", s) for v, s, _ in got)))
    bad += not ok

    for k in (0, 4, len(WANT) - 1):
        row = judge(cfg, image, obj, src, flip(k))
        hit = [u.name for u in row[:len(WANT)] if u.how == "series" or (u.va in WANT and u.status == MATCH)]
        ok = not hit
        print("%s one byte of %s changed: %s" % ("ok  " if ok else "FAIL", row[k].name,
                                                 "nothing of the run placed" if ok else "placed: " + " ".join(hit)))
        bad += not ok

    row = judge(cfg, image, obj, src, mark(2, WANT[2] + 4))
    hit = [u.name for u in row[:len(WANT)] if u.how == "series"]
    ok = not hit
    print("%s a disagreeing marker on %s: %s" % ("ok  " if ok else "FAIL", row[2].name,
                                                 "nothing placed" if ok else "placed: " + " ".join(hit)))
    bad += not ok
    print("FAILED %d" % bad if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
