
- a function defined inside namespace SimGui but declared at global scope in its callers is an
  unresolved external at link (the scan judges each file alone); the callers need the SimGui
  declaration, and a global one needs to stay outside the namespace block.

- ssm image sizes a module by the longest run of its functions; a function that matches a twin's
  address (matrenderSP and SR, identical code) breaks the run and shifts the module: give it its own
  //@ address.

## Which unit carries a template instance (bcc32 -Jg, ilink32)

Symptom in `ssm image --full`: a module too short or too long by the size of a few template members
(a Vector<T> is dtor 48 + ctor 25 + resize 150..158, 3 bytes of padding each: ~228; ctor + resize
~180; a dtor alone 48), the same amount the other way in a later module, and `ssm map` of the
original's range shows `-` rows labelled `%Vector$t..%::<dtor>/<ctor>/resize` after the unit's own
functions. Measured with test units compiled with ssm.json's flags (Nov 2026):

1. Every instance a unit emits, it emits whole: all 42 members of Vector<T> (inline ones too, out of
   line), all of VectorPtr<T>, MultiHashMap<K,V>, each as its own COMDAT segment. A unit emits an
   instance in exactly two cases:
   a. its constructor is generated or called in the unit: a global or local object, `new`, or an
      object of a class whose constructor is defined (or implicitly generated) in the unit;
   b. the unit names it ONLY where the type need not be complete: a pointer or reference (parameter,
      return type, variable, member), a typedef, a static data member declaration, `T *` in a template
      argument. The element type must be complete by the end of the unit (an incomplete one is a
      compile error, not silence).
   Otherwise it emits nothing, and every call of a non-inline member (resize via push_back/increment,
   reserve, the dtor via `delete p`) is an external reference. "Completing" uses that cancel (b):
   `extern Vector<T> x;`, a by-value member in a class definition (also of a class only pointed to),
   `sizeof`, any member call or inline body (`p->size()`, an unused inline member function that calls
   push_back), and for a VectorPtr<T> its base Vector<void*>. Order does not matter: completion
   anywhere in the unit wins over (b) whether it comes first or last; (a) wins over everything.
2. Within the unit the instances are emitted in the order each was FIRST NAMED (by any kind of
   mention, including one that does not trigger emission), so the order of the `%Vector...` rows in
   the original's unit is the include order of the headers that first name them.
3. ilink32 keeps, per member, the copy in the first object in link order that defines it, and drops
   members nothing refers to (so a unit shows only dtor/ctor/resize, or resize alone). Verified on the
   tree: with main.cpp emitting Vector<SSTimedString> the members land in main, not in
   ssShippedCSDelegate (the one that uses them), and the link stays clean.
4. A class's vtable `@C@3` and its this-adjusting thunks `@C@3$vsn` are emitted by every unit that
   defines (or inline-expands) C's constructor or destructor, not by one that defines only virtuals;
   with several such classes in a unit they come out last-defined first (H::H then K::K -> K's table,
   then H's). So a `$vsn` of class A after class B's functions, in B's unit, means A's constructor is
   in that unit: one unit (HudButton + HudForceExitButton, HudMtrTimer + HudTimerEvent), not a
   template question.

Fixes, in the order to try: drop an include that only brings a completing (or an emitting) mention
the unit does not need (simTerrain.h, itrSheetManager.h had gOGLSfc.h's `static Vector<InterestEntry>`,
which made main emit it); move an `extern Vector<T> x;` out of a header the emitting unit includes and
into the units that use x, leaving the header a typedef (`typedef Vector<SSOrderEntry> SSOrderList;`,
`SSFormationTable`, `SSTimedStringList`, each used by the definition); include the header that names
it where the original unit plainly would (hercPlugin.h -> ssSquadOrder.h, esBasePlugin.h ->
ssOrderList.h); fold two files into one unit for rule 4. Read the original's `__tpdsc__` strings in
a -x unit's code (ssCpuPreferences: "Vector<FormationDefinition> *", "Vector<const char *>") for the
names the original's headers used.

- a header-static series in a unit the original does not start with one (ssOnAddInit) adds ~244
  bytes and shifts every later module; and a unit whose first function is DIFF leaves its series
  unclaimed, so link.order derives its address late and the previous module reads 244 short (ssBeam
  / esDropPointGroup): measurement artifact, not a size bug.

- a Vector instance the original names but our headers do not (its type descriptor string in a -x
  unit is the evidence, e.g. "Vector<FormationDefinition> *" in ssCpuPreferences) comes from a
  header typedef of the real type; a stand-in header naming another Vector (gOGLSfc.h
  sm_interestVector) gives the same byte count but the wrong instance. Include the real header
  (ssSquadOrder.h) where the stand-in was and drop the stand-in.

- emitting an instance changes only the .text a unit offers, except in the -x units (cpuSpeed.cpp,
  ssCpuPreferences.cpp): there each emitted instance adds its exception tables to the unit's own
  _DATA, and the _STCON0_ turns REF (+0x90 bytes for one Vector<T>). A header cut that makes many
  units emit is checked by those two and by the link (ssm link, then who defines the instance), not
  by the scan's verdicts, which stay MATCH.

- a header that every unit of a family includes (the subsystem query series: ssSubsystemQueries.h ->
  ssSubsystemRecords.h -> ssDamageDecl.h) can name a template only if the whole family also
  completes it, so the unit the original has emit it (the turbine unit, 0x0040f01c) must differ from
  its siblings by a header, not by the series. Vector<ComponentDefinition>: the series needs the
  Damage class (Damage::Component is nested), so the builder that takes the Vectors by pointer is
  ESDamage's (it is called on the ESDamage the vehicle embeds), and ESDamage and the two row types
  live in damage.h; VehicleDefinition (by-value Vectors: completes) in ssVehicleDefShipped.h; the
  Vehicle header needs only MountPoint (ssVehicleMountRows.h) and a forward VehicleDefinition. The
  turbine unit includes the Vehicle header, so it names and does not complete; every unit that reads
  a definition's fields includes ssVehicleDefShipped.h itself.

- a header pulled in only for a pointer member's type can be what names an instance: Vehicle's
  explosion carrier at +0x69c, typed SimPartDebris *, made ssTankPhysics include SimPartDebris.h ->
  ts_partInstance.h (Vector<PartInstance *> & parameters) and emit it ahead of ssTankImpacts. Every
  reader uses only the SimDebris / SimMovement side; typed SimDebris * the unit includes simdebris.h.

- Vector<const char *> (PlayerManager.cpp, 0x0042475c; it emits by its local `list( 5 )`): every
  unit between main.cpp and it names the type, by console.h (getLog, exportVariables: identical to
  Tribes') or by ts_shape.h's static fUtilityDetails (identical to Tribes'), and must complete it.
  ssInputConfig.cpp (data equal to the original's, no grdFile.h literals) names it only by
  console.h, so completion must reach console.h's includers; an `extern Vector<const char *>
  consoleLog;` in console.h (console.cpp's static made global) does that for editCamera,
  ssInputConfig, ssDataStore, ssMountableTypes, ssTeamRelation with no regression, but the nine
  vehicle subsystem units (ssArmorSubsystem .. ssSubsystemEnable) name it only by ssVehicleShipped.h
  -> ts_shapeInst.h -> ts_shape.h and include no console.h. Not committed: two unsupported edits
  (the extern, and console.h in the Vehicle header). Evidence for either would settle it.
  Measured since (Nov 2026, not settled): of the 20 units main.cpp..PlayerManager.cpp, the 14 that
  emit (editCamera, ssInputConfig, the nine subsystems, ssDataStore, ssMountableTypes,
  ssTeamRelation) share only CRT, windows, Core, Ml and Sim headers (the intersection of their
  include sets from cpp32's line-marked output): no game header and no header of console.h's or
  ts_shape.h's own chain. So one header cannot be the cause unless it is one of those engine
  headers (all identical to Tribes' apart from the shipped-form tweaks), or the original's units
  included a game header ours do not. The six that do not emit (main, ssCameraOrbit, simCameraEasy,
  ssForceScopeHandler, ssDatPlugin, FearPlayerPSC) either do not name it (ssForceScopeHandler) or
  complete it by ssCampaignSquadState.h's by-value `stringEntries` (ssMissionBriefState.h's extern
  in main, ssDatPlugin). No constraint from later units: ssCpuPreferences defines a global
  Vector<const char *> (case a, emits whatever the headers do) and cpuSpeed.cpp has no address.
  What the original does show: in PlayerManager's unit the kept instances run Vector<char *>,
  Vector<int>, Vector<const char *>, Vector<PlayerRep *>, i.e. (rule 2) the type is first named
  after volstrm.h's Vector<int> members and before PlayerManager.h's playerReps, where ts_shape.h
  and console.h sit; the only "Vector<const char *>" descriptors are ssCpuPreferences' (-x), so
  descriptors say nothing about the naming units. CMDConsole::getLog is `mov eax,0x771040; ret`
  (a static or a global: either), fUtilityDetails (0x00775ec0) is read by markUtilityDetails and
  StaticShape only.

- an unreferenced function the original keeps (an unclaimed start with no xrefs, in the middle of a
  unit) is often the twin of a neighbour: a reverse lookup (ssDamageComponentName beside
  ssDamageFindComponentCode) or a tag setter that calls the existing text resolver
  (GuiButton::setText2Tag). A "dead default" literal kept for the pool (printArmorAndShieldStatus
  "none") was standing in for such a function; writing it lets the contortion go.

- a "type descriptor ... ours N, original M" row in ssm image --why is a class or template argument
  with another name: bin/ssm data 0xVA M prints the original name (Reactor, MountPoint,
  Damage::CollisionImageProfile, HardPointDefinition, ScoreRowInfo); rename the type tree-wide. A
  descriptor whose base count is 0 means the class has no base (ScoreRowInfo was StringArray +
  derived: one struct).

- one-line virtuals that sit after a unit's _STCON0_/_STDES0_ and COMDAT destructors, in vtable slot
  order, are inline in the class body; the unit that emits the vtable (the one with the constructor)
  lays them out. Tank's getPreviewAnimationSequenceIndex/getContactNormal/isNotDestroyed/getHeading
  and Vehicle::getAnimationThread at 0x00431f30..: moving them inline fixed tank.cpp's _STCON0_ and
  removed a fake unit (ssHercQuery.cpp).

- a header static series function (ssArmorQueryValue) unclaimed just before a unit's first function
  means that unit includes the series header first: add the include as the first line (four
  subsystem units, +4 matched).

- a static "first-call latch" byte that is set once and read nowhere, beside a file-static object
  with a constructor, is the compiler guard of a function-local static: declare `static T x;` inside
  the function just before its first use (the guard test sits there), and the file loses a _STCON0_
  the original does not have (ssMapViewSave onPreRender, Point2I lastPosition). An array of Point2F
  at file scope costs a vector_new in _STCON0_; the original had a plain float [N][2].

- a 1-8 byte unclaimed start in a unit (ret / xor eax,eax;ret / a forward to Parent:: / a two-entry
  $vsn gap) is usually a virtual override the original has and we inherit: Ghidra xrefs-to gives the
  vtable slot (an annotated `ssm data` of the vtable names the neighbours), then write the empty
  override, or make the "new virtual" a Responder-side override (IRCDelegate onKeyDown/onMessage).
  Among a unit COMDAT instances it is an inline in the class body (HudLayout
  processEvent/processQuery, HudMtrTimer::findHitControl).

- which statics land in _DATA (test units, ssm.json's flags): any initialiser, even `= { 0 }` or one
  element of a struct array, or a 2-D table with fewer rows than its bound (the rest zeros), puts the
  whole object in _DATA; no initialiser is _BSS (static or global); an unreferenced initialised
  static is kept. Char arrays are 1-aligned, int/pointer data 4-aligned.

- the dust unit (ssDustPool.cpp): its pool opens `.dtb .dtf .sae` (grdFile.h, then simAction.h:
  fixed, 11 of 11 references agree). Between sDustShapeByMaterial (0x006ce908, 150 bytes) and onAdd's
  shapeNames initialiser (0x006d7018) the original has 34424..34426 zero bytes nothing refers to: one
  or more initialised statics defined after the table and before onAdd (a char array of 34423..34426
  bytes starting at 0x006ce99e, or 4-aligned data of exactly 34424 = 2^3 x 13 x 331 from 0x006ce9a0).
  No count of this unit divides it (15 kinds, 10 materials, 50 entries, 11 shapes, PoolEntry 0xa4,
  fxRenderImage 0x90, PoolBlock 0x10, DustManager 0x4fc); the table as a [M][15] with only 10 rows
  given would need M = 2305. The code indexes the table as [material][kind] (`lea edx,[ecx+table]` on
  material*15, then `[edx+kind]`). Nothing written: no declaration is supported beyond "an
  unreferenced zero-initialised static of that size".

- a geometry/table struct whose ctor takes leas of sub-objects (some dead, some reused as the base
  of a vector_new) has members that are structs with a GENERATED ctor (they hold a Point2I or an
  array of a class with a ctor): wrap the fields from each lea to the next in such a struct; a user-
  written empty ctor emits no lea (HudShieldsGeometry 2 leas, HudRadarGeometry 7: both MATCH)

- a $vsn thunk table one entry short, or thunks to a stand-in 'new virtual' after the Responder
  ones, means the class overrides a Responder virtual we named as a new slot (GuiIRCListBox slot 70
  = onRightMouseDown, its subclasses' slot 71 = onRightMouseUp); unclaimed 3-byte ret bodies (mov
  al,1 / xor eax,eax) the first thunks jump to are inline loseFirstResponder/becomeFirstResponder in
  the class body (GuiHiddenButton, HudMeterCheckBox)

- an extra type descriptor after a unit's own (DataBlockManager::DataBlockBase, 72 bytes, nothing
  refers to it) is the BASE of a descriptor the unit emits: the +4 pointer of the derived descriptor
  (ssm data on it) names it; SSVehicleQuotaRecord was SaveGame::Inventory :
  DataBlockManager::DataBlockBase (the 12-byte campaign block header), ssDelegateRegistrations -72
  -> 0

- a _BSS variable that sits in the original right after another module's statics (simGuiTagsEngine:
  SimGui::dummy_link, written by GuiCanvas::GuiCanvas) belongs to that module, not to the one whose
  code order puts it earlier; `ssm image MODULE --why --seg _BSS` shows the room (-4/+4 across a
  neighbour with no address)

- image _DATA rows with "-N no address between rbgfx members" are data-only library members linked
  last: g_contxt.asm (_gfxPDC, 668 bytes) and g_timer.asm (176) are exactly g_ddraw -668 and
  p_txcach -176; they need a place in link.order

- a size pair in ssm image where one module is short by N bytes of REF/MATCH rows "library member
  X.asm" in _TEXT and a _DATA module is short by exactly the data size of a pulled library member
  (map: C=DATA ... RBGFX.LIB|member) is a pulled member link.order does not name; find its code
  address from its symbols and name it by hand after the module it follows (g_timer after l_raster,
  g_contxt after b_draw: _DATA 11 -> 9)

- an unreferenced initialised static can only sit at the HEAD of a unit data (initialised statics
  come before the string pool), so 4-byte tails after a pool belong to the next unit: ssTankLoco,
  ssScanXList, ssTicker, ssServerCommands (1.0f); types.obj (RealF constants) goes after
  threadBase.cpp in link.order; consoleLog extern in console.h plus console.h in ssVehicleShipped.h
  makes PlayerManager.cpp and editCamera.cpp +0 in .text

- an unclaimed start with compares that have no branches (cmp [eax+4],0; test byte [eax+0x18],1 in a
  list walk) is a debug check whose asserts are compiled out, kept because nothing strips an
  unreferenced static: Tribes has the text (MDFmem.cpp Heapcheck, word for word, for memory.cpp
  0x004491b4). Grep Tribes for the neighbours (MemoryError) before writing one.
