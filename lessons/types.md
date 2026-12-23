# Types

Headings: bool and UInt8 · int and Int32, wider and narrower · Typed members, not void * or views ·
Floats and bit patterns · Vectors and templates

A type is part of the shape: the same statement on a `bool` and a `UInt8`, on `int` and `Int32`
(`long`), or through a `void *` and a real class compiles differently.

## bool and UInt8

- `movsx r,BYTE; cmp r,1; sbb r,r; neg r` where ours has `test; sete; and` -> `!b` of a real `bool`
  (or `!f()` of a bool function) stored into a reused variable or returned. A `UInt8` field gives
  `sete` and no cast (`(char)`, `(Int8)`, `(Int32)`, `< 1`) reproduces it: make the field `bool`. A
  fresh `Int32 flag = !loop` gives `sete`; the original reuses one (`Int32 dummy = 0; ...; dummy =
  !loop; write( dummy )`). (compareServerRows with `Row::ready` and `PlayerRep::ready`,
  GuiBmaAnimate::write)
- `test al; setne; and` that the original lacks -> the callee returns `bool`, not `UInt8`; a field
  passed straight to `writeFlag`, to `flags.set( bit, x )` or returned in `al` is `bool`; a `UInt8`
  result OR'd with a second call result returns through `test/setne/and`: make it `bool`.
  (Projectile::packPositionUpdate, Vehicle::inHighlightSet, SSShieldRecord::enabled,
  VehicleCollisionImage::collide)
- `setne; and 1` where you expected a direct `test`, or the reverse -> see `control-flow.md`, Flag
  tests (`getType() & MASK` against `.test()`).
- `xor eax,eax; mov eax,1; test al` inside a loop -> a bool-returning inline, not a local `bool`. A
  byte latched from an inline (`mov dl,1; cmp; je; dec edx; mov [esp],dl`) with every register
  around it one step off -> the inline returns `bool` and the latch is `bool`: `bool isKind4() const
  { return taskType == 4 ? true : false; }`, `bool taskKind4 = false;`. (Herc::updateAimingLocomotionStateB)
- Double materialisation of a bool -> `f() == false` / `bool( x ) == true` as written.
- A parameter declared `bool` against `Int32`/`UInt8` changes the registers after it; a byte
  received as `Int32` and narrowed into a local costs one. (ssTargetNextContact)
- `stream->read( 1, &byte ); flag = byte != 0` against the original's `mov edi,&flag; ... mov
  [edi],dl` -> `StreamIO::read( bool * )` on a `bool` member (retype the member and any `UInt8` it is
  copied from). Bytes read for a bool parameter: `UInt8 b = 0; sio.read( &b ); f( b );` (a bool local
  re-stores the converted value). Typed reads: `sio.read( &x )`, not `sio.read( sizeof, &x )`.
  (ssShippedCampaignData, Vehicle::read)
- A six-way flag decomposition from a byte read once into AL -> the byte copied to a `const UInt8`
  first (not `UInt32`, not `char`). (StaticShape::read)
- An extra `test; setne; and 1` at a call that passes a byte to a `bool` parameter -> the byte's
  own field (or buffer element) is `bool`; `Int32` locals that only carried it go too. A
  `cmp dl,[ebx+0x30]` on entry wants the parameter `bool`. (SSShieldRecord::setEnabled,
  ssPackVehicleFlagBytes, Vehicle::unpackVehicleState)

## int and Int32, wider and narrower

- A `push_back( x )` on a `Vector<int>` where the original passes the variable's own address and
  ours copies it to a temp -> `Int32` is `long`, so `push_back( const int & )` binds a converted
  temporary: declare the local or field `int`. A REF on `%Vector$tl%` against `%Vector$ti%` is the
  same thing. (Vehicle::buildDamageRegionNodeTables, Damage::collectEntriesInCodeRange)
- A by-value inline parameter read as `mov edx,[local]` (full dword) where ours loads `mov
  dl,[local]` -> the callee's parameter is the wider type (`StaticShape::setTeamMask( Int32 )`);
  casting at the call does not help.
- `UInt32 blobLen` keeps a value in memory where `int` does not.

## Typed members, not void * or views

- A `void *` parameter or member, a cast once into a named local, or offset reads through it ->
  give it its real type; a `void *` receiver swaps the order of the two prologue register moves,
  a `void *` member hid a probe hit, and a copy of a by-pointer parameter into a typed local
  (`SimContainer *box = (SimContainer *) object;`) spills the parameter. (VehicleCollisionImage::createCollisionImages,
  Vehicle::applyAreaEffect `collisionImage.shapeImage`, ssAiComputeDistanceToContainerBounds)
- A parameter stored to a second slot at entry -> it is already the derived type in the original's
  signature (`SimRenderQueryImage *`, not `SimQuery *`). (ESBeam::buildLitRenderImage)
- Three float stores through eax then three through ecx from a by-value `Point3F`, the destination
  declared `float x[3]` -> the members are `Point3F` and the stores struct copies. A quantiser
  compared as two or three ints in a row -> `Point2I`/`Point3I` members with `!=` and assignment
  (the assignment before the `mask |=`). A `Point2F` passed by address (`lea edx,[this+off]`) is a
  `Point2F` member assigned from a `Point3F`, not `float[2]` with casts. (VehicleCollisionImage::createCollisionImages,
  Herc::replicateSpawnStateAndMark, TSControl::setupCamera)
- A flags word cast from a `UInt32` address -> a `BitSet32` member. Direct constructor calls (no
  `$bnew`, no null test) for six axes -> members declared as `TimedTransition`, not placement new over
  a mirror struct. (ssAiPlanApproachWithLineOfSight, SimCameraFly ctor 447 -> 582)
- A `dynamic_cast` target that shows as `@$xt$..GuiTextFormat` -> cast to that Gui class, not its base.
- A table of member pointers indexed `add edx,edx; lea ecx,[edx+edx*2]; [ecx*4+base]` -> a flat
  `HercMovementMode[20]` indexed `mode * 2 + column`. (Herc::applyAnimSequenceChange)

## Floats and bit patterns

- `x = 2.0f` and the same bits stored through an integer view (`asBits( f ) = 0x3f800000UL`, a union
  with `0x3e2aab8a`) give one instruction and different registers afterwards, sometimes much later
  in a long constructor. Use the float literal (`1.0f`, `-1.0f`, `0.16667f`). Rules `bit-float`,
  `bits-one`, `bits-minus-one`, `bits-zero`, `bits-copy`. (DatPlugin::consoleCallback 8902 -> 8946,
  Tank::updateGroundLocomotionState, Herc::updateAimingLocomotionStateB +7)

## Vectors and templates

- REF naming `<%Vector$tpv%::resize>` with "original has 0x40e6xx" inside the file's own range ->
  a global typed `Vector<void *>` should be `Vector<RealClass *>`: the original instantiates one
  `resize` per pointer type next to the file's code. Retype and drop the casts. (ssInputConfig)
- A global modelled as a POD view struct (`SSAiGlobalObjectVector`) that the unit's `_STCON0_`
  constructs -> the real `VectorPtr`, used through `size()`/`[i]`/`clear()` (`units.md`). (aiManeuverFiring)

- `xor eax,eax ; mov al,[obj+X] ; mov [slot],al` (a byte field zero-extended then stored as a byte
  again): the field comes through an accessor returning Int32, e.g. StaticShape::getTeam() { return
  teamMask; }; casts and `& 0xff` do not give it. ssReactToNearbyHostile.

- `x = a; x = b;` on a member, back to back (the constructors of Tank, Herc and Flyer store
  `definitionId` twice): Borland keeps the dead first store of a member, so the plain pair is the
  source; no `volatile` cast is needed to keep it.

- Vector<int>::push_back( node ) copying a register variable to a stack slot and storing from it
  (frame +4, the original stores the register directly) -> node is Int32 (long): the const int &
  binds a converted temporary; declare it int (Turret::initVehicleComponentsAndNodes 684 -> 677, the
  original length)

- a flag the original builds in a full register (xor ebx,ebx / mov ebx,1), passes as `mov ecx,ebx`
  and stores as `mov eax,ebx ; mov edx,[owner] ; mov [edx+off],al`, where a UInt8 local gives `mov
  bl,1` and `mov [ecx+off],bl`: the local is `bool x = !( a || b || c );` (the negated expression
  materialises in the full register) and the store is an inline member setter with a by-value bool
  (`owner->setEngage( x )`: value copied first, then the object loaded). An Int32 local swaps this
  and the flag. (Tank::spawnIntoWorld 0x00430c10, 110 -> 126)

- a 12-byte copy whose SOURCE address sits in a callee-saved register (lea ebp,[esi+0x444]; three
  dword moves) followed by `lea eax,[copy]; mov edx,[eax]` for one component -> the member is an
  EulerF, not a Point3F, read through a by-value accessor (EulerF getAimAngles() { return aimAngles;
  }): EulerF has a user copy constructor (set( e ), returning *this), whose reference parameter is
  the register and whose result is the lea. Point3F has none and folds the offsets.
  Vehicle::aimAngles and weaponAimAngles (+0x444, +0x45c): the retype also made ptAssign() and
  ssZeroPointBits() stand-ins unnecessary (aimAngles.set() zeroes). (Tank::updateTrackedHeading
  0x00435f7c, 295 -> MATCH, 1308 -> 1312 bytes)

- a value pushed into Vector<int> copied into EBP (or another callee-saved register) just before the
  push_back, the loaded value first in EAX -> the local is Int32 (long) and push_back(const int &)
  binds a converted temporary; declare it `int` (the element type) and it lives in its own register
  (Damage::collectCodesAbove0x3f 0x0046388c, 27/38 -> MATCH; ssm live showed code in EAX, a pool
  register for the inline copy)
