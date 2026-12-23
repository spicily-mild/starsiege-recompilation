# Translation units

Headings: Finding a unit · Where a global belongs · The pool lead and include order · Header constants in _DATA ·
The header-static series · _STCON0_ and globals with constructors · Registrations and late emissions · Folding and sorting files

The original's modules (units) are the frame everything else sits in: a function in its real unit
sees the inlines, declarations and data its original saw. Each unit has one data block and one BSS
block, then its string pool. `ssm tu` sees one file: after any change that moves a literal, a
static, a global with a constructor or a registration macro, run `bin/ssm scan --check --base HEAD`.

## Finding a unit

- `ssm data FILE` says "the original's data there is also claimed by <other file>", or REF on
  `<_DATA+..>` in several functions of one class whose strings agree except for a base shift -> the
  two files are one original module: merge them, functions in address order (`python3
  scripts/modules.py` lists such groups; `ssm data 0xVA` says whose data an address falls in).
  (ESCSDelegate: FearCSDelegate.cpp + ssShippedCSDelegate.cpp)
- A group is real only if the pools or code ranges interleave: our compiler rounds a unit's data
  up to 4, which can overlap the next by 3 bytes and is not a fault. (ssCampaignDataBlockRegistry)
- A string pool that restarts at `.sae`/`.dtb`/`.dtf` inside a file's range, or a header-static
  series address -> a unit boundary: each unit's data is its statics and function-static tables in
  definition order, then its own pool. The `@Class@3$vsn` stub after a class ends that unit's text; a
  class with no such stub shares its neighbour's unit. A unit without a series ends at its
  `_STCON0_`/`_STDES0_`. (Host/AddressBook/Join/Splash/Options, GuiVehIcon + GuiSquadController, Tank's ssTankNet.cpp)
- A pool that sits before a class's tag object (table, pool, then the 0x98-byte tag) -> two units
  back to back: the first owns the table and one function, the second starts at the tag. Split by
  what the pool and the tag say, not by class. (ssHudElementTable.cpp, HudLayout, HudManager)
- A pool right after the previous unit's vtables with no statics before it, and a series at its
  start -> one unit with the class after it. (ssWeaponArray.cpp: data then equal)
- A file holding two address ranges whose statics sit far apart, or two runs of the same include
  set, or a pack/unpack pair split over two files -> split or gather by address range; share types in
  a header. (ssInputBindList from ssInputConfigDelegate, ssSquadOrder into two, ssVehicleNet.cpp)
- A REF on a string address off by a round amount (0x400) with the code complete -> the unit's pool
  holds the literals of every function before it: gather every literal-bearing function of the
  address range into one file in address order. A file whose data base agrees only for one
  function's strings, the earlier pool unreferenced, is one unit misordered. (ssVehicleModule.cpp,
  ESBasePlugin)
- A function whose strings sit in a unit's pool belongs in that unit's file, even when another file
  calls it; the pool also takes the strings of functions not yet written in its gaps.
  (stripDisallowedLoadout, toggleStaticsGhosted, ssWaitRoomDelegate's kick/ban onDialogPush)
- A REF on `_STCON0_` with the class's tag object far from the file's other data -> the
  persistence code (tag registration, `read`, `write`) is a unit of its own: split it out.
  (ssVehiclePersist.cpp from ssVehicleShipped.cpp)
- A function whose address is far from the file's others sits in the wrong file; its statics
  belong to another unit's data, so it cannot match where it is. A REF on a zero-filled `char
  name[ 0x51 ] = ""` template (`mov esi,imm; mov ecx,0x14; rep movs`) with the bytes right is the
  same: each function has its own template in its unit's data. (GuiVehCustController::onMessage)

## Where a global belongs

- Place a global by its address, not by who uses it: a global used by one class can sit among
  another unit's statics; a plain flag 4 bytes before another file's data is that file's first
  static; an initialised global written by one function belongs to that function's unit; a table one
  unit reads whose strings open another's pool is defined in the pool's unit, `extern` in the reader.
  (gSimContainerRenderLocked, `suspended` in ssServerCommands, FearPlayerPSC 0.01f, gSsPreferenceSliders
  in ssCpuPreferences.cpp)
- A global of ours that matched code reaches at another unit's address (`refers to <_BSS+N>` of our
  file) is often that unit's existing member under another name: check the neighbours with `ssm
  data 0xVA` (`Sfx::Manager::sm_3dVolumeAtten`, `sm_2dVolumeAtten`, `SimTerrain::PrefVisibleDistance`);
  delete ours. Two of our globals at one address are one variable. (ssSplashDelegate, soundFX, simTerrain.cpp)
- Initialised globals of another unit defined in your file show as REF on `<_DATA+..>` and extra
  literals: move each to the file owning the neighbouring addresses, but not into a file whose
  `_STCON0_` already matches. (g_ssDropInAllowed -> ssConnectAdmission.cpp; ssComputerRegistry regressed)
- `ssm image --relocs` says "the original refers to X as its own _DATA (ours: defined in M)" -> the original
  defines X in that unit, even with every byte and verdict equal: move the definition there (at its data
  place), drop a data-only file that held it (ssConnectAdmission.cpp -> PlayerManager.cpp's head, dxguid.cpp ->
  ssServerCommands.cpp's head; bcc32 refers to its own unit's variables through the segment wherever they are
  defined, so the place inside the unit does not matter to the order).  "X, Y are one target" -> one object.
- A static initialised table of member pointers belongs to the unit whose pool follows it.
  (ssHercMovementModes in ssHercSlots2Adapters)
- A helper `static` in one file that two units call becomes an external of the unit that defines
  it once the units are split; declare it in the caller's file.

## The pool lead and include order

- `.dtb`/`.dtf` (and `.sae`) at the start of a file's pool that ours lacks, or in another order ->
  header default-argument literals are emitted at parse time in include order: `.dtb .dtf` from
  `grdFile.h`, `.sae` from `simAction.h` (also reached through `simGame.h` -> `simWorld.h`), `.bay`
  from `BayesNet.h`. `.dtb .dtf .sae` wants `#include <grdFile.h>` first; `.sae .dtb .dtf` wants
  `<simAction.h>` then `<grdFile.h>`, or `<simTerrain.h>` after the other includes; some files need
  it after the n-th include (after `simGuiDelegate.h`). A unit with neither has only the headers it
  really includes; an extra `.bay` -> drop `BayesNet.h`. Earlier lines that said "always first" or
  "after simAction.h" were each one file's case. (ssInputConfigDelegate, ssCameraFly, ssGuiVehIcon,
  ssHudMtrDamage, ssGuiButton, Flyer `_STCON0_`)
- A unit with no data in the original that uses `SimGame::get` emits one `.sae` of ours through
  `simGame.h`: harmless while nothing refers to it. (Flyer's first unit)
- Diagnose the lead with `bin/ssm data FILE --why` (each literal's header and the first include
  path to it; `--why ALTFILE` for a candidate order) rather than by trying include combinations.

## Header constants in _DATA

- A namespace-scope `const long double` in a header lands in `_DATA` of every file that includes
  it, used or not (`ssTankLoco.h` RepInvTwoPi: 12 bytes at the front of tank.cpp and Flyer).
  Header `static const` float/double objects and `static const char` arrays (`ssVehicleTick.h`,
  `ssAimTracking.h` `SSAimTrackingConst`, `flyerNetRead.h`) also put bytes at the front of `_DATA`.
  The original has these as literals in the code pool: make them `#define`s or an `enum`, or drop the
  include and declare the one function needed. Then `ssm data` says the content equals the original's.
  (ssShippedCSDelegate, ssVehicleModule, flyerNetRead.h)
- A file-scope `static const float X = 1.0f` used by one function, after a fold, breaks the data
  base ("REF refers to `_DATA+0x0`"): write the literal in the function. Folding can also move a long
  double constant (`FL_WRITE_ANGLE16`) from the code pool to `_DATA`. (ssVehicleFlagViewpointNear,
  flyerMotion: open)
- A unit with no strings has no data: any `_DATA` that shows up after a fold is a stray static const
  or header namespace.

## The header-static series

- The same small function at many addresses with nothing referring to it -> a `static` function
  defined in a header (not `inline`: Borland then emits no copy). Every including unit gets one.
  Four headers (`ssSubsystemQueries.h`, `ssControlAxisQueries.h`, `ssSensorQueries.h`,
  `ssRunTimer.h`, some units add `ssChatFlood.h`) make the series: each unit that included them
  opens with the same ten functions (`fld [edx+0x154]`, `xor edx,edx; mov [eax+0x44],edx`,
  `advanceAxisServo`, the Ecm and Thermal tests, the timer). Include them in the order the image
  shows (armor-first or axis-first; ssLocoTick: axis, subsystem, sensor, timer). (ssGuiEncyEntry.cpp,
  ssHudMtrChatRecieve: 13 at once)
- A series is LOST while the function after it is unmatched: `ssm tu --all` lists it LOST until the
  unit's first real function matches right after it in source order; then it resolves in a full scan.
- A series stays LOST or "nothing at this address" because something is emitted between it and the
  unit's first function: a registration macro at the top of the file (`getClass`), a template
  instance definition, another unit's function, an uncalled forwarder, a non-original static helper.
  Move it after the unit's functions (with a forward declaration) or out of the unit; `_STCON0_` must
  still follow a unit function. (ssSoundTrigger, flyerMotion, ssServerCommands, ssDatPlugin, ssSensorNet.cpp,
  ssDamageCtor.cpp)
- A local copy of a series function (`ssTkResetAxisCurrent`, `SSBlastAlertTimer`, a hand-written
  `ssEcmEnabledAndPositive`, `TimedTransition::locoAdvanceAxisAndReadCurrent` at the series'
  `ssAxisSample` address) -> include the header, delete the copy, call the series function.
  (ssLocoTick, ssVehicleModule, ssVehicleNet)
- Unit boundaries hide behind series members matched under other names: list the unclaimed
  `ghidra_functions.txt` starts in a unit's range; a run of 6-40 byte functions with `mov
  [eax+0x44],0` / `call advanceAxisServo; fld [ebx+0x44]` is a series. (Flyer F3)
- Unused template helpers right after the series (find/append/erase on a `Vector<Hud::MeterType>`,
  whose `resize` symbol names the element type) are static functions of the unit. (0x00498f74)
- A header static included only for a name the file no longer uses is a LOST copy: drop the include.
  The "real: N unclaimed originals" hint in a file of `extern "C"` accessors is a range guess: those
  small originals are other units' static constructors and header inlines. Check before pairing.

## _STCON0_ and globals with constructors

- `_STCON0_` is the run of constructors of the unit's globals in definition order. One that matches
  only the tag-registration part while the original's starts earlier -> the unit's other globals
  with constructors are defined elsewhere: `ssm target` at the original's `_STCON0_` shows which
  globals it constructs, in order; define them in the unit's file in that order. (ssVehicleModule.cpp:
  ssGameRandom, gSsVehicleDefinitions, ssAreaRandom; ssWeapon.cpp: ssScaledInstanceRandom,
  gSsWeaponTypes, then the tag)
- `_STCON0_`/`_STDES0_` LOST or REF -> a global with a constructor defined in the wrong file. A global
  the old comments call "no constructor in the image" (a POD view struct) is often constructed by the
  unit's `_STCON0_` one step after the last function: define it as the real class. (aiManeuverFiring.cpp)
- A `_STCON0_` REF after a fold with the pool right -> the data base shifted: a header constant, the
  registration in the wrong unit, or the pool lead. (Flyer: all three)
- `_STCON0_` is compiler-generated: it has no source line, so no marker places it.

## Registrations and late emissions

- `IMPLEMENT_PERSISTENT_TAG` emits `getClass` where it stands: write the macro where the original's
  `getClass` sits (between the neighbours of its address), in the unit whose data holds the tag. A
  file of registrations has its `getClass` stubs in a row, then `_STCON0_`. (ssSoundTrigger, flyerMotion,
  simGuiPersTags: +342)
- A tagged class's `dump`, `initFields` and `create` unmatched -> they are placed through the file's
  static initialiser, so the file's `IMPLEMENT_PERSISTENT_TAG` lines must be the original's, in its
  order, with its tags.
- Implicit destructors and `TaggedClass::create` showing `Resource<T>::unlock` as a call instead of
  inline -> the file holds other code that uses it first; they match once the registration file holds
  only its registrations. (simGuiPersTags)
- Small virtual overrides placed after the unit's `_STCON0_`/`_STDES0_` in the image -> inline
  members: define them `inline T C::f()` in the .cpp. A member among a unit's compiler-generated tail
  (template instances, inline destructors) whose template calls stay out of line (a 6-byte thunk to
  `Vector<void*>::push_back`) -> an inline virtual defined in the class body; it replaced a `#pragma
  option -vi-` stand-in. (ssHercSlots2Adapters, Vehicle::Order::accept)
- A 4-byte `static Int32 x = 3` between the tag object and the next pair -> the version word a
  missing `write()` puts out: look for unclaimed addresses between `read` and `packUpdate`.
  (StaticInterior::write)

## Folding and sorting files

- Keep every unit file's functions in address order: the pool is first-use order, intra-file calls
  come out REF otherwise, and a cut into a file that did not compile can append them reversed.
  (turret.cpp, ssGuiChatController)
- File-scope and function-local statics share one `_DATA` order (definition order): sort a file by
  address only if all its statics precede the first function, and keep a far-away helper that sits
  among a series unit's functions in its place. (PlayerManager.cpp, ssHercPlugin)
- A static inline forward-declared above its first user and defined later is not inlined: define it
  before the first function that uses it; a non-inline static helper called before its definition
  needs a forward declaration, not a reorder. Keep a header of inlines (`ssTeamRelation.h`) included
  above a function moved into the file. (ssVehicleModule fold, ssReactToNearbyHostile)
- Move whole functions byte for byte (`AGENTS.md`), one file folded at a time, `ssm tu` on both and
  `scan --check` after: a function of another unit in the middle of a file moves every later address,
  and `ssm tu` does not show it. (ssDatPlugin / ssFindTurretDefinition)

- a static helper over a Vector of four-byte values whose append calls 0x00402830 (Vector<void
  *>::resize) takes a Vector<void *>; REF "calls Vector<T>::resize but original has Vector<void*>"
  means the element type is wrong, not the code (ssWeapon appendIfAbsent)

- a file whose _STCON0_/_STDES0_ stays LOST with "no room at the file edge (matched code is there)"
  is usually out of address order: the resolver looks after the last function in source order. `ssm
  outline FILE --order` then `ssm move FILE FILE ...` places both (ssSmokePuff, ssOrderList,
  ssInputConfig); a callee that is itself a LOST template instance does not stop it.

- ssm image data rows of 5-10 bytes for ours (".sae" in units the original gives no pool) and a +/-
  pair between neighbours often mean one original unit split in several: a pool restarting at
  `.sae`/`.dtb`/`.dtf` between vtables is a new unit (ssHudCtrls was five units, ssLoadDisplay two,
  ssHudDlgChat two); split with ssm move into new files and add them to link.order
- placement inside a module: `tu`/`outline` print a `placement:` line when a function sits at another point inside its module than in the original. `outline` = ours defines it in the .cpp, the original made it among the virtual segments: define it in the class body (PlayerManager::processQuery, checked by compile). `inline` = the reverse: take it out of the class body and define it in the .cpp at the place named (GuiTabCtrl::onMessage, checked). A function the original has past the unit`s _STCON0_/_STDES0_ is always one of these: no `ssm move` puts it there.  [2026-12-09 01:12]
- (superseded 2026-12-09 by README "Inside a module": any first MENTION makes the record; a class never completed gets a block in every unit that names it; a completed one only with a constructor call) template instance order inside a module (`vorder`): bcc32 emits a class template`s instances as one block per class, where the class is first instantiated in the unit (a class member, a global`s definition, a member access); those only _STCON0_/_STDES0_ need come after the functions` ones; a class whose ctor/dtor the unit never needs gets no instances. To move a block: change which declaration or include first instantiates it (main.cpp: the include order).  [2026-12-09 01:12]
- placement: the getClass of a persistence macro (IMPLEMENT_PERSISTENT_TAG) moves with the macro LINE, by hand (ssm move refuses it); when the macro tag data then shifts _DATA (REF, GONE), move the static before it along (ssShellScreens: gShellMusic first, the macro after it).  [2026-12-09 01:38 starsiege-matching]
- vorder (template instance blocks inside a module): the order is the first MENTION of Vector<X> in cpp32 output, and an `extern Vector<X> g;` in a header counts (ssMissionBriefState: ssMissionStatistics.h moved above ssMissionBriefState.h). Type descriptors follow the same rule (ssCpuPreferences: simTerrain.h, simdebris.h before simExplosion.h).  [2026-12-09 02:23]
- A type descriptor @$xt$ carries the class name as a string: a descriptor that differs only in its name text means the original named the type otherwise (Vector<Targeteur>, Vector<Sensor::Blip>, Vector<Reactor::Consumer>, Vector<MountPointDefinition>, SimSoundCockpit). `ssm image --functions --full` lists such content runs; rename the type.  [2026-12-09 02:23]
- Vtable slots swapped after the base class ones (GuiChatController onMessage/onKeyDown, HudMapView onMouseMove, PlayDelegate): overrides of a SECONDARY base (Responder) take new slots of the primary vtable in the derived class DECLARATION order. Reorder the declarations in the class body.  [2026-12-09 02:23]
- vorder and `taken` (2026-12-09): a class template's block comes at its FIRST MENTION in the unit, any mention (a typedef, a pointer, a prototype, a member, a template member declarator such as tVector.h's `Vector<T>::iterator VectorPtr<T>::begin()`); a mention that does not COMPLETE the class (typedef, pointer, reference, prototype) gives every unit that sees it the whole block, and the link takes it in the first in link order (main.cpp); a completing one (member, base, `extern` object, `V<T>::x`) gives a block only where the constructor is called. To move a block earlier without other units emitting it, the earlier mention must complete the class. `tu`'s `taken` says when an earlier unit would take it.  [2026-12-09 research]
