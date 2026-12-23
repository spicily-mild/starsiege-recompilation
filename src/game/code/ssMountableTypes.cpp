//
// ssMountableTypes.cpp -- the mountable-type module of the original: the mountable-type table
// and the functions that read it, the component entry registry with its two accessors
// (findRegistryEntryByKey, registerOrReplaceEntry), and the unit's static initialiser.  Data
// the table, its row count, the pool.
//
#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them
#include <simAction.h>
#include <simBase.h>
#include <ssLoadout.h>
#include <ssTeamRelation.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleDefClasses.h>
#include <console.h>
#include <ssTags.h>
#include <simTagDictionary.h>
#include <string.h>

#define SS_SINGLE_MOUNT_TYPE_SCAN_BITS 31

//---------------------------------------------------------------------------------------------
// THE mountable-TYPE table, (23 rows of 16 bytes), its row count, and describeLoadoutItemTag
// over them.  Rows: { type bit, name, name tag, description tag }.
//---------------------------------------------------------------------------------------------
SSMountableType gSsMountableTypes[ SS_MOUNTABLE_TYPE_COUNT ] =
{
   { 0x00000010, "reactor",         IDSTR_TITLE_REACTOR, IDSTR_V_REACTOR }, { 0x00000200, "sensors",         IDSTR_TITLE_SENSORS, IDSTR_V_SENSORS },
   { 0x00000008, "shield",          IDSTR_TITLE_SHIELD, IDSTR_V_SHIELDS }, { 0x00000004, "engine",          IDSTR_TITLE_ENGINE, IDSTR_V_ENGINE },
   { 0x00000001, "armor",           IDSTR_TITLE_ARMOR, IDSTR_V_ARMOR }, { 0x00000020, "computer",        IDSTR_TITLE_COMPUTER, IDSTR_V_COMPUTER },
   { 0x00000040, "cloak",           IDSTR_TITLE_CLOAK, IDSTR_V_CLOAK }, { 0x00000080, "ECM",             IDSTR_TITLE_ECM, IDSTR_V_ECM },
   { 0x00000100, "thermalDiffuser", IDSTR_TITLE_THERMAL_DIFFUSER, IDSTR_V_THERMALDIFFUSER }, { 0x00000800, "laserTargeting",  IDSTR_TITLE_LASER_TARGETING, IDSTR_V_LASERTARGETING },
   { 0x00001000, "nanoRepair",      IDSTR_TITLE_NANO_REPAIR, IDSTR_V_NANOREPAIR }, { 0x00002000, "shieldModulator", IDSTR_TITLE_SHIELD_MODULATOR, IDSTR_V_SHIELDMODULATOR },
   { 0x00004000, "battery",         IDSTR_TITLE_EXTRA_BATTERY, IDSTR_V_EXTRABATTERY }, { 0x00008000, "capacitor",       IDSTR_TITLE_CAPACITOR, IDSTR_V_CAPACITOR },
   { 0x00010000, "turbineBoost",    IDSTR_TITLE_TURBINE_BOOST, IDSTR_V_TURBINEBOOST }, { 0x00020000, "fieldStabilizer", IDSTR_TITLE_FIELD_STABILIZER, IDSTR_V_FIELDSTABLILIZER },
   { 0x00040000, "rocketBooster",   IDSTR_TITLE_ROCKET_BOOSTER, IDSTR_V_ROCKETBOOSTER }, { 0x00080000, "shieldAmplifier", IDSTR_TITLE_SHIELD_AMPLIFIER, IDSTR_V_SHIELDAMPLIFIER },
   { 0x00100000, "shieldCapacitor", IDSTR_TITLE_SHIELD_CAPACITOR, IDSTR_V_SHIELDCAPACITOR }, { 0x00200000, "lifeSupport",     IDSTR_TITLE_LIFE_SUPPORT, IDSTR_V_LIFESUPPORT },
   { 0x00400000, "aGravGenerator",  IDSTR_TITLE_ANTI_GRAV_GENERATOR, IDSTR_V_ANTIGRAVGENERATOR }, { 0x00800000, "electroHull",     IDSTR_TITLE_ELECTROHULL, IDSTR_V_ELECTROHULL },
   { 0x01000000, "ammoPack",        IDSTR_TITLE_AMMOPACK, IDSTR_V_AMMOPACK },
};
Int32 gSsMountableTypeCount = SS_MOUNTABLE_TYPE_COUNT;
// Takes a type bit: the row's name, the dictionary's "unknown" line when no row has the bit.
//@ 0x0041a454
const char *findMountableTypeName( UInt32 typeBit )
{
   for( Int32 i = 0; i < gSsMountableTypeCount; i++ )
      if( typeBit == gSsMountableTypes[ i ].typeBit )
         return gSsMountableTypes[ i ].name;
   return SimTagDictionary::getString( IDSTR_UNKNOWN );
}

// findMountableTypeByName, __fastcall( the name in a register ): the type bit of the first row whose name matches
// (stricmp), else the "not found" line on the global console and 0.  No null test on the name.
//@WRITTEN 0x0041a47c findMountableTypeByName
UInt32 findMountableTypeByName( const char *name )
{
   for( Int32 i = 0; i < gSsMountableTypeCount; i++ )
      if( stricmp( gSsMountableTypes[ i ].name, name ) == 0 )
         return gSsMountableTypes[ i ].typeBit;
   Console->printf( "Mountable type %s not found", name );
   return 0;
}



//@WRITTEN 0x0041a4c8 describeLoadoutItemTag
const char *describeLoadoutItemTag( UInt32 typeBit )
{
   for( Int32 i = 0; i < gSsMountableTypeCount; i++ )
      if( typeBit == gSsMountableTypes[ i ].typeBit )
         return SimTagDictionary::getString( gSsMountableTypes[ i ].nameTag );
   return SimTagDictionary::getString( IDSTR_UNKNOWN );
}


//----------------------------------------------------------------------------
// Component definition commands -- and the shared-handler structure of this registry.
//
// The finding that made this cheap: the vehicle registry's 117 command names do NOT map to 117
// handlers.  Many ids dispatch to the SAME address, so one implementation serves several command
// names.  Two handlers alone carry 222 of the remaining failures:
//
//   Ids 71, 74, 77, 81, 84, 92, 98    111 failures
//                armorInfo1  cloakInfo1  engineInfo1  mountInfo1
//                reactorInfo1  sensorInfo1  shieldInfo1
//
//   Ids 72, 75, 78, 82, 85, 93, 99    111 failures
//                armorInfo2  cloakInfo2  engineInfo2  mountInfo2
//                reactorInfo2  sensorInfo2  shieldInfo2
//
// So there is one generic component record with two setter commands, and the seven component kinds
// share it entirely -- an armor and a sensor are the same structure with different values.  The
// handler cannot tell which name invoked it, which is itself evidence: nothing kind-specific can
// happen inside.
//
// The turret commands are a separate group on the same pattern as herc*: newTurret parks a turret
// and the other two fill it in.

// The component entry registry.  Its static initialiser closes this module; the hostility table that
// follows it in the image belongs to the next one (ssTeamRelation.cpp).
VectorPtr<SSComponent *> g_ssComponentEntries;

// findRegistryEntryByKey -- original, 52 bytes (key in a register): the first registry entry whose key matches, else null.
//@WRITTEN 0x0041a4f8 findRegistryEntryByKey
SSComponent *findRegistryEntryByKey( Int32 key )
{
   for( Int32 i = 0; i < g_ssComponentEntries.size(); i++ )
      if( key == g_ssComponentEntries[ i ]->key )
         return g_ssComponentEntries[ i ];
   return 0;
}

// registerOrReplaceEntry -- original, 120 bytes, __fastcall( key, entry, manager in registers ): scan the
// registry for the key; a hit whose type word equals the new entry's replaces the slot, a hit of another
// type leaves the registry untouched (the original scan ends there either way); no hit appends.  `entry` is the
// component entry the creator built with operator new (it is also the object in the creator's own type registry).
// DatPlugin's arms pass their SimManager (the plugin's manager) in a register; the original body only spills it, never reads it.
class SimManager;
// The bare `manager;` before the append is the studio's mention of an unused parameter (Tribes writes it away from
// a function's top too: aiObj.cpp:1405, playerUpdate.cpp:545); it is one counted use, which is what homes the
// parameter (maintainer's ruling, 2026-12-09).
//@WRITTEN 0x0041a52c registerOrReplaceEntry
void registerOrReplaceEntry( Int32 key, SSComponent *entry, SimManager *manager )
{
   for (Int32 i = 0; i < g_ssComponentEntries.size(); i++)           // count re-read
   {
      SSComponent *e = g_ssComponentEntries[i];
      if (key != e->key)
         continue;
      if (entry->typeBit == e->typeBit)
      {
         g_ssComponentEntries[i] = entry;
      }
      return;
   }
   manager;
   g_ssComponentEntries.push_back(entry);
}

//---------------------------------------------------------------------------------------------
// countSetMountBits -> MountPoint::describeSingleMountedType.  92 code + 0 pool = 92 real bytes.
// See the header for the extent, the name correction, and why the table is a parameter.
//
// The mask is re-read through both indirections on every iteration of both loops.
// It is
// spelled as a re-read here for that reason.  Nothing in the body can change it, so the value is
// the same either way; the shape is kept because a hoisted load is a different function from one
// that can see the slot re-seated under it.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041a5a4 MountPoint::describeSingleMountedType
Int32 MountPoint::describeSingleMountedType() const
{
   // The this itself is not null-tested: original dereferences it and tests
   // the descriptor. Table and count use their recovered global owners.
   if( !desc )
      return 0;

   // Count the set bits of the descriptor's allowed component mask.
   //
   // BITS 0..30 ONLY.  The comparison never tests bit 31.  Not an
   // off-by-one to fix: a component at 0x80000000 would count 0 here and the function would
   // return 0.  Nothing in the original table reaches that bit.
   Int32 matchingBitCount = 0;

   Int32 i;
   for( i = 0; i < SS_SINGLE_MOUNT_TYPE_SCAN_BITS; i++ )
   {
      if( ( desc->allowedComponentTypes & ( (UInt32) 1 << i ) ) != 0 )
         matchingBitCount++;
   }

   // a decrement-and-branch -- the mask must name exactly ONE component.
   if( matchingBitCount != 1 )
      return 0;

   // No early exit: the scan runs to the end and the LAST matching
   // row wins.  The opposite of ssDescribeLoadoutItemTag above, deliberately.
   Int32 descriptionTag = 0;
   for( i = 0; i < gSsMountableTypeCount; i++ )
   {
      if( desc->allowedComponentTypes == gSsMountableTypes[i].typeBit )
         descriptionTag = gSsMountableTypes[i].descTag;
   }

   return descriptionTag;
}

