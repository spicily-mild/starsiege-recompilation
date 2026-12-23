#ifndef _SSVEHICLECLASS_H_
#define _SSVEHICLECLASS_H_

//
// Vehicle -- the original Vehicle. The name is the original RTTI name
// (descriptor, sizeof 0xb30, base SimMovement, 77 slots). It sits between SimContainer
// and Herc / Tank / Flyer.
#include <simMovement.h>
#include <ssSquadCommands.h>
#include <m_mat3.h>
#include <ts_shapeInst.h>
#include <ssShapeInstance.h>
#include <tVector.h>
#include <ssDamage.h>
#include <damage.h>
#include <ssVehicleMountRows.h>
class VehicleDefinition;         // ssVehicleDefClasses.h: the vehicle's definition
class BayesNetInstance;           // common/AI/Inc/BayesNet.h: the vehicle's three nets and each mount's net; only pointers here
#include <resManager.h>
#include <bitset.h>
class SimActionEvent;
class SSPvsFlagBuf;
#include <timer.h>
#include <vehicleCollision.h>
#include <ssTouchPair.h>
#include <console.h>      // every unit before PlayerManager.cpp must complete Vector<const char *> (console.h's extern)

class SimActionMap;                // inc/simActionMap.h; Resource<SimActionMap> needs no more than the name
class ESNavMarker;                 // inc/esNavMarker.h: navMarker points at one
namespace TS { class Shape; }      // Resource<TS::Shape>
namespace TS { class Light; }      // the highlight light

// Replicated vehicle state read by the original component-loss sound arm.
#define SS_SNAPSHOT_TIME_STEP             0.00390625f   // 1/256 s: the snapshot time's step in the 10-bit field on the wire
#define SS_VEHICLE_STATE_LOCALLY_OWNED    0x1UL
// Vehicle state flag, bit 4.  The aim integrators treat it like the demo-playback view (Herc::aimDriven()): the
// aim is driven from outside the local control path.  Herc::unpackUpdate / Tank::unpackUpdate write it; updateWeaponFiring
// returns without firing a mount while it is set.
#define SS_VEHICLE_STATE_POWER_ON_AT_STARTUP 0x40UL   // the inspector Bool IDITG_INIT_POWER 'Power On at Startup' (0x61ab8): Vehicle::inspectRead / inspectWrite
#define SS_VEHICLE_STATE_AIM_DRIVEN       0x10UL
// SimObject::type bits that tell the vehicle classes apart: ssMapViewSave.cpp picks the Herc / Tank / Flyer
// map icon on them and
// ssVehicleTick.cpp picks the tank's damage-entry codes on the Tank bit.  Bit 26 is the highlight marker: setObjectHighlightMarker
// ORs it in when the marker is enabled and clears it when not.
#define SS_VEHICLE_TYPE_TANK              0x00200000UL
#define SS_VEHICLE_TYPE_FLYER             0x02000000UL
#define SS_OBJECT_TYPE_HIGHLIGHTED        0x04000000UL
// The vehicle's status flag word.  Bit 1: the vehicle is shown on radar -- the setVehicleRadarVisible
// console command writes exactly this bit
// (only on an object whose type word has SimVehicleObjectType), the constructor leaves it set and Vehicle::unpackUpdate reads
// it from the wire; the sensor sweep skips a vehicle-type contact without it.  Bit 5: the cloak is engaged -- the isCloaked
// console command returns it (esBasePlugin.cpp) and setEffectFlagAndPlay writes it.
// Bit 0: the fire control is held -- the IDACTION_FIRE axis sets it from the sign of the sample (ssOnAddInit.cpp, and the Tank / Flyer dispatchers
// identically); updateWeaponFiring's group-fire tail tests it before it fires the current weapon group.
#define SS_VEHICLE_STATUS_FIRE_HELD       0x01UL
#define SS_VEHICLE_STATUS_RADAR_VISIBLE   0x02UL
#define SS_VEHICLE_STATUS_CLOAKED         0x20UL
// The vehicle's command flag word.  Bit 6: cloak requested -- IDACTION_CAMOUFLAGE ("Cloak on/off") toggles
// it and the tick compares it
// with the engaged status bit to decide when to call setEffectFlagAndPlay (ssJoinEvents.cpp).
#define SS_VEHICLE_COMMAND_CLOAK_REQUESTED 0x40UL
// Command flag bit 7: the reactor is requested (IDACTION_REACTOR toggles it); the tick compares it with the
// reactor latch (status bit 6) and the
// owning client reports it back in its per-packet block (packVehicleState).
#define SS_VEHICLE_COMMAND_REACTOR_REQUESTED 0x80UL
#define SS_VEHICLE_STATE_COMPONENT_GONE   0x800UL
// State flag bit 5: updateSensorState consumes the selection-changed timer's tick only while it is set; the
// only reader found, so the
// name is the strongest evidence rather than an established meaning.
#define SS_VEHICLE_STATE_SELECTION_TRACKED   0x20UL
// State flag bit 7: the target scorer scores nothing for a mount while it is clear, and updateSensorState clears it
// as it posts the squad order for a fresh target.  "Armed" is the strongest evidence, not a confirmed meaning.
#define SS_VEHICLE_STATE_TARGET_SCORE_ARMED  0x80UL
// Command flag bit 16: the missile-lock warning tone is requested.  advanceNetObjectSubsystems block 7
// starts the tone and the
// cone test clears the bit again.
#define SS_VEHICLE_COMMAND_LOCK_WARNING_TONE 0x10000UL
// Command flag bit 17: a nav-marker drop is requested.  requestNavMarkerDrop sets it with the request
// record's pending byte; packVehicleState
// writes it as a flag and clears it, and unpackVehicleState reads it back.
#define SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST 0x20000UL
// The vehicle's orderFlags bits as the sensor code reads them.  Bit 31 blocks updateSensorState outright;
// bit 28 is the task-suppress
// bit pickTarget reads.
#define SS_VEHICLE_ORDER_SENSOR_UPDATE_BLOCK SquadCommandShutDown
#define SS_VEHICLE_ORDER_TASK_SUPPRESS       SquadCommandHoldPosition
// mountState.mountedTypeMask is the OR of the type bit of every filled mount slot; these are the
// loadout-slot bits the
// sensor code tests.  Byte tests read the same bits shifted down by their byte index.
#define SS_MOUNTED_TYPE_ECM               0x00000080UL
#define SS_MOUNTED_TYPE_THERMAL_DIFFUSER  0x00000100UL
#define SS_MOUNTED_TYPE_CAPACITOR         0x00008000UL
#define SS_MOUNTED_TYPE_FIELD_STABILIZER  0x00020000UL
#define SS_MOUNTED_TYPE_SHIELD_CAPACITOR  0x00100000UL
#define SS_MOUNTED_TYPE_ELECTRO_HULL      0x00800000UL   // gSsMountableTypes "electroHull": a vehicle with it takes and deals scaled collision damage

// The subsystem records are typed; their types (SSSubsystemRateRecord,
// SSSubsystemBindRecord, SSSubsystemTypeEntry, SSSubsystemComponent, SSVehicleDefRates) are in
// inc/ssSubsystemEnable.h.
#include <ssSubsystemEnable.h>

// Reactor -- the reactor state block.
#include <ssSubsystemState.h>
#include <ssSubsystemRecords.h>
#include <ssBlastAlertTimer.h>

// The class of this member is not identified; ssAreaDetach.h defines the view the area-damage code uses.
class SSScratchCollisionImage;
class ESDestroyEvent;
struct SimDamageEvent;                       // inc/simDamageEv.h: shedMountDebris's hit event
struct SSMountNodeQuery;                     // game/inc/ssHercQuery.h
class TargeteurChangedEvent;                 // game/inc/triggerCommand.h
class DamageChangedEvent;
class TaskCommandEvent;                      // game/inc/ssTaskCommandEvent.h
class ScanEvent;
class ESRegenEvent;
class SimTerrain;                          // the object the terrain slots hold
class WeaponArray;
class VehicleRenderImage;                // game/inc/ssVehicleRenderImage.h: the 0x2e4-byte image
class SimDebris;
class ESShapeInstance;                     // game/inc/ssShapeInstance.h: the 0x1bc-byte instance loadShape builds
class TimedTransition;                      // inc/ssControlAxis.h; only pointed at here
class SSAiTaskOwner;

// The owning PlayerPacketStreamClient is held as a pointer only.
class PlayerPacketStreamClient;
class CampaignState;


//---------------------------------------------------------------------------------------------
// The cloak subsystem's record, SSVehicleCloakRecord, is not
// SSSubsystemRateRecord shifted by four: the constructors, the entry
// binders (one writes three reciprocals and does not derive;
// the other writes one and derives) and the sizes (0x30 against 0x38) all differ.
//
// The sensors record.  Mode flag (toggled by a member function), the
// detail scale (stepped by a member function, preset by IDACTION_SENSOR_RANGE_SET), a DeltaTimer (0x10 B,
// placement-constructed) and a Vector<Sensor::Blip> header (the dtor frees it).
struct SSSensorQuery;   // inc/ssSensorNet.h

class Sensor
{
public:
   // Sensor::Blip, the element of the Sensor's contact vector and of the Vehicle's second Blip vector.
   // 32 bytes: Vector<Sensor::Blip>::resize scales by a shift of 5.
   struct Blip
   {
      Point3F  position;
      float    distance;
      BitSet32 objectFlags;
      Int32    objectId;    // the candidate's SimObject id
      UInt8    teamMask;    // the candidate's team mask byte, from its 0x493 query
      float    targetScore; // NOT written by the sweep (no pad member: the copy skips the pad bytes); the target selections (Vehicle::pickBestTarget, Turret::pickBestContactId) accumulate a float score here.
                             //        A plain member, NOT an anonymous union: bcc32 does not align an
                             //        anonymous union, which put it.
   };

   const MountableDefinition *typeRow;   // 0 at init; the bound sensor row, an SensorDefinition (ssSubsystemState.h)
   Int32 mode;                     // 0 at init; toggled 0 <-> 1 by IDACTION_SENSOR_MODE_TOGGLE
   float detailScale;              // 1.0f at init; the 0.25 / 0.5 / 0.75 / 1.0 cycle
   float sweepRate;                    // 1.0f at init
   DeltaTimer sweepTimer;            // constructed first; updateSensorContacts advances it and its tick (operator bool) starts a sweep
   UInt8 sweepRequest;               // 0 at init; updateSensorContacts ORs its third argument in, a non-zero byte forces a sweep and a completed sweep clears it
   Vector<Sensor::Blip> contacts;    // the Vector<Sensor::Blip>, constructed second; ~Vehicle frees it
   UInt8 ownTeamMask;                // 0 at init; the team-mask byte the vehicle's own 0x493 query answers; copied to gSSSensorQueryByte after each sweep -- ssAiLeaves tests it against each contact's team mask
   float cachedHits;                                   // 0 at init; entry3C->curHits as of the last sweep
   Damage::Component *damageEntry;       // 0 at init; the vehicle's Damage entry the sensor binder stores (its curHits / maxHits is the sensor's health)
   float invMaxHits;                  // not written by the constructor; 1.0f / entry3C->maxHits, written by the binder

   // The constructor (ssVehicleClass.cpp; the Turret's member is the same type).  The two members above run first, in
   // declaration order.
   Sensor();
   void refreshTrackedObjectPositions( SimObject *owner );
   Int32 getMode();
   void toggleMode();                // mode 1 -> 0, anything else -> 1
   void stepDetailScaleUp();         // the detail scale cycle
   void setModeAndRefresh( Int32 mode );
   float recordScaledRange();
   float recordModeRange();
   // The two inlined tests HudMtrRadar::onRender makes before it draws the sensor: a bound row whose first dword is
   // non-null, and a Damage entry that is bound and not destroyed (its queued byte clear).
   Int32 boundComponentId() const { return typeRow ? typeRow->id : 0; }
   bool isDisabled() const { return damageEntry == 0 || damageEntry->queued != 0; }

   // The sensor entry binder, reached from applyLoadoutSlotByCode's sensor arm.
   void bindSensor( Int32 key, Damage::Component *entry );
   bool updateContacts( SimObject *vehicle, UInt8 zero, Point3F position, float delta );   // ssSensorNet.cpp: bool; the position is by value; zero is the request byte, OR-ed into sweepRequest
   void refreshRange();                                       // ssSensorNet.cpp: recomputes the range and sets the timer
   bool selectContactCode( SSSensorQuery *query, float distance );   // ssSensorNet.cpp: a detection roll
};


// The shield record and the nano-repair record; the
// structs live here so the Vehicle embeds them.
// The shield component the record's first slot points at: the HUD-attach arm (Tank::processEvent
// Herc) gates on "component bound and its first dword non-null".
// Not recovered further; SSShieldRecord::packOptionalQuantizedFields reads a float from it.
struct SSShieldComponent
{
#if STARSIEGE_VERSION >= 1004
   // The shield's component row (ShieldDefinition), which 1.004 makes polymorphic (ssSubsystemState.h): its
   // virtual table and the byte the constructor clears come first, and every column moves 8.
   virtual void pack( UInt32, BitStream * )   {}
   virtual void unpack( UInt32, BitStream * ) {}
   UInt8 defined;
#endif
   void *hudHandle;           // tested for non-null by the HUD-attach arm; meaning not recovered
   UInt8 reserved[ 176 ];         // between the HUD handle and spawnLimit; nothing reads it
   float spawnLimit;       // the spawn-time limit spawnIntoWorld clamps the shield to
   float rechargeRate;     // the `rate` the shield binder pushes to the callback sink (ssShieldAbsorb.h)
   float decayDivisor;     // SSSubsystemTypeEntry::defBC: the unguarded divisor of the decay while disabled
};

// SSShieldAttachment (the shield record's modulator and amplifier triples) is in ssSubsystemRecords.h.

class SSShieldRecord
{
public:
   // The three component pointer slots.  All three are zeroed by the constructor.
   SSShieldComponent *shieldComponent;              // component type 0x00000008, bound by the loadout
   void *componentHudHandle() { return shieldComponent ? shieldComponent->hudHandle : 0; }   // the HUD-attach arm's element-5 gate (Tank::processEvent): the component's first dword, 0 when unbound
   // The shield entry binder, reached from applyLoadoutSlotByCode's shield arm.
   void bindShield( Int32 key, Damage::Component *entry );
   SSShieldAttachment shieldModulator;   // component type 0x00002000, bound with its row, entry and 1/maxHits
   SSShieldAttachment shieldAmplifier;   // component type 0x00080000
   void bindModulator( Int32 key, Damage::Component *entry ) { shieldModulator.bindModulator( key, entry ); }
   void bindAmplifier( Int32 key, Damage::Component *entry ) { shieldAmplifier.bindAmplifier( key, entry ); }
   float reducedAngle;   // zeroed. (setFacingFromVector2D zeroes it as a dword)
   float getReducedAngle();
   void setFacingFromVector( const Point2F &direction );   // The facing angle of a horizontal direction, [0, 2pi)
   float strength;

   // Set by SSShieldRecord::setBlendRange, never by the constructor directly.
   float blendHigh;          // second argument
   float absorbDamageInArc( const SimDamageEvent *event, const RMat3F *toLocal );   // the damage after the directional arc test
   float capacity() { return shieldComponent != 0 ? shieldComponent->spawnLimit : 0.0f; }   // the bound component's limit, 0.0f unbound
   float getCurrentWeight();
   float absorbDamage( const SimDamageEvent *event, float factor );   // the damage the shield passes on; spends strength
   float getSubsystemRateIfPresent();   // the shield's rate, by what is bound (see ssSubsystemToggle.cpp)
   void setSinkAndSource( Reactor *sink, SimObject **source );
   void setEnabled( bool newState );
   void updateEnableState( const TMat3F *ownerTransform, float dt );     // per tick, the enable state, the facing and the decay
   float blendLow;           // first argument
   float blendScale;         // 4.0f / ((1.0f - blendLow) * (1.0f + blendHigh))

   bool  enabled;           // set to 1 by the constructor, cleared by bindShield; ssSubsystemSetEnabledState writes it
   UInt8 trackingActive;             // not written by the constructor
   UInt8 strengthHigh;             // cleared
   UInt8 keepEnabled;             // not written by the constructor

   SimObject **trackedObjectHolder;   // the address of the owner's tracked target slot, or none
   // Inline: the tracking byte follows the value only while the holder is set; the apply reaches it with a
   // constant 0 as well, and both copies keep their own holder test.
   void setTrackingIfHeld( UInt8 value ) { if( trackedObjectHolder ) trackingActive = value; else trackingActive = 0; }
   Reactor *callbackSink;   // zeroed; the callback sink: bindComponentToGlobalType hands (sink, &strength) to removeCallbackEntry when it is set

   UInt8 clampDirty;             // cleared
   UInt8 blendValid;         // cleared by the constructor, then set to 1 by the blend-range
                             //        call it makes
   UInt8 dirty;              // cleared
   bool  switchedOn;           // set to 1 by the constructor; a flag of its own

   bool  trackWanted;             // cleared (a bool: applySubsystemReleaseCommand negates it)
   bool  transitionAArmed;             // cleared
   bool  transitionBArmed;             // cleared
   UInt8 unwrittenByte;             // not written by the constructor

   float transitionAStart;            // set to -1.0f
   float transitionADelta;            // set to  0.0f
   float transitionBStart;            // set to -1.0f
   float transitionBDelta;            // set to  0.0f

   class Damage::Component *damageEntry;   // zeroed.  A reader tests the destroyed byte of its entry,
                             //        the destroyed byte of a Damage entry (Damage::Component::queued)
   float invMaxHits;          // not written by the constructor; 1.0f / damageEntry->maxHits, written by bindShield
   float lastRate;   // zeroed; purpose not recovered (updateSubsystemEnableState reads it as a float)

   // Inline: the entry's hit points times the precomputed scale, 0.0f with no entry.
   float currentCharge() const { return damageEntry ? damageEntry->curHits * invMaxHits : 0.0f; }

   SSShieldRecord();
   void applyInvertedWeight( float weight );
   void recordClampToLimit( float limit );
   float fraction() const;
   void setAngleWrapped( float angle );
   void packOptionalQuantizedFields( BitStream *bs, Int32 wA, Int32 wC, Int32 wB );
   void unpackOptionalQuantizedFieldsToShield( BitStream *bs,
                                                      Int32 wA, Int32 wC, Int32 wB );
   void addAngleWrapped( float delta );
   void dispatchSubsystemToggleOrRelease( const SimActionEvent *ev, bool local );
   void setBlendRange( float hi, float lo );
   Int32 recQuantize( Int32 range );
   void advanceClampedWeight( float delta );
   void handleSubsystemToggleEvent( const SimActionEvent *ev );
   void applySubsystemStateFlags( const SSPvsFlagBuf *buf, Int32 bits1, Int32 unused, Int32 bits2 );
   void applySubsystemReleaseCommand( const SimActionEvent *ev );
   void getBlendRange( float *hi, float *lo ) const;
   void cosSinOfNegatedAngle( Point2F *out );   // { sin( -reducedAngle ), cos( -reducedAngle ) }
   void clampIndexToCount( Int32 index, Int32 count );
   void packSubsystemStateFlags( SSPvsFlagBuf *buf, Int32 bits1, Int32 unused, Int32 bits2 );   // the flag bytes applySubsystemStateFlags reads
};

class RepairModDefinition;
class SSNanoRepairRecord
{
public:
   float level;      // not written by the constructor; the drain entry's level address (addCallbackEntry's second argument)
   UInt8 enabled;      // set to 1, a byte; meaning not recovered; its address is the drain's satisfied byte
   const RepairModDefinition *typeRow;   // zeroed; the bound repair row
   Damage::Component *damageEntry;               // zeroed; the vehicle's Damage entry
   float invMaxHits;                      // zeroed; 1.0f / damageEntry->maxHits, or 1.0f when there is no usable entry

   // The nano-repair entry binder, reached from applyLoadoutSlotByCode's
   // arm (type bit 0x1000) with the state block on the stack.
   void bindRepair( Int32 key, Damage::Component *entry, Reactor *state );

   SSNanoRepairRecord();   // (ssVehicleParts.cpp); level is not written
   bool tryConsumeSubsystemCharge( ESDamage *damage, Vehicle *vehicle,
                                    float delta, UInt8 *outFlag );
};


// The position record (0x1c B, seven dwords; the field notes are in inc/ssVehicleParts.h).  Its last dword is the
// cached terrain object (a SimTerrain *), stored again later.
class SimTerrain;
class BitStream;
class SimActionEvent;
class SimObjectTransformQuery;
class SSVehicleTickEvent;
class SSObjectEvent;                         // game/inc/ssObjectEvent.h: a squad order
class SSTargetQueryReply;
struct SSVehicleStateQuery;
class SSPositionRecord
{
public:
   Point3I     packedPosition;     // the last packed position (x, y, z), compared and written by the packers
   Point3F     position;   // the unpacked position the readers take back (ESBeam::unpackUpdate)
   SimTerrain *terrain;    // the terrain the packer measures height against
   void setTerrain( SimTerrain *t ) { terrain = t; }   // an inline setter taking a pointer: the tick spills and reloads the argument
   void detectChange( const Point3F &pos, bool *changed, bool *needFull );
   void unpack( BitStream *stream );
   float terrainHeight( const Point2F &at ) const;
   SSPositionRecord();       // (ssVehicleGhost.cpp); the packers build one as a local
   void packPosition( BitStream *bs, bool full ) const;
};

#include <ssVehicleCloakRecord.h>


// The original Vehicle is 0xb30 bytes (class record; Herc is 0xd20), so everything from
// the team mask to the end of the object belongs to this class and not to SSHercObject. Each record below
// is built by the
// constructor's member-initialiser phase by its own out-of-line constructor. The two enabled-state
// records share a layout but have two original constructors, so each is a small derived class with
// its own.
class SSEcmRecord : public SSEnabledRecord
{
public:
   SSEcmRecord();
};
class SSThermalRecord : public SSEnabledRecord             // a different constructor of the same size
{
public:
   SSThermalRecord();
};
class SSVehArmorRecord : public SSArmorSubsystemRecord
{
public:
   SSVehArmorRecord();
};
class SSVehScaledRecord : public SSScaledRecord            // one constructor for both (ssVehicleClass.cpp)
{
public:
   SSVehScaledRecord();
};
class SSVehTurbineBoostRecord : public SSTurbineBoostRecord
{
public:
   SSVehTurbineBoostRecord();
};
class SSVehComputerRecord : public SSComputerRecord
{
public:
   SSVehComputerRecord();
};


struct SSVehicleMountSpawnRecord      // 0x38 B, one per hard point
{
   Int32 weaponTag;
   Int32 aimPointXBits;             // the three following words are the mount's aim Point3F (aimPoint() below), zeroed by the spawn code
   Int32 aimPointYBits;
   Int32 aimPointZBits;
   Int32 muzzleAimWords[ 3 ];       // the aim point computeTargetRangeAndBearing derives: Point3F(0, range, 0) carried through the mount transform
   float netRange;  // the targeting net's "Range" (a float; the spawn code zeroes it as an Int32)
   float netWeaponLock;  // the targeting net's "Weapon Lock" (a float; the spawn code zeroes it as an Int32)
   float netWeaponReady;  // the targeting net's "Weapon Ready" (a float; the spawn code zeroes it as an Int32)
   float netFire;  // the targeting net's "Fire" (a float; the spawn code zeroes it as an Int32)
   float float2C;
   UInt8 aimSolved;   // updatePartCentroid stores solveInterceptPoint's bool here: this mount has a firing solution
   BayesNetInstance *targetingBayesNet;
   SSVehicleMountSpawnRecord() {}     // a bare `ret`: the array new is vector_new_ldtc_ with this as the element constructor
   Point3F *muzzleAimPoint() { return (Point3F *) muzzleAimWords; }
   Point3F *aimPoint() { return (Point3F *) &aimPointXBits; }   // the intercept point solveInterceptPoint last wrote for this mount (updatePartCentroid)
};

// Members are declared in offset order, which is the construction order (constructor,
// the same order) and, reversed, the destruction order of ~Vehicle.
// The 0x58-byte VehicleCollisionEvent (built by one function, consumed by Vehicle::triggerAreaEffect).
class VehicleCollisionEvent : public SimEvent           // 0x58 B, the original VehicleCollisionEvent
{
public:
   Int32   originId;
   Point3F posDir;
   Point3F velDir;
   float   relSpeed;
   float   radiusDiff;
   float   distance;
   float   mass;
   float   scale;
   enum Notify { NotifyIfClosing = 0, NotifyAlways = 1, NotifyNever = 2 };   // mode: 0 tests the geometry, 1 always notifies, 2 skips
   Int32   mode;
   UInt8   strike;          // gates the area effect half
};

// A Point3F with no constructor: the Vehicle's reserved slots are zeroed one by one by its constructor,
// and an array of Point3F would run the vector constructor helper first.
struct SSReservedPoint
{
   float x, y, z;
   void set( float px, float py, float pz ) { x = px; y = py; z = pz; }
};

class Vehicle : public SimMovement
{
   typedef SimMovement Parent;

  public:
   // The orders the order vector holds; defined in game/inc/ssSquadOrder.h.
   class Order;
   class OrderAttack;
   class OrderFormation;
   class OrderAlignHeading;
   class OrderGuard;
   class OrderRetreat;

   // An element of the Vehicle's Vector<Vehicle::AnimationThread> (the original names the template
   // instance); the notes are with SSGhostThreadVector below.
   struct AnimationThread
   {
      int    seq;                        // matched by both searches (an int: the reader pushes it into a Vector<int> by reference)
      TS::ShapeInstance::Thread *thread;
   };

   // The ghost update groups packUpdate / unpackUpdate carry.  A bit is raised with setMaskBits when its state changes;
   // the initial update (NetMaskInitial) sends the groups it covers unconditionally.
   enum NetMask
   {
      NetMaskInitial         = 0x00000001,   // the first update a ghost gets: the owner flags, definition id, mounts, slot codes, pilot name
      NetMaskCommon          = 0x00000002,   // team and the skin / wildcard texture name
      NetMaskDamageState     = 0x00000004,   // the damage record's object state (ESDamage::packObjectState)
      NetMaskRegionStates    = 0x00000008,   // region damage states, sent as the drain snapshot to a client with a touch-list contact
      NetMaskRegionDrain     = 0x00000010,   // the drain snapshot again, after a masked part is pulled off
      NetMaskRangePair       = 0x00000020,   // the pair of 5-bit weapon range values
      NetMaskReactorCharge   = 0x00000040,   // the reactor's charge level, 7 bits (Reactor::packChargeLevelIfFlagged)
      NetMaskMountState      = 0x00000080,   // the weapon array's mount state bytes (WeaponArray::packMountStateBytes)
      NetMaskPartDamage      = 0x00000100,   // the weapon array's part damage values (WeaponArray::packPartDamageValues)
      NetMaskShield          = 0x00000200,   // the shield record's quantized fields; the receiving side re-latches it
      NetMaskPosition        = 0x00000400,   // the packed position
      NetMaskPositionReset   = 0x00000800,   // with NetMaskInitial: the position goes out in the wide form
      NetMaskHeadingAngle    = 0x00001000,   // curHeadingQuant and curAngleQuant, 16 bits each
      NetMaskVelocity        = 0x00002000,   // the three 12-bit velocity components
      NetMaskThrottle        = 0x00008000,   // curThrottle, 6 bits
      NetMaskSteerCommand    = 0x00010000,   // curSteerCommand, 6 bits
      NetMaskAxisSigns       = 0x00020000,   // the control axis sign flags (Vehicle::packAxisSignFlags)
      NetMaskTargetAndMode   = 0x00040000,   // the target id and mode (Vehicle::packTargetIdAndMode)
      NetMaskMountFlag0      = 0x00080000,   // one bit per mount (eight of them): its thread flag; the sensor net raises them
      NetMaskMountFlag1      = 0x00100000,
      NetMaskMountFlag2      = 0x00200000,
      NetMaskMountFlag3      = 0x00400000,
      NetMaskMountFlag4      = 0x00800000,
      NetMaskMountFlag5      = 0x01000000,
      NetMaskMountFlag6      = 0x02000000,
      NetMaskMountFlag7      = 0x04000000,
      NetMaskMountFlags      = 0x07f80000,   // all eight
      NetMaskCloak           = 0x08000000,   // the cloak state: raised when the cloak toggles
      NetMaskAnimationThreads = 0x10000000,  // the animation thread list (sequence and running flag per thread)
      NetMaskFullState       = 0x0001bdec    // what the periodic full-state resend raises: damage, region states, range pair, reactor charge,
                                             // mount state, part damage, position, heading, velocity, throttle and steer command
   };

   // Native; member ownership inferred from the typed receiver.
   void lookupVehicleScript( const char *fn, const char *name, char **result );
   void resolveScriptNames();                // frees and re-resolves the thirteen script names when stale
   virtual bool processEvent( const SimEvent *event );
   void shedMountDebris( Int32 mountIndex, SimDamageEvent *ev );   // spawn and throw the debris for one mount's item
   void requestNavMarkerDrop( Point2F at );   // ask the control stream to drop a nav marker at (x, y)
   Vehicle *ghostParent;   // the ghost parent (onAdd stores the dynamic_cast result); getGhostParent returns it, a bridge test reads its low byte

   enum { NoDefinition = -1 };      // definitionId before a definition is loaded
   enum { NoCockpit = -1 };         // cockpitNodeIndex and cockpitDetailIndex when the shape has none
   enum { NoDropPoint = -1, DropPointInGroup = -2 };   // dropPointIndex: none chosen; pick from the team's DropPointGroup
   // The vehicle definition id: the small integer the wire carries, resolved through
   // findVehicleDefinition(). The create arm reads it off the wire; an update carries none, and the
   // mount-state run's length is the definition's weapon count.
   Int32  definitionId;


   // The vehicle definition record: a pointer, dereferenced directly (the fields the code reads through it
   // agree with the definition class). Distinct from definitionId.
   VehicleDefinition *vehicleDefinition;
   UInt8  reservedFlagByte;                 // never read; the constructor clears it
   UInt8  initStateDone;                          // cleared by the ctor; the last store of Tank / Flyer initState sets it to 1 (Tank, Flyer)
   bool   castsShadow;                          // loadHercShape sets 1 after the instance is stored

   // The highlight-set membership byte: Vehicle::onRemove tests it and, when
   // set, calls removeFromSet( this, 0xe ) (SS_HIGHLIGHT_SET_ID). It is setObjectHighlightMarker's
   // `inSetByte` argument.
   bool   inHighlightSet;
   UInt8  showDisplayNameToHostileViewers;   // set by refreshTargetDisplayTags for a tracked vehicle;
                                            //         getDisplayName reads it
   bool   isCampaignSquadMate;                          // set on the squad mates built from the campaign roster; sent as a flag, read by the camera target pick, the AI throttle arm and the trigger push

   // The "already destroyed" latch: an Int32, not a bool (the ghost reader stores a full dword,
   // is written after readInt( bs, 2 ) and by Vehicle::destroy). Zero is "not destroyed": Vehicle's virtual
   // returns a hardcoded true, and Flyer's and Herc's overrides are
   // `destructionState == 0`; every consumer tests it against zero only.
   enum DestructionState { Alive = 0, Destroyed = 1, Removed = 2 };   // Destroyed: a vital region died (not drawn); Removed: the tick event or the player's removal marked it
   Int32  destructionState;
   Int32  scopeFrameStamp;                         // the scope pass counter stamped when the object is scoped; the Tank locomotion compares it

   // The vehicle's own highlight light, a heap object made by onAdd on the client: onRemove frees it
   // with a scalar delete and nulls it. setObjectHighlightMarker sets its intensity.
   TS::Light *highlightLight;
   UInt8  surfaceContactSeen;                          // initSpawnedVehicle: the last store, a BYTE 0; Herc::collide sets it to 1 after its surface loop and the landing area effect needs it

   // A small object whose empty inline constructor the Vehicle ctor's member phase
   // spills the address of; Tank/Flyer/Herc initState clear
   // it with one memset.
   class QuantState
   {
   public:
      Int32   reservedFirstWord;   // never read; memset clear only
      Int32   reservedSecondWord;   // never read; memset clear only
      SimObject *sentTarget;     // the tracked target last written to the control stream (packUpdate compares and refreshes it)
      Point2I lastSentPair;      // the last-sent quantised 10-bit pair (Flyer /)
      QuantState() {}
   } quantState;

   // The damage sub-object, the original ESDamage (its vtable, which
   // the Vehicle constructor writes), embedded: its entry count and pointer array sit at the end.
   // The entries (Damage::Component) are
   // heap objects the entry vector points at.
   ESDamage esDamageRecord;                  // the vehicle's damage record; ~Damage destroys it

   SSAiTaskOwner *taskController;        // the AI task object (a plain class with no virtuals); applyTaskCommandToController hands it on
   SSAiTaskOwner *getTaskController() { return taskController; }   // inline: the squad-mate loop spills the vehicle pointer before

   // The owning PlayerPacketStreamClient, set by onAdd: on the server by
   // manager->findObject( the owner client id ) and a virtual lookup of "PlayerPacketStreamClient", on the client
   // by manager->findObject( 636 ); the constructor nulls it. A cache,
   // not the binding, which is the PSC's control object (setControlObject); null means never bound.
   PlayerPacketStreamClient *ownerPsc;
   inline void setOwnerPsc( PlayerPacketStreamClient *psc );

   UInt8  demoRecordingActive;                   // set when this client records a demo; gates the demo state records
   // Set by onAdd to !psc->isServer && the stream is in PlaybackMode: this client ghost is a demo-playback view.
   UInt8 inDemoPlayback;
   // The alternate velocity: a byte gate and a Point3F. The constructor's reset block
   // clears the byte and the three dwords, and
   // ssTriggerAreaEffect reads the byte to pick the Point3F as the velocity
   // instead of the one. The constructor spills its address.
   class AltVelocity300
   {
   public:
      UInt8   active;          // selects the second velocity over the first
      Point3F velocity;        // the alternate velocity
      float   lastProgressTime;         // the time the vehicle last moved: set at onAdd and whenever stepPosition or setPosition succeeds; two seconds without it and the parts are destroyed
      AltVelocity300() {}
   } altVelocity;

   // The owner client id: handleUpdateTickEvent's spawn writes the id from the event,
   // the client id carried by VehicleCreateRequestEvent.
   Int32  ownerClientId;
   void   setOwnerClient( Int32 clientId ) { ownerClientId = clientId; }   // inline: the spawn event spills the argument
   WeaponArray *weaponArray;   // THE WeaponArray (a SimSet; inc/weaponArray.h). Until 2026-10-15 this was `UInt32 loadout`, applyLoadoutToAllMounts' third argument, beside a second view of the object it points at; fields.json (certain)

   // The touch list vector (count, data, stride 8).
   Vector<Targeteur> touchList;            // the touch list: {id, type} of every trigger volume entered (Vehicle::checkTriggerVolumes); built with block size 5, freed from ~Vehicle
   // Set to 1 by the ctor's reset block, cleared by ssResolveVehicleScriptNames after it
   // rebuilds the 13 script names; gates that rebuild
   UInt8  scriptNamesStale;
   char   idString[ 11 ];     // scratch string: notifyDetachAndDeleteObject and onAdd write the object id into it with itoa

   // A nul-terminated string the vehicle holds (a per-object name, not the definition's;
   // may be null). Vehicle::write serialises it through writeCharString:
   // `len = d ? strlen( d ) : 0;  write 1 byte len;  if( len ) write len bytes`, so a name over 255
   // characters truncates on the wire. Written by the constructor and inspectRead;
   // read by ~Vehicle, inspectWrite and fnLookup.
   char  *objName;
   // The script function names: one owned string per "vehicle::onX" slot, filled by
   // the script-binding routine through fnLookup; callVehicleScript
   // takes the slot's address; ~Vehicle delete[]s them.
   char  *scriptOnAdd;   // "vehicle::onAdd"
   char  *scriptOnAttacked;   // "vehicle::onAttacked"
   char  *scriptOnEnabled;   // "vehicle::onEnabled"
   char  *scriptOnDisabled;   // "vehicle::onDisabled"
   char  *scriptOnDestroyed;   // "vehicle::onDestroyed"
   char  *scriptOnArrived;   // "vehicle::onArrived"
   char  *scriptOnNewLeader;   // "vehicle::onNewLeader"
   char  *scriptOnNewTarget;   // "vehicle::onNewTarget"
   char  *scriptOnScan;   // "vehicle::onScan"
   char  *scriptOnSpot;   // "vehicle::onSpot"
   char  *scriptUnused;   // the one script-name slot of the run that nothing fills, clears or frees
   char  *scriptOnTargeted;   // "vehicle::onTargeted"
   char  *scriptOnMessage;   // "vehicle::onMessage"
   char  *scriptOnAction;   // "vehicle::onAction"
   // The engine's rate record (its ctor, bind, derive and
   // entry-bind routines write all of it). It does not reach the next record,
   // which is the ammoPack component below, and the scale after it is a float the vehicle owns.
   SSSubsystemRateRecord subsystemRates;

   // Not part of the record above. getLoadoutRestrictionLevel reads its gate and
   // returns 2 when the byte is clear, 1 otherwise.
   const Damage::Component *ammoPack;

   // The pilot-input scale: a float the vehicle ramps up at 0.08 per second (plus 1.0 per second with the
   // field stabiliser) and clamps to 1.0f,
   // that applyAreaDamageAndImpulse scales down, and that the Flyer multiplies into its pitch / roll / yaw / climb inputs.
   float  controlInputScale;

   // The cloak record (the next member
   // follows it directly). It is the cloak subsystem sub-object (loadout arm;
   // mountable-type table entry { 0x00000040, "cloak" }), not a weapon group.
   SSVehicleCloakRecord cloakRecord;

   SSEcmRecord ecmRecord;
   SSThermalRecord thermalRecord;

   // The three aggregate stats updateVehicleStatValue checks against the server caps and
   // getVehicleDefinition recomputes; measured live on a spawned Adjudicator:
   // mass = 57.9999924, combat value = 11820.0, tech level = 6.
   float  totalMass;
   float  totalCombatValue;
   Int32  techLevel;
   float addedMass;   // the mass the addVehicleMass console command adds to; getVehicleDefinition's recompute starts totalMass from it
   Resource<SimActionMap> actionMap; // the inline Resource store; the inlined unlock is its destructor

   // The team mask. Written by the spawn as a zero-extended byte of the request's team field
   // (PlayerManager.cpp). A live herc holds 4: a single-bit mask, not a tree index, which is why
   // teamMaskFromTreeIndex exists.
   Int32 team;   // the scope code reads the low byte as `(UInt8) team`

   Int32        dropPointIndex;           // spawn writes the request event's index, i.e. -2
                                        //         in multiplayer and 0 in single player
   void setTeamMask( UInt8 mask ) { team = mask; }          // inline: spills the byte and reloads it for the store
   void setSpawnFlag( Int32 flag ) { dropPointIndex = flag; }

   // The byte Vehicle::onAdd tests before it binds a control object. The
   // constructor writes 0; only the garage / depot / preview routines set it
   // (setPreviewFromVehicleName, setDepotVehicle, handlePlayerVehicleSelect
   // and others).
   UInt8        previewMode;

   UInt8        inOrderCallback;    // runGuardedCallback's re-entry byte: set while an order's accept/execute runs, a second order queued meanwhile is dropped

   // A float the vehicle eases toward the target value: scope update moves it by at most
   // `1.3333333f * dt` (with the previous time stamp and a "still moving" byte); the
   // constructor sets 0.6f.
   float        scopeRange;          // ctor 0.6f; also written by the scope update
   float  scopeEasedAt;                     // the time scopeRange was last eased at (Vehicle::updateScopeRangeExtents)
   float  scopeRangeTarget;                   // the target scopeRange eases toward
   UInt8  scopeEasing;                          // set by setZoomTarget while scopeRange is still easing toward scopeRangeTarget
   EulerF getAimAngles() { return aimAngles; }   // by value, through EulerF's copy constructor (Herc::getHeading, the updateTrackedHeading pair)
   EulerF  aimAngles;                        // the current aim angles limited to aimLimits: quantised on the wire as the range pair; the ctor clears it, HUD attach (Tank::processEvent) zeroes it
   Point3F aimLimits;                       // replicateSpawnState quantises x and z against aimAngles.x / aimAngles.z as their range; the ctor sets (1.0472f, 0, 0.8727f), Tank::initState (1.309f, 0, 0)
   EulerF  weaponAimAngles;                        // the angles the weapon array places its mounts by (handed to updateAllMountTransforms; the Herc view reads it as an EulerF); Tank::scaleControlAxesBackToInput copies aimAngles into it
   Point3F aimLimitsFull;                       // the ctor sets (1.309f, 0, 1.0472f), Tank::initState (1.309f, 0, 0)
   UInt8 aimSolutionEnabled;   // when 0, ssTickComputeAimSolutionInLocalSpace skips the intercept solution and takes the control-axis timer arm
   UInt8  sensorRefreshPending;                          // a deferred sensor refresh: advanceNetObjectSubsystems runs updateSensorEffects once while it is set and then clears it; the ctor clears it, a client-side arm sets it

   // The object's transform, a TMat3F: Vehicle::write emits the 12 position bytes and passes the transform to
   // computeHeadingFromVector.
   TMat3F       publishedTransform;              // the transform: flags (captured live as 2), the matrix (captured as identity), the position (the 12 bytes write emits).
                                        //   Typed as a TMat3F since the warp assigns the 13 dwords over it,
                                        //   which only a struct assignment compiles to.
   TMat3F       eyeTransform;               // a second TMat3F: identity(), and the 13-dword copy out of the deleted object's transform; the eye transform ssHercQuery.cpp copies out
   Point3F cockpitPoint;                        // a point: warpMovementToEventTransform copies the event's p here while the HUD is attached; ssHercView.cpp's aim position
   UInt8  hudAttached;                          // set 1 when the HUD view is attached (Tank::processEvent, Herc, Flyer) and 0 when detached; Vehicle::attachVehicleToHudView attaches only while it is clear
   float  throttleCommand;                  // the speed command in [-1,1]: the AI task's [0] or the input axis; updateGroundLocomotionState copies it to the Tank's throttle (/) which drives acceleration; the Herc clamps it to +-1, the Flyer passes it to applyMovementForces. Tank packUpdate sends it as the late 6-bit value (curThrottle)
   float  steerCommand;                     // the turn command in [-1,1]: the AI task's [4] or the input axis; the yaw rate is steeringRateCap * this (integrateSteeringAndHeading ->). Tank replicateSpawnState quantises it to 0..62 as curSteer and packUpdate sends it as the early 6-bit value
   float  steerCommandRate;                 // the ghost's rate for steerCommand, (snapSteer - steerCommand) / dt; integrateSteeringAndHeading adds dt * this to steerCommand

   // A float scale the control-axis path multiplies in place (handleAxisInputEvent
   // handleVehicleControlAxisEvent); Vehicle::packVehicleState
   // reads it too.
   float        throttleScale;           // ctor 1.0f; also multiplied in place elsewhere
   float desiredSpeed;   // the desired speed: the Herc reads it as the local +y want-velocity (ssLocoTerrain) and the anim rate scale; Tank::updateLocomotion copies forwardSpeed here; initSpawnedVehicle / the death path store 0
   // A FLOAT: Flyer::ssFlyerMovement stores the ground speed ssLtFastSqrt( vx*vx + vy*vy ) here (locally owned only),
   // the Herc's steering block (ssLocoTerrain.cpp) subtracts it from the turn-rate band and stores
   // m_dot( row1, lVelocity ) back, and Tank's steering-rate cap takes its fabs.  The constructors zero it with a dword store.
   float  forwardSpeed;
   union { Int32 hudSpeedScaleBits; UInt8 hudSpeedScaleBytes[ 4 ]; float hudSpeedScale; };   // the HUD speed readout's cached scale (HudMtrRadar::onRender, latched by hudSpeedScaleCached); the ctor clears the dword; the scope pass also tests byte 2 as a hold flag: set, the vehicle is scoped only where the client already holds its ghost
   UInt8  hudSpeedScaleCached;              // set once hudSpeedScale is latched (HudMtrRadar::onRender)
   inline float getSpeedScale();            // the cached scale, latched on first use (HudMtrRadar::onRender); defined in ssHudMtrRadar.cpp
   inline float getThrottle();              // the scaled throttle axis (HudMtrRadar::onRender); defined in ssHudMtrRadar.cpp
   float subsystemDrainLevel;           // callback accumulator for reactorState
   // The reactor drain's satisfied byte: initSpawnedVehicle registers it with subsystemDrainLevel
   // in the reactor block's callback list; non-zero while the reactor can supply the
   // standing drain. checkTargetStillCurrent and updateWeaponFiring treat
   // zero as "no power to fire". The HUD mirrors it raw.
   UInt8 subsystemDrainSatisfied;
   VehicleCollisionImage collisionImage;   // constructed and destroyed with the member phase.  Its queryContext is what applyAreaEffect saves and processQuery's collision-image arm overwrites; its shapeImage is the scratch collision image applyAreaEffect swaps in
   Resource<TS::Shape> shapeHandle;     // the inline Resource store; the inlined unlock is its destructor. loadShape assigns the loaded handle
   ESShapeInstance *esShapeInstance; // loadHercShape stores the constructed instance here
                                        //         it
   VehicleRenderImage *clientRenderImage;   // client render image: loadHercShape publishes its shapeInstance, pullOff resets its material list

   // An array the vehicle owns: onRemove releases it with operator delete[]
   // The skin / wildcard texture name: a heap string, released with delete[] in onRemove; the constructor nulls it.
   char        *skinName;
   Vector<Vehicle::AnimationThread> animationThreads;        // Vector<Vehicle::AnimationThread> ; built ->, freed ->
   // The four control axis objects (ssControlAxis.h): yaw, move/speed, two more.
   // ~Vehicle frees and nulls each.
   TimedTransition *controlAxes[ 4 ];

   // An Sfx handle: onRemove fetches the effect subsystem (SS_EFFECT_SUBSYSTEM_INDEX)
   // through the manager's virtual lookup, calls selectHandle, stop and release
   // on it, then nulls the field: the vehicle's own looping sound.
   UInt32       lockToneSfxHandle;
   Int32        aimNodeIndex;          // the shape instance node transform the aimed mount reads (Flyer::computeAimedMountWorldTransform)
   Int32        cockpitNodeIndex;            // the shape node "cam" (else "camera") the cockpit view and the crouched mount query read; -1 when the shape has none
   Int32        cockpitDetailIndex;          // the matching "cam" (else "camera") detail, animated before that node is read; -1 when none
   // The command and status words are zeroed twice by the constructor; the status word is then given bit 1 by a
   // one-bit bitfield assignment, so it is left holding 2.
   BitSet32     commandFlags;              // ctor leaves it == 0; the command-flag word (handleInGameCommand's xor / or / test arms)
   BitSet32     statusFlags;               // ctor leaves it == 2
   BitSet32     vehicleStateFlags;      // the ghost bitfield. Bit 0 and bit 4 are also tested as bytes (a byte test): that is BitSet32::test with a constant mask; the byte read is vehicleStateByte
                                        //         bit 0 written by Vehicle::unpackUpdate,
                                        //         bit 4 by Herc::unpackUpdate.
   // The two-level inline the original tick arm tests bit 0 through (Tank::processEvent,
   // Herc): a mask test yielding (x != 0), wrapped by a bool-returning accessor.
   UInt32 testVehicleStateFlag( UInt32 mask ) const { return ( vehicleStateFlags & mask ) != 0; }
   bool   isLocallyOwned() const { return testVehicleStateFlag( SS_VEHICLE_STATE_LOCALLY_OWNED ); }
   UInt8  vehicleStateByte( Int32 i ) const { return ( (const UInt8 *) &vehicleStateFlags )[ i ]; }   // one byte of the vehicle state flags (BitSet32 has no byte view)
   UInt32 testVehicleStateByteFlag( UInt32 mask ) const { return ( vehicleStateByte( 0 ) & mask ) != 0; }   // the same test through the byte view: the aim block re-reads bit 4 from memory, not from the bit-0 load
   SSPositionRecord positionRecord;   // the position record, cleared whole; its last dword is the cached terrain object (= terrainObject); the Herc code clears it as the `confirmed` slot

   // The vehicle's fallback point: three dwords that the code
   // copies into the caller's Point3F on both default arms; the
   // constructor zeroes them.
   Point3F      regionPoint;          // the fallback point getRegionPoint copies out
   SimObject *trackedTarget;             // the tracked target (ssFiringLineGate.cpp, ssActionCoordinator.cpp); applyAreaDamageAndImpulse tests the owner's tracked target == this
   SimObject *confirmedTarget;           // the confirmed target the setTrackedTarget bridge reads and writes beside trackedTarget
   Int32  reservedTargetWord;                         // never read; the constructor clears it
   const char *targetDisplayName;            // resolved target text (setTrackedTarget, / /)
   UInt32 reservedWord;   // never read or written by name
   UInt8  lockWarningArmed;                          // the missile-lock warning tone is armed (sets it with tone handle and the deadline); the cone test and the clear path reset it
   float  missileLockDeadline;                                   // the missile-lock warning deadline: manager time + 5.0, or the 1e31 sentinel
   Int32  orderTargetMarkerId;                         // the order-target marker id: Vehicle::refreshOrderTargetEntry looks it up, the next/previous refreshers step it, getRegionPoint-side esRefreshOrderTarget sets it; -1 when none
   Vector<Sensor::Blip> sensorBlipList;   // Vector<Sensor::Blip>; built ->, freed ->
   Int32  lastAttackerId;                        // the id of the object that last damaged this vehicle; 0 for none
   Int32        reservedSpawnId;            // never read; initSpawnedVehicle sets it to -1
   union { UInt8 latchedFlagByte; bool latchedFlag; }; // the latched-flag query returns the raw byte

   UInt8  artilleryAmmoWarned;                          // artillery out-of-ammo script already fired; setTrackedTarget's damage path clears it
   Int32  destroyedTargetId;                    // the id of the tracked target when it is a destroyed vehicle or a flagged static shape; the TargetDestroyed tick reports it to the script and clears it
   SimTerrain *terrainObject;                  // the object of manager id 8, kept by dynamic_cast< SimTerrain * >; a class of its own
   Point3F impactDirection;                        // the impact direction: ssVehicleImpactDir / Tank recoil write it normalised, Vehicle::packAxisSignFlags sends it, ssTickUpdateViewShake consumes and zeroes it; the axis-sign section packs it
   Point3F viewShakeOffset;                        // the low-passed view-shake offset ssTickUpdateViewShake adds to cockpitPoint (0.3*target + 0.7*offset); zeroed first

   // The vital-region window (a start and a size): on location code 4, draws a random
   // offset into it and turns it into a region key (signed comparisons).
   Int32        firstDamageRegion;    // first region key of the window
   Int32        damageRegionCount;    // number of regions in the window
   Vector<int> *regionSoundIds;          // per-region sound id vector used by explode
   Int32 *destroyedPartCodes;              // count-prefixed Int32[] consumed/deleted
   Vector<bool> vitalRegions;            // the Vector<bool>; its array pointer (address) is the per-chassis vital-region byte table, indexed by (region - firstDamageRegion)
   Int32        destructionRegionId;               // initSpawnedVehicle writes -1
   Point3F destructionImpulse;             // damage-event momentum; zero without collision data
   Point3F destructionImpulsePoint;         // collision point relative to vehicle origin

   // Native explode stores its selected SimPartDebris and registers deleteNotify; the readers (the view
   // transform of the dying vehicle) use only its SimDebris / SimMovement side.
   // Concrete subclass initState clears this slot; the Vehicle constructor itself does not.
   SimDebris *explosionCarrierDebris;
   // Two native transforms, written by explode before debris placement.
   TMat3F brokenNodeToWorld;
   TMat3F ejectToReference;
   Int32  lockMode;                         // REPLICATED: applyEnabledStateChange's mode argument (0..3, SSSS_LOCK_*), stored first
   Int32  lockClientId;                         // REPLICATED: applyEnabledStateChange's notifier client id, stored second
   // THE LOCK-WARNING LATCH: checkTargetStillCurrent clears it when the target changes or is lost and sets
   // it once the target has been warned, so one lock warns the target once.
   UInt8  lockWarningSent;
   // The mount data: the Vehicle ctor builds it through its address
   // (the Vector<MountPoint> sits inside it).
   struct mountData
   {
      union {
         Int32 mountedTypeMask;                          // the ctor clears the whole dword
         UInt8 mountedTypeBytes[ 4 ];                    // as the code reads them: the second and third bytes (the field stabiliser gate and the life support gate)
      };
      Vector<MountPoint> mountPointSlots;  // Vector<Vehicle::MountPoint> ; built ->, freed ->
      union {
         UInt8  mountCodeBytes[ 24 ];          // the same bytes, cleared as a block
         UInt16 mountCodes[ 12 ];           // the default mountable codes, one word per mount point (Tank::initState, Flyer::initState store them as words)
      };
   } mountState;
   Int32  gaitMode;                         // 1 at init; Flyer::selectGaitFromGroundSlope indexes its descent-rate / gait-scale tables with it; the event arm stores its value30 here
   Int32  formationIndex;                         // the formation of the last OrderFormation executed; ssRunCallbackOverSet hands it to the formation issue
   Int32  formationSlot;
   Int32  formationTargetId;                         // the order's target id; the id the formation issue is sent with

   // A flag word just below the order vector (not part of it): zeroed at
   // then given its default bit by a bitfield assignment.
   BitSet32 orderFlags;                       // ctor leaves it with only its default bit set; the byte view is orderFlagsByte()
   UInt8    orderFlagsByte( Int32 i ) const { return ( (const UInt8 *) &orderFlags )[ i ]; }
   VectorPtr<Order *> orderList;   // the Vector<Vehicle::Order *>; built by the member constructor (->), freed by the member destructor
   float zigzag;  // the damage state clears it as an Int32; the detection net registers it as the float "zigzag"
   BayesNetInstance *pilotSkillNet;      // loadPilotSkillBayesNet; freed by ~Vehicle
   BayesNetInstance *detectionNet;       // loadDetectionBayesNet; freed by ~Vehicle
   BayesNetInstance *aggressionNet;      // loadAggressionBayesNet; freed by ~Vehicle
   // The state floats the four Bayes nets read and write, each bound by registerStateVariable( "<name>", &member ).
   float  targetTouchedInput;
   float  targetUntouchedInput;
   float  blastAlertActiveInput;
   float  blastAlertExpiredInput;
   float  undetectedInput;
   float  detectedInput;
   float  targetSlotFirstInput;
   float  targetSlotSecondInput;
   float  targetSlotLaterInput;
   float  aggressionHighInput;
   float  aggressionLowInput;
   float  fitnessHighInput;
   float  reservedInput;                 // bound by no net; never read
   float  fitnessLowInput;
   float  frontalInput;
   float  behindInput;
   float armedInput;                  // armed share of the target's mounts; Vehicle::evaluateAiSubNetwork feeds it to the pilot-skill net
   float unarmedInput;
   float  ownArmedInput;
   float  ownUnarmedInput;
   float  targetDamageHighInput;
   float  targetDamageMedInput;
   float  targetDamageLowInput;
   float  circleOutput;
   float  flankOutput;
   float  snipeOutput;
   float  ramOutput;
   float  straffeOutput;
   float  straightStop;
   float veteranInput;              // the pilot record's skill dword
   float rookieInput;
   float netRetreat;   // the aggression net's "retreat"; constructor zeroes it as an Int32
   float leftInput;                    // positive part of the lateral dot
   float rightInput;                  // negated negative part of the lateral dot
   float straightInput;
   float targetLeftBodyOutput;     // net output for aim part 0
   float targetRightBodyOutput;   // net output for aim part 1
   float targetBodyOutput;             // net output for aim part 2, the incumbent
   float targetWeaponOutput;         // net output for aim part 3
   float targetRandomOutput;         // net output for aim part 4
   float  reservedAiFloat;                         // never read (set by the constructor only)
   UInt32 reservedAiWords[ 3 ];   // never read or written by name
   float bestTargetScore;   // the best target score of the last pickTarget pass (reads it as a float, clears it as an Int32)
   Int32  aimSolveMode;                         // which body part the aim solution targets (SS_AI_AIM_*); named by offset
   SSVehicleMountSpawnRecord *mountRecords;   // one record per hard point; allocated by initSpawnedVehicle, freed by ~Vehicle
   SSReservedPoint reservedPoints[ 5 ];                 // each zeroed by the constructor's inline Point3F::set( 0, 0, 0 ); never read
  Point3F aimConvergencePoint;
   // Seven DeltaTimers: seven unrolled calls, so
   // seven members and not an array (which would compile to the vector_new helper).
   DeltaTimer selectionChangedTimer;                // the target-selection timer: its pending bit runs onSelectionChanged
   DeltaTimer aiSubNetworkTimer;
   DeltaTimer componentAiTimer;
   DeltaTimer firingLineTimer;
   DeltaTimer orderTimer;
   DeltaTimer selectionContainsTimer;
   DeltaTimer aiStateTimer;
   SSBlastAlertTimer blastAlertTimer;    // armed by a hostile blast. A Timer plus the armed byte (ctor)
   Timer  eventChatterTimer;                         // the 5-second throttle on the team-adjusted chat message of event subtype 5 (ssVehicleTick)
   Timer  lockWarnTimer;                         // the 3-second lock-warning throttle (getElapsed / reset)
   Timer  reservedTimer;                         // never read (set by the constructor only)
   Timer  chatterTimer;                         // the two combat-chatter throttles (getElapsed / reset, /)
   UInt8  lockReportLatch;                          // a missile lock is already being reported
   Int32  lockReportSource;                         // who is reporting the lock: a client id, -1 anonymous, 0 none
   float  noTargetChatterPeriod;                         // the chatter period while there is no tracked target
   float  hasTargetChatterPeriod;                         // the chatter period while a target is tracked
   Vector<unsigned int> knownIds;   // Vector<unsigned int>; built ->, freed ->
   Vector<unsigned int> ownerIds;   // the owner-id list (the original template argument is `unsigned int`; UInt32 is the width the helpers compare in): built (->), freed (->)
   Timer  damageChatterTimer;                         // the throttle on the pilot's damage chatter (no oftener than every 15 seconds)
   float  leftServos;                         // ctor/spawn store 1.0f
   float  rightServos;                         // ctor/spawn store 1.0f
   float  yawVelocity;                         // named from the SSHercEventLayout constant / the quoted use
   UInt8  displayOnly;                          // 1 on the vehicles the shell/loadout/saved-game code builds beside previewMode; suppresses the AI profile load, the HUD sensor prefs save and the reactor latch
   bool   nameTagEnabled;                       // the name-tag toggle (IDACTION_TOGGLE_NAME_TAG / SET_NAME_TAG); a bool

   // The AI profile selector: serialised (Vehicle::write emits four bytes,
   // Vehicle::read restores it). Set by the constructor, setAiProfileAndReload and
   // loadVehicleAiAndAmbient (-1, "none"); inspectRead reaches setAiProfileAndReload.
   Int32        aiProfileId;
   char  *createDisplayName;                // owned create string; display-name fallback after pilot name
   CampaignState *pilotRecord;              // selected pilot record

   // The subsystem (reactor) state block (inc/ssSubsystemState.h), constructed
   // by from the Vehicle constructor. It contains a Vector<T>, so a memset
   // of a whole vehicle would zero the vector's block size.
   Reactor reactorState;                // Reactor: ctor; its drain Vector is freed

   SSShieldRecord shieldRecord;       // the shield record (inc/ssVehicleParts.h); passed whole to ssAreaHitArcFactor
   Sensor sensorRecord;          // the sensors record, built
   SSVehArmorRecord armorRecord;         // the armor subsystem sub-object
   SSVehScaledRecord capacitorRecord;    // the capacitor subsystem sub-object
   SSVehScaledRecord shieldCapacitorRecord; // the shieldCapacitor subsystem sub-object
   SSVehTurbineBoostRecord turbineBoostRecord;   // the turbine-boost record, initialised
   SSNanoRepairRecord nanoRepairRecord;  // the nanoRepair record (inc/ssVehicleParts.h)
   SSVehComputerRecord computerRecord;   // the computer record, initialised
   Damage::Component *regionRecord;          // the region record the delta arm of applyAreaDamageAndImpulse damages
   Damage::Component *electroHull;           // the electroHull component pointer
   Damage::Component *laserTargeting;        // the laserTargeting component pointer
   Damage::Component *fieldStabilizer;    // the fieldStabilizer component pointer
   Damage::Component *lifeSupport;           // the lifeSupport component pointer
   UInt8  chatterAllowed;                          // 1 at init; maybePostRandomChatMessage returns 0 when it is clear

   // An object the vehicle marks for deletion when it goes: onRemove calls
   // markForDelete( this->manager, the object ) and, unlike the other teardown slots,
   // does not null it. The constructor nulls it.
   ESNavMarker *navMarker;              // the vehicle's nav marker: esPlaceNavMarker news an ESNavMarker into it, addObject s it and tells the owner (deleteNotify)

   // The nav-marker drop the control stream carries: requestNavMarkerDrop writes it, packVehicleState
   // sends it and the receiving side hands the point to esPlaceNavMarker.
   bool    navMarkerPending;
   Point2F navMarkerAt;

   // The last dword of the original Vehicle: a C string. Vehicle::write tests the pointer
   // (0 -> length 0), calls strlen, writes four bytes of length and then the bytes.
   // The wait-room getter lazily caches the vehicle filename here.
   char        *vehicleFileName;
   // SSHercObject's own storage begins right after this. Ghost-record values with no declared offset live
   // in locals in ssVehicleGhost.cpp: appending a field here would move every field after it.

   // Vehicle::Vehicle: __fastcall( this ) alone, returns `this`. objName, skinName
   // and vehicleFileName must be initialised there: read delete[]s two of them.
   Vehicle();
   bool processQuery(SimQuery *query); // inherited query virtual

   // Vehicle::setTrackedTarget.  Takes the new target
   // (null clears).  Non-virtual; ssDamageState.cpp.
   void setTrackedTarget( SimObject *target );
   bool unpackClientMessage( StreamIO *stream );   // non-virtual (ssVehicleGhost.cpp): the server's reader of one client-to-server message
   const char *__fastcall getDisplayName( Int32 viewerTeamMask ) const;

   // The ghost-bit and flag-word tests the pack / tick code runs through BitSet32::test as a bool.
   bool testGhostBit( UInt32 mask ) const { return vehicleStateFlags.test( mask ); }
   bool testStatusFlag( UInt32 mask ) const { return statusFlags.test( mask ); }
   void setStatusFlag( UInt32 mask, bool on ) { statusFlags.set( mask, on ); }
   UInt32 testStatusFlagU( UInt32 mask ) const { return statusFlags.test( mask ); }   // BitSet32::test's own UInt32: a plain test, no second bool conversion

   // The cloaked status bit (SS_VEHICLE_STATUS_CLOAKED), which the detach path tests, as the bool the original inline returns.
   bool cloakBitSet() const { return statusFlags.test( SS_VEHICLE_STATUS_CLOAKED); }

   // Vehicle::getVehicleDefinition, 380 B: the aggregate-stat recompute (it fetches no
   // definition). Herc::read, Tank::read and Flyer::read call it last: the definition's three
   // seeds, the loadout walks over the codes, the WeaponArray's part-type walks, then
   // the two subsystem binds.
   void getVehicleDefinition();

   // --- Non-virtual members that used to be free ss*( Vehicle *, ... ) functions ---
   // ssAreaDetach.cpp: a self-damage sphere at `point`.  `scaledRadius` is the sphere radius and `strength` the damage
   // that is divided by the surface count.
   void applyAreaEffect( const float *point, Int32 id, float scaledRadius, float strength );
   bool triggerAreaEffect( const VehicleCollisionEvent *ev );   // event 0x44b: the collision's impulse and, on a strike, the area effect
   // the SimObjectTransformQuery answer.
   bool nativeObjectTransform( SimObjectTransformQuery *query );
   // answers the 0x494 target query.
   bool fillTargetQueryReply( SSTargetQueryReply *query );
   // answers the 0x493 state query.
   bool fillStateQueryReply( SSVehicleStateQuery *query );
   // ssSensorNet.cpp: switch the cloak effect flag and play its sound.
   void setEffectFlagAndPlay( bool request );
   // vehicle event 0x402.
   void popObjectActionMap();
   // pick the tracked target along the aim ray.
   void pickTargetByRay();
   // is the tracked target ahead; copies its position to `outPos` when that is not null.
   bool getTrackedTargetPosition( float *outPos );
   SimObject *getTrackedTarget() { return trackedTarget; }
   // stable build: the vehicle has ONE delete-notify link per object
   // (SimObjectList::pushBack dedups), shared by every slot below that points at it. A slot that lets go
   // of an object calls releaseNotifyRef with its own slot id: the link is cleared only when no OTHER slot
   // (trackedTarget, the AI task's target, the nav marker, a Flyer's three nav slots) still points there.
   enum NotifyRefSlot { NotifyRefTracked = 1, NotifyRefTask, NotifyRefNavMarker,
                        NotifyRefFlyerObject, NotifyRefFlyerMover, NotifyRefFlyerSet };
   bool notifyRefHeldElsewhere( SimObject *obj, Int32 slot );
   void releaseNotifyRef( SimObject *obj, Int32 slot );
#line 988
   // record a target change for the demo (sub-tag 2, the target's ghost index).
   void recordTargetChange();
   // the ground and vehicle-on-vehicle impacts the Herc and Tank collision slots call.
   void colGroundImpact( SimObject *other, const float *worldPoint, bool first );
   void colCollisionImpulse( Vehicle *other, const Point3F &velocity );
   // ssVehicleGhost.cpp: the control axis sign flags.
   void packAxisSignFlags( BitStream *bs );
   // ease scopeRange toward its target and answer it.
   float updateScopeRangeExtents();
   // ssVehicleTick.cpp: the 0x420 and 0x401 vehicle events.
   bool updateWeaponChargeAndMounts( SSVehicleTickEvent *ev );
   bool updateArtilleryState( SSVehicleTickEvent *ev );
   void setAllowUnchargedFire( bool allow );        // inline, ssVehicleModule.cpp: weaponArray->allowUnchargedFire
   bool notifyArtilleryOutOfAmmo();                 // the "ArtilleryOutOfAmmo" script message, once
   // ssWeaponArray.cpp: the console-restored HUD preferences.
   void loadHudPrefs();
   void saveWeaponGroupPrefs();   // (ssVehicleModule.cpp): the weapon groups' console preferences

   // --- More non-virtual members that used to be free ss*( Vehicle *, ... ) functions ---
   // ssAiStateNet.cpp: feed the vehicle's AI inputs through the state network; the winning mode, or 0 without a pilot record.
   Int32 aiEvaluateStateNetwork();
   // ssSensorAiModule.cpp: the distance from this vehicle to the object, 0 for none.
   float aiDistanceToObject( SimObject *other );
   // ssSensorAiModule.cpp: whether the id is in knownIds.  No caller in the image.
   bool hasVectorId( UInt32 id );
   // the aim solution in the vehicle's local space.
   void computeAimSolutionInLocalSpace();
   // ssAreaDetach.cpp: a damage event's area effect on this vehicle; true on every path.
   bool applyAreaDamageAndImpulse( SimDamageEvent *ev );
   // maybe post one of the pilot's quick-chat lines; 1 when posted.
   bool  maybePostRandomChatMessage( Int32 baseIndex, Int32 weight, float probability, float loudnessScale, Int32 senderOverride );
   // the hold-fire and shut-down squad orders: chatter, then the order flags.
   bool  acknowledgeTargetOrderWithChatter( SSObjectEvent *ev );
   bool  acknowledgeOrderWithChatter( SSObjectEvent *ev );
   // ssSquadCommand.cpp: the make-leader order: this vehicle moves to the front of its group and takes the leader flag.
   bool  reorderChildrenAndNotify( SSObjectEvent *ev );
   // ssSquadCommand.cpp: the rotation order: every other vehicle of this one's group gets its formation slot.
   bool  runCallbackOverSetMembers( SSObjectEvent *ev );
   // post a ghost-reference event of `kind` for this vehicle's ghost, when it has one.
   void  createGhostRefRecord( Int32 kind );
   // ssLocoTerrain.cpp: put the vehicle on the terrain and align it to the heading.
   void alignToTerrainHeading();
   // ssLocoTerrain.cpp: the terrain height at `pos`; resolves and caches terrainObject first.
   bool getTerrainHeight( const float *pos, float *zOut );
   // ssMissionLoco.cpp: low-pass the view shake offset toward a new random target.
   void updateViewShake();
   // ssSensorNet.cpp: restart the weapon charge clocks and remember the tracked target as the confirmed one.
   void cacheCurrentTargetAsPrevious();
   // the best target among the tracked one and the sensor contacts, or 0.
   SimObject *pickBestTarget();

   // --- the loadout family (original Vehicle methods) ---
   // Install ( typeBit, item code, the vehicle's Damage entry ) into the receiver the type bit names, then recompute the
   // aggregate stats.  The entry is the one stack argument (`ret 4`).
   void applyLoadoutSlotByCode( UInt32 typeBit, Int32 code, Damage::Component *entry );
   // Returns 2 when the ammo-pack restriction applies (flag bit 0, a fitted ammo pack whose entry is not
   // destroyed), else 1.
   Int32 getLoadoutRestrictionLevel();
   // Sets mountedTypeMask = the OR of every filled slot's type bit; then the WeaponArray's ammo multiplier
   // follows the restriction level.
   void rebuildLoadoutTypeMask();
   // Unbind and remove the slot's Damage entry, empty the slot, rebuild the mask, recompute the stats.
   void clearLoadoutSlot( Int32 slot );
   // Fit item `code` into slot `slot` (0 empties it).  False when the slot, the item, the mount's type mask or size refuse.
   bool setLoadoutSlotItem( Int32 slot, Int32 code );
   // The slot record of mount point `index`, or 0 outside the vector: the bounds-checked accessor inline the depot's loadout walkers
   // expand inline: a bounds test, then the slot record array indexed by 8 bytes.
   MountPoint *mountSlotAt( Int32 index )
   {
      return index < 0 || index >= mountState.mountPointSlots.size() ? 0 : &mountState.mountPointSlots[ index ];
   }
   void resizeNodeArrayForShape();

   // The four Bayes-net loaders loadVehicleAiAndAmbient calls.  Each takes the 32-byte inline net file name inside the
   // vehicle definition and returns whether every state variable bound.
   CampaignState *loadVehicleAiAndAmbient();         // resolves pilotRecord, seeds the seven DeltaTimers, binds the four Bayes nets; returns pilotRecord
   bool loadTargetingBayesNet( char *netName );     // one instance per weapon mount
   bool loadPilotSkillBayesNet( char *netName );
   bool loadDetectionBayesNet( char *netName );
   bool loadAggressionBayesNet( char *netName );

   // Vehicle::onAdd: the client-side control-object binding. The
   // server sends the owner (ownerClientId in the ghost create, plus an ownership bit as the
   // create's first bit); the client compares it against its own SimManager's id and calls
   // PlayerPacketStreamClient::setControlObject on the stream it finds by object id.
   bool onAdd();

   void requestSensorSweep();   // non-virtual, called by nothing

   // Neither destroyed nor a garage preview: the two bytes read together as one 0/1 value.
   bool isLiveVehicle() const { return destructionState == 0 && previewMode == 0; }

   // The first 55 slots are SimMovement's; Vehicle adds the 22 below, and every
   // derived class keeps them at these indices. Where the original body is a bare `ret` /
   // `mov al,1` / `or eax,-1` it is a one-line inline defined after the class with its //@written
   // marker (getHeading compiles to a load from the float pool and a return, not a zero load).
   // respondToImpact's code (the ghost message too): the hard landing, the other ground contacts that play the wall sound, the notify that plays the
   // vehicle-hit sound and keeps the velocity.  Event subtypes 2..4 of the 0x401 arm carry the same codes.
   enum ImpactCode { ImpactHardLanding = 2, ImpactWall = 3, ImpactVehicle = 4 };
   virtual void  respondToImpact( Int32 code );        // (Tank's body is Tank::respondToImpact; callers: hard landing, impact notify, processEvent subtypes 2..4) Vehicle (ssVehicleClass.cpp), Herc
   // The original base/Tank/Flyer answer is zero; Herc overrides this slot with its animation
   // thread pointer. The original member name is unrecovered.
   virtual TS::ShapeInstance::Thread *getAnimationThread() { return 0; }   // laid out with the first vtable that uses it (tank.cpp's)

   // sets the reactor latch (status bit 0x40) and the byte
   // (reactorState.rechargeEnabled), which handleVehicleControlAxisEvent tests before it lets a
   // drive axis through. The Tank's override calls it and then starts or stops the
   // engine loop. Dispatched from Vehicle::unpackUpdate, unpackVehicleState,
   // initSpawnedVehicle and acknowledgeOrderWithChatter.
   virtual void  setReactorLatch( bool on );
   virtual ~Vehicle();                // Vehicle::~Vehicle: out of line, so the member Vectors' destructors are not expanded into every derived destructor

   virtual void  setImpactDirection( const Point3F *impulse );   // Vehicle/Herc/Flyer (ssVehicleImpactDir.cpp, THE BODY), Tank (Tank::setImpactDirection)
   virtual void  initializeDamageRegions();                    // Vehicle `ret`; Herc builds and marks regions
   virtual void  initializeCockpitNodes();                    // Vehicle (ssInitCockpitNodes), Herc
   virtual Int32 getPreviewAnimationSequenceIndex();        // (its one caller stores it in previewAnimationSequenceIndex, ssInitCockpitNodes; Herc 6, Flyer/Tank 0) Vehicle returns -1, Herc
   virtual void  computeAimedMountWorldTransform( TMat3F * );
   virtual const Point3F *getContactNormal();           // (Herc returns, the base an up (0,0,1); the AI reads ->z as a tilt test) Vehicle (returns a stack buffer's address), Herc
   virtual void  loadShape( Int32 definitionId );     // Vehicle does nothing, Herc (loadHercShape), Tank (Tank::onAdd, processArguments)
   virtual bool  isNotDestroyed();                 // (Herc: == 0) Vehicle returns true, Herc
   virtual void  loadControlActionMap();                   // (Herc loads Herc.sae and pushes it on the action handler) Vehicle `ret`, Herc
   virtual void  spawnIntoWorld();                   // Vehicle (initSpawnedVehicle), Herc (spawnIntoWorld)
   virtual float getHeading();                    // (Tank hullHeading, Herc aimAngles.z; the radar rotates its bitmap by it) Vehicle returns 0.0f, Herc

   // The two control-axis slots setTrackedTarget calls: the original Vehicle
   // vtable holds its own functions in these two slots, and the Herc inherits both. The
   // original Tank overrides both and the Flyer the first.
   // The inverse of scaleAndClampControlAxes. Both quotients are computed
   // and spilled before either is stored; the middle store is an integer zero and all three are raw
   // dword moves. There is no clamp on this side.
   virtual void scaleControlAxesBackToInput()
   {
      Int32 *dst = (Int32 *) &weaponAimAngles;

      const float x = aimLimitsFull.x * aimAngles.x / aimLimits.x;

      const float z = aimLimitsFull.z * aimAngles.z / aimLimits.z;

      dst[ 0 ] = *( (const Int32 *) &x );
      dst[ 1 ] = 0;
      dst[ 2 ] = *( (const Int32 *) &z );
   }
   virtual void scaleAndClampControlAxes( const Point3F *axes );

   virtual void getRegionPoint( Int32 code, Point3F *out ); // Vehicle getRegionPoint (written, no ops table); Herc
   virtual Point3F *getForwardVector( Point3F *out );   // (the +Y row of matrix) Vehicle/Herc, row 1
   virtual void packVehicleState( BitStream *stream );   // Vehicle (packVehicleState), Herc
   virtual void unpackVehicleState( BitStream *stream );   // Vehicle (unpackVehicleState), Herc
   virtual void recordDemoState();
   virtual void readDemoState( StreamIO *stream );     // the reader that pairs with recordDemoState; Flyer reads its demo record from the stream

   // SimObject::type is protected; the original code tests the byte of the type word in place.
   // Not virtual: no change to the vtable.
   UInt32 ssTypeBits() const { return type; }
   // The same word as a BitSet32 copy: the chatter dispatch tests it through a frame copy.
   BitSet32 ssTypeSet() const { return type; }

   // "Already destroyed", the predicate on destructionState. The sense is the inverse of
   // the virtual ("not destroyed") on purpose: its one consumer, ssBreakIntoPartDebrisPlan's
   // first argument (breakIntoPartDebris's guard), wants the positive sense. Not
   // virtual: that would change the vtable shape.
   bool ssAlreadyDestroyed() const { return destructionState != 0; }

   // Vehicle::onGroupAdd: the owned
   // herc ghost joining the client's GhostGroup: the previous "player" renamed "oldPlayer", this one
   // named "player", the ActionCoordinator's play-screen entry, then
   // focusCamera("player"). The parent is not called.
   void onGroupAdd();

   // Vehicle::onRemove, 341 B, a virtual. Tank, Flyer and Herc each call it; Tank
   // and Flyer run their own sound stop around it, Herc deletes its child after it.
   void onRemove();

   // The console playAnimSequence / stopAnimSequence arms' Vehicle half: both mark the ghosts dirty
   // (mask 0x10000000) on the server copy and keep animationThreads, the list the ghost record replicates.
   void playSequenceAndReplicate( Int32 sequence, bool forward );
   void markGhostsDirty( Int32 sequence );

   // Vehicle::onDeleteNotify, 367 B, a virtual (Tank and Flyer call it; Herc
   // clears its child first). The base SimContainer::onDeleteNotify runs first.
   void onDeleteNotify( SimObject *object );

   // Vehicle::saveHudSensorPrefs, 120 B, called only from onRemove.
   void saveHudSensorPrefs();

   // Vehicle::write: the persistent write slot.
   // Returns Persistent::Base::Error (4 = WriteError, chosen by
   // the stream's status); the early-out forwards the base's error unexamined.
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   // Vehicle::read, write's mirror: vtable slot 0, called qualified by Herc, Tank and
   // Flyer. Returns 0 (Ok) or 3 (ReadError). `version` is only forwarded to the base read; every
   // gate tests the byte the stream carries at offset 20, which write emits as a literal 6. The
   // transform event it rebuilds is a stack local handed to processEvent.
   Persistent::Base::Error read( StreamIO &sio, int version, int user );

   // The original overrides of existing SimObject / SimNetObject slots (no new virtuals; the table
   // stays 77 slots). Herc, Tank and Flyer call inspectRead / inspectWrite / onPreLoad / packUpdate /
   // read qualified; getUpdatePriority and buildScopeAndCameraInfo are vtable only and inherited.
   DECLARE_PERSISTENT( Vehicle );   // getClass, t, tag 'VEHI'
   void  inspectRead( Inspect *insp );
   void  inspectWrite( Inspect *insp );
   void  onPreLoad( SimPreLoadManager *loader );
   float getUpdatePriority( CameraInfo *camInfo, DWORD updateMask, int updateSkips );
   DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs );
   void  buildScopeAndCameraInfo( Net::GhostManager *cr, CameraInfo *camInfo );   // (Herc, Tank, Flyer inherit it)

   // Vehicle::getRegionPoint, a virtual. Tank, Flyer
   // and Herc override the slot with a thunk that remaps the 0..2 enum into
   // their own region keys and tail-calls it. __fastcall( this, code, out ), void.

   void unpackUpdate( Net::GhostManager *, BitStream * );
   TS::ShapeInstance::NodeInstance *findRegionNode( Int32 regionKey, Int32 index );
   void pullOffPart( Int32 code, const Point3F &pos, const Point3F &dir, bool flag );   // pull the region's parts off the shape, as debris when flag
   void buildDamageRegionNodeTables( Int32 firstRegion, Int32 lastRegion,
                                     Int32 detailSubtrahend );
   void markDestroyed( Int32 value );          // native Vehicle owner
   void explode( Int32 componentId );           // native Vehicle::explode
   void breakIntoPartDebris();                   // native Vehicle::breakIntoPartDebris

   // The mount-state run's length, and the part-damage loop's bound with it: the original writer
   // packMountStateBytes writes one writeInt( ..., 8 ) per slot while i < the weapon array's mount count,
   // the WeaponArray. That count is the vehicle's weapon count (4 on the original server),
   // while the create's separate run of 10-bit values is 8. This tree takes it from the definition.
   UInt32 getLoadoutRestrictionMode();
   float energyExtraSum();
   const char * statsWarningTag( float capTech, float capMass, float capCombat );
   const char * addStatsWarningTag( float capMass, float addMass,
                                         float capCombat, float addCombat );
   void postTeamAdjustedChatMessage( Int32 tag, Int32 textArg );
   void chooseDropPointTransform();
   bool handleInGameCommand( const SimActionEvent *ev );
   bool areaRunPartDestructionWalk( SimDamageEvent *ev );
   ESNavMarker * refreshOrderTargetEntry();
   void applyEnabledStateChange( Int32 clientId, Int32 mode );
   void deleteAttachedObject();
   float getPrimaryPartThreshold();
   void getMountedItemCenter( Int32 regionKey,
                               float *centreOut, Int32 objectSpace );
   bool copyTransformAndVelocityToRecord( SSMountNodeQuery *query );
   void pushOrClearOwnerIds( unsigned int id );
   void placeObjectOnTerrainWithHeading();
   void updateSensorContactsAndEffects( UInt8 wantEnemy );
   void setAiProfileAndReload( Int32 profile );
   void runGuardedCallback( Vehicle::Order *order );
   void popOwnerCommandEntry();
   bool idIsInSelection( Int32 objectId );
   Int32 mountGroupIdByOrdinal( Int32 ordinal );
   void eraseAllOwnerIds( UInt32 id );
   Vector<Sensor::Blip> * buildMatchingObjectList( bool rebuild );
   Int32 loadoutMaxAgg();
   Int32 findNearestSetMember( SimSet *set );
   void advanceNetObjectSubsystems( float delta );
   void setZoomTarget( float value );
   void setObjectHighlightMarker( bool enable, Int32 styleIndex );
   void updateAiStateFromNetwork();
   void refreshTargetDisplayTags();
   void notifyPlayerRemoved();
   void notifyLastAttachedObject( Int32 arg );
   Vehicle *getGhostParent();
   void forEachSelectedObject();
   Int32 targetSlotIndex();
   void updateMountReadyFlags();
   Int32 nextMountInSameGroup( Int32 n );
   float loadoutScaledSum();
   float loadoutFlatSum();
   void updateSensorState( float delta );
   void resetPartsAndSubsystems();
   bool isRetreating();
   bool checkTargetStillCurrent();
   bool areAllPartsIntact();
   void packWeaponGroups();
   void packTargetIdAndMode( BitStream *bs );
   float selectTurnRateBandForAngle();
   bool isTargetInLineOfFire( const Point3F *targetPoint, SimObjectId expectedId );
   bool handleVehicleControlAxisEvent( const SimActionEvent *ev );
   void computeSubsystemStatusCode();
   void computeSecondarySubsystemStatus();
   void unpackFlaggedIntField( BitStream *bs );
   void targetNextContact( bool wantEnemy );
   void sendWeaponGroupSelection();
   void evaluateAiSubNetwork();
   void reactToNearbyHostile();
   bool queueCallbackForOtherObject( SSObjectEvent *ev );
   void pullOffPartByType( Int32 code );
   bool pullOffPartForEvent( ESDestroyEvent *ev );
   void pullOffQueuedParts();
   void onRegionDestroyed( Int32 regionKey, SimDamageEvent *ev );
   Int32 resolveCurrentTargetId();
   bool handleObjectEventWithChatter( SSObjectEvent *ev );
   void clearInvalidLoadoutSlots();
   Int32 weaponArrayCount();
   bool tryFireSelectedWeapon();
   bool statsFitCaps( float capMass, float addMass, float capCombat,
                            float addCombat );
   void unpackWeaponGroupsFromStream( StreamIO *stream );
   bool touchListHasType( Int32 key ) const;
   void targetPrevContact( bool wantEnemy );
   void updateWeaponFiring();
   void updatePartCentroid();
   void updateComponentsAndAi();
   void onSelectionChanged();
   void gatherPartStateForComponent( Int32 n );
   void evaluateBayesNetIfPresent();
   void computeTargetRangeAndBearing( Weapon *w, Int32 i );
   void checkTargetInFiringLine();
   void announceSubsystemFailure();
   void runSpawnHookIfAuthoritative();
   void refreshOrderTargetAndPrevMarker();
   void refreshOrderTargetAndNextMarker();
   void recordCommandPacket( const SimActionEvent *ev );
   void postLoadoutActionEvents( float sample );
   void detachPartAndNotifyGhosts( Int32 key );
   Int32 nthLiveEntryCodeInTable( Int32 n );
   void notifyArtilleryFired( Int32 shot );
   void getMountedItemBounds( Int32 code, Box3F *box );
   void dropToTerrainIfInFormation();
   void detachPartByType( Int32 code );
   void detachAllPartsOf( Int32 code );
   Int32 countLiveEntriesInTable();
   bool chooseUnoccupiedDropPoint( SimSet *set, SimManager *manager );
   bool checkTriggerVolumes( TargeteurChangedEvent *ev );
   bool applyTaskCommandToController( TaskCommandEvent *ev );
   bool evaluateFiringConeOverlap2D( Vehicle *other );
   void flagViewpointNear( const void *ref );
   bool damageChanged( DamageChangedEvent *ev );
   void unpackImpulseOrClear( BitStream *bs );
#if STARSIEGE_VERSION >= 1004
   // 1.004: a create record for a game of version 4 or later also carries the server's data: each mount
   // point's component row, the definition's movement columns and the hard points' aim limits (ssVehicleNet.cpp).
   void packMountables( UInt32 version, BitStream *bs );
   void unpackMountables( UInt32 version, BitStream *bs );
   void unpackHardPointAimLimits( UInt32 version, BitStream *bs );
#endif
   bool setHoldPositionOrder( SSObjectEvent *ev );
   bool setChatterSubjectAndTaskTarget( SSObjectEvent *ev );
   bool setChatterEffectFlagPair( SSObjectEvent *ev );
   bool setZigZagOrderFlag( SSObjectEvent *ev );
   bool setChatterEffectFlag( SSObjectEvent *ev );
   bool runTriggerForEventSource( ScanEvent *ev );
   bool notifyThenDeleteAttachedObject( void * /*ev*/ );
   bool notifyDetachAndDeleteObject( SSObjectEvent *ev );
   bool detachAllParts( ESRegenEvent *ev );
   void attachVehicleToHudView();
   Int32 indexOfIdInTouchList( Int32 id );
   bool terrainNormalAt( const Point3F *pos, Point3F *outNormal );
   Int32 nextSetMember( SimSet *set, Int32 current );
};

//---------------------------------------------------------------------------------------------
// The Vehicle's one-instruction virtual overrides, defined out of the class so each can carry its
// marker.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047c390 Vehicle::initializeDamageRegions
inline void Vehicle::initializeDamageRegions()
{
}

//@WRITTEN 0x0047c394 Vehicle::getPreviewAnimationSequenceIndex
inline Int32 Vehicle::getPreviewAnimationSequenceIndex()
{
   return -1;
}

//@WRITTEN 0x0047c398 Vehicle::computeAimedMountWorldTransform
inline void Vehicle::computeAimedMountWorldTransform( TMat3F * )
{
}

//@WRITTEN 0x0047c39c Vehicle::loadShape
inline void Vehicle::loadShape( Int32 definitionId )
{
}

//@WRITTEN 0x0047c3a0 Vehicle::isNotDestroyed
inline bool Vehicle::isNotDestroyed()
{
   return true;
}

//@WRITTEN 0x0047c3a4 Vehicle::loadControlActionMap
inline void Vehicle::loadControlActionMap()
{
}

//@WRITTEN 0x0043a568 Vehicle::getHeading
inline float Vehicle::getHeading()
{
   return 0.0f;
}

// Vehicle::recordDemoState and readDemoState, both a bare `ret`, are defined in
// ssVehicleModule.cpp, between Vehicle::refreshTargetDisplayTags and Vehicle::getPrimaryPartThreshold.


// The length of the create arm's run of 10-bit values is `[findVehicleDefinition(defId) + 0x118]`,
// original data, so the wire format is not self-describing.

// The mount-state run's length: the number of weapons the definition mounts, which is what the
// original WeaponArray's mount count holds (4 against the create's 8).
extern "C" Int32 ssVehicleDefWeaponCount( Int32 definitionId );

// The definition's weapon ids in mount order, for the part-damage active test.
extern "C" Int32 ssVehicleDefWeaponIds( Int32 definitionId, UInt8 *out, Int32 max );

// packAxisSignFlags, 231 bytes: three control axes (the impact direction), as one
// magnitude flag each (fabs(v) >= 0.5f) plus, only when that flag is set, a sign flag
// on the raw signed value against 0.0f: three to six bits. Its reader is
// unpackImpulseOrClear, which decodes the pair to -1.0f / 0.0f / +1.0f.

// packTargetIdAndMode, 77 bytes: writeFlag( id != 0 ); if set writeInt( id - 0x800, 10 );
// then writeInt( mode, 2 ): 3 bits or 13. The id (vehicle->lockClientId) is a PlayerManager client
// id (base 0x800), so the representable set is { 0 } U [ 0x800, 0xbff ]. The mode (vehicle->lockMode)
// is 0..3: targeted / dropped / missile lock / incoming. Its reader is unpackFlaggedIntField
// (which re-adds the 0x800).

// packWeaponGroups, 241 bytes: puts no bits on the ghost wire. It writes bytes through
// the demo recorder's stream (recordPacketEvent), or returns when
// there is none; packUpdate's call site is gated on the recording byte, so a reader
// consumes nothing for it. Layout: a tag byte 4, a group-count byte 3 (a constant), then per group a
// count byte from SSWeaponGroup::countOccupiedSlots followed by one index byte per emitted slot. The original loop
// is wrong and the transcription reproduces it.

// The helper packWeaponGroups calls and nothing else does. Counts indices
// 0 .. group->count-1 whose membership byte is non-zero.

// A linear
// scan of the touch list (8-byte {id, type} elements) for an element whose type word equals
// `key`. Its one caller is Vehicle::packUpdate.

// setObjectHighlightMarker, 209 bytes: reached by unpackUpdate and
// behind the 2-bit field read. The style index is two bits
// (~0xe7ffffff is 0x18000000, bits 27 and 28).
enum SSHighlightTypeBits
{
   SS_HIGHLIGHT_ENABLED = 0x04000000,
   SS_HIGHLIGHT_STYLE_MASK = 0x18000000,
   SS_HIGHLIGHT_STYLE_SHIFT = 27
};

// The vehicle uses its SimObject::type word, manager, membership byte, and
// TS::Light directly. SimObject::flags is a different word.

// setEffectFlagAndPlay, is Vehicle::setEffectFlagAndPlay (ssSensorNet.h): the one sound
// id, read at both branches; the subsystem is fetched through the manager's virtual with
// index 0x15.
#define SS_HIGHLIGHT_SET_ID       0x0e

// The constructors SSEcmRecord::SSEcmRecord and
// SSThermalRecord::SSThermalRecord are two functions, not one called
// twice: they differ in the order of two stores and are called from two places in Vehicle's
// constructor. The record is 0x18 bytes, and its drainSatisfied byte starts as 1, not 0. The field names are
// in ssSubsystemAccessors.h's SSSubsysEnableRecord.

// More command flag bits.
// Command flag bits 8, 9, 10: the shield capacitor, capacitor and turbine boost are switched on.  unpackVehicleState
// gates each record on its bit; packVehicleState sends and clears them; unpackUpdate sets bit 10 from boostActive.
#define SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON 0x100UL
#define SS_VEHICLE_COMMAND_CAPACITOR_ON        0x200UL
#define SS_VEHICLE_COMMAND_TURBINE_BOOST_ON    0x400UL
// Command flag bit 7: the reactor is requested; the tick hands it to setReactorLatch.
#define SS_VEHICLE_COMMAND_REACTOR_REQUESTED   0x80UL


// The local player's vehicle in the manager (ssVehicleModule.cpp).
Vehicle *findLocalPlayerVehicle( SimManager *manager );

#endif
