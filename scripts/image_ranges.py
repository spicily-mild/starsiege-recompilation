#!/usr/bin/env python3
"""Where a linked PE of the original's layout differs from the original, by section and by module.

    python3 scripts/image_ranges.py EXE [SECTION [GAP]] [--skip LIST]

SECTION (default .text): its differing bytes in bins of 64 KB, the largest differing ranges
(differences at most GAP bytes apart, default 64) and, for .text, the differing bytes per module
(state/functions.tsv: the module of the nearest function at or below the address).  --skip LIST: a
file of source paths (one per line, a count before the path is allowed) whose modules are left out
of the per-module list and totalled apart: the files known to be out of address order.
See reference/image/README.md for when the layouts agree.
"""
import bisect
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import config     # noqa: E402  (the original's path, from ssm.json)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def sections(b):
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    nsec = struct.unpack_from('<H', b, pe + 6)[0]
    opt = struct.unpack_from('<H', b, pe + 20)[0]
    base = struct.unpack_from('<I', b, pe + 24 + 28)[0]
    out = {}
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = b[o:o + 8].rstrip(b'\0').decode()
        vsize, va, rsize, raw = struct.unpack_from('<IIII', b, o + 8)
        out[name] = (base + va, raw, rsize)
    return out


def main():
    args = sys.argv[1:]
    skip = set()
    if '--skip' in args:
        i = args.index('--skip')
        for line in open(args[i + 1]):
            parts = line.split()
            if parts:
                path = parts[-1]
                if path.startswith('src/'):
                    path = path[4:]
                skip.add(os.path.splitext(path)[0])
        del args[i:i + 2]
    a = open(args[0], 'rb').read()
    b = open(config.Config().exe, 'rb').read()
    want = args[1] if len(args) > 1 else '.text'
    gap = int(args[2]) if len(args) > 2 else 64
    va, raw, rsize = sections(b)[want]
    diffs = [k for k in range(rsize) if a[raw + k] != b[raw + k]]
    print('%s: %d differing bytes of %d' % (want, len(diffs), rsize))
    bins = {}
    for k in diffs:
        bins[k >> 16] = bins.get(k >> 16, 0) + 1
    for k in sorted(bins):
        print('   %#010x  %6d' % (va + (k << 16), bins[k]))
    runs = []
    for k in diffs:
        if runs and k - runs[-1][1] <= gap:
            runs[-1][1] = k
            runs[-1][2] += 1
        else:
            runs.append([k, k, 1])
    print('%d ranges (differences at most %d bytes apart)' % (len(runs), gap))
    for s, e, n in sorted(runs, key=lambda r: -r[2])[:40]:
        print('   %#010x..%#010x  %6d of %6d' % (va + s, va + e + 1, n, e + 1 - s))
    if want != '.text':
        return
    rows = []
    for line in open(os.path.join(ROOT, 'state', 'functions.tsv')):
        f = line.rstrip('\n').split('\t')
        if len(f) >= 5 and f[0].startswith('0x') and f[1] != 'COPY':
            rows.append((int(f[0], 16), f[3], f[4], f[1]))
    rows.sort()
    addrs = [r[0] for r in rows]
    per, skipped = {}, 0
    for k in diffs:
        i = bisect.bisect_right(addrs, va + k) - 1
        module = rows[i][1] if i >= 0 else '?'
        if module in skip:
            skipped += 1
            continue
        if module == '-':
            # a template instance or generated function: name the unit before it
            j = i
            while j >= 0 and rows[j][1] == '-':
                j -= 1
            module = '- (after %s)' % (rows[j][1] if j >= 0 else '?')
        per[module] = per.get(module, 0) + 1
    if skip:
        print('%d differing bytes in the %d modules of the skip list' % (skipped, len(skip)))
    print('%d modules differ besides (bytes, module):' % len(per))
    for module, n in sorted(per.items(), key=lambda t: -t[1])[:80]:
        print('   %6d  %s' % (n, module))


main()
