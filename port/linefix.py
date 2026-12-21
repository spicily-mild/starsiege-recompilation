"""linefix.py REF FILE... [--write]: repair the line rule (see guard.py, linecheck.py) in files whose guarded blocks
shifted the lines after them. For each file: every '#ifdef __clang__ A #else B #endif' / '#ifndef __clang__ B [#else A] #endif'
block (nesting counted) is read back as its original branch B, the result is aligned with git REF (difflib), and every line
outside a block gets its REF effective number (REF's own '#line' honoured). Then a '#line N' is written right after a block's
#endif (an old one there replaced) or right before the first line outside blocks whose number is off, so that clang's
effective __LINE__ (a '#line' inside a branch clang skips does not count) equals REF's. Lines after a backslash continuation
get none (reported). Without --write it only prints what it would insert. Latin-1 bytes and CR/LF kept (bytes only).
Gate: the 15 files of RUNTIME_DIFFERENCES Open item 6 go to 0 shifted under port/linecheck.py, and the Borland
build stays identical (ssm scan/link/image)."""
import difflib, re, subprocess, sys

START = re.compile(rb'^\s*#\s*if(n?)def\s+__clang__\b')
IF = re.compile(rb'^\s*#\s*if')
ELSE = re.compile(rb'^\s*#\s*(else|elif)\b')
ENDIF = re.compile(rb'^\s*#\s*endif\b')
LINE = re.compile(rb'^\s*#\s*line\s+(\d+)')


def parse(lines):
    """-> list of ('out', i) / ('blk', start, else_or_None, end, ifndef) over physical indices."""
    res = []; i = 0; n = len(lines)
    while i < n:
        m = START.match(lines[i])
        if not m:
            res.append(('out', i)); i += 1; continue
        depth = 0; els = None; j = i + 1
        while j < n:
            l = lines[j]
            if IF.match(l): depth += 1
            elif ENDIF.match(l):
                if depth == 0: break
                depth -= 1
            elif ELSE.match(l) and depth == 0 and els is None: els = j
            j += 1
        res.append(('blk', i, els, j, bool(m.group(1)))); i = j + 1
    return res


def branches(b):
    _, s, e, end, ifndef = b
    first = (s + 1, (e if e is not None else end)); second = ((e + 1, end) if e is not None else (end, end))
    return (first, second) if ifndef else (second, first)   # (original, clang)


def eff_old(old):
    cur = 1; out = []
    for l in old:
        m = LINE.match(l)
        out.append(cur)
        cur = int(m.group(1)) if m else cur + 1
    return out


def fix(path, ref, write):
    new = open(path, 'rb').read().split(b'\n')
    old = subprocess.run(['git', 'show', ref + ':' + path], capture_output=True, check=True).stdout.split(b'\n')
    oeff = eff_old(old)
    toks = parse(new)
    # drop our '#line' right after a block's #endif (recomputed below)
    drop = set()
    for k, t in enumerate(toks):
        if t[0] == 'blk' and k + 1 < len(toks) and toks[k + 1][0] == 'out' and LINE.match(new[toks[k + 1][1]]):
            drop.add(toks[k + 1][1])
    readback = []; origin = []
    for t in toks:
        if t[0] == 'out':
            if t[1] in drop: continue
            readback.append(new[t[1]].rstrip(b'\r')); origin.append(t[1])
        else:
            (a, b), _ = branches(t)
            for x in range(a, b):
                readback.append(new[x].rstrip(b'\r')); origin.append(None)
    sm = difflib.SequenceMatcher(None, [x.rstrip(b'\r') for x in old], readback, autojunk=False)
    target = {}; blanks = {}   # new physical index -> blank REF lines deleted right before it (not absorbed by a block)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'delete' and all(not x.strip() for x in old[i1:i2]) and j1 < len(origin) \
                and origin[j1] is not None and (j1 == 0 or origin[j1 - 1] is not None):
            blanks[origin[j1]] = old[i1:i2]
        if tag == 'equal':
            for d in range(i2 - i1):
                if origin[j1 + d] is not None: target[origin[j1 + d]] = oeff[i1 + d]
    # emit with clang's effective numbering
    out = []; cur = 1; notes = []
    def emit_line_before(idx, eol):
        nonlocal cur
        if idx in target and target[idx] != cur:
            if out and out[-1].rstrip(b'\r').endswith(b'\\'):
                notes.append(f'line {idx+1}: after a continuation, no #line'); return
            out.append(b'#line %d' % target[idx] + eol); notes.append(f'#line {target[idx]} before physical {idx+1} (was {cur})')
            cur = target[idx]
    for k, t in enumerate(toks):
        if t[0] == 'out':
            i = t[1]
            if i in drop: continue
            eol = b'\r' if new[i].endswith(b'\r') else b''
            if i in blanks:
                out.extend(blanks[i]); cur += len(blanks[i]); notes.append(f'{len(blanks[i])} blank line(s) of REF put back before physical {i+1}')
            emit_line_before(i, eol)
            out.append(new[i]); m = LINE.match(new[i])
            cur = int(m.group(1)) if m else cur + 1
        else:
            _, s, e, end, ifndef = t
            (oa, ob), (ca, cb) = branches(t)
            # first non-blank outside line ahead must be checked even if blank lines follow: handled by emit_line_before
            for x in range(s, end + 1):
                out.append(new[x]); m = LINE.match(new[x])
                cur = int(m.group(1)) if (m and ca <= x < cb) else cur + 1
    if out != new:
        if write: open(path, 'wb').write(b'\n'.join(out))
    print(f'{path}: {len(notes)} change(s)' + ''.join('\n   ' + n for n in notes[:40]))


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--write']
    for f in args[1:]:
        fix(f, args[0], '--write' in sys.argv)
