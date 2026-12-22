# port/asmc: 13 of the 24 original assembly objects in C

2026-12-21. [M] measured, [I] inferred. Modules: m_base m_dot m_fpuCW m_matf m_mdiv m_quatf m_sqrt
m_trig types g_timer, and since the second round ts_fast mipBlit g_bm. Written new from the disassembly of the prebuilt objects the link uses (`STARSIEGE_ASMBASE`, port/README.md); this is a reconstruction, not Dynamix's source.

**Result [M]: all 47 functions and the 6 data symbols are bit-equal to the original objects in every input tried** (table below).
No function had to keep its original object. The exe with all 13 C versions starts and runs as a dedicated server ("Server run" below); no
client run, so nothing here was seen drawing.

## Use

```
python3 -I port/build.py link --asmc all            # or a comma list: --asmc m_dot,m_sqrt      (default: none)
python3 -I port/asmc/test/run_test.py --n 1000000 --seed 7 --sweep 1009     # the differential test, about 3 minutes
python3 -I port/asmc/test/run_test.py --mutants --n 1000000                 # one planted fault per function: all must be found
python3 -I port/asmc/test/run_test.py --speed
```

Without `--asmc` nothing changes: the exe is byte-equal to the one linked before the option existed [M]. With `--asmc all` (13 modules) it links with rc 0 [M]. The 11 software-renderer modules are still the original objects,
so the exe is not yet free of Borland-built input ("What is left" below).

## How the C is written

- Same symbols and conventions as the converted objects (cdecl; regparm(3) for the old `__fastcall` ones). The files declare their
  own prototypes: a float result comes back in ST(0) with 64 bits of precision, which the headers call `float`; `long double` says that in C.
- Flags: the exe's CODEGEN plus `-fno-math-errno` (otherwise a call and an errno test sit behind every fsqrt).
- The order of additions, and of loads against stores, is the original's; it shows when the output lies over an input.
- `PROD` (asmc.h) reads with `volatile`: with a signalling NaN in memory the x87 picks another payload when both factors are loaded first.
- Inline assembly: only the two control-word functions of m_fpuCW. `__rdtsc()` in g_timer is a compiler builtin.
- fsincos, fprem and fyl2x are reached through the runtime's `sincosl`, `fmodl` and `log2l` (MinGW: the same instructions). From 2^63 up
  fsincos returns nothing and the original goes on with a short register stack; `x87stack.h` models that, so even that garbage is equal.

## Limits

- **For a target without an x87 (WebAssembly, ARM, x86-64 with SSE):** these files show exactly what each routine computes and in which order, but they rely on an
  80-bit `long double`, on the game's round-toward-zero mode and on x86 builtins. They will not give equal bits there as they are [I; not tried].

- **Rounding modes [M]:** equal under 0x037F, 0x0F7F, 0x007F, 0x027F and 0x0C7F (nearest and chop). Not equal with rounding down or up: `m_RMat3F_set`
  differs in the last bit in about 4 of 1,000 inputs, `m_log2_RealF` in the sign of zero (down only). No code was found in the tree that calls them so.
- **A hole in the test:** `gfxBitmapInvert` compares its row pointers signed, as the original does (read, not tested): no test buffer crosses 0x80000000,
  so a planted unsigned compare passes. The exe is large-address-aware, so such buffers can occur in the game.

- **CPU [M on this one only: AMD Ryzen 7 5800X3D].** (a) `m_Angle*_reduce` above 2^66 or so returns the partial remainder of one fprem;
  how far one fprem goes is the CPU's choice, and the C has the rule measured here. (b) `log2l` uses fyl2xp1 near 1 where the original
  uses fyl2x; equal here, and another CPU may round the two differently. Run the test on an Intel machine before relying on either.
- **Another system:** the math is plain C, but m_fpuCW (inline asm), g_timer (rdtsc), the regparm attribute and the divide-error helper are x86. Equal bits need an 80-bit `long double` and a runtime with the same sine and cosine. On ARM the
  results will differ [I]; what that means for the network game is an open question.
- Not compared: sticky exception bits of the status word; registers a caller may not rely on (eax after a void function, the upper half of
  eax after `m_fpuGetControlState`, ecx, edx). `ts_fast`, the one asm caller, reads none of them after its two calls [M: disassembly].
- g_timer above 38 entries reads past its table in both versions and was not compared.

## Test

`asmc_test.c` calls both versions through one trampoline with the same registers, stack and memory, and compares ST(0) (all 80 bits) or eax,
384 bytes of memory around the pointers, the control word, the x87 stack depth, ebx/esi/edi/ebp/esp and the exception raised. Control words 0x037F and
0x0F7F. Inputs: world distances, unit values, angles, values near 1, any bits, a list of 49 edge values (signed zeros, denormals, infinities, quiet
and signalling NaN, huge), integers of every size, and sets whose terms cancel (ordinary random values hide a wrong order of additions behind
40 spare bits). Pointers often overlap or coincide. There are no counts in the first ten modules. Seven one-argument functions
are also swept over every 1009th of all 2^32 inputs.

Found by the test while writing and fixed: the order `(sum + p) + third` in the last row of m_TMat3F_TMat3F_mul, and the NaN payloads above.

## One row per function

Inputs: both control words and the sweeps together. "Mutant": inputs that differed with one small fault planted in that function (2,000,000 tried).
Ticks: rdtsc ticks per call including the test's call, best of 400 runs of 200 calls, on a loaded machine; read the ratio, and only roughly.

(gfx_push_time and gfx_pop_time share 2,000,000 calls: 999,053 and 1,000,947.)

| module | function | inputs | differ | mutant differs | orig ticks | C ticks | C/orig | remark |
|---|---|---|---|---|---|---|---|---|
| m_base | `m_RealF_to_RealX` | 2000000 | 0 | 373099 | 6.6 | 6.6 | 1.00 |  |
| m_base | `m_RealF_to_Int32` | 2000000 | 0 | 279838 | 5.1 | 8.8 | 1.73 |  |
| m_base | `m_sqrt_RealF` | 10513316 | 0 | 1229460 | 7.6 | 7.6 | 1.00 |  |
| m_base | `m_sqrtf_RealF` | 2000000 | 0 | 2000000 | 7.8 | 8.8 | 1.13 |  |
| m_base | `m_invsqrtf_RealF` | 10513316 | 0 | 705866 | 9.0 | 9.9 | 1.09 |  |
| m_base | `m_log2_RealF` | 10513316 | 0 | 1179569 | 39.3 | 73.6 | 1.87 | log2l of the runtime (fyl2x / fyl2xp1) |
| m_base | `m_log2f_RealF` | 2000000 | 0 | 1994806 | 5.8 | 7.3 | 1.26 |  |
| m_base | `m_pow2f_RealF` | 10513316 | 0 | 623931 | 8.3 | 7.5 | 0.90 |  |
| m_base | `m_fog_RealF` | 2000000 | 0 | 338153 | 20.2 | 15.6 | 0.77 |  |
| m_dot | `m_dotSign2` | 2000000 | 0 | 17202 | 25.8 | 12.8 | 0.49 |  |
| m_dot | `m_dotSign3` | 2000000 | 0 | 25262 | 25.3 | 11.2 | 0.44 |  |
| m_dot | `m_dotSign3e` | 2000000 | 0 | 4794 | 25.5 | 11.6 | 0.45 |  |
| m_dot | `m_asm_dot2` | 2000000 | 0 | 1853960 | 22.3 | 7.3 | 0.33 |  |
| m_dot | `m_asm_dot3` | 2000000 | 0 | 134556 | 22.4 | 8.3 | 0.37 |  |
| m_dot | `m_asm_cross3` | 2000000 | 0 | 154538 | 28.6 | 12.8 | 0.45 |  |
| m_fpuCW | `m_fpuGetControlState` | 2000000 | 0 | 2000000 | 22.9 | 7.8 | 0.34 | inline asm; ax only |
| m_fpuCW | `m_fpuSetControlState` | 2000000 | 0 | 999636 | 62.9 | 47.3 | 0.75 | inline asm |
| m_matf | `m_Point3F_len` | 2000000 | 0 | 554526 | 8.8 | 8.0 | 0.90 |  |
| m_matf | `m_Point3F_lenf` | 2000000 | 0 | 2000000 | 14.1 | 14.4 | 1.02 |  |
| m_matf | `m_Point3F_normalizef` | 2000000 | 0 | 1863080 | 51.2 | 51.5 | 1.01 |  |
| m_matf | `m_Point3F_Point3I` | 2000000 | 0 | 269091 | 8.0 | 11.7 | 1.47 |  |
| m_matf | `m_Point2F_RMat2F_mul` | 2000000 | 0 | 1974011 | 9.5 | 9.5 | 1.00 | original fault kept: both results go to r[0] |
| m_matf | `m_Point2F_TMat2F_mul` | 2000000 | 0 | 1340709 | 9.3 | 9.2 | 0.98 | as above, and p[0] twice |
| m_matf | `m_Point3F_RMat3F_mul` | 2000000 | 0 | 5208 | 13.3 | 13.6 | 1.03 |  |
| m_matf | `m_Point3F_TMat3F_mul` | 2000000 | 0 | 6284 | 15.3 | 15.3 | 1.00 |  |
| m_matf | `m_Point3F_RMat3F_mulInverse` | 2000000 | 0 | 679644 | 12.6 | 12.8 | 1.01 |  |
| m_matf | `m_Point3F_TMat3F_mulInverse` | 2000000 | 0 | 27485 | 17.0 | 16.5 | 0.97 |  |
| m_matf | `m_TMat3F_TMat3F_mul` | 2000000 | 0 | 1781156 | 52.4 | 51.3 | 0.98 |  |
| m_matf | `m_RMat3F_set` | 2000000 | 0 | 545298 | 201.1 | 388.1 | 1.93 | x87 stack model from angle 2^63 up |
| m_mdiv | `m_muldiv32` | 2000000 | 0 | 40 | 26.3 | 32.5 | 1.23 | keeps both divide exceptions |
| m_mdiv | `m_muludiv32` | 2000000 | 0 | 4 | 23.6 | 20.4 | 0.86 | keeps both divide exceptions |
| m_quatf | `m_QuatF_set` | 2000000 | 0 | 1465421 | 219.6 | 390.3 | 1.78 | x87 stack model from angle 2^64 up |
| m_sqrt | `m_sqrt_` | 10513316 | 0 | 11300 | 44.7 | 32.5 | 0.73 |  |
| m_trig | `m_AngleX_cos` | 2000000 | 0 | 435504 | 8.8 | 5.8 | 0.65 |  |
| m_trig | `m_AngleX_sin` | 2000000 | 0 | 757600 | 14.3 | 13.8 | 0.96 |  |
| m_trig | `m_AngleF_sincos` | 10513316 | 0 | 1874301 | 71.7 | 111.7 | 1.56 |  |
| m_trig | `m_AngleD_sincos` | 2000000 | 0 | 1937774 | 71.7 | 112.7 | 1.57 |  |
| m_trig | `m_AngleF_reduce` | 10513316 | 0 | 982548 | 9.9 | 18.2 | 1.84 | one fprem: CPU rule above exponent difference 64 |
| m_trig | `m_AngleD_reduce` | 2000000 | 0 | 1185054 | 9.9 | 18.2 | 1.84 | as above |
| g_timer | `gfx_push_time` | 999053 | 0 | 33831 | - | - | - | rdtsc replaced by a counter in the test |
| g_timer | `gfx_pop_time` | 1000947 | 0 | 362497 | - | - | - | as above; original faults kept |

Data: `costab` (1025 words, both names) and `RealF_One/Half/Zero/Pi/2Pi`: equal, planted faults found.

Slower in C: whatever uses sine and cosine (1.6 to 2.6 times over four runs: `sincosl` takes and gives 80-bit values through memory and tests the
status word; at most about 370 ticks more per call), m_log2_RealF (1.4 to 1.9), the two reductions (1.8) and the float to integer conversions (1.0 to
1.7: one inline fistp, the result copied through the stack [I]). What that costs per game frame was not measured. Faster: the dot, cross and sign functions (the original's `enter`). gfx_push/pop_time were not timed.

## Second round: ts_fast, mipBlit, g_bm

Ticks as above, the middle of three runs. "Mutant" is out of 2,000,000 (both words).

| module | function | inputs | differ | mutant differs | orig ticks | C ticks | C/orig | remark |
|---|---|---|---|---|---|---|---|---|
| ts_fast | `transform_project_prepare` | 2000000 | 0 | 18614 | - | - | - | the five private cells are compared |
| ts_fast | `persp_transform_project` | 2000000 | 0 | 4757 | 47.4 | 44.0 | 0.93 | |
| ts_fast | `ortho_transform_project` | 2000000 | 0 | 4257 | 44.5 | 29.9 | 0.67 | |
| ts_fast | `clip_intersect` | 2000000 | 0 | 337576 | 58.0 | 57.1 | 0.98 | plane near; right: 45.9 / 44.0 |
| mipBlit | `MipBlt` | 2000000 | 0 | 579696 | 4990 | 3587 | 0.72 | one 64 x 64 tile, not rotated |
| g_bm | `gfxBitmapInvert` | 2000000 | 0 | 164558 | 13668 | 13651 | 1.00 | 256 x 256, 8 bit |

- **The objects equal the Tribes sources** (`Ts3/code/ts_fast.asm`, `Terrain/Code/mipBlit.asm`, `Dgfx/code/g_bm.asm`) [read side by side, not by a tool].
- **ts_fast inputs:** made cameras (rotations and arbitrary matrices, points inside and outside, w = 0, denormal w, a w that is 0 only once
  stored as a float) and every value kind of the first round; each outcome of the clip test occurs (13,000 times or more per function over both
  words). clip_intersect: vertices of a list, all 7 planes, every flag, both projections, and output vertices that coincide with
  or overlap an input, which the callers never do (`ts_PointArray.cpp` always takes a new last vertex).
- **bitmap inputs:** gfxBitmapInvert: every width 1 to 260 by height 1 to 66 at 8 and 24 bit, then random sizes up to 3072 bytes by 256 rows, strides
  that are no whole dwords, overlapping rows. MipBlt: the eight placements of `grdMipMake.cpp` at 2 to 256 pixels, other sizes, odd strides, output on top of the
  source, arbitrary steps. The caller's buffers are compared with their surroundings.
- **Kept from the original:** `clip_intersect` in an orthographic view multiplies the projected depth by the far vertex' z, not the new vertex' z.
  A 2 x 2 tile copies two rows whatever the row count says. gfxBitmapInvert compares the row pointers signed.
- **Not run, same endless loop in both [read]:** gfxBitmapInvert with a stride below 4, MipBlt with 0 rows. A clipping plane number above 6 is undefined in the C (the original
  jumps through the bytes after its table); the callers count to at most 7 planes.
- Signalling NaN: whether the original loads a value first or takes it from memory shows in the NaN it stores. `MEM`/`LERP` in ts_fast.c keep that by the order of volatile
  reads. It depends on how clang picks instructions, so rerun the test after a compiler change.
- A trap for planted faults [M]: `(float)(1.0f / w)` changes nothing; clang divides in the 80-bit register and leaves out the rounding.

## Server run

One run of each exe [M], on a later build of ours that carries further changes: the dedicated server under Wine 9.0, no window, map DM_Avalanche,
150 s. With and without `--asmc all` the console logs differ only in clock readings; no access violation. This covers start, the mission load and
an empty server: no vehicle, no renderer. It says nothing about ts_fast, mipBlit or g_bm (drawing, terrain textures, bitmap files).

## What is left before no Borland-made object is in the link

The 11 software-renderer modules of `rbgfx.lib`, still converted by omf2coff.py [M]:

| object | code + data bytes | used by |
|---|---|---|
| p_scane | 4059 + 12516 | p_edge, glidesfc |
| p_rastdc | 6810 + 2952 | p_funcs, p_edge, r_draw, glidesfc |
| p_txrc | 633 + 8244 | p_txcach |
| rn_persp | 9642 + 15765 | p_funcs |
| rn_nptex | 4150 + 52 | p_funcs, p_edge |
| rn_nontx | 581 + 12 | p_funcs, p_edge, r_draw |
| rn_fill | 1196 + 49 | l_draw |
| l_raster | 440 + 16 | l_draw |
| b_blit | 3300 + 40 | b_draw, g_ddraw |
| g_cleara | 74 + 0 | g_clear |
| g_contxt | 0 + 668 (data only) | p_txcach, p_funcs, p_edge, r_draw |

Outside themselves they need only `_markFunctionWritable`, `_timerStore` and `_timerVal`: they patch their own code [I from the name]. They can go in two ways: write them in C, or leave out
the Software device and give the C++ modules that name them stubs. Glide (`glidesfc`) and DirectDraw (`g_ddraw`) also name some of them, so a stub needs a look at each caller.
