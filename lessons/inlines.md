# Inlines and the traces they leave

Headings: Maths · Matrices · Points and rects · Temporaries and struct copies · Events and managers ·
Records and class inlines · Setters and bit sets · Static, member or none · Runtime library · Before writing one

Most DIFFs in game code were hand-expanded arithmetic where the original calls an inline. An
inline's by-value parameters are copied before use; that copy is how to recognise one. Before
hand-expanding anything, grep the class, the record's header, the maths headers and the matched
twin's text (Tank/Herc/Flyer, or Tribes) for the inline.

## Maths

- `fst x; fstp st(0)` after a subtraction, or a float copied then subtracted per component, feeding
  `m_Point3F_len` (the temp's `lea eax,[t]` formed after the first component copy) -> `m_dist( a, b )`
  / `m_distf( a, b )` from `m_dist.h`, or `( d -= b ).len()`. Not a `Point3F` local with `-=` and
  `.len()`, not a helper returning `t -= b`. (ssVehicleFindNearestSetMember, Vehicle::alignToTerrainHeading,
  SimCameraOrbit::update)
- A float `mov`ed to a stack slot just before `fld` and a maths call -> the `m_` wrapper, whose
  parameter is by value: `m_cos`, `m_sin`, `m_acos`, `m_asin`, `m_sqrt`, `m_atan( y, x )`. The raw
  `cos`/`acos` leaves no copy. Keep the argument `float` (`m_cos( ( 90.0f - e ) * 3.1415927f / 90.0f )`)
  so the float overload is chosen. (SimCameraEasy::updateCombat; ssAiManeuver; simPlanet)
- `push imm32; push imm32; call cos` -> a float literal widened to double: `cos( 0.6981317f )`.
  (Tank::processCollisionImpacts)
- `lea ebp,[obj+off]; push ebp` before `m_asm_dot3` where ours `lea`s into eax, or an `esi`->`edi`
  copy of the pointer pushed -> the `m_dot( a, b )` inline: its reference parameter takes a
  callee-saved register. Not the raw call, not a second pointer local. (Vehicle::applyAreaDamageAndImpulse,
  Tank::advanceGroundMovement)
- `a*a < 1e-12` style test -> `IsZero( a )` / `IsEqual( f, 0 )` from `types.h`. `if( !IsZero( k ) )`
  branches directly (`jb`); `if( IsZero( d ) ) return` materialises `setb; and; test`.
  (SimCameraOrbit::update; aiManeuverFiring)
- Hand-written `IsEqual( b[0], a[0] ) && IsEqual( b[1], a[1] )` with the second pointer copied
  (`mov edx,esi`) and the `&&` materialised in ecx -> `Point2F::operator==`.
- `IsEqual` copies that read the member first and the zeros second, the member's address in a
  callee-saved register (`lea edi,[ebx+0x80]`) -> `member == Point3F( 0, 0, 0 )` (or
  `Point3F( 0.0f, 0.0f, 0.0f )`), a temporary on the right; a named `Point3F zero` either side is
  wrong. Rule `zero-point`. (SSAiTaskOwner::setTargetObject, ssAiUpdateFacingFromVelocity)
- Hand-written length, inverse and scale of a `Point3F` with the `lea` of the vector hoisted above
  the stores -> `v.normalize()`. Where the original has the division written out, write it out:
  `const float len = d.len(); const float inv = 1.0f / len; d.x = inv * d.x; ...` (`normalize( 1, len )`
  and `d *= inv` add a by-value slot). (ssSSEvaluateAiSubNetwork)
- Two scalar slots in swapped order around an `m_acos` -> the clamp is the `clampUnit()` inline's
  by-value parameter and the acos result an inline temporary: `float miss = m_sin( m_acos(
  clampUnit( a.x*b.x + a.y*b.y ) ) ) * rlen;`, no named `dp` or `ang`. (ssAiUpdateFacingFromVelocity)
- `fild qword; fmul 2^-32; fmul n` -> `Random::getFloat( max )`. Three `fchs` per component ->
  `random.getFloat( -j, j )` per component. A stack copy of `range` before `_m_muludiv32` ->
  `random.getInt( 0, max )`.

## Matrices

- A 40-byte `rep movs` before `m_mul` (ours: flags, then `rep movs` of 9 dwords, with the vector
  argument bound after the copy and a `push esi`/`pop esi` around it) -> the rotation is a temporary
  in the argument list: `m_mul( *dir, RMat3F( invTransform ), &out )` or `(RMat3F) m`, not a named
  `RMat3F rot = m;`. `static_cast<const RMat3F &>( tMat )` picks the rotation-only overload. Grep
  for other `RMat3F x = <TMat3F>;` feeding one `m_mul`. (Tank::setImpactDirection,
  Vehicle::setImpactDirection, Tank::resolvePlaneContact)
- `m_mul` arguments in registers (`lea esi,[this+off]; lea eax,..; push esi`), or slots holding `&a`
  and `&m` just before the push -> the inline `m_mul( a, b, &c )` with reference parameters, not a
  bare `m_TMat3F_TMat3F_mul` / `m_Point3F_TMat3F_mul( &a, &b, &out )`. The raw form can cascade into
  spills at an unrelated statement. (Vehicle::explode 583 -> 918, Flyer::buildQueryRenderImage,
  ssSSUpdatePartCentroid, ssGetMountWorldTransform)
- A transformed point copied twice after `m_mul` (`[out]` -> `[tmp]` -> the local), the arguments'
  addresses in edi/ebp -> an inline returning `Point3F` by value (`Point3F out; m_mul( p, mat, &out );
  return out;`) assigned to an already-declared local. No shipped header inline found yet; look for
  one. (Vehicle::triggerAreaEffect)
- A matrix row copied field by field into a `Point3F` (`row.x = m->m[1][0]; ...`), and a cdecl
  `add esp,8` deferred past the next statement's first load -> `TMat3F::getRow( 1, &row )`, then
  `m_dot( row, v )`: the inline changes where Borland flushes the pending pop. A field address held
  in a callee-saved register and reloaded into eax before three dword copies into a row
  (`lea edi,[esi+0xcc8]; ... mov eax,edi; mov edx,[eax]; mov [ebx+0x1c],edx`) -> `RMat3F::setRow(
  2, field )`. (Tank::advanceGroundMovement, Tank::computeSlopeAlignedAxis, ssSSEvaluateAiSubNetwork)
- `p` copied first through a pointer in edx, then `RMat3F::makeMatrix`, then `or [m],2`
  (`flags |= Matrix_HasTranslation`) -> `TMat3F::set( EulerF/QuatF, Point3F )`, or the constructor
  `TMat3F pos( quat, p )`; the three statements by hand give another frame. (Herc::updateEyeTransform,
  SimCameraSpline::onTimer, SimCameraFly::integrate)
- A transform chain with locals in frame order A, angles, zero, C, D, E, B -> `TMat3F A;` declared
  first (the default constructor does nothing), `A.set( angles, zero )`, `TMat3F B =
  shape->getTransform( i );` as copy-initialisation (an assignment gives `rep movs` 13) and `m_mul(
  a, b, &c )` for every product. (ssGetMountWorldTransform)
- `lea eax,[cam+0x132]; mov [ebp-x],eax; mov BYTE PTR [cam+0x132],1` after `m_TMat3F_TMat3F_mul`
  -> the file uses the earlier `getTOS`: `#define SS_TS_CAMERA_GETTOS_REV1` before the includes.
  (GuiShapeView::onRender)
- `TMat3F::preTranslate`, `Point3F` operators (`+=`, `*=`, `operator*=( float )` for `up = up *
  thrust` with by-value copies): look in the class before writing field arithmetic.
  `task->nav.altGoal = v; task->nav.altGoal += probe->start;`, not three component stores.
  (Flyer::applyMovementForces, ssAiComputeDistanceToContainerBounds)

## Points and rects

- Each argument of `Point3F( x, y, z )` or `p.set( x, y, z )` goes to its own stack slot first (the
  by-value parameters); `p = Point3F( x, y, z )` and `p.set(...)` are different code. A `Point2I`
  stored straight from two expressions with no per-argument temporaries -> `Point2I pt; pt.x = ..;
  pt.y = ..;`. The reverse, two slots feeding stores through eax and a frame 4-8 bytes too small ->
  no local: `member.set( a - 3, b - 3 )`. Test each point as a grid of `.set` / `=` / fields.
  (findGroundHeight, GuiFancyList::drawHeaderCell, GuiButton::applyControlStateAppearance)
- Two adjacent stores of a `Point2I`'s x and y through the same scratch register (`mov eax,[x];
  mov [p.x],eax; mov eax,[y]; mov [p.y],eax`) where ours uses two registers or loads y early -> a
  whole-point copy (`button->position = pos`, `b = r.lowerR`), not x and y apart. Corner points of a
  `RectI` where the original copies a corner through one register and reloads `lowerR` -> the copies
  declared apart: `Point2I topLeft; topLeft = bounds.upperL;` (an initialised copy lets the compiler
  share loads). Rules `point-copy`, `point-apart`. (InputConfigDelegate::createPageButtons,
  HudMtrTimer::onRender, HudMtrIntDamage::onRender, HudMtrChatRecieve::onRender)
- Halves stored, then the offset added into the slots (`mov [p],eax; mov [p+4],1; add [p],ecx`) ->
  `Point2I p( ( w - textW ) >> 1, 1 ); p += offset;`. (HudMtrCommand::onRender)
- A `Point2I` passed to `drawText_p` built from by-value x/y slots into its own address -> a named
  block-local `Point2I textAt( x, y );`, not fields of a shared local and not `&Point2I( .. )`.
  (GuiCompList::drawCell)
- Each field of a rect copied to a second slot before a constructor call -> the rect was built from
  point pairs: `RectI( Point2I( 0, 0 ), Point2I( w, h ) )` (also inside a `new TS::PerspectiveCamera(
  ... )`); the four-scalar constructor stores once. `RectF r( a, b, c, d )` computes all four
  before storing; `r.upperL.set(..); r.lowerR.set(..);` stores the first pair before computing the
  second. (GuiShapeView::onAdd, onPreRender, HudMtrDamage::onAdd)
- A rect-in-rect test with an inlined `RectI` constructor -> `RectI cell( x, y, w, h ); cell.lowerR
  += cell.upperL;` and each comparison flipped (`cell < bounds` / `cell > bounds`) until the loads
  match. (GuiActiveArray::scrollToGridCell)
- A `Point3F` copied through a pointer in eax then one component overwritten -> `Point3F fwd =
  lVelocity; fwd.z = 0.0f;` (copy constructor), not three stores; `want.set( n.x, n.y, 0.0f )` gives
  the by-value temporaries. (Tank::selectTurnRateBandForAngle)
- A direction built in place (three floats copied, `fld wp; fsubr [t]`, `push t; call normalizef`,
  `fld K; fmul [t]`, `fadd [v]`) -> `Point3F dir = pos; dir -= wp; dir.z = 0; dir.normalizef(); dir
  *= K; vel += dir;`. Not component arithmetic, not `vel += dir * K`. (Tank::processCollisionImpacts)
- A `Point3F` pointer local (`Point3F *side = &task->targetBlock.leadOffset`) used with `normalizef`
  / `*=` / `+=` lets the compiler fold the inlines' `this` copies -> call the inlines on the member
  directly. (ssAiUpdateOwnerRelativeGeometry)
- `Point3F accel = input;` from a `Point3F &` parameter loads through a copy of the pointer
  (`mov eax,edx`); `Point3F accel; accel = input;` loads straight from edx. (ssFlyProjectPoint)
- `ColorF c; c.set();` with no arguments is three zero stores. (TSControl::setupCamera)
- A `Point2I` whose x is stored before y is even computed (ours computes both, then stores, with
  no per-argument slots) -> member stores, `Point2I at; at.x = ..; at.y = ..;`, not the
  two-argument constructor. (GuiButton::drawCheckBoxBitmap)
- At the second point of a rule (`&Point2I( x, y )` or a named `end`) the original takes the
  point's address first (`lea ecx`), gives only y a stack slot and stores x straight in; ours
  stores both straight in or slots both. Cause not found: the matched twin compiles the same
  statement the original's way, so it lies outside the statement. Ruled out: named local against
  temporary, term orders, the colour's type, a named x local, `end( start )` then `end.x`.
  (GuiButton::drawWrappedText, GuiButton::drawMountSizeButton; twin: GuiProfilePack::onRenderCell)

## Temporaries and struct copies

- A temporary built in the argument list (`f( Point2F( a, b ) )`) is built and then copied; a named
  local is not. Two slots copied into a temporary before a `const Point2F &` call -> `Point2F( a, b )`
  in the argument list (its constructor's by-value parameters). (Vehicle::getTerrainHeight;
  `drawRect2d( &RectI( ... ) )` in GuiIRCActiveTextFormat::onRender)
- A zero `Point3F` stored after the pushes of the later arguments -> a `Point3F( 0, 0, 0 )` temporary
  in the argument list. (ssDpPullOff)
- `this` of `Point3F::operator-` stored to a slot just before three `fsub`s, the result built
  straight into the aggregate the next call reads -> the difference is a temporary argument:
  `m_dot( n, a - b )`, not a named `delta`. (Flyer::resolveCollisionSurface)
- A struct copied as one `rep movs` of all its dwords (0xa for an `RMat3F`) where ours copies the
  first member then `rep movs` 9 -> an assignment `RMat3F m; m = src;`: the implicit operator=
  copies in one block, the implicit copy constructor member-wise. (Flyer::resolveCollisionSurface)
- A 13-byte `memcpy` through a `UInt8` array -> a struct copy (`rep movsd`/`movsb`) of the real type.
  A struct returned by value is copied member-wise. (ESBasePlugin::consoleCallback)
- A Point3F stored through its own temporary (three loads to a slot, then to the member) ->
  `linear.velocity = Point3F( velocity );`. (SimCameraFly::integrate)
- `push esi` around a struct copy (`rep movs`) where ours pushes `edi` -> the call goes through an
  inline taking `const T &`; the by-value copy is made from the inline's parameter.
  (Projectile::launchProjectile and both constructors, via `forcePosition( const TMat3F & )`)
- The zero registers (`ecx`/`edx`) used in the other order inside an inlined event constructor
  -> the event is a temporary passed by address: `owner->processEvent( &XEvent( ... ) )`, not a
  named local. Not every site: test each. Rule `event-temporary`. (ssAiComputeManeuverHeading,
  ssAiApplyAttackManeuver; Flyer::unpackUpdate 299 -> 440)

## Events and managers

- A manager stored to a temporary before a lookup (`mov edi,[ebx+0x44]; mov eax,edi` before
  `findObject`) -> the static inline `PlayerManager::get( m )`, `ForceScopeHandler::find( m )`,
  `SimPreLoadManager::get`, `Sfx::Manager::find( m )`, `ChatScheduler::find`. A cached
  `GhostManager::get( manager )` puts the manager in a callee-saved register; `getManager()->findObject(
  GhostManagerId )` does not. (Projectile::onAdd, ChatDispatcher::routeMessage, Vehicle::unpackClientMessage)
- `xor eax,eax; mov ecx,eax` before a `findObject` call -> `T *root = 0; root = findObject(
  manager, id, root );`. (ESBeam; SimCameraOrbit)
- A hand-built event (new, message, `postCurrentEvent` through `[vtbl+0x54]`) with `this` or the
  manager copied to a slot (`push ecx`, `mov eax,ebx`) before the `new` -> `SimMessageEvent::post(
  this, time, msg )`: its by-value notify parameter. (Flyer::postCollisionAreaEffect,
  Vehicle::spawnIntoWorld)
- A hand-built event whose pointer is copied to edx before `&event->address` is taken (`mov edx,eax;
  ...; lea eax,[edx+0x10]`) -> `SimManager::postCurrentEvent( id, event )` / `postEvent( id, event )`:
  the inline's by-value event parameter. `postCurrentEvent( SimObjectId, SimEvent * )` posts with
  `postEvent( event, true )` (+0x50); a bare `postCurrentEvent( event )` is the +0x54 slot.
  (Vehicle::markDestroyed)
- Three by-value pointer stores before a `new` and the event kept in eax through `mov [eax+0x20],edx;
  lea edx,[eax+0x10]` -> a static inline `ScanEvent::post( SimManager *, SimObject *from, SimObject
  *target )`: new, source, `event->address.set( target->getId() )`, `manager->postCurrentEvent( event )`.
  (Vehicle::unpackVehicleState)
- Three stores `pObject = 0`, `objectId`, `managerId` with the third computed into a slot first ->
  `SimAddress::set( id, mgr )`; also `address.set( obj )`, `SimGroup::addObject( obj, name )` (for
  `addObject` + `assignName`). (ssDpPullOff)
- An order event built without touching `eax`, or a target id saved to a slot and the vehicle copied
  into ebp before a `new` of an order record -> the existing inline `ssPostSquadOrder( ... )` /
  `ssQueueAttackOrder( vehicle, id )` (`ssVehicleOrder.h`) with the id written at the call.
  (ssPushOrClearOwnerIds, Turret::addOwner, ssReactToNearbyHostile)
- `mov ecx,[set+0x58]; mov reg,[ecx+edx*4]` -> `SimSet::operator[]` (`(*set)[ index ]`, the index
  copy before the load is its by-value parameter); `getObjectList()[ index ]` adds `shl`/`add`.
  (Flyer::pickPatrolDestination, ssDpPullOff)
- `mov reg,func; call reg` -> a static member function called through an object
  (`SimGui::HudManager::get()->setViewportFlags(...)`). (SimCameraOrbit::processEvent)

## Records and class inlines

- A hand-written static inline over a vehicle for the drive or braking rate (a zero-or-lerp on the
  engine record) -> the record's member inline `subsystemRates.engineRate( desiredSpeed, accel )` /
  `engineRate( speed, false )`. The static one copies the object pointer (`mov esi,ebx`) and moves
  `this`'s register for the whole function. (Tank::updateGroundLocomotionState; Vehicle and Turret
  mount refire twins)
- `-0.0f * rate ... 1 - blend + blend * typeEntry->lossLerpBC` -> `SSSubsystemRateRecord::accelerationAt(
  0.0f )` (`ssSubsystemState.h`). (Flyer::applyMovementForces)
- `mount < mounts.size() ? mounts[ mount ].mount.weapon : 0` against the original's `mov ecx,eax;
  lea eax,[ecx+eax*4]` -> `WeaponArray::itemAt( mount )`; a hand-written bounds test ->
  `vehicle->mountSlotAt( i )`. (ssSNSelectEarliestReadyWeapon, stripDisallowedLoadout)
- Raw offset reads into an engine object (`+0x9bc`, `[+0x6c]+0x10` of a `Net::PacketStream`) ->
  its accessors (`getUpdateDelay()`, `getVC()->getAverageRTT()`). (Vehicle::computeAimSolutionInLocalSpace)
- `isprint( c )` that the original makes a call to `GFXFont::isValidChar` through `[rsFont+0x14]` ->
  `rsFont->isValidChar( c )`. (SimGuiConsolePlugin::handleInput: 1565 -> 1668 in one edit)
- A text-wrap control's height tail (`if( !n || !font ) return 0; n*h + (n-1)*lineGap + ...`) -> the
  class's inline `getMinYExtent()`; two siblings drawing the same corner-bitmap frame ->
  `ScanXList::drawFocusFrame` copied inline. (GuiEncyEntry::reflow, GuiScanxEntry)
- A comma expression in a ternary (`flag = task->isKind4(), task->throttle`) is byte-identical to a
  member inline on the task that latches through a `bool &` and returns the value
  (`SSAiTaskOwner::throttleNotingKind4( bool & )`); the comma form is not committed. (Tank::updateGroundLocomotionState)
- A static helper LOST with a few dozen bytes, called from two arms -> an inline the original
  expanded twice: a member inline in the class header. (Herc::maybeUpdateLocomotionAnimation)
- Each `fild` of a `readInt()` result with its own int slot in source order, or `mov edi,eax` before
  `fild` -> an inline taking the value as `Int32`/`int` (`decode16( stream->readInt( 16 ) )`); a
  cast in place shares one compiler temp. (Tank::unpackUpdate, Flyer::unpackUpdate)
- A walker whose `operator++` loads the `end()` parts before the increment -> `return ( set->end()
  == ++it ) ? 0 : *it;`. (SSSetWalk in ssServerCommands.cpp and ssHercPlugin.cpp)
- An inline accessor called twice in one expression (`modelInstance()`) keeps the pointer in esi
  where a local or the raw member does not. (Tank::computeContactHalfExtents)
- An `xchg` shuffling arguments before a call -> the call goes through an inline wrapper on the
  enclosing object (`SSShieldRecord::bindModulator`).
- A `push_back` of a parameter pointer that the original first copies to a spare register (`mov
  ebp,ebx` before `lea edi,[this+off]`) -> an inline taking the element by value, `( element, vector
  )`: `static inline void push( Comp *c, VectorPtr<Comp *> &v ) { v.push_back( c ); }`.
  (Damage::linkShapeNode)

## Setters and bit sets

- A by-value inline setter leaves a register copy (`mov edx,eax`) before the store; a byte local
  copied through eax and its store delayed past others -> `inline void setX( UInt8 v ) { g_x = v; }`.
  (Projectile::setDamageScale, Weapon::setAmmoCount, ESCSDelegate::onAdd)
- A value loaded before its object pointer in a store (`mov al,[saved]; mov edx,[ebx+0x318];
  mov [edx+0xe5],al`), or a bool computed into eax before `mov eax,obj` on `obj->flag = expr;
  obj->setUpdate();` -> an inline member setter with a by-value parameter on the owner:
  `vehicle->setAllowUnchargedFire( saved )`, `GuiButton::setMode( bool )` (Tribes'
  `FGUniversalButton::setMode`), `positionRecord.setTerrain( t )`. (ssSSUpdateWeaponFiring,
  GuiIRCChannelPropsControl::onWake, Tank::unpackUpdate)
- `mov ecx,mask; add ecx,-mask` -> `BitSet32::set( mask, b )`. `lea edx,[this+off]; mov [esp+N],edx;
  mov ecx,[esp+N]; and [ecx],mask` where ours has `and [this+off],mask` -> `flags.set( mask, false )`,
  not `&= ~mask` or `clear( mask )`. (HercPlugin::consoleCallback, Vehicle::unpackVehicleState)
- A record bit rewrite repeated (`mov esi,0x10000; test dl,dl; jne; add esi,0xffff0000; and
  edx,~bit; or esi,edx`, `lea edx,[this+off]` again each time) -> a static inline taking the record
  pointer, `f( &modes0, BIT, cond )`; by-value flags or a mode index spill copies.
  (TimedTransition::setMode0/1/2Vector)
- A `BitSet16` local from a getter returning by value, with a dead slot in the wrong place -> the
  getter is `const`; a non-const inline gives its return temp its own slot. (simVolumetric drawCube)

## Static, member or none

- A static inline taking a pointer copies the caller's register (`mov esi,ebx`, `mov eax,ebx`,
  `mov edx,esi`); an inline member using `this` does not. Make it a member of that class:
  `Tank::steeringRateCap()`, `cloakBitSet()` for `ssSNIsCloaked( this )`. (integrateSteeringAndHeading
  149 -> 195, Vehicle::setEffectFlagAndPlay)
- `mov ebp,eax; mov edx,[ebp+N]` (a pointer copied into a callee-saved register right before one
  field read) -> a member inline called on the expression: `PlayerManager::get( manager
  )->getNumPlayers()`; a named local folds the copy away, a free static inline copies to a scratch
  register. (WaitRoomDelegate::onMessage, replaced the invented `ssPlayerCount`)
- The reverse: two expansions of one member expression whose owner pointer the original holds in
  ebp (ours reloads it) -> a small static inline taking the pointer (`cappedEngineSpeed( Vehicle * )`).
  (aiManeuverFiring printThrottleDebug)
- A wrapper inline that only casts adds a copy of its argument: call the real function where the
  original shows no copy. (FadeEvent::unpack)
- An inline is expanded only when its definition comes before the use: a static inline forward-
  declared and defined later, or a header inline (`ssTeamsHostile` in `ssTeamRelation.h`) included
  after the function, compiles to a call. Functions with loops are never inlined by Borland.
  (ssVehicleModule fold, ssReactToNearbyHostile)

## Runtime library

- `mov [ebp-x],reg; push [ebp-x]` before `atol`, or `atol( p )` whose argument the original builds
  in a callee-saved register (`lea edi,[esi+0x34]; push edi`) -> `atoi( p )`, the stdlib inline over
  `atol`. Rule `atoi`. (ssSquadOrder, ChatDispatcher::routeMessage)
- `lea` of two temporaries then a compare, or the pointer-select pair `lea edx; fld [edx]` ->
  Borland's `min()`/`max()` from `stdlib.h`, which take and return references (`const float zero =
  0.0f; max( loss, zero )`). Two fields compared by value are not `min`. A `max` result returned
  goes through the variable: `height = max( least, height ); return height;`.
  (ssSSRefreshPartRangesToTarget, Tank::selectTurnRateBandForAngle, GuiScanxEntry::getMinYExtent)
- `push esi; mov esi,eax; push edi; ... rep movs` with no stack copy of the `new` result ->
  `return strcpy( new char[ strlen( s ) + 1 ], s );`, not a named `copy`. (ssDuplicateString)

## Before writing one

**Before writing a static inline of your own, grep the headers for what it does**: the fields it
touches, the event's type constant, the vtable address the original stores, the record's type name
in `inc/`. Workers invented `pdSetHudFade` (it is `ActionCoordinator::beginFade`),
`pdPostDelayed401Event` (`SimMessageEvent::post( obj, time, msg )`), `ssReadBool`
(`StreamIO::read( bool * )`), `hudSpeedScaleOf` (`Vehicle::getSpeedScale()`), `ssPlayerCount`
(`getNumPlayers()`), `driveTorque` (`engineRate`) and `ssTkTargetUnscoped` (the plain `&&`/`||`
expression the Herc twin has).

- a Point3F copied through three float slots at DESCENDING offsets (src.x -> [ebp-0x4], .y ->
  [ebp-0x8], .z -> [ebp-0xc]) then into the Point3F's ascending slot -> the three-float constructor
  Point3F( p.x, p.y, p.z ) (its by-value params), not a copy or Point3F( p ); also as an operand,
  s->velocity -= Point3F( v.x, v.y, v.z ). (ssFlyIntegrateOrientation 141 -> MATCH)

- a call to ::find (out of line, ecx = &key on the stack) with end()'s inline `this` copy in the
  slot ABOVE the `last` iterator (named first/last/key locals give the two swapped) -> the SimSet
  member set->find( set->begin(), set->end(), obj ) != set->end(): its by-value obj is the key slot
  whose address ::find receives. (ssAiTraceLineOfFire 472 -> MATCH; same form in
  SSFlNavigation::advanceToNextTargetInSet)

- `lea eax,[obj] ; mov esi,eax ; call f` (the argument copied into the register variable) and a
  float stored to a stack slot then reloaded into an EulerF: one `m.set( EulerF( 0, 0, f( &m ) ),
  pos )`. The member call takes `this` first, the EulerF ctor copies its float argument to a slot.
  Herc/Tank::applyMovementSnapshotToTransform.

- `setcc al ; and eax,1 ; mov [obj+X],al` in the original, `setcc cl` in ours for `obj->flag = a >
  b;`: a one-line setter `obj->setFlag( a > b )`; the bool argument is computed in eax.
  ActionCoordinator::processEvent (HudBitmapCtrl::setDrawEnabled).

- a squared difference against 1e-12f (0x2b8cbccc) with the bool in dl (`setb dl ; and edx,1 ; test
  dl,dl`) and float slots for the operands is types.h IsEqual( a, b ) / IsZero( a ) (EQUAL_F
  squared). InterpSet::advanceTimedInterpolations; ssWeapon.cpp ssIcTooShort and the
  aiManeuverFiring *Epsilon constants are candidates.

- a named Vehicle/SimManager local the original holds in a 4th register (ebp) for one call -> the
  class static inline (`PlayerManager::get( manager )->field = v`); if a parameter then spills,
  --probe for the parameter the original weighs more (PlayDelegate::onNewContentControl)

- 'mov esi,[obj+0x44]; mov edx,ID; mov eax,esi' before a findObject where ours loads eax directly ->
  the manager is the parameter of a static inline finder (ChatScheduler::find( manager )), not a
  SimManager local. (PlayerPacketStreamClient::onRemove, processRecorderStream)

- An index copy (mov eax,ebp before shl) and the data pointer read before the vector's this in an
  erase: the erase goes through the VectorPtr itself, v.erase( &v[ i ] ) (VectorPtr's operator[]
  forwards to Parent's, copying the index), not through a Vector<void *> & cast; and  (not an
  explicit member dtor call + operator delete) drops the member's this null test
  (Damage::removeEntryByCode 0x004646f8)

- Correction to the previous removeEntryByCode line: "delete e;" (not an explicit member destructor
  call plus operator delete) drops the member destructor's this null test (Damage::removeEntryByCode
  0x004646f8)

- a field copied to a stack slot (`mov edx,[eax+0x6c] ; mov [esp+4],edx`) and max() selecting by
  reference between [esp] and [esp+4] -> the value comes from an inline accessor returning by value
  (`max( best, item->getRange() )`); a named local or a cast does not give it.
  (WeaponArray::maxMountedItemRange, ssWeaponArray.cpp)

- `test esi,esi ; jne ; xor edx,edx ; jmp` then strlen/new[]/inline strcpy (`repnz scas ; rep movs`)
  for each string copied -> the engine's `strnew( s )` (base.h), not a hand-written `new char[
  strlen + 1 ]; strcpy`. (Database::set, ssDataStore.cpp)

- reserved dwords written as `Int32 rN = zero; sio.write( rN );` each, the first copy scheduled
  differently -> one `Int32 dummy = 0;` and `sio.write( dummy )` repeated: StreamIO::write(Int32)
  takes it by value, the copy is the inline parameter (GuiActiveArray::write 110 -> MATCH;
  SimGuiAnimateBMA in Tribes)

- a demo-playback test (`[psc+0x54]`, `[[psc+0x4c]+0x9e8] == 3`) with the findObject id loaded
  before the manager, or the psc copied to edx -> `psc->ssIsPlaybackView()` (FearPlayerPSC.h), on
  the findObject result directly when nothing else uses it; local static inlines or a view struct
  for it are not the original. (ActionCoordinator::endDemoPlayback 17 -> MATCH, activate 126 ->
  MATCH)

- a non-virtual call to @findObject$qqrp10SimManageruip12SimContainer whose third argument (ecx) is
  some unrelated live register is darkstar`s `SimContainer *root; root = findObject( manager,
  SimRootContainerId, root );` with root uninitialised; Footprints::updateContainer 0x0048ec20.

- three ftol results in adjacent frame slots compared component by component with sete/and/test and
  a materialised && is Point3I::operator== on a Point3I local; `mov eax,ebx ; mov edx,[eax]` before
  the first compare means the record is the ARGUMENT (p == rec), not this;
  SSPositionRecord::detectChange 0x00495440.

- a static inline returning a rank (`return c ? 1 : d ? 4 : 6;` or the same as if/returns) gives
  `mov edx,1 ... add edx,2` arithmetic where the original has a plain `mov eax,K; jmp` per arm ->
  the chain is written out per record at the site (`if( .. ) ra = 1; else if ..`), as the sibling
  drawEntry writes it. (compareServerListEntries case 8)

- an inline event copy that stores the derived members first, then the SimEvent fields as plain
  dwords and flags last through a pointer, is the studio copy ctor `T( const T &event ) { *this =
  event; }` (darkstar simEv.h); matched ChatDispatcher::onChatEvent/onChannelEvent

- a struct member zeroed and one float stored through a pointer (`lea eax,[this+off]; xor edx; xor
  ecx; mov [eax],edx; mov [eax+4],ecx; mov edx,[slot]; mov [eax+8],edx`) is `p.set( 0, 0, expr )`
  with the expression as the argument: a named float local for it adds a second slot copy. Three
  dword copies through one register (ecx, ecx, ecx) where ours rotates eax/edx/ecx are a whole-point
  `a = b`. (Tank::updateTrackedHeading 255 -> 295)

- a BitSet32 bit cleared with the pointer kept in a register and copied to ecx before each and (lea
  ebx,[..]; mov ecx,ebx; and [ecx],~m; mov ecx,ebx; and [ecx],~m) is set( m, false ), not clear( m )
  (ssQueueCallbackForOtherObject, MATCH)

- a lea pair of members (edx, ecx) right before a member constructor call looks like its arguments
  but is the members own (Point3F) construction; a constructor "called with two pointers it never
  reads" takes none (SimCameraFly SSFlyLinearState: duplicated lea pair gone, MATCH)

- `m_Point3F_RMat3F_mul( &v, &mat, &tmp ); mat.p += tmp; mat.flags |= Matrix_HasTranslation;` by
  hand, where the original has both `&mat` (`mov edx,esp`) and `&tmp` in registers before either
  push and ours pushes each as it computes it -> `mat.preTranslate( v );` (TMat3F::preTranslate,
  m_mat3.h: the inline `this` and its temporary are bound before the call). Two address arguments
  ready in registers before the first push of a cdecl call is the sign of an engine inline around
  the call; grep m_mat3.h for the statement group (preTranslate, postTranslate, preRotateX..Z)
  before trying argument forms. (Weapon::processQuery 0x0049904c, 74/81 -> MATCH; two passes tried
  casts and reference locals). Candidate rule: the three statements -> preTranslate.

- `lea edi,[obj+T]` for the rep movs of a transform copy, THEN `lea ebx,[obj+T]` kept as the working
  pointer, `mov edx,ebx` and the point address loaded before the three pushes of
  m_Point3F_RMat3F_mul, `p +=`, `or [ebx],2` -> `obj.transform = *src; obj.transform.preTranslate(
  def->offset );` (no TMat3F pointer local, no hand-written m_mul/+=/flags). `mov eax,ebp` copying a
  parameter just before one member read (`mov edi,[eax+0x40c]`) with no probe hit -> a typed copy
  read once: `SimRenderQueryImage *q = query; TSRenderContext *rc = q->renderContext;` (a reference
  `TSRenderContext &rc = *query->renderContext` and a cast do not make the copy).
  (Weapon::onSimRenderQueryImage 0x004991fc, 133 -> MATCH; a jne to an earlier label there was a
  wrong condition, `( a || b ) && c` for `a || ( b && c )`: read the jump targets)

- `sete cl; and ecx,1; test cl,cl` (a bool built and tested in a register other than the one the
  loaded value is in) after `test edx,edx` on a Vector count -> `if( v.empty() )` (the
  Vector<T>::empty() inline); `bool b = v.size() == 0; if( b )` and `!v.size()` build it in EAX.
  Mechanical: rule `v.size() == 0` -> `v.empty()` (Damage::hitRegionKey 0x00464318, 78/81 -> MATCH)

- a fresh list entry in a callee-saved register and the list tail read twice (`mov eax,[ebx+4]; mov
  [eax+next],edi; mov edx,[ebx+4]; mov [edi+prev],edx`) with this/params spilled -> no entry local:
  `b->tail->next = new E; b->tail->next->prev = b->tail; b->tail = b->tail->next;`
  (DustManager::allocateEffectPoolBlock 0x0045d04c, 43/64 -> MATCH; --flow named the second read of
  tailReaped)
- inlines: a float member copied to a stack temporary by an INTEGER move (`mov edx,[eax+0x5c]; mov [esp+S],edx`) before `min()`/`max()` binds a reference to it: the call sits in a one-line member inline that takes the value BY VALUE (`float limitMass( float mass ) const { return min( mass, m_massLimit ); }`); a by-value accessor copies with fld/fstp instead, a cast copies nothing (updateVehicleStatsDisplay 0x004f22d8, eight passes).  [2026-12-08 14:27 starsiege-matching]
- inlines/scratch: a by-value struct argument whose index sits in a CALLEE-SAVED register for two instructions (`mov edi,[table]; mov eax,edi; shl eax,5; add eax,esi`), `add esp,-8` BEFORE the index load, the index load one scratch register along (EDX, EAX not free) and the last dword through EAX -> the struct comes from a one-line member accessor returning it BY VALUE with the index as its by-value parameter, the whole index expression in the argument: `setPositionFraction( layout->getFraction( HudManager::ElementTable[ m_layoutElementId ].group ) )` with `Point2F getFraction( Int32 group ) const { return elements[ group ].fraction; }`. The parameter temp dies inside the call statement (0x1c00: EDI), the result address temp holds EAX from the statement start. A reference-returning accessor, the expression in place, a named `Int32 group` local and `elements[ group = .. ]` all give other code. HudBaseCtrl::onAdd 83/90 -> MATCH (eight passes).  [2026-12-08 16:17]
