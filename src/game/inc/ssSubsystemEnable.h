#ifndef _SSSUBSYSTEMENABLE_H_
#define _SSSUBSYSTEMENABLE_H_

class SSShieldRecord;
class SSVehicleCloakRecord;

#include <ssDamageDecl.h>

class VehicleDefinition;

//
// Subsystem enable/disable and the subsystem rate records; ssSubsystemEnable.cpp has the routines.
// Three different records live here and must not be merged:
//   SSSubsystemEnable      the shield's record; constructor.
//   SSSubsystemRateRecord  the engine's record; constructor.
//   SSSubsystemBindRecord  the cloak's record; constructor, no derived rates.
// The callback sink is modelled as counters (how many times the entry was added).
//

// The type-registry entry that typeEntry points at in the shield and engine records.  Shields
// use the array of the shield registry, engines the array of the engine registry (the count follows).
// Its capacity column is the capacity the level is expressed in (the level getter divides by it) and
// its recharge column is the rate setEnabledState hands the callback sink.
struct SSSubsystemTypeEntry
{
   float capacity;
   float rechargeRate;

   // A divisor with no zero guard, as in the original; what it scales is not established.
   float defBC;
};

// The installed component that SSSubsystemEnable::component and SSSubsystemRateRecord::component
// point at.  Both binders store the reciprocal of the component's divisor field beside the pointer,
// so that field is a divisor.
struct SSSubsystemComponent
{
   float maxHits;
   float curHits;
   UInt8 queued;   // gate read and. NOT read by this file.
};


// The original record is embedded in the Vehicle and in the Turret.
// It holds three binding triples, each (type-registry entry, installed component,
// 1.0f / component's divisor field), written by its own binder and guarded by `divisor > 0.0f`:
//
//     shield, its array and count
//     shieldModulator, its array and count
//     shieldAmplifier, its array and count
//
// The reciprocals are the only dwords the constructor leaves unwritten.

// The record-form entry points work on the original record in place; the `void *` is the same
// convention ssSpawnHooks.h uses. The decisions live in one static helper in the .cpp that both
// forms call. SSShieldRecord::setEnabled (ssVehicleClass.h).

// The limit initSpawnedVehicle computes:
//     ( rec->typeEntry ? rec->typeEntry->capacity : 0.0f ) * 1.0f
float ssSubsystemRecordSpawnLimit  ( const void *rec );


// SSSubsystemEnable -- the behaviour model of the record. It is the same object:
// every routine it models is called on the Vehicle's shield record and its 24 offsets all lie in [0, 0x60).
// It is not layout-compatible (declaration order, four observation counters), so it cannot stand in for it:
// SSShieldRecord (ssVehicleParts.h) lays out all 0x60 bytes.
struct SSSubsystemEnable
{
   // The type-registry entry, the "source" the enable path guards on.
   const SSSubsystemTypeEntry *typeEntry;

   // A float level.
   float level;

   UInt8 state;        // the enabled flag
   UInt8 strengthHigh;       // cleared when enabling
   UInt8 dirty;        // set on any real change

   // The tracking enable: applyEnabledStateAndLevel and unpackOptionalQuantizedFields store a wire bit
   // into it, and store 0 when the target holder is null.  It gates the arm that steers the shield.
   UInt8 trackingActive;

   // The target holder is a holder, not the target: B1's arm 3 reaches the tracked object through it.
   // ssSetSubsystemSinkAndSource stores the address of the Vehicle's tracked target slot here, so the
   // shield's facing tracks the current target.  An opaque pointer here.
   SimObject **trackedObjectHolder;

   // caches component->curHits: the check compares the live value against it and, on a
   // difference, calls setEnabledState (false) then (true) and refreshes it.
   float cachedCurHits;       // the last dword of the 0x60-byte record

   // A second dirty byte, set only by markDirtyAndClampToLimit; no reader found.
   UInt8 clampDirty;

   const SSSubsystemComponent *component;
   float invMaxHits;                         // = 1.0f / component->maxHits, same binder

   bool  haveSink;     // non-null

   Int32 addCount;     // observable effect: addCallbackEntry calls
   Int32 removeCount;  // observable effect: removeCallbackEntry calls

   // What setEnabledState hands addCallbackEntry; the sink is not modelled.
   float lastSinkRate;
   float lastSinkRechargeRate;
};


// SSSubsystemRateRecord -- the engine's record.
// The engine's registry row is EngineDefinition (ssSubsystemState.h): what newEngine builds and the
// entry binder scans for.
class EngineDefinition;

class SSSubsystemRateRecord
{
public:
   const EngineDefinition *typeEntry;
   float speedRate;                            // derived, capped at def->maxSpeed
   float inverseRate;                         // derived, = 1.0f / speedRate
   float posAccelRate;                            // derived, capped at def->maxPosAcceleration
   float negAccelRate;                            // derived, capped at def->maxNegAcceleration
   float steeringRate;                            // derived, uncapped
   UInt8 present;                           // 1 once a definition is bound
   float mass;                              // the vehicle's total mass
   const VehicleDefinition *def;
   const Damage::Component *component;          // written: the vehicle's damage entry
   float invMaxHits;                         // written: 1 / component->maxHits
   UInt8 destroyedAnnounced;                            // cleared; set once the server has reported the component gone, so it is reported once

   // The energy value Vehicle::inspectWrite prints: no definition bound -> 0.0f; no component -> 0.0 (the double pool);
   // else ( component->curHits * invMaxHits + 1.0f ) * speedRate * 0.5f.
   float energyValue() const
   {
      if( typeEntry == 0 )
         return 0.0f;
      return component == 0 ? 0.0 : ( component->curHits * invMaxHits + 1.0f ) * speedRate * 0.5f;
   }

   // The forward acceleration at a speed: the energy factor times the lerp from 1 to the engine type's loss factor by how loaded the
   // speed leaves the engine (the vehicle depot's acceleration bar).
   float accelerationAt( float speed ) const;   // inline, ssSubsystemState.h (it reads EngineDefinition)
   float engineRate( float speed, bool accelRate ) const;   // inline, ssSubsystemState.h

   // initSubsystemRecordAndDeriveRates -- the constructor of the record (ssVehicleClass.cpp).
   SSSubsystemRateRecord();

   // A member, not a free function: as a member the loop's registers come out as the
   // original ones. The loadout arm hands it the engine record, the item code and the
   // vehicle's damage entry.
   void bindEngineEntry( Int32 key, const Damage::Component *entry );
   void bindSubsystemDefinition( float totalMass, const VehicleDefinition *definition );
   void recomputeSubsystemRateLimits();
};


// The engine registry: gSsEngineRegistry, ssSubsystemState.h.
EngineDefinition *engineFindOrCreate( Int32 key );


// SSSubsystemBindRecord -- the cloak's record.  No derived rates, no derive call.
struct SSSubsystemBindRecord
{
   UInt8 present;
   float mass;
   const VehicleDefinition *def;
};

class SSVehicleCloakRecord;     // ssVehicleClass.h

// Takes the cloak record BASE, not its bind triple: the binder stores into the record past its head.
// No null test, as in the original.

#endif
