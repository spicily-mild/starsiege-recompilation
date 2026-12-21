# What belongs where

Headings: Twins and Tribes first · Members, not free functions · Missing functions · Code the original lacks ·
Forwarders and fake functions · Classes and vtables · Constructors and destructors

Which unit a function, a static or a registration belongs to is in `units.md`.

## Twins and Tribes first

- Twins (Tank/Herc/Flyer, Vehicle/Turret) that differ in one register, or a function whose twin
  already matches -> diff their *text*, not their hunks: a named local in one and not the other (a
  `camera` pointer), a member inline the twin calls (`engineRate`, `getRow`/`setRow`, `m_dist`,
  `setTerrain`), the twin's dead statements. Copy the matched twin and change the names.
  (Herc::warpMovementToEventTransform 137 -> 225, Tank::buildQueryRenderImage, Tank::unpackUpdate,
  Herc::advanceMovementForElapsedTime)
- For a GUI function check the `fearGui*` counterpart in `<tribes>/program/code` first:
  it is often the shipped function verbatim. (GuiIRCActiveTextFormat::onRender from
  FGIRCActiveTextFormat::onRender)
- In a function Tribes also has, diff the two texts line by line before chasing hunks: one `p = p +
  d` for `p += d` moved a whole function. (SimStarField::render)
- A later version of a function may be in Tribes under another name: grep Tribes by the function's
  strings and constants (`getCPUMetrics` is Starsiege's ssWritePreferenceGuarded).
- The bytes decide over the Tribes text: Starsiege has arms Tribes lacks (`SimSky::processArguments`
  sixth-argument form, `LoadSky`), and lacks code Tribes has (no palette remap in a Ts3 `render()`, no
  marker loop in `SimPath::onSimEditEvent`). When the shipped function is a fraction of the tree's
  size, delete the extra statements; for an arm the twin lacks, read the decompile.
  (SimSky::processArguments 78 -> 164, ShapeObjectInstance::render)
- Several functions with the same kind of difference share a cause: an inline they all use, or a
  type in a header. A fix that explains one and not its siblings is probably an accident.

## Members, not free functions

- A free function over an object whose original has the object in ebx/eax as `this` (Ghidra's
  `this`), a probe hit on `self`/`vehicle`, or a static taking `void *obj` cast to the record ->
  it is a member of that class: `this` outranks a parameter and the two allocate differently.
  (SSAiTaskOwner::shouldAbortAttackRun, Vehicle::resolveScriptNames 122 -> 142, Vehicle::unpackClientMessage,
  Vehicle::aiDistanceToObject, ssAcknowledgeOrderWithChatter, Vehicle::notifyArtilleryOutOfAmmo,
  PlayerManager::scheduleNextRoundTimer)
- A routine modelled as a free function on a view struct (`SSHitArc`, `void *ctl`, a hand-built hit)
  -> a member of the real record or class (`SSShieldRecord`, `SSAiTaskOwner`, `VehicleCollisionEvent`,
  `SimPartDebris`), written on the real fields; read the neighbouring MATCH function in the same file
  for its idioms. Grep the engine classes for the field at that offset before keeping an `SSXxx` view.
  (SSShieldRecord::absorbDamage 158 of 158, Damage::collectEntriesInCodeRange, ssDamageState.cpp)
- A struct the original only reads through one inline -> an existing record with the same three
  words (`SSShieldAttachment { typeRow, damageEntry, invMaxHits }`); a hand-written view of the object
  `findObject( 0x24 )` returns -> the `SimSet` `GhostManagerSetId` of `Net::GhostManager`s.
  (0x00468318, ssDpPullOff)
- A four-way guard helper over `void *` that ours loads twice -> a member of the record, the local
  for the row declared first, the guard an inline taking `( def, this )`. (SSComputerRecord gates)

## Missing functions

- An unclaimed address inside the file's range (`ghidra_functions.txt` against
  `state/functions.tsv`, or `state/gaps.tsv`) -> a missing function: a constructor, a setter, a
  virtual override. Find the class by the vtable the address sits in (`ssm data` on the xref, RTTI
  neighbours). (0x00502b6c was GuiEncyEntry::onRender)
- An unclaimed 20-byte function that only forwards -> a render image's own `setSortValue` member,
  written in the `fxRenderImage` early-return form. (ESBeamRenderImage::setSortValue)
- An unreferenced byte-identical second emission of another unit's function -> a static copy in
  this unit at its address; an unreferenced member with no caller is an ordinary member. A shared
  static helper with two callers where the original has a second body at its own address -> two
  copies. (0x0047fb40, 0x0047fb0c)
- Open: each vehicle unit has an uncalled `answerObjectTransformQuery` between `getRegionPoint` and
  the mount-node query (Flyer 0x0043c384, Tank 0x00433de4, Herc 0x004a4318).

## Code the original lacks

- Invented code the shipped function has none of: logging counters (`static Int32 s_seen`,
  `ss_probe`), test hooks (`ssInGameCommandHook`), a console case (`Notepad`), helpers the original
  expands inline (`onJoinGame`, `ssSplashKeySkips`, `ssIntroMessageAction`: a `switch( msg )` in the
  member gives it). Delete them; the data layout and the LOST rows follow.
  (Herc::loadControlActionMap, ShellOpenPlugin::consoleCallback, WaitRoomDelegate::onMessage)
- The original's own faults are written as shipped: an unchecked `dynamic_cast`, an `||` that always
  errors, a destructor that frees only `table[0]`'s chain. (Intro onMovieDone, Database::~Database)
- EXTRA helpers only `ssTest_*`/harness files call -> test support: move them into the test file; a
  whole file of LOST functions with only test callers becomes `ssTest_model_<name>.cpp` (keep any
  global the build reads). An unused static is still emitted: delete it.

## Forwarders and fake functions

- An `ssXxx` forwarder that is DIFF, REF or LOST at another function's address is not a function:
  the original calls the real one (`state/functions.tsv` at the address shows it MATCH elsewhere).
  Delete it and call directly; the callee's real parameter types then show in the caller.
  (seven in ssSubsysSensor; ssDpApplyBlastInRadius, ssPdRunGuardedCallback, ssRegistrationAcquire)
- A 6-byte `call X; ret` at the address a `jne`/`je` of the previous function jumps to -> that
  function's shared tail: delete the stand-in override and its declaration. (SimTerrain::onRemove)
- A function `ssm` places inside another function's extent -> a lookalike of an inlined sequence,
  not a function. (ssPartTransformIdentity inside SimCameraOrbit's constructor)
- A template member called as `<%Vector$tT%::<ctor>>` in many arms with no address -> write a
  non-template definition in the .cpp (`Vector<PlayerRep *>::Vector( const Vector &p ) { ... }`, no
  `template<>`), with the marker above it. (ssServerCommands.cpp)

## Classes and vtables

- A constructor REF only on its vtable, or a secondary vtable store off by 4·n -> the class lacks n
  virtual overrides (of the second base, e.g. Responder's `onMessage`/`onKeyDown`). Read the
  original vtable with `ssm data`. (GuiPlayerInfoController, GuiAdminController, GuiButton)
- A stand-in copy of a parameter (`int tag = in_tag`) -> the member stored and read back
  (`setFont( tag )`: `m_font = loadByTag( manager, m_fontTag, true )`). (GuiEncyEntry)

## Constructors and destructors

- A virtual destructor the original has with no vptr store before the base call -> do not declare
  it: the compiler-generated destructor omits the store, a user-written `~X() {}` adds it.
  (ESShapeInstance, WeaponCollisionImage, ActionCoordinator)
- A dead `lea r,[this+off]` with no store in a constructor's member phase -> an empty inline member
  constructor followed later in the same constructor by an inline call on that member
  (`aimLimitsFull.set(...)`, `boundingBox.fMin.set`); an empty member constructor alone leaves
  nothing (corrected: an earlier line said it did). The Tank/Herc/Flyer replication-stamp `lea` has no
  such later use found and is still a stand-in. (Vehicle::Vehicle, SimMovement)
- Several member addresses `lea`d up front and pushed as `memset` arguments, plus a zero store
  through a `lea`'d pointer -> the members' own inline constructors run before the body (a `BitSet32`
  member's constructor stores the 0). (SSAiTaskOwner ctor 73 -> 95)
- Several explicit init calls of a record -> its constructor (array members then use
  `_vector_new_`); a `new`'d record whose null arm stores one field -> a constructor `T() { cur =
  0.0f; }` plus `new T`. An inline default constructor that a persistent `create` expands must be
  inline in the header. (ssShippedCampaignData, Damage::createShapeRuntimeNode, ScoreColumnInfoEvent)
- Changing a signature changes the symbol; the function can turn LOST until callers agree.
  `ssm diff FILE NAME --at 0xVA` still compares it.
- A destructor that differs in the vtable store and an extra temporary for the base's inline
  destructor, where the class has none declared -> the original has an explicit empty one,
  `X::~X() {}`, defined right after the constructor (declare it in the class). The reverse case
  (a user-written `~X() {}` that stores the vptr where the shipped one does not: delete it) is in
  this file too: which one applies is read off the original's destructor. (ESNavMarker::~ESNavMarker)

- a Responder-side thunk at the unit end (ActiveCtrl::onKeyUp, X::onKeyDown ...) missing from ours
  means a base declares the Responder virtual under an invented name as a new virtual
  (GuiFancyList::onKeyDownIfFirstResponder was Responder::onKeyRepeat); declare it as a plain
  override and every thunk is emitted

- a LOST pair of hand-written Vector resize/push helpers in a unit is the template:
  container->attached.push_back( rec ) is closer than the macro (ssDamageCtor
  buildShapeNodeAndSequenceLists 47 -> 55 of 176) and removes the LOST rows

- a never-called constructor/destructor pair (0x00464e68 pointer clear, 0x00464e70 delete[]) beside
  an alloc member is the struct`s own members defined out of line in the .cpp (not in the header),
  so they are emitted without a caller

- A twin's matched body is the first thing to diff: ssSampleGroundLightLevel matched by copying
  StaticShape::updateShadowLighting's shape (no hitObject local, getType() read through
  collision.object twice); Weapon::startMountedEffect by its free twin's Int32 sound = ...fireSound
  local. Also: a user-written empty destructor that the original lacks a vptr store for: delete it
  (DummyScopeObject).

- an implicit destructor that differs from the original only by the missing vptr store(s) and
  member-dtor this pointers kept in esi/edi is an explicit empty one: ~X() {} in the class body
  (ChatScheduler) or out of line after the ctor (GuiBitmapCtrl), both MATCH

- a virtual override whose address is also the base class vtable slot (Net::CSDelegate slot 9 ->
  0x00461fe0 in ssShippedCSDelegate) is not an override: the derived class inherits the base inline,
  and the first unit in link order that emits the vtable lays it out (ESCSDelegate::processQuery
  removed: netCSDelegate +4, ssShippedCSDelegate _STCON0_ placed)

- a form an OPEN line lists as "tried, worse" can be half of the answer. ssNavOpenListPush
  0x00485ac0 (three passes at 68/88): `E->grid = *grid;` alone scored 56 (the head and the copy
  became the original, but a parameter took esi and E went to a slot); on that body `ssm try
  --probe` named the float `pk`, and the hand-written `fv = E->f; close = ( ( pk - fv ) > 0 ? .. ) <
  0.01f; if( !close ) break;` was the unit own inline `ssNavSameStep( pk, E->f )` -> MATCH. So: when
  the diff shows a sign with a known meaning (one register for both dwords of a copy = struct
  assignment), apply it even if the score drops, then run --probe on THAT body; and grep the file
  for an existing static inline with the same arithmetic before writing it out with named locals. A
  float local weight moves integer candidates too (the probe hit on a float flipped which of a
  parameter and a pointer got esi).

- an inlined Vector::erase( i ) whose first memmove address is `add esi,edx; push esi` (array +=
  index * 4) where ours has `add edx,esi; push edx`, in a free function over a record ( owner, child
  ) -> the function is a member of the record (`SSScaledInstanceRecord::unlinkChild( Weapon *child
  )`, callers `owner->unlinkChild( this )`): the same registers at entry, and the commuted add goes
  away (0x0049bce8, 41/43 -> MATCH). Call-site forms (erase through an iterator, the block against
  continue, int against Int32) did nothing.

- A function `T *f( void *object, T *out )` that returns `out` in EAX and copies a local to it with
  rotating registers (eax, edx, ecx) at each return -> it returns T by value (`Point3F f( SimObject
  *object )`, `return aim;`): the hidden result pointer arrives in EDX after the object. `lea
  edx,[eax+0x48]; mov ecx,edx; mov esi,[ecx]; test esi,MASK; setne cl; and ecx,1; mov [esp+S],esi;
  test ecx,ecx` per test is `object->getType().test( MASK )` (BitSet32 by value). `mov ecx,[edx+N];
  mov [..],ecx` three times with ONE register is `Point3F local; local = def->point;` (declared,
  then assigned); `Point3F local = def->point;` adds `add eax,N` and rotates. Callers: `Point3F aim
  = f( obj );` is the old out-pointer call byte for byte. (ssAimPointWorld 0x004bf0f4, 24/88 ->
  MATCH; an earlier pass tried by-value with the offsets left in and got worse: type the arms first)

- `this` kept in a register that becomes a stepping pointer (`lea eax,[ebx+off]; mov ebx,eax`, then
  `add ebx,size` per pass) -> the compiler strength-reduced `m_array[ index ]`: write the index
  form, as the read twin does, not a hand-stepped `const T *p = m_array; ..; p++`
  (HudMtrCtrl::inspectWrite 0x00516798, 74/99 -> MATCH)

- A third Point2F object before getSurfaceInfo (ctor slots [a], object [a+8], copy [a+16] with `lea
  edx,[a+16]` before the copy): a static inline returning a NAMED local `{ Point2F r( p.x, p.y );
  return r; }` (no NRVO in bcc32 5.02); `return Point2F( .. );` and `Point2F( .. )` in place have
  one object fewer. ssChooseUnoccupiedDropPoint 0x0048cdd4.

- Two loops in one function, original keeps the counter in one register across both and row/temps in
  frame slots: declare ONE counter (`Int32 i;` above, `for( i = 0; ..)` twice): its weight doubles
  and outranks the row pointers (ESDamage::buildShapeNodeAndSequenceLists 55 -> 124/176, then
  MATCH). Conversely when `ssm alloc --solve` says a loop-spanning x must rank below right: one
  `right` declared above both loops and a fresh `left` for the second loop
  (GuiFancyList::columnAtPoint 42 -> 128/150).

- `::operator new( n )` + `if( p ) p->f = 0;` against `new T` with an inline ctor: the original
  shows the new-result merge (`mov ecx,esi; jmp; mov ecx,esi; mov esi,ecx`): write `new T`
  (ESDamage::buildShapeNodeAndSequenceLists). `x->w = v + x->w` re-reads x; `x->w += v` gives `fld
  v; fadd [x+w]; fstp [x+w]` with x read once. A `delete p` where the struct has a Resource<> member
  expands ~Resource inline (unlock, obj = 0) then $bdele: `delete m_cells[ i ];`, not
  `item->bitmap.unlock(); ::operator delete( item );` (GuiProfilePack::freeCells MATCH).

- Run `ssm alloc FILE 0xVA --against --solve` early on a structurally right DIFF (same computation):
  it names the priority change that MATCHes (e.g. "x must rank below right", "link must rank below
  remaining: 4.98 too heavy", "this must rank below @temp2") and so which variable to split, merge,
  or move into/out of an if arm. A slot-local or row pointer the original keeps in memory is often
  just a loser to a counter whose weight doubles when one variable serves two loops.

- HudMtrCommand::onRender 196->298/390: a trailing `if (c) { rest }` NESTED in an outer arm written
  as `if (!c) return; rest` takes rest out of a conditional arm, doubling its loop mentions in the
  allocator count (font then outranked surface: alloc --solve had said surface 0.85 too heavy). When
  --solve says a variable used in loops is a little short against one used at the top, check whether
  a trailing block is an early return in the original (the epilogue jumps tell).

- populateDisplayModeLists MATCH: `switch( k ) { case A: if( .. ) continue; case B: case C: break;
  default: continue; } <work>` against the work INSIDE the accepted case arm (`case B: case C:
  <work> break;`, no default): the same jumps, but the work is then in a conditional arm, so the
  allocator weighs its loop temporaries (the i * 6 index CSE) half and other variables outrank them.
  alloc --solve said "canvas and this must outrank @temp1"; the temp, not the named variables, was
  the one to move. Also: `f( c ? a() : b() )` against `T x = c ? a() : b(); f( x );` decides whether
  each arm moves its result into the argument register.

- A named `T &source = arr[ i ];` reference copied into a Resource keeps the element address in a
  register where the original keeps it in a stack slot ("source must not be a register candidate"):
  write `shape = arr[ i ];` in place, with the Resource declared before the other locals
  (DustManager::spawnPooledEffect 0x0045d0f0, 156/190 -> MATCH; neither change alone: 147 and 166).

- bcc32 hands scratch registers round-robin: when every later scratch register is one place off
  (ours ECX where the original has EAX, EAX for EDX ...), one temporary early in the function is
  missing or extra. applySelectedResolution matched by naming the middle of a call chain
  (`GuiTextList *list = (..)->getContentTextList(); const char *s = list->getSelectedText();`).

- A pointer tested by `?:` whose other arm calls (`name = rep ? rep->name : getString( K );`) stays
  live across that call and takes a callee-saved register; the original testing it in EAX (`test
  eax,eax; je; lea ebp,[eax+4]`) is `if( rep ) name = rep->name; else name = getString( K );`.
  ssFormatChatEventLogLine matched from this.

- `mov edx,[m]; dec edx; jge` with no test is `if( m < 1 )` (or `>= 1`): bcc32 rewrites `cmp edx,1`
  as `dec edx` when EDX dies. `m - 1 < 0` gives dec/test/jge, `--n < 0` dec/jns.
  ssApplyEnabledStateChange (touchList.size() < 1).

- A byte ternary widened after the join (`mov al,1; shl al,cl; jmp; xor eax,eax; L: xor edx,edx; mov
  dl,al`) has both arms UInt8: `c ? (UInt8)( 1 << i ) : (UInt8) 0`; with a plain `0` arm the
  widening is done in each arm. ssFormatChatEventLogLine.

- VectorPtr<T*> indexed directly (`list[ i ]`, the (T&) cast of Parent::operator[]) compiles `shl
  r,2; mov e,[base]; add e,r; mov x,[e]`; through an inline returning the element (getNode) it is
  `mov x,[e+r*4]`.  The shl/add head means the code reads the vector itself: a member of the class
  or a subclass (findPreviewAnimationCelKey 0x004beb0c, 63/75 -> MATCH as ESShapeInstance member)

- A walking pointer in a loop register (`lea esi,[buf+k]` set before the loop, `inc esi`/`add edi,4`
  beside `inc i`, a copy `mov ecx,esi` for a CSE use) is usually bcc32 strength-reducing `a[ i ]` or
  `a[ i + 1 ]` written as an index: write the index, not the pointer.  The increments come in the
  order i, then the compiler pointers; a hand-written pointer puts its own increment elsewhere.
  readQuotedField 0x00537940, ssAddVehicleQuotaAtTier 0x004f0c48, WeaponArray::inspectRead
  0x004980a4 all matched from this (49/56, 65/69, 72/84)

- An int parameter field held in a scratch register (mov edx,[ebp+N]; mov [tmp],edx; fild [tmp])
  where its twin field is fild-ed from memory (fild [ebp+M]): the int is the RIGHT operand of the
  float sum (`table.y + offset.y`), not a local; the register load is CSEd across the following
  statements. drawLinearGaugeBar 0x00518cc0.

- Arguments built in the wrong registers and swapped through ecx (mov ecx,edx / mov edx,eax / mov
  eax,ecx) before a member call: the call goes through an inline whose parameters are in the other
  order (`inline void f( Vector<int> &codes, Damage &d ) { d.g( codes ); }`). HudMtrIntDamage::onAdd
  0x00525ee4.

- Frame one slot too deep around an x87 temporary while a float local is stored and reread (fstp
  [ebp-c] .. call .. fmul [ebp-c]): the "local" is an inline's parameter; the same file's static
  inline called with the expression (`draw = ssScaleRandomDraw( (float) weight / probability )`)
  gives the slot order. Also: findObject result and the manager in callee-saved EDI/ESI for one use
  each = PlayerManager::get( getManager() ). maybePostRandomChatMessage 0x0047afe8.

- A dynamic_cast whose operand sits in a callee-saved register (mov esi,[eax+0x604]; test esi,esi;
  mov edx,[esi]; push esi) where ours has EAX: the operand is an inline call's result, not a named
  local or the member read in place: `dynamic_cast<SimNetObject *>(
  m_watchedVehicle->getTrackedTarget() )` (setOrderTarget 0x0052a060), `PlayerManager::get(
  getManager() )` (maybePostRandomChatMessage 0x0047afe8).

- An index copy `mov ecx,eax` then the Vector array base read into a callee-saved register that is
  dead at once (`mov edi,[edx+0x474]; mov ecx,[edi+ecx*4]`) is a member inline over
  Vector::operator[] (nested inline): `playerManager->getPlayerRep( i )->id` matched
  ESCSDelegate::onConnectionError where `playerReps[ i ]` and a rep local did not. A dynamic_cast
  whose vptr load uses EDX (not EAX) has the call result itself as operand (`dynamic_cast<T *>(
  findControlWithTag( .. ) )`, no local): HudManager::addHudElement +3.

- A member tested, then tested AGAIN and reloaded with no result temporary (`mov edx,[p]; test edx;
  je END; test edx; je L; mov eax,[p]; jmp M; L: xor eax,eax; M: call`) is `if( m_p ) getX()->f();`
  with a member inline whose result is a named local: `T *x = m_p ? static_cast<T *>( m_p ) : 0;
  return x;` (StaticShape::shapeFlagsChanged MATCH; `return m_p ? .. : 0;` directly puts the result
  in an EDX temporary and the test in EAX).

- StaticShape::read (0x004576cc) MATCH: a typed sio.read(&x) whose address temp spilled past the
  31-candidate cap was the original form; one fewer candidate came from merging two block-local
  `bool hasString;` (two consecutive name records) into one declared above both. `ssm alloc --solve`
  named the cut; look for two same-named block locals to merge.

- An inline bool result tested straight in `if( p->ssIsPlaybackView() )` takes the scratch round
  next register (ECX); `bool playback = p->ssIsPlaybackView(); if( playback )` makes it a candidate
  the colouring gives EAX, as the original (alloc --scratch: "requested as {EAX}: a candidate").
  HudDlgPrefPopUp::onMessage 95/98 -> MATCH; corrects the registers.md line that a named bool there
  is folded. A named bool for a member call that is not an inline (HostDelegate activateTransport)
  did not help.

- sete in AL where ours has DL, the object pointer loaded before the bool (`mov edx,[ebx+4]; test
  edi,edi; sete al`) -> the bool is a named local of the field type: `UInt8 active = ( group == 0 );
  owner->taskController->flags.active = active;` (a `bool` local adds `lea esi,[field]`; inline form
  no). Vehicle::OrderGuard::execute 226 -> MATCH

- scratch verdict "candidate" at the statement AFTER a call through a member pointer
  (`x->renderImage->f();`), the original one request behind: name the call object
  `VehicleRenderImage *image = ( (Vehicle *) o2 )->clientRenderImage; image->f();` -- the call-this
  as a candidate takes EAX without consuming the round. WeaponArray::applyWeaponLoadout 264 -> MATCH

- scratch verdict "the original round restarted here ... mov esi,eax before it" after `x = (T *) f(
  x );` (a parameter reassigned from a call): the result is a named local first, `T *child = (T *)
  f( x ); x = child;` (its load into ESI is a request, the in-place assignment is not).
  Vehicle::setTrackedTarget 351 -> MATCH; ssDamageState.cpp writes the same child local

- cut (31 candidates), one <temp> too many BELOW THE CUT: each expanded `p.set( a, b )` puts two
  parameter temporaries in the table; `q = r.lowerR;` (a struct copy) puts none.
  GuiComboPopUp::onRender: `q3.set( r.right(), r.bottom() )` -> `q3 = r.lowerR;` then the last
  corner `p1.y = ..; p1.x = ..;` -> `p1.set( x, r.top() )` MATCH (225 -> 297). Read `--frame` for
  which line the extra record is on, then count set()/ctor temporaries above it.

- cut, "o must rank below it: N too heavy" (alloc --solve) in a loop: the heavy local is read
  several times in one arm through a cast; a typed local for the cast in that arm moves those
  mentions off o. buildScopeAndCameraInfo effects loop: `if( ( (Vehicle *) o )->x &&
  gm->getGhostIndex( o ) == -1 ) continue; gm->objectInScope( o );` -> `Vehicle *v = (Vehicle *) o;`
  and v for all three (737 -> 800 of 805). Same file: a single-use corner coordinate `Int32 left =
  r->upperL.x + 1; a.set( left, .. )` matched drawRoundedFrame where the sweep found a locator.

- drawMultiBitmapPanel MATCH (frame/cut): a named `DWORD colour` set in if/else and passed once is
  one allocator entry more than `f( &r, a ? ( b ? X : Y ) : Z )`; in a 40-entry function it pushed
  an inline temp below the 31-cut (array pointer homed). With the ?: in the call, the font written
  `if( !active ) font = res1; else font = c ? res2 : res3;` matched, a form that failed with the
  local present.

- vtable order inside one module (_DATA): bcc32 emits the COMDAT vtables (each with its $xt,
  generated dtor, inline virtuals) at the end of the TU in REVERSE order of first need (ctor, new,
  local object) in compiled bodies; vtables needed only by inline virtuals emitted with another
  vtable come after all of those. Original order X-last-needed first and helper-event tables
  (SimTimerEvent, SimTimeEvent) FIRST -> the class bodies are out-of-line members in the .cpp, not
  inline in the class (ssInitializeServer SSTimerSet::FullSet/DoubleSet/FixedSet)

- A class @X@3$vsn (adjustor thunk block) in the ORIGINAL sitting between two classes functions
  (right after the last of X) means X ends a unit: COMDAT vsn stubs and vtables go after the unit
  text, so one file with both classes puts both vsn at the end and the vtables in the wrong order.
  Split with ssm move into a new file and add it to link.order; an unreferenced .sae from the header
  chain leaves no bytes in the link (ssHudCtrls -> ssHudCloseBox.cpp: 58 vtable pointers and 3
  content bytes fixed)

- image data account: two vtable slots per module wrong (ours: own thunk at slot A, base fn at
  A+0x20; original the reverse) in every subclass of one class -> the override has the wrong NAME:
  the Responder thunk overrides the slot of the function the original names. GuiTextList 0x004e501c
  was onMouseEnter, is onKeyRepeat (Responder slots 4 vs 12); 14 pointers in 6 modules and 7 REF vsn
  stubs fixed

- a file-scope static array of strings whose strings the original pools AFTER a literal of its only
  user (Gui::MapCheat before playerSquad\\...) is a function static of that user, declared among its
  locals after the first statement that uses the earlier literal (ssMapViewSave buildMapObjectList:
  sMapSquadObjectNames, sMapPreviousSensorTime; statics stay in definition order with the file
  statics)

- Cut, one entry fewer: two sibling loops each with its own walking pointer (`for( const char *c =
  squad; ..)`, `for( const char *d = name; ..)`) are one `const char *c;` reused: one table entry
  fewer let the #31 candidate in (ProfileDelegate::onMessage MATCH; with `GuiComboBox *combo = ..;
  combo->getContentTextList()->getSelectedText()` where the original holds the cast result: `mov
  ebx,eax; mov eax,ebx`).

- Cut, two inline parameter temporaries out: an `&&` gate whose last test is an inline (`.. && ev !=
  0 && ssPdTeamsHostileInline( a, b ) ) { body }`) counts the inline's parameters at full weight;
  nesting the last test (`.. && ev != 0 ) { if( inline( a, b ) ) { body } }`, same code) halves them
  and let two later temporaries above the 31-entry cut (ssAreaRunPartDestructionWalk 856/890 ->
  899/900, size as shipped). Prove with `ssm alloc FILE NAME --rewrite SPEC` first.

- A function-level counter shared by an early loop and later loops is ONE table entry; the early
  loop written `for( int i = 0; ..)` with the shared `int i;` declared after it is two entries (both
  may get EBX, no code change): when the original has one loop-pass entry more before a later loop,
  split the first loop off (WaitRoomDelegate::load 1006 -> 1011/1012, also fixed setFont this-load
  order).

- Two register-free table entries proven by `--rewrite pad@P,pad@P` can be named locals for objects
  read once through a cast, created early: GuiPilotSummaryCtrl::load `GuiHeadAnimate *head =
  (GuiHeadAnimate *) ..findControlWithTag(..)` and `SimpleText *skill = ..` plus `newExtent.set( ..
  )` gave the proven 599/605 at the shipped size.

- Herc/Flyer-style giant switches: table weights are integers in 1/256 (arm 256/k+1, then /2+1 per
  if, x4 per loop), so in a deep arm extra halvings floor at 2 and many shape changes (continue
  against a block, operand order) leave the table unchanged; check with --table before trying shapes
  for weight.

- ssAiUpdateMaintainRangeTask (0x0042bc1c) MATCH: alloc --propose said two temporaries just below
  the cut come in and ev (a local of a latched one-shot arm) goes out; `if( latch ) break; latch =
  1; work; break;` -> `if( !latch ) { latch = 1; work; } break;` halves the work once more and drops
  its locals below the cut (with a guessed `ev->time = 0;` removed: it had stood in for the
  reloads).

- Herc::locoTestImage MATCH: a constant store before a struct copy's `lea` (ours) against after it
  (original), the window ending at the start of `{ CollisionSurface surface; if(
  terrain->getSurfaceInfo(..) ) .. }`: the braces made a scope label that ended the window early;
  without the block the window runs to the call and the scheduler hoists the `lea`. Look for a
  declaring `{ }` block right after the hunk (shape: unwrap a declaring block).

- GuiEncyEntry::drawControlBorderBox MATCH (85 -> 88): the top window (RectI box from offset+extent)
  ended at the label of `{ Point2I from(..); Point2I to(..); drawLine2d(..); }` right after it; the
  points at function level (the bottom line's as bottomFrom/bottomTo) let the scheduler see box and
  from/to in one window. -O-S looked like "emission differs" but the window was cut. Before reading
  an order hunk as emission, check whether a declaring block starts right after it.

- Zero initialisers picked EAX, then a fresh round mid-block (largeB EAX after smallB EAX): a
  callee-saved candidate assigned between them (`const char *smallA = 0;` held in EBP) restarts the
  round. Order the declarations so the register-held pointers sit between the homed ones (smallA,
  smallB, largeA, largeB). GuiCompList::loadPlaceholderSlotBitmaps 459 -> MATCH.

- GuiFancyList::columnAtPoint MATCH: a value read in an if test and again in the arm (pt.x of a by-
  value struct) is reused through an optimizer CSE temp (alloc --table @tempN) where the original
  reloads it at each use; `--rewrite -cN` proves it. The cause was the locals: `Int32 toLeft = pt.x
  - x;` declared in the arm makes the CSE, `Int32 toLeft, toRight;` declared at the function top and
  assigned in the arm (toLeft first) reloads: 128/150 -> MATCH.

- ssPdFindEntryByCode( damage, code ) loading EDX before EAX where the original loads EAX (the lea
  hoisted to EBP in both) -> no local: `if( v->esDamageRecord.isKeyMapped( code ) && ( (T *)
  ssPdFindEntryByCode( &v->esDamageRecord, code ) )->queued == 0 )`: inside one && the second
  `&v->m` is the optimizer CSE temporary (argument key 0x40, loaded first); with `if( !..isKeyMapped
  ) continue;` it is recomputed (a lea each). ssAreaRunPartDestructionWalk 0x004756b8 MATCH

- A switch whose later arms home an inline parameter (Play manager copies in slots) while an early
  arm keeps it in a register, with a 0.09 tie tier at the cut: the original has entries counted
  BEFORE those arms; plain `Play( getManager(), .. )` in the late arms plus named locals in the
  early ones (`SimManager *server = SimGame::get()->getManager( SimGame::SERVER ); if( server !=
  getManager() )` in cases 8 and 21, `{ SimManager *m = getManager(); Play( m, .. ); }` in case 7)
  shift the tie group and give the scratch round too (the late copies become free picks).
  Vehicle::updateArtilleryState MATCH

- An inline argument copied (`mov eax,edx` into the inline index) where the original adds into the
  caller register in place: the call goes through a one-line member wrapper on the owning object
  (`instance->setDamageMaterial( entry->material, m )` over `damageMaterialList.setMaterial`): the
  wrapper binds its parameter while the object is still live. A table base loaded as a value (`mov
  edx,TABLE; add edx,ecx`) is a getter returning the array (`ssGetDamageMaterials()[ i ]`, lazy init
  inside). ESDamage::applyNodeMaterialOverride, destroyEntry,
  StaticShape::applyDamageMaterialOverride MATCH.

- A scratch register one place off after a read-then-clear of a flag (`bool c = p->flag; p->flag =
  false; if( c )`) where the round needs one request more with no code: the flag goes through a
  member inline, `bool takeChanged() { bool changed = m_1ac; m_1ac = false; return changed; }`, `if(
  nameField->takeChanged() )`: its `this` is requested though already in EAX.
  WaitRoomDelegate::preRender MATCH.

- StaticShape::playingAnimationsChanged MATCH: alloc --solve said "playing must outrank wasChanged"
  (a loop flag in the arm of `if( wasChanged == true )`, halved). `if( c ) continue; rest` is HALVED
  in the compiler table (5.01), not full as the live model says; `if( c ) continue; else { rest }`
  is full (8, a tie lost by creation order); the +1 that breaks the tie is a dead initialiser on the
  flag hoisted before the loop: `UInt8 playing = false; for(..) { .. if( wasChanged != true )
  continue; else { playing = ..; if( playing == true ) .. } }`.

- A local that must outrank another by less than one definition (alloc --solve "X must outrank Y: it
  is 0.30 short", or --rewrite X@k gives MATCH) can be the dead initialiser of X at its declaration:
  `const char **slot = NULL;` then `slot = fieldAddress(..)` (DynamicDataPlugin::readObjectFields
  136 -> MATCH; the store is dropped, the definition still counts at the block weight). Same in
  StaticShape::playingAnimationsChanged (`UInt8 playing = false;` before the loop). Candidate rule:
  zeroinit on the local the solve names.

- Damage::repair 0x00463ee8 MATCH: `if( slot == 0 ) { gap..; if( !( *r > gap ) ) { fill; return; }
  else if( gap != 0 ) {..} ..; break; } else { link arm }` -- the `else` after the return arm leaves
  the fill if/else end label in the self arm, so the self arm (then-arm) does NOT fold: its mentions
  count whole (remaining 25.04 -> 31.03, above link 30.01); locals declared in place (the frame
  order: the push_back temporary, gap, lgap, agap) also restored the dead jmp after the break. An
  `else` after a return arm is a weight lever, not only a code-order one.

- One local doing two jobs merges two entries weights: ssPostLoadoutActionEvents (one `MountPoint
  *slot` for the scan loop and the chosen mount, 8+3 outranks the byte inRun 8.01, MATCH),
  loadTeamDisableSettings (nameCtrl reused for the team list puts it above content: proved half).
  When --rewrite says X must outrank Y and X shares a register with a later local in the original,
  try one variable for both (mergevar).

- A do body counts x1, a for(;;) body x4: PlayerManager::buildScoreboardColumns MATCH with `for( n =
  1; ; ) { ..; if( size >= 0x31 ) break; }` for both header loops and one function-level n: the
  strnew temporaries x4 outrank n (10 against 24/16), n stays in its slot.  A memory counter beside
  heavier in-loop temporaries: try the do loop as for(;;).

- The 31-entry cut, more entries: Navigation::buildNavigationGrid MATCH by giving each lattice inner
  loop its own `for( Int32 i ..)` while the clearing, ring and node loops share the function a: two
  heavy entries more push the clearing loop c below the cut (pad@20,pad@20 proved it).  Split a
  shared counter where --rewrite pad@P proves more entries (splitcounter).

- a loop counter halved below the 31-entry cut by its enclosing `if` (k 4.54 in `if (!built) { for
  (k = 0; k < N; k++) .. }`) weighs 9 as `for (k = 0; ; ) { ..; k++; if (k >= N) break; }`: the loop
  holds a break, its label stops the if from folding. Same code (the first test dropped either way);
  `alloc --rewrite cK@P` proves it first.

- `* ( n + 1 )` on a candidate n asks {EAX} for its `inc eax` (a scratch request); `n++;` as a
  statement before (or `* ++n`) increments n in its own register with no request: one request fewer,
  the next free scratch register one place back (a flag byte DL -> AL). Same bytes otherwise.

- A byte index widened `xor edx,edx; mov dl,[eax+1]` (ours movzx) and per-arm index homes in two
  arms that each look up a material: ONE `Int32 materialIndex = 0;` above both arms, assigned in
  each (`materialIndex = gridMaterial->index;`), and the second arm through operator[] (`&( *list )[
  materialIndex ]`, darkstar grdRender). VehicleRenderImage::updateGroundMaterial 200/217 -> MATCH.

- ChatPlugin::consoleCallback MATCH (fold rule): `if( c ) { ..; break; } else delete event;` inside
  a plain `if( argc == 2 ) { .. }` keeps the whole block at full weight (the if/else is not directly
  followed by a jump, so the outer if does not fold), the same code as `if( c ) { ..; break; }
  delete event;`; with killChannel as `if( key <= MAX ) { posts } else delete event;` and Say as
  `if( messageName && strlen( messageName ) > MAX ) break; post;` this outranked argc (859 -> 862
  with flushChannels `== manager` Dispatcher arm first). A bodys weight too low by a halving: look
  for an else-after-break the original has.
