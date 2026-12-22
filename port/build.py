#!/usr/bin/env python3
r"""build.py - clang (llvm-mingw, i686-w64-mingw32) driver for the Starsiege 1.004 tree of this repository (stdlib only).

usage (from anywhere):
  python3 -I port/build.py check [FILES...]   clang -fsyntax-only over all modules (or the given ones), parallel
  python3 -I port/build.py objs  [FILES...]   the same to real objects (-c, code-generation flags below)
  python3 -I port/build.py list               print the module list
  python3 -I port/build.py link               compat objects, the 24 asm objects (omf2coff), resources, then the exe
                                              OUT/out/Starsiege_1004_clang.exe and its map (needs `objs` first);
                                              details in port/notes/LINK.md
  link --asmc MODULES|all: port/asmc's C versions in place of those original objects (comma list,
           e.g. m_dot,m_sqrt; default none; notes/ASM_TO_C.md)
  options: --jobs N (default: CPUs), --cxx PATH, --out DIR (default: <repo>/build/clang), --asmbase DIR, --warn
           (keep warnings); the defaults of --cxx, --out and --asmbase come from the environment (see below)
FILES are paths relative to src/ as in builds/1004/link.order (any case), or a substring that selects several
(e.g. `engine/Ml/`). Exit code 0 when every selected file passes.

Module list: the C/C++ modules of builds/1004/link.order (lines without `LIB:` whose path ends in .cpp or .c, any case);
.asm, .obj and library members are not compiled here.

Case of #include names: the tree keeps its mixed-case names. The driver writes a clang VFS overlay
(OUT/vfs.yaml, 'case-sensitive': 'false') that lists every file of src/, port/compat/ and the MinGW include folder
by its real path, and passes
it with -ivfsoverlay: clang then finds `TVECTOR.H` for `tVector.h` on Linux without renaming or copying anything.

Logs: OUT/logs/<mode>/<path with / -> __>.log (one per file) and OUT/logs/<mode>/summary.txt; objects:
OUT/obj/<path>.o. The summary lists passing files, failing files with their unique error count, and the unique error
lines that sit in headers (shared by many files).
"""
import argparse, concurrent.futures as cf, json, os, re, subprocess, sys
from collections import defaultdict

PORT = os.path.dirname(os.path.abspath(__file__))
TREE = os.path.dirname(PORT)
SRC = os.path.join(TREE, 'src')
COMPAT = os.path.join(PORT, 'compat')
# Paths outside the repository come from the environment or the command line (see port/README.md):
#   STARSIEGE_CLANG_CXX   llvm-mingw's i686-w64-mingw32-clang++ (default: the one on PATH)   --cxx
#   STARSIEGE_CLANG_OUT   build output folder (default: <repo>/build/clang)                     --out
#   STARSIEGE_ASMBASE     folder holding .tools/darkstar/*.lib and the three src/**/rbobj/*.obj of the
#                         upstream tree (default: the repository itself)                         --asmbase
DEF_OUT = os.environ.get('STARSIEGE_CLANG_OUT') or os.path.join(TREE, 'build', 'clang')
DEF_CXX = os.environ.get('STARSIEGE_CLANG_CXX') or 'i686-w64-mingw32-clang++'
DEF_ASMBASE = os.environ.get('STARSIEGE_ASMBASE') or TREE

# language: the flags that let clang read the Borland-era C++ of the tree, plus -fpack-struct=4 (Borland -a4)
LANG = ['-std=gnu++98', '-fno-gnu-keywords', '-fno-operator-names', '-fno-exceptions', '-fms-extensions',
        '-fdelayed-template-parsing', '-Wno-address-of-temporary', '-fpack-struct=4']
# ssm.json "flags" defines, the 1004 build's "flags+", and the branch switch (src/ says SS_BORLANDC for __BORLANDC__)
DEFINES = ['-DBORLAND', '-DSTRICT', '-DEXPORT=', '-DWIN32', '-DSS_BORLANDC=0x520', '-DSTARSIEGE_VERSION=1004']
# code generation for `objs`: x87 only (Borland -5 -ff), no optimisations that assume more than Borland did
CODEGEN = ['-O2', '-march=pentium', '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks',
           '-fcheck-new', '-ffp-contract=off', '-mno-sse', '-frtti', '-fno-threadsafe-statics',
           '-ftrivial-auto-var-init=zero']


def ssm_includes():
    cfg = json.load(open(os.path.join(TREE, 'ssm.json')))
    return [os.path.join(SRC, p) for p in cfg['include']]


def modules():
    out = []
    for ln in open(os.path.join(TREE, 'builds', '1004', 'link.order'), encoding='latin-1'):
        ln = ln.split('#', 1)[0].strip()
        if not ln:
            continue
        m = ln.split()[0]
        if ':' in m or not m.lower().endswith(('.cpp', '.c')):
            continue
        out.append(m)
    return out


def write_overlay(out, cxx):
    """A case-insensitive VFS overlay of src/, port/compat/ and the MinGW headers (every file by its real path)."""
    def tree(d):
        ents = []
        for e in sorted(os.listdir(d)):
            p = os.path.join(d, e)
            if os.path.isdir(p):
                ents.append({'type': 'directory', 'name': e, 'contents': tree(p)})
            else:
                ents.append({'type': 'file', 'name': e, 'external-contents': p})
        return ents
    roots = [{'type': 'directory', 'name': r, 'contents': tree(r)} for r in (SRC, COMPAT)]
    # the MinGW headers too: the source writes <COMMCTRL.H>, <MMSystem.h> (libc++'s c++/ is left out)
    sysinc = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(cxx))), 'i686-w64-mingw32', 'include')
    if os.path.isdir(sysinc):
        roots.append({'type': 'directory', 'name': sysinc,
                      'contents': [e for e in tree(sysinc) if e['name'] != 'c++']})
    doc = {'version': 0, 'case-sensitive': 'false', 'use-external-names': True, 'roots': roots}
    p = os.path.join(out, 'vfs.yaml')
    s = json.dumps(doc)
    if not os.path.exists(p) or open(p).read() != s:
        open(p, 'w').write(s)
    return p


def flags(cxx, out, mode, warn):
    fl = LANG + ['-ivfsoverlay', write_overlay(out, cxx), '-I' + COMPAT, '-include', os.path.join(COMPAT, 'borland_compat.h'),
          '-include', os.path.join(COMPAT, 'borland_rtl.h'), '-include', os.path.join(COMPAT, 'borland_float.h')]
    fl += ['-I' + i for i in ssm_includes()] + DEFINES
    if not warn:
        fl.append('-w')
    if mode == 'objs':
        fl += CODEGEN
    return fl


DIAG = re.compile(r'^(.*?):(\d+):(\d+): (error|fatal error): (.*)$')


def run(cxx, files, fl, mode, out, jobs):
    logdir = os.path.join(out, 'logs', mode)
    objdir = os.path.join(out, 'obj')
    os.makedirs(logdir, exist_ok=True)

    def one(f):
        src = os.path.join(SRC, f)
        cmd = [cxx, '-ferror-limit=0', '-fno-color-diagnostics', '-fno-caret-diagnostics'] + fl
        if f.lower().endswith('.c'):
            cmd = [cxx, '-x', 'c'] + [x for x in cmd[1:] if not x.startswith(('-std=', '-fdelayed-template'))]
        if mode == 'objs':
            o = os.path.join(objdir, f + '.o')
            os.makedirs(os.path.dirname(o), exist_ok=True)
            cmd += ['-c', '-o', o]
        else:
            cmd.append('-fsyntax-only')
        # __FILE__ as Borland gave it (compiled from the module's parent folder): `code\\volstrm.cpp`, not the Linux path
        cmd += ['-fmacro-prefix-map=' + os.path.dirname(os.path.dirname(src)) + '/=', '-ffile-reproducible']
        cmd.append(src)
        p = subprocess.run(cmd, capture_output=True, text=True, errors='replace', cwd=os.path.dirname(src))
        open(os.path.join(logdir, f.replace('/', '__') + '.log'), 'w').write(p.stderr)
        errs = []
        for ln in p.stderr.splitlines():
            m = DIAG.match(ln)
            if m:
                errs.append((os.path.relpath(m.group(1), SRC) if m.group(1).startswith(SRC) else m.group(1),
                             int(m.group(2)), m.group(5)))
        if p.returncode and not errs:
            errs.append((f, 0, 'failed without an error line (rc %d), see the log' % p.returncode))
        return f, p.returncode, errs
    with cf.ThreadPoolExecutor(jobs) as ex:
        res = list(ex.map(one, files))
    return res, logdir


def summary(res, logdir):
    lines, hdr = [], defaultdict(set)
    ok = [f for f, rc, e in res if rc == 0]
    bad = [(f, sorted(set(e))) for f, rc, e in res if rc != 0]
    for f, errs in bad:
        for e in errs:
            if not e[0].lower().endswith(('.cpp', '.c')):
                hdr[e].add(f)
    lines.append('passing: %d of %d' % (len(ok), len(res)))
    lines.append('failing files (unique error lines, of them in headers):')
    for f, errs in sorted(bad):
        nh = sum(1 for e in errs if not e[0].lower().endswith(('.cpp', '.c')))
        lines.append('  %-60s %4d %4d' % (f, len(errs), nh))
    lines.append('unique error lines in headers: %d' % len(hdr))
    for e, fs in sorted(hdr.items(), key=lambda kv: (-len(kv[1]), kv[0])):
        lines.append('  %4d files  %s:%d: %s' % (len(fs), e[0], e[1], e[2][:160]))
    txt = '\n'.join(lines) + '\n'
    open(os.path.join(logdir, 'summary.txt'), 'w').write(txt)
    return txt


# ---------------------------------------------------------------- link (port/notes/LINK.md)
# the folder that holds the prebuilt Darkstar libraries and the three rbobj objects (read only; --asmbase)
ASMBASE = DEF_ASMBASE
# the port's own C/C++ runtime pieces, compiled without the force-includes (each includes what it needs)
COMPAT_SRC = ['borland_rtl.c', 'borland_float.c', 'port_rtti_name.cpp', 'port_exports.c']
COMPAT_TREE = ['port_dead_vtable.cpp', 'layout_asserts.cpp']   # layout_asserts: static_asserts only, an empty object
# __FILE__ of a compat file as 'compat/port_dead_vtable.cpp', never the absolute Linux path (the modules: line 125)
COMPAT_FILE = ['-fmacro-prefix-map=' + PORT + '/=', '-ffile-reproducible']
COMPAT_FL = ['-O2', '-march=pentium', '-mno-sse', '-fno-strict-aliasing', '-fwrapv', '-ffp-contract=off', '-I' + COMPAT]
# the stock 1.004 header (llvm-readobj --file-headers): GUI 4.0, stack 1 MB / 8 KB, heap 1 MB / 4 KB, base 0x400000,
# DllCharacteristics 0 (no ASLR, no NX, no terminal-server flag)
LDFLAGS = ['-static', '-mwindows', '-Wl,--major-subsystem-version,4', '-Wl,--minor-subsystem-version,0',
           '-Wl,--major-os-version,1', '-Wl,--minor-os-version,0',
           '-Xlinker', '--stack', '-Xlinker', '1048576,8192', '-Xlinker', '--heap', '-Xlinker', '1048576,4096', '-Wl,--image-base,0x400000',
           '-Wl,--disable-dynamicbase', '-Wl,--disable-nxcompat', '-Wl,-Xlink=-tsaware:no', '-Wl,--no-insert-timestamp', '-Wl,--error-limit=0']
# the import DLLs of the stock exe (11), in the order of its import table
LIBS = ['-lkernel32', '-luser32', '-lgdi32', '-ladvapi32', '-lole32', '-lshell32', '-lcomctl32', '-lcomdlg32',
        '-lwinmm', '-ldsound', '-lwsock32']


# port/asmc: the C versions of the original objects.  module: (link.order token, C file).  `--asmc` swaps them in.
ASMC = {
    'm_base': ('rbml.lib:m_base.asm', 'm_base.c'),
    'm_dot': ('rbml.lib:m_dot.asm', 'm_dot.c'),
    'm_fpuCW': ('rbml.lib:m_fpuCW.asm', 'm_fpuCW.c'),
    'm_matf': ('rbml.lib:m_matf.asm', 'm_matf.c'),
    'm_mdiv': ('rbml.lib:m_mdiv.asm', 'm_mdiv.c'),
    'm_quatf': ('rbml.lib:m_quatf.asm', 'm_quatf.c'),
    'm_sqrt': ('rbml.lib:m_sqrt.asm', 'm_sqrt.c'),
    'm_trig': ('engine/Ml/obj/rbobj/m_trig.obj', 'm_trig.c'),
    'types': ('engine/Core/obj/rbobj/types.obj', 'types.c'),
    'g_timer': ('rbgfx.lib:g_timer.asm', 'g_timer.c'),
    'g_bm': ('rbgfxio.lib:g_bm.asm', 'g_bm.c'),
    'mipBlit': ('engine/Terrain/obj/rbobj/mipBlit.obj', 'mipBlit.c'),
    'ts_fast': ('rbts3.lib:ts_fast.asm', 'ts_fast.c'),
}
ASMC_FL = ['-x', 'c', '-std=gnu99', '-fno-math-errno']


def asmc_flags():
    """The exe's code-generation flags without the C++-only ones."""
    return ASMC_FL + [f for f in CODEGEN if f not in ('-frtti', '-fcheck-new', '-fno-threadsafe-statics')]


def asmc_select(text):
    if not text:
        return []
    if text == 'all':
        return list(ASMC)
    sel = [m for m in text.split(',') if m]
    bad = [m for m in sel if m not in ASMC]
    if bad:
        sys.exit('--asmc: no C version of %s; there are: %s' % (', '.join(bad), ' '.join(ASMC)))
    return sel


def asm_origin(tok):
    """The omf2coff.py argument of a link.order token: LIB.lib:member or an .obj path."""
    if ':' in tok:
        lib, mem = tok.split(':', 1)
        return os.path.join(ASMBASE, '.tools', 'darkstar', lib) + ':' + os.path.splitext(mem)[0]
    return os.path.join(ASMBASE, 'src', tok)


def link_inputs(out):
    """builds/1004/link.order as a list of (line, kind, path): kind cpp (OUT/obj), asm (an OMF library member or a
    prebuilt OMF object, converted by omf2coff), skip (c0w32.obj, cw32mt.lib members, TASM sources)."""
    res = []
    for ln in open(os.path.join(TREE, 'builds', '1004', 'link.order'), encoding='latin-1'):
        ln = ln.split('#', 1)[0].strip()
        if not ln:
            continue
        m = ln.split()[0]
        low = m.lower()
        if low == 'c0w32.obj' or low.startswith('cw32mt.lib:'):
            res.append((m, 'skip', None))
        elif ':' in m:
            lib, mem = m.split(':', 1)
            res.append((m, 'asm', (os.path.join(ASMBASE, '.tools', 'darkstar', lib), os.path.splitext(mem)[0])))
        elif low.endswith('.obj'):
            res.append((m, 'asm', (os.path.join(ASMBASE, 'src', m), None)))
        elif low.endswith(('.cpp', '.c')):
            res.append((m, 'cpp', os.path.join(out, 'obj', m + '.o')))
        else:
            res.append((m, 'skip', None))
    return res


def sh(cmd, log, cwd=None):
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace', cwd=cwd)
    with open(log, 'a') as f:
        f.write('$ ' + ' '.join(cmd) + '\n' + p.stdout + p.stderr + '\n')
    return p


def rc_compile(cxx, out, log):
    """The five resource scripts of ssm.json through llvm-windres.  The scripts write Windows include paths
    (`..\\inc\\ls_defs.h`) and mixed case, so each is copied to OUT/res/ with backslash -> slash in its #include lines only,
    and preprocessed through the case-insensitive overlay; resource files (icons, bitmaps) are found by -I of the
    script's own folder."""
    bindir = os.path.dirname(os.path.abspath(cxx))
    windres = os.path.join(bindir, 'i686-w64-mingw32-windres')
    resdir = os.path.join(out, 'res')
    os.makedirs(resdir, exist_ok=True)
    cfg = json.load(open(os.path.join(TREE, 'ssm.json')))
    objs = []
    for i, r in enumerate(cfg['resources']):
        src = os.path.join(SRC, r)
        txt = open(src, 'rb').read().decode('latin-1')
        lines = [re.sub(r'\\\\?', '/', l) if l.lstrip().startswith('#include') else l for l in txt.split('\n')]
        # llvm-rc takes the MENU option of a DIALOG only as a number or a quoted string (rc.exe and brcc32 also take a
        # bare name; brcc32 stored it as written, measured): `MENU MainMenu` -> `MENU "MainMenu"` (LSDlg.rc)
        lines = [re.sub(r'^(\s*MENU\s+)([A-Za-z_]\w*)(\s*)$', lambda m: m.group(1) + '"%s"' % m.group(2) + m.group(3), l)
                 for l in lines]
        # brcc32 (like rc.exe) gives GROUPBOX the default style BS_GROUPBOX | WS_TABSTOP; llvm-rc leaves WS_TABSTOP out
        # (measured against the stock .rsrc with port/rsrc_cmp.py).  Not fixed: brcc32 writes the predefined classes of a
        # CONTROL statement ("BUTTON", "EDIT", "STATIC", "LISTBOX") as ordinals 0xFFFF 0x80.., llvm-rc as text, and it
        # refuses a number there (port/notes/LINK.md)
        lines = [re.sub(r'^(\s*GROUPBOX\s+"[^"]*"\s*(?:,\s*[^,]+?\s*){5})(\s*)$', r'\1, BS_GROUPBOX | WS_TABSTOP\2', l)
                 for l in lines]
        # ted.rc uses WS_EX_* and DS_* without an #include of windows.h; brcc32 knew them without one (the stock exe holds
        # its dialogs), llvm-rc does not: the copy gets the #include first
        if not re.search(r'#include\s*[<"]windows\.h', txt, re.I):
            lines.insert(0, '#include <windows.h>\r')
        cp = os.path.join(resdir, '%d_%s' % (i, os.path.basename(r)))
        open(cp, 'wb').write('\n'.join(lines).encode('latin-1'))
        o = cp + '.o'
        cmd = [windres, '-O', 'coff', '-I', os.path.dirname(src), '--preprocessor-arg=-ivfsoverlay',
               '--preprocessor-arg=' + os.path.join(out, 'vfs.yaml')]
        for inc in ssm_includes():
            cmd += ['-I', inc]
        cmd += ['-i', cp, '-o', o]
        p = sh(cmd, log, cwd=os.path.dirname(src))
        if p.returncode:
            return None, 'windres failed on %s (see %s)' % (r, log)
        objs.append(o)
    return objs, None


def link(cxx, out, jobs, asmc=()):
    log = os.path.join(out, 'logs', 'link.log')
    os.makedirs(os.path.dirname(log), exist_ok=True)
    open(log, 'w').close()
    write_overlay(out, cxx)
    cc = cxx[:-2] if cxx.endswith('++') else cxx
    # 1. the port's runtime pieces
    cdir = os.path.join(out, 'obj', 'port_compat')
    os.makedirs(cdir, exist_ok=True)
    compat = []
    for f in COMPAT_SRC:
        o = os.path.join(cdir, f + '.o')
        p = sh([cxx if f.endswith('.cpp') else cc] + COMPAT_FL + COMPAT_FILE + ['-c', os.path.join(COMPAT, f), '-o', o], log)
        if p.returncode:
            return 'compile failed: %s (see %s)' % (f, log)
        compat.append(o)
    # port files that need the tree's headers and flags (force-includes, include folders, CODEGEN)
    for f in COMPAT_TREE:
        o = os.path.join(cdir, f + '.o')
        p = sh([cxx] + flags(cxx, out, 'objs', False) + COMPAT_FILE + ['-c', os.path.join(COMPAT, f), '-o', o], log)
        if p.returncode:
            return 'compile failed: %s (see %s)' % (f, log)
        compat.append(o)
    # 2. the asm objects (OMF -> COFF, code bytes unchanged)
    adir = os.path.join(out, 'obj', 'asm')
    os.makedirs(adir, exist_ok=True)
    order, missing = [], []
    swap = {ASMC[m][0].lower(): ASMC[m][1] for m in asmc}
    used = set()
    for m, kind, a in link_inputs(out):
        if kind == 'cpp':
            (order if os.path.exists(a) else missing).append(a)
        elif kind == 'asm':
            if m.lower() in swap:
                src = swap[m.lower()]
                used.add(m.lower())
                os.makedirs(os.path.join(out, 'obj', 'asmc'), exist_ok=True)
                o = os.path.join(out, 'obj', 'asmc', src + '.o')
                p = sh([cc] + asmc_flags() + COMPAT_FILE + ['-c', os.path.join(PORT, 'asmc', src), '-o', o], log)
                if p.returncode:
                    return 'compile failed: %s (see %s)' % (src, log)
                order.append(o)
                continue
            path, mem = a
            o = os.path.join(adir, re.sub(r'[^A-Za-z0-9_.]', '_', m) + '.o')
            p = sh([sys.executable, '-I', os.path.join(PORT, 'omf2coff.py'), path + (':' + mem if mem else ''), '-o', o], log)
            if p.returncode:
                return 'omf2coff failed on %s (see %s)' % (m, log)
            order.append(o)
    if set(swap) - used:
        return '--asmc: not in link.order: ' + ' '.join(sorted(set(swap) - used))
    if asmc:
        print('asmc: C versions linked for ' + ' '.join(asmc))
    if missing:
        return '%d objects missing (run objs first), e.g. %s' % (len(missing), missing[0])
    # 3. resources
    res, err = rc_compile(cxx, out, log)
    if err:
        return err
    # 4. the link: objects in the REVERSE of link.order, so that MinGW runs the static constructors in Borland's order
    #    (RUNTIME_DIFFERENCES.md item 3: lld/MinGW runs them in reverse command-line order); objects given directly
    odir = os.path.join(out, 'out')
    os.makedirs(odir, exist_ok=True)
    exe = os.path.join(odir, 'Starsiege_1004_clang.exe')
    rsp = os.path.join(odir, 'link.rsp')
    args = LDFLAGS + ['-Wl,-Map=' + os.path.join(odir, 'Starsiege_1004_clang.map'), '-o', exe] + \
        order[::-1] + compat + res + [os.path.join(PORT, 'starsiege.def')] + LIBS
    open(rsp, 'w').write('\n'.join('"%s"' % a.replace('\\', '\\\\') for a in args) + '\n')
    p = sh([cxx, '@' + rsp], log)
    errs = [l for l in (p.stdout + p.stderr).splitlines() if 'error' in l]
    print('link: %d C/C++ and asm objects, %d compat, %d resource objects; rc %d' % (len(order), len(compat), len(res),
                                                                                    p.returncode))
    for l in errs[:40]:
        print('  ' + l)
    if p.returncode:
        return 'link failed (%d error lines, see %s)' % (len(errs), log)
    print('exe: ' + exe)
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('cmd', choices=['check', 'objs', 'list', 'link'])
    ap.add_argument('files', nargs='*')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 8)
    ap.add_argument('--cxx', default=DEF_CXX)
    ap.add_argument('--out', default=DEF_OUT)
    ap.add_argument('--asmbase', default=DEF_ASMBASE)
    ap.add_argument('--warn', action='store_true')
    ap.add_argument('--asmc', default='', help='link: C versions of these asm modules (comma list) or all')
    a = ap.parse_args()
    global ASMBASE
    ASMBASE = a.asmbase
    if os.sep not in a.cxx and '/' not in a.cxx:
        import shutil
        a.cxx = shutil.which(a.cxx) or a.cxx
    mods = modules()
    if a.cmd == 'link':
        err = link(a.cxx, a.out, a.jobs, asmc_select(a.asmc))
        if err:
            print('link: ' + err)
            return 1
        return 0
    if a.cmd == 'list':
        print('\n'.join(mods))
        print('%d modules' % len(mods), file=sys.stderr)
        return 0
    if a.files:
        low = {m.lower(): m for m in mods}
        sel = []
        for f in a.files:
            f = f.replace('\\', '/')
            if f.startswith('src/'):
                f = f[4:]
            if f.lower() in low:
                sel.append(low[f.lower()])
            else:
                hit = [m for m in mods if f.lower() in m.lower()]
                if not hit:
                    sys.exit('not a module of builds/1004/link.order: ' + f)
                sel += hit
        mods = list(dict.fromkeys(sel))
    os.makedirs(a.out, exist_ok=True)
    res, logdir = run(a.cxx, mods, flags(a.cxx, a.out, a.cmd, a.warn), a.cmd, a.out, a.jobs)
    txt = summary(res, logdir)
    print(txt if len(txt) < 6000 else txt[:6000] + '\n... (full: %s)' % os.path.join(logdir, 'summary.txt'))
    return 0 if all(rc == 0 for f, rc, e in res) else 1


if __name__ == '__main__':
    sys.exit(main())
