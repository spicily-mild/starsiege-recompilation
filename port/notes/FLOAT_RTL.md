# FLOAT_RTL - the Borland 5.02 floating-point runtime for the clang build

Files: `port/compat/borland_float.h`, `port/compat/borland_float.c`, `port/compat/borland_float_x87.inc` (top-level asm,
included by the .c), gate `port/compat/tests/float_probe.c` + `float_gate.py`.
[M] = measured, [I] = inferred.

## Why

1.004 runs with the x87 control word 0x0F7F (64-bit precision, round toward zero; `RUNTIME_DIFFERENCES.md` item 4).
Borland's conversions and math routines are x87 code that follows that word; ucrt's do not (items 5, 6). These files
are the BC5 RTL algorithms written again for the port (no Borland source text copied):

| Borland source | here | how |
|---|---|---|
| `SCANTOD.C`, `_POW10.C`, `QMUL10.ASM`, `FUILDQ.ASM`, `LDTRUNC.C`, `STRTOD.C`, `ATOF.C` | `bf_scantod`, `bf_pow10`, `bf_fuildq`, `bf_ldtrunc`, `port_strtod`, `port_atof` | C with `long double` (x87 80-bit in clang i686): digits gathered in a 64-bit integer (19 digits, extra digits truncated), one multiply or divide by the 10^n table (same 80-bit constants) |
| `ATOL.C` | `port_atol`, `port_atoi` | 32-bit wrap (ucrt saturates) |
| `SCANNER.C`, `SCN2I64.C` | `port_vsscanf`, `port_sscanf` | the whole scanner (all conversions), not only %f |
| `VPRINTER.C`, `REALCVT.C`, `XCVT.C`, `FUISTQ.ASM` | `port_vsprintf` & co. | %e %f %g %E %G by the Borland algorithm (scale by 10^n, fistp in the current rounding mode, 19 significant digits, zeros after; `+INF`/`-NAN`; -0 printed as 0); flags, width, precision and padding as VPRINTER; d i u o x X c s p n passed one at a time to ucrt `snprintf` (measured equal in `RUNTIME_DIFFERENCES.md` item 5); a bad spec copies the rest of the format and ends the call, as VPRINTER's `abandon` |
| `SIN/COS/TAN.ASM` + `F87SINE.ASM`, `ATAN/ATAN2.ASM` + `F87ATAN.ASM`, `ACOSASIN.ASM`, `SQRT.ASM`, `FMOD.ASM`, `FLOOR/CEIL.ASM` + `ROUND.ASM`, `EXP.ASM` + `F87EXP.ASM`, `LOG.ASM` + `F87LOG.ASM`, `POW.ASM` | `port_sin` ... `port_ceil` in `borland_float_x87.inc` | the same x87 instruction sequences (fprem by pi/4 + fptan for sin/cos/tan, not fsin; fpatan; f2xm1/fscale; fyl2x; frndint with a temporary rounding mode) |

Things the gate pinned down that the sources alone did not say [M]:
- **Return values stay 80-bit.** Borland's `return (double)x;` of a long double emits no store (bcc32 -S: `fld tbyte; ret`),
  so `atof`, `strtod` and every math function hand the caller an unrounded 80-bit ST(0); the caller rounds when it stores.
  The port does the same (`port_atof`/`port_strtod` are aliases of long double functions; the math routines are asm).
- **HUGE_VAL is +infinity** in the cw32mt of 1.004: `atof("1e400")` = inf, `log(0)` = -inf (HUGEVAL.C also holds a
  DBL_MAX variant; not the one linked).
- **Byte 0xFF:** `strtod`/`atof` read it as end of string; `sscanf` reads it as end of input in literals, `%s`, `%c`, `%[`
  but as 255 in `%d` and `%f`.
- **`exp()` and `pow()` change the control word:** F87EXP sets chop for one `frndint` and then clears the rounding bits,
  so after `exp(x)` with |x*log2(e)| >= 0.5 the word is round-to-nearest (0x037F from 0x0F7F) until the game's next
  `__ftol`. Reproduced (the gate compares the control word after every call).
- Error cases go through `port_matherr` like Borland's `__matherr` + default `_matherr`: UNDERFLOW gives 0 silently,
  TLOSS the NaN silently, the others set errno and return the Borland value (sin/cos/tan of |x| >= 2^53: NaN 0x7FF8000000042000;
  acos/asin out of [-1,1] and atan2(0,0): NaN ...440; sqrt(<0): NaN ...020; log(0): -inf; log(<0): NaN; exp overflow:
  inf; pow(0,0): 1 with DOMAIN; pow(0,<0): inf).

## Not equal to 1.004 (said plainly)

- **The math error message box is not reproduced by default.** In 1.004 (a GUI program) Borland's `_ErrorMessage` shows
  "acos: DOMAIN error" and the like in a message box (`SOURCE/MISC/WIN32/ERRORMSG.C`, not run here). The port calls
  `port_matherr_report(text)` with the same text; it is NULL (silent), and the link leaves it so. Pointing it
  at a `MessageBoxA` wrapper would match 1.004.
- **The control word after exp/pow in the game.** The routines change it as Borland's do (gate above); 1.004's next `__ftol`
  sets 0x0F7F again, clang's inline conversion does not. `port_fpu_ftol_1004()` restores it after the conversion at the
  sites where 1.004's `__ftol` follows in the same function, and at the end of the functions where none follows (RUNTIME_FIXES
  item 5): there clang goes back to chop at the return, 1.004 at its next `__ftol` after it (port/README.md "Known differences from 1.004").
- **`x / 255.0f` and other divisions by a constant** (caller code, not the RTL): bcc32 compiles them as a multiply by an
  80-bit reciprocal constant (1.004 g_cds.cpp `applyGammaCorrection` 0x658dbc: `fld tbyte [0x658ea8]; fmulp`), clang as a divide; the last bit can differ [M for
  that site].
- `%Lf`/`%Le` (Borland long double, 10 bytes on the stack) are read as clang's 12-byte long double; `%L` in scanf stores
  10 bytes. Neither occurs in the tree [M: 0 uses, item 5].
- `_vsnprintf`/`snprintf` do not exist in BC 5.02's tree usage (0 uses); given with Microsoft semantics (-1 when cut).
- `port_atol`: a byte >= 0x80 before the number is not skipped as space (Borland indexes its ctype table with a negative
  char there; undefined). Gate strings with 0xA0 and 0xFF agree [M].

## Include (in build.py since the link)

After the existing two `-include` entries in `build.py` (`FL = LANG + [...]`), append:
```
'-include', os.path.join(COMPAT, 'borland_float.h')
```
so the line reads `..., '-include', os.path.join(COMPAT, 'borland_rtl.h'), '-include', os.path.join(COMPAT, 'borland_float.h')]`,
and compile and link `port/compat/borland_float.c` with the `objs` flags (measured with `-O2 -march=pentium
-fno-strict-aliasing -fwrapv -ffp-contract=off`; never `-ffast-math` or SSE math for this file). `borland_float.c` undoes
the macros itself, so it may be compiled with or without the force-include. Checked [M]: `build.py check` with the
header force-included passes 537 of 537 modules, 0 header errors.

Names redirected (object-like macros, so a member such as `CMDConsole::log` becomes `port_log` consistently in its
declaration, definition and calls): `atof strtod atol atoi sscanf vsscanf sprintf vsprintf _snprintf snprintf _vsnprintf
vsnprintf fprintf vfprintf printf vprintf sin cos tan atan atan2 acos asin sqrt fmod pow exp log floor ceil`.
`#define PORT_BORLAND_FLOAT_NO_REDIRECT` before the include turns the macros off. Not redirected: `fabs` (Borland calls
FABS.ASM = `fabs` instruction, the same value), float forms (`sinf` etc.: 0 uses in src, only comments), `modf`
(13 lines, one file; not measured).
The tree uses no `.asm` reference to these RTL names [M: grep of `src/**/*.asm`].

## Gate [M]

116 rows (58 per mode), 0 differing values.

`python3 -I port/compat/tests/float_gate.py OUTDIR --n 100000`: inputs from a fixed seed;
float_probe.c built with bcc32 5.02 (`-WC -5 -O2 -a4 -ff`, cw32mt) and with clang + borland_float.c (`-include`); both run
under wine (own WINEPREFIX, default OUTDIR/wineprefix, no DISPLAY) with the control word set before every call to
0x0F7F (chop) and to 0x137F (nearest, masked: the start-up phase). Compared bit for bit: math results as 80-bit + the
control word after the call; strings as raw result bytes; printf as text lines. ~25 s per full run.

| item | values per mode | differing (chop / near) |
|---|---|---|
| sin cos tan atan atan2 acos asin sqrt fmod pow exp log floor ceil | 100,000 each (incl. 646 special pairs (38 x 17): +-0, denormals, DBL_MAX, inf, nan, +-pi, 2^53, 709.78 ...; 1 in 50 random bit patterns) | 0 / 0 each |
| atof (80-bit, stored as float, stored as double), strtod (80-bit value and rest pointer), atoi, atol | 100,000 strings (game decimals, 10-40 digit strings, exponents to +-320, repr of random doubles, `%.9g` floats, leading space/tab/+/./5., empty, `-`, `.`, `e5`, `1e`, `0x10`, inf/nan forms, 1e400, 1e4933, 1e-99999, denormals, float/double edges, bytes 0xA0 0xFF) | 0 / 0 each |
| sscanf `%f`, `%lf`, `%f %f %f`, `%f, %f, %f`, `%d`, `%x`, `%i`, `,%d,%d,%f`, `%[^,],%s` (the tree's formats) | same 100,000 strings | 0 / 0 each |
| sprintf `%f %e %g %.0f %6.2f %.1f %5.3f % g %08f %G %.17g %#g %+e %-10.3f %E %.10e %.20f %3.0f %0.0f %08.2f %.3g % le %#.0f %+08.3e %.0e %.40f %*.*f` and a mixed `%d|%5.2f|%s|%x|%g` line | 100,000 doubles (incl. specials, halfway cases 0.05 2.675 1.005, 1e20..1e41, float values) x 28 lines | 0 / 0 each |

Sensitivity check [M]: the same probe built with clang and plain ucrt (no header) differs in every row above except a
few, e.g. chop: sin 98,936, atof as double 42,034, `%f` 49,884 of 100,000.
The gate found, before they were fixed: HUGE_VAL (inf, not DBL_MAX) and the 0xFF rule (also per conversion).

## A compiler difference met on the way (not the RTL) [M]

`sprintf(out, "%g", (float)d)` with d = 1e-300 prints `1e-300` from the Borland-built probe and `0` from the clang one:
bcc32 (-O2 -ff) did not round the `(float)` cast of a value passed to a variadic function, in 698 of 3000 lines of
an early run. The gate now stores the float in a `volatile float` first. Whether the game has such casts in printf
arguments, and whether bcc32 also skips other float casts, was not looked at [open].

## Open

- The call sites: clang spills x87 temporaries as 64-bit doubles and Borland may keep 80 bits (or the reverse); that
  is code generation of the callers, outside these files [I].
- `modf` and `fabs` gated (`float_gate.py` rows `fabs`, `modf`, `modf int`; port/README.md "Known differences from 1.004": "ucrt behind the redirected
  names"): `fabs` equal; ucrt `modf` gives -0 for the fraction of a negative integral value and NaN for a NaN where Borland
  gives +0; not redirected, as the 13 lines of LS_Fltr.cpp are its own integer macro and src/ has no RTL `modf` call. The gate
  also compares errno after every math call and every error report text (rows `... errno`, `report ...`).
