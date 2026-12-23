# omf2coff: the 24 assembly objects of the 1.004 link as COFF for lld

`port/omf2coff.py` converts Borland/TASM OMF-386 objects and OMF library members to COFF i386 objects that
lld (MinGW, i686-w64-mingw32) links. The code bytes stay the original TASM output: nothing is rewritten.
Self-contained, stdlib only. Gate: `port/test_omf2coff.py`.

## Usage

```
python3 -I port/omf2coff.py LIB.lib:member -o OUT.o        # rbml.lib:m_matf (THEADR base name, case-insensitive)
python3 -I port/omf2coff.py IN.obj -o OUT.o                # a prebuilt object (m_trig.obj, mipBlit.obj, types.obj)
python3 -I port/omf2coff.py LIB.lib --all -d OUTDIR         # every member
python3 -I port/omf2coff.py IN[:member] --dump              # segments, groups, frames, publics, externals
   --writable-code   code sections get IMAGE_SCN_MEM_WRITE (see "Self-modifying code": not needed by default)
   --keep-names      do not rename Borland @fastcall names
python3 -I port/test_omf2coff.py --base <ssm work folder of 1.004> --bindir <llvm-mingw bin> --work <out dir> [--symbols] [--no-exe]
```

The 24 inputs (builds/1004/link.order): `.tools/darkstar/rbts3.lib:ts_fast`; `rbgfx.lib:` p_scane p_txrc g_cleara b_blit
g_contxt rn_fill rn_nontx rn_nptex rn_persp p_rastdc l_raster g_timer; `rbgfxio.lib:g_bm`; `rbml.lib:` m_base m_dot m_fpuCW
m_matf m_mdiv m_quatf m_sqrt; `src/engine/Ml/obj/rbobj/m_trig.obj`, `src/engine/Terrain/obj/rbobj/mipBlit.obj`,
`src/engine/Core/obj/rbobj/types.obj`.

## What the objects hold [M, --dump]

All 24 are TASM `.model flat` objects of the same shape: `_TEXT` (class CODE, dword aligned, use32), `_DATA` (class DATA,
dword aligned), groups FLAT (empty) and DGROUP (`_DATA`), three `$$` debug segments (dropped with their fixups, which are
the only 16:32 pointer fixups). Records used: THEADR, COMENT, LNAMES, SEGDEF, GRPDEF, EXTDEF, PUBDEF, LEDATA, LIDATA (16-bit
form, in p_scane, p_txrc, rn_persp; no fixup inside it), FIXUPP (threads), LINNUM, MODEND. No COMDEF, LPUBDEF, LEXTDEF,
COMDAT, BSS or CONST segment (the tool handles COMDEF/LPUBDEF/LEXTDEF/BSS anyway, untested for lack of a case). Every
fixup outside the debug segments is offset32 with frame FLAT: 2,445 relocations, 2,425 segment-relative (DIR32), 20
self-relative (REL32: ts_fast 2, p_txrc 1, b_blit 2, rn_fill 1, rn_nptex 3, rn_persp 11). No fixup carries a displacement
field (0 of 24,264 FIXUPP subrecords over every member of the four libraries and the three objects, debug ones included);
the addend is the value stored in the field. One quirk: g_contxt both EXTDEFs and PUBDEFs `_gfxPRC _gfxRC _gfxSpan _gfxPDC` (TASM GLOBAL in a shared include):
the references go to its own public, no undefined symbol is made.

Mapping: CODE -> `.text`, DATA/CONST -> `.data`, BSS/STACK -> `.bss`; segment alignment kept as the COFF align flag;
segment targets -> the section symbol, external targets -> the external symbol, addend written back into the field
(COFF implicit addend). Bytes no LEDATA writes (TASM `dd ?`) are zero (ilink32 left its buffer contents there).

## Names and the rename map

TASM writes the cdecl names with the leading underscore that MinGW i386 C names also have: no rename for those.
Borland register-convention (`__fastcall`) C functions are named `@name`; clang has no Borland register convention, but
`__attribute__((regparm(3)))` passes the same registers (EAX, EDX, ECX) and is named `_name`. All of these functions take
at most three pointer/reference arguments (no stack arguments, so Borland's left-to-right push and callee pop never
apply [M, the headers]) and return in ST(0) or nothing. The converter renames them (this is the whole rename map):

| OMF name | COFF name | module | header (clang needs `regparm(3)` there, not `__fastcall`) |
|---|---|---|---|
| `@m_RealF_to_Int32` | `_m_RealF_to_Int32` | m_base | engine/Ml/Inc/m_base.h:24 |
| `@m_RealF_to_RealX` | `_m_RealF_to_RealX` | m_base | engine/Ml/Inc/m_base.h:23 |
| `@m_AngleF_sincos` | `_m_AngleF_sincos` | m_trig | engine/Core/inc/m_trig.h:35 |
| `@m_AngleF_reduce` | `_m_AngleF_reduce` | m_trig | engine/Core/inc/m_trig.h:36 |
| `@m_AngleD_reduce` | `_m_AngleD_reduce` | m_trig | engine/Core/inc/m_trig.h:97 |
| `@m_AngleD_sincos` | `_m_AngleD_sincos` | m_trig | engine/Core/inc/m_trig.h:98 |
| `@m_AngleX_sin` | `_m_AngleX_sin` | m_trig | not declared in src |
| `@m_AngleX_cos` | `_m_AngleX_cos` | m_trig | not declared in src |

**Header edit the port needs (not made here):** under clang, `__fastcall` means Microsoft fastcall (ECX, EDX, name
`@name@N`), so the six declarations above must read `__attribute__((regparm(3)))` under `#ifdef __clang__` (original text
in `#else`). m_base.h:25-29 (`m_mulf16` and friends, also `__fastcall`) have no definition among the 24 objects.
No C++-mangled (`@name$q...`) name occurs in any of the 24 objects [M].

Header check [M, grep over the port tree's src]: every public that src
uses is declared `extern "C"` with `__cdecl` (or a variable inside `extern "C"`), apart from the six `__fastcall` ones above
and `markFunctionWritable` (defined in C in engine/Dgfx/code/writfunc.cpp, `extern "C" __cdecl`). Not declared anywhere in
src (asm-internal or unused): `_timerStore` (g_timer, shared between the asm modules), `_gfx_cache_texture`,
`_RemapDIBBits`, `_gfx_draw_bm_16`, `_gfx_draw_transparent_bm_16`, `_gfx_stretch2_blit`, `_gfx_draw_fill_gour_raster`,
`_gfx_draw_fill_gour_raster_tri`, `_GFXRenderSpanUVWNew`, `_outer_loop_interp_shade`, `_outer_loop_no_interp_shade`,
`_outer_loop_no_interp_shade_new`, `_GFXasmLine2D_g`, `_m_Point2F_RMat2F_mul`, `_m_Point2F_TMat2F_mul`, the two
`m_AngleX` functions, `costab` (no underscore) and the five `_RealF_*` of types.obj (types.h has them as macros; only
m_trig's `fld _RealF_2Pi` uses the data). `_costab` in src is a different, `static` table (LSTrig.h:91).

### Externals the 24 objects need

| module | externals |
|---|---|
| ts_fast | _m_Point3F_TMat3F_mul |
| p_scane | _kList _markFunctionWritable _timerStore _timerVal _vList _vertexCount |
| p_txrc | _markFunctionWritable _timerStore _timerVal |
| g_cleara | - |
| b_blit | _markFunctionWritable |
| g_contxt | - |
| rn_fill | _gfxPDC _gfxPRC _gfxRC _gfxSpan _markFunctionWritable _timerStore _timerVal |
| rn_nontx | _gfxPDC _gfxPRC _gfxRC _gfxSpan _markFunctionWritable _timerStore _timerVal |
| rn_nptex | _gfxPDC _gfxPRC _gfxRC _gfxSpan _markFunctionWritable _timerStore _timerVal |
| rn_persp | _gfxPDC _gfxPRC _gfxRC _gfxSpan _markFunctionWritable _timerStore _timerVal |
| p_rastdc | _gfxPDC _gfxPRC _gfxRC _gfxSpan _markFunctionWritable _spanListPtr _timerStore _timerVal |
| l_raster | - |
| g_timer | _markFunctionWritable |
| g_bm | - |
| m_base | - |
| m_dot | - |
| m_fpuCW | - |
| m_matf | - |
| m_mdiv | - |
| m_quatf | - |
| m_sqrt | - |
| m_trig | _RealF_2Pi |
| mipBlit | - |
| types | - |

Only `_markFunctionWritable` comes from outside the 24 (writfunc.cpp); the others are defined by one of the 24
(`_m_Point3F_TMat3F_mul` m_matf, `_RealF_2Pi` types, `_gfx*` g_contxt, `_timerVal`/`_timerStore` g_timer, `_kList _vList
_vertexCount` p_rastdc, `_spanListPtr` p_scane) [M: all 24 converted objects plus a one-line C `markFunctionWritable` link
into one exe with lld without an undefined or duplicate symbol].

### Publics they define (140)

| module | publics (COFF names, after the rename) |
|---|---|
| ts_fast | `_clip_intersect` `_ortho_transform_project` `_persp_transform_project` `_transform_project_prepare` |
| p_scane | `_edgehead` `_edgetail` `_gfx_add_edges` `_gfx_scan_edges` `_gfx_scan_edges_z` `_maxedge` `_maxspans` `_newedges` `_nextFreeBlock` `_pavailedge` `_spanListPtr` `_surfstack` |
| p_txrc | `_g_currNoiseIndex` `_gfx_cache_texture` `_sg_randomNoise` |
| g_cleara | `__gfxClearScreen` |
| b_blit | `_RemapDIBBits` `_gfx_draw_bm` `_gfx_draw_bm_16` `_gfx_draw_bm_s` `_gfx_draw_stretch_bm` `_gfx_draw_stretch_bm_s` `_gfx_draw_stretch_translucent_bm` `_gfx_draw_stretch_transparent_bm` `_gfx_draw_stretch_transparent_bm_s` `_gfx_draw_translucent_bm` `_gfx_draw_transparent_bm` `_gfx_draw_transparent_bm_16` `_gfx_draw_transparent_bm_s` `_gfx_stretch2_blit` |
| g_contxt | `_gfxPDC` `_gfxPRC` `_gfxRC` `_gfxSpan` |
| rn_fill | `_gfx_draw_fill_gour_raster` `_gfx_draw_fill_gour_raster_tri` `_gfx_draw_fill_raster` `_gfx_draw_translucent_raster` |
| rn_nontx | `_GFXRenderSpan` `_GFXRenderSpanA` `_GFXRenderSpanC` `_GFXRenderSpanS` |
| rn_nptex | `_GFXRenderSpanUV` `_GFXRenderSpanUVA` `_GFXRenderSpanUVC` `_GFXRenderSpanUVCT` `_GFXRenderSpanUVS` `_GFXRenderSpanUVSR` `_GFXRenderSpanUVST` `_GFXRenderSpanUVT` |
| rn_persp | `_GFXRenderSpanUVW` `_GFXRenderSpanUVWA` `_GFXRenderSpanUVWC` `_GFXRenderSpanUVWCR` `_GFXRenderSpanUVWCT` `_GFXRenderSpanUVWCTR` `_GFXRenderSpanUVWNew` `_GFXRenderSpanUVWR` `_GFXRenderSpanUVWS` `_GFXRenderSpanUVWST` `_GFXRenderSpanUVWTR` `_outer_loop_interp_shade` `_outer_loop_no_interp_shade` `_outer_loop_no_interp_shade_new` |
| p_rastdc | `_DeltaCalcPolyUVQW` `_DeltaCalcPolyW` `_DeltaCalcTriUVQW` `_DeltaCalcTriUVQWH` `_DeltaCalcTriUVQWS` `_DeltaCalcTriUVW` `_DeltaCalcTriUVWH` `_DeltaCalcTriUVWS` `_DeltaCalcTriWH` `_DeltaCalcTriWS` `_NewRasterizeSpans` `_NewRasterizer` `_RasterizeRect` `_cList` `_kList` `_tList` `_vList` `_vertexCount` |
| l_raster | `_GFXasmLine2D` `_GFXasmLine2D_g` |
| g_timer | `_gfx_pop_time` `_gfx_push_time` `_timerStore` `_timerVal` |
| g_bm | `_gfxBitmapInvert` |
| m_base | `_m_RealF_to_Int32` `_m_RealF_to_RealX` `_m_fog_RealF` `_m_invsqrtf_RealF` `_m_log2_RealF` `_m_log2f_RealF` `_m_pow2f_RealF` `_m_sqrt_RealF` `_m_sqrtf_RealF` |
| m_dot | `_m_asm_cross3` `_m_asm_dot2` `_m_asm_dot3` `_m_dotSign2` `_m_dotSign3` `_m_dotSign3e` |
| m_fpuCW | `_m_fpuGetControlState` `_m_fpuSetControlState` |
| m_matf | `_m_Point2F_RMat2F_mul` `_m_Point2F_TMat2F_mul` `_m_Point3F_Point3I` `_m_Point3F_RMat3F_mul` `_m_Point3F_RMat3F_mulInverse` `_m_Point3F_TMat3F_mul` `_m_Point3F_TMat3F_mulInverse` `_m_Point3F_len` `_m_Point3F_lenf` `_m_Point3F_normalizef` `_m_RMat3F_set` `_m_TMat3F_TMat3F_mul` |
| m_mdiv | `_m_muldiv32` `_m_muludiv32` |
| m_quatf | `_m_QuatF_set` |
| m_sqrt | `_m_sqrt_` |
| m_trig | `_costab` `_m_AngleD_reduce` `_m_AngleD_sincos` `_m_AngleF_reduce` `_m_AngleF_sincos` `_m_AngleX_cos` `_m_AngleX_sin` `costab` |
| mipBlit | `_MipBlt` |
| types | `_RealF_2Pi` `_RealF_Half` `_RealF_One` `_RealF_Pi` `_RealF_Zero` |

## Self-modifying code

[M, llvm-objdump -d -r of the converted objects, a write instruction whose relocated operand points into `.text`]:
`rn_nptex` 23, `rn_persp` 10, `p_txrc` 1 instructions write into their own code (patched immediates/displacements before
the span loops). ts_fast's 8 hits are a jump table disassembled as code (false positives). The modules make their code
writable themselves at run time: p_scane, p_txrc, b_blit, rn_fill, rn_nontx, rn_nptex, rn_persp, p_rastdc and g_timer call
`markFunctionWritable` (VirtualProtect PAGE_EXECUTE_READWRITE). So the default flags (code R-X, like the retail .text)
work as long as writfunc.cpp is linked and the calls happen before the first patch, as in the 1.004 game; `--writable-code`
exists for a build that wants the flag in the image. All references are DIR32 relocations, so lld's base relocations
(`.reloc`, present in the test exe) keep the patch targets right when the image is relocated.

## Gate result

Command: `python3 -I port/test_omf2coff.py --base <folder with the prebuilt files> --bindir <llvm-mingw-20261202 bin> --work <scratch folder>
--symbols`, exit 0.

**Gate 1 [M]: 24 of 24 objects pass.** The COFF side is read with llvm-objdump `-h -t -r -s` (not our parser); the OMF side
with ssm's own reader `ssm/omf.py` (written for the relink, shares no code path with omf2coff). Checked per object: section
order and sizes; every byte outside relocated fields identical; every relocation at the same offset with DIR32 <->
segment-relative, REL32 <-> self-relative, the same target (section or external name after the rename) and the stored
addend equal to the OMF's; publics (name, section, offset) and externals equal.

| module | bytes | relocs | publics | externals |
|---|---|---|---|---|
| ts_fast | 1303 | 36 | 4 | 1 |
| p_scane | 16575 | 153 | 12 | 6 |
| p_txrc | 8877 | 39 | 3 | 3 |
| g_cleara | 74 | 0 | 1 | 0 |
| b_blit | 3340 | 57 | 14 | 1 |
| g_contxt | 668 | 0 | 4 | 0 |
| rn_fill | 1245 | 65 | 4 | 7 |
| rn_nontx | 593 | 41 | 4 | 7 |
| rn_nptex | 4202 | 483 | 8 | 7 |
| rn_persp | 25407 | 1017 | 14 | 7 |
| p_rastdc | 9762 | 518 | 18 | 8 |
| l_raster | 456 | 17 | 2 | 0 |
| g_timer | 240 | 6 | 4 | 1 |
| g_bm | 49 | 0 | 1 | 0 |
| m_base | 196 | 1 | 9 | 0 |
| m_dot | 318 | 0 | 6 | 0 |
| m_fpuCW | 35 | 2 | 2 | 0 |
| m_matf | 1337 | 0 | 12 | 0 |
| m_mdiv | 35 | 0 | 2 | 0 |
| m_quatf | 111 | 4 | 1 | 0 |
| m_sqrt | 82 | 0 | 1 | 0 |
| m_trig | 2215 | 6 | 8 | 1 |
| mipBlit | 119 | 0 | 1 | 0 |
| types | 20 | 0 | 5 | 0 |

(bytes = initialised section bytes; publics/externals as COFF symbols.)

**Gate 2 [M]: pass, 63 checks, 0 failures.** `port/test/mathtest.c` (plain C, `clang -O1 -march=pentium`) linked by lld
with the converted m_base m_dot m_fpuCW m_matf m_mdiv m_quatf m_sqrt m_trig types, run under wine: 26 functions called
(m_sqrt_RealF, m_sqrtf_RealF, m_invsqrtf_RealF, m_log2_RealF, m_log2f_RealF, m_pow2f_RealF, m_sqrt_, m_muldiv32,
m_muludiv32, m_fpuGet/SetControlState, m_asm_dot2/dot3/cross3, m_dotSign2/3, m_Point3F_len/lenf/normalizef,
m_Point3F_RMat3F_mul, m_Point3F_TMat3F_mul, m_TMat3F_TMat3F_mul, and the regparm(3) ones m_RealF_to_Int32,
m_AngleF_sincos, m_AngleF_reduce, m_AngleD_reduce), compared with libm. Tolerances: 1e-5 relative for the exact x87
functions; 7e-2 for the Blinn bit-trick approximations (m_sqrtf, m_invsqrtf, m_log2f, m_pow2f, m_Point3F_lenf, normalizef),
whose source says "6.5% MAX error" (m_base.asm); measured: m_sqrtf(2) = 1.5, m_invsqrtf(2) = 0.75, m_pow2f(0.5) = 1.5,
normalizef gives length 1.052. m_quatf is linked but not called.

Original behaviours the test met (kept, not fixed): m_AngleF/D_reduce use `fprem`, so a negative angle stays negative
(m_AngleD_reduce(-1) = -1) although the asm comment says 0..2pi; m_AngleD_reduce divides by the float `_RealF_2Pi`;
m_muldiv32 raises a divide error (#DE) when the quotient overflows 32 bits (seen with my first, overflowing test input);
m_sqrt_ uses `jcxz` with an address-size prefix (tests CX, not ECX) at +0x19 [M, disassembly], harmless for the tested
inputs up to 2147395600.

## Notes for the link stage

- Link these as objects (or put them in an `ar` archive); they need `markFunctionWritable` from writfunc.cpp.
- The six `__fastcall` declarations need the clang guard described above, or the calls go to `@name@N` and fail to link.
- `.data` of the rasteriser modules is large (p_scane 12.5 KB, p_txrc 8 KB of tables); all initialised, no BSS.
- `wine` keeps a pipe open after a console exe exits: the gate writes the exe output to a file (`mathtest.out`).
