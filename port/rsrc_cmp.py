#!/usr/bin/env python3
"""rsrc_cmp.py STOCK.exe CLANG.exe [--show N]: compare the resources of two PE files entry by entry.

Reads the .rsrc directory tree (type / name / language) of both, and for every entry prints whether it is in both,
the data sizes, and whether the bytes are equal.  Last line: `resources: N stock, M clang, K equal, D differ,
A only stock, B only clang`.  --show N prints the first differing byte offsets of each differing entry.  stdlib only."""
import struct, sys

TYPES = {1: 'CURSOR', 2: 'BITMAP', 3: 'ICON', 4: 'MENU', 5: 'DIALOG', 6: 'STRING', 9: 'ACCELERATOR', 10: 'RCDATA',
         12: 'GROUP_CURSOR', 14: 'GROUP_ICON', 16: 'VERSION', 24: 'MANIFEST'}


def resources(path):
    b = open(path, 'rb').read()
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    nsec = struct.unpack_from('<H', b, pe + 6)[0]
    opt = struct.unpack_from('<H', b, pe + 20)[0]
    rsrc_rva = struct.unpack_from('<I', b, pe + 24 + 96 + 2 * 8)[0]   # data directory 2 (PE32)
    secs = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        vsz, va, rsz, rptr = struct.unpack_from('<IIII', b, o + 8)
        secs.append((va, max(vsz, rsz), rptr))

    def off(rva):
        for va, sz, rptr in secs:
            if va <= rva < va + sz:
                return rptr + rva - va
        raise ValueError(hex(rva))
    root = off(rsrc_rva)

    def name(v):
        if v & 0x80000000:
            o = root + (v & 0x7fffffff)
            n = struct.unpack_from('<H', b, o)[0]
            return b[o + 2:o + 2 + 2 * n].decode('utf-16-le')
        return v

    def walk(o, depth, path, out):
        nn, ni = struct.unpack_from('<HH', b, o + 12)
        for i in range(nn + ni):
            nv, ov = struct.unpack_from('<II', b, o + 16 + 8 * i)
            p = path + [name(nv)]
            if ov & 0x80000000:
                walk(root + (ov & 0x7fffffff), depth + 1, p, out)
            else:
                drva, dsz = struct.unpack_from('<II', b, root + ov)
                out[tuple(p)] = b[off(drva):off(drva) + dsz]
    out = {}
    walk(root, 0, [], out)
    return out


def main():
    a, c = resources(sys.argv[1]), resources(sys.argv[2])
    show = int(sys.argv[sys.argv.index('--show') + 1]) if '--show' in sys.argv else 0
    eq = dif = 0
    for k in sorted(set(a) | set(c), key=lambda k: tuple(str(x) for x in k)):
        t = TYPES.get(k[0], k[0])
        lab = '%-12s %-22s %5s' % (t, k[1], k[2])
        if k not in c:
            print('only stock  %s  %d bytes' % (lab, len(a[k])))
        elif k not in a:
            print('only clang  %s  %d bytes' % (lab, len(c[k])))
        elif a[k] == c[k]:
            eq += 1
            print('equal       %s  %d bytes' % (lab, len(a[k])))
        else:
            dif += 1
            offs = [i for i in range(min(len(a[k]), len(c[k]))) if a[k][i] != c[k][i]]
            print('DIFFERENT   %s  %d / %d bytes, %d bytes differ%s' % (lab, len(a[k]), len(c[k]), len(offs),
                  ('  first at ' + ', '.join('%#x' % x for x in offs[:show])) if show else ''))
    print('resources: %d stock, %d clang, %d equal, %d differ, %d only stock, %d only clang' % (
        len(a), len(c), eq, dif, len(set(a) - set(c)), len(set(c) - set(a))))


if __name__ == '__main__':
    main()
