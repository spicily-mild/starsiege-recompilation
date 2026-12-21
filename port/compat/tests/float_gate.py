"""float_gate.py - gate of port/compat/borland_float.c against the Borland C++ 5.02 runtime (cw32mt).

Writes the inputs (math records, strings, printf values), builds float_probe.c with Borland bcc32 and with
clang + borland_float.c, runs both under wine (console programs, own WINEPREFIX, no display) in
the modes chop (0x0F7F, the 1.004 control word) and near (0x137F), and prints the count of differing results per
function and mode.  usage: python3 -I float_gate.py OUTDIR [--n N] [--skip-build]
Score (n=100000): 0 differing values in every row, both modes; see port/notes/FLOAT_RTL.md.
Also covers fabs, modf (fraction) and 'modf int' (the integral part), errno after every math call
('<name> errno' rows), and every math error report ('report <name>' rows: the standard error output of each probe,
Borland's _ErrorMessage console branch against the port's port_error_message with port_is_gui 0).

Environment:
  BCC32       a command that runs Borland C++ 5.02 bcc32.exe (e.g. a wine wrapper); default 'bcc32' on PATH
  LLVM        llvm-mingw bin folder; default the folder of i686-w64-mingw32-clang on PATH
  WINEPREFIX  wine prefix for the probe runs; default OUTDIR/wineprefix
"""
import os, random, shutil, struct, subprocess, sys, math

HERE = os.path.dirname(os.path.abspath(__file__))
COMPAT = os.path.dirname(HERE)
BCC32 = os.environ.get('BCC32', 'bcc32')
LLVM = os.environ.get('LLVM') or os.path.dirname(shutil.which('i686-w64-mingw32-clang') or '')
MATH = ['sin', 'cos', 'tan', 'atan', 'atan2', 'acos', 'asin', 'sqrt', 'fmod', 'pow', 'exp', 'log', 'floor', 'ceil',
        'fabs', 'modf', 'modf int']


def d2b(x):
    return struct.pack('<d', x)


def rnd_bits(r):
    return struct.unpack('<d', struct.pack('<Q', r.getrandbits(64)))[0]


def gen(outdir, n):
    r = random.Random(20261217)
    U = r.uniform
    special = [0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, 1e-300, -1e-300, 5e-324, -5e-324, 2.2250738585072014e-308,
               1.7976931348623157e308, -1.7976931348623157e308, float('inf'), float('-inf'), float('nan'), 1e6, 1e15,
               9.007199254740992e15, 1e16, 1e22, 1e300, math.pi, -math.pi, math.pi / 2, math.pi / 4, 3.0, 10.0, 0.1,
               1.0000000000000002, 0.9999999999999999, 709.78, -745.2, 710.0, -746.0, 1e-8, 123456.789]
    ranges = {
        'sin': [(-10, 10), (-1000, 1000), (-1e6, 1e6)], 'cos': [(-10, 10), (-1000, 1000), (-1e6, 1e6)],
        'tan': [(-1.6, 1.6), (-100, 100)], 'atan': [(-10, 10), (-1e4, 1e4)], 'atan2': [(-1000, 1000)],
        'acos': [(-1, 1)], 'asin': [(-1, 1)], 'sqrt': [(0, 10), (0, 1e7)], 'fmod': [(-1e4, 1e4)],
        'pow': [(0, 10)], 'exp': [(-50, 50), (-700, 700)], 'log': [(1e-6, 10), (1e-6, 1e6)],
        'floor': [(-1e6, 1e6), (-10, 10)], 'ceil': [(-1e6, 1e6), (-10, 10)], 'fabs': [(-1e6, 1e6), (-10, 10)],
        'modf': [(-1e6, 1e6), (-10, 10), (-1e17, 1e17)], 'modf int': [(-1e6, 1e6), (-10, 10), (-1e17, 1e17)]}
    with open(os.path.join(outdir, 'math.bin'), 'wb') as f:
        for fid, name in enumerate(MATH):
            recs = []
            for s in special:
                for t in special[:12] + [0.25, 2.5, 3.0, -2.0, 0.5]:
                    recs.append((s, t))
            k = 0
            while len(recs) < n:
                lo, hi = ranges[name][k % len(ranges[name])]
                k += 1
                x = U(lo, hi)
                if name in ('atan2',):
                    y = U(-1000, 1000)
                elif name == 'fmod':
                    y = r.choice([U(0.01, 100), 360.0, 2 * math.pi, 0.5, U(-50, -0.01)])
                elif name == 'pow':
                    y = r.choice([U(-4, 4), float(r.randint(-20, 20)), 1 / 2.2, 2.2, 1.2, 0.5, U(-60, 60)])
                    x = r.choice([x, U(0, 1), -float(r.randint(1, 9)), U(1e-3, 1e3)])
                else:
                    y = 0.0
                if k % 50 == 0:
                    x = rnd_bits(r)
                recs.append((x, y))
            for x, y in recs:
                f.write(bytes([fid]) + d2b(x) + d2b(y))
    lines = ['', ' ', '-', '+', '.', '-.', '+.', 'e5', '.e5', '1e', '1e+', '1e-', '1E5', '0x10', '0X1A', 'inf', 'INF',
             '+INF', '-INF', 'nan', '+NAN', '-NAN', '+INX', 'abc', '1e400', '-1e400', '1e-400', '1e4932', '1e4933',
             '1e99999', '1e-99999', '4294967296', '-2147483649', '99999999999', '2147483647', '-2147483648',
             '99999999999999999999', '18446744073709551615', '18446744073709551616', '0.0', '-0', '-0.0', '00000123',
             '000.000001', '3.4028235e38', '3.40282357e38', '3.4028236e38', '1.17549435e-38', '1.4e-45', '7e-46',
             '1.7976931348623157e308', '1.797693134862316e308', '1.7976931348623159e308', '2.2250738585072014e-308',
             '4.9e-324', '2.4e-324', '1e-320', '0.1', '0.3', '3.14159265358979', '12345678901234567890123',
             '0.12345678901234567890123', '1.5e', '-.5e', '  -.5e', '\t-3', '\t 42.5abc', '5.', '+.5', '.5', '1,2,3',
             '1, 2, 3', '1 2 3', ',1,2,3.5', ',7,-8,9e1', 'a,b', 'abc,def', '0x1F', '0777', '-0x10', '1.0.0', '1e5.5',
             '\xa0' + '5', '5\xff', '\xff', '1e0000000000000000000005', '1e-2147483649', '-.000', '1.e3', '1d3',
             '300.0 200.0 100.0', '-0.75, 0.25, 1', '1e-5', '1E-05', '+1.5E+03']
    while len(lines) < n:
        kind = r.randint(0, 9)
        if kind <= 3:      # game-style decimals
            ip = str(r.randint(0, 10 ** r.randint(0, 6)))
            fp = ''.join(r.choice('0123456789') for _ in range(r.randint(0, 8)))
            s = r.choice(['', '-', '+']) + ip + ('.' + fp if fp or r.random() < 0.3 else '')
        elif kind == 4:    # long digit strings
            s = ''.join(r.choice('0123456789') for _ in range(r.randint(10, 40)))
            p = r.randint(0, len(s))
            s = s[:p] + '.' + s[p:]
        elif kind == 5:    # exponents
            s = '%s%d.%de%s%d' % (r.choice(['', '-']), r.randint(0, 9), r.randint(0, 99999), r.choice(['', '+', '-']), r.randint(0, 320))
        elif kind == 6:    # repr of random doubles / floats
            v = rnd_bits(r)
            s = repr(v) if r.random() < 0.5 else '%.9g' % struct.unpack('<f', struct.pack('<f', U(-1e6, 1e6)))[0]
        elif kind == 7:    # three floats
            s = r.choice([' ', ', ']).join('%.*f' % (r.randint(0, 7), U(-1e4, 1e4)) for _ in range(3))
        elif kind == 8:    # leading space, forms .5, 5., +x
            s = r.choice([' ', '\t', '  ', '']) + r.choice(['.', '+.', '-.', '']) + str(r.randint(0, 99999)) + r.choice(['', '.', 'x', ' 7', 'e2', 'E-3'])
        else:              # %.Ng of numbers in [-1e6,1e6]
            s = '%.*g' % (r.randint(1, 17), U(-1e6, 1e6))
        if s == 'nan' or 'inf' in s:
            continue
        lines.append(s)
    with open(os.path.join(outdir, 'strings.txt'), 'wb') as f:
        for s in lines:
            f.write(s.encode('latin-1') + b'\n')
    with open(os.path.join(outdir, 'printf.bin'), 'wb') as f:
        vals = special + [0.05, 0.15, 0.25, 0.35, 2.5, 3.5, -0.0001, -0.004, 0.0005, 999.9999, 9.9999999, 0.99999999,
                          1e-5, 1e-4, 123456789012.0, 1e20, 1e21, 1e40, 1e41, 4.35, 2.675, 1.005]
        while len(vals) < n:
            kind = r.randint(0, 4)
            if kind == 0:
                v = U(-1000, 1000)
            elif kind == 1:
                v = U(-1, 1) * 10 ** r.randint(-12, 25)
            elif kind == 2:
                v = round(U(-1e4, 1e4), r.randint(0, 4))
            elif kind == 3:
                v = struct.unpack('<f', struct.pack('<f', U(-1e5, 1e5)))[0]
            else:
                v = rnd_bits(r)
            vals.append(v)
        for v in vals:
            f.write(d2b(v))
    return len(lines)


def run(cmd, log, env=None, cwd=None, err=None):
    with open(log, 'wb') as lf:
        ef = open(err, 'wb') if err else None
        try:
            return subprocess.run(cmd, stdout=lf, stderr=ef or subprocess.STDOUT, env=env, cwd=cwd, timeout=1800).returncode
        finally:
            if ef:
                ef.close()


def build(outdir):
    src = os.path.join(HERE, 'float_probe.c')
    subprocess.run(['cp', src, outdir], check=True)
    rc1 = run([BCC32, '-WC', '-5', '-O2', '-a4', '-ff', 'float_probe.c'], os.path.join(outdir, 'bcc.log'), cwd=outdir)
    F = ['-O2', '-march=pentium', '-static', '-fno-strict-aliasing', '-fwrapv', '-ffp-contract=off', '-I' + COMPAT]
    rc2 = run([LLVM + '/i686-w64-mingw32-clang'] + F + ['-c', os.path.join(COMPAT, 'borland_float.c'), '-o', 'borland_float.o'],
              os.path.join(outdir, 'clang_lib.log'), cwd=outdir)
    rc2 |= run([LLVM + '/i686-w64-mingw32-clang'] + F + ['-c', os.path.join(COMPAT, 'borland_rtl.c'), '-o', 'borland_rtl.o'],
               os.path.join(outdir, 'clang_rtl.log'), cwd=outdir)
    rc3 = run([LLVM + '/i686-w64-mingw32-clang'] + F + ['-include', 'borland_float.h', 'float_probe.c', 'borland_float.o',
              'borland_rtl.o', '-o', 'probe_clang.exe'], os.path.join(outdir, 'clang_probe.log'), cwd=outdir)
    return rc1, rc2, rc3


def wine_env(outdir):
    env = dict(os.environ)
    env.pop('DISPLAY', None)
    env.pop('WAYLAND_DISPLAY', None)
    env['WINEPREFIX'] = os.environ.get('WINEPREFIX') or os.path.join(os.path.abspath(outdir), 'wineprefix')
    env['WINEDEBUG'] = '-all'
    return env


def compare(outdir):
    res = {}

    def add(key, same):
        a = res.setdefault(key, [0, 0])
        a[0] += 1
        a[1] += 0 if same else 1
    examples = {}
    for mode in ('chop', 'near'):
        B = lambda s: open(os.path.join(outdir, 'b_%s_%s' % (mode, s)), 'rb').read()
        C = lambda s: open(os.path.join(outdir, 'c_%s_%s' % (mode, s)), 'rb').read()
        mi = open(os.path.join(outdir, 'math.bin'), 'rb').read()
        bm, cm = B('math.bin'), C('math.bin')
        be, ce = B('errno.bin'), C('errno.bin')
        for i in range(len(mi) // 17):
            fid = mi[i * 17]
            rb, rc = bm[i * 12:i * 12 + 12], cm[i * 12:i * 12 + 12]
            key = (mode, MATH[fid])
            same = rb == rc
            add(key, same)
            if not same:
                examples.setdefault(key, []).append((struct.unpack('<dd', mi[i * 17 + 1:i * 17 + 17]), rb.hex(), rc.hex()))
            ekey = (mode, MATH[fid] + ' errno')
            add(ekey, be[i:i + 1] == ce[i:i + 1])
            if be[i:i + 1] != ce[i:i + 1]:
                examples.setdefault(ekey, []).append((struct.unpack('<dd', mi[i * 17 + 1:i * 17 + 17]), be[i:i + 1].hex(), ce[i:i + 1].hex()))
        # math error reports: Borland's _ErrorMessage (console branch) against port_error_message, message by message
        bt = open(os.path.join(outdir, 'b_%s_stderr.txt' % mode), 'rb').read().split(b'\r\n\r\n')
        ct = open(os.path.join(outdir, 'c_%s_stderr.txt' % mode), 'rb').read().split(b'\r\n\r\n')
        for i in range(max(len(bt), len(ct))):
            b1 = bt[i] if i < len(bt) else None
            c1 = ct[i] if i < len(ct) else None
            name = (b1 or c1 or b'').strip(b'\r\n').split(b':')[0].decode('latin-1') or 'empty'
            add((mode, 'report ' + name), b1 == c1)
            if b1 != c1:
                examples.setdefault((mode, 'report ' + name), []).append((i, b1, c1))
        # strings: fixed record layout
        layout = [('atof80', 10), ('atof->float', 4), ('atof->double', 8), ('strtod80', 10), ('strtod rest', 4), ('atoi', 4),
                  ('atol', 4), ('sscanf %f', 8), ('sscanf %lf', 12), ('sscanf %f %f %f', 16), ('sscanf %f, %f, %f', 16),
                  ('sscanf %d', 8), ('sscanf %x', 8), ('sscanf %i', 8), ('sscanf ,%d,%d,%f', 16), ('sscanf %[^,],%s', 68)]
        rl = sum(x[1] for x in layout)
        bs, cs = B('str.bin'), C('str.bin')
        lines = open(os.path.join(outdir, 'strings.txt'), 'rb').read().split(b'\n')
        for i in range(min(len(bs), len(cs)) // rl):
            o = i * rl
            for name, sz in layout:
                same = bs[o:o + sz] == cs[o:o + sz]
                add((mode, name), same)
                if not same:
                    examples.setdefault((mode, name), []).append((lines[i], bs[o:o + sz].hex(), cs[o:o + sz].hex()))
                o += sz
        if len(bs) != len(cs):
            add((mode, 'strings: file length'), False)
        bp = B('printf.txt').split(b'\n')
        cp = C('printf.txt').split(b'\n')
        nf = 28
        for i in range(min(len(bp), len(cp))):
            key = (mode, 'printf fmt#%d' % (i % nf))
            same = bp[i] == cp[i]
            add(key, same)
            if not same:
                examples.setdefault(key, []).append((i // nf, bp[i][:80], cp[i][:80]))
        if len(bp) != len(cp):
            add((mode, 'printf: line count'), False)
    return res, examples


def main():
    outdir = os.path.abspath(sys.argv[1])
    n = int(sys.argv[sys.argv.index('--n') + 1]) if '--n' in sys.argv else 100000
    os.makedirs(outdir, exist_ok=True)
    if '--skip-build' not in sys.argv:
        print('strings', gen(outdir, n))
        print('build rc (bcc32, clang lib, clang probe):', build(outdir))
    env = wine_env(outdir)
    for mode in ('chop', 'near'):
        for tag, exe in (('b', 'float_probe.exe'), ('c', 'probe_clang.exe')):
            rc = run(['timeout', '1500', 'wine', exe, mode, '.', '%s_%s' % (tag, mode)], os.path.join(outdir, 'run_%s_%s.log' % (tag, mode)),
                     env=env, cwd=outdir, err=os.path.join(outdir, '%s_%s_stderr.txt' % (tag, mode)))
            print('run', tag, mode, 'rc', rc)
    res, ex = compare(outdir)
    print('%-6s %-22s %9s %9s' % ('mode', 'function', 'values', 'differ'))
    for (mode, name), (tot, bad) in sorted(res.items()):
        print('%-6s %-22s %9d %9d' % (mode, name, tot, bad))
    with open(os.path.join(outdir, 'examples.txt'), 'w') as f:
        for k, v in sorted(ex.items()):
            f.write('== %s %s (%d)\n' % (k[0], k[1], len(v)))
            for e in v[:15]:
                f.write('  %r\n' % (e,))


if __name__ == '__main__':
    main()
