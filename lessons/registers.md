# Registers

Headings: The budget · Locals that should not exist · Locals that should · One variable or two ·
Loop counters and walking pointers · Reloads and compare order · Probe hits · The allocator, from
Borland C++ 2.0's source and tests on 5.02 · Scratch registers: the round · One instruction out of place: emission
or the scheduler · Live ranges and the colouring · Not acceptable

Stack slots and frame size are in `frames.md`; `bool`/`UInt8` and other type causes in `types.md`.

## The budget

- "Only register allocation is left" was wrong for 5 of 8 functions given a second pass, and Opus
  matched about 60 functions Sonnet had left that way, each from a source shape. Treat it as a
  hypothesis: run a grid or `--permute` over the statements that differ, and `--probe`, first.
- Same instructions, a spill or a register you cannot place in a large function -> the
  register cap: Borland gives ebx/esi/edi to about the 30 heaviest candidates of the whole
  function (28 to 31, growing slowly with the candidate count), ranked by weight (uses times loop depth), ties to the
  earlier in source. In a big switch a temp spilled in one arm and kept in a register in another are
  one cut-off: deleting any heavy arm, or adding a loop anywhere, can flip it, so arm-local forms
  cannot fix it. (ESBasePlugin::consoleCallback, HercPlugin::consoleCallback: parked)
- What moves weights: use counts, loop depth, and splitting `if( a && b )` into nested `if`s. What is
  inert: braces, `for` against `while`, iterator-class forms. (`continue` against an if-block is not
  inert: `if( s ) for( ; *s; s++ ) ..` for `if( !s ) continue;` swapped two registers at equal mention
  counts in WaitRoomDelegate::load.)
  (ESBasePlugin::consoleCallback deletion sweep; an earlier line called nested ifs inert: wrong)
- The first arm of a repeated pattern gets the register and later identical arms a slot; deleting
  the first moves the register to the second. Look for what keeps the register from the first arm in
  the original, not for a rewrite of the arm. (ESBasePlugin::consoleCallback `damage`/`damageDetail`)
- Register names wrong from one `case` arm onward -> fix the earliest differing arm in source
  order; allocation carries across statements. (ESBasePlugin::consoleCallback: one arm fixed four)
- To find a function-wide cause: in an `ssm try --with` copy delete one arm or block at a time
  (body -> `break;`) and list which arms still differ; only those whose deletion flips the symptom
  hold the cause (4 of 163 arms). Recheck an `OPEN:` claim that "a local in this arm fixes it" with
  `--arms`. (ESBasePlugin::consoleCallback)
- Same instructions, two registers swapped throughout -> count the pointer locals. Too many and the
  late ones go to the stack; one pointer reused per type, or one more short-lived local, moves them.
  A third variable can hold one of the two registers: ask whether the original keeps that short-lived
  pointer in memory. (DebriefDelegate::onNewContentControl; Tank::processCollisionImpacts, diagnosed)
- Every call in the function loads its second argument (or a field) before its first (the object,
  `manager`, `Console`) -> a `volatile` local somewhere in the function: one `volatile` flips every
  call, so no form at the call fixes it. Remove it and get the spill another way; rule `no-volatile`.
  (PlayerManager::processEvent 1727 -> 1753, all 15 sites at once; GuiCompList::setSelected)
- Fixing one of two small differences moves the frame and fixing the other moves it back, or two
  edits each look worse alone -> try them together in one grid (`--alt ... --alt ...`).
  (StaticShape::unpackUpdate, Vehicle::applyAreaDamageAndImpulse)
- One wrong form (a raw call for an inline, an unused local, a bit-pattern float store) can shift
  registers hundreds of instructions away: fix every known shape difference before reading register
  hunks. (Vehicle::explode, Vehicle::unpackVehicleState)

## Locals that should not exist

- A local used once in the very next expression (`UInt32 r = random.getInt();`, `Int32 key = f();
  if( key == x )`, `const Int32 code = slot->code`) -> read it inline; the original keeps it in a
  scratch register and the local shifts registers statements later. (Vehicle::pickBestTarget,
  Vehicle::applyAreaDamageAndImpulse, stripDisallowedLoadout, ssPackPosition)
- A predicate stored in a `bool` local then tested -> call it inside the `if`: `if( ssTeamsHostile(
  a, b ) )`. A named bool kept in ebx where ours has the value only in eax -> no local, the member
  read back is the copy: `button->m_state = Console->getBoolVariable( .. ); Console->setBoolVariable(
  .., button->m_state );`. Not always: a named bool for a following `if( animates )` is in the
  original (`xor eax,eax / mov eax,1 / test al,al`). (Vehicle::setTrackedTarget,
  OptionsDelegate::loadGameplayOptionCheckboxes, Herc::advanceAimingObjectTick)
- A call result copied into a callee-saved register only to be stored and used once (`mov edi,eax;
  mov [ebx+off],edi; ...; mov eax,edi; call`) -> assign the member or `*out` and use it through
  itself: `thread_ = create(); thread_->f();`, `*outLen = f(); if( *outLen != 0 )`,
  `m_text[ i ] = new X; m_text[ i ]->f = ..; addObject( m_text[ i ] )`. A named local leaves it in a
  scratch register. (Tank::createAnimationThreads, ssSerializePersistentToMemory, WaitRoomDelegate::load,
  SSTimerSet::ssEnsureSubSet)
- A cached pointer local to a cast field (`SSAiTaskOwner *task = taskController`, `TankDefinition
  *definition = (TankDefinition *) vehicleDefinition`, `SimObject *obj = (SimObject *) p`) where the
  original re-reads the field (`mov edx,[esi+0x2f4]` first, scratch registers rotated) -> no local:
  write the cast at each use; it frees a callee-saved register, often for a bool that was spilling.
  (Tank::maybeUpdateLocomotionAnimation, Tank::updateGroundLocomotionState, ssAiClassifyTargetVisibility)
- A scratch register for a store base differs right after an FPU ternary -> an earlier pointer
  local (`TS::Camera *camera = renderContext->getCamera()`) holds eax: write the call at each use, as
  the matched twin does. (Tank::buildQueryRenderImage, Herc::buildRenderImage)
- A pointer local read once as an argument (`const T *sink = (T *) rec->typeRow; f( ..,
  sink->rate )`) loads before the pushes; the original loads between them -> put the expression in
  the argument. (ssSSSetEnabledStateA/B)
- A local for a `Vector` element the original re-derives at each use (an index copy then `lea*8` /
  `shl eax,2; mov ebp,[edx+0xc]; add ebp,eax` before each call) -> write `(*list)[ i ].object` or
  `objects[ i ].fNodeIndex` at each use. A named `SimCollisionInfo &c = list[ i ]` changes the
  loop's register. (ssShapeNodeFirstMaterialIndex, Tank::processCollisionImpacts,
  Tank::resolveContactsAgainstSurfaces)
- A table read through a member pointer for a null test and again for the index, both from one
  register -> no table local: `if( !def->table ) return 0; v = ( *def->table )[ k ];`.
  (Vehicle::findRegionNode)
- A named `const Int32 &chosen = flMax( a, 2 );` adds a slot and a pointer store -> index with the
  call: `t[ flMax( a, 2 ) ]`; likewise `list[ rand() % list.size() ]`. (TSControl::setupCamera)
- A `BitSet32` local copied (`mov [ebp-N],reg; mov reg,[ebp-N]`) where the original tests straight
  from eax -> call `.test()` on the member. (ssAiPlanApproachWithLineOfSight)
- A parameter the original stores to its home slot at entry and re-reads at every use (`push ecx;
  mov [esp],dl` before `mov ebx,eax`) -> the parameter itself, no copy: Borland leaves a bool
  parameter in memory by itself. A new local for a derived value where the original reuses the
  parameter's slot -> reuse the parameter (`normalSpeed = -normalSpeed - threshold`).
  (Vehicle::setEffectFlagAndPlay, Flyer::postCollisionAreaEffect)
- A variable read many times in one stretch takes a callee-saved register from `this`; copying it
  to a short-lived local gives the register back. (renderAiDebugOverlay)
- `movsx` once into a callee-saved register -> the narrow field is read again each time, not copied
  to an `Int32` local (the copy goes to a scratch register). (Navigation::findPath)
- A repeated expression (`(Int32) value`, `this->manager`, `q.shapeInstance->getShape()`) where we
  load once -> the original repeats it; no local. (SimCameraOrbit::setTarget)
- `mov reg,reg; add reg,K` where we emit `lea` -> the field is read through an expression already
  loaded (`task->profile.owner->transform`), not through a named local. (ssAiManeuver)
- `mov eax,edx; add eax,0x194` with the object kept in edx for the next statement -> declare the
  point in its block with copy-initialisation, `Point3F velocity = obj->getLinearVelocity();`, no
  pointer local. (Tank/Herc::updateEyeTransform, Flyer::activateOrbitCamera)
- The bitmap-array pointer in esi before the focus test (`lea [this+0x6c]` first), ours the other
  way round -> no `GFXBitmapArray &frames = *m_array;` local: `m_array->getBitmap( focus ? .. : .. )`
  with the choice as one `?:` in the argument. (GuiButton::drawCheckBoxBitmap, drawMultiBitmapPanel)

## Locals that should

- `lea eax,[x]; mov [esp+N],eax` -> a named pointer local the compiler left in memory.
  (ssHandleInGameCommand: 697 -> 974 instructions from one local)
- `mov edx,[eax+0x24]; mov [esp+N],edx; mov ecx,[esp+N]` in a function whose callee-saved registers
  are all taken -> named locals for the intermediate pointers (`SSWeaponSlot *slot = ..;
  const SSHardPointDefinition *definition = slot->mount.descriptor;`). A pointer stored to a slot and
  reloaded at once inside an `&&` chain -> a named local in a nested block. (GuiVehCustController::onMessage,
  Vehicle::aiEvaluateStateNetwork)
- An argument stored to a slot and reloaded just before its push at a `GFXSurface` inline call
  (`mov [ebp-x],edi; mov edx,[ebp-x]; push edx`) -> another argument of that call is a named local:
  `GFXFont *font = m_state ? hFontHL : hFont;`. (GuiYNButton::drawYesHalf)
- `mov eax,[m]; mov ecx,eax; mov ebp,eax` at a call -> the local is assigned from the member and the
  call reads the member again: `T *t = v->target; ... f( v, v->target )`. (ssSSUpdateWeaponFiring)
- A field of an inline result kept in eax across two `set()` temporaries with no stack store
  (`mov eax,[eax+0x10]`) -> a named `Int32 w = ...->width;` used by both. (GuiPreviewWin::onRender)
- A value the original loads once for a compare and two stores -> a named local (`Int32 tag =
  e->secondLabelTag;`); a value loaded before the pushes of `writeSimTagPairList` -> `Int32
  displayMode = m_displayMode;` first. (Vehicle::inspectWrite, GuiButton::inspectWrite)
- A list address kept in eax and only the index copied, where ours spills both -> a named reference
  first: `TS::Material &skin = list.getMaterial( i );`. An inner loop recomputing `hits[ h ]` (`lea
  ebx,[eax+eax*8]`) where the original holds one pointer -> a reference to the member the loop uses
  (`CollisionSurfaceList &surfaces = hits[ h ].surfaces;`), not to the element. A float stored and
  reloaded before `fcomp` -> a named `const float` for the `m_dot` result. (ESShapeInstance::loadSkinMaterials,
  SimCameraFly::integrate)
- `DNet::VC *vc = rec->getVC();` as a named local put it in esi as shipped. A local the original
  lacks can still be right in one arm (`argv[1]` read into a local in two of three arms).
  (Vehicle::computeAimSolutionInLocalSpace)
- Argument and temp registers rotating in one arm (edx,edx against eax,edx) -> the object is a named
  local declared before its `if` (`SimObject *obj = ...; if( obj )`), not an if-declaration.
  (MissionPlugin::consoleCallback)
- `T *p = arr[ j ] = new T(..)` for `mov esi,eax; mov [arr+j*4],eax` after a new-expression.
  (Vehicle::explode)
- `mov [slot],imm` just before a float subtract -> a local initialised by the literal, not a
  constant: `float t = 20.0f; x -= t;`. (Tank::processCollisionImpacts)
- `mov eax,[ebx+0x44]; mov [esp+N],eax; mov edx,id; mov eax,[esp+N]` before `findObject` -> a
  block-scoped `SimManager *manager = getManager();` in each block that looks up. (GuiChatRecieve::load)
- a killer/target object the original keeps in eax and spills to a frame slot only around one call, ours in a callee-saved register via an inline's parameter -> write the inline out and give the arm that calls out its own typed local (Vehicle *killerVehicle = (Vehicle *) killer;): that local is the memory slot, the SimObject * stays scratch. (ssAreaRunPartDestructionWalk 827 -> 854)

## One variable or two

- One pointer reused for two roles gets another register than two named locals: split it
  (`Weapon *peer` for the second loop). The reverse: two event pointers made by `new` in a loop and
  after it, the original's in one register with no slot -> one `PreLoadEvent *out;` / `ChatEvent
  *event;` declared before the loop and assigned in both places. (Turret::evaluatePartAiContribution,
  PlayerManager::processEvent 1506 -> 1727, ChatDispatcher::splitLongChatMessage)
- Two locals sharing one stack slot in the original -> one variable written twice (`float loss =
  ..; loss = 1.0f - max( loss, zero );`); two bitmap locals sharing a slot are one variable
  reassigned; an output both `m_mul`s write -> one variable. (Tank::selectTurnRateBandForAngle,
  GuiPreviewWin::onRender, Flyer::resolveCollisionSurface)

## Loop counters and walking pointers

- One loop counter in one register across consecutive loops (`xor ebx,ebx` twice) -> one `Int32 i;`
  at the top, `for( i = 0; ...)` in each; a counter in different slots per pass -> `for( Int32 i
  ...)` per loop. Either can be the original. Likewise an iterator declared once at the top (`iterator
  i;` after the flag) against one per loop. (rebuildMaterialListForShape, PlayerManager::processEvent
  squad mates, recomputeMapItemScreenPositions, Tank::processCollisionImpacts, GuiActiveArray::onKeyDown)
- Walking pointer and loop counter in each other's registers, or a `mov [esp+K],ecx` copy of `*ptr`
  below our declared walking pointers -> index the array (`candidates[ i ]`, `gTable[ i ]`) and let
  the compiler make the walking pointer; a hand-written `++p` outranks the counter.
  (HudMapView::chooseMapIconAnchorAvoidingOverlap, Vehicle::inspectRead, ssTriggerCommand)
- A pointer local to a static array (`char *name = s_array;`) takes a callee-saved register and
  pushes other locals to the stack. (StaticShape::spawnExplosion)
- Two or three consecutive loops over arrays whose walking pointers (the compiler's: `add r,4` after `inc i`) sit in
  each other's registers, a later loop's pointer in the register of an EARLIER loop's (`alloc --ranges` shows one
  `@tempN` live in two loops' lines): bcc32 makes a new pointer record only while the function's table holds fewer
  than 32 entries; from the 32nd on a loop TAKES the newest pointer of the nearest earlier sibling loop (0x40d424;
  reference/BCC32-ALLOCATOR.md, "Recycling").  So the pairing follows (a) which loop first asks at 32 entries or more,
  (b) the order each loop meets its arrays (`a < b`: a first; `a -= b`, `a = b`: b first), not their weights.  Trace it
  with `python3 reference/alloc/probes-2026-12-02/lsr.py FILE 0xVA [--text ALT.cpp]` (each request: the count, made or
  taken); `--force N` (a locator) opens the gate from N entries and scores, to prove which loop must recycle.  To move
  the gate: an entry more or fewer before the loop (its own `for( Int32 i ..)` counter per loop is one more each, a
  named value in a loop body is one more made first, a shared counter one fewer); to change who pairs with whom: the
  operand order of the loop's first statement.  (loadVehicleDefWithInventory 0x005426f0: on pass 13's body,
  `counted.X[ i ] > stash->X[ i ]`, a `for( Int32 i ..)` per quota loop and the weapon loop's value as `Int32 have;` ..
  `if( ( have = counted.m_weaponQuota[ i ] ) > stash->m_weaponQuota[ i ] ) stash->m_weaponQuota[ i ] = have;` -> MATCH;
  a named value read in the compare (`Int32 have = ..; if( have > ..)`) weighs one use more than the loop's counter and
  swaps their registers: the assignment inside the compare is the same entry one use lighter)
- `this` and a loop iterator in each other's registers over the whole function (ours: this in ebx; original: this in esi, iterators in ebx) -> one iterator variable declared before the first of two loops and reused by the second: the summed weight outranks `this`. Same for a node pointer reused by three linking loops (edi/esi swap). (Vehicle::buildScopeAndCameraInfo 673 -> 734, Vehicle::buildDamageRegionNodeTables 296 -> 340)

## Reloads and compare order

- The original reloads a member (`mov ecx,[ebx+0x44]`) for a compare and again for the next use,
  where we keep it in esi -> swap the operands of that comparison (`getManager() !=
  SimGame::get()->getManager( SimGame::SERVER )` against the reverse). Per site: use `ssm try --each`;
  rules `manager-compare-swap`, `manager-compare-swap-back`. (Vehicle::onAdd, Herc::loadControlActionMap,
  Vehicle::setEffectFlagAndPlay)
- `[this+0x44]` read afresh at each use -> write `getManager()` at every use; the plain member
  `manager` is CSE'd into esi. (Herc, Tank, Flyer ::loadControlActionMap)
- A member read back straight after it is stored leaves a register copy. A test of a parameter just
  stored (`consoleEnabled = enable; if( enable )`) -> the original tests the member: `if(
  consoleEnabled )`; a setter passes the stored member, not the parameter, to its first callee.
  (ActionCoordinator::setConsoleEnabled, GuiScoreBoardController::setListStyle)
- `1 << i` written twice is computed once; a named `bit` local changes the registers.

## Probe hits

`(void) x;` making a function match means the original mentions `x` once more, in a way that emits
no code. It is a symptom, not a fix. `ssm try --probe` places it at the end and after the variable's
first and last mention; place it by hand inside a loop or branch too. Rulings: a `(void) x;` does not
stay in a function that still does not match; where kept, it carries a comment naming which of (a)
to (d) below were ruled out, and is listed in the report.

- (a) A probe hit on `this` or a variable tested in a combined condition -> `if( a && b )` against
  nested `if( a ) { if( b ) ... }`; try the last `&&` of the function first. A missing `break;` after
  the last `case` does the same. (Vehicle::lookupVehicleScript, StaticInterior::lookupScriptFunction,
  shapeCopyBaseWildcardTextureName, isVehicleDefAvailable; VehDepotDelegate::onDialogPop: `message`)
- (b) A probe hit on `self`, `vehicle`, a task or another object passed first to a free function ->
  make the function a member of that class; `this` outranks a parameter (`structure.md`).
  (ssAcknowledgeOrderWithChatter, Vehicle::aiDistanceToObject, SSAiTaskOwner::shouldAbortAttackRun)
- (c) A probe hit on a cached manager or a local copy (`SimManager *mgr = manager;`) -> the engine
  inline `Sfx::Manager::find( manager )`, `PlayerManager::get( manager )`. (populateSoundSystemList)
- (d) It works only after a call -> the original keeps `x` alive past that call (live range, not
  weight); move the mention before and after each call. (HudMtrWeapDisplay::onAdd)
- A probe hit on members of `this` (`(void) manager;` and the like) -> one more mention of `this`:
  look for a post-increment folded into a declaration, `Int32 previous = scoreboardVersion++;` ->
  `Int32 previous = scoreboardVersion; scoreboardVersion++;`. (PlayerManager::updateScoreBoard)
- A probe hit from a compound statement: `return y += e;` against `y += e; return y;`. Split
  compound assignments and returns first.
- A probe hit on a variable tested in two consecutive `if( .. ) continue;` -> join them with `||`;
  on a pointer in an if-arm that ends in `continue;` followed by another `if( c ) continue;` ->
  `if( p->solved ) { ...; n++; } else if( c ) { tail }` (`control-flow.md`). (Vehicle::inspectWrite,
  ssSSUpdatePartCentroid)
- A probe hit on a local that only feeds a cast or inline (`void *found = findObject( .. ); rec =
  dynamic_cast<T *>( found );`) -> no local: `dynamic_cast<T *>( getManager()->findObject( id ) )`.
  (Vehicle::computeAimSolutionInLocalSpace)
- A probe hit hidden behind a `void *` member -> give it its real type first. (Vehicle::applyAreaEffect)
- A mention at the deepest loop depth raises weight (`(void) remove;` inside the inner loop moved
  a bool into ebx and fixed an arm 1,000 bytes later; at function depth it did nothing). Diagnostic
  only. (HercPlugin::consoleCallback)
- Mid-function `(void) this;` changed nothing in 12 places in one function; never write it.
  Asserts are compiled out (`AssertFatal` expands to `{}`, its strings are absent from the image), so
  an assert never explains a hit; neither do compiler flags. A hit does not help where the original
  keeps the variable in a *scratch* register: that needs fewer mentions, not more.
  (Vehicle::buildScopeAndCameraInfo, PlayerManager::sendScoreboardColumns)
- Write the mention as `(void) x;` (the tree's form; Dynamix's own is a bare `x;`, `argc;`, the same
  bytes), not as an invented local copy (`SimContainer *hitBox = box;`).

## The allocator, from Borland C++ 2.0's source and tests on 5.02

- A global object above the cut (`alloc --table`: `counting  gObj  17.01  5.51  -`): its count is one use per
  member load or store at a member offset -128..127 and per address constant, at the block weight, priority
  `count / 2 - 3` whatever its declaration; a member past offset 0x7f counts nothing, a whole-struct copy into a
  member is one use, `volatile` changes nothing. So the only levers are fewer mentions or halved ones; if the
  original's stores are all there, look for the entry the original lacks instead (`alloc --rewrite -cN` on each
  `-` entry above the cut). reference/BCC32-ALLOCATOR.md, "Every site that counts a global".

**Superseded where they differ by the compiler itself** (`reference/BCC32-ALLOCATOR.md`, read out of bcc32.exe 5.02
under a debugger; `bin/ssm alloc FILE NAME` prints the real table): a use weighs 1 at function level and x4 (not x3)
per loop level, half (+1/256) in the statement an `if` controls (so a mention in `if( c ) x;` in a loop weighs 2,
not 4), but NOT in its `else`: `if( c ) { ..; break; } else { rest }`, `if( c ) { ..; break; } rest` and `if( c ) {
a } else { rest }` all count `rest` at full weight (Damage::repair's `link`: 30.01, where the old model said 15), and
not in a `?:`'s arms or the right side of `&&`/`||` either.  **Except `if( c ) continue;`** (the bare jump, braces
allowed, no else) at the top of a `for` or `do` body: every statement after it to the end of the body is halved, once
(playingAnimationsChanged: `playing` 5.01 after `if( !w ) continue;`, 9 with `if( !w ) continue; else { rest }` or
`if( w ) { rest }` in the right place).  Which early exits halve what follows (measured, `reference/alloc/probes-2026-12-02/
jump1.cpp`..`jump4.cpp`):

  | form | the statements after it |
  |---|---|
  | `if( c ) continue;` in a `for`/`do` body (also inside a plain block there; a second one after it adds nothing) | halved |
  | the same when an if/else, a switch, a do loop or a loop holding its own `break` follows it in the body (not directly followed by `continue;`/`break;`) | full |
  | `if( c ) continue;` in a `while` body; `if( c ) break;` anywhere; `if( c ) return;` anywhere | full |
  | `if( c ) { ..; continue; }`, `if( c ) continue; else { rest }`, `if( c ) { .. } else continue;` | full (the `{..}` arm halved) |

  The cause is one mechanism (0x407854): bcc32 lowers ifs to jumps and folds them back into if nodes only when no label
  lies between the jump and its target; only folded ifs are halved.  So also: a plain `if` (or an if/else's then-arm)
  whose statement holds an if/else or a switch that is not directly followed by `continue;`/`break;`, a loop holding a
  `break`, or a do loop, is not halved at all.  (Measured on the way, not yet in `ssm live`'s model: a `do { } while`
  body counts at the weight around the loop, NOT x4: `jump2.cpp` jB1.)  In each arm of a `switch` with k arms (k one more when
there is no `default`) a mention weighs 1/k (+1/256): moving work from after a switch into its one arm that breaks
lightens what it mentions (populateDisplayModeLists, `casesink`); uses are counted in the optimized code, inline expansions
included; an optimizer temporary's count is doubled; an address-taken variable's is quartered less 3 (it is still a
candidate above 12 uses); ties keep the entry made first (values assigned in a loop, then declaration order: "Large
functions" below); only the 31 heaviest values of a function are
candidates at all; the registers go out EAX, EDX, ECX, EBX, ESI, EDI, EBP, each to the lowest one free.
`ssm live`'s weights table uses this rule since 2026-12-01 (it used 2.0's x3 and no halving before). Measured on ten
matched functions against `ssm alloc`'s table: see the commit that changed it; the text model still cannot see inline
expansions, temporaries and uses the optimizer removed, so where it and `ssm alloc` disagree, `ssm alloc` is right.

**The second build agrees (Starsiege_1004.exe, a later patch of the same game, by every idiom the same compiler).**
Where the studio added code to a function, the unchanged parts recompiled by these rules (the `OPEN (1.004, opus)` lines
above those functions): `Vehicle::updateArtilleryState` gained one case with two named values above its 0.09 tie tier,
and exactly the last two tie-tier entries before the old cut (case 21's two `getType()` reference temporaries) lost their
registers and got homes (case 21's `entry` lost EAX with them), the earlier arms kept theirs (ties go by creation order, the cut takes 31); `ESCSDelegate::simConnect`
gained one statement whose by-value `Int32` home landed after the three byte homes and before `buf`, moving every
aggregate by 4 (scalars before aggregates); `ChatPlugin::consoleCallback` gained a `return "..."` (`mov eax,A`) and the
next block's first scratch register moved from ECX to EDX (the round, across a label).  But 60 of the 66 open functions
compiled instruction for instruction the same there (member offsets and constants aside), so a second build helps only
where a statement next to the open question changed.

Plan a register difference from this instead of running grids. Sources: `<borland-reborn>/bc20/bcc/src/codegen/`
(`VARUSES.C`, `REGVARS.C`; the loop factor is in `src/parser/STMTCPP.C`), a reconstruction of the 1991 16-bit compiler,
and toy functions compiled with this project's flags. "Confirmed" below means measured on 5.02.

**See the allocation instead of inferring it.** `bcc32 -S` with the project's flags (`-v` among them) writes
assembly with a comment at each statement naming what is live in which register, optimizer temporaries included:

    ?live1@480: ; EDX = i, ECX = e, ESI = entry, EAX = key, EBX = @temp7

Run it from a scratch script that reuses `ssm/bcc.py` (`prefix_up( cfg, K )` for a private prefix, `cfg.flags`,
`cfg.include`, `-S` in place of `-c`, `-n<scratch dir>`) on a copy of the file or on a small file of variants that
includes the unit's headers. A variable that is absent from the list is in memory or was propagated away; `@tempN`
are inline parameters and results (low numbers, made while parsing) and the optimizer's common subexpressions and
induction pointers. Statements written inside one macro line get one comment for the lot: write variants out.

**The model of 2.0's source (superseded by the compiler's own rule above; kept for the reasoning).** Each variable gets a score; candidates are taken best first, one at a time, each
taking the lowest free register.
- Use count: every mention (a definition is one) adds the weight of its block: 1 outside loops, times 3 per loop
  level (`LOOP_NEST_FACTOR *= 3` at each `for`/`while`/`do`).
- Score = use count, +2 when the variable's preferred register (a parameter's arrival register) is free, -1 for an
  auto, -2 for a parameter without a preferred register; 0 is no candidate. `register` adds 0x8000.
- `FIND_BEST_REGISTER_VARIABLE` compares with a strict `<`: on a tie the candidate met first wins (variable-table
  order; scopes parent first, then children).
- 2.0 also has an index weight (uses as an address, counted only for BX/SI/DI) and restricts such variables to those
  registers.

**What 5.02 does (-O2, this project's flags).**

| claim | test | result |
|---|---|---|
| the scratch pool is handed out EDX, ECX, EBX, then ESI, EDI (EAX when no parameter holds it) in score order | two loop pointers, an index and an induction pointer, one mention more or less | confirmed |
| a loop mention weighs 3, one outside 1 | `q` with 2 loop + 5 outer mentions beats `p` with 3 loop mentions; with 2 loop + 2 outer it beats a 7; `e` (9) passes `i` (13) with four outer mentions, not with three | wrong: the compiler's table (`ssm alloc`) has 4 per loop level and w/2+1 in a conditional arm; these tests could not tell the two apart |
| a mention that emits no code counts (`x;`, an unused `T *a = v.address();`) | below | confirmed for a named local or parameter and for an unused local's initialiser in the block of the first occurrence (two unused `void **a = v.address();` after `e`'s definition put the base before `e` with no other change in the code; an unused `T *a = v[i];` does too but leaves a `mov reg,i` behind); a bare `v[i];` statement counts nothing, and unused locals in a later block (the arm) did not add to the base |
| tie: first declared/used wins | `p`,`q` equal: whichever is declared first gets the lower register | confirmed |
| tie: parent scope before child scope | `p` at function scope first used second, `q` in the loop body first used first | contradicted: `q` wins (it is assigned in the loop: the loop pass enters it first, "Large functions"); declaring a local at the top instead of in the loop changes nothing |
| index weight, address registers | a pointer used as an address takes ECX as readily as EBX | not in 5.02 |
| an argument copied into an inline's parameter counts for the argument | `v[i]` twice: `i` weighs 13 = 1 + 3 + 3 + 3 + 3 | confirmed that it counts; the compiler's table says `i` 14, the text model under the compiler's rule 15 (1 + 4 + 4 + 4 + 2.00): the optimized code has one use fewer than the text |
| a common subexpression (`@temp`, e.g. the `array` load two `operator[]` expansions share) is a candidate too: 3 per occurrence it replaced in a loop | base with 2 occurrences against `e` with 2 mentions, 3 against 3: `e` first; 3 against 2, 4 against 3: the base first | confirmed; on a tie the named local wins (the temporary is made later) |
| a store through a pointer ends the common subexpression | `v[i] = x; v[0] = x;` reloads `array` | confirmed: occurrences after the store do not add to it |
| an induction pointer the optimizer makes for `p[i]` takes over the index's uses and is ranked with the locals | `t` (2 loop uses, the add) against `i` | confirmed; at equal counts (7 and 7) it came before `i` |

**Parameters hold their arrival register while the locals are placed.** A fastcall parameter that is mentioned
keeps EAX/EDX/ECX as long as its life does not cross a call, and a local that outranks it still does not get that
register. Measured on `registerOrReplaceEntry( key, entry, manager )`, whose body never reads `manager` (ECX), with
the loop `i`, the element `e` (3 mentions) and the shared `array` load of two `operator[]` expansions:

| where `manager` is mentioned | `manager` | `e` | array base |
|---|---|---|---|
| nowhere, or at the function's top | - (ECX free in the loop) | ECX | EBX |
| once at the loop's top, or right after `e`'s definition; twice in the arm | ECX, no spill | EBX | no register: `add ebx,[array]`, reloaded at the store |
| once in the conditional arm that ends in `return` (before or after the store, or as an unused `T *m = manager;`) | evicted: `push ecx; mov [esp],ecx` at entry, never read | EBX | ECX |
| after the call that follows the loop (alone, or together with one in the arm) | memory from the start: the same spill | ECX | EBX |

So `push ecx; mov [esp],ecx` for a parameter that is never read, together with a local that sits one register
later than the weights say and a temporary in the parameter's register, is one mention of the parameter inside the
loop, in a block the temporary also lives in: try the mention in each block before anything else, and without a
second mention elsewhere (earlier passes tried every position, each time on top of a trailing mention, which
decides the outcome by itself). Why the arm evicts and the loop's top does not is not explained by the scores
(both weigh 3); it was measured, not derived. (registerOrReplaceEntry 0x0041a52c, ssMountableTypes.cpp: 24/42 ->
MATCH with `(void) manager;` in the replace arm; the first function where the linked image's layout parted)

**A candidate needs a minimum weight, and the minimum is not one number.** Measured on five functions with
`ssm live` and bare mentions as locators (2026-11-25):

| function | candidate | mentions | where it lives |
|---|---|---|---|
| Flyer::buildQueryRenderImage 0x00439a70 | a `char` between two statements, no call crossed | 2 (def, test) | a slot: stored and reloaded |
| | | 3 (`char t = a \|\| b; t &= !c; if( t \|\| ..`) | AL: `and al,dl; test al,al` (MATCH; Tank's and Herc's twins hold it with 2) |
| ESCSDelegate::simConnect 0x0045f4d0 | a parameter alive over the whole function (about twenty calls) | 3 or 4 | home slot; EBP stays shut, the locals take ESI/EDI |
| | | 5 | ESI, ahead of both locals; EBP opens for the third (MATCH) |
| ssProjectilePointVisibleToLocalView 0x0044d9ac | a parameter crossing one call | 1 | slot |
| | | 2 or 3, all before the second call | EBP opens for it |
| | | 2 or 3, one of them two calls later | slot again |
| Tank::processCollisionImpacts 0x00432a30 | a loop pointer local, def + one use, no call crossed | 2 | slot; 3: register |

- So "one more mention" can be two (simConnect: one changed nothing, any two matched), and a mention that stretches
  a life over more calls can cost the register it would have earned (the projectile function). Uses minus calls
  crossed orders the projectile cases; it does not give simConnect's 5. Treat the count as something to locate by
  experiment: put `x;` in one, then two, of several blocks in one `--combine` grid and read which combinations change.
- The natural form of a third mention of a flag is building it in two statements (`=` then `&=`); it emits the same
  instructions and is the first thing to try when a named `bool`/`char` is stored and reloaded where the original
  tests a register (`and al,dl; test al,al` against `and` + `jne`, or against a store and a reload).
- A local that exists only to hold a cast's operand (`SimObject *raw = find(..); T *p = static_cast<T *>( raw );`)
  can reproduce a neighbour's allocation by being one more candidate: 229 of 239 in simConnect, and wrong. The
  direct cast was the text; the weight was missing on the parameter.
- `EBP` is opened for the fourth callee-saved candidate only if that candidate clears the minimum; a function that
  leaves EBP unpushed where the original pushes it has a candidate one or two mentions short, not a wrong order.
- A dead aggregate (`Point3F offset;`, never read) takes frame space after the function's other aggregates and
  changes no instruction: an untouched 12-byte hole in the original's frame is one (Flyer::buildQueryRenderImage).
- What the model did not explain: StaticShape::playingAnimationsChanged (the original places the shared `1 << i`
  before the named `UInt8 changed` and moves `this` out of EAX for it; no count change reordered them, and an
  inline's argument copy did not weigh there: seven test forms, the same code), and the inline
  `MaterialList::setMaterial` in ESDamage (the original gives its `mat` reference no register; ours gives it EDX
  at the inline's entry and the index a copy).

**A whole-function "register cut-off" in a large function was six missing inlines and struct copies** (Tank::processCollisionImpacts
0x00432a30, 764 instructions, three loops, parked for three passes at 574/653 and 28 bytes short; MATCH 2026-12-01). What the
bare-mention locators had shown (`list;` anywhere at loop depth >= 1 swaps ESI/EDI for the whole function; at function depth it
does nothing) was true and was not a missing mention of `list`: its rival `normal0` (a `Point3F &` in pass 1) weighed too much,
because three statements `n.x = inv * n.x; ..y; ..z` (6 loop mentions) stood where the original has `n *= 1.0f / m_sqrt( lenSq );`
(one mention; the inline's `this` does not count three times here). So:
- A locator hit on X says "X against its rival", not "X": list the callee-saved candidates of the loop, and before looking for
  a mention of X look for hand-written component arithmetic on the rival (`operator*=`, `set`, a struct assignment). The
  locator's hit at *any* loop depth, in a loop the rival does not live in, is the sign that the total is compared, not a place.
- Fix everything else first; locators measured on a body with other differences mislead. Here `ourImage;` looked necessary
  (717 of 764 with it) until the pass-3 forms below were in; after them it made things worse and `reread` alone gave the
  original's length.
- The signs that were readable in the diff without any model: (1) three `mov eax,[..]; mov [..],eax` with the *same* register
  where ours rotates EAX/EDX/ECX: a struct assignment (`bestNormal = worldN;`, `surface0->position = ourWorld;`), not three
  component stores; (2) a call whose pointer argument is loaded before the `lea`s of the others (`mov eax,[slot]; lea; push; lea;
  push; push eax` against `lea; push; lea; push; mov ecx,[slot]; push`) and two locals in the other frame order: the named
  reference and the named copy do not exist, the call is `m_mul( slist[ k ].normal, (RMat3F) slist.tWorld, &worldN );` with a
  by-value cast as the temporary (the reference's slot is then the inline's parameter itself); (3) a value re-read through the
  list after a call (`[esi+0xc]`, index arithmetic again) where ours used a cached pointer: `(*list)[ i ].image->transform`.
- `ssm live` on such a function is worth reading once for the callee-saved registers only (who shares ESI/EDI over the
  function: here `otherImage`, `normal0` and `slist` took turns in ESI and `list` had EDI); the scratch registers follow from
  the forms.

**"X must not be a register candidate" (`ssm alloc --solve`) has five readings; check them in this order**
(reference/BCC32-ALLOCATOR.md, "What makes a variable a memory variable", every writer of the flag traced, 2026-12-01):
1. **The 31-entry cut.** In a function with more than 31 entries in `ssm alloc`'s table, `(void) &x;` on *any* candidate
   (x, or another) drops it below the cut and lets the 32nd entry in; the same object for three different x is the sign.
   Then the original has one value fewer above the cut: look for a named local the original does not have, first two loops'
   own counters as one `Int32 i;` (`sharedcounter`). HudMtrCommand::onRender (0x00529634, 65 entries): "surface must not
   be a register candidate" (351/390) was one counter too many; `Int32 i;` shared by both loops 381/390, and the pilot
   name drawn at `&Point2I( .. )` (a temporary in the call, the studio's idiom, so drawText_p's `in_font` copy comes first)
   MATCH.
2. **The type.** Every struct, class, union or member-pointer local or parameter (type kind 0xe: any size, a 4-byte
   `struct { int v; }` too) is quartered less 3 at the sort, and any member access to a local aggregate, a part of it,
   an array element or a type pun `*(T *) &x` marks it on the spot. `float`/`double` (kind 0xa) and `__int64` (9) are
   counted and ranked but the colouring never gives them an integer register. A class-typed handle or iterator local
   is therefore always in memory; a pointer never is by its type.
3. **A stack parameter used once.** A parameter that arrives on the stack (a fourth argument, after a by-value struct,
   `__cdecl`, a `float`) with at most one counted use is read from its incoming slot and is no candidate (0x418e05);
   two uses (or one in a loop) make it one.
4. **No register left.** EBP is a register only when no parameter arrives on the stack (0x418d6a: the function's
   incoming stack area is 8 bytes); with one, the callee-saved candidates are three (EBX, ESI, EDI), and a fourth that
   crosses a call gets its slot.
5. **An address.** Only `&x`, a reference bound to x (a local reference `T *&r = x;`, an out-of-line function or a
   header inline bcc32 does not expand taking `T *&` / `T * const &`), x in a conditional lvalue, or x in `asm`.
   Not: an expanded inline taking x by reference (whatever its body does with it, empty included), `Base::f( o, x )`
   to an empty inline, a template `unused( const X & )`, `(void) x;`, `x = 0;`, `&x == &y` is an address (both), a
   conditional rvalue `c ? x : y` or `( c ? x : y )->f`, a multiple-inheritance or dynamic_cast, `...` arguments, an
   aggregate initialiser `{ x, .. }`, `delete x`, `setjmp`, `goto`. A reference *parameter* is never marked by binding
   another reference to it, passing it on by reference, or `&p`: those use its value. So for a pointer or reference
   parameter that the original homes at entry and reloads, readings 1, 3 and 4 come before any search for an address.
   Measured on the seven functions the batch named (2026-12-01): only onRender was reading 1; ssProjectilePointVisible
   ToLocalView's `point`, onNewContentControl's `newContent` and ssPostLoadoutActionEvents' `rec` are none of 1 to 4
   and no natural address was found; processEvent's `event` and Damage::repair's `link` are register variables in the
   original (the solve's improvement is a ranking, not memory), ESDamage::destroyEntry's `<temp>` is the setMaterial
   inline's `&mat`, which the original materialises at the call.

**Using it.** Before a grid: list the candidates (parameters, locals, `@temp`s from `-S`), count mentions times 3
per loop level, and compare with the order the original's registers imply. One register late for a local means a
candidate above it that your source lacks (a parameter still holding its register, one more occurrence of a shared
subexpression) or one mention too many of the local; ties go to the one declared first, and to a named local over
a common subexpression. `bcc32.exe` itself cannot be made to print scores: its string `gen register variable '%-12s' :
register = %u` belongs to the debug-information writer's trace (pushed at 0x0047acb0, guarded by the dword at
0x004e16d0, which a sub-option entry at 0x004952f0 in the option table sets; "Generating a live range: reg #" at
0x0047abab), and the `?live` comments already show what it would.

## Scratch registers: the round

The registers of statement temporaries (a member loaded for a store or compare, a zero, an argument built, a
vtable pointer, a switch's copy, `x++`'s old value, a `bool` made from a condition) are not handed out by the
allocator's table and do not rotate freely: bcc32 keeps a *round*, the set of EAX, EDX, ECX not yet handed out
(`reference/BCC32-ALLOCATOR.md`, "The scratch registers"). A free choice takes the lowest free register still in
the round; when none is, a new round starts with the lowest free one. Only the function's start resets it: not a
call, a label, a statement or a switch arm.

- One scratch register one place along (ours EDX where the original has EAX, ECX for EDX), from some point on ->
  count requests since the round last restarted, not instructions. The usual cause: **the original's value is a
  candidate, ours a statement temporary** (or the reverse). A candidate (a named local, an expanded inline's
  parameter or result) gets its register from the colouring, EAX when its life is short, and asks for exactly
  that one; when EAX is not in the round that restarts the round at EDX, ECX. Ours, read straight into the
  statement, takes the round's next. Fix: read the value into a local where the studio would (`Int32 message;
  message = ((SimMessageEvent *) evt)->message;`, darkstar's netCSDelegate.cpp), or assign through the class's
  inline setter. (HudMtrChatRecieve::processEvent 35 -> MATCH, HudManager::addHudElement 134 -> MATCH with
  `meter->setWatchedVehicle( m_watchedVehicle )`, HudMtrSelectPopUp::onAdd 63 -> MATCH with `Int32 size =
  m_preferenceRowExtent[ 0 ].y; ..extent.set( size, size );`, Turret::initVehicleComponentsAndNodes 183 -> MATCH
  with a `NodeInstance *head` local and `UInt8 mask = teamMask;` as the same file's setTeamMask writes it,
  HudDlgPrefPopUp::onMessage with `bool v = p->inlinePredicate(); if( v ) ..` for a tested inline predicate)
- A load into a callee-saved candidate (`mov esi,eax` after a call, `mov edi,[..]`) restarts the round fully: the
  next free choices are EAX, EDX, ECX whatever came before. `T *x = e; if( x )` makes that request, `if( ( x = e )
  != 0 )` does not (the value goes straight into x's register): the two forms differ only in the scratch registers
  after them. (the turret above: the declared form was the third change) A fixed argument register (`this` in EAX, the second
  argument EDX, a shift count ECX) is a request too: when it is not in the round it restarts the round without it
  ("after a member call the scratch starts at EDX").
- Every `float` constant store (`mov [x],0x3f800000`) is a request although no register appears in its code: one
  float store more or less between two temporaries moves the second one place. An integer constant store is not.
  **No spelling of the float store avoids it** (0x41bab8..0x41bae1: a constant right side asks whenever any register
  is free; 30 forms probed, `reference/alloc/probes-2026-12-02/fstore1.cpp`): `5`, `5.4`, `5.4L`, `(float) 5.4`,
  `27.0f / 5.0f`, `-5.4f`, `2 * 2.7f`, a `#define`, an enum, a `const int`/`const float`/`const double` local, an
  inline setter or `set()` with constant arguments, `float &c = ..; c = ..`, a pointer, an array element, an
  initialiser list all ask once; a file-static or class-static `const float` and a struct copy LOAD (`mov eax,[k]`);
  `x = 0; x += k` and a chain `a = b = k` go through the FPU.  Only an integer-typed store of the bits asks nothing.
  So "one float constant store fewer" is not a source form: look for a value HELD in a scratch register across the
  stores (a live value removes that register from the picks: `cHeld` in `fstore3.cpp`), or a request elsewhere.
- A value already in the register its use wants (a call's result used as the next call's `this`) is not requested
  at all: a local the colouring places elsewhere, or the same value read again, adds one.
- To see it: the request log (one line per request with the round before and after, beside the instructions in
  emission order) by `ssm alloc FILE NAME --scratch`, with the original's register beside each request; its
  verdict is the first request where the original's register differs, and what the rule says about it (a
  candidate to name, one request more or fewer since the last restart, a restart).
- Read with the log and still open (the original's round, from its registers, against ours): `HudMtrRadar`'s
  constructor (after the second ring chord the round must be empty or full, ours `{EDX,ECX}`: the chord's last
  request is the one-operand `imul`'s EAX; moving `[1].frame.c10 = 0.0f;` above `[1].frame.projectionScale` gives
  the zero ECX but moves its store, 202/205: the original's zero is requested one float store earlier than ours;
  2026-12-02: no float spelling of any of the five stores avoids its request, see above, so the cause is not one of
  their spellings); `setupWaitRoomCallbacks` (after the IPX port's `mov edi,eax` the
  original's round is one place further: one request more with no code, or none for the port);
  `HudDlgPrefPopUp::onMessage` (the inline's bool, materialised by the `&&`, is EAX: a request more before it, or
  a candidate; a named `bool` local is folded and changes nothing); `WaitRoomDelegate::preRender` (the team byte
  ECX: one request taking EAX between fillIdentity's `lea edx` and it; ours keeps nameField in EAX for the call's
  `this` without a request; `fillIdentity( Identity & )` 103); `HudMtrCommand::setCanvasMeetsMinimumResolution`
  (the pilot ternary ECX, the second flag test AL: `bool general = gSSOrderMenuGeneral;` for the second test 178,
  the ternary as an `if` worse).

## One instruction out of place: emission or the scheduler

**What you see**: every register and slot right, one or two instructions in another order inside a stretch with no
call, branch or label between them (`mov eax,ebx` against a store, a constant store against a `lea`, two stores).
bcc32's Pentium scheduler (reference/BCC32-ALLOCATOR.md, "The instruction scheduler") reorders only inside such a
stretch, never across a call, a jump or a label, and keeps its order only when the pairing model says it is strictly
cheaper; otherwise the code is exactly the order the code generator emitted.  Two commands tell the causes apart:
`bin/ssm diff FILE NAME --unscheduled` (ours compiled with `#pragma option -O-S` above it, the scheduler off, and each
hunk of the normal diff called `emission`, the unscheduled code has ours's order there, or `scheduler`) and `bin/ssm
live FILE NAME --scope` (each label of a declaring block or for header, `!` where the original's order crosses it, `*`
where a window it bounds differs: a candidate, since an emitted order looks the same; processQuery's is one).  Run `--scope` first: `--unscheduled` cannot see a window cut short by a label, and calls
such a hunk emission (drawControlBorderBox's and locoTestImage's were read so for weeks).  The causes:

- **Emission order**: the original's code is what ours would schedule to if ours had emitted the instructions in
  another order.  Seen: `WeaponArray::processQuery` (`&slot->image` formed before `cq->count` is loaded; but `--scope`
  marks its window `*`, ending at the for body's label; without that label and the for's, the code is the same: emission), `buildObjectiveControls` (`y` loaded
  before `x = 10` is stored), `renderAiDebugOverlay` (the x store before the y store).  Look for the source form that
  evaluates the other operand first (the right side of an assignment, a call's argument, an inline's parameter).
  `Herc::locoTestImage` was listed here (the copy's `lea` before the constant store) and was a label (below).
- **The state the scheduler carries**: a window that ends at a label reads a record left by an earlier window, in an
  earlier function or an earlier FILE of the same bcc32 run.  `GuiActiveArray::GuiActiveArray` matches only when
  compiled after `ssGuiChatController.cpp` in one run (`mov eax,ebx` before the flag store); no source form does it.
  If the stretch ends at a label (a loop's end, the epilogue) and nothing in the text moves it, suspect this.
- **Not the scheduler**: the instructions themselves differ (`ssRecordPacketEvent`: the original keeps a parameter in
  ESI).  Fix that first.
- **A label from a declaring block** (reference/BCC32-ALLOCATOR.md, "Scope labels"): `for( int i = 0; ..)` (and any `{
  T x; .. }`, an `if` arm that declares a local) puts a label at the block's start (its first declaration) and end; the
  scheduler moves nothing across it.  Two ways it shows: an instruction on the other side of the label in the original
  (WaitRoomDelegate::load), or a window that ends at the label scheduled otherwise because the original's window ran on
  past it (Herc::locoTestImage: `{ CollisionSurface surface; .. }` unwrapped; GuiEncyEntry::drawControlBorderBox: the
  first `{ Point2I from( .. ); Point2I to( .. ); .. }` unwrapped, the box's window then reaches the call).  `ssm live
  --scope` marks the first `!` and the second `*`; `--shapes unwrapblock` / `bodydecl` / `forscope` write the forms.  `xor r,r` (the counter's `= 0`) after a store in ours and before it in the original: write `int j; for(
  j = 0; ..)` (the counter declared before the loop; renamed if the function declares the name again).
  `WaitRoomDelegate::load` MATCH.  The other way too: `PlayerManager::destroyObjectArrayOfArrays` matches only with
  `for( int i = 0; ..)` (hoisted, the `xor ebx,ebx` jumps above the byte store).  `ssm try --shapes forscope` writes
  both; 23 of 150 matched loops change when the declaration moves.
- **A call's register arguments in the other order** (`mov eax,..` before `mov edx,..`, or a `?:` argument before
  another's load): bcc32 sorts them by how many scratch registers each needs (0x41c450), and loads equal ones last
  first (ECX, EDX, EAX).  A variable, a constant, `p->m`, `p->a[ i ]` need none; `p->q->m`, `&p->m`, `a + 1`, a
  `char`/`short` member, `!a`, a compare, a `?:`, a member read through a reference local (`T &r = ..; r.m`) need one
  and go first.  So "EAX loaded first" for two plain values means the first argument was an expression (or a
  reference local's member) in the original.  The table of kinds is in the reference.  Not yet a MATCH:
  ssAreaRunPartDestructionWalk, GuiPilotSummaryCtrl::load.

## Large functions: who takes part, and ties at the cut

reference/BCC32-ALLOCATOR.md, "Large functions", has the addresses and probes.  In worker's terms:

- **The table holds 127 entries, made in this order: every value assigned inside a loop (in source order, a loop's body
  before its increment; an inline expanded in a loop counts: its parameter and result temporaries are assigned there),
  then every other parameter and local in declaration order (used or not), then the optimizer's temporaries.**  A record
  past the 127th never takes part: memory, whatever its weight.  ESBasePlugin::consoleCallback fills 126 entries with
  loop values alone (`this` and `argv` have none); HercPlugin 75; ssParseSquadOrder 62.
- **Ties keep that order, not first use.**  Eight locals of one weight declared p..w and assigned w..p rank p..w; a
  value assigned in a loop beats a heavier-declared-first one of equal weight.  So in a giant switch whose in-loop
  temporaries tie (thirty at 0.406 in ssParseSquadOrder), the earliest arms take the registers and the later arms' loop
  values are homed.  A different winner in the original means a different weight there, or a value made earlier or later.
- **A switch arm weighs `w/k + 1` (k arms, one more without `default`): 0.023 a use in a 48-arm switch, x4 in a loop.**
  An `else if` chain of strcmp tests weighs every arm the same (`w/2 + 1`): position does not matter.
- **`if( x == 0 ) return;` + work against `if( x != 0 ) { work } return;`: the same code, the work's weights halved in
  the second.**  ssParseSquadOrder (MATCH): its Attack and Guard arms keep their work inside `if( target != 0 || none )`
  / `if( target != 0 )`, which halves their in-loop posts below Speed's.  Try the wrapping form (and the early return)
  around an arm's work when the arm's values are the ones on the wrong side of the cut.
- **A plain `if` (no `else`) whose block contains an if/else or a switch is NOT halved** (the whole block, statements
  before the inner if/else too), unless that if/else or switch is DIRECTLY followed by `break;`/`continue;` (`{ ..;
  if/else; h( w ); continue; }` is not halved: the jump must come right after it).  `if( v != 0 ) { if( remove ) A;
  else B; }`: B at the loop's weight, A at half.  The same holds for an if/else's then-arm (`if( a ) { if( b ) .. else
  ..; h( 7 ); } else ..`: the then-arm at full weight), and for a loop holding a `break` or a do loop in the block.
- **Statements after `if( c ) continue;` in a `for` body are halved; `if( c ) continue; else { rest }` keeps `rest` at
  full weight.**  The same code; a value used only after the test drops by half a use per mention (playingAnimationsChanged
  MATCH: `if( wasChanged != true ) continue; else { .. }` gave `playing` its two loop mentions at full weight, 8, plus 1 for the dead `UInt8 playing = false;` above the loop).  An if/else
  or switch after the test (not directly followed by a jump) also restores full weight.
- **A dead local costs frame in a large function**: a local never used takes an entry of weight 0; below the cut (or
  with no entry) it is homed: 4 bytes and no code.  An unexplained 4-byte gap in a big function's frame can be one.
- **The original has N entries more above the cut and no code for them (`--rewrite 'pad@P'` proves it): phantom
  entries.**  A local assigned and never read (`Int32 best = i;` reassigned before any read; `int scanned = sscanf(
  .. );`; a local kept only for an `AssertFatal`, compiled out: darkstar's `const int size = objectList.size();`), a
  `const` integral local with a constant initialiser (`const Int32 limit = 5;`: the uses become 5) and an inline's local
  folded to a constant are counted at each definition (x4 in a loop, made first by the loop pass) and only afterwards
  dropped as dead (0x4115e5): an entry with weight, a register no instruction uses, no home.  `ssm alloc --table` marks
  ours `PHANTOM`; `bcc32 -waus` names each ("is assigned a value that is never used").  Confirmed on matched code:
  ssNavHeapSiftDown (the dead `best = i` adds a use to best and i: 29/46 without it), setClientConnectToFromSelection.
  Locators that reach the pad's score: three `const Int32` locals in buildMapObjectList's contacts loop (911/914), two
  at Flyer::updateGroundNavigationState's top (784/785); what the studio actually named there is not in the bytes, so
  look for a value the function computes and never uses (a leftover, an assert's operand).  Not a phantom: a non-const
  local with a constant initialiser (kept in a register), a float (a home: frame).
- **`p[ i ]` in a loop is strength-reduced only if `p`'s entry is among the first 32 made**: declared after 32 other
  records (loop values count first), the index stays (`[edx+4*eax]`).  Adding an early loop or local can switch off a
  later arm's walking pointer (ESBasePlugin case 26).
- **To find what the original's table is**: list our table in creation order (the loop-pass prefix, then the list),
  take from `ssm alloc --frame` what the original homes and we do not, and rewrite our sorted table under the debugger to
  that picture (alloc.compile_scored with a permutation); if that gives the original's code, look only for the source
  that changes those weights or that order.  HercPlugin::consoleCallback: the two j-loop `( *j )->getId()` results in,
  cameraLockFocus' end() temporary and `con` out gives every hunk but arm 50's (3986/4286); the source is still open.
- A value the original holds in a register (an inline parameter: set()/setEnabled()s argument, a named switch value, a named WeaponArray *) that ours homes, with the natural form one entry below the 31-entry cut: `alloc --table` on that form, then `--rewrite -cN` for each homed (got `-`) entry above the cut; when ANY of them gives MATCH the original has ONE LOCAL FEWER. Found four times (2026-12-08): two locals of one type that the colouring gives the SAME register merged into one (GuiCompList::setSelected: TextWrap *warning -> reuse `name`, both EBX; resolveVehicleDefsForLoadout: two SSCampaignVehicleSnapshot & (after/old, both EAX) as one pointer reassigned; renderAiDebugOverlay: Int32 half and radius, both EAX, as one `size`), one counter for two loops whose own counters are coloured alike (buildObjectiveControls: `Int32 i;` for the two objective loops, both EDI), or a free function over `void *t` made a member (ssAiUpdateOwnerRelativeGeometry -> SSAiTaskOwner::updateOwnerRelativeGeometry: the `task` local goes). Merging homed locals instead changes the frame (one slot fewer): pick pairs in the same register.  `ssm alloc FILE 0xVA --cut` runs the whole test in one batch (the `-cN` of every entry inside the cut, pads, the entries below it) and lists the pairs, one register first; `ssm try FILE 0xVA --shapes samereg,sharedcounter --climb --beam 3` writes the merges (samereg: any two locals of one type whose lives are apart, a reference as a pointer; sharedcounter: also loops in sibling blocks and the first loops of several).  [2026-12-08 12:30]
- handleTargetedVehicleEvent 0x00420f60 MATCH: --cut said ONE FEWER / A TIE (an evicted entry above @temp31, the shared playerReps[ i ] CSE) on the natural body (site two named `PlayerResumeEvent *resume` like site one); no merge pair fitted; the fix was weight on the other side: `if( ready && g_ssTeamsEnabled ) { if( caps ) {..} }` as one `if( ready && g_ssTeamsEnabled && ( caps ) )` (ifchain, found by --shapes --climb on that body). When --cut lists many evicted (`-`) entries as -cN MATCH, read it as the entry below the cut too light: try the ifchain/gatenest climb before hunting a merge.  [2026-12-08 14:09]
- registers: `this` homed at entry and reloaded at every use, with `alloc --rewrite -this` close to the original, need not be an address: two loops whose counters the original colours alike (EBX both) as ONE `Int32 d;` outrank `this`, which then falls out of the first three and the 4-register demand homes it (a stack bool param then keeps EBX). Vehicle::pullOffPart 212/230 -> 224/241; `alloc --against` showed every named candidate right after the merge.  [2026-12-08 14:50]
- registers: --cut "any -cN of a memory-only entry gives MATCH" with a ?: read of a homed local in the LAST else of an if/else-if chain: write that arm as `else if( c ) x = local; else x = K;` (same jumps as the ?:; the read moves into a then-arm and weighs half, the entry drops under the cut). HudMtrRadar::onRender MATCH (teamColor 2.34 -> under 2), with Vehicle::getThrottle() for the one m_watchedVehicle load. Also: a double pool constant off in its last bits (0x...EC0 for 0.06) is a difference written in the source, `( 0.93 - 0.87 )`.  [2026-12-08 15:07]
- scheduler: a for body whose ONLY declaration sits mid-body puts the body-start scope label there, not at the brace: `GFXFont *font;` moved from the body top to just before its if chain ended the window after `pt.set(..)` and gave the emitted order (GuiIRCListBox::onRender MATCH; live --scope had marked it `?`). declmove only moves within a run of declarations: try a lone declaration at each statement boundary before its first use.  [2026-12-08 15:08]
- registers: two once-used pointers in one callee-saved register in turn (`mov edi,eax; mov eax,[edi+0x9e0]; mov edi,eax; ..; mov eax,edi`) with the getter`s owner never named: the owner is a CAST TEMPORARY (the inline getter`s `this`) and only the next value is named: `SimManager *server = SimGame::get()->getManager( SimGame::SERVER ); Net::GhostManager *gm = ( (Net::PacketStream *) server->findObject( id ) )->getGhostManager(); ghostParent = dynamic_cast<Vehicle *>( gm->resolveGhostParent( getNetIndex() ) );` (Vehicle::onAdd MATCH; a named stream local folds into EAX).  [2026-12-08 15:21]
- scratch: a member load one register along right AFTER a fastcall call (`mov eax,[ebx+0x44]` original, ours EDX) can be the CALL's argument requests: `m_mul( RMat3F( spinAngles ), groundAlignment, &placement )` (the RMat3F(EulerF) inline's temporary as the argument) requests its EAX before &member's EDX and the round restarts at EAX for the next load; `spinAngles.makeMatrix( &spin ); m_mul( spin, .. )` does not. ESNavMarker::onSimRenderQueryImage 253 -> 257/258 layout.  [2026-12-08 15:23]
- registers (giant switch): an operator[] result used only as a call`s object, named as a local (`SimObject *objB = ( *setB )[j]; if( !objB->processQuery( &q ) )`) is a record that can sit below the cut; written in the call (`if( !( *setB )[j]->processQuery( &q ) ) continue; else { .. }`) its result and the by-value index copy live in the call`s statement and take ESI/EDI as shipped. ESBasePlugin::consoleCallback arm 62 (getGroupDistance) same apart from layout. And a byte member passed to a UInt8 parameter: the field itself (`shape->teamMask`), not an Int32 getter (`xor eax,eax; mov al` is the getter`s widening); a reload of the cast result for its test is `T *x = dynamic_cast<..>( o ); if( x != 0 )`, not `( x = .. ) != 0`.  [2026-12-08 15:46]
- scratch: a `?:` result one scratch register along (ECX, ours EDX) right after a table element is loaded into EAX and range-tested, the result stored to a homed local -> no `Int32 slot` local: the element is passed straight to the class accessor, whose by-value parameter is the value in EAX: `CampaignState *pilot = gCampaignRoster.getPilot( commandSquadSlots[ i ] );` with `CampaignState *getPilot( Int32 slot ) { return slot < 1 || slot > 3 ? 0 : pilots[ slot ]; }`. The same accessor called with a named `slot` local folds to the old code (an earlier pass tried exactly that and saw no change): try an inline with the EXPRESSION as its argument before ruling the inline out. HudMtrCommand::setCanvasMeetsMinimumResolution 183/188 -> MATCH; the three other sites of the ternary compile the same either way.  [2026-12-08 16:20]
- registers: `alloc --rewrite` proves "x above y and z, z not among the first three" and no weight-only rewrite reaches it: look for ONE variable that is two. y (`message`) was assigned `= 0` at the head of each of two sibling blocks (two `xor edi,edi`, one per half): declared in each block (`Int32 message = 0;` twice) it is two entries of half the weight, both below x, and the picture `x, <temp>, then z and y by demand` (the second proven SPEC) falls out; with the first block as the `if` of an if / else-if / else (its trailing switch then reaches the end: the arm folds and halves z) ssApplyEnabledStateChange 180/200 -> MATCH. Read a proven SPEC that puts a <temp> above a named local as "that local is lighter than it looks": split it per block (splitvar across sibling blocks) before hunting weight.  [2026-12-08 16:23]
- registers (the cut and strength reduction together): `alloc --cut` says ONE ENTRY FEWER (every memory-only -cN the same rise) and lists one merge pair, but the merge in source scores LOWER with a new walking pointer homed in the frame (`mov eax,[arr]; mov edx,eax; mov [slot],edx` before the loop): the merge moved the array pointer into the first 32 records MADE, so `arr[ i ]` is now strength-reduced. Keep the record count before it: declare the loop body`s aggregate (`TMat3F world;`, no positive entry of its own) BEFORE the array pointer (`SimPartDebris **debris;`). Vehicle::pullOffPart: one `NodeInstance *node;` for both arms + `TMat3F world;` above `debris` 224 -> 243/248 at the original`s 756 B (the size() test then reuses its load: @temp31 is inside the cut); then `mov [edx+esi*4],eax` BEFORE `mov ebx,eax` (the store from the new`s EAX, the next scratch one back) is the chained `SimPartDebris *obj = debris[ i ] = new SimPartDebris( .. );` -> MATCH. `debris[ i ] = obj = new ..` and store-then-read-back are 193 and 214.  [2026-12-08 16:30]
- order (store address before value): `add esi,0xd0` (the value, &slot->image) BEFORE `mov eax,[q+8]` (the index load) in `q->image[ q->count ] = &slot->image;` -> the value holds a CALL: a one-line member inline that updates and returns the member, `cq->image[ cq->count ] = mounts[ i ].getCollisionImage();` with `SimCollisionImage *getCollisionImage() { image.transform = *ssGetMountWorldTransform( &mount ); return &image; }`. bcc32 evaluates a right side with a call before the left side`s index; every form with the transform copy as its own statement loads the index first. WeaponArray::processQuery 72/75 -> MATCH (nine passes).  [2026-12-08 17:23]
- registers: `this` is counted ONCE MORE than a first parameter named self: the same body as `bool Vehicle::f( ev )` gives `this` 4.00 where `static bool f( Vehicle *self, ev )` gives self 3.00 (alloc --table), with no change in code. So when --rewrite proves "self just above x" and every control shape leaves self 1-2 units short, make the free function a member before looking for a mention; an earlier pass had tried the member on a body with another difference (the id test as a third `continue`: 63) and ruled it out. ssRunCallbackOverSetMembers -> Vehicle::runCallbackOverSetMembers 99/105 -> MATCH.  [2026-12-08 17:27]
- call argument order (a `this->member` first argument loaded FIRST, EAX then ECX, EDX, where ours loads it last; every register the same; -O-S says emission): the key of `this->m` (0x41c3b4 sorts by the node`s word +6, then `test [0x4a01d0],esi` on the NEW argument`s own register) is not fixed by the expression: it is 0x40 when `this` is the THIRD entry of the allocator`s table (index 2) and 0 when it is first or second. Proved: `alloc --rewrite c10@1` (any EAX entry moved above this: rep, @temp4) MATCH, the EDX temps above this 83. The matched sibling GuiChatController::sendChatMessage has this third (p, entry, this) and loads manager first at every site. Source: ONE variable that is two: the pointer that skips blanks and the pointer of the quote loop, `for (char *q = p; *q; q++) if (*q == 0x22) *q = 0x27;` (q 15, p 15, this 8.76: third). So when --solve says a light EAX local "must outrank this", read it as "this must be third": split a heavy loop variable in two, or look for a second loop variable. HudDlgChat::onKeyDown 101/102 -> MATCH (ten passes).  [2026-12-08 17:42]
- registers: two halves of an answer each tried ALONE and dropped: (1) a parameter typed as its callers have it (`SimObject *object`, the callers cast to SimContainer) with the typed local `SimContainer *box = (SimContainer *) object;` gives box its missing mention and the right registers but HOMES object at entry (`mov [esp],edx; mov esi,[esp]`, +4 bytes) while the function is free over `void *t` with `T *task = (T *) t;`; (2) the function as a member of T changes nothing alone. Together MATCH: with `this` the parameter keeps EDX until the cast (`mov esi,edx`). alloc --cut said "the cut does not bind" on (1): the homing was the t/task pair, not the cut. ssAiComputeDistanceToContainerBounds -> SSAiTaskOwner::computeDistanceToContainerBounds 238/254 -> MATCH; then `v *= 40.0f`, `v *= along / len`, getRow( 1, &fwd ), `fwd *= -1.0f`, m_dot( v, fwd ) for the hand-expanded forms, same bytes (`float k = along / len; v *= k;` is not: the by-value parameter copies).  [2026-12-08 17:47]
- scratch: `mov edi,eax` after a call (a callee-saved copy of the result for the next call`s argument) with the scratch registers AFTER it one place along (--scratch: "#60 EDI NEW, a full restart; the original needs it made with no request") -> the value is no local: it is a member inline`s BY-VALUE PARAMETER, the call written as the argument: `if( !sDel->activateIPX( Console->getIntVariable( "$server::IPXPortNumber", 0 ) ) )` with `bool activateIPX( int port ) { return activateTransport( "IPX", port ); }`. Binding an inline parameter to a call`s result stores into its register with NO request (like `( x = e ) != 0`); `Int32 port = e;` and `port = e;` both request {EDI} and restart the round. A free static inline over the object copies the object (mov edi,ebx): it must be a member. The literal in the inline body lands in the pool at the expansion, after the argument`s string. Of two twin blocks only the second showed it (the round was empty before the first either way). HostDelegate::setupWaitRoomCallbacks 187/191 -> MATCH (eleven passes).  [2026-12-08 17:51]
- registers (the cut, ONE ENTRY MORE): `alloc --rewrite pad@5` MATCH (one entry more anywhere above a four-way tie at the cut) and no phantom found -> look at the function`s SHARED loop counters before any dead local: a counter that several consecutive loops share (`Int32 i;` .. three `for( i = 0; ..)`, weight 1.48) split so that ONE loop has its own (`for( Int32 i = 0; ..)`, any one of the three: the same object) is one loop-pass entry more of weight above the tie, with no change in code (each counter is coloured ESI as before). The table (`alloc --table`) shows the shared counter as one heavy `i` far above the cut: sharedcounter/splitcounter the other way round from the usual merge. HercPlugin::consoleCallback 3689/4286 -> MATCH (ten passes; dataDump`s three loops, the end() temporary of ANOTHER arm then falls under the cut).  [2026-12-08 18:05]
- registers/inlines (three pads at the cut, one scratch request): `alloc --rewrite pad@28,pad@28,pad@28` near MATCH and `--scratch` says a callee-saved result (`mov edi,eax` after findObject) must be made with NO request -> three hand-written things, each wrong alone: (1) two file-local inlines invented to copy a Point2F by value (offset, then sqrt of the squares) are the engine`s `m_dist( a, b )` (m_dist.h: `Point2F temp = a; temp -= b; return temp.len();`, len -> m_hyp( x, y ) BY VALUE: the two float copies by integer moves, then m_sqrt`s parameter): its reference parameters are two entries more with no code; (2) `found = mgr->findObject( n ); T *o = dynamic_cast<T *>( found );` -> `T *o = dynamic_cast<T *>( mgr->findObject( n ) );`: the cast`s operand temporary takes EDI with no request (the next vptr load then EDX) and is the third entry; a named local there requests and restarts the round; (3) the loop`s last test `if( d <= r ) { work }` -> `if( d > r ) continue; work`: same jumps, the work at the weight of the other continues (found then outranks the vector reference, which is homed). (2) alone was 410/822 in an earlier pass and ruled out; (1)+(2) 854; `--shapes earlyret --climb --within` found (3). HudMapView::buildMapObjectList 601/914 -> MATCH (eight passes).  [2026-12-08 18:12]
- registers/inlines (the cut: "two register-free entries more, the frame unchanged"): `alloc --rewrite` proves two entries >= a tie weight made earlier that hold no register, and the frame is ours -> an 8-byte Point2F temporary of ours (`Point2F stage = delta; toTarget.x = stage.x; toTarget.y = stage.y;`: one aggregate entry, quartered) is TWO by-value float parameters in the original: `toTarget.set( delta.x, delta.y );` (Point2F::set( float _x, float _y ): each float copied by an integer move, a float entry of 2 uses each, never a register, the same 8 bytes of frame). Then `toTarget *= 1.0f / nav.range2D;` for the hand-written inverse and two component multiplies moved the next `lea eax,[this+0x94]` after both multiplies (the emission-order hunk, eight passes old), and a doubled `jmp` at an arm`s end was `return; } else if(` for `return; } if(`. Floats and by-value float parameters take places among the 31: count them when a pad is asked for. Also the hand-written `v.x = 10.0f * v.x ..; v.x = m.x + v.x ..` is `v *= 10.0f; v += m;` (same object). Flyer::updateGroundNavigationState 630/785 -> MATCH; the same reading (m_hyp`s by-value a, b in m_dist) matched HudMapView::buildMapObjectList.  [2026-12-08 18:15]
- registers/scratch (a setne in AL where ours takes CL, the bool then stored to a 1-byte home made AFTER the read`s byte and reloaded into DL for the global; `--scratch`: "the value is a candidate"): four things together, each tried alone before and dropped: (1) ONE function-level `bool flag;` for all the reads (weight 8: inside the cut, EAX; a bool per read weighs 2 and is homed); (2) it is assigned from a reader that RETURNS the flag (`UInt8 sb = 0; s.read( sizeof( sb ), &sb ); return sb != 0;`), not `bs.read( &flag )`: `&flag` would put it in memory (a `bool &` parameter gives the same object); (3) each global is set through a by-value inline setter like the file`s own ssSetAllowedTeamMask( UInt8 ): its parameter is the home after sb; (4) the shared flag is one entry more above the cut, so `alloc --cut` on that body says ONE ENTRY FEWER: of the loop counters the original colours alike (all EBX) merge the one that leaves the top three of the table as they are (the third key loop on `i`, already the heaviest; merging it into `k` lifted k over `definition` and moved its register). ESCSDelegate::onConnectionAccepted 607/689 -> MATCH (nine passes). Method: put the diagnostic inlines above the function in a --variants block that replaces its //@WRITTEN line, then `alloc --cut --variants F --pick L` on the nearest one.  [2026-12-08 18:25]
- call argument order (a plain member read `x->m` loaded BEFORE a `?:` argument, every register right): the key of `x->m` is 0 only while x is one of the FIRST TWO entries of the allocator table and 0x40 from the third on (proved: `alloc --rewrite entry@0,head@0`, two light entries above ctl, fixed the hunk and broke every `this->manager` argument instead; `entry@0` alone did neither). So the control of that block is NOT the function-wide heavy `ctl` (68 uses, entry 0) but a typed local of its own: `TextFormat *bio = (TextFormat *) ..findControlWithTag( IDPSC_CTRL_FORMAT_BIO ); bio->formatControlString( p ? p : empty, bio->extent.x );` (bio 10, entry 6: width first). It is one entry more: the one-use `SimpleText *skill` (a pad of an earlier pass) goes back through ctl. GuiPilotSummaryCtrl::load 599/605 -> MATCH (fourteen passes); member inlines with the width as a by-value parameter load it into EAX before the pushes (+2 bytes): not it.  [2026-12-08 18:36]
- registers (the cut; --rewrite proves "a named pointer in at #29 and ONE entry fewer above it", no merge fits, the frames agree slot by slot): the entry need not vanish, a whole ARM can be lighter. All three exits of the loop body jump to the increment: `if( a ) { A } else if( c ) { B }` against `if( a ) { A; continue; } if( c ) { B }` is the same code (the `jmp` after A is the continue), but then the enclosing `if( range > 0 ) { .. }` holds no if/else, folds and is halved: every temporary of both arms weighs half, the top-level `RectI *clip = sfc->getClipRect();` (5) and the natural `for( Int32 k = 0; k < N; k++ )` counter (4.5) rise above them. With it the earlier pass`s `for( k = 0; ; ) { ..; k++; if( k >= N ) break; }` (a device to keep the if unfolded and k at 9) is not needed: the plain for with its own counter matched, its scope label putting `xor edi,edi` after the angle store. HudMapView::drawSensorRangeRings 367/391 -> MATCH (twelve passes). Read "one entry fewer" as "or everything in a block lighter": try `continue` at the end of the first arm of an if / else-if whose exits all reach the loop increment.  [2026-12-08 18:44]
- inlines/frames (a 4-byte home with scratch registers free and no cut: a value computed, stored to [ebp-8] and reloaded at once for a compare, and the other operand computed again although an earlier statement left it in a register; `--ranges` shows our two CSE temporaries, one with EAX, one with none and recomputed): the value is the LOCAL of a one-line member getter, `Int32 getVersionNumber() const { Int32 ver = ( serverFlags >> 24 ) & 0xff; return ver; }`, called four times: `less = a->getVersionNumber() < b->getVersionNumber(); if( a->getVersionNumber() == b->getVersionNumber() ) tie = true;`. An inline`s named local is a record per expansion (no common subexpression across the calls: each is computed again); of two in one comparison the first takes EAX and the second, with demand 2 and two registers left, is HOMED, stored and reloaded (a recomputed CSE temporary is never homed: that was the tell). The same getter as `return ( serverFlags >> 24 ) & 0xff;` folds into the caller and was ruled out in pass 3; references, by-value parameters and bool-returning inlines (the bool is materialised `sete; test`) are not it. compareServerListEntries 281/407 -> MATCH (nine passes). drawEntry keeps its own `Int32 ver = ..; sprintf( .., ver )` (the getter in the call is 626/629 there).  [2026-12-08 19:11]
- registers (a parameter homed at entry where the original keeps it in ESI; `(void) x;` twice matches; `--ranges`: an inline or cast <temp> is entry #2 and takes ESI among the FIRST THREE, the parameter with demand 4 then finds 4 free and gets none): the parameter needs no weight at all. Only the <temp> must leave the first three, and ANY entry that outranks it and takes a scratch register (or none) does that: here a byte local reused, `BYTE count = gSsVehicleDefinitions.size(); bstream.write( count ); count = gSsWeaponTypes.size(); bstream.write( count ); count = g_ssComponentEntries.size(); bstream.write( count );` (6 uses, EAX, third) for `BYTE numVehicles` once and two `BYTE( .. )` casts. The code is the same (`mov al,[..]; mov [esp+k],al` three times: three sites alike in the original and ONE named in ours was the sign). After the first three the colouring goes by demand, so the parameter (demand 4) is coloured before the <temp> and before `vehicle`. `--solve` had said "bstream above <temp>": read such an answer as "something else third", and look for the value used several times in a row that ours names once. ESCSDelegate::simConnect 144/239 -> MATCH (six passes); member inlines over the address (isLoopback, setConnectAddress, a connect wrapper) add no weight to it: 199-203.  [2026-12-08 19:17]
- frames (an int home ABOVE a float, then a second int below: `call __ftol; mov [ebp-4],eax; fild [ebp-4]; ..; fstp dword [ebp-8]; ..; mov [ebp-0xc],eax; fild; ..; fcomp dword [ebp-8]`, the slots shared by every block): none of the three is a variable: they are the expression temporaries of ONE comparison whose both sides truncate, `if( ROUND( veh ) > ROUND( cap ) )`, the left side spilled across the right side`s __ftol. The spill has the size of the node`s TYPE: with the rounding written `(long double) (Int32) (..) * 0.1L` it is a TBYTE (12 bytes, tried in five passes and dropped), written `(Int32) ( ( x + 0.05f ) * 10.0f ) / 10.0f` the quotient is a float (bcc32 still emits `fld tbyte 0.1; fmulp`: a division by a float constant becomes the long double reciprocal) and the spill is 4 bytes. A `(float)` cast on the long double form is dropped (-ff); only the operator`s own type counts. So: a `fld tbyte` reciprocal multiply is `/ K`, not `* 0.1L`; and a "memory Int32 declared before a float" verdict (--rewrite -n MATCH, volatile matches) can be one expression`s temporaries. updateVehicleStatValue, ssVehicleStatsFitCaps, ssVehicleStatsWarningTag, ssVehicleStatsAddWarningTag -> MATCH (seven passes).  [2026-12-08 19:26]
- registers (a pointer local kept live past its last read, `(void) op;` matches; a struct copy through EBX where ours has ECX free): the local does not exist. `Vehicle *owner = task->profile.owner; Point3F *op = &owner->transform.p; .. sub( d, op, tp )` -> the member chain written again at each use, as the class`s own faceTarget() has it: `profile.owner->transform.getRow( 1, &fwd ); .. Point3F d = targetBlock.target->transform.p; d -= profile.owner->transform.p;`. The second `profile.owner` is the first one`s load (a common subexpression, ECX) and stays live to the SECOND read, across the copy of d; `add ecx,0xbc; mov eax,ecx` (operator-=`s reference parameter) is then scheduled up before the copy, which looked like "both parameters bound before the copy" and had been answered with an invented two-pointer inline (bearingSub3). The sibling form `Point3F d = ..; d -= *op;` with op NAMED at the top was 57/72 and ruled out in pass 1; with the chain re-read it is MATCH. Try "no local, the chain read again" on every probe hit for a cached pointer BEFORE reading the instruction order as an inline`s. ssAiComputeBearingToTarget -> SSAiTaskOwner::computeBearingToTarget 79/83 -> MATCH (five passes); getRow, normalizef(), m_dot the same bytes.  [2026-12-08 19:55]
- registers (a pointer homed by demand, `alloc --rewrite` proves "an entry above the loop <temp> (12) with no register conflict" / pad@0 MATCH): the pad was four one-use control pointers that are ONE variable: `ActiveCtrl *ctrl = ..( IDEDT_TEAM_COMBAT_VALUE ); ctrl->active = ..; ctrl->setUpdate(); ctrl = ..( IDEDT_TEAM_MASS ); .. ctrl = ..( UDP ); if( ctrl ) {..} ctrl = ..( IPX ); if( ctrl ) {..}` (3 + 3 + 3.01 + 3.01 = 12.02, EAX each time, the same code): it outranks the end() temporary, which leaves the first three, and `teams` (demand 3) then finds four registers free and takes EBP. No merge of nameCtrl with teams was needed (the earlier half-answer). When a pad at the top is asked for, ADD UP the weights of the same-register one-use locals of one type (alloc --table: four EAX rows of 3) before looking for a phantom. The 4 untouched bytes after `char text[ 80 ]` were the buffer: `char text[ 82 ]` as the same file has. HostDelegate::loadTeamDisableSettings 209/231 -> MATCH (eleven passes).  [2026-12-08 21:58]
- registers (a parameter the original keeps live, no code): binding an argument to an inline`s by-value parameter is NOT a mention, named or unnamed (`static inline void f( SimManager *mgr ) {}` called with it: the same object as without); only a read in the inline`s body counts (`{ mgr; }` MATCH, as the bare `manager;` and a never-read `SimManager *m = manager;` do). And frames: an inline`s never-mentioned locals (`{ Control *a; Control *b; }`, `{ Point2I p; }`) and unused by-value parameters get NO home where the function`s own unused `Point2I extent;` gets 8 bytes; an unused local`s home sits at its declaration in source order (declared after a block local it lands after it). Measured on registerOrReplaceEntry and SPMainDelegate::onNewContentControl (both still DIFF: diagnostics only).  [2026-12-08 22:35]
- registers (a loop counter in EAX where the original homes it and gives EAX to the loop body`s inline parameter and result; `alloc --solve` says a demand or "i must rank below ids"): test the ORDER before the demand. `alloc --rewrite` of single entries found two facts no demand was needed for: (1) the body`s pointer local `next` (3 x 16) must rank above the counter (4 + 3 x 16): `T *next = 0;` declared in the OUTER body (a dead definition at x4: 52 = 52, and made before the counter, so it wins the tie; declared there without the initialiser changes nothing) and assigned in the inner loop; (2) the push_back `this` temporary must be one of the first two entries (the `x->m` key rule), i.e. `node` under 96.01: a sibling loop`s `if( node == 0 ) break; work` written `if( node != 0 ) { work } else break;` (an if/else`s then-arm is halved: node -16, same code). Each alone scored nothing or +3; together MATCH. Vehicle::buildDamageRegionNodeTables 372/407 -> MATCH (fifteen passes). Method: when `--rewrite cA@P` of one entry gives the original, move its NEIGHBOURS one at a time (`c21@8..@12`, `c23@6`) to find which pair`s order is the fact.  [2026-12-09 03:21]
- registers (scratch round): a zero or loaded value one scratch register off after a run of float constant stores: count the requests back to the LAST callee-saved request, not only the stores. HudMtrRadar::HudMtrRadar (0x00516be4, 201 -> MATCH, eight passes on the five float stores): the helper before the stores was `Int32 t = r * r; t -= h * h;` (t requested first, the scratch EAX copy for the one-operand imul last: round {EDX,ECX}); as ONE expression `Int32 t = r * r - h * h;` bcc32 evaluates the right operand first (EAX), then the left product straight into t register (`mov esi,edi; imul esi,edi`, a NEW callee-saved request: full round), the same instructions after scheduling. So `x = a; x -= b;` against `x = a - b;` moves every scratch pick after it by one with no change in the statement own bytes.  [2026-12-09 03:28]
- registers (a never-read parameter the original homes): an inline getter whose result is dropped (`p->getId();`, `p->getCanvas();`, `T x = p->get();` never read) is a counted use of p with NO code, exactly as a bare `p;`; an empty inline member, a static member through the pointer, an inline returning a constant, and an UNNAMED parameter are not. Diagnostics only (registerOrReplaceEntry 0x0041a52c MATCH with `manager->getId();` in the replace arm; MapViewDelegate::onNewContentControl 0x00549bf0 MATCH with `oldContent->getCanvas();` first and `newContent->getCanvas();` last). Use a twin to tell count from address: InputConfigDelegate::onNewContentControl (0x0054c7fc) matches only with the address of newGui taken, the count forms are 16/19 there; registerOrReplaceEntry is the other way (address 33/42).  [2026-12-09 03:33]

## Live ranges and the colouring

reference/BCC32-ALLOCATOR.md, "The colouring", has the rules and the addresses.  In worker's terms:

- **A variable in a callee-saved register (EBX, ESI, EDI, EBP) where ours has it in EAX/EDX/ECX, though nothing
  reads it after the call it feeds.**  Before looking for a "mention after the call", look at the statement with the
  call.  A value that dies in a call's statement is refused EAX..ECX unless the call is the WHOLE right side of an
  assignment of its own type, a statement by itself, a `return`, or the operand of an `if`'s comparison.  A conversion
  of the result with no code is enough: `DWORD movieTag = scan->getActionRowResourceTag();` (the function returns
  `Int32`) put `scan` in EBX and matched `OmniwebDelegate::showScanMovie`; `DWORD descTag =
  ssDescribeSingleMountedType( slot ); if( !descTag )` matched `HudMtrWeapDisplay::onAdd` (slot EBP).  So do the call
  inside another call's arguments, an arithmetic operand, `( t = f() ) != 0`, a store to a member.  Try the local's
  type the other signedness first (tags are `DWORD` in darkstar: `getTag()`, `setMovieDoneTag( DWORD )`).  The
  `(void) x;` that matched there made x live past the call; it is a locator for this.
- **Where a variable is declared does not matter; where it is last used does.**  The range is from its definition to
  its last use in the code, with loops closed over the back edge; a block's closing brace ends nothing.  Moving a
  declaration into or out of a block changes nothing (measured), moving a use does.
- **A variable never read has no range**: it keeps its arrival register (a parameter) and conflicts with nothing,
  so another value shares that register (`registerOrReplaceEntry`: `e` in `manager`'s ECX).  An original that stores
  it at entry has it live somewhere, with a count.
- **A higher-priority variable without a register while a lower one has one** is, in this order: (1) demand: it is
  live across a statement that needs 3 or 4 scratch registers (`x->flag = !Console->getBoolVariable( .. )`, a
  `dynamic_cast`, a call with many arguments), and when its turn came no more than that many registers were free
  (`loadTeamDisableSettings`'s `teams`, `ssProjectilePointVisibleToLocalView`'s `ownerId`: EBP free, still nothing);
  the original either has one value fewer holding a register across that statement, or that statement in another
  form; (2) eviction: a byte variable takes EBX from a wider one, or a higher one evicts it; (3) after the first three
  entries the colouring takes the one live across the heaviest statement first, not the heaviest.
- **A loop's counter and pointer homed (`inc [ebp-K]`, reloaded each pass) while a lighter value of the same loop has
  EAX** (ours: the counter EAX, that value homed): demand again, now read from the compiler (0x40f2dc, reference/
  BCC32-ALLOCATOR.md "Where a statement's demand comes from"): a statement's demand is its expression tree's
  Sethi-Ullman count (a call: one per register argument, up to three; a binary operator two when both sides need two),
  fixed before any register is given, and every value live through that statement gets it; the colouring then takes
  the 3-register class first and gives each nothing while EAX..ECX are all that is free.  The value that keeps EAX is
  the one live only in a lighter statement.  Look for the statement of demand 3 the original has inside the counter's
  range and not inside the other value's.  Separately, a common subexpression temporary or an inline's parameter just
  above the cut goes below it when the original has entries more: there, each `node = node->fpNextDetail = f( .. );` of
  three linking loops was `NodeInstance *next = f( .. ); node->fpNextDetail = next; node = next;` (three locals: the
  link loop's first getNode parameter is homed and the row's `auxiliaryNodeIndices` load recomputed, as shipped; and the
  chained form's extra `{EAX}` request at 0x41b379 is gone from each loop's tail).  (Vehicle::buildDamageRegionNodeTables
  356 -> 372/407 with no `aux` local in the link loop; 404 with demand 3 forced on two lines: the shape not found)
- **Two variables in one register** means they are never live in the same statement.  `t = p->get()`: t and p share
  EAX; if the original has them apart, the original uses p again after (or t before) that statement.
- **`this` (or a pointer) kept in its register through an expression where no instruction reads it**: the source
  reads a member of it again, and the optimizer replaced that read by the value an earlier read left in a register
  (a common subexpression: `@tempN` in `ssm alloc --ranges`, weight doubled).  The replaced read costs no code but
  keeps its base live up to where it is written.  `Reactor::capacity`: `if( type ) { const SSBatteryTypeRow * const
  &b = battery.row; return type->baseCapacity + ( b ? b->capacity : 0.0f ); }` is MATCH (`type` read twice, one
  load, ECX; `this` live through the `?:` so b takes EDX, `lea edx,[eax+0x1c]`); with a local `t` (`( t = type )
  != 0`) `this` dies at b's definition and b takes EAX (`add eax,0x1c`).  The second read must come BEFORE any
  join in the expression: `( b ? .. : 0.0f ) + type->baseCapacity` re-reads (`mov eax,[eax]` after the `?:`'s
  label); the left operand of the `+` is in the block the `if` test dominates, and bcc32 still evaluates the `?:`
  first (the heavier operand).  So try "re-read the member where ours has a local" before any `(void) this;`:
  `bin/ssm try FILE NAME --shapes reread[,rereadunsafe]` generates it (kind `reread`, with the read first in a `+`).
- **A parameter that lost its arrival register** can only take a register numbered at or above it (EAX, EDX, ECX,
  EBX, ESI, EDI, EBP): one that arrived in EDX never ends in EAX.

## Not acceptable

Whatever they match: `(void) &x;` to force memory, an assignment inside an argument, a pointer
local that exists only to reorder two `lea`s, a local standing in for a slot the original uses for
something else, a comma expression, `volatile`. Leave the function DIFF with an `OPEN:` line.

- A loop over a table whose strength-reduced pointer sits on the wrong field (esi = &row.minimum,
  ours &row.variable): the base is the field the source reads first. Under Borland fastcall a
  pointer arg goes to edx wherever it sits in the list, so a callee declared (float, float, float,
  const char *) reads the floats first; moving the name last fixed HudDlgPrefPopUp::onAdd with
  GuiSlider::bindSliderToPreference unchanged in bytes.

- A new[] result kept in a callee-saved register and stored to the field before the read that fills
  it (`mov esi,eax; mov [ebx+0xc],esi`; ours stores after, from eax): `entry->field = new char[ n ];
  file.read( n, entry->field );` with the field typed char *, not a text local. ssLoadScanXFile,
  ssLoadEncyclopediaFile.

- A pointer local the original keeps in its own stack slot (stored from EDX, tested, reloaded) where
  ours lives in EAX: declare it bare and assign in the test, if( ( item = f( i ) ) != NULL )
  (Turret::write 0x0044526c; the plain init and a separate assignment both stay in EAX)

- A distant register difference (a pointer kept in esi vs lea each time) can come from a later
  branch: the original reads a node pointer once into a local, tests it, and reuses it only in the
  else arm while the then arm re-calls getNode (Flyer::loadShape 0x00443560: the else arm's [eax]
  reuse showed it)

- mov esi,eax after a new's null-test join, where ours passes eax straight on -> the new object is
  assigned to the earlier local of the same type: p = get; if p ... delete p; then p = new T.
  PlayerPacketStreamClient::onAdd

- `mov eax,edx ; mov [ebx+0x24],eax ; add eax,0x14 ; push eax` (a stored parameter re-used through
  eax) -> the next statement reads the member just stored (`descriptor = def; strlen(
  descriptor->nodeName )`), not the parameter. (SSMount::resolveNodeName, ssWeaponArray.cpp)

- one register (esi) holding a switch value, a loop variable in one arm and a counter in another,
  with `this` in ebx -> the two loops share one `Int32 i;` declared at the top (a loop variable in
  eax, not a register, is the symptom of a separate `for( Int32 s = ...)`); the switch value is its
  own local. (WeaponArray::fireCurrentWeaponGroup, ssWeaponArray.cpp)

- a hash-bucket walk whose `&table[b]` sits in a register (`lea edi,[eax+edx*4+0x4c]`) after `mov
  ebx,[eax+edx*4+0x4c]`, with the key in a lower register than ours -> no `Entry **link` local: `int
  bucket = id & 0xff; Entry *e = table[ bucket ]; ... table[ bucket ] = e->next;` and the `prev =
  NULL` after `e` when the xor follows the load. (Database::release, Database::onDeleteNotify,
  ssDataStore.cpp)

- a free varargs (__cdecl) function whose first argument is an object it calls a method on loads
  that argument in a different register than the original: make it a member (this on the stack);
  executeTriggerScriptCommand 0x00458ef8 matched so.

- `(void) x;` after a sum helps and the original keeps a call result in the register that later
  holds the sum (`mov edi,eax ... add edi,edx`) -> split the initialiser: `Int32 width = f(); width
  += k + 10;`, not `f() + ( k + 10 )`; the split also moved the CSE of an array index and the loop
  counter. (GuiScoreList::buildColumnsFromPrefs)

- two string locals (`none`, `available`, three mentions each) in the frame where the original keeps
  them in edi -> one local reused for both (`str = getString( A ); ... str = getString( B );`): the
  summed mentions win the register. (GuiPreviewWin::onRender 519 -> 559 by layout)

- `this` spilled to [ebp-4] and a loop counter in ebx where ours keeps `this` in esi and the
  counters on the stack -> one `Int32 i;` for every loop of the function (three here); a constant
  the original holds in a register (`mov ebx,0x4b`, then `sub edx,ebx`) is a named local (`Int32
  namesWidth = K;`). (GuiFireChainController::onRender 182 -> 331)

- a free function over an object whose test-and-store reads the stored value back through a by-value
  copy (mov eax,ecx; mov ecx,[edx+off]; test ecx,ecx) is the object's inline setter called with the
  member just written re-read: self->gaitMode = ev->value; ctl->setTargetMode( self->gaitMode )
  (ssSetChatterSubjectAndTaskTarget, MATCH)

- a member address kept in a callee-saved register across a whole constructor where the original
  recomputes the lea at every use (and deleting any one use gives the original) is a register-
  candidate tie, not a use count: every inline temporary in the function is a candidate, a tie in
  weight goes against the hoisted address, so look for an inline the function expands (here the
  operator= of a record copied twice) that has too few temporaries. A flags word typed Int32 where
  the class is a BitSet32 (double store at +0 in the record ctor, a hand-written (f & ~bit) | (on ?
  bit : 0)) was the cause: BitSet32 conversion and operator= add the temporaries. Test: make the
  inline lighter (void operator=) and see the threshold move by one. (SimCameraOrbit ctor
  0x004048fc, 227 -> 292, 1092 -> 1052 bytes)

- this (or a parameter) in a callee-saved register where the original keeps it in ecx, in a small
  function whose last use of it is `((T *) manager->findObject( id ))->method();`: two calls in one
  expression make it live across the first; the original has two statements, `T *obj = (T *)
  manager->findObject( id ); obj->method();`. Test: drop the outer call and see the register move.
  (PlayerPacketStreamClient::seekOrEndPlayback 0x0041b29c, 20 -> 28)

- this spilled to [esp] at entry and reread at every use, the original never using ebp, where ours
  gives this a register and pushes a loop cursor to ebp: two consecutive container loops share ONE
  iterator (`SimContainer **it;` then `for( it = list.begin(); ...)` twice), whose summed weight
  outranks this; then a scratch rotation (object in eax, value in ecx, ours the reverse) in a loop
  that stamps `( (Vehicle *) (*vec)[ i ] )->field = g;` is a named block local `Vehicle *v =
  (Vehicle *) (*vec)[ i ];`. (DummyScopeObject::buildScopeAndCameraInfo 0x0041be28, 195 -> 344)

- a walking pointer biased into a record (lea ebx,[base+j*12+0x24], then [ebx-4] for the field
  before it, add ebx,0xc beside inc [j]) with the index itself left in a frame slot although edi is
  free, and a second pointer computed in edx then copied (lea edx,..; mov ecx,edx) for a fixed index
  -> neither pointer is a local: the source indexes the array (path->records[ j ].progress,
  path->records[ current ].progress) and the pointers are the compiler strength reduction and hoist;
  the array base must be the typed PARAMETER (a local copy of it takes a register), and the absolute
  value is a macro Abs(x) ((x) > 0 ? (x) : (-(x))) (Tribes simMapCanvas.cpp) evaluating the
  difference in each arm. (ssFindNearestWaypointAhead 0x00427478, 45 -> MATCH, 240 -> 228 bytes)

- the third expansion of an inline in a big switch spilling one of its two pointer temporaries (the
  copy source in eax, the operator-= reference in a slot) where ours spills both or, hand-written,
  folds the offset -> the arm IS the inline (faceTarget()) and the function has one register
  candidate too many: it was a free function with `SSAiTaskOwner *task = (SSAiTaskOwner *) t;`; as a
  member (this, no local) the cut-off falls where the original has it. Test: delete the other
  expansions in ssm try --combine and watch the arm take registers.
  (SSAiTaskOwner::updateManeuverStateAndTarget 0x0042ca8c, 704 -> MATCH, 3460 -> 3456 bytes)

- a never-read fastcall parameter spilled at entry (`push ecx; mov [esp],ecx`), a loop local one
  register later than its weight says (EBX for ECX) and a shared `array` load in the parameter's
  register -> the parameter is mentioned ONCE, inside the loop, in the conditional arm that returns
  (not at the top, not after the loop's call: a trailing mention decides the outcome alone, so test
  positions without it). `bcc32 -S` with the project flags prints `?live` comments naming every
  register's variable, @temps included: read the allocation instead of inferring it
  (lessons/registers.md, "The allocator"). (registerOrReplaceEntry 0x0041a52c, ssMountableTypes.cpp,
  24/42 -> MATCH)

- freeCells (0x004d85d4): the inline Resource::unlock()s object pointer outranks `this` in the
  original (this EBP, &item->bitmap EDI); `item->bitmap = NULL;` (operator= over _unlock) reproduces
  that allocation but not unlock()s body; dropping unlock()s `ms` argument in the header changed
  nothing. An inline body, not its parameter list, decides how much its `this` weighs.

- inline temporaries in slots in one loop and in registers in another (a "cut-off" over EAX/EDX/ECX
  temporaries: `mov [slot],r; mov r2,[slot]` round an inline argument here, a plain register there),
  every instruction otherwise equal -> the control shape of tests that compile to the SAME jumps
  decides it, function-wide. Herc::processCollision 0x004a32f4 (twin of the Tank, 664 layout ->
  MATCH): (1) three `if( c ) continue;` before a block against one `if( a && b && c ) { block }`: as
  continues the block inline operands took registers and three temporaries two loops earlier lost
  theirs; (2) `if( !a && b && !c ) { once-block }` against `if( a ) continue; if( !b ) continue; if(
  !c ) { .. }`: the three-way && (and three continues plus a bare block) left two pass-1 temporaries
  in slots; two guards and a one-test block match, and so do `if( !a ) if( b && !c )`, `if( !a && b
  ) if( !c )`, three nested ifs. Locators that pointed there: deleting one inline expansion
  (`lVelocity += away`) or lowering one named local (`haveUpNormal` from 20 uses to 12, `limit` from
  18 to 9) admitted one more temporary, while lowering its neighbours (`areaDone`, `scale`,
  `seenOne`) did nothing and raising `type` did nothing: not a count and not a rank against one
  rival. What was inert: braces round loops, `Int32 k;` outside the for, nesting the first test of a
  loop body instead of `continue`. So before weights: for each `if` chain whose jumps all go to the
  loop increment, try the && gate, the continue chain, and the splits between them (ssm try
  --variants with one block listing the forms).

- `add ecx,edx; mov edx,ecx; add edx,0x1c; push edx` (an element address copied, then the field
  offset added to the copy) where ours adds in place and then copies -> the element is a named
  reference and the field is read from it in the argument: `const TS::Material &baseMaterial =
  base->getMaterial( i ); stricmp( material.fParams.fMapFile, baseMaterial.fParams.fMapFile )`, not
  a `const char *baseFile = ..getMaterial( i ).fParams.fMapFile;` local
  (ESShapeInstance::shapeHasTextureOverride 0x004be720, 55/56 -> MATCH)

- `this` kept in [ebp-4] and reloaded at every use (26 uses), a single-use parameter and one loop
  counter in EBX, the other loops counters in slots, and a bool argument computed into BL BEFORE the
  call that yields the callee object (`mov al,[byte]; test al,al; mov eax,[this]; setne bl; and
  ebx,1; ..call getGroup; mov ecx,ebx; mov edx,[i]; call setSlot`) -> ONE function-level `bool`
  assigned from each byte and passed on: `inGroup = inFirst; group( 0 )->setSlot( i, inGroup );
  inGroup = inSecond; ..` (six assignments in two loops). Its loop mentions outrank `this`, which
  then has no register; block-scoped variables whose scopes do not overlap it (the first loop
  counter, a parameter) share its register. `setSlot( i, inFirst != 0 )`, a bool per byte and one
  shared loop counter (a look-alike: 401 of 465 by layout, but the frame has two counter slots) are
  not it. Read the frame for which counters have slots before sharing them. (Vehicle::read
  0x00482994, 193/465 and 70 bytes short -> MATCH)

- a pointer local kept in a stack slot with its DEAD store kept (`call findObject; mov
  [esp+0x10],eax`, never read) beside a heavily used pointer reloaded from its slot at every use
  while a callee-saved register is free -> their address is taken somewhere in the source (an inline
  with a `T *&` parameter, a reference binding): an unused `T **at = &x;` as a LOCATOR reproduces
  frame, stores and reloads at once (ssChooseUnoccupiedDropPoint 0x0048cdd4, 130 -> 217 of 233; the
  natural form is not found, so it stays DIFF). And `lea r,[temp]` BEFORE the two dword copies into
  an 8-byte temporary passed by const reference is an inline returning the struct by value (the
  hidden result address is bound first), not `T( local )`.

- `mov edx,[field]; sub edx,ecx; mov ecx,edx; add [slot],ecx` (a difference computed in one
  register, copied into the register of a local that just died, then added) -> the local is
  reassigned: `w = m_columns[ i ].width - w; delta += w;` (a new `Int32 change` local or `delta +=
  width - w` gives other registers). A guard `if( last - first - 1 > 0 )` whose operands load into
  the other registers -> a named `Int32 count = last - m_dragColumn - 1; if( count > 0 )`. Together
  they flipped delta to a slot and w to ECX (GuiFancyList::dragFixedColumn 0x004fac30, 108/163 ->
  MATCH)

- an array walk formed `mov ecx,[this+arr]; shl edx,2; add ecx,edx` in the original against ours
  `shl edx,2; add edx,ecx` / `add ebx,[this+arr]` (the index temporaries in other registers, the
  same instructions otherwise), with a named `const Int32 pair = e->pairIndex; if( pair != -1 ) e->x
  = tbl[ pair ].y;` -> no local: `if( e->pairIndex != -1 ) e->x = tbl[ e->pairIndex ].y;` (the
  second read is CSE`d, the code is the same; only the temporaries move) (Damage::refresh
  0x00463a0c, 33/46 -> MATCH)

- two pointer locals with swapped callee-saved registers where one is `ls = new T; member = ls;
  mgr->addObject( ls );` -> write it as Tribes does, `member = new T; mgr->addObject( member );`
  (the stored value is reused for the argument, the local loses three mentions)
  (SimTed::newLandscaper 0x006674ac, 61/76 -> MATCH)

- a pointer local `SimInputEvent *event = &binding->event;` used for three calls where the original
  computes `lea esi,[edi+0x3c]` itself -> no local, `&binding->event` written at every use: the
  compiler CSEs the address into ESI on its own, and the argument order then follows the source (edx
  before the map chain). Each use alone was worse (+9 on one call lost the ESI reuse); all three
  together matched (GuiActionList::rebindInputEvent 0x00507e44, 135/160 -> MATCH; a grid over the
  three sites found it)

- a tie between a loop variable and this (alloc --solve "they tie, X was counted first") broke by
  `if( c < n ) start += step; else break;` for `if( c >= n ) break; start += step;`: the advance
  becomes the statement an if controls (halved weight), same code.
  PlayerManager::sendScoreboardColumns MATCH.

- parameter weights inside nested ifs are tiny (each level halves); --solve "wC must rank below wA:
  0.62" was `if( writeFlag( a ) ) { if( wA || wB ) {..} }` -> `if( writeFlag( a ) && ( wA != 0 || wB
  != 0 ) ) {..}` (right side of && at the if statement weight, one halving fewer for the block), the
  unpack twin writes it that way. ssPackOptionalQuantizedFields MATCH.

- `alloc --rewrite SPEC` is MATCH (a table proven: "x must outrank y", "one entry more above z") but
  no single shape rewrite moves the score: each weight-only rewrite (an else after an arm that breaks,
  `if( c ) work; break;` as `if( !c ) break; work; break;`, a dead `= 0`, a loop form, a declaration
  moved) compiles to the same object alone; the match needs two to five together -> `ssm alloc FILE
  NAME --source --target-from-rewrite SPEC` (or `--target 'x>y'`) combines them by the model and
  compiles the best, then adds one rewrite at a time (a branch sense the model cannot see).
  ChatPlugin::consoleCallback (this>argc: Say's break test + flushChannel's `else delete event;` +
  its arms swapped), Damage::repair (remaining>link: the else-if + the locals in place) MATCH that way.
- `alloc --scratch` "one request fewer since the last restart" where a candidate's callee-saved restart
  ({ESI}, a new round) sits a few requests before: the same requests in another order (the verdict now
  says so). `Int32 t = a; t -= b;` asks for t first and b's scratch EAX after; `Int32 t = a - b;`
  evaluates b first and loads a into t's register last, so one request fewer counts after the
  restart. HudMtrRadar::HudMtrRadar MATCH (86f7ef4f, inside the same-file inline chordSquared:
  `--shapes splitasgn` rewrites inside inlines the function calls).
- a never-read register parameter homed at entry (`push ecx; mov [esp],ecx`): with weight 0 only an
  address or `-r-` homes it; a bare mention homes it only when no callee-saved register is free for
  it (MapViewDelegate, palette in ESI); InputConfigDelegate (ESI free) needs the address. No natural
  source found (reference/BCC32-ALLOCATOR.md, "A register parameter with a home").
- the same home with NO code of its own is, in bcc32's front end, only a DROPPED or DEAD address or
  reference to the parameter (read out of the compiler, every 0x37 address-node site:
  reference/BCC32-ALLOCATOR.md, "Every address node"): `&p;`, `(T *&) p;`, a never-read `T *&r = p;`,
  an expanded inline that names its reference parameter and drops it (`template<class T> inline void
  unused( const T &t ) { t; }` with `unused( p );`: MATCH on InputConfigDelegate). An empty inline, an
  unnamed parameter, a base-converting bind (`SimObject *const &` from `Control *`), `(void) (T *&) p;`
  and `1 ? (void) 0 : ..` do not mark; a const-qualifying bind does; `if( false )` bodies and code after
  `return;` are compiled and do mark. These are stand-ins: never commit one; the owner rules.
- a pointer or reference PARAMETER reloaded from its home for each member read (`mov eax,[esp]; mov
  edx,[esp]; mov ecx,[esp]`): the parameter is an address-taken POINTER. A `const T &` parameter can
  never be marked (its own record has no address in C++; `&p` is its value): the signature was `const
  T *p` (ssProjectilePointVisibleToLocalView: MATCH with `const Point3F *point` and its address taken).
- `alloc --table` shows a GLOBAL (a struct, an array, a scalar) above the cut with no register: its priority is `count / 2 - 3` whatever the declaration (extern, defined here, `static`, a namespace, a static member, a class with a constructor, `const`, `volatile`, `__declspec`: one halving, never two; reference/BCC32-ALLOCATOR.md, "Priorities and the sort"). Only fewer MENTIONS lower it: one per member store, through an inline or not; a whole-struct assignment to a member (`g.bounds = copy;`) is one where two field stores are two. ESCSDelegate::onConnectionAccepted (gServerSettings, 17.01 -> 5.51): no declaration helps; the entry too many was elsewhere (next but one line).  [2026-12-09 rec3 research]
- `alloc --table` shows `@tempN` entries made while counting, weight twice a block weight, inside the cut with no register (`-`): common-subexpression temporaries (a value read twice with no call, store to its base or jumped-to label between, reference/BCC32-ALLOCATOR.md, "The expression list"). Every inlined `BitStream::readFlag` makes one (`bitNum & 7`, `bitNum >> 3`), whatever the caller writes around it, and so did the original: do not chase them as the extra entry. ESCSDelegate::onConnectionAccepted: three, inherent.  [2026-12-09 cse research]
- `alloc --cut` says ONE ENTRY FEWER and every uncoloured entry above the cut (a global, `this`, a local object, `@temp`s) is used by the original as by ours: two COLOURED locals of ours are one variable there. Look for two entries in the same register whose uses never overlap, first the loop counters: `int k` for some loops and `Int32 i` for the others is one `i` (ESCSDelegate::onConnectionAccepted, 547 -> 689 of 689 once a new global entry had made the table one too long). `--cut`'s merge pairs do not list them when their loops interleave (k, i, k, i): try it by hand.  [2026-12-09]
