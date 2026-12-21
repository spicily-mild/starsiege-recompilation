#!/usr/bin/env python3
r"""layout_asserts_gen.py - write port/compat/layout_asserts.cpp: static_asserts on the size and the data member offsets
of the types the game reads or writes raw or hands to Windows, a DLL or assembly, with the numbers taken from the
BORLAND build's TD32 records (layout_compare.py borland), so a clang build of the port tree fails to compile when one of
them moves.

usage (python3 -I):
  layout_asserts_gen.py BORLAND.json [--out port/compat/layout_asserts.cpp]

BORLAND.json is `layout_compare.py borland <ssm scratch>/obj OUT.json` of the Borland build of this tree.  The type
list is TYPES below (category, name).  For each type the generator finds the header that defines its outermost
class in src/ (a .h; a type defined only in a .cpp is reported and left out), takes the size and every named,
non-bit-field data member's offset from the Borland record, and writes them.  Members clang cannot name with offsetof
(access: class members before the first access specifier stay private under `#define private public`) are found by
compiling the file once with build.py's flags and are dropped, each listed in a comment at the end of the file.

Every value written is a Borland measurement; the clang side is checked by compiling the file (build.py link step).
"""
import json, os, re, subprocess, sys

PORT = os.path.dirname(os.path.abspath(__file__))
TREE = os.path.dirname(PORT)
SRC = os.path.join(TREE, 'src')
sys.path.insert(0, PORT)

# (category, Borland type name).  System and DirectX structs are named by their struct tag.
TYPES = [
    # .vol volumes and other streams read with sizeof
    ('volume', 'VolumeItem'), ('stream', 'BlockStream::Header'),
    # bitmaps, palettes, fonts, light maps (.bmp/.pba/.ppl/.pft, texture caches)
    ('bitmap', 'GFXBitmap'), ('bitmap', 'GFXBitmapArray'), ('bitmap', 'GFXPalette'), ('bitmap', 'GFXPalette::MultiPalette'),
    ('bitmap', 'GFXLightMap'), ('bitmap', 'GFXLightMap::Point'), ('bitmap', 'GFXFont'),
    ('bitmap', 'tagBITMAPFILEHEADER'), ('bitmap', 'tagBITMAPINFOHEADER'), ('bitmap', 'tagRGBQUAD'), ('bitmap', 'tagPALETTEENTRY'),
    # assembly-shared (the gate's STRUC types and the software rasteriser's)
    ('asm', 'RMat2F'), ('asm', 'TMat2F'), ('asm', 'RMat3F'), ('asm', 'TMat3F'), ('asm', 'Point2F'), ('asm', 'Point3F'),
    ('asm', 'Point4F'), ('asm', 'QuatF'), ('asm', 'GFXRaster'), ('asm', 'GFXRasterList'), ('asm', 'GFXPolyDrawContext'),
    ('asm', 'TS::TransformedVertex'), ('asm', 'GFXPolyStore'), ('asm', 'edge_t'), ('asm', 'span_t'),
    ('fixed', 'Box3F'), ('fixed', 'SimCollisionImage'), ('fixed', 'SSIcActionMapType'),
    # shapes (.dts)
    ('shape', 'TS::Shape::Node'), ('shape', 'TS::Shape::Sequence'), ('shape', 'TS::Shape::SubSequence'),
    ('shape', 'TS::Shape::Keyframe'), ('shape', 'TS::Shape::Object'), ('shape', 'TS::Shape::Detail'),
    ('shape', 'TS::Shape::FrameTrigger'), ('shape', 'TS::Shape::Mesh'), ('shape', 'TS::CelAnimMesh::Face'),
    ('shape', 'TS::CelAnimMesh::Frame'), ('shape', 'TS::CelAnimMesh::v2Frame'), ('shape', 'TS::PackedVertex'),
    ('shape', 'TS::Material::Params'), ('shape', 'TS::Material'), ('shape', 'TS::DefaultMaterialProps::MaterialProps'),
    # terrain (.dtf/.dtb)
    ('terrain', 'GridBlock::Height'), ('terrain', 'GridBlock::Material'), ('terrain', 'GridFile::Block'),
    ('terrain', 'GridBlockInfo'), ('terrain', 'HiresLightMap'), ('terrain', 'SimTerrain::ContainerProperties'),
    # interiors (.dig/.dil/.dis/.dml)
    ('interior', 'ITRGeometry::Surface'), ('interior', 'ITRGeometry::Surface::Point2'), ('interior', 'ITRGeometry::BSPNode'),
    ('interior', 'ITRGeometry::BSPLeafSolid'), ('interior', 'ITRGeometry::BSPLeafEmpty'),
    ('interior', 'ITRGeometry::Vertex'), ('interior', 'ITRLighting::Light'), ('interior', 'ITRLighting::State'),
    ('interior', 'ITRLighting::StateData'), ('interior', 'ITRLighting::Surface'), ('interior', 'ITRLighting::Surface::Point'),
    ('interior', 'ITRLighting::LightMap'), ('interior', 'ITRLighting::Huffman16Leaf'), ('interior', 'ITRLighting::Huffman16Node'),
    ('interior', 'ITRLighting::Huff16OptTableEntry'), ('interior', 'ITRMissionLighting::IndexEntry'),
    ('interior', 'ITRShape::LOD'), ('interior', 'ITRShape::LODLightState'), ('interior', 'ITRShape::State'),
    # mission objects, recordings, savegames (persist/stream writes with sizeof)
    ('persist', 'SimCameraWaypoint::Data'),
    ('persist', 'SimPath::Waypoint'), ('persist', 'SimInteriorShape::LightAnimParam'), ('persist', 'SimTSShape::AnimationParams'),
    ('persist', 'SimGui::HudMapView::Icon'), ('persist', 'SimDebrisRecord'), ('persist', 'SimExplosionRecord'),
    ('persist', 'SimFireRecord'),
    # vehicle and data files (datplugin, the definitions cleared and filled by byte counts)
    ('vehicle', 'SSWeaponTypeDefinition'), ('vehicle', 'SSProjectileDefinitionRecord'), ('vehicle', 'HercDefinition'),
    ('vehicle', 'FlyerDefinition'), ('vehicle', 'ArmorDefinition'), ('vehicle', 'ComponentDefinition'),
    ('vehicle', 'MountPointDefinition'), ('vehicle', 'HardPointDefinition'),
    # network (master server packets, ack words)
    ('net', 'Net::CSDelegate::Packet'), ('net', 'Net::CSDelegate::GameInfo'), ('net', 'Net::CSDelegate::PingInfo'),
    ('net', 'Net::CSDelegate::GameEntry'), ('net', 'Net::CSDelegate::PingEntry'), ('net', 'DNet::VCProtocol::udpAck'),
    # memory manager headers (MDFmem.cpp walks them by byte)
    ('memory', 'MemoryHeader'),
    # handed to Windows, DirectX, DirectInput, DirectSound, OpenGL
    ('windows', '_DDSURFACEDESC'), ('windows', '_DDPIXELFORMAT'), ('windows', '_DDSCAPS'), ('windows', '_DDCAPS'),
    ('windows', '_DDBLTFX'), ('windows', '_DDCOLORKEY'), ('windows', '_DSBUFFERDESC'), ('windows', '_DSCAPS'),
    ('windows', '_DSBCAPS'), ('windows', '_DS3DBUFFER'), ('windows', '_DS3DLISTENER'), ('windows', 'DIPROPHEADER'),
    ('windows', 'DIPROPDWORD'), ('windows', 'DIPROPRANGE'), ('windows', 'DIDEVCAPS'), ('windows', 'DIDEVICEOBJECTDATA'),
    ('windows', '_DIDATAFORMAT'), ('windows', '_DIOBJECTDATAFORMAT'), ('windows', 'DIEFFECT'), ('windows', 'DIENVELOPE'),
    ('windows', 'tagPIXELFORMATDESCRIPTOR'), ('windows', '_OSVERSIONINFOA'), ('windows', '_WIN32_FIND_DATAA'),
    ('windows', 'tagMSG'), ('windows', '_SYSTEMTIME'), ('windows', 'tagRECT'), ('windows', 'tagPOINT'),
    ('windows', 'tagMCI_OPEN_PARMSA'), ('windows', 'tagMCI_PLAY_PARMS'), ('windows', 'tagMCI_STATUS_PARMS'),
    ('windows', '_GLYPHMETRICSFLOAT'), ('windows', 'tagLOGPALETTE'), ('windows', 'tagBITMAPINFO'),
]
# headers for the system and DirectX tags (the tree's own DirectX headers, as the game includes them)
# Left out on purpose (each compared equal by layout_compare.py; port/notes/LAYOUT.md): MemPlugin::Header/Footer
# (MDFmem.cpp-local), ITRGeometry::BSPLeafWrap (in-memory wrapper, private members), SimMovingShape::Record
# and SimMovingInterior::Record (simMovingShape.h and simMovingInterior.h share the include guard _SIMMOVINGITR_H_: one TU cannot see both).
SYS_INCLUDES = ['windows.h', 'mmsystem.h', 'ddraw.h', 'dsound.h', 'dinput.h']
# the tree's headers are not all self-contained: the umbrella headers the modules include first
PRELUDE = ['types.h', 'ml.h']

DEF = r'\b(?:class|struct|union)\s+(?:__\w+\s+|_\w+EXPORT\s+|[A-Z][A-Z0-9_]*API\s+)?%s\s*(?:\{|:(?!:))'


def find_header(outer):
    pat = re.compile(DEF % re.escape(outer))
    hits = []
    for root, _, fs in os.walk(SRC):
        for f in fs:
            if f.lower().endswith(('.h', '.hpp', '.inl')):
                p = os.path.join(root, f)
                if pat.search(open(p, encoding='latin-1').read()):
                    hits.append(p)
    return sorted(hits)


def include_name(path):
    """The name a module would #include: the file name (the include folders of ssm.json are on the path)."""
    return os.path.basename(path)


def gen(bjson, out):
    B = json.load(open(bjson))['types']
    import build as bp
    incdirs = [os.path.normcase(i) for i in bp.ssm_includes()]
    heads, rows, skipped = [], [], []
    for cat, name in TYPES:
        t = B.get(name)
        if t is None:
            skipped.append((name, 'no Borland record'))
            continue
        outer = name.split('::')[0]
        if name.startswith(('tag', '_')) or name.startswith('DI') or name in ('DIEFFECT', 'DIENVELOPE'):
            h = None
        else:
            hs = []
            for part in name.split('::'):           # the outermost CLASS (TS::, Net::, DNet::, SimGui:: are namespaces)
                hs = find_header(part)
                if hs:
                    break
            if not hs:
                skipped.append((name, 'defined in no header (a .cpp-local type)'))
                continue
            h = hs[0]
            if os.path.dirname(h) not in [os.path.normpath(i) for i in bp.ssm_includes()]:
                skipped.append((name, 'header %s is not on the include path' % os.path.relpath(h, SRC)))
                continue
            if h not in heads:
                heads.append(h)
        T = ('struct ' + name) if h is None else name
        mem = [m for m in t['members'] if m[0] == 'field' and m[3] is None and re.match(r'^[A-Za-z_]\w*$', m[1])]
        rows.append((cat, name, T, t['size'], mem, h))
    return heads, rows, skipped


def write(out, heads, rows, skipped, dropped):
    L = []
    L.append('// layout_asserts.cpp - GENERATED by port/layout_asserts_gen.py; do not edit by hand.')
    L.append('// The sizes and data member offsets below are the BORLAND 5.02 build\'s (TD32 records of the ssm objects of this')
    L.append('// tree, read by port/layout_compare.py).  A clang build fails here when one of these types, which the game')
    L.append('// reads or writes raw or hands to Windows, a DLL or assembly, is laid out differently.  Compiled by')
    L.append('// port/build.py (link step) with the game modules\' flags; it emits no code.  port/notes/LAYOUT.md.')
    L.append('#include <stddef.h>')
    for s in SYS_INCLUDES:
        L.append('#include <%s>' % s)
    L.append('// members that sit before the first access specifier of a class are still private; offsetof needs access')
    for s in PRELUDE:
        L.append('#include <%s>' % s)
    L.append('#define private public')
    L.append('#define protected public')
    for h in heads:
        L.append('#include <%s>' % include_name(h))
    L.append('#undef private')
    L.append('#undef protected')
    L.append('#define LA_SIZE(T, n)      static_assert(sizeof(T) == (n), "layout: sizeof(" #T ") differs from Borland")')
    L.append('#define LA_OFF(T, m, n)    static_assert(offsetof(T, m) == (n), "layout: " #T "::" #m " differs from Borland")')
    cur = None
    nsz = noff = 0
    for cat, name, T, size, mem, h in rows:
        if cat != cur:
            L.append('')
            L.append('// ---- %s' % cat)
            cur = cat
        alias = 'LA_' + re.sub(r'\W', '_', name)
        L.append('typedef %s %s;' % (T, alias))
        L.append('LA_SIZE(%s, %d);' % (alias, size))
        nsz += 1
        for m in mem:
            if (name, m[1]) in dropped:
                continue
            L.append('LA_OFF(%s, %s, %d);' % (alias, m[1], m[2]))
            noff += 1
    L.append('')
    L.append('// %d sizes, %d member offsets.' % (nsz, noff))
    if skipped:
        L.append('// Types of the list left out: ' + '; '.join('%s (%s)' % s for s in skipped))
    if dropped:
        L.append('// Members left out (offsetof cannot name them): ' + ', '.join('%s::%s' % d for d in sorted(dropped)))
    open(out, 'w', newline='\n').write('\n'.join(L) + '\n')
    return nsz, noff


def compile_once(out):
    import build as bp
    cxx = bp.DEF_CXX
    fl = bp.flags(cxx, bp.DEF_OUT, 'objs', False)
    r = subprocess.run([cxx, '-fsyntax-only', '-ferror-limit=0', '-fno-color-diagnostics', '-fno-caret-diagnostics'] + fl
                       + [out], capture_output=True, text=True, errors='replace', cwd=os.path.dirname(out))
    return r.returncode, r.stderr


def main(a):
    if not a:
        sys.exit(__doc__)
    out = a[a.index('--out') + 1] if '--out' in a else os.path.join(PORT, 'compat', 'layout_asserts.cpp')
    heads, rows, skipped = gen(a[0], out)
    dropped = set()
    for _ in range(3):
        nsz, noff = write(out, heads, rows, skipped, dropped)
        rc, err = compile_once(out)
        if rc == 0:
            break
        lines = open(out).read().split('\n')
        new = set()
        for m in re.finditer(r'layout_asserts\.cpp:(\d+):\d+: error: (.*)', err):
            ln = lines[int(m.group(1)) - 1]
            k = re.match(r'LA_OFF\((LA_\w+), (\w+), \d+\);', ln)
            if k and 'differs from Borland' not in m.group(2) and 'static assertion failed' not in m.group(2):
                nm = [r[1] for r in rows if 'LA_' + re.sub(r'\W', '_', r[1]) == k.group(1)][0]
                new.add((nm, k.group(2)))
        if not new:
            break
        dropped |= new
    print('wrote %s: %d sizes, %d offsets; %d types skipped, %d members dropped; clang check rc=%d'
          % (out, nsz, noff, len(skipped), len(dropped), rc))
    for s in skipped:
        print('  skipped %s: %s' % s)
    if rc:
        print(err[:4000])
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
