#!/usr/bin/env python3
r"""layout_compare.py - class/struct layouts of the Borland 5.02 build against the clang build of the same source.

usage (python3 -I):
  layout_compare.py borland OBJDIR OUT.json
        every .obj under OBJDIR (an ssm scratch obj/ folder: bcc32 -v objects carry TD32 type records in $$BTYPES,
        names in $$BNAMES): each LF_CLASS/LF_STRUCTURE/LF_UNION with a field list -> size, bases (offset),
        vtable pointer (offset), data members (offset, bit position and width of a bit-field), and every LF_ENUM's
        underlying size.  Names are demangled from Borland's form (@NS@Name, @%Tmpl$t<type>$i<type>$<value>%).
  layout_compare.py clang OUT.json --buildpy [--jobs 8] [--cxx CLANG]
        the port tree itself: port/build.py's module list and exactly its `objs` flags (force-includes, defines,
        -fpack-struct=4, codegen) with -fsyntax-only + the record dump, each file compiled from its folder.
  layout_compare.py gate BORLAND.json CLANG.json --inc DIR [--inc DIR]
        the known-truth check: STRUC sizes and field offsets of the assembly .inc files (INC_MAP) and sizes fixed by a
        file format or a retail reading (FIXED) against both sides.
  layout_compare.py compare BORLAND.json CLANG.json SRCDIR OUT.csv [--inc DIR ...]
        types defined in SRCDIR (a class/struct/union NAME followed by { or : in a .h/.cpp/.inl) present on both
        sides: size, every base/vptr/data member's offset, bit-field placement; one CSV row per difference, with
        evidence columns (sizeof(T) at a read/write/memcpy/send site, T named in an .inc file).  Prints the counts.

Member matching: by name (bases by the base's name, the vtable pointer as one item).  Anonymous unions/structs are
flattened into their parent on both sides (C++ injects their members).  Types whose definition differs between
translation units on one side (a #define changing it) are counted and reported, the first one compared.

Environment: STARSIEGE_CLANG_CXX (clang++ for the clang side; default i686-w64-mingw32-clang++ on PATH; --cxx overrides).

Gate (known truth, port/notes/LAYOUT.md "Known truth"): 16 structs whose size is fixed by an assembly STRUC
(12, field offsets checked too), the .vol format or a retail reading (4).  On the port tree (Borland objects of its
byte-equal ssm build, clang side `clang OUT.json --buildpy`): gate 16/16 on BOTH sides (VolumeItem is 17 under clang
too since the #pragma pack fix of SOURCE_EDITS.md); 2,037 types and 10,386 members compared, 33 types differ, none read
or written raw (port/notes/LAYOUT.md).
"""
import concurrent.futures as cf, csv, glob, json, os, re, shutil, struct, subprocess, sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
TREE = os.path.dirname(HERE)
DEF_CXX = os.environ.get('STARSIEGE_CLANG_CXX') or shutil.which('i686-w64-mingw32-clang++') or 'i686-w64-mingw32-clang++'


# ------------------------------------------------------------------------------------------- Borland side

_BASIC = {'v': 'void', 'c': 'char', 's': 'short', 'i': 'int', 'l': 'long', 'j': '__int64', 'f': 'float', 'd': 'double',
          'g': 'long double', 'o': 'bool', 'b': 'wchar_t'}


def _bname(s, i):
    """Length-prefixed name at s[i:]; returns (text, next)."""
    j = i
    while j < len(s) and s[j].isdigit():
        j += 1
    n = int(s[i:j])
    return demangle(s[j:j + n]), j + n


def _btype(s, i):
    """One Borland type code at s[i:] -> (C++ text, next index)."""
    quals = []
    while i < len(s) and s[i] in 'xw':
        quals.append('const' if s[i] == 'x' else 'volatile')
        i += 1
    c = s[i]
    if c in 'pr':
        t, i = _btype(s, i + 1)
        out = t + ('*' if c == 'p' else '&')
    elif c == 'u':
        t, i = _btype(s, i + 1)
        out = 'unsigned ' + t
    elif c == 'z':
        t, i = _btype(s, i + 1)
        out = 'signed ' + t
    elif c.isdigit():
        out, i = _bname(s, i)
    elif c == 'a':
        j = s.index('$', i)
        t, i = _btype(s, j + 1)
        out = '%s[%s]' % (t, s[i - 0:i] or s[i:j])
    elif c in _BASIC:
        out, i = _BASIC[c], i + 1
    else:
        raise ValueError(s[i:])
    if quals:
        out = ' '.join(quals) + ' ' + out
    return out, i


def demangle(n):
    """Borland's qualified type name -> C++ text: '@DNet@Session' -> 'DNet::Session',
    '@%Vector$tp14DNet@Transport%' -> 'Vector<DNet::Transport*>', '@%BitSetX$iui$1%' -> 'BitSetX<1>'."""
    if n is None:
        return None
    out, i = [], 0
    n = n.replace('::', '@')                         # the names table writes some '@' as '::' (lengths count '@')
    s = n[1:] if n.startswith('@') else n
    parts, depth, cur = [], 0, ''
    for ch in s:                                     # split on '@' outside %...% template groups
        if ch == '%':
            depth ^= 1
        if ch == '@' and depth == 0:
            parts.append(cur)
            cur = ''
        else:
            cur += ch
    parts.append(cur)
    for p in parts:
        if p.startswith('%') and p.endswith('%'):
            body = p[1:-1]
            k = body.index('$')
            name, args, i = body[:k], [], k
            try:
                while i < len(body) and body[i] == '$':
                    if body[i + 1] == 't':
                        t, i = _btype(body, i + 2)
                        args.append(t)
                    elif body[i + 1] == 'i':
                        _, j = _btype(body, i + 2)
                        k2 = body.index('$', j)
                        m = re.match(r'-?\d+', body[k2 + 1:])
                        args.append(m.group(0))
                        i = k2 + 1 + len(m.group(0))
                    else:
                        raise ValueError(body[i:])
                p = '%s<%s>' % (name, ','.join(args))
            except (ValueError, IndexError):
                p = '%s<?%s>' % (name, body[k:])
        out.append(p)
    return '::'.join(x for x in out if x != '' or False).replace('::::', '::')


# typedefs clang keeps in template arguments (Borland writes the type itself): from engine/Core/inc/types.h and windows.h
_TYPEDEFS = {'UInt8': 'unsigned char', 'UInt16': 'unsigned short', 'UInt32': 'unsigned long', 'Int8': 'signed char',
             'Int16': 'short', 'Int32': 'long', 'RealF': 'float', 'RealD': 'double', 'DWORD': 'unsigned long',
             'WORD': 'unsigned short', 'BYTE': 'unsigned char', 'BOOL': 'int', 'Bool': 'bool', 'UINT': 'unsigned int'}


def _norm(t):
    """Canonical type text for matching: no class/struct/union/enum words, no spaces, no anonymous-namespace
    qualifier (Borland: __UNNS__<file>::, clang: (anonymous namespace)::), typedefs inside <...> resolved."""
    t = re.sub(r'\b(class|struct|union|enum)\s+', '', t)
    t = re.sub(r'__UNNS__\w*::|\(anonymous namespace\)::', '', t)
    if '<' in t:
        head, rest = t.split('<', 1)
        rest = re.sub(r'\b(' + '|'.join(_TYPEDEFS) + r')\b', lambda m: _TYPEDEFS[m.group(1)], rest)
        t = head + '<' + rest
    return re.sub(r'\s+', '', t)


def borland(objdir, out):
    sys.path.insert(0, TREE)
    from ssm import omf
    omf.KEEP_TYPES = True
    rd = lambda d, p, n: int.from_bytes(d[p:p + n], 'little')
    types, conflicts, enums = {}, Counter(), {}
    nobj = 0
    for f in sorted(glob.glob(os.path.join(objdir, '**', '*.obj'), recursive=True)):
        o, _ = omf.parse(open(f, 'rb').read(), f)
        if not o.types:
            continue
        nobj += 1
        T = omf.Types(o.types)
        N, d = o.names, T.data

        def nm(k):
            return N[k] if 0 < k < len(N) else None

        def num(q):
            v = rd(d, q, 2)
            if v < 0x8000:
                return v, q + 2
            fmt, ln = {0x8000: ('<b', 1), 0x8001: ('<h', 2), 0x8002: ('<H', 2), 0x8003: ('<i', 4), 0x8004: ('<I', 4)}[v]
            return struct.unpack_from(fmt, d, q + 2)[0], q + 2 + ln

        def rec(ti):
            p = T.at.get(ti)
            return (p, rd(d, p, 2)) if p is not None else (None, None)

        def head(ti):
            """(leaf, fieldlist, name, size) of a class/struct/union record."""
            p, leaf = rec(ti)
            if leaf in (4, 5):
                return leaf, rd(d, p + 4, 4), nm(rd(d, p + 22, 4)), num(p + 26)[0], rd(d, p + 2, 2)
            if leaf == 6:
                return leaf, rd(d, p + 4, 4), nm(rd(d, p + 14, 4)), num(p + 18)[0], rd(d, p + 2, 2)
            return None

        defs = {}

        def defined(ti):
            """A forward reference -> the record of the same name with a field list in this object."""
            h = head(ti)
            if h is None or h[4] or h[3]:
                return ti
            if not defs:
                for k in T.at:
                    hh = head(k)
                    if hh and (hh[4] or hh[3]):
                        defs.setdefault(hh[2], k)
            return defs.get(h[2], ti)

        def fields(fi, base_off, acc, depth=0):
            p, leaf = rec(fi)
            if leaf != 0x0204 or depth > 16:
                return False
            q, end = p + 2, p + rd(d, p - 2, 2)
            while q + 2 <= end:
                b = d[q]
                if b >= 0xf0:
                    q += max(b & 0x0f, 1)
                    continue
                sub = rd(d, q, 2)
                if sub == 0x0400:                         # base class: type, attr, offset
                    bt = rd(d, q + 2, 4)
                    off, q = num(q + 8)
                    h = head(bt)
                    acc.append(['base', _norm(demangle(h[2])) if h else '?', base_off + off, None, None])
                elif sub in (0x0401, 0x0402):             # virtual base: type, vbptr type, attr, two numerics
                    bt = rd(d, q + 2, 4)
                    _, q2 = num(q + 12)
                    _, q = num(q2)
                    h = head(bt)
                    acc.append(['vbase', _norm(demangle(h[2])) if h else '?', None, None, None])
                elif sub == 0x0403:                       # enumerator
                    _, q = num(q + 4)
                    q += 8
                elif sub == 0x0404:
                    q += 14
                elif sub == 0x0405:                       # continued in another list
                    fields(rd(d, q + 2, 4), base_off, acc, depth + 1)
                    q += 6
                elif sub == 0x0406:                       # data member: type, attr, name, browser, offset
                    mt, name = rd(d, q + 2, 4), nm(rd(d, q + 8, 4))
                    off, q = num(q + 16)
                    bit = width = None
                    mp, ml = rec(mt)
                    if ml == 0x0206:                      # LF_BITFIELD: length, position, type
                        width, bit = d[mp + 2], d[mp + 3]
                    hh = head(defined(mt)) if ml in (4, 5, 6) else None
                    if not name and hh:                   # anonymous union/struct: its members are the parent's
                        fields(hh[1], base_off + off, acc, depth + 1)
                    else:
                        acc.append(['field', name or '?', base_off + off, bit, width])
                elif sub == 0x0407:
                    q += 16
                elif sub == 0x0408:
                    q += 12
                elif sub == 0x0409:
                    q += 14
                elif sub == 0x040a:                       # vtable pointer: type, offset
                    off, q = num(q + 6)
                    acc.append(['vptr', 'vptr', base_off + off, None, None])
                elif sub == 0x040b:
                    q += 6
                else:
                    acc.append(['unread', hex(sub), None, None, None])
                    return False
            return True

        for ti, p in T.at.items():
            leaf = rd(d, p, 2)
            if leaf == 7:
                n = nm(rd(d, p + 16, 4))
                if n:
                    enums[_norm(demangle(n))] = T.size(rd(d, p + 4, 4))
                continue
            h = head(ti)
            if not h or not h[2] or h[2] == '?' or not (h[4] or h[3]):
                continue
            try:
                name = _norm(demangle(h[2]))
            except (ValueError, IndexError):
                name = h[2]
            acc = []
            ok = fields(h[1], 0, acc)
            entry = dict(size=h[3], kind={4: 'class', 5: 'struct', 6: 'union'}[h[0]], members=acc, ok=ok,
                         obj=os.path.relpath(f, objdir))
            old = types.get(name)
            if old is None:
                types[name] = entry
            elif (old['size'], old['members']) != (entry['size'], entry['members']):
                conflicts[name] += 1
                old.setdefault('variants', [])
                if len(old['variants']) < 3:
                    old['variants'].append(dict(size=entry['size'], obj=entry['obj'], members=acc))
    json.dump(dict(objects=nobj, types=types, enums=enums, conflicts=conflicts), open(out, 'w'))
    bad = [e for e in enums.values() if e != 4]
    print('borland: %d objects, %d records, %d defined differently in two objects, %d enums (%d not 4 bytes)'
          % (nobj, len(types), len(conflicts), len(enums), len(bad)))


# ------------------------------------------------------------------------------------------- clang side

LINE = re.compile(r'^\s*(\d+(?::\d+-\d+)?)?\s*\|( *)(.*)$')


def parse_dump(text):
    """clang -fdump-record-layouts output -> {name: dict(size, members)}; members at depth 1, anonymous members flattened."""
    out = {}
    for blk in text.split('*** Dumping AST Record Layout')[1:]:
        lines = [l for l in blk.split('\n') if '|' in l]
        if not lines:
            continue
        m = LINE.match(lines[0])
        hdr = re.sub(r'\s*\(empty\)$', '', m.group(3).strip())   # clang marks an empty class 'X (empty)'
        hdr = hdr.replace('(anonymous namespace)::', '')   # Borland's names drop the unnamed namespace too
        km = re.match(r'(class|struct|union) (.*)$', hdr)
        if not km or '(anonymous' in hdr or '(unnamed' in hdr or '(lambda' in hdr:
            continue
        name, kind = _norm(km.group(2)), km.group(1)
        size = None
        members, anon = [], []                  # anon: stack of (depth) whose children are lifted
        for l in lines[1:]:
            m = LINE.match(l)
            if not m:
                continue
            off, ind, txt = m.group(1), len(m.group(2)) - 1, m.group(3)
            sm = re.search(r'\[sizeof=(\d+)', l)
            if sm:
                size = int(sm.group(1))
                continue
            if off is None:
                continue
            depth = ind // 2
            while anon and depth <= anon[-1]:
                anon.pop()
            eff = depth - len(anon)
            if eff != 1:
                continue
            if ':' in off:
                b, rng = off.split(':')
                lo, hi = map(int, rng.split('-'))
                o, bit, width = int(b), lo, hi - lo + 1
            else:
                o, bit, width = int(off), None, None
            txt = txt.strip()
            if txt.endswith('vtable pointer)'):
                members.append(['vptr', 'vptr', o, None, None])
            elif '(virtual base)' in txt:
                bm = re.match(r'(?:class|struct) (.*?) \(virtual base\)', txt)
                members.append(['vbase', _norm(bm.group(1)) if bm else txt, None, None, None])
            elif '(base)' in txt or '(primary base)' in txt:
                bm = re.match(r'(?:class|struct) (.*?) \((?:primary )?base\)', txt)
                members.append(['base', _norm(bm.group(1)) if bm else txt, o, None, None])
            elif re.match(r'(struct|union|class) (\S+::)*\((anonymous|unnamed)( (struct|union|class))? at [^)]*\)$', txt):
                anon.append(depth)
            else:
                nm_ = txt.rsplit(' ', 1)[-1] if ' ' in txt else '?'
                members.append(['field', nm_, o, bit, width])
        if size is not None:
            out[name] = dict(size=size, kind=kind, members=members)
    return out


def clang_buildpy(out, jobs=8, cxx=DEF_CXX, outdir=None):
    """The clang side with exactly port/build.py's flags (mode objs: language, defines, force-includes, VFS overlay,
    code generation) over build.py's module list; -fsyntax-only + the record dump; each file compiled from its own
    folder as build.py does.  A .c module gets build.py's C command (no -std=, no delayed templates)."""
    sys.path.insert(0, HERE)
    import build as bp
    od = outdir or bp.DEF_OUT
    os.makedirs(od, exist_ok=True)
    fl = bp.flags(cxx, od, 'objs', False) + ['-Xclang', '-fdump-record-layouts-complete']
    flist = bp.modules()

    def one(rel):
        src = os.path.join(bp.SRC, rel)
        cmd = [cxx, '-ferror-limit=0', '-fsyntax-only'] + fl + [src]
        if rel.lower().endswith('.c'):
            cmd = [cxx, '-x', 'c'] + [x for x in cmd[1:] if not x.startswith(('-std=', '-fdelayed-template'))]
        r = subprocess.run(cmd, capture_output=True, text=True, errors='replace', cwd=os.path.dirname(src))
        return rel, r.returncode, parse_dump(r.stdout)
    return _collect(flist, one, jobs, out)


def _collect(flist, one, jobs, out):
    types, conflicts, failed = {}, Counter(), []
    with cf.ThreadPoolExecutor(jobs) as ex:
        for rel, rc, recs in ex.map(one, flist):
            if rc:
                failed.append(rel)
            for n, e in recs.items():
                e['file'] = rel
                old = types.get(n)
                if old is None:
                    types[n] = e
                elif (old['size'], old['members']) != (e['size'], e['members']):
                    conflicts[n] += 1
    json.dump(dict(files=len(flist), failed=failed, types=types, conflicts=conflicts), open(out, 'w'))
    print('clang: %d files (%d with errors, records still read), %d records, %d defined differently in two files'
          % (len(flist), len(failed), len(types), len(conflicts)))



# ------------------------------------------------------------------------------------------- compare

# an export macro may stand between the key word and the name: __declspec-like, _XXEXPORT, DLLAPI (soundFX.h,
# simExplosion.h: without this, 3 differing types were not compared)
DEF_RE = re.compile(r'\b(class|struct|union)\s+(?:__\w+\s+|_\w+EXPORT\s+|[A-Z][A-Z0-9_]*API\s+)?([A-Za-z_]\w*)\s*(?:\{|:(?!:))')


def src_types(srcdir):
    names = set()
    for root, _, fs in os.walk(srcdir):
        for f in fs:
            if f.lower().endswith(('.h', '.cpp', '.inl', '.hpp', '.c')):
                txt = open(os.path.join(root, f), encoding='latin-1').read()
                names.update(m.group(2) for m in DEF_RE.finditer(txt))
    return names


def base_name(n):
    """'Persistent::TaggedClass<X>' -> 'TaggedClass'; 'DNet::Session' -> 'Session'."""
    n = re.sub(r'<.*>', '', n)
    return n.rsplit('::', 1)[-1]


IO_RE = r'(?:read|write|fread|fwrite|memcpy|memmove|memset|send|recv|readBits|writeBits|sendto|recvfrom|copy)\s*\('


def evidence(srcdir, incdirs, names):
    """For each type name: sites where sizeof(T) is an argument of a read/write/memcpy/send call, and .inc files naming it."""
    want = {base_name(n) for n in names}
    io, inc = defaultdict(list), defaultdict(list)
    pat = re.compile(IO_RE + r'[^;]*?sizeof\s*\(\s*(?:struct\s+|class\s+)?(\w+)\s*\)')
    for root, _, fs in os.walk(srcdir):
        for f in fs:
            if f.lower().endswith(('.h', '.cpp', '.inl', '.c')):
                p = os.path.join(root, f)
                for k, line in enumerate(open(p, encoding='latin-1'), 1):
                    if 'sizeof' in line:
                        for m in pat.finditer(line):
                            if m.group(1) in want:
                                io[m.group(1)].append('%s:%d' % (os.path.relpath(p, srcdir), k))
    words = re.compile(r'\b(' + '|'.join(sorted(re.escape(w) for w in want if len(w) > 2)) + r')\b') if want else None
    for d in incdirs:
        for root, _, fs in os.walk(d):
            for f in fs:
                if f.lower().endswith(('.inc', '.asm')):
                    p = os.path.join(root, f)
                    for m in set(words.findall(open(p, encoding='latin-1').read())):
                        inc[m].append(os.path.relpath(p, d))
    return io, inc


def compare(bjson, cjson, srcdir, outcsv, incdirs=()):
    B, C = json.load(open(bjson)), json.load(open(cjson))
    bt, ct = B['types'], C['types']
    defined = src_types(srcdir)
    ours = lambda n: base_name(n) in defined
    both = sorted(n for n in bt if n in ct and ours(n))
    only_b = sorted(n for n in bt if n not in ct and ours(n))
    only_c = sorted(n for n in ct if n not in bt and ours(n))
    rows, differ = [], set()
    nmem = nbit = 0
    for n in both:
        b, c = bt[n], ct[n]
        key = lambda m: (m[0], m[1])
        bm, cm = {}, {}
        for m in b['members']:
            bm.setdefault(key(m), m)
        for m in c['members']:
            cm.setdefault(key(m), m)
        # Borland writes a vptr record in every polymorphic class; clang names it only where the class has no primary base
        # (the vptr is the primary base's, at the base's offset): the same place, not a difference
        if ('vptr', 'vptr') in bm and ('vptr', 'vptr') not in cm and \
                any(m[0] == 'base' and m[2] == bm[('vptr', 'vptr')][2] for m in c['members']):
            del bm[('vptr', 'vptr')]
        nmem += len(bm)
        nbit += sum(1 for m in bm.values() if m[4] is not None)
        if b['size'] != c['size']:
            rows.append([n, 'size', '', b['size'], c['size']])
        for k in list(bm) + [k for k in cm if k not in bm]:
            x, y = bm.get(k), cm.get(k)
            if x is None or y is None:
                rows.append([n, 'only_' + ('clang' if x is None else 'borland'), '%s %s' % k,
                             x and x[2], y and y[2]])
            elif k[0] == 'vbase':
                continue
            elif (x[2], x[3], x[4]) != (y[2], y[3], y[4]):
                f = lambda m: str(m[2]) if m[3] is None else '%d:%d+%d' % (m[2], m[3], m[4])
                rows.append([n, k[0] + '_offset', k[1], f(x), f(y)])
        if not b.get('ok', True):
            rows.append([n, 'borland_unread', '', '', ''])
    differ = {r[0] for r in rows}
    io, inc = evidence(srcdir, incdirs, differ)
    with open(outcsv, 'w', newline='') as fh:
        w = csv.writer(fh)
        w.writerow(['type', 'what', 'member', 'borland', 'clang', 'borland_size', 'clang_size', 'borland_variants',
                    'clang_variants', 'io_sites', 'asm_inc', 'clang_file'])
        for r in rows:
            n = r[0]
            bn = base_name(n)
            w.writerow(r + [bt[n]['size'], ct[n]['size'], B['conflicts'].get(n, 0), C['conflicts'].get(n, 0),
                            ' '.join(io.get(bn, [])[:6]), ' '.join(inc.get(bn, [])[:4]), ct[n].get('file', '')])
    kinds = Counter(r[1] for r in rows)
    print('defined in src: %d names; borland records of them %d, clang %d; compared (both) %d types, %d members (%d bit-fields)'
          % (len(defined), sum(1 for n in bt if ours(n)), sum(1 for n in ct if ours(n)), len(both), nmem, nbit))
    print('not compared: borland only %d, clang only %d' % (len(only_b), len(only_c)))
    print('types with a difference: %d; rows %d %s' % (len(differ), len(rows), dict(kinds)))
    print('types defined differently between objects/files: borland %d, clang %d'
          % (sum(1 for n in both if n in B['conflicts']), sum(1 for n in both if n in C['conflicts'])))
    json.dump(dict(only_borland=only_b, only_clang=only_c), open(outcsv + '.unmatched.json', 'w'), indent=0)

# ------------------------------------------------------------------------------------------- gate (known truth)

# assembly STRUC -> C++ type (the .inc files the 1.004 asm modules include)
INC_MAP = {'RMat2': 'RMat2F', 'TMat2': 'TMat2F', 'RMat3': 'RMat3F', 'TMat3': 'TMat3F', 'Point2': 'Point2F',
           'Point3': 'Point3F', 'Point4': 'Point4F', 'QuatF': 'QuatF', 'GFXPolyDrawContext': 'GFXPolyDrawContext',
           'RASTER': 'GFXRaster', 'RASTER_LIST': 'GFXRasterList', 'TransformedVertex': 'TS::TransformedVertex'}
# STRUCs that extend the C struct with assembly-only fields after it (g_contxt.inc: pdc_fu.. after deltaXL): the C
# struct is a prefix, so its size may be smaller
PREFIX = {'GFXPolyDrawContext'}
# sizes given by a file format or by a size check in the source (file:line of the statement)
FIXED = {'VolumeItem': (17, '.vol index block: volstrm.cpp:738 getDataSize()/sizeof(VolumeItem); -a1 in volstrm.h:21'),
         'Box3F': (24, 'ssfiringline.cpp:30 sizeof(Box3F)==0x18'),
         'SimCollisionImage': (0x44, 'vehiclecollision.h:19 sizeof(SimCollisionImage) == 0x44'),
         'SSIcActionMapType': (0x24, 'ssinputconfig.h:14 sizeof(SSIcActionMapType) == 0x24')}
_DSZ = {'db': 1, 'dw': 2, 'dd': 4, 'df': 6, 'dq': 8, 'dt': 10}


def inc_structs(dirs):
    """{name: (size, [field offsets])} of every STRUC in the .inc and .asm files (nested STRUC references sized by name)."""
    out = {}
    for d in dirs:
        for root, _, fs in os.walk(d):
            for f in sorted(fs):
                if not f.lower().endswith(('.inc', '.asm')):
                    continue
                cur = None
                for line in open(os.path.join(root, f), encoding='latin-1'):
                    line = line.split(';')[0].strip()
                    m = re.match(r'(\w+)\s+STRUC\b', line, re.I)
                    if m:
                        cur, off, offs = m.group(1), 0, []
                        continue
                    if cur and re.match(re.escape(cur) + r'\s+ENDS\b', line, re.I):
                        out.setdefault(cur, (off, offs, os.path.relpath(os.path.join(root, f), d)))
                        cur = None
                        continue
                    if cur:
                        m = re.match(r'(\w+)\s+(\w+)\s+(.*)$', line)
                        if not m:
                            continue
                        t, rest = m.group(2).lower(), m.group(3)
                        dup = re.match(r'(\d+)\s+dup', rest, re.I)
                        n = int(dup.group(1)) if dup else 1
                        sz = _DSZ.get(t) or (out.get(m.group(2)) or (None,))[0]
                        if sz is None:
                            continue
                        offs.append(off)
                        off += sz * n
    return out


def flat_offsets(types, name, base=0, depth=0):
    """Field offsets of a type with its bases expanded (same side's records)."""
    t = types.get(name)
    if t is None or depth > 8:
        return None
    out = []
    for m in t['members']:
        if m[0] == 'base':
            sub = flat_offsets(types, m[1], base + m[2], depth + 1)
            if sub is None:
                return None
            out += sub
        elif m[0] == 'field':
            out.append(base + m[2])
    return out


def gate(bjson, cjson, incdirs):
    bt, ct = json.load(open(bjson))['types'], json.load(open(cjson))['types']
    inc = inc_structs(incdirs)
    rows = []
    for s, cpp in INC_MAP.items():
        if s not in inc:
            rows.append((cpp, None, 'no STRUC %s found' % s, None, None, '', ''))
            continue
        size, offs, src = inc[s]
        res = []
        for side in (bt, ct):
            fo = flat_offsets(side, cpp)
            sz = side.get(cpp, {}).get('size')
            ok = (sz == size or (cpp in PREFIX and sz is not None and sz <= size)) and fo is not None and set(fo) <= set(offs)
            res.append((sz, ok))
        rows.append((cpp, size, '%s STRUC %s (offsets checked%s)' % (src, s, '; C struct is its prefix' if cpp in PREFIX else ''), res[0], res[1]))
    for cpp, (size, why) in FIXED.items():
        res = [(side.get(cpp, {}).get('size'), side.get(cpp, {}).get('size') == size) for side in (bt, ct)]
        rows.append((cpp, size, why, res[0], res[1]))
    print('%-22s %6s %-14s %-14s %s' % ('type', 'truth', 'borland', 'clang', 'source'))
    for cpp, size, why, b, c in rows:
        f = lambda r: '-' if r is None else '%s %s' % (r[0], 'ok' if r[1] else 'DIFFERS')
        print('%-22s %6s %-14s %-14s %s' % (cpp, size, f(b), f(c), why))


def main(a):
    if not a:
        sys.exit(__doc__)
    opt = lambda k, d=None: a[a.index(k) + 1] if k in a else d
    if a[0] == 'borland':
        borland(a[1], a[2])
    elif a[0] == 'clang' and '--buildpy' in a:
        clang_buildpy(a[1], int(opt('--jobs', 8)), opt('--cxx', DEF_CXX))
    elif a[0] == 'gate':
        gate(a[1], a[2], [a[i + 1] for i, x in enumerate(a) if x == '--inc'])
    elif a[0] == 'compare':
        incs = [a[i + 1] for i, x in enumerate(a) if x == '--inc']
        compare(a[1], a[2], a[3], a[4], incs)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
