#!/usr/bin/env python3
"""ctor_order.py EXE MAP: read the static-constructor table (__CTOR_LIST__) out of the linked clang exe and say in which
order its constructors run, against the module order of builds/1004/link.order (Borland's order).

MinGW's __do_global_ctors (crt, gccmain.c) runs the table from its LAST entry to its first (measured in
port/notes/RUNTIME_DIFFERENCES.md item 3).  Each table entry is resolved to its function and object file by the lld map
(-Wl,-Map).  Prints: the table size, the run order as module names, and whether that order equals the link.order order
of the same modules (OK) or the first place where it does not.  stdlib only."""
import os, re, struct, sys

TREE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def pe_sections(b):
    pe = struct.unpack_from('<I', b, 0x3c)[0]
    nsec = struct.unpack_from('<H', b, pe + 6)[0]
    opt = struct.unpack_from('<H', b, pe + 20)[0]
    base = struct.unpack_from('<I', b, pe + 24 + 28)[0]
    secs = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        va, rsz, rptr = struct.unpack_from('<III', b, o + 12)
        secs.append((va, rsz, rptr))
    return base, secs


def read32(b, base, secs, va):
    rva = va - base
    for sva, rsz, rptr in secs:
        if sva <= rva < sva + rsz:
            return struct.unpack_from('<I', b, rptr + rva - sva)[0]
    raise ValueError('address %#x not in a section' % va)


def main():
    exe, mp = sys.argv[1], sys.argv[2]
    b = open(exe, 'rb').read()
    base, secs = pe_sections(b)
    syms, obj = {}, None   # rva -> (symbol, object)
    ctor_list = refptr = None
    for ln in open(mp, errors='replace'):
        m = re.match(r'^([0-9a-f]{8}) ([0-9a-f]{8}) +\d+ {9}(\S.*)$', ln)
        if m:
            obj = m.group(3)
            continue
        m = re.match(r'^([0-9a-f]{8}) ([0-9a-f]{8}) +\d+ {17}(\S+)$', ln)
        if m:
            rva = int(m.group(1), 16)
            syms.setdefault(rva, (m.group(3), obj))
            if m.group(3) == '___CTOR_LIST__':
                ctor_list = rva
            if m.group(3) == '.refptr.___CTOR_LIST__':   # lld does not list the linker-made symbol; gccmain's pointer to it
                refptr = rva
    if ctor_list is None and refptr is not None:
        ctor_list = read32(b, base, secs, base + refptr) - base
    if ctor_list is None:
        sys.exit('___CTOR_LIST__ not in the map')
    va = base + ctor_list
    first = read32(b, base, secs, va)
    table = []
    va += 4
    while True:
        p = read32(b, base, secs, va)
        if p == 0:
            break
        table.append(p)
        va += 4
    print('__CTOR_LIST__ at %#x: head %#x, %d entries' % (base + ctor_list, first, len(table)))
    run = []
    for p in reversed(table):         # __do_global_ctors: last entry first
        s, o = syms.get(p - base, ('?', '?'))
        o = re.sub(r'^.*/obj/', '', o)
        o = re.sub(r'\.o:\(.*$', '', o)
        run.append((o, s))
    order = []
    for ln in open(os.path.join(TREE, 'builds', '1004', 'link.order'), encoding='latin-1'):
        ln = ln.split('#', 1)[0].strip()
        if ln:
            order.append(ln.split()[0].lower())
    pos = {m: i for i, m in enumerate(order)}
    tree_run = [(o, s) for o, s in run if o.lower() in pos]
    other = [(o, s) for o, s in run if o.lower() not in pos]
    print('run order: %d entries from tree modules, %d from other objects:' % (len(tree_run), len(other)))
    for o, s in other:
        print('   other: %s %s' % (o, s))
    idx = [pos[o.lower()] for o, s in tree_run]
    bad = [i for i in range(1, len(idx)) if idx[i] < idx[i - 1]]
    for i, (o, s) in enumerate(tree_run[:5] + [('...', '')] + tree_run[-3:]):
        print('   %s %s' % (o, s))
    if bad:
        i = bad[0]
        print('NOT in link.order order: %d inversions; first: %s before %s' % (len(bad), tree_run[i - 1][0], tree_run[i][0]))
        return 1
    print('OK: the %d tree constructors run in builds/1004/link.order order' % len(tree_run))
    return 0


if __name__ == '__main__':
    sys.exit(main())
