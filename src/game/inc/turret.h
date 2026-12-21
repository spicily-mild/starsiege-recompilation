#ifndef _TURRET_H_
#define _TURRET_H_

//=================================================================================================
//
//    Turret, base StaticShape, seven destructible members: ESDamage, Reactor, Sensor,
//    Damage::Component, Vector<int>, Vector<unsigned int> and one more
//    vtable  StaticShape's 67 slots with 18 overrides, none appended
//    constructor  the factory's
//    destructor  virtual
//    registration  TaggedClass<Turret>, tags 'TRRT' and 0x109; the same initialiser builds the
//                  turret registry Vector<void*> that newTurret appends to
//
// The original StaticShape is this tree's StaticShape (inc/ssShapeObject.h), so that is the base --
// established from Turret's
// processEvent forwarding to the base's slot.
//
// Replaces Tribes' `class Turret : public Sensor` (until today this file and turret.cpp).
// That class is NOT in Starsiege.exe: its base was the Tribes Sensor (a StaticBase, the datablock
// family) where the original Turret's is StaticShape and the original `Sensor` is a 0x44-byte member
// record with no base; its sizeof was 2,348 against 0x1040; and its datablock half -- Turret::
// TurretData, "TurretData" with gunRange/reloadDelay/isSustained/whirSound/... registered by
// FearDynamicDataPlugin.cpp and built by DataBlockManager -- has no string in the original image
// (all of "TurretData", "gunRange", "reloadDelay", "isSustained", "whirSound", "minGunEnergy",
// "targetableFovRatio": zero occurrences).
//
// What is written here: the layout, the constructor, the destructor, initTurretStateFields
// and the owner list (addOwner, removeOwner), which
// gameConsoleCallback's setTurretOwner arm drives.  Turret's processEvent is
// transcribed over a view in; every other original override is written in turret.cpp (r312b, r312c).
//
// Registered at its original tags (r312c): 'TRRT' for a mission record, 0x109 (SS_TURRET_GHOST_TAG) for the ghost; the registry
// Vector<void*> is constructed by the same initialiser, so it is defined beside the tag (turret.cpp).  All eighteen
// original overrides are the Turret's own: read, write, version, processArguments,
// onAdd, onRemove, packUpdate, unpackUpdate, the inspector pair, onDeleteNotify,
// processEvent, processQuery, shapeFlagsChanged, refreshStructureScriptHooks and setTeamMask.
//=================================================================================================

#include <staticBase.h>
#include <ssSquadCommands.h>
#include <m_random.h>
#include <timer.h>
#include <tVector.h>
#include <ssSubsystemState.h>
#include <damage.h>
#include <ssVehicleParts.h>
#include <ssDamage.h>

class SimObject;
class BayesNetInstance;     // common/AI/Inc/BayesNet.h
class SimTimerEvent;
class SimMessageEvent;
class SimEditEvent;
class SimTriggerEvent;
struct SimDamageEvent;
class WeaponArrayMountEvent;
class IssueOrderEvent;
class SSTurretDefinition;       // inc/ssDatPlugin.h
class WeaponArray;      // inc/weaponArray.h
class Weapon;           // inc/weaponArray.h

// One of the twelve 0x28-byte records (vector_new, element ctor
// is a bare `ret`); initTurretStateFields fills every one.
class SSTurretMountRecord
{
public:
   Int32   weaponTypeId;
   Point3F netPoint;              // the intercept point solved for this mount; the mount fires at it and the firing point sums them
   float rangeRatio;   // (a float) targeting-net input: min(1.0, weapon range / target distance + 0.5) (refreshComponentAimSolutions)
   float chargeReady;   // (a float) targeting-net input: 1.0 if the weapon's charge has reached its threshold
   float readiness;       // (a float) the mount's fire readiness score, 0 unless refreshMountReadyState sets it
   float fireProbability;   // (a float) read after the net evaluates: above 0.5 fires the mount; bound to the net by bindTargetingBayesNets
   float   netScale;               // 1.0f
   BayesNetInstance *aimNetwork;  // the mount's targeting net (bindTargetingBayesNets); 0 until bound
   SSTurretMountRecord() {}
};

// The shield record builds (SSShieldRecord, as in the Vehicle), and the Reactor (0x3c B):
// inc/ssSubsystemState.h's
// Reactor, constructed inline; its drain Vector is destroyed with the member.  Both are the record types themselves.

// The Sensor: the same record Vehicle keeps; its constructor is out of line.

// Damage::Component (0x50 B, inc/ssDamage.h): the
// Turret constructor builds it inline (Vector<void*>(5) first, then the
// shared defaults in Damage::Component's own constructor order) and ~Turret destroys it.  Its out-of-line
// destructor is emitted here beside the Turret descriptor -- no original site calls it.

// The squad commands (ssSquadCommands.h) Turret acts on, in a compare tree; others answer false.  Attack's
// event id is the new target; the other three switch a state flag.
// Turret::stateFlags bits the commands drive, and the two the targeting code toggles.
enum
{
   TurretHoldPosition   = 0x004,                        // SquadCommandHoldPosition
   // raised last by initVehicleComponentsAndNodes; the delta timers do not run without it
   TurretComponentsReady = 0x008,
   TurretTargetAcquired = 0x010,
   TurretTargetLost     = 0x020,
   TurretUseActiveRadar = 0x100,                        // SquadCommandUseActiveRadar; clear puts the sensor in mode 1
   TurretRearmPending   = 0x200,  // teardownVehicleMounts: set after the mounts go idle on a re-armable definition
   TurretHoldFire       = 0x400,                        // SquadCommandHoldFire
   TurretShutDown       = 0x800                         // SquadCommandShutDown
};

// The ghost class tag (tag2 of the TaggedClass<Turret>); the mission record tag is 'TRRT'.
#define SS_TURRET_GHOST_TAG          0x109

class CMDConsole;
Int32 lookupTurretOrderByName( const char *name );
void  turretOrderCommand( CMDConsole *console, int argc, const char *argv[] );

class Turret : public StaticShape
{
   typedef StaticShape Parent;

  public:
   SSTurretMountRecord   mountRecords[ 12 ];
   Random                randomSource;
   ESDamage              esDamage;             // constructed inline as the Vehicle's is (damage.h)
   SSShieldRecord         shieldRecord;
   Reactor reactorRecord;
   Sensor                sensorRecord;
   Damage::Component         damageComponent;          // Damage::Component
   DeltaTimer            mountTeardownTimer;
   DeltaTimer            firingSolutionTimer;
   DeltaTimer            aiEvaluateTimer;
   DeltaTimer            ghostRefreshTimer;
   DeltaTimer            spareTimer;
   float                 mountTeardownInterval;  // 2.0f; the DeltaTimer is set with it (initVehicleComponentsAndNodes)
   float                 firingSolutionInterval; // 0.2f; the DeltaTimer is set with it (initVehicleComponentsAndNodes)
   float                 aiEvaluateInterval;     // 0.2f; the DeltaTimer is set with it (initVehicleComponentsAndNodes)
   float                 ghostRefreshInterval;   // 7.0f; the DeltaTimer is set with it (initVehicleComponentsAndNodes)
   float                 spareInterval;          // 9.0f; the DeltaTimer is set with it (initVehicleComponentsAndNodes)
   SimObject            *currentTarget;             // addOwner compares its id
   Int32                 targetReserved;        // cleared with the target; no other reader or writer
   WeaponArray *weaponArray;        // the 0x10c weapon array onAdd builds
   float                 targetScore;           // the best contact score of the last pickBestContactId pass
   Int32                 definitionId;          // the key bindShapeDefinition looks up with findTurretDefinition
   float                 dtFAC;                 // the tick's dt, copied from the timer event (updateVehicleDeltaTimers)
   Point3F               firingPoint;              // set(0, 0, 0) through its address
   TMat3F               *componentTransform;    // the component's own transform; updateComponentRotation rebuilds its rotation from the angle
   UInt8                 componentReserved[ 12 ];
   float targetAngle;    // the target angle the component turns toward (zeroed by updateComponentRotation on stow)
   float currentAngle;  // the current angle, stepped toward targetAngle and wrapped to +-pi
   float aimOffsetX;      // the x of the vector the mount walk is handed (computeMountAimAngle writes it too)
   float sentTargetAngle;   // the target angle last ghosted; a change sets mask 0x400000 (computeMountAimAngle)
   float sentAimOffsetX;     // the aim offset x last ghosted (computeMountAimAngle)
   bool                  hasTarget;             // 1 when setTarget bound a target, 0 when it cleared it; unpackUpdate writes it from the packet
   UInt8                 reArmable;             // the definition's reArmable byte (bindShapeDefinition)
   UInt8                 pendingMountEffects;   // bit i set: mount i's fire effect is replayed by startPendingMountEffects (unpackUpdate fills it)
   UInt8                 unusedAfterPendingEffects;
   Vector<int>         vFE4;
   Int32                 collisionDetail;       // the "coll0" detail index initVehicleComponentsAndNodes looks up
   float                 angularRate;           // 1.0f at init; the signed rate the angle turns at, per second
   float                 acquireRange;          // 200.0f  distance at which an attacker is taken as the target; ssMapViewSave caps the map sensor range by it
   float                 acquireRangeMargin;    // 50.0f  the current target is kept out to acquireRange + this
   Vector<unsigned int>        selectedIds;           // Vector<unsigned int>(5), the ids hasSelected / select / deselect keep
   Vector<unsigned int>        ownerIds;            // the owner ids (addOwner / removeOwner)
   float                 weaponArrayScale;      // 0.8f  handed to the weapon array right after it is built
   float                 aimAccuracy;           // 1.0f  ( 1.0 - it ) is the spread the damage path draws with randomSource
   float                 aimAlignment;          // 1.0 dead on target, 0.0 once 0.6 rad out; the AI's targeting net reads its address
   char                 *fireNetName;           // strnew copy of the definition's turretAI string
   TS::ShapeInstance::Thread *deployThread;     // the stow/deploy animation thread (CreateThread); its rate is set to +-1.0f and its position tested against 0 and 1
   SSTurretDefinition   *definition;            // findTurretDefinition's record (bindShapeDefinition)
   BitSet32              stateFlags;             // the flag word (ssTurretFlyer.h SSTurret)

   // The ghost update groups packUpdate / unpackUpdate carry (the same bits the setters raise: setTarget 0x800000, computeMountAimAngle
   // 0x400000, inspectRead 0x03d00080).
   enum
   {
      NetMaskRebuildMounts  = 0x02000000,   // the client drops its mounted items and rebuilds the nodes and weapon slots
      NetMaskMountState     = 0x00100000,   // the weapon array's mount state bytes (WeaponArray::packMountStateBytes)
      NetMaskPartDamage     = 0x01000000,   // the weapon array's part damage values (WeaponArray::packPartDamageValues)
      NetMaskMountEffects   = 0x00200000,   // the four pending mount effect bits (pendingMountEffects)
      NetMaskAim            = 0x00400000,   // targetAngle and aimOffsetX, 16 bits each
      NetMaskTargetState    = 0x00800000,   // hasTarget; the client raises the acquired / lost state flag
      NetMaskDefinition     = 0x80000000UL  // the definition key; the initial update, which defers the five groups above
   };

   DECLARE_PERSISTENT( Turret );

   Turret();
   ~Turret();

   // The slots the original Turret overrides beside StaticShape's.
   Error read( StreamIO &, int version, int user );
   Error write( StreamIO &, int version, int user );
   int   version();
   bool processArguments( int argc, const char **argv );
   void onRemove();
   DWORD packUpdate( Net::GhostManager *, DWORD mask, BitStream * );
   void  unpackUpdate( Net::GhostManager *, BitStream * );
   virtual void refreshStructureScriptHooks();
   virtual void setTeamMask( Int32 team );
   bool onAdd();
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   void onDeleteNotify( SimObject *object );

   // The bring-up chain onAdd and inspectRead run, named from the original addresses.
   void bindShapeDefinition( Int32 key );        // the definition's shape, hulk and fire-net names
   void initVehicleAfterShapeBind();             // server subsystem bindings, then the nodes, then the Bayes net
   void initVehicleComponentsAndNodes();         // timers, the head nodes, the deploy thread, the weapon slots
   void playRemoteVehicleSpawnSound();
   void setComponentNodeVisibility( bool active );
   bool bindTargetingBayesNets( char *netName );

   void shapeFlagsChanged();
   void shedMountDebris( Int32 mountIndex, SimDamageEvent *ev );
   bool updateVehicleDeltaTimers( const SimTimerEvent *event );
   void advanceDamageBitHistory();
   void solveFiringPointAndAim();               // intercept point per mounted weapon, their mean, handed to computeMountAimAngle
   void computeMountAimAngle( Point3F aim );    // ret 0xc: the aim point by value; sets aimOffsetX and targetAngle, ghosts a change
   float distanceBetweenObjects( SimObject *other );
   void refreshMountReadyState( Weapon *weapon, Int32 mount );
   void updateMountReadyFlags();
   bool allMountsIdle();
   void refreshComponentAimSolutions();
   void evaluateAiWithLineOfSight();
   bool hasLineOfSightToTarget();
   void evaluatePartAiContribution( Int32 mount );

   // processEvent slot.  A removed object answers false; seven event types have arms below, the rest
   // are StaticShape::processEvent's.
   bool processEvent( const SimEvent *event );

   // processQuery slot: the query types Turret answers itself go to the four members below, the rest to StaticShape.
   bool processQuery( SimQuery *query );
   bool buildRenderImage( SimRenderQueryImage *query );
   bool buildCollisionImage( SimCollisionImageQuery *query );
   bool fillRenderQueryReply( SSVehicleStateQuery *reply );
   bool fillTargetQueryReply( SSTargetQueryReply *reply );

   // processEvent's arms
   bool onSimDamageEvent( SimDamageEvent *event );
   bool onWeaponArrayMountEvent( const WeaponArrayMountEvent *event );
   bool onSimMessageEvent( const SimMessageEvent *event );
   bool onSimTriggerEvent( const SimTriggerEvent *event );
   bool onSimEditEvent( const SimEditEvent *event );
   bool onIssueOrderEvent( const IssueOrderEvent *event );
   bool hasSelected( UInt32 id );
   void select( UInt32 id );                                         // adds the id unless it is there
   void deselect( UInt32 id );                                       // erases the first entry equal to id
   void setTarget( SimObjectId id );
   void postComponentMountEvent( Int32 mountIndex, Int32 shortNameTag );   // hands the weapon array a 0x44a mount event, then ghosts both mount masks
   void teardownMountsAndReleaseShape();                             // once the mount teardown answers true, re-aim at the best contact
   SimObjectId pickBestContactId();                                  // score every sensor contact, answer the best one's id
   bool teardownVehicleMounts();                                     // stow/redeploy the mounts as the target goes and comes; false while a target release is owed
   bool setTargetFromOrder( const IssueOrderEvent *event );       // order 2 (attack): the target is the event's id
   bool setHoldPositionOrder( const IssueOrderEvent *event );
   bool setHoldFireOrder( const IssueOrderEvent *event );
   bool setUseActiveRadarOrder( const IssueOrderEvent *event );
   bool setShutDownOrder( const IssueOrderEvent *event );
   void initTurretStateFields();
   void addOwner( unsigned int id );
   void removeOwner( UInt32 id );
   Int32 nextMountInSameGroup( Int32 n );
   bool idListContains( unsigned int id );
};


#endif
