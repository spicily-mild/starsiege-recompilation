#ifndef _SSLOADOUT_H_
#define _SSLOADOUT_H_

//
// The Starsiege vehicle loadout model.
//
// Deliberately free of the vehicle instance. The original functions are methods on a ~0xb18-byte
// vehicle object that does not exist in this tree yet, and waiting for it would leave the rules
// unexercised. Wiring these to a real instance later is a matter of passing its fields in.
//

#include <tVector.h>

struct SSSlotDesc                  // fixed by the chassis; the write path never modifies it
{
   UInt32 typeMask;                // accepted component types
   Int32  maxSize;                 // largest size code accepted
   Int32  tagParam;                // passed to describeLoadoutItemTag
};

enum LoadoutSlot                   // the depot's slot index (GuiCompList::m_slotIndex): 0..7 components, 8..13 weapon mounts, 14 the skin page
{
   SlotSpecial1 = 0, SlotSpecial2, SlotSpecial3, SlotSpecial4, SlotSpecial5, SlotSpecial6, SlotSpecial7, SlotSpecial8,   // IDVCZ_VEH_BTN_SPECIAL_n
   SlotMount1 = 8, SlotMount2, SlotMount3, SlotMount4, SlotMount5, SlotMount6,                                           // IDVCZ_VEH_BTN_MOUNT_n
   SlotSkinPage = 14
};

enum TechBase { TechCybrid = 1, TechHuman = 2, TechAdvanced = 4, TechCommon = 7 };   // SSComponent::techMask, classMask
enum MountSize { MountSmall = 0, MountMedium = 1, MountLarge = 2, MountXLarge = 3 };  // sizeClass / sizeCode

enum ComponentTypeBit             // MountableDefinition::typeBit; a slot's allowedComponentTypes ORs them
{
   CompTypeArmor = 0x1,
   CompTypeEngine = 0x4,
   CompTypeShield = 0x8,
   CompTypeReactor = 0x10,
   CompTypeComputer = 0x20,
   CompTypeCloak = 0x40,
   CompTypeEcm = 0x80,
   CompTypeThermal = 0x100,
   CompTypeSensor = 0x200,
   CompTypeLaserTargeting = 0x800,
   CompTypeNanoRepair = 0x1000,
   CompTypeShieldModulator = 0x2000,
   CompTypeBattery = 0x4000,
   CompTypeCapacitor = 0x8000,
   CompTypeTurboBoost = 0x10000,
   CompTypeFieldStabilizer = 0x20000,
   CompTypeTurboBoostAlt = 0x40000,
   CompTypeShieldAmplifier = 0x80000,
   CompTypeShieldCapacitor = 0x100000,
   CompTypeLifeSupport = 0x200000,
   CompTypeElectroHull = 0x800000,
   CompTypeAmmoPack = 0x1000000
};


// The registry entry'S common head, at its original offsets. Every component record (armour 0x160, computer
// 0xcc, sensor 0x118, shield / reactor 0xc4, engine 0xc0, ...) starts with these columns, which the shared
// Info1 / Info2 arms fill; the loadout walks (getVehicleDefinition's three walks)
// and the other registry readers address them by these offsets. Until W2D the members were packed (maxAgg at
// flatSum, ...) With comments claiming the original offsets, so a walk reading three fixed columns
// of the pointer the registry handed it read the wrong columns (the live herc's tech level came out as
// a float's bits, its mass as the chassis alone). The registry now hands out the real records' own addresses.
class BitStream;
class SimManager;
struct SSComponent
{
#if STARSIEGE_VERSION >= 1004
   // The same row as MountableDefinition (ssSubsystemState.h), which 1.004 makes polymorphic: its
   // virtual table and the byte the constructor clears come first, and every column moves 8.
   virtual void pack( UInt32, BitStream * )   {}
   virtual void unpack( UInt32, BitStream * ) {}
   UInt8  defined;
#endif
   Int32  key;                    // what findRegistryEntryByKey matches on
   UInt32 typeBit;                 // ANDed with the slot's typeMask
   Int32  sizeCode;                // must be <= the slot's maxSize
   float  hitPoints;                  // Info2's Damage column (the entry's hit points)
   Int32  maxAgg;                  // MAX-aggregated across the loadout
   UInt32 techMask;              // the tech word allowComponent reads
   float  flatSum;                 // summed flat
   float  scaledSum;               // summed, scaled when scaleFlag is set
   Int32  optionalInfo;                 // Info1's last column
   UInt8  scaleFlag;               // selects whether scaledSum is multiplied
   char   smallIconA[ 32 ];          // the depot icon file names loadPlaceholderSlotBitmaps reads: small
   char   smallIconB[ 32 ];          // small, second
   char   largeIconA[ 32 ];          // large
   char   largeIconB[ 32 ];          // large, second
   Int32  firstLabelTag;                   // a tag-dictionary id (the cell's first label)
   Int32  secondLabelTag;                   // the tag allowComponent reads
   bool   allowed;               // the permission byte allowComponent writes
};


SSComponent *findRegistryEntryByKey( Int32 key );   // the original scan of the registry
// Production code reads the registry through findRegistryEntryByKey.

#endif
