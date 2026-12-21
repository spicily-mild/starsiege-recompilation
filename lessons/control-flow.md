# Control flow and statement shape

Headings: Conditions: && against nested if, || joins · Flag tests · Early returns and else · continue ·
Ternaries · Loops · switch · Jump threading and dead code · Arithmetic shape · Statement order

## Conditions: && against nested if, || joins

- Different registers after an early test -> `if( !p ) return; ...` against `if( p ) { ... }`;
  nested `if`s against one `&&`; `else if` against a second `if`. (animationParamsChanged;
  findNearestContainerForTask; findGroundHeight)
- A member read twice where the original reloads it (`mov edx,[m]; test; mov ecx,[m]`) -> nested
  `if( m ) if( m->x == .. )`, not `&&` (`&&` CSEs it). The reverse, one register kept for the local
  a nested `if( a ) if( b ) x = ..` sets, or a pointer re-read for each of `if( i == 0 ) { if( n )
  .. }` -> `if( a && b )`, `if( i == 0 && n )`. (Vehicle::pickBestTarget, GuiVehCustController::onMessage,
  Vehicle::applyAreaEffect 179 -> 202)
- A member read twice inside one `+` that the original reads once (`mov edx,[esi+K]; fld [edx+a];
  fadd [edx+b]`) -> the sum is in the same condition as the earlier `&&` test: `if( !( d < p->a || t
  && t->id == id && p->a + p->b > d ) ) continue;`, not three ifs. (Vehicle::pickBestTarget)
- A field the original reloads for the next test where ours keeps it in a register -> the earlier
  tests share one return label: join them with `||`, `if( !flags.test( X ) || !( dist > def->arm ) )
  return; if( dist > def->range ) return;`. Borland drops common subexpressions at the join.
  Nested ifs, else-if and one three-way `||` do not do it. (ssSSComputeTargetRangeAndBearing)
- An `||` whose first operand jumps straight into the block while the later ones build a bool
  (`mov ecx,1` / `xor ecx,ecx; test cl,cl`) -> the later operands are one bool inline at the site:
  `if( !isLocallyOwned() || aimDriven() )`; look for it in a sibling class. An early return built
  from the same test (`bool driven = a || b; if( !driven ) return;`) is that block form too.
  (Flyer::applyGroundedMovementSnapshot, updateAirborneMovementState, stepMovementAndCaptureTransform;
  Herc/Tank have the same `aimDriven`)
- `if( a ) { if( b ) return true; } return false;` and `return a && b;` compile differently in a
  function with a destructor: `return root->findLOS( ... ) && info.object->getId() == id;` gave the
  single shared cleanup tail. (ssIsTargetInLineOfFire)
- `||` against `&&` after `strnicmp`: read the `jne`/`je` after each call. An original's bug (an
  `||` that always errors) is written as shipped. (ShellOpenPlugin::consoleCallback)
- Operand order of `==`/`!=`/`>` changes the code (`SS_CAMPAIGN_SQUAD_SLOT_COUNT > j`, `while( split
  > text && .. )`: `cmp ebx,esi` against `cmp esi,ebx`); `if( ref != 0 ) a; else if( name ) b;` not
  `== 0` first; the positive arm first (`if( entry ) return a / b; return 0.0f;`).
  (ChatDispatcher::splitLongChatMessage, ssPdHasEntryWithCode, GuiChatRecieve::load)
- A two-key sort comparator with a tie tier: the tiers share one `equal` bool kept in memory
  (`equal = order == 0` reassigns it), the key compare written flat, the "either has a name" branch
  as the `if` and both-null as the `else`. (GuiActionList comparator)
- A one-case `switch( msg )` gives `sub reg,imm; jne`; `if( msg == K )` gives `cmp`. (GuiEncyEntry)

## Flag tests

- `test reg,MASK; jne` straight on a type dword, no `setne` -> `if( obj->getType() & MASK )`;
  `getType().test( MASK )` materialises `setne; and 1`. Use `.test()` only where the original has
  `setne; and 1`. (SSAiTaskOwner::shouldReact, ssSetNotifiedRefs_i003)
- `setne al; and eax,1; test eax,eax; setne al; and eax,1; mov [m],al; test al,al` in eax where ours
  uses dl -> the assignment is its own statement: `grounded = (bool) flags.test( 0x80 ); if( grounded )`,
  not `if( ( grounded = ... ) )`. A flag latched from a just-stored target where the original copies
  the pointer (`mov edx,esi; mov eax,edx`) -> two statements: `t->target = x; t->flag =
  t->target->getType().test( B );`. (Flyer::integrateMovementStep, SSAiTaskOwner::setTargetObject)
- `lea this+0x48` taken before the condition is evaluated -> no bool local: `type.set( BIT,
  weaponArray != 0 && f( weaponArray ) != 0 );`. (Herc::advanceAimingObjectTick)

## Early returns and else

- A usage or not-found message at the end of an arm -> `if( ok ) { ...; break; } message;`. At the
  start -> `if( !ok ) { message; break; }`. An extra or missing `jmp` after a `return` tells which.
- A dead `jmp` after a block that returns on every path (to the next label or the epilogue, not the
  final `xor eax,eax`) -> that block has an `else`: `if( c ) { ..; return; } else if( d ) { .. }`,
  `else return 0;`. Count them in `ssm diff --layout`. Dropping such an `else` is a fix elsewhere
  (ESCSDelegate::serverPingTimeout). (Flyer::updateGroundNavigationState, ssAiPlanApproachWithLineOfSight,
  ssAiClassifyTargetVisibility)
- A call result copied to a callee-saved register (`push edi; mov edi,eax`) used only in `if( x &&
  x->f() )`, the original keeping it in eax -> `if( !x || x->f() != K ) return;` with the body
  un-nested. (readInputModifierFlagsFromDialog, buildInputConflictMessage)
- A `Resource` test whose `operator bool` the original keeps in dl (`xor edx,edx / mov edx,1 / test
  dl,dl`) -> an early return `if( !(bool) m_font ) return;`, not `if( (bool) m_font ) { .. }` nor
  `bool loaded = m_font;`. (GuiEncyEntry::drawFontTextAtIndent, GuiScanxEntry::drawDateAtIndent)
- Switch arms ending `call; jmp Lshared` with one shared `mov al,1` after the default arm (ours
  repeats it per arm) -> the arms `break` to one `return true;` after the switch; an early `return
  false` in nested ifs inside a case -> `break` to the final `return false`. (Herc::processEvent,
  ShellMusic::processEvent)
- A store on both paths -> `if`/`else` assignment; one store -> `?:`. `Int32 width = 16; if( c ) {
  ..; width = 32; }` against the original's `mov edi,0x20 / jmp` over `mov edi,0x10` -> `Int32 width;
  if( c ) { ..; width = 32; } else width = 16;`. (ssPackPosition)

## continue

- A probe hit on a variable tested in two consecutive `if( .. ) continue;` -> one `continue` joined
  with `||`: `if( ( desc->allowed & e->typeBit ) == 0 || desc->sizeClass < e->sizeCode ) continue;`.
  (Vehicle::inspectWrite)
- An arm that ends in `continue;` followed by `if( c ) continue;` and a tail -> `if( p->solved ) {
  ...; n++; } else if( c ) { tail }`: the continue chain counts one mention fewer.
  (ssSSUpdatePartCentroid)

## Ternaries

- `mov edx,BASE; test c; je; add edx,2` -> `!c ? BASE : BASE + 2`: Borland loads the first constant
  and adds the difference when the condition is false; `c ? BASE + 2 : BASE` gives `jne` over `add -2`.
  (GuiScoreList::buildColumnsFromPrefs)
- A clamp as `fld x; jmp; fld m; fstp x` (a ternary store) -> `x = x > m ? x : m;`, not `if( !( x >
  m ) ) x = m;`. (Tank::updateGroundLocomotionState)
- A call result copied into a callee-saved register (`mov edi,eax; test edi,edi`) used only in the
  next statement -> a ternary initialiser `T x = p ? f( p ) : k;`; an if/else assignment leaves it in
  eax. (Vehicle::createGhostRefRecord)
- An if/else assigning one pointer, the original keeping it and `this` in each other's registers ->
  one ternary store `obj = c ? (*set)[ index ] : 0;` (one assignment, less weight). (Flyer::pickPatrolDestination)
- `fld [eax+0x5c]; ... jmp Lshared` where our branches each call the same setter -> one call fed by
  a ternary: `bar->setStatBarValue( 1, c ? min( .. ) : f()->x )`. (updateVehicleStatsDisplay)
- A ternary arm leaving `0.0f` on the FPU (`fld ds:0.0; jmp join`) -> an inline returning float, or a
  member inline latching through `bool &` (`inlines.md`); a comma expression matches but is not the
  original's form. (ssAiGetOwnerSpeedAndClosingRate, Tank::updateGroundLocomotionState)
- A ternary with the wrong sense can hide under a matching layout: read the jumps.
  (Tank::integrateSteeringAndHeading: `gSS != 0 || started == 0 ? 0 : steer`)

## Loops

- Loop test at the top with a jump back, or a `mov` placed differently in the prologue -> `while`
  with the iterator declared before it, against `for`. `for( int k = 2, n = 0; ...)` differs from the
  same variables declared before the loop. (OrderAttack::accept; DatPlugin newFormation)
- `cmp esi,edx; je Lexit` at the top of a backward loop, every failed test jumping back to the load
  before it -> `for( i = end(); ; ) { if( i == begin() ) break; i--; ...`. (GuiTabList::findHitControl)
- A retry loop with `inc [i]; mov eax,[i]; cmp eax,3; jle BODY` at the top, the exit code falling
  through -> `Int32 n = 0; for( ;; ) { if( ++n > 3 ) { restore; return; } body }`. (SimCameraFly::integrate)
- A `jmp epilogue; jmp loop-top` pair of dead jumps after the last call -> the code after the loop
  belongs inside a `for(;;)` with early returns, the flag initialised once before the loop, the inner
  test an early `return` (the if-block form drops both jumps). (GuiActiveList::onKeyDown)
- An index dead after its test -> `for(;;) { Int32 index = ...; if( index == -1 ) break; .. }`.
  (Tank::initializeCockpitNodes)
- Two unrolled copies of a loop body (`lea eax,[this+0x268]` then `+0x290`, no counter) -> two
  statements with literal indices; unrolled stores in an odd order are written out in that order.
  Literal indices for columns 0 and 1, then a running `column++`. (HudMtrDamage::onAdd, HudLayout ctor,
  GuiServerInfoList::onAdd)
- `a[i + 1]` in a loop becomes a walking pointer; a hand-written `p++` does not match it.
  `x[--i]` inside the index gives reload, `movsx`, `shl`, `add`; a separate `i--;` does not.
- **A stepping pointer beside a counter: the compiler's or the programmer's?** bcc32's `-Ov` turns `a[ i ]`
  (any element size, `a[ i ].f`, `a[ i + 1 ]`, a member or global array) in a `for`/`while` loop into a pointer of
  its own (reference/BCC32-ALLOCATOR.md, "Loop strength reduction").  `bin/ssm diff FILE NAME --class` applies
  1, 2, 3 and 5 to the original's loops (and ours where they differ) and says which; it says nothing where it
  cannot read the loop.  Read the original's loop:
  1. no counter beside the pointer (a test `cmp p,end`, `cmp byte [p],0`) -> the programmer's: bcc32 never drops
     the counter;
  2. a `do { } while` loop -> the programmer's: bcc32 never reduces in a `do` loop;
  3. the pointer is used after the loop, carried into the next loop, passed as an argument, or compared -> the
     programmer's (an address used as a value, `g( &a[ i ] )`, `T *c = &a[ i ];`, is never reduced: that is
     `lea eax,[esi+4*ebx]` or `shl/sub/shl` every pass);
  4. the step is not a constant per counter step (`i += k`, `a[ i * w ]`, `a[ y >> 2 ]`), or the base is re-read
     after a call in the loop (`o->ptr[ i ]`), or the counter is a member -> the compiler cannot: the programmer's;
  5. otherwise, if the pointer is set up after the counter's `xor i,i` (in the pre-header, before the guard
     test), starts at the first field the body reads (`add eax,0x18`, `lea edi,[eax+0x410]`, reads at `[r]`,
     `[r-4]`), and is stepped by `add r,size` right after `inc i` (one `add` per array, the last-mentioned array
     first, one after each `i++` if there are two) -> the compiler's: write `a[ i ]` with a plain counter.  A
     programmer's `p++` in the body steps before `inc i` (`add eax,4; inc ecx`); only `for( ..; i++, p++ )` gives
     the compiler's order, and then `int *p = a;` sits before the counter's `xor`.
  Ranking: the compiler's pointer is an unnamed temporary at `2 (1 + 4 x accesses)` against the counter's `1 + 4 x
  (2 + other uses)`: with one access it outranks a counter used only to count (lower callee-saved register), and
  ranks below one that is also a value.  (readQuotedField, inspectRead, updateAndReapEntries,
  ssAddVehicleQuotaAtTier, drawHeaderCell: compiler's; ProfileDelegate::onMessage, GuiPilotSummaryCtrl::load,
  HudDlgChat::onKeyDown: programmer's, rule 1)
- `shl eax,3; sub eax,esi; shl eax,2; add eax,ebx; add eax,K` every pass and a slot holding it -> `T *c = &a[ i ];`
  (an address as a value, not reduced); the slot is the colouring's choice, not the pointer's form.
  (Navigation::buildNavigationGrid)
- A nested search loop reading `cells[ row ][ col ].object` into a local before the test spills
  `this` -> test the member first and declare the local inside the `if`. (GuiActiveArray::findLastOccupiedGridCell)
- A loop-invariant array copied after the loop's pointer setup -> it is declared inside the loop.
- A `cmp` scheduled above the store before it -> a local declared at the top of the loop body;
  declare it after the store, where it is first used. (Navigation::createNavGridCells)
- Set iteration is `for( SimSet::iterator itr = set->begin(); itr != set->end(); itr++ )`.

## switch

- Arms of a `switch` in another order -> case bodies are laid out in source order. `ssm diff --arms`
  says where the order breaks; the call sites in order (`ssm target`) or the jump table's index
  bytes give the original's order. Source order, not enum order (`LoadSky`, enum 4, is the last
  case). (HercPlugin::consoleCallback 800 -> 1632, ssControlAxis 90 -> 171, SkyPlugin::consoleCallback,
  GuiScrollCtrl::getMouseCursorTag)
- A delegate's `onMessage` with helpers (`onJoinGame`, `refuse`) the original lacks -> one switch,
  refusals as `R; break;`, arms in source order as the code sits. (WaitRoomDelegate::onMessage)
- A missing `break;` after the last `case` changes register weights with no change in code.

## Jump threading and dead code

- A jump threaded or not after an inlined `strcmp` in a loop -> the `if`/`else` shape of the block
  around it decides, not the comparison: `if( i + 1 < n ) next = i + 1; else next = i - 1;` against
  `next = i + 1; if( next >= n ) ...`. Grid the block's if/else forms. (GuiServerList::removeServerListEntryByName,
  GuiPhoneList::removeStringPairEntry, ESCSDelegate::serverPingTimeout)
- A function longer by one block, right after a `return` -> Borland compiles code after a `return`;
  Tribes' text sometimes has dead statements the shipped source lacks: delete them. The reverse also
  occurs: the twin's dead `if( nextMovementMode == 2 ) ;`. (TS::Camera::testVisibility, Herc::updateRateScaledSeq4B)
- A score that will not move in a region with a stack offset just after `add esp,-8` can hide a
  real logic error: read the operands, not only the shape. (renderAiDebugOverlay: `cell >> 1`)

## Arithmetic shape

- `fld c; fsubr x` -> `x -= c`. `fld x; fsub c` -> `x = x - c`. Compound ops (`dmg -= share;`,
  `over /= x;`, `acc /= level; return acc;`) give `fsubr`/`fdivr` and the store-reload of a return.
  Rules `minus-assign`, `assign-expanded`. (ssAiManeuver; SSShieldRecord::absorbDamage)
- `p = p + d` where the original writes `p += d`: the operator+ temporary moved the whole function's
  budget. `x = a + x` against `x += a` swaps which reference takes edi/ebp. (SimStarField::render 622
  -> 675, Vehicle::alignToTerrainHeading)
- `lea ecx,[ecx+ecx*2]` or operand load order in a product -> the factors in another order: `pad * 3
  * 2 + x`, not `2 * pad * 3 + x` or `6 * pad`; `p.x = d * p.x` against `p.x * d` is `fld` order.
  An inline computed before the plain factors where the original computes them first -> `servos *
  clamp( x ) * rate()`, not `clamp( x ) * servos * rate()`. (HudDlgObjectives::setCanvasMeetsMinimumResolution,
  Herc::updateAimingLocomotionStateA)
- `add ecx,4; add ecx,ecx; add ecx,6` where ours folds into `lea` -> a shift: `( ( h + 4 ) << 1 ) + 6`.
  (GuiAddrList::onWake)
- `add DWORD PTR [slot],0x0` -> a zero-valued constant added in the source (`y += K` with `K` 0);
  Borland does not fold `x += 0`. (GuiIRCActiveTextFormat::onRender)
- A swapped `cmp` and `add` order -> two statements: `index = a * 9; index += choice;`.
  (HudMtrCommand::handleCommandMenuTarget)
- `a = b = c = 0` stores from one register.
- `lea edi,[eax-1]` after a call where ours has `mov edi,eax; dec edi` -> the call's result is a named local:
  `Int32 length = strlen( buf ); for( Int32 i = length - 1; ..`.  `x - k`, `x + k`, `a + b` into another register
  is a `lea` only when the operand is a register candidate; a call's result or a loaded value is copied, then
  `dec`/`add`ed.  (GuiFancyList::drawHeaderCell)
- `lea r,[x+x]` -> `x + x`; `mov r,x; add r,r` -> `x * 2` or `x << 1` (those two are the same).  `( h + 4 ) * 2 +
  6` folds to `2h + 14`; `( ( h + 4 ) << 1 ) + 6` does not (three instructions).
- `dec x; jge` -> `x < 1` with x dead after it; `test x,x; jg` -> `x <= 0`; `dec; test; jge` -> `x - 1 < 0`;
  `dec; jns` -> `--x < 0`.
- What folds and what shows, integer and float: the two lists at the end of "Expression folding and instruction
  selection" in reference/BCC32-ALLOCATOR.md.  Do not try spellings from the "does not show" list (`x << 1` for `x
  * 2`, the order of integer constant factors, `x += 1` for `x++`, integer `x = x + d` for `x += d`).

## Statement order

- Statement or declaration order unknown -> `ssm try --permute FIRST-LAST`. A zero store from
  `vector.clear()` in another register -> the clear before a pointer local's initialisation.
  (ESCSDelegate::ssBuildConnectPacket)
- Stores into a stack object keep source order; so does a mem-initialiser list. `T p = expr;` folds
  offsets, `T p; p = expr;` shares the base address.
- A function-scope counter reused by a later loop reorders the clears at a loop's start: give each
  loop its own `for( Int32 x ...)` (`registers.md`). (Navigation::createNavGridCells)

- an if whose early-return arm (a store, then return) the original lays out LAST, after the fall-
  through's ternary store -> one if/else with the condition inverted (`if( a < k || s != w ) x = c ?
  1 : -1; else x = 0;`), not `if( !( a < k ) && s == w ) { x = 0; return; } x = ...;`.
  (ssAiComputeThrottle)

- --probe names x (one more use) on a trailing `if( x ) x->f();` at the end of a function -> `if( x
  == NULL ) return; x->f();` (PlayDelegate::onNewContentControl; esFindMarkerByName: `if( !set ||
  !name ) return 0;` before the loop, not `if( set && name ) { loop }`)

- mov al,1 for return true before a last global byte store, ours after -> drop the object local in
  the statement before: ((T *) find( manager ))->inl( .. ) instead of T *t = ..; t->inl( .. ).
  PlayDelegate::onAdd

- a value load scheduled one instruction early (above a `pop ecx` after a call) in a body gated by a
  flag -> the original wraps the body in `if( flag ) { ... }` rather than `if( !flag ) return;`.
  (StaticShape::refreshStructureScriptHooks, ssShapeObject.cpp; twin Vehicle::resolveScriptNames)

- a near `je` straight to the epilogue where ours takes a short `je` to the next test (function 4
  bytes short) after an inline strcmp -> `if( strcmp( .. ) != 0 ) { ... }` around the tail instead
  of `if( strcmp( .. ) == 0 ) return;`. (ActionCoordinator::activate)

- a member re-read after an if-block that returns on both arms (`mov eax,[esi+X]` again at the join,
  ours keeps it in eax) -> the inner return pair is `if( c ) return 0; else return 1;`: the explicit
  else drops what the compiler knows of registers at the join. (HudMapView::getCurrentOrderType)

- in a loop, a scaled index (`i*29` in edi) kept across a call between two `&&` tests where ours
  recomputes it and keeps the array base -> each test its own `if( c ) continue;`, then the body un-
  nested; the whole `&&` chain or one `||` continue does not. (GuiActionList::linkMakeBreakBindings,
  both loops)

- one of two identical clamps reloads a member pointer before each use where ours keeps it in edx ->
  the operands of that comparison are the other way round (`side.z > lim + 0.1f` / `side.z < -lim -
  0.1f`, not `lim + 0.1f < side.z`); same instructions, different reload.
  (Flyer::computeGroundSlope, MATCH)

- `if( a && b )` against `if( a ) { if( b ) }` decides whether a pointer tested for null stays in
  eax into the following call; Tribes wraps a whole packet reader in `if(isServer) { ... }` rather
  than an early return. (PlayerPacketStreamClient::readPacket, MATCH)

- a guard `if( x ) { if( x == k ) a; else b; }` in a loop compiled with one register variable too
  many (a global cached in a register, y pushed to ebp) matched as `if( !x ) continue; if( x == k )
  a; else b;` (HudMtrShields::updateOverlayBitmap, 61 -> 92 of 92 with a declaration order
  permutation)

- a pointer the original loads for a null test (eax) and loads AGAIN for the next expression (mov
  edi,[edx+0x3c] ; fld [edi+8] ; fsub [edi+4]), where ours keeps the test load in a callee-saved
  register and a pointer local of the function (winner) loses its register: the null test is the
  second operand of an `||` (`if( e->queued != 0 || e->armor == 0 ) break;`), not its own `if`: the
  load in the || is not shared with the statement after it, so the shared temporary weighs less than
  the local. An earlier pass had the || form at 133 against an older body: retry tried: entries
  after other fixes. (SSArmorSubsystemRecord::repairAndBalance 0x0040e89c, 168 -> 228)

- a pointer loaded for a null test and loaded AGAIN for the field read behind it (mov ecx,[p]; test
  ecx,ecx; je; mov eax,[p]; mov dl,[eax+0x20]) in a loop -> two nested ifs with a continue (`if(
  !shape ) continue; if( podEntries[ i ] ) if( podEntries[ i ]->queued ) continue;`), not `if( a &&
  a->queued ) continue;` and not `!a || !a->queued` in the enclosing if: both of those share the
  load. (Flyer::buildQueryRenderImage, 430 -> 432 layout, +4 bytes)

- a member pointer loaded afresh for each of test, deref test and use (`mov ecx,[ebx+0x34]; test
  ecx,ecx; je X; mov eax,[ebx+0x34]; mov edx,[eax]; test edx,edx; je X; mov ecx,[ebx+0x34]; mov
  eax,[ecx]`), no store or call between, where ours loads it once -> the guard is one negated `||`:
  `if( !( !active || !holder || !*holder ) ) { use( *holder ) }` (or `if( !a || !h || !*h ) ; else
  {..}`): each `||` operand and the body re-read the member. `a && h && *h`, nested ifs, `if( !a ||
  !h ) ; else if( *h )`, an inline accessor for the member and casts all CSE it; a ternary `h ? *h :
  0` reloads but leaves `xor edx,edx; test edx,edx`. (SSShieldRecord::updateEnableState 0x004673c8,
  258/284 -> MATCH; two earlier passes tried types and accessors)

- a loop whose test sits at its TOP (`je` forward to a block laid out after the loop body, `jmp`
  back to the test) with two consecutive `jmp`s after that block -> `for( ;; ) { if( c ) { if( end )
  break; step; } else { tail; break; } }`: the else arm break and the loop back edge are the two
  jumps; `while( c && !end ) step; if( c ) continue; tail;` gives a bottom test and a second test of
  c. With `T key; if( p == -1 ) key = a; else key = p;` for a ternary initialiser this took `this`
  and both parameters out of their registers into the original slots (Damage::applyDamageToNodeParts
  0x00464128, 87 -> 154 of 181 layout from those two alone; then an element reference `T &slot = v[
  i ];` in a search loop (no induction pointer), `marks[ j ]` indexed for a walking `mark++`
  pointer, the member read in place for a static inline, `return flag;` with the member typed bool,
  and the frame = declaration order (`Int32 i;` before the pointer, `for( Int32 j` inside) ->
  MATCH). A per-function #pragma option had been tried for this picture: it is control shape.

- a dead `jmp` to the common exit right after a `jmp` to the return epilogue (an `if/else` arm that
  returns, then `break;`) and every later label 2 bytes off -> the usage-error arm breaks, the
  success returns, no else: `case X: { if( argc != 3 ) { con->printf( ..usage.. ); break; } ...;
  return f( .. ); }` (DatabasePlugin::consoleCallback 0x00410848, 69/77 -> MATCH; the layout-blind
  score was already 77 since labels are masked: look at the byte count)

- `if( !s ) continue; for( ; *s; s++ ) ..` against `if( s ) for( .. )`: the same mention counts, yet
  the continue form gave the loop pointer ESI and `this` EDI, the if-block the original reverse
  (WaitRoomDelegate::load 0x005408fc, 136 -> MATCH). The registers.md line calling `continue`
  against an if-block inert is wrong at least here.

- two instructions scheduled one place off round a loop (a zero loaded before the `pop esi` of the
  struct copy that precedes the loop; the last store of the body before `inc ebx; add edi,4`, ours
  after) with everything else equal -> the counter is declared outside the for: `Int32 i; for( i =
  0; i < q.count; i++ )`, not `for( Int32 i = 0; ..` (Vehicle::applyAreaEffect 0x004773b0, 221 ->
  MATCH; `Int32 i = 0; for( ; ..` matches too)

- `this` and every register parameter stored to frame slots at entry and reloaded at each use, a
  local pointer (a table address) in the callee-saved register ours gives `this`, a ternary-
  initialised local and a bool in slots -> two shapes, both needed: `if( a || b ) { if( c ) { .. }
  }` for `if( ( a || b ) && c )` in the inner loop (same jumps; alone 142 of 144 layout), and `T
  cur; if( w ) cur = ..; else cur = -1;` for `T cur = w ? .. : -1;` (WeaponArray::inspectWrite
  0x004981a0, 85/144 -> MATCH; --probe had no hit). The OPEN lines of Vehicle::pullOffPart and
  Damage::applyDamageToNodeParts describe the same picture (new[]/delete[] pair, parameters
  spilled): try these two there first.

- a bool set to 1 in a callee-saved register before a switch of virtual calls (`mov bl,1`), each arm
  `call [ecx+N]; jmp` with no store of AL, the default `xor ebx,ebx` -> the calls return values the
  code ignores: `case 5: cam->processQuery( &q ); break;` and only `default: ok = false;` (ours
  assigned each result and kept the flag in AL). A `(void) flag;` hit is how it showed. Also
  `scopePos = controlObject->getTransform().p;` for three field stores through one register
  (PlayerPacketStreamClient::writePacket 0x0041acdc, 79/122 -> MATCH)

- a list-free loop `mov edx,[head]; test edx,edx; jne` with the body `mov eax,edx; mov
  edx,[edx+next]; mov [head],edx; ... call dtor` (the delete argument copied first, next read
  through the test value) -> `PoolEntry *p;` at function scope, `while( head ) { p = head; head =
  head->next; delete p; }`; the loop-local `PoolEntry *p = head; head = p->next;` coalesces the test
  value with p (EAX, 4 bytes shorter), `while( ( p = head ) != NULL )` copies at the test
  (PoolBlock::~PoolBlock 0x0045d894, 18/32 -> MATCH)

- `this` and a register parameter stored to [esp] slots at entry and reloaded at each use, a member
  re-read through the slot in a loop -> early returns `if( !manager ) return; R *r =
  SimResource::get( manager ); if( !r ) return; ...` instead of nested `if( manager ) { if( r ) { ..
  } }` (same jumps; nested kept this in a register, 32/43 -> 71/76), then a named `const char *name
  = SimTagDictionary::getString( manager, tag );` before `m_res = r->load( name, true );` (the
  Resource address computed after the call) (GuiCompList::reloadCellFrames 0x004ea348, 45/76 ->
  MATCH)

- `if( getBool( .. ) ) return; rest` -> `if( !getBool( .. ) ) { rest }` moved this/list/srv/i into
  the original registers (173 -> 193 of 194); the last `mov edx,esp` / `mov eax,ds:Console` order of
  a getVariable whose result is a loop register variable -> `const char *srv, *port;` declared once
  before the loop and assigned in it (both: the inline-declared pair is one edx-first load)
  (OptionsDelegate::loadPacketRateSetting 0x0053b984 -> MATCH; an earlier pass had tried each alone)

- a `phi` in --flow between the unmodified value and the recomputed one after a clamp (`only
  original: phi( FLOAT2FLOAT( -1 * .. ), FLOAT2FLOAT( (a/b) * .. ) )`) with the same instructions
  otherwise -> the statements after the clamp belong INSIDE its if: `if( -d.z < maxZ ) { d.z =
  -maxZ; len = m_sqrt( .. ); .. d.x *= s / len; }`. The --flow arithmetic hint (`EAX + 0x94` 2 x
  against 3) was a register consequence, not the cause (SimPlanet::load 0x006a4e7c, 309/349 ->
  MATCH)

- a bool kept as a BYTE in its frame slot ([esp]) beside an inline masks pair, with `const
  int`/`bool` locals both failing alone -> two shapes together: `const bool hostile = ..` AND the
  body as `if( m_dot( a, b ) < 0.0f ) { .. }` instead of `if( !( m_dot( a, b ) < 0.0f ) ) return;
  ..` (the early return alone or bool alone were each worse). The sweep chain found the if-block;
  its other two moves (a split declaration, a reordered float) were noise to undo
  (Vehicle::colCollisionImpulse 0x00476810, 327/345 layout -> MATCH)
- control-flow: an arm `if( c ) { A; break; } B; break;` whose condition is an inlined strcmp/stricmp gets the compare's mismatch jumps threaded to the far target (near jcc, +4 bytes each); the shipped `if( c ) { A } else { B } break;` keeps them short to the result's `jne` (ESBasePlugin playSound, -8 bytes, +505 exact).  [2026-12-08 16:08 starsiege-matching]
