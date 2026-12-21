#ifndef _SSSUBSYSTEMRECORDS_H_
#define _SSSUBSYSTEMRECORDS_H_

//
// ssSubsystemRecords.h -- the four Vehicle subsystem records that ssSubsystemAccessors.cpp reads and writes: the capacitor / shield-capacitor
// record, the turbine-boost record, the computer record and the enabled-state record.
// They live here, and ssVehicleClass.h includes this file, so the declaration stays single while ssSubsystemAccessors.cpp does not need the whole
// Vehicle header: that header brings inline comdat bodies and EXTDEFs into the object, and the first linked object's comdat copy wins.
//

#include <sim.h>
#include <ssDamage.h>
#include <ssSubsystemState.h>

// Both are initialised by initScaledRecordWithUnitFactor: the leading members = 0 and the last = 1.0f.
// The processEvent 0x401 arms for sub-types 10 and 13 clear level again.
// What the words mean is not recovered.
//
// typeRow is the bound component and damageEntry its damage entry: handleInGameCommand's capacitor arms
// test the vehicle's two capacitor records, then the entry pointer, then the entry's destroyed byte
// (Damage::Component::queued).
class SimContainer;
class Vehicle;
class CapacitorDefinition;
class SSScaledRecord
{
public:
   float level;   // 0 at init; cleared again by the event arms; the capacitor binder copies the row's level here
   CapacitorDefinition *typeRow;  // 0 at init; the bound component (the capacitor row)
   Damage::Component *damageEntry;           // 0 at init; the component's Damage entry
   float invMaxHits;               // 1.0f at init

   // The capacitor entry binder, reached from the two capacitor
   // arms of applyLoadoutSlotByCode with the state block on the stack.
   void bindCapacitor( Int32 key, Damage::Component *entry, Reactor *state );
   bool drawFromSubsystemReserve( float *levelSlot, Vehicle *vehicle,
                                   float scale, Int32 isManagerOne );
   void clampReserveToCapacity();
   float drawSubsystemGaugeIfActive();
};

// THE turbine-BOOST record in the Vehicle (0x14 B).  The gate is the component / entry pair
// (handleInGameCommand's IDACTION_TURBO arm): component, then its Damage entry.
class BoosterDefinition;
class SSTurbineBoostRecord
{
public:
   float level;   // 0 at init; the booster binder copies the row's level here
   bool  boostActive;                   // 0 at init; Vehicle::pack writes it as a flag
   BoosterDefinition *typeRow;    // 0 at init; the bound component (the booster row)
   Damage::Component *damageEntry;           // 0 at init; the component's Damage entry
   float invMaxHits;                  // not written by the constructor; 1.0f / damageEntry->maxHits, written by the binder

   // The turbine / rocket booster entry binder, reached from
   // applyLoadoutSlotByCode's arm (type bits 0x10000 and 0x40000) with the state block on the stack.
   void bindBooster( Int32 key, Damage::Component *entry, Reactor *state );
   void setActiveGuarded( bool state );
   float locoSubsystemPerformanceFactor();
   float turbineBoostLevelOverDef();
   void drainSubsystemCharge( float delta );
   bool toggleActive();
};

// The computer record in the Vehicle (0xc B), initialised by a routine (which writes two members only).
// invMaxHits is read as a float by the scan arm (level = entry->curHits * rec[0]).
class SSComputerRecord
{
public:
   float invMaxHits;                 // not written by the constructor; the binder stores 1.0f / entry->maxHits, so entry->curHits * invMaxHits is the computer's health fraction (every gate below multiplies by it)
   const ComputerDefinition *typeRow;   // 0 at init; the bound computer component (the computer row)
   Damage::Component *damageEntry;           // 0 at init; the component's Damage entry

   // The computer entry binder, reached from applyLoadoutSlotByCode's
   // computer arm.
   void bindComputer( Int32 key, Damage::Component *entry );

   // The four gates: the computer's health fraction against four of its row's thresholds (false while the computer is unbound or destroyed).
   bool exceedsAutoThreshold();
   bool exceedsLeadThreshold();
   bool exceedsLabelsThreshold();
   bool exceedsClosestThreshold();
   float zoomFactor();
   float scanRange();
};

// The armor subsystem record. Its initialiser writes component = 0 and two flag bytes = 0.
// The Damage's armor record points at it, and the damage pack test
// reads its component.
class ArmorDefinition;
class SSArmorSubsystemRecord
{
public:
   const ArmorDefinition *component;  // the bound armor component (the armour row), null until one is installed
   UInt8  repairEnabled;             // the component's repair rate is positive; findClosestSubsystemInArc repairs the emptiest entry while it is set
   UInt8  balanceEnabled;            // the component's balance rate is positive; the same function moves hit points from the fullest entry into the emptiest while it is set

   // The armour binder, reached from applyLoadoutSlotByCode's armour arm.
   void bindArmor( Int32 key );

   // the per-tick armour step from the vehicle tick
   //: repair the emptiest region entry, then move hit points from the fullest into it.
   // True when either moved anything; *changed says whether the packed damage-state word changed.
   bool repairAndBalance( ESDamage *damage, UInt8 *changed, float delta );
   float applyWeaponSpreadModifiers( float *damage, Int32 materialTag,
                                    float cap, float spread,
                                    float wA, float wB, float wC, float wD );
};

// THE enabled-STATE record, two of them in the Vehicle (0x18 B each), initialised by their constructors.  Its owner pointer
// is the vehicle itself.
class SSEnabledRecord
{
public:
   bool   enabled;       // 0 at init; a bool: handleInGameCommand's toggles negate it
   UInt8  drainSatisfied;   // 1 at init: The only non-ZERO store.  The `satisfied` byte Reactor::addCallbackEntry is handed; the enable body turns the subsystem off while it is on and this is clear
   float  drainAccumulator;   // 0 at init; the address of this dword is the key the enable arm hands Reactor::addCallbackEntry / Reactor::removeCallbackEntry (the drain accumulates into it as a float), and the proximity update zeroes it each tick
   float elapsed;   // 0 at init; the proximity update accumulates elapsed seconds in it as a float
   SimObject *owner;      // the Vehicle that holds the record
   void   setOwner( SimObject *v ) { owner = v; }   // an inline setter taking a pointer: the Vehicle constructor spills and reloads the argument
   void  *typeRow;   // 0 at init; the bound component row: an ECMDefinition for the ECM record, an ThermalDiffuserDefinition for the diffuser (handleInGameCommand's ECM arm tests it)
   Damage::Component *damageEntry;   // 0 at init; the component's Damage entry, whose destroyed byte is the destroyed flag

   // the ECM binder, the Vehicle's first state record; applyLoadoutSlotByCode's arm.
   void bindEcm( Int32 key, Damage::Component *entry );
   // the thermal diffuser binder, the Vehicle's second state record.
   void bindThermal( Int32 key, Damage::Component *entry );
   void setThermalEnabledState( UInt8 state, Reactor *context );
   void setEcmEnabledState( UInt8 state, Reactor *context );
   void updateThermalProximity( const Point3F *position, SimContainer *peer,
                                 float delta, Reactor *context );
   void updateEcmProximity( const Point3F *position, SimContainer *peer,
                                 float delta, Reactor *context );
};

// One of the shield record's binding triples (the modulator and the amplifier): the registry row, the Damage entry
// the loadout installed, and 1.0f / entry->maxHits.  Each has its own binder over its own registry.
class SSShieldAttachment
{
public:
   const MountableDefinition *typeRow;  // the matched registry row, 0 when unbound
   Damage::Component *damageEntry;           // the vehicle's Damage entry
   float invMaxHits;                  // 1.0f / damageEntry->maxHits; not written by the constructor

   // Inline: the shield record's member-construction phase clears both slots through their address
   // before its body runs.
   SSShieldAttachment() { typeRow = 0; damageEntry = 0; }

   // The installed item's current hit points times the precomputed scale, 0.0f with no entry: the inline the state-flag apply
   // reaches through an address computation.
   float scaledLevel() const { return damageEntry ? damageEntry->curHits * invMaxHits : 0.0f; }

   // the modulator; applyLoadoutSlotByCode's arm.
   void bindModulator( Int32 key, Damage::Component *entry );
   // the amplifier.
   void bindAmplifier( Int32 key, Damage::Component *entry );

   // the amplifier's gain on the rate, ( row->defB4 - 1 ) * the installed item's health fraction + 1;
   // 1.0f with no amplifier bound.  The row is the amplifier's (ssSubsystemState.h ShieldAmplifierDefinition).
   float amplifierFactor() const;
};

#endif
