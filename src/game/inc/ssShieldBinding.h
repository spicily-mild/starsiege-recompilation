//
//   newShield   case 0x53: e = appendEntry(atol argv[1]) (operator new of one entry,
//               flagged as a shield entry); id stored; type = 8;
//               chargeLimit  = atof argv[2]
//               chargeRate   = atof argv[3]
//               decay time   = atof argv[4]
//               constant     = atof argv[5]
//               then registerOrReplaceEntry -- the SAME object is the component
//               registry entry, so Info1/Info2 fill its common fields.
//   newReactor  case 0x50: findOrCreateTableEntry; type = 0x10; Output = atof argv[2];
//               Battery = atof argv[3]; Meltdown = (float)atol argv[4] when
//               argc == 5, else 250.0f.
//
//   The bind: applyLoadoutSlotByCode(veh, typeBit, key, component) from
//   setLoadoutSlotItem, component = createShapeRuntimeNode(...) -- the slot's damage
//   Entry (maximum, current, flag).
//     bit 8    bindComponentToGlobalType on the Vehicle's shield record: the entry, component and rate cleared; scan
//              the shield registry on the entry's key == key, NO break; entry = it,
//              component = the component, rate = 1/component's maximum when > 0; then a byte = 0 and,
//              when a callback list is set, removeCallbackEntry(list, &the record's own callback).
//     bit 0x10 bindEntryAndPrecomputeRate: entry, component and rate cleared; scan
//              the second registry, NO break; entry = it, component = the component,
//              rate = 1/component's maximum when > 0.
//
// One pointer convention, the original one:
//   * The Vehicle's shield record holds original-layout pointers: the entry whose columns
//     are the script columns, and a view whose maximum/current/flag are the damage entry's
//     fields.  Readers: ssShieldAbsorb.cpp, SSShieldRecord::getSubsystemRateIfPresent.
//   * The Vehicle's Reactor likewise since 2026-10-06: `type` is the row base
//     (ReactorDefinition, columns), `component` the damage entry's base.  Readers:
//     ssSubsystemState.cpp, ssDeathPredicate.cpp's Meltdown read, ssPartDestruction.cpp's
//     destroyed-byte read.  (Until then the block held a pointer into the entry /
//     &entry->maxHits, which the two raw-offset readers misread.)
#ifndef _SSSHIELDBINDING_H_
#define _SSSHIELDBINDING_H_
#include <ssDamageDecl.h>
class Vehicle;

#include <types.h>


extern unsigned long gSsSbNullOps;

// The two registries (DatPlugin's newShield / newReactor arms find-or-create a row and write it).
class ShieldDefinition;
ShieldDefinition *shieldFindOrCreate( Int32 key );   // the reactor's is findOrCreateReactorTypeRow (ssSubsystemState.h)
class ShieldModulatorDefinition;
class ShieldAmplifierDefinition;
ShieldModulatorDefinition *findOrCreateModulatorTypeRow( Int32 key );   // ssVehicleParts.cpp (the shield unit)
ShieldAmplifierDefinition *findOrCreateAmplifierTypeRow( Int32 key );


// Rebuild-only, no production caller (the original bind is setLoadoutSlotItem -> applyLoadoutSlotByCode, run by
// resizeNodeArrayForShape from loadShape; kept for the datPluginComponents/shieldBinding suites).  codes = the loadout slot codes in slot order; entries = the herc's damage table
// as the builder attached it (key-0x45 entries appended in code order for codes with hit points).
// Binds the shield and reactor, installs the rate provider, and -- when runSpawnTail -- replays

#endif
