//
// turret.cpp -- the original Turret's constructor, destructor, initTurretStateFields and owner
// list. This file used to hold Tribes' Turret (Sensor-derived, TurretData,
// shoot/trackAndFire/...), none of which is in Starsiege.exe.
//
// Every body was read from its first instruction.
//

#include <grdFile.h>                 // the pool opens .dtb .dtf (default-argument literals), then .sae
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <turret.h>
#include <simGame.h>
#include <weaponArray.h>
#include <ssMountGroup.h>
#include <ssComponentRotation.h>
#include <ssSquadOrder.h>
#include <weaponArrayMountEvent.h>
#include <ssTeamRelation.h>
#include <shapeGroupRep.h>
#include <ssHercQuery.h>
#include <triggerCommand.h>
#include <ssSubsysSensor.h>
#include <ssAiStateNet.h>
#include <ssDeathPredicate.h>
#include <oneShotScoper.h>
#include <netGhostManager.h>           // stable build: Net::setLastError (Turret::unpackUpdate)
#line 29
#include <simdebris.h>
#include <ssProjectileDefinitionStore.h>
#include <BayWatch.h>
#include <soundFX.h>
#include <ssRandomScale.h>
#include <ssAngles.h>


// THE registration: TaggedClass<Turret> with tag 'TRRT' and 0x109; the class name conversion is the TaggedClass
// constructor's.  The same initialiser then builds the turret registry
// Vector<void*>( 5 ) (newTurret in ssDatPlugin.cpp appends to it), so the registry is defined
// here, after the tag, as the one initialiser has it.  getClass is the macro's.
IMPLEMENT_PERSISTENT_TAGS( Turret, FOURCC( 'T', 'R', 'R', 'T' ), SS_TURRET_GHOST_TAG );
VectorPtr<SSTurretDefinition*> gSsTurretDefinitions;

// The byte the mission editor's 0x419 event (sub-code 0x1f) stores through
// Turret::processEvent; advanceDamageBitHistory is its only reader.  Defined before the
// functions because the original's statics run this byte, the order table, then the "head " image.
UInt8 gSSTurretDamageBitHistoryDisabled = 0;

// The order console command's name table; its literals open the pool (after the header
// ones), so it is defined here and not inside lookupTurretOrderByName.
static const struct { const char *name; UInt32 code; } gTurretOrderTable[ 4 ] =
{
   { "Attack",         SquadCommandAttack },
   { "HoldFire",       SquadCommandHoldFire },
   { "UseActiveRadar", SquadCommandUseActiveRadar },
   { "ShutDown",       SquadCommandShutDown }
};

//---------------------------------------------------------------------------------------------
// The string copy the original bodies inline: a null test on the argument (never folded for an array argument),
// new char[ strlen + 1 ], strcpy (`repnz scasb` + `rep movsd`).
static inline char *turretStrNew( const char *s )
{
   return !s ? 0 : strcpy( new char[ strlen( s ) + 1 ], s );
}

//---------------------------------------------------------------------------------------------
// The original Sensor record's constructor, as the Turret's sensor member calls it, is
// Sensor::Sensor (ssVehicleClass.cpp): the Vehicle's sensor member is the same type.


//---------------------------------------------------------------------------------------------
// The 16-bit angle quantiser packUpdate expands inline twice: (radians + pi) * (1 / 2pi) rounded to float32, wrapped into (-1, 1) by a
// float -> int truncation, * 65534 + 0.5, truncated (the Flyer's and Tank's expression).  A macro, not a function:
// a function takes its argument through a stack copy the original expansion does not have.
#define TURRET_QUANTISE_ANGLE16( dst, radians ) \
   { \
      float t = (float) ( ( (radians) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) ); \
      (dst) = (Int32) ( ( t > 1.0f ? t - (Int32) t \
                                   : t < -1.0f ? t - ( (Int32) t - 1 ) \
                                               : t ) * 65534.0f + 0.5f ); \
   }

// The decoder: q * (1/65534) * 2pi - pi, with the ten-byte 1/65534 and the doubles 2pi / pi.
// A macro for the same reason as the quantiser: its expansion keeps the constants in the code segment's pool.
#define TURRET_DEQUANTISE_ANGLE16( q ) \
   ( (float) ( (double) ( (long double) (q) * ( 1.0L / 65534.0L ) ) * SS_TWO_PI - M_PI ) )



//---------------------------------------------------------------------------------------------
// The distance to another object's position; 0 when there is none.
// The inline |a - b| the original body expands: a copy of a, b subtracted in place, both operands held by address.
static inline float turretPointDistance( const Point3F &a, const Point3F &b )
{
   Point3F delta = a;
   delta -= b;
   return delta.len();
}


//---------------------------------------------------------------------------------------------
// Score one mount's readiness to fire at the current target into its record's readiness (0 for no weapon, a
// weapon not ready, a target out of its arm distance or range, or a weapon that is out of ammunition or energy).  The score is the
// mean of the terms that applied: ammunition (or energy) left, the range fraction, the charge.

// The inline predicate the readiness score expands: `!` on the weapon type's ammunition flag, returned as a byte (the bcc32 lowering of an inlined `!bool`;
// written inline in the `if` it folds to a plain test).
static inline UInt8 turretWeaponRunsOnEnergy( Weapon *weapon )
{
   return !weapon->typeDefinition->usesAmmo;
}


// SimObject::manager is protected; a derived access type reads it the way the original inline member load does.
class SSCrTurretAccess : public Turret
{
public:
   SimManager *getRawManager() { return manager; }
};

// The mount fetch, including its bounds guard: an inlined Vector::operator[] guard. In two of the
// three wrappers it is dead, the loop having tested `i` against the same count, but in
// Turret::updateMountReadyFlags it is live: that loop counts against a different object's count
// and only the guard stops the fetch running off the mount array, so the guard is reproduced.
// The Vehicle's WeaponArray is a declared member, so the same fetch is typed there: the guard is
// the tVector's count and the stride is the HardPoint record.
static inline Weapon *hardPointAt( WeaponArray *weaponArray, Int32 i )
{
   if( i < weaponArray->mounts.size() )
      return weaponArray->mounts[ i ].mount.shippedWeapon;

   return 0;
}

// The same fetch written guard-first, the form WeaponArray::anyMountReady's registers come closest with
// (the other wrappers compile closer with the form above).
static inline Weapon *mountAtGuardFirst( WeaponArray *weaponArray, Int32 i )
{
   if( weaponArray->mounts.size() <= i )
      return 0;

   return weaponArray->mounts[ i ].mount.shippedWeapon;
}


// The refire predicate: the comparison is `>=`, and an unordered compare falls to the not-taken
// arm, i.e. not ready. The original loads and tests the charge-time byte twice in a row at all
// three sites; the second test can never fail, so the arm it guards is dead, and the duplication
// is not reproduced. The caller must have established `mount != 0`; the three wrappers do not
// agree on what a null mount means.
// Returns the byte, not a bool: a bool return makes Borland add a normalisation
// the original does not have.
static inline UInt8 mountFires( Weapon *mount )
{
   return mount->typeDefinition->hasChargeTime;
}

static inline bool mountRefireReady( Weapon *mount )
{
   return ( mount->getManager()->getCurrentTime() - mount->chargeStartTime )
          >= mount->typeDefinition->chargeTime;
}


using namespace SSMountGroupLayout;


// The mount fetch with its bounds guard, inlined at every use site and identical at each; the
// guard is reproduced even where it is dead (live in the Turret pair, whose loop bound comes from
// a different object; it cannot fire in the Vehicle pair). The weapon array pointer is re-read
// from the receiver on every iteration, not hoisted: a loop body that can see a reseated array is
// a different function from one that cannot.
static inline Weapon *mountWeaponAt( WeaponArray *weaponArray, Int32 i )
{
   if( i < weaponArray->mounts.size() )
      return weaponArray->mounts[ i ].mount.shippedWeapon;

   return 0;
}

// The group id of a mount is the weapon's type id: two mounts are in the same group when they
// carry the same weapon type.
static inline Int32 mountGroupOf( Weapon *weapon )
{
   return weapon->typeId;
}

// The loop bounds of the group walks are re-evaluated on every iteration by the original. In the
// Turret it is a second object's count, which can exceed the weapon array's own and so keeps the
// fetch guard alive; it is written out where it is used, because a helper around it adds a
// parameter copy the original does not have. In the Vehicle it is the weapon array's own count.


// StaticShape's constructor, the vtable, then the members in declaration order: the twelve mount
// records, the random source, the ESDamage, the shield record, the Reactor, the Sensor, the
// inline Damage::Component, five DeltaTimers and three vectors. The body is the one call (the
// BitSet32 member before it is built inline).
//@WRITTEN 0x00443e50 Turret::Turret
Turret::Turret()
   : randomSource( 0x8377 )
{
   // stateFlags( 0 ) is the BitSet32 member's own constructor.
   initTurretStateFields();
}

// Every field's starting value, then the twelve mount records.
//@WRITTEN 0x00443f9c Turret::initTurretStateFields
void Turret::initTurretStateFields()
{
   type |= TurretTypeMask;
   definitionId      = 0; definition = 0;   // stable build: was left unset
   weaponArray = 0;
   currentTarget = 0;
   targetReserved      = 0;
   deployThread = 0;
   componentTransform = 0;
   pendingMountEffects = 0;
   targetAngle = 0.0f;
   currentAngle = 0.0f;
   aimOffsetX = 0.0f;
   sentTargetAngle = 0.0f;
   sentAimOffsetX  = 0.0f;
   targetScore      = 0;
   hasTarget = 0;
   firingPoint.set( 0.0f, 0.0f, 0.0f );
   acquireRange      = 200.0f;
   acquireRangeMargin     = 50.0f;
   angularRate = 1.0f;
   aimAccuracy     = 1.0f;
   weaponArrayScale     = 0.8f;
   teamMask = 1;
   fireNetName     = 0;
   mountTeardownInterval      = 2.0f;
   firingSolutionInterval      = 0.2f;
   aiEvaluateInterval      = 0.2f;
   ghostRefreshInterval      = 7.0f;
   spareInterval      = 9.0f;
   acknowledgeAllAnimationSequences = false;
   stateFlags = 0;

   for( Int32 i = 0; i < 12; i++ )
   {
      mountRecords[ i ].weaponTypeId = IDWEA_BLAS;
      mountRecords[ i ].netPoint.set( 0.0f, 0.0f, 0.0f );
      mountRecords[ i ].aimNetwork  = 0;
      mountRecords[ i ].rangeRatio    = 0.0f;
      mountRecords[ i ].chargeReady   = 0.0f;
      mountRecords[ i ].readiness    = 0.0f;
      mountRecords[ i ].fireProbability    = 0.0f;
      mountRecords[ i ].netScale = 1.0f;
   }
   m_structureScripts.refreshPending = true;
}

// The members in reverse, then ~StaticShape.
//@WRITTEN 0x00444108 Turret::~Turret
Turret::~Turret()
{
   // The member destructors, ~Damage on the ESDamage among them, are the compiler's.
}

// StaticShape::refreshStructureScriptHooks on the turret's own hook names: while the refresh is
// pending the first five slots (the sixth, onScan, is not a turret hook) are freed with unrolled
// operator delete[] calls (no null test, the slots left dangling until refilled) and looked up
// again by "turret::on...", the name read once; the flag is then cleared. The whole body is
// gated, as in the base class's.
//@WRITTEN 0x004441ac Turret::refreshStructureScriptHooks
void Turret::refreshStructureScriptHooks()
{
   if( m_structureScripts.refreshPending )
   {
      delete [] m_structureScripts.hookFunctions[ SSStructureOnAdd ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnAttacked ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnEnabled ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnDisabled ];
      delete [] m_structureScripts.hookFunctions[ SSStructureOnDestroyed ];

      const char *name = getName();
      lookupScriptFunction( "turret::onAdd", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnAdd ] );
      lookupScriptFunction( "turret::onAttacked", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnAttacked ] );
      lookupScriptFunction( "turret::onEnabled", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnEnabled ] );
      lookupScriptFunction( "turret::onDisabled", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnDisabled ] );
      lookupScriptFunction( "turret::onDestroyed", name,
                        &m_structureScripts.hookFunctions[ SSStructureOnDestroyed ] );

      m_structureScripts.refreshPending = false;
   }
}

// On the authoritative object (manager == getManager( server )) of a destroyed turret, every
// mount the definition counts that holds an item throws its debris and is deleted; the flag is
// then pushed to the clients (mask 0x100000). The mount lookup is the inline getMountItem; there
// is no lower bound.
//@WRITTEN 0x00444274 Turret::shapeFlagsChanged
void Turret::shapeFlagsChanged()
{
   StaticShape::shapeFlagsChanged();

   SimManager *m = manager;
   if( m && m == SimGame::get()->getManager( SimGame::SERVER ) && getIsDestroyed() )
   {
      for( Int32 i = 0; i < definition->mountCount; i++ )
      {
         if( weaponArray->getMountItem( i ) )
         {
            shedMountDebris( i, 0 );
            weaponArray->deleteMountedItem( i );
         }
      }
      setMaskBits( NetMaskMountState );
   }
}

// The key picks the turret definition (the registry scan, no miss test); its shape and hulk names
// go to SimTSShape; the fire-net name is copied (retail 1.000 0x442F84 does not free the previous
// copy; the stable build does); the re-arm byte
#line 321
// is taken over; then the shape-bound bring-up runs.
//@WRITTEN 0x00444310 Turret::bindShapeDefinition
void Turret::bindShapeDefinition( Int32 key )
{
   definitionId = key;
   definition = findTurretDefinition( key );
   setShapeName( definition->shapeName );
   setHulkName( definition->hulkName );
   delete [] ( (UInt8 *) fireNetName );      // stable build: read() or an earlier bind set it
#line 329
   fireNetName = turretStrNew( definition->fireNet );
   reArmable = definition->reArmable;
   initVehicleAfterShapeBind();
}

// The turret registry scan on the key.
//@WRITTEN 0x004443ac findTurretDefinition
SSTurretDefinition *findTurretDefinition( Int32 key )
{
   for( int i = 0; i < gSsTurretDefinitions.size(); i++ )
      if( key == gSsTurretDefinitions[ i ]->turretId )
         return gSsTurretDefinitions[ i ];
   return 0;
}

// Exactly one argument, the definition key: anything else prints the usage (the original spelling
// "argment" kept) and refuses. The key binds the definition (bindShapeDefinition, which does the
// registry lookup), and the type word gets bit 0x10000 (StaticShape::processArguments sets the
// same bit from "true"/"false"; this override does not call it).
//@WRITTEN 0x004443e0 Turret::processArguments
bool Turret::processArguments( int argc, const char **argv )
{
   if( argc != 1 )
   {
      Console->printf( "Turret: one argment required (base tag)" );
      return false;
   }
   if( !findTurretDefinition( atoi( argv[ 0 ] ) ) ) return false;   // stable build: no such turret
   bindShapeDefinition( atoi( argv[ 0 ] ) );
   type.set( SSTargetableObjectType );
   return true;
}

//---------------------------------------------------------------------------------------------
// With a shape instance the turret joins set 0xc; on the server it then gets its subsystems: the damage component
// at 100/100, the sensor bound to component 0x19b with a full detail scale, the reactor (0xe6) and the shield (1), the shield's
// drain pointed at the reactor and the target, and the reactor's spawn sound latch.  Every turret runs the node bring-up; the
// server also loads the targeting Bayes net named by the fire-net string.
//@WRITTEN 0x00444420 Turret::initVehicleAfterShapeBind
void Turret::initVehicleAfterShapeBind()
{
   if( shapeInstance )
   {
      addToSet( (SimObjectId) 0xc );
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      {
         damageComponent.maxHits = 100.0f;
         damageComponent.curHits = 100.0f;
         sensorRecord.bindSensor( 0x19b, &damageComponent );
         float full = 1.0f, floor = 0.01f, ceiling = 1.0f;
         sensorRecord.detailScale = max( floor, min( full, ceiling ) );
         reactorRecord.bindReactorEntry( 0xe6, 0 );
         shieldRecord.bindShield( 1, 0 );
         shieldRecord.setSinkAndSource( &reactorRecord, &currentTarget );
         playRemoteVehicleSpawnSound();
      }
   }
   initVehicleComponentsAndNodes();
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      bindTargetingBayesNets( fireNetName );
}

//---------------------------------------------------------------------------------------------
// Resets the run state (flags 0x4 | 0x100, no target, no component
// transform), arms the five timers, then, WITH a shape instance: collects the nodes "head0" .. "headN"-style (the first is looked up as
// "head0" and its transform becomes the component transform; then "head", "head0", "head1" ... each node takes the component transform
// and so do its children), switches them on, finds the "coll0" detail, and starts the deploy thread at sequence 0 when the shape has
// sequences (the nodes go inactive otherwise).  The weapon slots are built from the definition's hard points and the loadout applied
// to every mount; on the server the mounted items are cleared and re-posted from the mount weapon ids, the sensor mode follows flag
//@WRITTEN 0x0044453c Turret::initVehicleComponentsAndNodes
void Turret::initVehicleComponentsAndNodes()
{
   stateFlags = 0;
   stateFlags.set( TurretHoldPosition );
   stateFlags.set( TurretUseActiveRadar );
   currentTarget = 0;
   hasTarget = 0;
   currentAngle = 0.0f;
   targetAngle = 0.0f;
   componentTransform = 0;
   mountTeardownTimer.set( mountTeardownInterval, true, 0.0f );
   firingSolutionTimer.set( firingSolutionInterval, true, 0.0f );
   aiEvaluateTimer.set( aiEvaluateInterval, true, 0.0f );
   ghostRefreshTimer.set( ghostRefreshInterval, true, 0.0f );
   spareTimer.set( spareInterval, false, 0.0f );

   ESShapeInstance *shape = shapeInstance;
   if( shape )
   {
      vFE4.clear();
      TS::ShapeInstance::NodeInstance *head = shape->getNode( shape->getShape().findNode( "head0" ) );
      componentTransform = head->fpTransform;
      char name[ 6 ] = "head ";
      name[ 4 ] = 0;
      int node;
      while( ( node = shape->getShape().findNode( name ) ) != -1 )
      {
         vFE4.push_back( node );
         TS::ShapeInstance::NodeInstance *instance = shape->getNode( node );
         instance->fpTransform = componentTransform;
         for( TS::ShapeInstance::NodeInstance *child = instance->fpChild; child; child = child->fpNext )
            child->fpParentTransform = componentTransform;
         if( name[ 4 ] == 0 )
            name[ 4 ] = '0';
         else
            name[ 4 ]++;
      }
      setComponentNodeVisibility( true );
      collisionDetail = shape->getShape().findDetail( "coll0" );
      if( shape->getShape().fSequences.size() )
      {
         if( !shape->threadCount() )
            deployThread = shape->CreateThread();
         deployThread->SetSequence( 0, 0.0f, true );
         deployThread->setTimeScale( 1.0f );
         deployThread->SetPosition( 0.0f );
         shape->animateRoot();
         shape->commitDetailLevelAndUpdate();
      }
      else
      {
         setComponentNodeVisibility( false );
         deployThread = 0;
      }
      weaponArray->buildWeaponSlotsFromInventory( definition->hardPoints );
      weaponArray->applyLoadoutToAllMounts( shapeInstance, &esDamage,
                                            getId(), &reactorRecord );
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      {
         weaponArray->deleteAllMountedItems();
         for( Int32 i = 0; i < definition->mountCount; i++ )
            postComponentMountEvent( i, mountRecords[ i ].weaponTypeId );
         sensorRecord.setModeAndRefresh( stateFlags.test( TurretUseActiveRadar ) ? 0 : 1 );
         UInt8 mask = teamMask;
         sensorRecord.ownTeamMask = mask;
      }
   }
   stateFlags.set( TurretComponentsReady );
}

//---------------------------------------------------------------------------------------------
// setTeamMask override: StaticShape's setTeamMask (qualified: the team byte and mask), the byte
// copied into the sensor record (the team mask its own query answers), and the target let go (setTarget( 0
// ): the old target
// may be a friend now).
//@WRITTEN 0x004447e4 Turret::setTeamMask
void Turret::setTeamMask( Int32 team )
{
   StaticShape::setTeamMask( team );
   UInt8 mask = teamMask;
   sensorRecord.ownTeamMask = mask;
   setTarget( 0 );
}

//---------------------------------------------------------------------------------------------
// onAdd: StaticShape's onAdd (qualified; false stops here); the server files the turret in the
// "MissionCleanup" set; then the weapon array is built (a null `new` is stored through), scaled by
// weaponArrayScale, added to the manager and watched for deletion; a turret with a definition key binds it.
//@WRITTEN 0x00444808 Turret::onAdd
bool Turret::onAdd()
{
   if( !StaticShape::onAdd() )
      return false;

   if( manager->isServer() )
      addToSet( "MissionCleanup" );

   weaponArray = new WeaponArray;
   weaponArray->createScaledInstanceRecord( weaponArrayScale );
   manager->addObject( weaponArray );
   deleteNotify( weaponArray );
   if( definitionId > 0 )
      bindShapeDefinition( definitionId );
   return true;
}

//---------------------------------------------------------------------------------------------
// onRemove.  With a weapon array: each mount's targeting net is deleted (the delete has no null test and the
// slot is nulled), the array is let go -- on the server side a manager still owns it, so it gets the empty loadout
// and is queued for deletion; otherwise it is deleted at once -- and the pointer is nulled.
// The fire network name is freed (no null test) and nulled, then StaticShape's onRemove (qualified).
// Vehicle::onRemove has the same weapon array release.
//@WRITTEN 0x0044489c Turret::onRemove
void Turret::onRemove()
{
   if( weaponArray && definition )   // stable build: never set up
   {
      for( Int32 i = 0; i < definition->mountCount; i++ )
      {
         delete mountRecords[ i ].aimNetwork;
         mountRecords[ i ].aimNetwork = 0;
      }
      clearNotify( weaponArray );
      if( weaponArray->getManager() )
      {
         UInt8 mountTypes[ 13 ];
         memset( mountTypes, 0, 13 );
         mountTypes[ 0 ] = (UInt8) weaponArray->mounts.size();
         weaponArray->applyWeaponLoadout( mountTypes );
         weaponArray->deleteObject();
      }
      else
         delete weaponArray;
      weaponArray = 0;
   }

   delete [] ( (UInt8 *) fireNetName );
   fireNetName = 0;
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// onDeleteNotify.  StaticShape's fire-link bookkeeping (called qualified), then a deleted weapon array
// is forgotten and a deleted target is let go through setTarget( 0 ).
//@WRITTEN 0x00444968 Turret::onDeleteNotify
void Turret::onDeleteNotify( SimObject *object )
{
   StaticShape::onDeleteNotify( object );
   if( object == weaponArray )
      weaponArray = 0;
   if( object == currentTarget )
      setTarget( 0 );
}

//---------------------------------------------------------------------------------------------
// The processEvent virtual.  A removed or deleted object answers
// false.  The cases are one Borland switch (a compare tree around 0x420); every arm returns its callee's answer, the default is
// StaticShape::processEvent.
//@WRITTEN 0x004449a0 Turret::processEvent
bool Turret::processEvent( const SimEvent *event )
{
   if( isRemoved() )
      return false;

   switch( event->type )
   {
      case SimDamageEventType:
         return onSimDamageEvent( (SimDamageEvent *) event );
      case SS_EV_WEAPON_ARRAY_MOUNT:
         return onWeaponArrayMountEvent( (const WeaponArrayMountEvent *) event );
      case SimTimerEventType:
         return updateVehicleDeltaTimers( (const SimTimerEvent *) event );
      case SimMessageEventType:
         return onSimMessageEvent( (const SimMessageEvent *) event );
      case SimTriggerEventType:
         return onSimTriggerEvent( (const SimTriggerEvent *) event );
      case SimEditEventType:
         return onSimEditEvent( (const SimEditEvent *) event );
      case SS_EV_OBJECT_CHATTER:
         return onIssueOrderEvent( (const IssueOrderEvent *) event );
      default:
         return StaticShape::processEvent( event );
   }
}

//---------------------------------------------------------------------------------------------
// The 0x419 arm: the mission editor's sub-code 0x1f carries the kill switch for advanceDamageBitHistory.  `this` is
// never read.  Always true.
//@WRITTEN 0x00444a20 Turret::onSimEditEvent
bool Turret::onSimEditEvent( const SimEditEvent *event )
{
   if( event->editorId == 0x1f )
      gSSTurretDamageBitHistoryDisabled = event->state;
   return true;
}

//---------------------------------------------------------------------------------------------
// The 0x44a arm: the event goes to the weapon array's own processEvent, whose answer is returned.
//@WRITTEN 0x00444a34 Turret::onWeaponArrayMountEvent
bool Turret::onWeaponArrayMountEvent( const WeaponArrayMountEvent *event )
{
   return weaponArray->processEvent( event );
}

//---------------------------------------------------------------------------------------------
// The 0x40a (SimTimerEvent) arm of processEvent.  Returns true on
// every path.  A destroyed turret, or one whose flag word lacks bit 3 or has bit 11,
// does nothing.  Otherwise the event's interval is kept as the tick's dt; on the server's own
// manager the five timers advance and the damage-bit history runs, anywhere else the component
// rotation and its follow-up do.
//@WRITTEN 0x00444a40 Turret::updateVehicleDeltaTimers
bool Turret::updateVehicleDeltaTimers( const SimTimerEvent *event )
{
   if( getIsDestroyed()
       || !stateFlags.test( TurretComponentsReady )
       || stateFlags.test( TurretShutDown ) )
      return true;

   dtFAC = event->timerInterval;

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      mountTeardownTimer.update( dtFAC );
      firingSolutionTimer.update( dtFAC );
      aiEvaluateTimer.update( dtFAC );
      ghostRefreshTimer.update( dtFAC );
      spareTimer.update( dtFAC );
      advanceDamageBitHistory();
   }
   else
      componentUpdateRotationAndFollowUp( this );
   return true;
}

//---------------------------------------------------------------------------------------------
// The 0x401 arm: message 0 opens the Bayesian-network editor window (BayWatch, 0x190 B) on the client world's
// "simCanvas".  The window is added to this object's manager, then created over the canvas it is cast to.  Answers false either way.
// A failed allocation is stored through unchecked, as in the original.
//@WRITTEN 0x00444b04 Turret::onSimMessageEvent
bool Turret::onSimMessageEvent( const SimMessageEvent *event )
{
   switch( event->message )
   {
      case 0:
      {
         // stable build: the 1999 Bayes-net editor (a developer tool) opens only when $Debug::bayesEditor is true
         // (default false; true = 1.004).  A turret given message 0 no longer opens the window (which ended the
         // game).  With the switch on, a missing client manager or canvas (a dedicated
         // server) skips the window instead of faulting.
         if( !Console->getBoolVariable( "$Debug::bayesEditor", false ) )
            break;
         SimManager *clientManager = SimGame::get()->getManager( SimGame::CLIENT );
         GWWindow *canvas = clientManager ?
            dynamic_cast<GWWindow *>( clientManager->findObject( "simCanvas" ) ) : NULL;
         if( !canvas )
            break;
#line 644
         BayWatch *window = new BayWatch;
         manager->addObject( window );
#line 648
         window->create( canvas, false );
         break;
      }
      default:
         return false;
   }
   return false;
}

enum { MountDamageCode = 0x38 };   // the damage table's code of weapon mount 0; mount n is MountDamageCode + n

//---------------------------------------------------------------------------------------------
// The 0x433 arm.  A turret with no target takes its hostile, not yet listed attacker
// as the target; the shield arc scales the event; the damage table then takes the hit, and each weapon mount
// (entry code 0x38 + mount index) it destroyed on the server throws its debris, is deleted from the weapon array and is ghosted
// (mask 0x100000).  A fire event, or one the table did not take, goes to the shape's own handleDamageEvent as a copy
// carrying the arc's factor.  Answers true.
//@WRITTEN 0x00444ba0 Turret::onSimDamageEvent
bool Turret::onSimDamageEvent( SimDamageEvent *event )
{
   SimObjectId attacker = 0;
   if( event && event->origin )
      attacker = event->origin;

   if( !currentTarget && attacker )
   {
      if( teamsHostile( teamMask, (UInt8) event->team )
          && !idListContains( attacker ) )
         setTarget( attacker );
   }

   float coneFactor = shieldRecord.absorbDamageInArc( event, &getTransform() );

   if( event->damageType != SimDamageEvent::Fire
       && esDamage.applyDamageToNodeParts( event, -1, coneFactor ) )
   {
      VectorPtr<Damage::Component *> *destroyed = &esDamage.destroyedVec;
      for( Int32 i = 0; i < destroyed->size(); i++ )
      {
         switch( ( *destroyed )[ i ]->code )
         {
            case MountDamageCode: case MountDamageCode + 1: case MountDamageCode + 2: case MountDamageCode + 3:
            case MountDamageCode + 4: case MountDamageCode + 5: case MountDamageCode + 6: case MountDamageCode + 7:
               if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
                  shedMountDebris( ( *destroyed )[ i ]->code - MountDamageCode, event );
               weaponArray->deleteMountedItem( ( *destroyed )[ i ]->code - MountDamageCode );
               setMaskBits( NetMaskMountState );
               break;
         }
      }
   }
   else
   {
      SimDamageEvent copy = *event;
      copy.damageValue = coneFactor;
      handleDamageEvent( &copy );
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The 0x420 arm: the base class's dispatcher takes the event unchanged.
//@WRITTEN 0x00444db0 Turret::onSimTriggerEvent
bool Turret::onSimTriggerEvent( const SimTriggerEvent *event )
{
   return StaticShape::processEvent( (const SimEvent *) event );
}

// The 0x402 arm: the weapon array queues its own render images first, then the shape's and the
// shape's answer is the turret's.  The weapon array is not tested for null here.
//@WRITTEN 0x00444db8 Turret::buildRenderImage
bool Turret::buildRenderImage( SimRenderQueryImage *query )
{
   weaponArray->processQuery( query );
   return buildRenderImageAndShadow( query );
}

//---------------------------------------------------------------------------------------------
// The processQuery virtual.  The original Turret answers four query types itself, each through its own routine, and hands
// everything else to StaticShape::processQuery: 0x402 the render image, 0x407 the collision image,
// 0x493 the state reply and 0x494 the target reply.  One compare tree, every arm a tail call.
//@WRITTEN 0x00444dd8 Turret::processQuery
bool Turret::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimRenderQueryImageType:
         return buildRenderImage( (SimRenderQueryImage *) query );
      case SimCollisionImageQueryType:
         return buildCollisionImage( (SimCollisionImageQuery *) query );
      case SS_QUERY_TARGET:
         return fillTargetQueryReply( (SSTargetQueryReply *) query );
      case SS_QUERY_VEHICLE_STATE:
         return fillRenderQueryReply( (SSVehicleStateQuery *) query );
      default:
         return StaticShape::processQuery( query );
   }
}

// The 0x494 target reply.  The type, team and shape instance are the shape's own, the definition is zero and
// the owner word is the constant 0x800 -- the vehicles' reply reads that word as the owning client (SSTargetQueryReply).  No
// false path: the answer is always true.
//@WRITTEN 0x00444e14 Turret::fillTargetQueryReply
bool Turret::fillTargetQueryReply( SSTargetQueryReply *reply )
{
   reply->objectType = getType();
   reply->teamMask = teamMask;
   reply->definitionBase = 0;
   reply->ownerClientId = 0x800;
   reply->shapeInstance = shapeInstance;
   reply->animationThread = 0;
   return true;
}

// The 0x493 state reply.  The type, team and a 2.0f word, then the flag word is zeroed and
// three read-modify-writes follow: bit 0x4 and bit 0x100 are always set, bit 0x20 follows the turret's own 0x100 flag.  There is no
// false path.
//@WRITTEN 0x00444e4c Turret::fillRenderQueryReply
bool Turret::fillRenderQueryReply( SSVehicleStateQuery *reply )
{
   reply->objectType = getType();
   reply->teamMask = teamMask;
   reply->signatureWeight = 2.0f;
   reply->flags = 0;
   reply->flags.set( SS_STATEQ_SHORT_MOVE, true );
   reply->flags.set( SS_STATEQ_ACTIVE_RADAR, stateFlags.test( TurretUseActiveRadar ) );
   reply->flags.set( SS_STATEQ_SHIELD_ENABLED, true );
   return true;
}

//---------------------------------------------------------------------------------------------
// A CLIENT's turret plays the reactor-on sound; the reactor's recharge
// byte is raised either way.
//@WRITTEN 0x00444ec4 Turret::playRemoteVehicleSpawnSound
void Turret::playRemoteVehicleSpawnSound()
{
   if( manager != SimGame::get()->getManager( SimGame::SERVER ) )
      Sfx::Manager::Play( manager, IDSFX_REACTOR_ON );
   reactorRecord.rechargeEnabled = 1;
}

// The 0x407 arm: the shape's collision image, and when the high-detail query got one the weapon array adds its
// mounts' images.  A refused shape query is refused as a whole.
//@WRITTEN 0x00444f04 Turret::buildCollisionImage
bool Turret::buildCollisionImage( SimCollisionImageQuery *query )
{
   if( StaticShape::processQuery( query ) )
   {
      if( query->detail == SimCollisionImageQuery::High && weaponArray )
         weaponArray->processQuery( query );
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// A WeaponArrayMountEvent built on the stack -- the mount, and the weapon id its
// short-name tag stands for -- is processed by the weapon array through its vtable, then the two ghost masks it
// changes are raised (0x100000, 0x1000000).
//@WRITTEN 0x00444f40 Turret::postComponentMountEvent
void Turret::postComponentMountEvent( Int32 mountIndex, Int32 shortNameTag )
{
   WeaponArrayMountEvent event;
   event.mountIndex = mountIndex;
   event.itemTypeId = findWeaponIdByShortNameTag( shortNameTag );
   weaponArray->processEvent( &event );
   setMaskBits( NetMaskMountState );
   setMaskBits( NetMaskPartDamage );
}

//---------------------------------------------------------------------------------------------
// Every node the head walk collected (vFE4) is switched active or inactive.
//@WRITTEN 0x00444fc4 Turret::setComponentNodeVisibility
void Turret::setComponentNodeVisibility( bool active )
{
   ESShapeInstance *shape = shapeInstance;
   if( shape )
      for( Int32 i = 0; i < vFE4.size(); i++ )
      {
         TS::ShapeInstance::NodeInstance *instance = shape->getNode( vFE4[ i ] );
         instance->fActive = active;
      }
}

// One step of an angle wrap, not a loop: a value more than 2*pi out of range comes back still out
// of range, and it is not repaired. It returns a float and both call sites store that
// result. One inline function compiled into two translation units,
// so the same body sits in both; only this one is written. The receiver is
// passed and never used; the parameter is kept so the signature survives. The
// comparisons are left as this compiler emits them (true when unordered); rewriting them as
// ordered tests would change behaviour.
float componentWrapAngleOnce( void *obj, float a )
{
   obj;

   if( a > SS_CR_WRAP_PI )
      a -= SS_CR_WRAP_TWO_PI;
   else if( a < SS_CR_WRAP_MINUS_PI )
      a = SS_CR_WRAP_TWO_PI + a;

   return a;
}

//---------------------------------------------------------------------------------------------
// StaticShape's record first (its error is returned as it came), then the turret's own fields.
// A record older than 6 stores the turret's registry KEY instead of its id: the registry is searched for the
// definition whose idTag equals it and the id is taken from there (1 when none matches).  Older than 4 has no tail; the count
// of mount weapon ids is trusted (no bound against the twelve records).
//@WRITTEN 0x00445054 Turret::read
Persistent::Base::Error Turret::read( StreamIO &sio, int version, int user )
{
   Error error = StaticShape::read( sio, version, user );
   if( error )
      return error;

   if( version > 5 )
      sio.read( &definitionId );
   else
   {
      Int32 key;
      sio.read( sizeof( key ), (void *) &key );
      definitionId = 1;
      for( Int32 i = 0; i < gSsTurretDefinitions.size(); i++ )
         if( gSsTurretDefinitions[ i ]->idTag == key )
         {
            definitionId = gSsTurretDefinitions[ i ]->turretId;
            break;
         }
   }

   sio.read( &angularRate );
   sio.read( &aimAccuracy );
   sio.read( &acquireRange );
   sio.read( &mountTeardownInterval );

   Int32 mounts;
   sio.read( sizeof( mounts ), (void *) &mounts );
   for( Int32 i = 0; i < mounts; i++ )
      sio.read( &mountRecords[ i ].weaponTypeId );

   Int32 length;
   sio.read( sizeof( length ), (void *) &length );
   delete [] ( (UInt8 *) fireNetName );      // stable build: 0 on a fresh object
#line 890
   fireNetName = new char[ length ];
   sio.read( length, (void *) fireNetName );

   if( version < 4 )
      return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;

   sio.read( &weaponArrayScale );
   sio.read( &firingSolutionInterval );
   sio.read( &aiEvaluateInterval );
   sio.read( &ghostRefreshInterval );
   sio.read( &spareInterval );
   sio.read( &acquireRangeMargin );
   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}

// Slot +4. The mirror of read: StaticShape's record first (its error is returned as
// it came), then the definition id, angularRate, aimAccuracy, acquireRange, mountTeardownInterval,
// the mount count and one weapon type id per mount (0 for an empty mount), the fire network name
// (length including the terminator, then the bytes with it), weaponArrayScale, the three firing
// periods, spareInterval and acquireRangeMargin, in the order read consumes them.
//@WRITTEN 0x0044526c Turret::write
Persistent::Base::Error Turret::write( StreamIO &sio, int version, int user )
{
   Error error = StaticShape::write( sio, version, user );
   if( error )
      return error;

   sio.write( definitionId );
   sio.write( angularRate );
   sio.write( aimAccuracy );
   sio.write( acquireRange );
   sio.write( mountTeardownInterval );
   sio.write( definition->mountCount );

   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *item;
      if( ( item = weaponArray->mountedItem( i ) ) != NULL )
         sio.write( item->typeDefinition->shortNameTag );
      else
         sio.write( (Int32) 0 );
   }

   Int32 length = strlen( fireNetName ) + 1;
   sio.write( length );
   sio.write( strlen( fireNetName ) + 1, fireNetName );

   sio.write( weaponArrayScale );
   sio.write( firingSolutionInterval );
   sio.write( aiEvaluateInterval );
   sio.write( ghostRefreshInterval );
   sio.write( spareInterval );
   sio.write( acquireRangeMargin );
   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}

// The inspectRead virtual. StaticShape's list first, the bring-up run again (a read re-resolves the
// nodes and rebuilds the weapon slots), a divider, then the Bayes network name and the nine numbers
// into the turret, the weapon array's own list, and the mount weapon ids refreshed from the mounted
// items. A changed network name replaces the copy (retail 1.000 does not free the old one;
// the stable build does) and rebinds the nets.
#line 950
// The change goes out to the ghosts (mask 0x03d00080) and the four timers are re-armed.
//@WRITTEN 0x0044548c Turret::inspectRead
void Turret::inspectRead( Inspect *insp )
{
   StaticShape::inspectRead( insp );
   initVehicleComponentsAndNodes();
   insp->readDivider();
   char netName[ Inspect::MAX_STRING_LEN + 1 ];
   insp->read( IDITG_TURRET_FIRE_NAME, netName );
   insp->read( IDITG_TURRET_VELOCITY, angularRate );
   insp->read( IDITG_TURRET_SKILL, aimAccuracy );
   insp->read( IDITG_TURRET_ACCURACY, weaponArrayScale );
   insp->read( IDITG_TURRET_ACT_DIST, acquireRange );
   insp->read( IDITG_TURRET_DEACT_BUFF, acquireRangeMargin );
   insp->read( IDITG_TURRET_TARGET_FREQ, mountTeardownInterval );
   insp->read( IDITG_TURRET_TRACK_FREQ, firingSolutionInterval );
   insp->read( IDITG_TURRET_FIRE_FREQ, aiEvaluateInterval );
   insp->read( IDITG_TURRET_RELOAD_FREQ, spareInterval );
   weaponArray->inspectRead( insp );

   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *item = weaponArray->getMountItem( i );
      if( item )
         mountRecords[ i ].weaponTypeId = item->typeDefinition->weaponId;
      else
         mountRecords[ i ].weaponTypeId = 0;
   }

   if( stricmp( netName, fireNetName ) != 0 )
   {
      delete [] ( (UInt8 *) fireNetName );   // stable build: retail 1.000 0x444100 does not free it
#line 981
      fireNetName = turretStrNew( netName );
      bindTargetingBayesNets( netName );
   }
   setMaskBits( NetMaskRebuildMounts | NetMaskPartDamage | NetMaskTargetState | NetMaskAim | NetMaskMountState | NetMaskVisibility );
   mountTeardownTimer.set( mountTeardownInterval, true, 0.0f );
   firingSolutionTimer.set( firingSolutionInterval, true, 0.0f );
   aiEvaluateTimer.set( aiEvaluateInterval, true, 0.0f );
   spareTimer.set( spareInterval, false, 0.0f );
}

// The inspectWrite virtual. The mirror of inspectRead: StaticShape's list, a divider, then the Bayes
// network name, the nine numbers, the weapon array's own list and the "Edit: Fire Weapons Network"
// action button (message 0, the turret as the recipient).
//@WRITTEN 0x004456e4 Turret::inspectWrite
void Turret::inspectWrite( Inspect *insp )
{
   StaticShape::inspectWrite( insp );
   insp->writeDivider();
   insp->write( IDITG_TURRET_FIRE_NAME, fireNetName );
   insp->write( IDITG_TURRET_VELOCITY, angularRate );
   insp->write( IDITG_TURRET_SKILL, aimAccuracy );
   insp->write( IDITG_TURRET_ACCURACY, weaponArrayScale );
   insp->write( IDITG_TURRET_ACT_DIST, acquireRange );
   insp->write( IDITG_TURRET_DEACT_BUFF, acquireRangeMargin );
   insp->write( IDITG_TURRET_TARGET_FREQ, mountTeardownInterval );
   insp->write( IDITG_TURRET_TRACK_FREQ, firingSolutionInterval );
   insp->write( IDITG_TURRET_FIRE_FREQ, aiEvaluateInterval );
   insp->write( IDITG_TURRET_RELOAD_FREQ, spareInterval );
   weaponArray->inspectWrite( insp );
   insp->writeActionButton( IDITG_BW_FIRE_NET, this, 0 );
}

// The writer of unpackUpdate; the two are one wire format.
// StaticShape's partial mask comes first (qualified).  Then, per gate:
// 1. 0x02000000: a flag only; on read, the weapon array's mounted items are deleted and
// initVehicleComponentsAndNodes runs after item 3.
// 2. 0x80000000: a flag; if set the return gains the 0x100000, 0x1000000, 0x200000, 0x400000 and 0x800000 groups
// (those wait for the next update), they are cleared from the local mask, and definitionId is written;
// read: a flag, then definitionId.
// 3. 0x00100000: a flag; WeaponArray::packMountStateBytes / unpackWeaponLoadout.
// 4. 0x01000000: a flag; WeaponArray::packPartDamageValues / unpackPartDamageValues.
// 5. 0x00200000: a flag, four flags (bits 0..3 of pendingMountEffects), then pendingMountEffects is
// cleared; read ORs the bits back in.
// 6. 0x00400000: a flag, then targetAngle and aimOffsetX as 16-bit quantised ints; read decodes each into
// targetAngle and aimOffsetX.
// 7. 0x00800000: a flag, then hasTarget in 8 bits; a change on read sets stateFlags 0x10 (target) or 0x20
// (no target) and hasTarget.
// Every flag is written for its gate whether or not the gate is set (the group payload follows only a set flag).
// The widths are 32 (the definition key), the weapon array's own, 1 x 4, 16 + 16 and 8, on both sides.
//@WRITTEN 0x004458c4 Turret::packUpdate
DWORD Turret::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   stream->writeFlag( ( mask & NetMaskRebuildMounts ) != 0 );

   DWORD partialMask = Parent::packUpdate( gm, mask, stream );

   if( stream->writeFlag( ( mask & NetMaskDefinition ) != 0 ) )
   {
      partialMask |= NetMaskMountState;
      partialMask |= NetMaskPartDamage;
      partialMask |= NetMaskMountEffects;
      partialMask |= NetMaskAim;
      partialMask |= NetMaskTargetState;
      mask &= ~NetMaskMountState;
      mask &= ~NetMaskPartDamage;
      mask &= ~NetMaskMountEffects;
      mask &= ~NetMaskAim;
      mask &= ~NetMaskTargetState;
      stream->write( sizeof( definitionId ), &definitionId );
   }

   if( stream->writeFlag( ( mask & NetMaskMountState ) != 0 ) )
      weaponArray->packMountStateBytes( stream );

   if( stream->writeFlag( ( mask & NetMaskPartDamage ) != 0 ) )
      weaponArray->packPartDamageValues( stream );

   if( stream->writeFlag( ( mask & NetMaskMountEffects ) != 0 ) )
   {
      stream->writeFlag( ( pendingMountEffects & 0x1 ) != 0 );
      stream->writeFlag( ( pendingMountEffects & 0x2 ) != 0 );
      stream->writeFlag( ( pendingMountEffects & 0x4 ) != 0 );
      stream->writeFlag( ( pendingMountEffects & 0x8 ) != 0 );
      pendingMountEffects = 0;
   }

   if( stream->writeFlag( ( mask & NetMaskAim ) != 0 ) )
   {
      Int32 q;
      TURRET_QUANTISE_ANGLE16( q, targetAngle );
      stream->writeInt( q, 16 );
      TURRET_QUANTISE_ANGLE16( q, aimOffsetX );
      stream->writeInt( q, 16 );
   }

   if( stream->writeFlag( ( mask & NetMaskTargetState ) != 0 ) )
   {
      UInt8 flag = hasTarget;
      stream->writeBits( 8, &flag );
   }

   return partialMask;
}


// The unpackUpdate virtual. The reader of packUpdate (table above). The weapon array is used with no
// null test (an update for a group arrives only after the definition created it). The body ends
// on a test of the manager whose result nothing uses.
//@WRITTEN 0x00445bb0 Turret::unpackUpdate
void Turret::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   bool rebuildMounts = false;
   if( stream->readFlag() )
   {
      if( weaponArray )
         weaponArray->deleteAllMountedItems();
      rebuildMounts = true;
   }

   Parent::unpackUpdate( gm, stream );

   if( stream->readFlag() )
   {
#line 1103
      stream->read( sizeof( definitionId ), &definitionId );
      // stable build: a turret definition this client does not hold is an invalid packet (onAdd binds it with no
      // NULL test); 0 and below stay unbound as before
      if( definitionId > 0 && !findTurretDefinition( definitionId ) )
      {
         Net::setLastError( "Invalid packet." );
         return;                        // stable build: the rest is not read (a create's weapon array does not exist yet)
      }
   }
#line 1104

   if( rebuildMounts )
      initVehicleComponentsAndNodes();

   // stable build: the loadout and part-damage groups need the weapon array, which onAdd creates, so a
   // create (or any update) that sets either flag while there is none is an invalid packet.  A stock server
   // never does: packUpdate clears both groups from the mask that carries the definition (a create's), and
   // sends them in a later update.
#line 1108
   if( stream->readFlag() )
   {
      if( weaponArray == 0 )
      {
         Net::setLastError( "Invalid packet." );
         return;
      }
#line 1109
      weaponArray->unpackWeaponLoadout( stream );
   }
#line 1110

   if( stream->readFlag() )
   {
      if( weaponArray == 0 )
      {
         Net::setLastError( "Invalid packet." );
         return;
      }
#line 1112
      weaponArray->unpackPartDamageValues( stream );
   }
#line 1113

   if( stream->readFlag() )
   {
      pendingMountEffects = 0;
      if( stream->readFlag() )
         pendingMountEffects |= 0x1;
      if( stream->readFlag() )
         pendingMountEffects |= 0x2;
      if( stream->readFlag() )
         pendingMountEffects |= 0x4;
      if( stream->readFlag() )
         pendingMountEffects |= 0x8;
   }

   if( stream->readFlag() )
   {
      Int32 targetCode = stream->readInt( 16 );
      targetAngle = TURRET_DEQUANTISE_ANGLE16( targetCode );
      Int32 aimCode = stream->readInt( 16 );
      aimOffsetX = TURRET_DEQUANTISE_ANGLE16( aimCode );
   }

   if( stream->readFlag() )
   {
      bool state = false;
      stream->readBits( 8, &state );
      if( state != hasTarget )
      {
         stateFlags.set( TurretTargetAcquired, state );
         stateFlags.set( TurretTargetLost, !state );
         hasTarget = state;
      }
   }

   if( manager )
   {
   }
}

// The server's per-tick turret state: each DeltaTimer's trip bit (read-and-shift
// through its operator bool) gates one job. Nothing runs before the mission has started or while
// the editor's kill switch is set.
//@WRITTEN 0x00446004 Turret::advanceDamageBitHistory
void Turret::advanceDamageBitHistory()
{
   if( !ssMissionStartFlag )
      return;
   if( gSSTurretDamageBitHistoryDisabled )
      return;

   if( mountTeardownTimer )
   {
      teardownMountsAndReleaseShape();
   }
   if( currentTarget && firingSolutionTimer )
   {
      solveFiringPointAndAim();
   }

   isSubsystemUsable( &reactorRecord, dtFAC );
   shieldRecord.updateEnableState( &getTransform(), dtFAC );
   sensorRecord.updateContacts( this, 0, getTransform().p, dtFAC );
   componentUpdateRotation( this );

   if( currentTarget && aiEvaluateTimer && !stateFlags.test( TurretHoldFire ) )
   {
      evaluateAiWithLineOfSight();
   }
   if( ghostRefreshTimer )
      setMaskBits( NetMaskPartDamage | NetMaskTargetState | NetMaskAim | NetMaskMountState | NetMaskVisibility );
}

// The pair, in that order, on one receiver. Its only caller is the ghost arm
// (updateVehicleDeltaTimers, in the `else` of the server-manager test), so on the authoritative
// object neither runs from here: the mount effects the wire delivered are replayed on clients only.
void componentUpdateRotationAndFollowUp( void *obj )
{
   Turret *turret = (Turret *) obj;   // the receiver is a Turret; the public takes void *
   componentUpdateRotation( turret );
   componentStartPendingMountEffects( turret );
}

// When the mount teardown (teardownVehicleMounts) answers true -- the mounts are stowed or
// redeployed and no target release is owed -- the target is re-picked from the sensor contacts.
//@WRITTEN 0x00446144 Turret::teardownMountsAndReleaseShape
void Turret::teardownMountsAndReleaseShape()
{
   if( teardownVehicleMounts() )
      setTarget( pickBestContactId() );
}

// Scores every sensor contact and returns the id of the best one (the Vehicle's twin is
// Vehicle::pickBestTarget). Each contact's Sensor::Blip carries the score. A live current target
// seeds the best with the last score, decayed x0.95 while it retreats. A contact is skipped on any
// failed gate (types, hostile team, owner list, range, resolvable through the manager); the score
// is then summed term by term in the original's order. The x87 comparisons keep their NaN senses.
//@WRITTEN 0x00446164 Turret::pickBestContactId
SimObjectId Turret::pickBestContactId()
{
   Vector<Sensor::Blip> &contacts = sensorRecord.contacts;
   float best = -1.0f;
   SimObjectId bestId = 0;

   if( currentTarget && currentTarget->getType().test( SSTargetableObjectType ) )
   {
      bestId = currentTarget->getId();
      best = targetScore;
      if( currentTarget->getType().test( 0x200 )
          && ( (Vehicle *) currentTarget )->isRetreating() )
      {
         best = (float) ( best * 0.95 );
         if( best < 0.01 )
         {
            best = -1.0f;
            bestId = 0;
         }
      }
   }
   else
      targetScore = 0;

   for( Sensor::Blip *e = contacts.begin();
        e != contacts.end();
        e++ )
   {
      if( !e->objectFlags.test( 0x10000 ) )
         continue;
      if( !e->objectFlags.test( 0x200 ) )
         continue;
      if( !teamsHostile( teamMask, e->teamMask ) )
         continue;
      if( (UInt8) idListContains( e->objectId ) )
         continue;

      if( !( e->distance < acquireRange )
          && ( currentTarget == 0
               || currentTarget->getId() != e->objectId
               || !( acquireRange + acquireRangeMargin > e->distance ) ) )
         continue;

      SimObject *obj = manager->findObject( (SimObjectId) e->objectId );
      if( obj == 0 )
         continue;

      // TERM 1, range: 1 - distance / acquireRange.
      e->targetScore = 0;
      e->targetScore = ( 1.0f - e->distance / acquireRange ) + e->targetScore;

      // TERM 2, bearing: how far the component's current angle is from the contact's bearing.
      Point3F rel;
      rel = e->position;
      rel -= getTransform().p;
      float bearing;
      if( rel.x != 0.0f && rel.y != 0.0f )
      {
         float x = rel.x;
         float y = rel.y;
         bearing = componentWrapAngleOnce( this, (float) ( atan2( (double) y, (double) x ) - SS_DEGREES( 90.0 ) ) );
      }
      else
         bearing = 0.0f;
      bearing -= currentAngle;
      e->targetScore = (float) ( ( 1.0 - fabs( (double) ( ( 1.0L / (long double) M_PI ) * bearing ) ) ) + e->targetScore );

      // TERM 3, closing: this - contact, dotted with row 1 of the contact's own frame, over the contact's speed -- added once signed (negated)
      // and once as its absolute value.
      Point3F row1;
      Point3F away;
      away = getTransform().p;
      away -= ( (SimMovement *) obj )->getTransform().p;
      const TMat3F &objXform = ( (SimMovement *) obj )->getTransform();
      row1.x = objXform.m[ 1 ][ 0 ];
      row1.y = objXform.m[ 1 ][ 1 ];
      row1.z = objXform.m[ 1 ][ 2 ];
      const float closing = m_asm_dot3( &away, &row1 );
      const float speed = ( (SimMovement *) obj )->lVelocity.len();
      if( speed != 0.0f )
      {
         e->targetScore = -closing / speed + e->targetScore;
         e->targetScore = (float) ( fabs( (double) ( closing / speed ) ) + e->targetScore );
      }

      // TERM 4, attachment count: 1 - n / 2 (signed).
      e->targetScore = (float) ( 1 - getAttachmentTargetId( obj ) / 2 ) + e->targetScore;

      // TERM 5, the contact's weapon readiness: -2 when weaponCount() is 0, else weaponCount() over mounts.size().
      WeaponArray *w = classifyTargetVisibility( obj );
      if( w != 0 )
      {
         if( w->weaponCount() == 0 )
            e->targetScore -= 2.0f;
         else
            e->targetScore = (float) w->weaponCount() / (float) w->mounts.size()
                                     + e->targetScore;
      }

      // TERM 6, +0.5 for the current target.
      if( currentTarget && currentTarget->getId() == e->objectId )
         e->targetScore = e->targetScore + 0.5f;

      // TERM 7, +1 for every entry of the tracked-object list that names it (8-byte entries).
      for( Int32 i = 0; i < m_trackedObjects.size(); i++ )
         if( m_trackedObjects[ i ].id == e->objectId )
            e->targetScore = 1.0f + e->targetScore;

      // TERM 8, line of fire: +1 when the ray from the component's mount point to the contact meets the contact first.
      {
         SimCollisionInfo info;
         SimContainerQuery query;                             // `detail` is not stored, as in Vehicle::isTargetInLineOfFire
         query.id = getId();
         query.type = 0xffffffff;
         query.mask = 0xffffffff;
         m_mul( componentTransform->p, getTransform(), &query.box.fMin );
         query.box.fMax = e->position;
         SimContainer *root;                                  // passed uninitialised as the template's type tag, as in the original
         root = findObject( manager, SimRootContainerId, root );
         if( root->findLOS( query, &info, SimCollisionImageQuery::Normal )
             && info.object->getId() == e->objectId )
            e->targetScore = 1.0f + e->targetScore;

         // TERM 9, noise: U[0,1) * ( 1 - aimAccuracy ) * 2 from the turret's own generator.
         const float calm = 1.0f - aimAccuracy;
         const UInt32 r = randomSource.getInt();
         e->targetScore = (float) ( (double) r * SS_RANDOM_UNIT_F * calm * 2.0f + e->targetScore );

         // HYSTERESIS: the current target resets best to 0 while best still equals the stored score.
         if( currentTarget && currentTarget->getId() == e->objectId
             && best == targetScore )
            best = 0.0f;

         if( e->targetScore > best )
         {
            best = e->targetScore;
            bestId = e->objectId;
         }
      }
   }

   targetScore = best;
   return bestId;
}

// The selected-id list: membership, add unless present, erase the first match.
//@WRITTEN 0x00446730 Turret::hasSelected
bool Turret::hasSelected( UInt32 id )
{
   for( unsigned int *p = selectedIds.begin(); p != selectedIds.end(); p++ )
      if( id == *p )
         return true;
   return false;
}

//@WRITTEN 0x00446764 Turret::select
void Turret::select( UInt32 id )
{
   if( !hasSelected( id ) )
      selectedIds.push_back( id );
}

//@WRITTEN 0x004467a0 Turret::deselect
void Turret::deselect( UInt32 id )
{
   for( unsigned int *p = selectedIds.begin(); p != selectedIds.end(); p++ )
      if( *p == id )
      {
         selectedIds.erase( p );
         return;
      }
}

// Installs the object with `id` as the target (0 or an object that is not of type bit
// 0x200 clears it). A change restarts the weapon array's charge clocks; a new target is asked the
// 0x494 query and, when it answers, sent the 0x451 event and watched through deleteNotify; the
// flag word, hasTarget and the mask 0x800000 then report acquired (bit 0x10) or lost (bit 0x20).
//@WRITTEN 0x0044680c Turret::setTarget
void Turret::setTarget( SimObjectId id )
{
   SimObject *target = 0;
   if( id )
   {
      target = manager->findObject( id );
      if( target && !target->getType().test( 0x200 ) )
         target = 0;
   }
   if( target && ( target->getType() & SSShapeGroupObjectType ) )
      target = (SimObject *) ( (ShapeGroupRep *) target )->findHighestPriorityChild();
   // stable build: the link below is made only when the target answers the 0x494
   // query, and every vehicle's processQuery answers false once it is removed (Herc/Tank/Flyer::processQuery
   // isRemoved). 1.004 then kept currentTarget with no delete-notify link, so nothing cleared it when the object
   // was freed. A removed target is taken as none, as Vehicle::setTrackedTarget already does.
   if( target && target->isRemoved() )
      target = 0;
#line 1399

   if( target != currentTarget )
   {
      currentTarget = target;
      if( weaponArray )
         weaponArray->restartChargeClocks();
      if( currentTarget )
      {
         clearNotify( currentTarget );
         SSTargetQueryReply query;
         query.type = SS_QUERY_TARGET;
         query.teamMask = 0;
         query.definitionBase = 0;
         query.displayText = 0;
         query.definitionBase = 0;
         query.ownerClientId = 0;
         if( currentTarget->processQuery( &query ) )
         {
            {
               DamageChangedEvent ev;
               ev.type = SS_EV_DAMAGE_CHANGED;
               ev.entering = 1;
               currentTarget->processEvent( &ev );
            }
            deleteNotify( currentTarget );
         }
         stateFlags.clear( TurretTargetLost );
         stateFlags.set( TurretTargetAcquired );
         hasTarget = 1;
         setMaskBits( NetMaskTargetState );
      }
      else
      {
         stateFlags.clear( TurretTargetAcquired );
         stateFlags.set( TurretTargetLost );
         hasTarget = 0;
         setMaskBits( NetMaskTargetState );
      }
   }
}

// Run the deploy/stow thread if one of the two request bits is set, then, whatever that did,
// step the component's angle toward its target, rebuild the component's transform from the new
// angle, publish an alignment ramp for the AI, and if anything moved at all, walk the mounts.
// The `moved` flag is set in three places, one per thing that can move.
//@WRITTEN 0x0044696c componentUpdateRotation
void componentUpdateRotation( void *obj )
{
   Turret *turret = (Turret *) obj;   // the receiver is a Turret; the public takes void *
   bool moved = false;

   if( turret->stateFlags.test( SS_CR_FLAG_STOW ) )
   {
      // The thread position is copied as a raw dword and only then read as a float.
      float pos = turret->deployThread->getPosition();

      if( pos == SS_CR_ONE )
      {
         turret->stateFlags.clear( SS_CR_FLAG_STOW );

         // The authority test: the collision geometry is only recomputed where the object is
         // authoritative.
         if( SimGame::get()->getManager( SimGame::SERVER ) == ( (SSCrTurretAccess *) turret )->getRawManager() )
         {
            // Select the "coll0" detail, force its node transforms current, then put the
            // instance back on detail 0 and force those current too.
            turret->shapeInstance->setDetailLevel( turret->collisionDetail );
            turret->shapeInstance->animate();
            turret->shapeInstance->setDetailLevel( 0 );
            turret->shapeInstance->animate();
         }

         turret->setComponentNodeVisibility( false );
      }
      else
      {
         turret->setComponentNodeVisibility( true );

         turret->deployThread->setTimeScale( SS_CR_ONE );
         turret->deployThread->AdvanceTime( turret->dtFAC );
         moved = true;
      }
   }
   else if( turret->stateFlags.test( SS_CR_FLAG_DEPLOY ) )
   {
      if( turret->currentAngle != SS_CR_ZERO )
      {
         // The angle is driven home before the thread is allowed to run backwards: the target is
         // zeroed and the settled bit dropped, and the common tail below walks the angle down.
         // The thread is not touched on this pass.
         turret->targetAngle  = 0.0f;
                                                                          //   zero store
         turret->stateFlags.clear( SS_CR_FLAG_SETTLED );
      }
      else
      {
         float pos = turret->deployThread->getPosition();

         // Not an else-if with the next test.
         if( pos == SS_CR_ONE )
         {
            turret->setComponentNodeVisibility( true );
            turret->stateFlags.clear( SS_CR_FLAG_SETTLED );
         }

         if( pos == SS_CR_ZERO )
            turret->stateFlags.clear( SS_CR_FLAG_DEPLOY );
         else
         {
            turret->deployThread->setTimeScale( SS_CR_MINUS_ONE );
            turret->deployThread->AdvanceTime( turret->dtFAC );
            moved = true;
         }
      }
   }

   // All three paths above converge here, including the one where neither bit was set and nothing
   // ran. The rotation step is skipped when the angle is already on target or while the stow bit
   // is still up: a stowing component does not also turn.
   if( turret->currentAngle != turret->targetAngle
       && !turret->stateFlags.test( SS_CR_FLAG_STOW ) )
   {
      moved = true;
      float remaining;
      float sign;
      float applied;

      // remaining = |cur - target|, rounded to a float before it is used again, so the later
      // comparisons see the float and not the extended value. Kept as a float local for that reason.
      remaining = (float) fabs( (double) ( turret->currentAngle
                                           - turret->targetAngle ) );

      // sign = |d| / d, i.e. +1 or -1, computed by division rather than by a test. It cannot
      // divide by zero: the guard above is `cur != target`, and Borland's `!=` is false when
      // unordered, so a NaN angle takes the other branch entirely.
      sign = remaining / ( turret->currentAngle - turret->targetAngle );

      // The short way round: |rate| keeps its magnitude; the direction is the sign of the
      // difference, reversed when the difference is less than pi. The compare is against a
      // double pi while `remaining` is a float, so the float is promoted; `<` is true when
      // unordered, which is the operator written back.

      turret->angularRate = (float) ( fabs( (double) turret->angularRate )
                                        * (double) ( ( remaining < SS_CR_PI ) ? -1 : 1 )
                                        * (double) sign );


      applied = componentWrapAngleOnce( turret, turret->angularRate * turret->dtFAC );

      // Do not step past the target: `<=`, true when unordered, takes the ordinary step; the
      // fall-through snaps.
      if( (float) fabs( (double) applied ) > remaining )
      {
         // A raw dword copy of the target into the current angle, not an FPU move.
         turret->currentAngle = turret->targetAngle;
      }
      else
      {
         // cur = wrap( cur + applied ): the sum is what is wrapped, not the step.
         turret->currentAngle =
            componentWrapAngleOnce( turret, turret->currentAngle + applied );
      }

      // Rebuild the component's own transform: the angle triple is (0, 0, cur), so the component
      // turns about its local Z.
      EulerF angles;
      angles.set( 0.0f, 0.0f, turret->currentAngle );
      angles.makeMatrix( turret->componentTransform );

      // The shape instance's thread list is marked dirty (a byte store; nothing here clears it).
      turret->shapeInstance->clearThreadOptimizations();

      // The bit is set when the two are equal, and equal includes unordered, which is Borland's `==`.
      if( turret->currentAngle == turret->targetAngle )
         turret->stateFlags.set( SS_CR_FLAG_SETTLED );

      // The alignment ramp the AI reads: 1.0 minus min( 1.0, |cur-target| / 0.6 ), so it is 1.0
      // dead on target and 0.0 once 0.6 radians out. The min is emitted as a pointer select
      // that picks the literal 1.0 when unordered. bindTargetingBayesNets takes the address of
      // this field as a network input; nothing here reads it back.
      float one;
      float scaled;
      one    = SS_CR_ONE;
                                                                          //   immediate into a
                                                                          //   local, not the pool
      scaled = (float) ( (long double) fabs( (double) ( turret->currentAngle
                                                        - turret->targetAngle ) )
                         * SS_CR_RECIP_POINT_SIX );

      turret->aimAlignment = SS_CR_ONE
                                  - min( one, scaled );
   }
   else
   {
      // The settled bit also gets set without any rotation, when the component is not stowing
      // and a resource is bound. The byte is set by releaseResourceReference and written by
      // unpackUpdate, so on a ghost this arm is driven by the wire.
      if( !turret->stateFlags.test( SS_CR_FLAG_STOW )
          && turret->hasTarget != 0 )
         turret->stateFlags.set( SS_CR_FLAG_SETTLED );
   }

   // If anything moved, walk the mounts. The vector handed over is ( aimOffsetX, 0, 0 ), with
   // the object's own transform and a flag of 1.
   if( moved )
   {
      turret->weaponArray->updateAllMountTransforms( &EulerF( turret->aimOffsetX, 0.0f, 0.0f ), &turret->transform, true );
   }
}

// Solves each mounted weapon's intercept point on the current target into its mount
// record (mode 2, bias 0), averages them into firingPoint, and aims the component at the mean. A
// turret with no weapon mounted leaves firingPoint zero and does not aim.
//@WRITTEN 0x00446cec Turret::solveFiringPointAndAim
void Turret::solveFiringPointAndAim()
{
   firingPoint.set( 0.0f, 0.0f, 0.0f );
   Int32 solved = 0;
   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *weapon = weaponArray->itemAt( i );
      if( weapon )
      {
         weapon->solveInterceptPoint( this, currentTarget,
                                  &mountRecords[ i ].netPoint, 0.0f, 2 );
         solved++;
         firingPoint += mountRecords[ i ].netPoint;
      }
   }
   if( solved )
   {
      firingPoint /= (float) solved;
      computeMountAimAngle( firingPoint );
   }
}

// Aims the component at a world point: aimOffsetX is the angle of ( horizontal
// distance, height difference ) from the component's mount point, and targetAngle the angle of the
// point in the turret's own frame, less a quarter turn. Either one changing from what was last
// ghosted sets mask 0x400000.
//@WRITTEN 0x00446de4 Turret::computeMountAimAngle
void Turret::computeMountAimAngle( Point3F aim )
{
   Point3F local;
   m_mul( componentTransform->p, getTransform(), &local );

   Point3F rel = aim;
   rel -= local;
   Point2F elevation;
   elevation.set( rel.len(), aim.z - local.z );
   if( elevation.x != 0.0f || elevation.y != 0.0f )
   {
      float x = elevation.x;
      float y = elevation.y;
      aimOffsetX = componentWrapAngleOnce( this, (float) atan2( (double) y, (double) x ) );
   }
   else
      aimOffsetX = 0.0f;

   aim -= local;
   m_mulInverse( aim, (RMat3F) getTransform(), &local );
   if( local.x != 0.0f || local.y != 0.0f )
   {
      float x = local.x;
      float y = local.y;
      targetAngle = componentWrapAngleOnce( this, (float) ( atan2( (double) y, (double) x ) - SS_DEGREES( 90.0 ) ) );
   }
   else
      targetAngle = 0.0f;

   if( !( aimOffsetX == sentAimOffsetX && targetAngle == sentTargetAngle ) )
      setMaskBits( NetMaskAim );
   sentAimOffsetX = aimOffsetX;
   sentTargetAngle = targetAngle;
}

//@WRITTEN 0x00446fb8 Turret::distanceBetweenObjects
float Turret::distanceBetweenObjects( SimObject *other )
{
   if( other )
      return turretPointDistance( ( (SimMovement *) other )->getTransform().p, getTransform().p );
   return 0.0f;
}

// Spawns the debris for the item on one weapon mount and throws it. The mount index is the
// argument and the event is a SimDamageEvent or null: the callers are shapeFlagsChanged (the
// turret was destroyed: every occupied mount sheds, event null) and onSimDamageEvent (one
// mount's weapon code was destroyed: event = the hit), and each deletes the mounted item right
// after. Differences from the Vehicle twin (Vehicle::shedMountDebris): the item is null-tested
// and the debris shape name's first byte is the "no debris" guard (the twin tests item->itemShed
// instead, and does not null-test); the debris is given zero velocity (the twin gives it the
// vehicle's); no ground-light sample is stored into the debris; the event's collision record is
// dereferenced without a test (the twin tests it).
//@WRITTEN 0x00447028 Turret::shedMountDebris
void Turret::shedMountDebris( Int32 mountIndex, SimDamageEvent *ev )
{
   // The inline mount accessor: bounded above only, as in the original.
   Weapon *item = weaponArray->getMountItem( mountIndex );

   if( item == 0 )
      return;

   if( item->typeDefinition->modelName[ 0 ] == 0 )
      return;

   // A null-tested allocation whose failure path carries on with the null pointer: setShape,
   // setPosition, applyImpulse and everything after run on it, as in the original. The two stack arguments
   // are pushed 10.0f then 0, so 10.0f is the spawn timeout and 0 the ghost flag.
   SimDebris *debris = new SimDebris( IDDEF_WEAPON_DEBRIS, -1, SSDP_DEBRIS_TIMEOUT, false );

   debris->setShape( item->typeDefinition->modelName, SSDP_DEBRIS_MASS, -1, -1.0f );

   // The mount's world transform, passed to setPosition by value.
   debris->setPosition( *item->getMountWorldTransform() );

   // A turret has no velocity to hand on.
   Vector3F still( 0.0f, 0.0f, 0.0f );
   debris->setLinearVelocity( still );

   Point3F at;
   Vector3F impulse;

   if( ev != 0 )
   {
      // A real hit. ev->collisionInfo is not tested here.
      m_mul( ev->collisionInfo->surfaces[ 0 ].position,
             ev->collisionInfo->surfaces.tWorld, &at );

      // The transform is fetched again, as a second call.
      at -= item->getMountWorldTransform()->p;
      at *= SSDP_DEBRIS_POINT_SCALE;

      impulse = ev->mv;
      impulse *= SSDP_DEBRIS_MV_SCALE;
   }
   else
   {
      // No event: pushed away from the turret's own position, and the same vector is the point
      // and the impulse.
      at = transform.p;
      at -= item->getMountWorldTransform()->p;
      impulse = at;
      impulse *= SSDP_DEBRIS_LIFT;
   }

   // BC 5.02 compiles this `<` so that a NaN lands in the first arm, as in the original.
   if( impulse.z < 0.0f )
      impulse.z = SSDP_DEBRIS_LIFT;
   else
      impulse.z = SSDP_DEBRIS_LIFT + impulse.z;

   debris->applyImpulse( at, impulse );

   // The spin is halved, not set.
   Vector3F spin = debris->aVelocity;
   spin *= SSDP_DEBRIS_SPIN_SCALE;
   debris->setAngulerVelocity( spin );

   // A second null-tested allocation whose failure path carries on; the null goes straight to
   // manager->addObject.
   OneShotScoper *scoper = new OneShotScoper( debris, item->getMountWorldTransform()->p );
   manager->addObject( scoper );
}

//@WRITTEN 0x00447354 Turret::refreshMountReadyState
void Turret::refreshMountReadyState( Weapon *weapon, Int32 mount )
{
   mountRecords[ mount ].readiness   = 0.0f;
   if( weapon == 0 )
      return;
   if( !weapon->ready() )
      return;

   Int32 terms = 0;
   float score = 0.0f;
   const float dist = distanceBetweenObjects( currentTarget );
   const float frac = 1.0f - dist / weapon->projectileDef->range;

   if( !( dist > weapon->projectileDef->armDistance )
       || dist > weapon->projectileDef->range )
   {
      mountRecords[ mount ].readiness = score;
      return;
   }

   if( weapon->typeDefinition->usesAmmo )
   {
      if( weapon->ammoCount == 0 )
      {
         mountRecords[ mount ].readiness = score;
         return;
      }
      terms++;
      score = (float) weapon->ammoCount / (float) weapon->ammoCapacity + score;
   }

   if( turretWeaponRunsOnEnergy( weapon ) )
   {
      if( weapon->energyFraction() == 0.0f )
      {
         mountRecords[ mount ].readiness = score;
         return;
      }
      score = (float) ( weapon->energyFraction() - fabs( (double) frac ) + score );
      terms++;
   }

   if( weapon->typeDefinition->hasChargeTime )
      score = (1.0f + frac) + score;
   else
      score = weapon->projectileSpeed / dist + score;
   terms++;

   if( weapon->typeDefinition->hasChargeTime )
   {
      score = (float) ( ( 1.0 - fabs( (double) frac ) ) * (double) weapon->charged() + score );
      terms++;
   }

   score = score / (float) terms;
   mountRecords[ mount ].readiness = score;
}

// The turret's twin of the Vehicle's loadTargetingBayesNet: the named net
// (a resource, loaded blocking; the Resource unlocks it on every path) gets one BayesNetInstance
// per definition mount (the old instance deleted first, no null test), bound to the mount's four
// inputs ("Range", "Weapon Lock", "Weapon Ready", "Fire") and the turret's alignment ("Turret
// Lock"); the loop stops at the first failed bind. A missing resource manager or net answers
// false; the answer is the bind status.
//@WRITTEN 0x0044756c Turret::bindTargetingBayesNets
bool Turret::bindTargetingBayesNets( char *netName )
{
   ResourceManager *rm = SimResource::get( manager );
   if( rm )
   {
      Resource<BayesNet> bn( rm->load( netName, true ) );
      if( bool( bn ) )
      {
         bool ok = true;
         for( Int32 i = 0; ok && i < definition->mountCount; i++ )
         {
            delete mountRecords[ i ].aimNetwork;
            mountRecords[ i ].aimNetwork = new BayesNetInstance( bn );
            ok &= ( mountRecords[ i ].aimNetwork != 0 );
            ok &= mountRecords[ i ].aimNetwork->registerStateVariable( "Range", &mountRecords[ i ].rangeRatio );
            ok &= mountRecords[ i ].aimNetwork->registerStateVariable( "Weapon Lock", &mountRecords[ i ].chargeReady );
            ok &= mountRecords[ i ].aimNetwork->registerStateVariable( "Weapon Ready", &mountRecords[ i ].readiness );
            ok &= mountRecords[ i ].aimNetwork->registerStateVariable( "Fire", &mountRecords[ i ].fireProbability );
            ok &= mountRecords[ i ].aimNetwork->registerStateVariable( "Turret Lock", &aimAlignment );
         }
         return ok;
      }
   }
   return false;
}

// LSMapper.cpp's `prob`, the crude normal-distribution stand-in, as a copy of its own
// in this module (nothing here calls it; the same text sits in the Landscape library).
//@WRITTEN 0x004476fc prob
static float prob( float minVal, float maxVal, float mean, float sd, float val )
{
   if( val <= mean )
   {
      if( val <= minVal )
         return 0.5f;
      val = ( mean - val ) / ( mean - minVal );          // 0..1 ~ mean..min
   }
   else
   {
      if( val >= maxVal )
         return 0.5f;
      val = ( val - mean ) / ( maxVal - mean );          // 0..1 ~ mean..max
   }
   // 0 at 0, .18 at sd, .5 at 1, linear between
   if( val <= sd )
      return 0.18f * val / sd;
   else
      return 0.18f + ( val - sd ) / ( 1.0f - sd ) * 0.32f;
}

// The AI turret's fire step, run while the AI evaluation timer trips and a target is
// held. Only with the state bit 0x80 up and a clear line to the target: refresh the range ratios
// and the ready flags, then for every mount with a weapon and a bound net, score its readiness,
// evaluate the net, and when its fire probability is above 0.5 fire the mount at the target
// (mode 2), restart its charge clock, mark its fire effect pending, stagger its group, and ghost
// the mounts (mask 0x200000).
//@WRITTEN 0x004477a0 Turret::evaluateAiWithLineOfSight
void Turret::evaluateAiWithLineOfSight()
{
   if( !stateFlags.test( SS_CR_FLAG_SETTLED ) )
      return;
   if( !hasLineOfSightToTarget() )
      return;
   refreshComponentAimSolutions();
   updateMountReadyFlags();

   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *weapon = weaponArray->itemAt( i );
      if( weapon == 0 || mountRecords[ i ].aimNetwork == 0 )
         continue;

      refreshMountReadyState( weapon, i );
      ( (BayesNetInstance *) mountRecords[ i ].aimNetwork )->evaluateNetwork();
      if( !( mountRecords[ i ].fireProbability > 0.5f ) )
         continue;

      weaponArray->fireMountIfReady( i, this, &mountRecords[ i ].netPoint, currentTarget, 2 );
      weapon->chargeStartTime = weapon->getManager()->getCurrentTime();
      pendingMountEffects |= 1 << i;
      evaluatePartAiContribution( i );
      setMaskBits( NetMaskMountEffects );
   }
}

// For every mounted weapon, rangeRatio = min( 1.0, its projectile's range / the target's distance + 0.5 ).
//@WRITTEN 0x004478b0 Turret::refreshComponentAimSolutions
void Turret::refreshComponentAimSolutions()
{
   const float dist = distanceBetweenObjects( currentTarget );
   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *weapon = weaponArray->itemAt( i );
      if( weapon )
      {
         const float range = weapon->projectileDef->range;
         const float ratio = range / dist;
         const float one = 1.0f;
         const float ratioWithMargin = ratio + 0.5f;
         // the template's reference select
         mountRecords[ i ].rangeRatio = min( one, ratioWithMargin );
      }
   }
}

// A null mount leaves its slot untouched; a mount that does not fire writes 1.0f. The count
// comes from the definition, not from the mount array, so hardPointAt's bounds guard is live
// here: when the two disagree the tail of the loop sees null mounts and writes nothing.
void Turret::updateMountReadyFlags()
{
   for( Int32 i = 0; i < definition->mountCount; ++i )
   {
      // the WeaponArray pointer is re-read every iteration
      Weapon *const mount = hardPointAt( weaponArray, i );

      if( mount != 0 && mount->typeDefinition->hasChargeTime )
         mountRecords[ i ].chargeReady = mount->charged();
      else if( mount != 0 )
         mountRecords[ i ].chargeReady = 1.0f;
   }
}

// Two halves on the re-arm flag:
//  * set: once the spare timer trips (its read-and-shift) the flag is dropped, every mounted item is deleted and each of the
//    definition's mounts is re-posted from its record, and the 0x1000000 mask is raised; the answer is true.  Before the timer trips
//    the answer is false.
//  * clear: with a target bound and every mount idle the timer is reset, the target released, and the
//  re-arm flag (0x200,
//    or 0x800 when the definition is not re-armable) set; the answer is false.  Otherwise true.
//@WRITTEN 0x00447a1c Turret::teardownVehicleMounts
bool Turret::teardownVehicleMounts()
{
   if( stateFlags.test( TurretRearmPending ) )
   {
      if( !spareTimer )
         return false;

      stateFlags.clear( TurretRearmPending );
      weaponArray->deleteAllMountedItems();
      for( Int32 i = 0; i < definition->mountCount; i++ )
         postComponentMountEvent( i, mountRecords[ i ].weaponTypeId );
      setMaskBits( NetMaskPartDamage );
      return true;
   }

   if( hasTarget && allMountsIdle() )
   {
      spareTimer.reset();
      setTarget( 0 );
      if( reArmable )
         stateFlags.set( TurretRearmPending );
      else
         stateFlags.set( TurretShutDown );
      return false;
   }
   return true;
}

// True when no mount is busy: a mount is busy when it is present and either does not use ammo
// or still holds some.
bool Turret::allMountsIdle()
{
   // the turret's own count, a second object's, so the fetch guard below is live
   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *m = mountWeaponAt( weaponArray, i );

      // usesAmmo is not the "fires" byte: they are adjacent bytes of one definition record
      if( m && ( m->typeDefinition->usesAmmo == 0 || m->ammoCount != 0 ) )
         return false;
   }

   return true;
}

// The mask and the bound are re-read inside the loop, not hoisted, because a callee that changes
// either changes the walk. The mask is a byte, so mounts 8 and above can never match however
// large the count is, and the shift is taken modulo 32 so mount 32 would alias mount 0. Both are
// the original's bounds and neither is repaired here.
void componentStartPendingMountEffects( void *obj )
{
   Turret *turret = (Turret *) obj;   // the receiver is a Turret; the public takes void *
   Int32 i = 0;

   while( i < turret->definition->mountCount )
   {
      if( ( ( 1L << i ) & (Int32) turret->pendingMountEffects ) != 0 )
         turret->weaponArray->startMountedWeaponEffect( i );

      i++;
   }

   // The mask is cleared unconditionally, including the bits the loop never reached, and the
   // render state is refreshed for every mount, not only the ones that fired.
   turret->pendingMountEffects = 0;
   turret->weaponArray->refreshAllMountRenderState();
}

// Stagger the next fire times of the other mounts sharing mount `mount`'s weapon type, so a group of k identical
// weapons fires evenly across one interval.  The turret's twin of the Vehicle's gatherPartStateForComponent.
//@WRITTEN 0x00447ba0 Turret::evaluatePartAiContribution
void Turret::evaluatePartAiContribution( Int32 mount )
{
   Weapon *weapon = weaponArray->itemAt( mount );

   Int32 same = 0;
   for( Int32 i = 0; i < definition->mountCount; i++ )
   {
      Weapon *other = weaponArray->itemAt( i );
      if( other && other->typeId == weapon->typeId )
         same++;
   }

   if( same <= 1 )
      return;

   const float per = weapon->fireInterval() / (float) same;
   if( per >= aiEvaluateInterval )
      return;

   Int32 next = nextMountInSameGroup( mount );
   float fireAt = getManager()->getCurrentTime() + per;
   while( next != mount )
   {
      Weapon *peer = weaponArray->itemAt( next );
      if( peer && peer->fireInterval() != 0.0f )
      {
         peer->chargeStartTime = peer->getManager()->getCurrentTime();
         const float readyAt = fireAt;
         peer->nextFireTime = readyAt;
         fireAt = per + fireAt;
      }
      next = nextMountInSameGroup( next );
   }
}

// Takes the group of the mount at slot `n`, scans forward from n+1 to the loop bound, then wraps
// and scans [0, n). Returns the first slot in the same group, or -1. The wrap excludes n itself
// (its bound is the argument, not the count), so a group of one returns -1 rather than n; a
// single modular loop over the count would change which mount fires next. The two loops use
// different bounds, which reads like an oversight and is the original's behaviour.
Int32 Turret::nextMountInSameGroup( Int32 n )
{
   // an `n` past the array end yields null here and the function refuses
   Weapon *cur = mountWeaponAt( weaponArray, n );

   if( !cur )
      return SsMountGroupNone;

   // forward, from n+1
   for( Int32 i = n + 1; i < definition->mountCount; i++ )
   {
      Weapon *s = mountWeaponAt( weaponArray, i );

      // a null slot is skipped, not treated as a mismatch; both group ids are read at every
      // compare, not hoisted
      if( s && mountGroupOf( s ) == mountGroupOf( cur ) )
         return i;
   }

   // the wrap, bounded by n
   for( Int32 i = 0; i < n; i++ )
   {
      Weapon *s = mountWeaponAt( weaponArray, i );

      if( s && mountGroupOf( s ) == mountGroupOf( cur ) )
         return i;
   }

   return SsMountGroupNone;
}

// The order console command's name table for a Turret primary: four {name, code} rows
// searched with stricmp; -1 on a miss.
//@WRITTEN 0x00447ddc lookupTurretOrderByName
Int32 lookupTurretOrderByName( const char *name )
{
   for( Int32 i = 0; i < 4; i++ )
      if( stricmp( gTurretOrderTable[ i ].name, name ) == 0 )
         return (Int32) gTurretOrderTable[ i ].code;
   return -1;
}

// The `order` console command when its primary object is a
// Turret.  argv[1] is the primary (looked up on the focused server manager), argv[2] an order name from the
// table above.  Attack takes the target object argv[3] and posts an 0x464 order event carrying its id; the four
// flag orders take "true" / "on" / "set" (anything else is off) and post the flag as the event's argument.  The
// primary's processEvent takes the event.  argc is not read.
//@WRITTEN 0x00447e10 turretOrderCommand
void turretOrderCommand( CMDConsole *console, int argc, const char *argv[] )
{
   SimManager *serverManager = SimGame::get()->getManager( SimGame::SERVER );   const char *given[ 8 ]; if( argc < 8 ) { for( int i = 0; i < 8; i++ ) given[ i ] = i < argc ? argv[ i ] : ""; argv = given; }   // stable build: 1.004 reads argv[ 3 ] to [ 5 ] without asking argc; a value left out is empty text (off, 0), not what the array held
   SimObject *primary = serverManager->findObject( argv[ 1 ] );
   if( primary == 0 )
   {
      console->printf( "parseOrder: unable to locate primary object %s", argv[ 1 ] );
      return;
   }

   Int32 order = lookupTurretOrderByName( argv[ 2 ] );
   switch( order )
   {
      case SquadCommandAttack:
      {
         SimObject *target = serverManager->findObject( argv[ 3 ] );
         if( target )
            ssPostSquadOrder( 0, primary, order, target->getId(), 0, 0 );
         else
            console->printf( "parseOrder: invalid target object: %s", argv[ 3 ] );
         return;
      }

      case SquadCommandHoldFire:
      case SquadCommandShutDown:
      case SquadCommandHoldPosition:
      case SquadCommandUseActiveRadar:
      {
         bool on = ( stricmp( argv[ 3 ], "true" ) == 0 ) | ( stricmp( argv[ 3 ], "on" ) == 0 )
                   | ( stricmp( argv[ 3 ], "set" ) == 0 );
         ssPostSquadOrder( 0, primary, order, 0, on, 0 );
         return;
      }

      default:
         console->printf( "parseOrder: unknown order: %s", argv[ 1 ] );
   }
}

// The 0x464 arm.
//@WRITTEN 0x0044801c Turret::onIssueOrderEvent
bool Turret::onIssueOrderEvent( const IssueOrderEvent *event )
{
   switch( event->code )
   {
      case SquadCommandAttack:
         return setTargetFromOrder( event );
      case SquadCommandHoldPosition:
         return setHoldPositionOrder( event );
      case SquadCommandHoldFire:
         return setHoldFireOrder( event );
      case SquadCommandUseActiveRadar:
         return setUseActiveRadarOrder( event );
      case SquadCommandShutDown:
         return setShutDownOrder( event );
      default:
         return false;
   }
}

// Order 2: the event's object id becomes the target. True.
//@WRITTEN 0x00448070 Turret::setTargetFromOrder
bool Turret::setTargetFromOrder( const IssueOrderEvent *event )
{
   setTarget( event->targetId );
   return true;
}

// HoldPosition follows the event's argument.  True.
//@WRITTEN 0x0044807c Turret::setHoldPositionOrder
bool Turret::setHoldPositionOrder( const IssueOrderEvent *event )
{
   stateFlags.set( TurretHoldPosition, event->argument != 0 );
   return true;
}

// HoldFire.  True.
//@WRITTEN 0x004480a8 Turret::setHoldFireOrder
bool Turret::setHoldFireOrder( const IssueOrderEvent *event )
{
   stateFlags.set( TurretHoldFire, event->argument != 0 );
   return true;
}

// UseActiveRadar follows the event's argument; the sensors record is re-bound to mode 0 when the
// bit is now set and mode 1 when it is clear.  True.
//@WRITTEN 0x004480d8 Turret::setUseActiveRadarOrder
bool Turret::setUseActiveRadarOrder( const IssueOrderEvent *event )
{
   stateFlags.set( TurretUseActiveRadar, event->argument != 0 );
   Int32 mode = 0;
   if( !stateFlags.test( TurretUseActiveRadar ) )
      mode++;
   sensorRecord.setModeAndRefresh( mode );
   return true;
}

// ShutDown, the bit updateVehicleDeltaTimers stops on.  True.
//@WRITTEN 0x00448128 Turret::setShutDownOrder
bool Turret::setShutDownOrder( const IssueOrderEvent *event )
{
   stateFlags.set( TurretShutDown, event->argument != 0 );
   return true;
}

// True when the current target is a type-0x10000 object and a line from the
// component's mount point to the target's position meets the target first.
//@WRITTEN 0x00448158 Turret::hasLineOfSightToTarget
bool Turret::hasLineOfSightToTarget()
{
   if( currentTarget == 0 || !currentTarget->getType().test( SSTargetableObjectType ) )
      return false;

   SimCollisionInfo info;
   SimContainerQuery query;
   query.id = getId();
   query.type = 0xffffffff;
   query.mask = 0xffffffff;
   m_mul( componentTransform->p, getTransform(), &query.box.fMin );
   query.box.fMax = ( (SimMovement *) currentTarget )->getTransform().p;
   SimContainer *root = 0;
   root = findObject( manager, SimRootContainerId, root );
   return root->findLOS( query, &info, SimCollisionImageQuery::Normal )
          && info.object->getId() == currentTarget->getId();
}

//---------------------------------------------------------------------------------------------
// Slot +8: the record version read tests against (> 5 stores the definition id, >= 4 has the tail).
//@WRITTEN 0x00448268 Turret::version
int Turret::version()
{
   return 6;
}

//---------------------------------------------------------------------------------------------
// An id already present is ignored; id 0 clears
// the list; any other is appended -- and when it is the id of the turret's current target, the
// turret is told at once with an IssueOrderEvent (0x464, order 2) through its own processEvent.
//@WRITTEN 0x00448270 Turret::addOwner
void Turret::addOwner( unsigned int id )
{
   for( unsigned int *p = ownerIds.begin(); p != ownerIds.end(); p++ )
      if( id == *p )
         return;
   if( id == 0 )
   {
      ownerIds.clear();
      return;
   }
   ownerIds.push_back( id );
   if( currentTarget && currentTarget->getId() == (SimObjectId) id )
   {
      ssPostSquadOrder( 1, this, SquadCommandAttack, 0, 0, 0 );
   }
}

//=============================================================================================
// selectionContains
//
//     bool Turret::contains( UInt32 id )   over the selection's Vector<UInt32>
//
//=============================================================================================
bool Turret::idListContains( unsigned int id )
{
   //------------------------------------------------------------------------------------------
   // The iterator is seeded from the array pointer alone and the loop then
   // jumps straight to the test, so this is a
   // `for( i = begin(); i != end(); i++ )` with the test emitted at the bottom.  end() is
   // &array[count], recomputed from the vector's own members on every iteration
   // (the count scaled by four, plus the array pointer).
   //------------------------------------------------------------------------------------------
   for( unsigned int *i = ownerIds.begin(); i != ownerIds.end(); i++ )
   {
      if( id == *i )
         return true;
   }

   return false;
}

//---------------------------------------------------------------------------------------------
// Every entry equal to `id` is erased (memmove
// down, count - 1); the walk steps on after an erase, as in the original, so an adjacent duplicate survives.
//@WRITTEN 0x00448384 Turret::removeOwner
void Turret::removeOwner( UInt32 id )
{
   for( unsigned int *p = ownerIds.begin(); p != ownerIds.end(); p++ )
      if( *p == id )
         ownerIds.erase( p );
}
