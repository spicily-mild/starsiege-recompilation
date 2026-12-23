#ifndef _SSLOADOUTSLOT_H_
#define _SSLOADOUTSLOT_H_
class Vehicle;

#include <tVector.h>

//
// applyLoadoutSlot.h -- the mountable-type table and the component installer's helpers.
//
// applyLoadoutSlotByCode, takes no slot: its selector is the mountable type bit, one of
// the 23 in the table (a compiler binary search of ~22 arms).  Every arm and every
// unrecognised code ends with a call that recomputes the three stat
// accumulators (total mass, combat value, tech level); skipping it leaves stale caps that the
// waiting room rejects.  Five arms are plain pointer stores, four; ammoPack
// writes the restriction level, which getLoadoutRestrictionLevel reads back.  aGravGenerator binds
// nothing and only triggers the recompute.
//

// Vehicle::countLiveEntriesInTable( Vehicle * ) in ssTriggerCommand.cpp, counts the slots
// (count at vehicle[0x718], 8-byte records at vehicle[0x724]) whose code is non-zero and whose
// damage-table ratio is above 0.0f.  The damage table is keyed by slot index plus 0x46.  Whether
// "ratio > 0" means alive or damaged is not recovered, so the name stays neutral.
#define SS_SLOT_NODE_CODE_BASE   0x46      // slot index + this = the damage table's key

// The mountable-type table, 23 rows of 16 bytes, with its count.  The tag ids
// are assignment order in the tag dictionary and are not portable, so the table is a parameter and
// nothing here compares a tag against a constant.
struct SSMountableType
{
   UInt32      typeBit;
   const char *name;
   Int32       nameTag;
   Int32       descTag;
};

// describeLoadoutItemTag, scans the table and returns nameTag (the original function then
// resolves it to a string with tagToString), or a fallback tag when the bit is absent.
// This scan returns on the first match.
//
// countSetMountBits, is a second scan over the same table: it rejects a mask that does
// not name exactly one component and returns that row's descTag (a plain Int32, never dereferenced).
// The bit loop stops at a compare against 0x1f, so bit 31 is never tested; the scan runs to the end, so on a
// duplicate typeBit the last row wins.  It returns 0 for both "not exactly one" and "no row".
class MountPoint;
#define SS_MOUNTABLE_TYPE_COUNT 23
extern SSMountableType gSsMountableTypes[ SS_MOUNTABLE_TYPE_COUNT ];
extern Int32 gSsMountableTypeCount;
UInt32 findMountableTypeByName( const char *name );    // the type bit of a mountable type name; prints and answers 0 on a miss

// The binders.  Each pair of original addresses is one body emitted twice against a different global
// registry, so the registry is a parameter:
//     ECM and thermalDiffuser: ssBindEntryPair
//     shieldModulator and shieldAmplifier:
//                                                     ssBindEntryAndPrecomputeRate
// All are __fastcall, bare `ret`, void; the first register is a sub-record pointer, the second the type key, the third the
// installed component.  Each registry global is a Vector<T *>: count at G, array at G + 0x0c.

// The armour registry, filled by newArmor (via
// the find-or-create); records are 0x160 bytes, key.  gSsArmorRegistry itself is a
// VectorPtr<ArmorDefinition *> declared where it is read (ssLoadoutSlot.cpp, PlayerManager.cpp).
extern "C" void       *armorFindOrCreate( Int32 key );
extern "C" const void *ssArmorRecordByKey( Int32 key );                 // lookup only, no create

// The four arm binders, each called per component with (record, typeKey, component):
//     armor             bare ret
//     computer          bare ret
//     turbineBoost, rocketBooster   `ret 0x4`, fourth argument the subsystem
//     capacitor, shieldCapacitor   state block that is
//                                                               only handed to Reactor::addCallbackEntry
// Records: computer has its rate (1/entry[0x18], left at zero when entry[0x18] <= 0.01f),
// Def, then entry.  Capacitor has a raw dword copy of a def field first, then Def, entry and the rate, which it compares against
// the entry's current level but divides by the entry's maximum; its else arm stores 1.0f.  Turbine has a copy of another def
// field, the active byte (never written by the binder), Def, entry and rate.  The armour flag test is
// a strict greater-than, so a NaN coefficient clears it.  A shared layout would write the rate over the
// seed, so the records are kept apart.

// The five allocating find-or-create functions are one body over five registries (140 bytes each).
// The registry is a Vector<void*>.
// The body never writes the new object's key (the scan matches on it), appends the result
// even when the allocation returned null, takes the capacity check after the increment (resize gets
// the already-incremented count), and writes two bytes: the first = 0 and the second = 1.
// Convention: __fastcall, bare `ret`, entry and type key in registers.

// The turbine, capacitor and ECM variants take the key alone and name their registry (the row
// type's global), as in the original.
extern "C" void *boosterFindOrCreate  ( Int32 key );
extern "C" void *capacitorFindOrCreate( Int32 key );
extern "C" void *ecmFindOrCreate      ( Int32 key );

#endif
