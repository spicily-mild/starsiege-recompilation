#ifndef _SSVEHICLECLOAKRECORD_H_
#define _SSVEHICLECLOAKRECORD_H_
#include <ssDamageDecl.h>

// The cloak subsystem record, split out of ssVehicleClass.h so ssSubsystemEnable.cpp
// (the binder takes the record base) can name it without pulling the whole vehicle header into that object.

#include <types.h>
#include <ssSubsystemEnable.h>

class CloakDefinition;
class Reactor;

class SSVehicleCloakRecord
{
public:
   // The per-component-type registry entry, the same kind SSSubsystemRateRecord::typeEntry
   //        holds.  The binder clears it, then stores the
   //        matched entry out of the cloak registry.  The binder reads two of its float columns.
   const CloakDefinition *typeEntry;

   // THE RE-engage delay has elapsed.  markSubsystemDueAfterHalfSecond sets it once half a second has
   // passed since the stamp at
   //        armEffectUnlessSuppressed clears it.  A BYTE.  (This note read "nothing writes or reads it"
   //        until the sensor cluster's
   //        four callees on this record were transcribed.)
   UInt8  engageDelayElapsed;

   // THE stamp the half-second delay is measured from: armEffectUnlessSuppressed stores the current time
   // here, the constructor
   //        clears it as a dword.
   float armStamp;

   // THE CLOAK'S drain level and, beside it, its satisfied BYTE: setEffectCallbackRegistered hands their
   // addresses to the reactor block's
   //        addCallbackEntry and removeCallbackEntry, so the reactor accumulates the cloak's power draw into
   //        drainLevel and reports back through drainSatisfied, exactly as the Vehicle's standing-drain members do for the standing drain.
   float  drainLevel;
   UInt8  drainSatisfied;

   // The bind triple, and it is a sub-object rather than three loose fields because
   //        SSVehicleCloakRecord::bindSubsystemDefinition takes a pointer to exactly this.  Under the
   //        production `-a4`, SSSubsystemBindRecord lays its three members out one dword apart,
   //        so placing it in the record reproduces the original layout exactly.
   //          present clears it, the binder sets it to 1
   //          mass     from the stack argument = the Vehicle's mass member
   //          def      from findVehicleDefinition's result
   SSSubsystemBindRecord bind;

   // The installed component.  The binder clears it, then stores
   //        the third argument.  It then reads the component's compFlat18.
   const Damage::Component *component;

   // First reciprocal: 1.0f / component->compFlat18, guarded by `component->compFlat18 > 0.0f`.
   //        The binder stores it.  NOT written when the guard fails -- the original code leaves the
   //        previous value, it does not substitute one.
   float invMaxHits;

   // Second reciprocal: 100.0f / typeEntry->defBC when defBC > 0.0f (the pool float is 100.0), else the literal 1e8f
   //        (0x4cbebc20).  The fallback is a store, not a skip.
   float invDefBC;

   // Third reciprocal: 100.0f / typeEntry's fourth float when that is > 0.0f (the same 100.0), else 1e8f.
   //        That float is a fourth float of the registry entry and SSSubsystemTypeEntry does not
   //        declare it, so this file reads it by offset in the .cpp and says so there.
   float invRollScale;

   // Cleared by the constructor and again by armEffectUnlessSuppressed alongside engageDelayElapsed.  NO reader
   //        in the image was found, so the name records only that it is reset when the cloak is armed.
   UInt8  clearedOnArm;
   // non-zero: armEffectUnlessSuppressed does nothing.  Nothing in the image writes it after the constructor.
   UInt8  armSuppressed;
   float effectDeadline;   // cleared. maybeTriggerRandomEffect compares the manager time against it as a float while clearedOnArm is set, then clears that byte and re-arms the effect

   // The constructor of this record (ssVehicleClass.cpp).
   SSVehicleCloakRecord();

   // The cloak entry binder, reached from applyLoadoutSlotByCode's cloak arm.
   void bindCloak( Int32 key, Damage::Component *entry );
   float effectDrainRate( Reactor *sinkSlot );
   void bindSubsystemDefinition( float totalMass,
                                const VehicleDefinition *def );
   void maybeTriggerRandomEffect( Vehicle *vehicle, float managerTime );
   void setEffectCallbackRegistered( UInt8 on, Reactor *sink );
   bool markSubsystemDueAfterHalfSecond( float now );
   void armEffectUnlessSuppressed( float now );
   bool isDisabled() const { return component == 0 || component->queued != 0; }   // the unbound-or-queued test unpackVehicleState makes, as Sensor::isDisabled
};

#endif
