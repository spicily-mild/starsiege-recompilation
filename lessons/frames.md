# Stack frames and slot order

Headings: Reading the frame · Frame too big or too small · Where each local goes ·
Inline parameters and temporaries · Dead slots

Fix the frame before the instructions: the register budget is per function, and one local more or
less anywhere changes what spills (`registers.md`).

## How bcc32 lays a frame out (measured: reference/BCC32-ALLOCATOR.md, "The frame (stack slots)")

- Three parts, from the top: the **homes** of the variables that live in memory, then the **expression
  temporaries**, and nothing else (a struct passed by value is pushed, outside the frame).  An EBP frame
  counts down from `[ebp-4]`, an ESP frame up from `[esp]`: either way the first variable homed is
  first.  The frame is ESP-relative exactly when EBP is free for a variable (no parameter on the
  stack, the options), else EBP-relative.
- **Homes are in record order: parameters, then locals at their declaration in source order** (a block's
  locals where the block is; an inline's by-value parameter, result and locals where it is expanded,
  after the variable whose initialiser expands it), first everything of 10 bytes or less, then the
  rest.  Not first use, not size classes beyond that one cut, not scope: **two named variables never share
  a slot**, not in sibling blocks, not with disjoint lives.  So the original's slot order is its
  declaration order, and one slot used by two blocks is one variable declared outside both.
- Which variables are homed: address-taken ones, aggregates, every `float`/`double`, candidates the
  colouring evicts or the 31-entry cut leaves out (an inline's `<temp>` past the cut is 4 bytes of frame),
  and a register parameter that lost its register (it is the first home, `[ebp-4]`).  An int with a
  register has no slot; a float initialised and never read keeps one.
- Alignment: a `bool`/`char` takes one byte, packed; anything of 4 bytes or more is aligned to 4 (a
  `double` too).  `char[10]` goes with the scalars, `char[11]` with the aggregates; so does any
  record by its size: a `Point2I`/`Point2F` (8 bytes) or an 8-byte struct temporary is homed among the
  scalars in declaration order, a `Point3F` (12) among the aggregates (the drawWrappedText line below).
- **Expression temporaries** (the int stored for `fild`, a `long double` spilled across a call as 12
  bytes, a 64-bit `fild qword` operand) sit below every home, stack up inside one statement and are
  reused by every statement: the area is the largest statement's.  A slot that two statements use for
  different values, below all the variables, is a temporary, not a variable.
- An int written after `__ftol` and read by `fild` in a slot ABOVE a float variable is a home, not a
  temporary: a memory int declared before the float (the stat-cap family: `volatile Int32 n; float
  have;` matches all four, a locator; the natural form is open).  The same int below every variable is
  the statement's temporary.
- A frame 4 bytes off in a function with more than 31 allocator entries: first ask which inline
  `<temp>` falls below the cut (`ssm alloc`'s `cut` rows are all homed): GuiComboPopUp::onRender has
  one more cut `<temp>` than the original, WaitRoomDelegate::load one fewer.
- To read a frame: `bin/ssm alloc FILE 0xVA --frame` lists each home in order (why it is in memory,
  BELOW THE CUT marked with its place in the table) with the original's offset beside it and names the
  first that differs: the variable created just before it is where the original has one record more
  or fewer.  Since the 2026-12-02 fix it also says: "X pairs with 2 offsets in the original (.. in
  lines A-B, .. in lines C-D)": one variable per block there, declare X in each arm (HercPlugin's
  `target`, `planet`, `ownerObject`); "X and Y have each other's slots": their declarations (or the
  inlines that make them) the other way round (ESBasePlugin's `pm`/`reps`); "X pairs with Y's slot":
  the original builds the value straight into Y (GuiPilotSummaryCtrl::load's `newExtent`); "N bytes not
  accounted for": not one home; "not judged": too few uses paired.  A claimed home larger than a
  variable could be is first a pairing to check: read the original's instructions at that offset.

## Reading the frame

- Every instruction right and only stack offsets differ (`ssm diff --layout` equal, the exact score
  lower) -> draw the original's frame first: each slot's offset and what it holds; then compare the
  first aggregate slot that shifts, not the first differing instruction. Per arm, list the first ebp
  offset where ours minus the original changes and read the step as a size. (HudMtrWeapDisplay::onRender,
  ESBasePlugin::consoleCallback)
- Locals in another order give stack-offset-only diffs -> `ssm try --permute` over the declarations
  before anything else; a long function a few instructions short at its first statements -> permute
  the opening declarations (a declaration is scheduled with the register loads).
  (SimCameraSpline::onTransformQuery, onCameraQuery, buildHostScreenControls)
- Two variables whose slots overlap live in different scopes; one slot used from two arms is one
  variable declared at function level. (Flyer::updateGroundNavigationState: `Point2F toTarget`,
  `float throttle`)

## Frame too big or too small

- `add esp,-N` off by 4 or 8 with every later slot shifted -> a temporary of an inline call, or an
  unused local (`SimManager *mgr = getManager();` never used; `UInt8 *const rec` copy): delete it.
  (Vehicle::spawnIntoWorld, Vehicle::unpackVehicleState)
- Frame 8 too big with every local the same -> an initialiser the original lacks: `T *p = 0; p =
  f();` is `T *p = f();` (a dead zero store and its slot). (unpackUpdate)
- Frame differs only above the last-declared array, or by 0x80 / 268 with every aggregate shifted
  from one arm on -> an array of the wrong length: `char fileName[0x100]` was 0x80; `name[256]` was
  `[64]`, `version[64]` was `[12]`; `buf[100]` for `buf[128]` left "28 unreferenced bytes". The gap
  to the next object in the original gives the size. (dataDump, createServer, showVersion arms)
- A frame exactly 100 bytes off, in slots nothing reads, near a `BitSet16` or by-value class
  temporary -> the build flags, not the source: the image was built with `-v -vi`, now in `ssm.json`
  (each inline-expansion temp gets a 100-byte area). A file carrying `#pragma option -v -vi` or
  `-vi-` predates that and the pragma can go. (simVolumetric; an earlier fix with 25 unused floats
  in drawCube was a stand-in)
- A frame short by 4 with a register where the original has a slot: often a never-read local of the
  original (see Dead slots), or the wrong integer type (`UInt32 blobLen` keeps it in memory, `int`
  does not).

## Where each local goes

- Scalars take the lowest slots, aggregates the ones above, each in declaration order; inner-block
  locals come after the function's. Aggregates: `Point3F point, base;` when point's slot is below
  base's, even if base is computed first. (Vehicle::triggerAreaEffect, ssSSUpdateWeaponFiring)
  Not the whole rule: in GuiButton::drawWrappedText the 8-byte `Point2I` locals and temporaries
  sit *above* the scalars and only the large aggregates (a `char[256]`, the vectors) below: map
  the original's frame before trusting the order. The layout-blind score does not show two
  aggregates in each other's slots; the exact score does.
- `char` arrays of up to 10 bytes are allotted with the scalars, in declaration order; 11 bytes and
  more (12, 16) go with the aggregates. A `char buf[12]` the original keeps just under the block's
  scalars is `buf[9]` or `buf[10]` (an `itoa`/`sprintf "%d"` target); `char idText[16]` at the top
  was `char idText[8]` inside `if( scan )`. Try 8, 9, 10 and read the frame and the buffer's `lea`.
  (Vehicle::unpackVehicleState 4 KB, Flyer::updateGroundNavigationState, GuiCompList::drawCell)
- An initialised array declared unsized (`T table[] = {..}`) sits above the float declared beside
  it; with its size it sits below. (ssWritePreferenceGuarded)
- Two slots `[esp]` and `[esp+4]` reversed for locals passed by address -> declare the one at the
  lower slot first. A float just below an int (`heading` at 0xa0, its raw int at 0xa4) -> `float
  heading; Int32 hq = bs->readInt( 16 ); heading = ...;`. (Herc::animApplySelectedSequence,
  Vehicle::unpackVehicleState)
- Loop-body locals the original allocates before the `for`'s counter are declared before the
  `for`; a byte flag that sits above the record pointer it comes from is declared before it.
  (HudMtrWeapDisplay::onRender)
- A `bool` declared at its first assignment (`bool success = f();`) sits below the aggregates
  declared before it; declared at the top (`= FALSE`) it does not. A never-spilled float the
  original declares last must be declared at its first use or the slots shift by 4. Locals of an
  inspect read declared after `Parent::inspectRead` and after the first read give the temp order.
  (GFXSoftwareDevice::setResolution, ssSSEvaluateAiSubNetwork, GuiFancyList::inspectRead)
- A reference bound before two calls but used only after them (`lea edi,[ebp+0x10]` after the
  second `m_mul`) -> declare it after the calls. (Tank::processCollisionImpacts)
- A `Point3F` copy through `lea eax,[x]; mov edx,[eax]` that should take the lowest aggregate slot
  -> copy-construct it where used (`Point3F v = field; v.neg();`) and declare the later aggregates in
  their `case` blocks. (Herc/Tank::respondToImpact)
- Three float scalars at `[esp]`/`[esp+4]`/`[esp+8]` are three floats, not a `Point3F`.
  (Flyer::pickPatrolDestination)
- A 4-byte slot after every scalar and before the arrays, shared by two arms that walk a char
  buffer -> the compiler's walking pointer: index the buffer (`name[ i ]`), no `p`.
  (ESBasePlugin::consoleCallback record, createServer)
- an itoa buffer 16 bytes in ours at the frame's top, the original's char slot among the scalars (lea [esp+0x68] then a byte temp at +0x70) -> char buf[8]; the same function with two itoa buffers needed both at 8 (+72 exact). frames.md already says it; found by mapping the slots. (ssAreaRunPartDestructionWalk)

## Inline parameters and temporaries

- A value in a slot above the variable it feeds, or a local in a slot above the local of the inline
  that computes it -> a by-value parameter of an inline the value is passed to (the parameter slot is
  allocated after its argument expands): `yawVelocity = clamp( steerTowardDesiredHeading(),
  steeringRateCap() );`, not `float cap = steeringRateCap();`. (Tank::integrateSteeringAndHeading)
- An inline's locals take slots in order of first use; a function's in declaration order. If the
  original's order is not first-use order, there was no inline: write the code out in each
  function. (Flyer::buildGroundAlignedMatrix, computeGroundOrientation)
- An inline constructor's by-value parameters take slots in declaration order: a swapped pair at a
  `new T( a, b )` means the constructor is declared the other way round (`PreLoadEvent( Int32
  senderManagerId, const char *name )`). (PlayerManager::processEvent)
- Borland fastcall stack arguments are pushed left to right: arguments at the wrong ebp offsets in a
  drawing member are in the wrong declaration order (reverse Ghidra's). (HudMtrRadar::drawRotatedTriangle)
- A slot holding an inline's index copy or iterator temporary is reproduced by the inline, never by
  a local.

## Dead slots

- Stack slots nothing refers to -> locals declared with initialisers that are never read (`float x1
  = offset.x, ...`): Borland drops the store and keeps the slot (a constant initialiser also enters
  the constant pool, `data.md`). An earlier entry said unused locals get no slot; wrong.
  (HudMtrRadar::renderPercentBar, buildPipCornerTable)
- Ruling: a never-read local is accepted only where the original's frame has the dead slots and a
  twin shows what they were: `Herc::advanceMovementForElapsedTime`'s four slots are the Flyer twin's
  `{ const float v = aimAngles.x; const float lim = aimLimits.x; }` after each clamp. A local the
  original stores and never reads is kept with a comment (ESBeamRenderImage::render `materialType`); a
  call result kept as a statement with a slot is `SimObject *unused = manager->findObject( x );`.
- A dead 8-byte gap in the original's frame (`--frame`: "the original has an 8-byte home between X and
  Y", and no instruction of the original touches those bytes) -> it can be an unused `Point2I` or
  `RectI`/two-int struct local: a never-used local aggregate still gets its home, with no code; a
  never-used scalar (`Int32 dead;`) gets none. Measured 2026-12-02 (probes compiled with `ssm alloc
  --frame --sub`: `Point2I dead;` and `struct { Int32 x, y; } dead;` 8 bytes at [ebp-0x8], `Int32
  dead;` nothing; the code identical). (SPMainDelegate::onNewContentControl's 8 bytes before `human`
  are a candidate for it)
- A scalar the original reloads from its own home at each use (`mov [ebp-4],eax; fild [ebp-4]`, the
  stat-cap family's `Int32`) -> the variable's ADDRESS is taken in the original; a one-member struct
  does not give it: a struct member is homed, but within a statement bcc32 copy-propagates the stored
  value in a register and the `fild` reads an expression temporary (`mov [n],ebx; mov [t],ebx; fild
  [t]`). Measured 2026-12-02: `ProbeOneInt n; n.v = ( x + 0.05f ) * 10.0f; have = n.v * 0.1L;` gives
  the copy; `Int32 n; (void) &n;` the same code with `fild [n]`. Ruled out as the address-taker for the
  stat-cap family: a rounding inline with an out-parameter (`ssStatTenths( x, &n )`, pointer or
  reference): 53/86 at 272 bytes; the inline's parameter is copied and n is not reloaded.
  (ssVehicleStatsFitCaps, reference/BCC32-ALLOCATOR.md "What makes a variable a memory variable")
- **Before keeping a never-read local, find out what the original's slot holds.** Of ten stand-ins
  an Opus review found a natural form for most: an array too small, the wrong integer type, a
  hand-expanded call where the inline is used elsewhere in the function (`Sfx::Manager::Play`,
  Vehicle::unpackUpdate 5.7 KB), an inline's index copy. One of ten was really empty.

- a pointer copied into one extra stack slot before an inline that takes it by reference (ours: [S1]
  -> [S2] then fld [reg]; original: [S1] only) -> a named `const T &x = ...` local passed to the
  inline (m_dist, m_dot): pass the expression to the inline directly; the inline's reference
  parameter is the slot. Also `mov eax,edx; add eax,0xbc` for a Point3F field read through a pointer
  -> the file's by-reference inline (ssAiFlat( owner->transform.p )), not a named reference.
  (ssAiComputeThrottle 305 -> MATCH)

- A frame with 24 untouched bytes above the first float local in a HUD gauge
  (HudMtrShields::renderPercentGauge, HudMtrRadar::renderPercentBar): six dead floats initialised
  from the position (x1..y3), and `Point2I at = position;` not the two-int ctor; both together
  MATCH.

- An inline by-value parameter temp in a slot ABOVE a local initialised array where ours has it
  below -> declare the array unsized, char *names[] = {..}. DustManager::onAdd; frames.md's unsized-
  array line, the other way round

- two same-kind locals in adjacent frame slots ([esp], [esp+4]) that the original also caches in a
  register for their first uses (mov edi,eax ; mov [esp],edi) are one struct local (Point2I value;
  value.x / value.y), not two scalars; SSPositionRecord::unpack 0x00495600.

- two Point2I locals (position, extent) whose slots sit together below every inline temporary and do
  not move with declaration order -> one RectI whose upperL/lowerR hold them (`RectI body;
  body.upperL.x = 5; ... drawBitmap2d( bmp, &body.upperL, &body.lowerR )`).
  (GuiPreviewWin::onRender)

- bcc32 keeps a member's address (lea into a register or a dead stack slot) when the member-
  constructor phase (an empty inline ctor like Point3F()) and the body both take it; a member the
  original zeroes through a fresh lea each time has no constructor (SimCameraOrbit ctor, measured
  with a ctor-less test type).

- a member Point3F the constructor body zeroes through a reference leaves its address hoisted out of
  the member-constructor phase (a dead lea, a callee-saved register); the original lacking it means
  the member type has no constructor: a plain { float x, y, z; } (SimCameraOrbit orbit/rates, 1116
  -> 1092 bytes)

- a dead 12-byte aggregate slot just below the scalars and above the first Point3F local, that no
  inline or temporary reproduces, can be a plain unused `Point3F temp;` declared before it: Tribes
  Flier::dynamics has exactly that line. Offsets past -0x80 take 4-byte displacements, so the
  missing slot also made the function 60 bytes short. (Flyer::applyMovementForces 0x0043db60, 271 ->
  374, 1240 -> 1300 bytes)

- two dwords of the frame swapped ([esp] and [esp+8]) with every instruction else equal, and the
  original zeroes a pointer local before it loads anything -> C-style declarations at the top in
  frame order, initialisers later: `float radius; TSRenderContext *context; TS::SceneLighting
  *lights; TS::Light *firstLight = 0; context = query->renderContext; ...`; a float used twice in a
  row (detail level, then the squared cull distance) in ONE slot is one variable reassigned (`radius
  = ssFxSmokeDustDetail; if( radius >= 0.3f ) { radius *= 1500.0f; radius *= radius;`). Also: `if(
  blocks[ i ] ) e = blocks[ i ]->head` against `PoolBlock *block = blocks[ i ]; if( block )` moved
  the context into EBP and the walking pointer to a slot (+24 layout).
  (DustManager::collectNearbyFxImages 0x0045d330, 98/175 -> MATCH)
- frames/scratch: a matrix homed ABOVE the EulerF it is built from (the 40-byte RMat3F at the lower offset, the 12-byte angles after it), `lea edx,[member]` before `lea eax,[matrix]` for the m_mul after, and the next load restarting at EAX -> a NAMED matrix declared first and the angles a TEMPORARY whose makeMatrix is called directly: `RMat3F spin; EulerF( 0.0f, 0.0f, t ).makeMatrix( &spin ); m_mul( spin, groundAlignment, &placement );`. The temporary as `this` is requested before `&spin` (EAX, then EDX: the round is left {ECX}), where a named EulerF, `spin.set( EulerF( .. ) )`, `RMat3F spin( EulerF( .. ) )` and `RMat3F spin = RMat3F( EulerF( .. ) )` all request EDX first (253, the manager one register along), and `m_mul( RMat3F( angles ), .. )` gives the round but the other frame and lea order. ESNavMarker::onSimRenderQueryImage 252/258 -> MATCH; the same idiom is matched in ssFlyerMovement.cpp and ssShippedProjectile.cpp.  [2026-12-08 16:33]
- frames: a lookup result homed AFTER the inline`s own records (PlayerManager::get`s parameter and findObject temporary first, then the cast result, stored and reloaded once; a `Vector &reps` record BEFORE them) where a named `PlayerManager *pm = get( manager );` used once homes pm first -> there is no pm: the result is the `this` or by-value parameter of a SECOND inline, whose record is made after the argument is parsed: `PlayerManager::get( manager )->getNumPlayers()`, `Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();` (a one-line member accessor returning the vector by reference), `SimMessageEvent::post( PlayerManager::get( manager ), 0xa );` (simEv.h, for new + message + postCurrentEvent by hand). The member written directly (`get( m )->playerReps`) makes no record: the frame is 4 smaller. ESBasePlugin::consoleCallback 12719/12765 -> MATCH (49000 B, nine passes; seven arms).  [2026-12-08 18:01]
