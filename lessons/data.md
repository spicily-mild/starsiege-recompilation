# Data, statics, constants

Headings: Reading ssm data · Statics · The string pool · Float and long double constants ·
Dead initialisers in the pool

A REF on `_DATA` or `_BSS` is about the file's data, not the function. Data across files and units
(which file a global, a pool or a header's constants belong to) is in `units.md`.

## Reading ssm data

Start with `bin/ssm data FILE.cpp`. It prints each data segment of your file, the base address the
references imply, and, when they imply more than one, the runs of offsets that agree: the first
offset of a run is where the layout departs. `+N` from there on: the original has N more bytes
before that point (a static or literal we lack). `-N`: we have N bytes it has not. A `_BSS` run
whose base lies among initialised data means those statics are initialised in the original. Do
not load the tool's modules by hand to dump the object.

- REF on `<_DATA+..>` -> statics in the wrong order, count or value, or the string pool has an
  extra literal. Definitions lay out in source order. `ssm data 0xVA` shows the original; look at
  the item after the one named too (the check compares up to the next referenced offset).
- A function's string operands all one byte off, code identical -> one literal in its pool has
  another length: read the neighbouring literal at the base (`"winMissionEditor.cs"`, not
  `RegisterObjects.cs`; `""` against `" "`). (MissionPlugin::consoleCallback, ssDebriefDelegate)
- An initial value off in a static table (`0.1f` against `0.15f`, 100 against 500) -> REF on the
  file's own `_DATA`: compare the `ssm data FILE` rows. (baseShadowRenderImage)
- The symbols table can be wrong: a struct symbol seen through one member gets a base overlapping
  other data; two adjacent cells written by different code are two plain globals. (ESCSDelegate,
  `gClientCSDelegate`/`gServerCSDelegate`)

## Statics

- Initialised statics, even `= 0`, go to `_DATA`; uninitialised ones to `_BSS`. A static lacking its
  `= 0`, or having one the original lacks, is a REF. "refers to `_BSS+N`, original refers to
  0x74...." while the file's other statics sit at 0x6f... -> the pointer statics are initialised (`=
  0`, first in `_DATA`); a static of a class with a constructor stays in `_BSS`. (ssMapViewSave;
  s_pTeamDelegate; ssHudMtrDamage)
- An object with a constructor argument lands in `_DATA` where the original's is in `_BSS` with a
  `_STCON0_` calling the constructor: `Random x( 0x8377 )` (Random's default seed) shows 1020 zero
  bytes -> `static Random x;`; `static Vector<T> v( 5 )` -> `static Vector<T> v;` (5 is the
  default block size; only its guard byte is in `_DATA`). (ssGuiVehIcon, ssSmokePuff,
  CDAudio::saveOrRestorePlaylistOnFocus, ssCpuPreferences)
- REF on the typeinfo or tag object of a `_STCON0_` off by 4 or 36, with the pool right -> an
  initialised static the original lacks: a link-forcer `int x_link = 0;` (make it `int x_link;`) or
  stand-in `static T x = NULL`. (ssStubClasses)
- A function-static const table indexed by a loop (`[edi]` per step) -> `static const UInt32
  tags[N]` inside the function: function-static tables sit in `_DATA` in function order, before the
  pool, so a file-scope copy puts it first. The reverse, a function-local table whose literals open
  the pool right after the header literals -> a file-scope static defined before the first function.
  (SSShippedCampaignData::resetSavedGameFields, Host tab pages, turret.cpp)
- File statics: initialised ones first; a file-level literal-initialised static just before the
  function that first uses it; a one-arm `static bool` inside that arm. (ESBasePlugin: 12668 bytes equal)
- REF on a global nothing else uses -> the original has a file-local static there
  (`s_debrisRandom` in ssShapeObject).
- A run of 0x98 bytes in `_DATA` -> the object `IMPLEMENT_PERSISTENT_TAG` defines, where the macro
  is written.
- A debug or test hook pointer (`ssInGameCommandHook`) the default arm calls through has no data in
  the original: remove it and the layout stops shifting. (ssHandleVehicleControlAxisEvent)

## The string pool

- String pool order -> the textual order of the literals in source order, and of the headers: a
  header's default-argument literals (`.sae`, `.dtb`, `.dtf`) come first, in include order (`units.md`).
  Not evaluation order: `sprintf( buf, "/away %s", Console->getVariable( ".." ) )` where the original
  has the variable's name first -> the call first, in a named local. (IRCDelegate::onDialogPop)
- REF on a file whose first function's literal sits late in the original pool -> the functions are
  not in address order: sort them (`units.md`). (ssInputConfigDelegate)
- A local `char x[N] = "";` makes the data template and a one-byte `""` in the pool, shifting every
  later literal by one; `char x[N] = { 0 };` makes only the template. (tedPlugin FgetWorldName,
  simTed initTerrainFromName)
- The second copy of a literal one byte later in the original -> the preceding literal ends in an
  explicit `\0` (`"\\/:*?\"<>|\0"`): two NULs. A `""` followed by one more NUL is a `"\0"` literal.
  (validateShellFileName)
- A `static char x[] = ".."` that sits mid-pool in the original, or a function static the original
  addresses through a register (`mov esi,0x6cc8bd; [esi+4]`) -> a writable literal, `char *name =
  "head ";`. (Tank::initializeCockpitNodes, ssVehicleModule)
- `mov edx,<lit>` / `push <lit>` of the same literal at one address from many functions -> a named
  `const char ssGameTag[] = "..."` global; a literal the original shows at another module's address is
  the linker merging duplicates: refer to the named array that owns it (`extern const char
  ssGameVersion[]`). (ESCSDelegate, ssSplashDelegate)
- A 5-byte `"none"` in the pool that no instruction refers to, just before a function's first
  literal -> a dead `const char *name = "none"; name = getString(...)`. (Damage::printArmorAndShieldStatus,
  ESDamage::buildPartContainsDescription: confirmed with `ssm try`, the edit waits on the owner)

## Float and long double constants

- A float constant one bit off -> a product folded in float (`3.5f * 1.05f`), not a literal; or a
  decimal literal Borland parses imprecisely: write `( 1.0L / 49152.0L )`.
- TBYTE constants in the pool after the function that differ in their last bytes (`fld TBYTE;
  fmulp`) -> the source divides: `(long double) code / 65534.0L`, `1.0L / ( 2.0L * M_PI )`, `1.0f /
  150.0f`; Borland folds it into a multiply by its own reciprocal, which no hand-written decimal
  rounds the same. 1/65534 and 1/65535 are different constants. Rule `inv-two-pi`. (Tank::unpackUpdate)
- A divisor that is a constant expression is folded in long double; the original folded in float,
  so write one literal. `x / 30.0` becomes a multiply by a 10-byte reciprocal in the code pool.
- Which width a literal is pooled in: the narrowest of float, double, long double that holds its value exactly,
  whatever its suffix: `0.5`, `0.5L` and `0.5f` are one 4-byte constant; `0.1f`, `0.1`, `0.1L` three (4, 8, 10
  bytes).  So a `qword`/`tbyte` operand names the suffix only for an inexact value.  `x / K` becomes `fld tbyte
  [1/K]; fmul x` (the reciprocal first) unless 1/K is exact (`x / 2.0f` is `fmul [0.5]`); `x * ( 1.0 / K )` is `fld
  x; fmul qword`.  Literal factors fold only when adjacent: `x * a * b` is two `fmul`s, `x * ( a * b )` and `a * b *
  x` one constant.  `x * 1.0f`, `x + 0.0f`, `x * -1.0f` are kept; `m->f += k` loads k first, `m->f = m->f + k` the
  member first.  (reference/BCC32-ALLOCATOR.md, "Expression folding and instruction selection")
- A constant-pool byte DIFF after the code is a wrong literal (`0.08L` for `0.04L`): read it with
  `ssm data 0xVA`. (Flyer::buildGroundAlignedMatrix)
- A `long double` literal in the expression is emitted after the function; a `static const long
  double` goes to `_DATA`: `#define k ( 1.0L / 255.0L )` keeps the body and removes the data.
  (ESDamage::setEntryDelay)
- REF "refers to `_DATA+N`: the original's data at 0x55xxxx" on a float operand that sits right
  after the function's `ret` -> a literal in the expression (`1.0f / period`), not a `static const
  float`. An `fld ds:<_DATA+n>` where the original stores the immediate (`mov [x],0x41c80000`) ->
  `#define` for the header's `const float`. (ssSNGetSensorRangeWithFloor, SSAimTrackingConst::kDefaultHeight)

## Dead initialisers in the pool

- The float pool after the code in another order than first use (the original's `0.0f` first, ours
  `1e-12f` from an `IsZero`), all code matching -> locals declared with `= 0.0f` and assigned in the
  next statements: the dead `0.0f` initialiser emits nothing but enters the constant first.
  (Herc::updateRateScaledSeq4A/B)
- Every pool operand after some point 4 low in ours -> an unloaded float in the original's pool:
  find the local declared at that point and give it the value as a dead initialiser (`float hitZ =
  -1.0e30f; hitZ = world.z;`). 4 zero bytes before a double, which look like alignment padding, are
  a dead `float angle = 0;`. (Tank::sampleGroundNormalSmoothed, HudMtrRadar::renderPercentBar)

- a second unreferenced "" (or any literal) in the pool right after a used one is a dead store in
  the original: `selected = "";` after the last use of selected (ssIRCDelegate preRender); ssm try
  --sub of a trailing dead assignment finds it

- REF on a string operand where the original's address lies in another file's _DATA (e.g. 'V
  001.000r' at ds:0x006d7275) -> not a literal: the original references that file's global (extern
  const char ssGameVersion[]). (PlayerPacketStreamClient::processRecorderStream)

- a _BSS row of state/data.tsv whose base lies in the _DATA range (ssHudMtrChatRecieve 0x006f3200,
  ssPlayDelegate 0x006f938c) is an initialised global in the original: `static float x = 0.0f;` /
  `bool b = false;` moves it to _DATA; the image tool then shows a +/-300000 _BSS pair (it compares
  by distance to the next row)

- an array of ours with a wrong bound shows as a _BSS/_DATA size difference only: ssInputBindList
  g_inputEntryText 128 -> 256 (the next row begins 0x100 later), FearDynamicDataPlugin returnBuffer
  4096 -> 1024, ssServerCommands: the Vector (0x7388a4) is defined before the 1024 byte buffer
  (0x7388b4)

- a literal the original reads from a named array elsewhere (FearPlayerPSC "V 001.000r" =
  ssGameVersion at 0x006d7275 in ssShippedCSDelegate) is `extern const char ssGameVersion[]` in the
  reader: 21 of 21 references then agree

- a unit-start static of the original (ssScenerySkyDetail in simSky, ssVehicleShadowDetailScale in
  ssVehicleRenderImage, ssVehicleAnimationDetail in ssFootprints) is defined in the unit that owns
  it, not in the file that computes it; "image --why" says "nothing of ours accounts for" +
  addresses of a symbol in state/symbols.tsv to find it

- image --why with an original .dtb .dtf (or .dtb .dtf .sae) block at module start+0 wants #include
  <grdFile.h> first; at +5 (after .sae) grdFile.h after the simCanvas chain; a missing .sae after
  .dtf wants #include <simAction.h> after grdFile.h

- a header whose only use is one type or literal (simTerrain.h for SimTagDictionary) leaks .dtb/.dtf
  into the pool; --why says "drop that include": include the narrow header (simTagDictionary.h)
  instead (simGuiFrameDraw)
