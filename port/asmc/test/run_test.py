#!/usr/bin/env python3
r"""run_test.py - differential test of port/asmc against the original objects (bit for bit), under Wine (stdlib only).

  python3 -I port/asmc/test/run_test.py [--n 1000000] [--seed 1] [--sweep STEP] [--work DIR] [--asmbase DIR] [--mutants] [--speed]
    --n        random inputs per function and control word (0x037F, 0x0F7F)
    --sweep    also runs seven one-argument functions over every STEP-th of the 2^32 inputs (1 = all of them, slow)
    --mutants  builds the C once more with one small mistake in every function (MUTANTS); every one must be reported
    --speed    time per call, original against C
Exit 0: no difference outside KNOWN (with --mutants: every mutant found).  The original objects come from build.py's
ASMBASE through omf2coff.py; llvm-objcopy puts `o_` in front of their names.  Compiler flags: build.asmc_flags().
"""
import argparse, os, re, shutil, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, PORT)
import build

# (file, function, text, replacement): one subtle fault per function
MUTANTS = [
    ('m_base.c', 'm_RealF_to_RealX', '65536.0f', '65535.996f'),
    ('m_base.c', 'm_RealF_to_Int32', 'rint32(*a)', '(S32)*a'),
    ('m_base.c', 'm_sqrt_RealF', '__builtin_sqrtl(a)', '(float)__builtin_sqrtl(a)'),
    ('m_base.c', 'm_sqrtf_RealF', '0x1fc00000u', '0x1fc00001u'),
    ('m_base.c', 'm_invsqrtf_RealF', 'a >> 1', '(S32)a >> 1'),
    ('m_base.c', 'm_log2_RealF', 'log2l(a)', '(double)log2l(a)'),
    ('m_base.c', 'm_log2f_RealF', '0x1p-23f', '0x1.000002p-23f'),
    ('m_base.c', 'm_pow2f_RealF', 'pow2f(a)', 'pow2f(a * 1.0000001f)'),
    ('m_base.c', 'm_fog_RealF', '(X)d * -0x1.62e430p-1f * w', '(X)d * -0x1.62e432p-1f * w'),
    ('m_dot.c', 'm_dotSign2', 'sumsign(MUL(0), MUL(1))', '(S64)((U64)MUL(0) + (U64)MUL(1)) < 0 ? -1 : 1'),
    ('m_dot.c', 'm_dotSign3', 'sumsign((S64)((U64)MUL(0) + (U64)MUL(1)), MUL(2))', 'sumsign(MUL(0), (S64)((U64)MUL(1) + (U64)MUL(2)))'),
    ('m_dot.c', 'm_dotSign3e', '(S64)e', '(S64)(S32)e'),
    ('m_dot.c', 'm_asm_dot2', '(X)a[0] * b[0] + (X)a[1] * b[1]', '(float)((X)a[0] * b[0] + (X)a[1] * b[1])'),
    ('m_dot.c', 'm_asm_dot3', '(X)a[0] * b[0] + (X)a[1] * b[1] + (X)a[2] * b[2]', '(X)a[0] * b[0] + ((X)a[1] * b[1] + (X)a[2] * b[2])'),
    ('m_dot.c', 'm_asm_cross3', 'X y = PROD(a[2], b[0]) - PROD(a[0], b[2]);\n   X z = PROD(a[0], b[1]) - PROD(a[1], b[0]);\n   r[0] = x;', 'r[0] = x;\n   X y = PROD(a[2], b[0]) - PROD(a[0], b[2]);\n   X z = PROD(a[0], b[1]) - PROD(a[1], b[0]);'),
    ('m_fpuCW.c', 'm_fpuGetControlState', 'return cw', 'return cw & 0xf3f'),
    ('m_fpuCW.c', 'm_fpuSetControlState', '(U16)state', '(U16)state | 0x300'),
    ('m_matf.c', 'm_Point3F_len', 'square_len(v)', '(double)square_len(v)'),
    ('m_matf.c', 'm_Point3F_lenf', '0x1fc00000u', '0x1fc00001u'),
    ('m_matf.c', 'm_Point3F_normalizef', 'v[1] = v[1] * f', 'v[1] = (float)(v[1] * f) * 1.0000001f'),
    ('m_matf.c', 'm_Point3F_Point3I', 'r[2] = rint32(v[2])', 'r[2] = (S32)v[2]'),
    ('m_matf.c', 'm_Point2F_RMat2F_mul', 'r[0] = (X)v[0] * t->m[1]', 'r[1] = (X)v[0] * t->m[1]'),
    ('m_matf.c', 'm_Point2F_TMat2F_mul', '((X)v[0] * t->m[1] + t->p[0])', '((X)v[0] * t->m[1] + t->p[1])'),
    ('m_matf.c', 'm_Point3F_RMat3F_mul', '(X)v[0] * t->m[2] + (X)v[1] * t->m[5] + (X)v[2] * t->m[8]', '(X)v[0] * t->m[2] + ((X)v[1] * t->m[5] + (X)v[2] * t->m[8])'),
    ('m_matf.c', 'm_Point3F_TMat3F_mul', 'xy + (z + t->p[1])', '(xy + z) + t->p[1]'),
    ('m_matf.c', 'm_Point3F_RMat3F_mulInverse', '(X)v[1] * t->m[7]', '(X)v[1] * (double)((X)t->m[7] * 1.0000001f)'),
    ('m_matf.c', 'm_Point3F_TMat3F_mulInverse', 'a = b + x * t->m[3]', 'a = (y * t->m[4] + x * t->m[3]) + z * t->m[5]'),
    ('m_matf.c', 'm_TMat3F_TMat3F_mul', 'flags = a->flags | b->flags', 'flags = a->flags'),
    ('m_matf.c', 'm_RMat3F_set', 't->m[8] = cy * cx', 't->m[8] = (float)cy * cx'),
    ('m_mdiv.c', 'm_muldiv32', 'return (S32)p / c', 'return (S32)p / c + (p == -c)'),
    ('m_mdiv.c', 'm_muludiv32', '>= c', '> c'),
    ('m_quatf.c', 'm_QuatF_set', 'q[2] = cs * cx - sc * sx', 'q[2] = sc * sx - cs * cx'),
    ('m_sqrt.c', 'm_sqrt_', 'next > n', 'next >= n'),
    ('m_trig.c', 'm_AngleX_cos', '((i >> 3) & 1)', '((i >> 3) & (i > 0))'),
    ('m_trig.c', 'm_AngleX_sin', '0x4000u', '0x4001u'),
    ('m_trig.c', 'm_AngleF_sincos', 'X x = *a', 'X x = *a * 1.0000001f'),
    ('m_trig.c', 'm_AngleD_sincos', 'X x = *a', 'X x = (float)*a'),
    ('m_trig.c', 'm_AngleF_reduce', 'RealF_2Pi', '0x1.921fb54442d18p+2L'),
    ('m_trig.c', 'm_AngleD_reduce', 'fprem_once(*a, RealF_2Pi)', '(double)fprem_once(*a, RealF_2Pi) + 0.0L'),
    ('g_timer.c', 'gfx_push_time', 'depth < 20', 'depth < 21'),
    ('g_timer.c', 'gfx_pop_time', 'stamps[i] + borrow', 'stamps[i] - borrow'),
    ('g_bm.c', 'gfxBitmapInvert', 'stride >> 2', '(stride + 3) >> 2'),
    ('mipBlit.c', 'MipBlt', '2 * src_inc + src_adjust', '2 * src_inc + 2 * src_adjust'),
    ('ts_fast.c', 'transform_project_prepare', 'ts_state.inv_near = inv_near', 'ts_state.inv_near = f2u(u2f(inv_near) + 0.0f)'),
    ('ts_fast.c', 'persp_transform_project', 'BITS(d->w) & ~SIGN', 'w != 0'),
    ('ts_fast.c', 'ortho_transform_project', '1.0f / w, 1', '1.0f / w * (1 + 0x1p-30L), 1'),
    ('ts_fast.c', 'clip_intersect', 'MEM(b->z) : inv', 'MEM(d->z) : inv'),
    ('m_trig.c', 'costab', '16384, 16384, 16384,', '16384, 16383, 16384,'),
    ('types.c', 'RealF_Half', '0.5f', '0.50000006f'),
    ('types.c', 'RealF_One', '1.0f', '1.0000001f'),
    ('types.c', 'RealF_Zero', '0.0f', '-0.0f'),
    ('types.c', 'RealF_Pi', '6p+1f', '4p+1f'),
    ('types.c', 'RealF_2Pi', '6p+2f', '4p+2f'),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--n', type=int, default=1000000)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--sweep', type=int)
    ap.add_argument('--work', default=os.path.join(build.DEF_OUT, 'asmc_test'))
    ap.add_argument('--cxx', default=build.DEF_CXX)
    ap.add_argument('--asmbase', default=build.DEF_ASMBASE)
    ap.add_argument('--mutants', action='store_true')
    ap.add_argument('--speed', action='store_true')
    a = ap.parse_args()
    build.ASMBASE = a.asmbase
    a.work = os.path.abspath(a.work)
    a.cxx = shutil.which(a.cxx) or a.cxx
    cc = a.cxx[:-2]
    w = os.path.join(a.work, 'mutants' if a.mutants else 'plain')
    os.makedirs(w, exist_ok=True)

    def sh(*c, **k):
        p = subprocess.run(c, capture_output=True, text=True, **k)
        if p.returncode:
            sys.exit('failed: %s\n%s%s' % (' '.join(c), p.stdout, p.stderr))
    objs = []
    for m, (tok, src) in build.ASMC.items():
        o = os.path.join(w, 'o_%s.o' % m)
        sh(sys.executable, '-I', os.path.join(PORT, 'omf2coff.py'), build.asm_origin(tok), '-o', o)
        names = subprocess.run([os.path.join(os.path.dirname(cc), 'llvm-nm'), '-j', '-g', o], capture_output=True, text=True).stdout.split()
        sh(os.path.join(os.path.dirname(cc), 'llvm-objcopy'),
           *['--redefine-sym=%s=%s' % (n, '_o' + n if n[0] == '_' else '_o_%s_plain' % n) for n in names], o)
        txt = open(os.path.join(PORT, 'asmc', src)).read()
        if a.mutants:
            for f, fn, old, new in MUTANTS:
                if f == src:
                    at = txt.index(old, re.search(r'\b%s(\([^;]*?\)\s*\{|\[1025\] = |(?= = ))' % re.escape(fn), txt).start())
                    txt = txt[:at] + new + txt[at + len(old):]
            if src == 'ts_fast.c':        # its own fault only, not m_matf's
                txt = '#define m_Point3F_TMat3F_mul o_m_Point3F_TMat3F_mul\n' + txt
        c = os.path.join(w, src)
        open(c, 'w').write(txt)
        sh(cc, *build.asmc_flags(), '-DPRIVATE=', '-Wall', '-Werror', '-I' + os.path.join(PORT, 'asmc'), '-c', c, '-o', c + '.o')
        objs += [o, c + '.o']
    exe = os.path.join(w, 'asmc_test.exe')
    sh(cc, '-O1', '-march=pentium', '-mno-sse', '-fno-strict-aliasing', '-Wall', '-I' + HERE, os.path.join(HERE, 'asmc_test.c'), *objs, '-o', exe)
    env = dict(os.environ, WINEPREFIX=os.path.join(a.work, 'wineprefix'), WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=;winemenubuilder.exe=d')
    env.pop('DISPLAY', None)
    env.pop('WAYLAND_DISPLAY', None)
    out = os.path.join(w, 'speed.txt' if a.speed else 'result.txt')
    args = ['speed'] if a.speed else [str(a.n), str(a.seed)] + ([str(a.sweep)] if a.sweep else [])
    subprocess.run(['nice', '-n', '19', 'wine', exe, 'Z:' + out] + args, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    txt = open(out).read()
    print(txt)
    if a.speed:
        return 0
    if 'functions and data with a difference' not in txt:
        print('the test did not finish')
        return 1
    found = set(re.findall(r'^(\w+).*differ [1-9]', txt, re.M))
    if a.mutants:
        names = set(re.findall(r'^(\w+).*differ \d', txt, re.M)) - {'sweep'}
        missed = sorted(n for n in names if n not in found)
        print('mutants: %d of %d names reported; missed: %s' % (len(names) - len(missed), len(names), ' '.join(missed) or '-'))
        return bool(missed)
    return bool(found)


if __name__ == '__main__':
    sys.exit(main())
