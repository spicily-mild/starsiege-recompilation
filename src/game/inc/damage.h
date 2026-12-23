#ifndef _SSDAMAGECTOR_H_
#define _SSDAMAGECTOR_H_

#include <types.h>
#include <ssDamage.h>
#include <tVector.h>
// forward declarations

//
// ssDamageCtor -- the Damage constructor, and the types the builder uses.
//
// Damage::Damage is the base constructor (112 bytes, no branch, loop or stack read): it stores the vtable,
// constructs five Vectors (the shape-node pair vector, the region vector, the entry vector and the two queues),
// each with block size 5, then sets the dirty flag to 1, the object-state run length to 0, a byte flag to 1,
// two bytes to 0 and a dword to 0.
//
// The Vehicle's Damage is a derived object: the derived constructor is inlined into its owner and
// overwrites the vtable after the call.  These are the only two callers of Damage::Damage and the only
// writers of the ESDamage table.  The two vtables agree at their inherited slots.
//
// The Vector layout: the two Vector constructors are byte-identical bodies (25 bytes; the element size lives
// in the resize routine: 8-byte elements in the first and 4-byte elements in the second): flags 0, array 0, count 0,
// capacity 0 (in elements), block size 5.  A live herc's markers read 0x00010005 (blockSize 5, flags 1: grown
// at least once), capacities are ceil(n/5)*5 (count 1 -> 5, 12 -> 15, 24 -> 25).
//
// Which vector is which:
//   pair vector, 8-byte elements: appendShapeNodePair writes TWO dwords per element;
//          resolveEntryCrossReferences reads `pairs[ entry->pairIndex ]`.  Its live count 1 agrees with
//          loadHercShape calling appendShapeNodePair once.
//   region vector: element size not verified (a live herc holds count 12 / capacity 15).
//   entry vector, 4-byte elements: pointers to entries (~Damage walks it).
//   first queue, 4-byte elements: enqueueNodeAndRecurseChildren appends to it.
//   second queue, 4-byte elements: appendEntryUnlessFiltered appends to it.
//
// Scalars: the dirty flag is set to 1 by appendShapeNodePair and cleared by resolveEntryCrossReferences when
// its second pass completes; the object-state run length (packObjectState, unpackObjectState;
// computeWeaponSpreadFalloff and appendEntryUnlessFiltered increment it when an entry's flag byte goes from
// clear to set) starts at 0.  Two bytes, a byte set to 1 and a dword have unknown roles; the dword puts a
// lower bound of 0xb4 on the base object (0xc0 derived).  One more byte is not written by the constructor;
// computeWeaponSpreadFalloff and appendEntryUnlessFiltered set it to 1, and it is left indeterminate here.
//
// The compiler emits the vptr store (Damage is polymorphic), before the member vectors are
// constructed. The resize siblings are not reproduced; ssAppendNodePair
// (ssShapeNodes.h) is a non-resizing form that returns -1 instead.
//

//---------------------------------------------------------------------------------------------
// SSDamageVector (the original Vector header, 16 bytes) lives in ssDamage.h.

//---------------------------------------------------------------------------------------------
// Damage (ssDamageDecl.h) is declared next to the Damage::Component it holds; ESDamage, the class the vehicle embeds
// (Vehicle::esDamageRecord), and the definition rows its builder walks are declared here. SSEntryTable
// (ssDamageEntries.h) is the logical view of the same object.

// The rows of Vector<ComponentDefinition> (a VehicleDefinition member, 20 bytes) and Vector<ConfigurationDefinition>
// (12 bytes). newComponent and newConfiguration fill them; the damage builder
// (ESDamage::buildShapeNodeAndSequenceLists, below) walks them. Defined here and not with
// VehicleDefinition (ssVehicleDefClasses.h includes this header): every unit that sees ESDamage names the two
// Vectors through the builder's pointer parameters, and the first of them in link order that does not also see
// VehicleDefinition emits them (ssTurbineBoostSubsystem.cpp). Damage itself
// (ssDamageDecl.h, which every subsystem query series includes) must not name them: ssCpuPreferences.cpp and the
// other series units would emit them too, and the original's have no such instances in their data.
struct ComponentDefinition
{
   Int32 typeCode;      // findTableEntryByName(argv[2]) -- the TYPE
   Int32 nameCode;      // findTableEntryByName(argv[1]) -- the NAME, the key
   Int32 parentCode;
   Int32 stringTag;     // atol(argv[5]); zero prints the "no id tag" line
   float hitPoints;       // (float) atof(argv[4])
};

struct ConfigurationDefinition
{
   Int32 containeeCode;
   Int32 containerCode;
   float value;         // (float) atof(argv[3])
};

// The original ESDamage, 0xc0 bytes (RTTI: derives Damage at +0). The vehicle embeds it.
class ESDamage : public Damage
{
public:
   Int32          armoredCount;   // zeroed, then counts entries whose armor is non-null
   Int32          appliedState;        // the derived ctors write -1 (Vehicle, Turret)
   Int32          packCounter;        // the derived ctors write 0

   ESDamage() { appliedState = -1; packCounter = 0; }   // base ctor call, vptr, then inline

   // The ESDamage table: overrides of the first three slots, then three new slots.
   // The next three slots are inherited. The compiler stores this table's vptr after the base ctor.
   virtual void refresh();
   virtual void applyNodeMaterialOverride( Damage::Component *entry );
   virtual void destroyEntry( Damage::Component *entry );
   virtual void setEntryDelay( Damage::Component *entry, UInt8 value );
   virtual void drawOrForwardShapeNode( Damage::Component *entry, UInt8 healthByte, UInt8 materialSelector );
   virtual void applyChangedTwoBitStates( UInt32 newState );

   // Non-virtual: reads regionVec.size() * 2 bits off the stream, then applies them
   // through a virtual.  The Damage embedded in the Vehicle is the receiver, the stream the argument.
   void __fastcall unpackVariableWidthIndex( BitStream *bs );

   // Builds the entries and their configuration records from the definition's rows (each caller passes
   // &definition->components and &definition->configurations).
   void  buildShapeNodeAndSequenceLists( bool server, bool local,
                                         const Vector<ComponentDefinition> *components,
                                         const Vector<ConfigurationDefinition> *configurations );

   // Non-virtual: the damageDetail console command's per-vehicle walk. The receiver is the Vehicle's Damage;
   // the arguments are the console (never read) and the world's manager (for the tag strings).
   void buildPartContainsDescription( class CMDConsole *console, class SimManager *manager );

   // Non-virtual: two bits per region (regionVec), region 0 highest.
   UInt32 packRegionDamageStates() const;

   // Non-virtual, called by nothing in the image: whether every entry is destroyed.
   bool allEntriesDestroyed() const;

   // ssVehiclePack.cpp: nothing refers to either: the dead 8-bit health codec.
   void packHealthBytes( class SSEntryByteArray *out );
   Int32 *unpackHealthBytes( const class SSEntryByteArray *in );
   void packObjectState( BitStream *bs );
   void unpackObjectState( BitStream *bs );
   void packMountDrainTotal( BitStream *bs ) const;
};


// is the first virtual slot. It
// resolves every entry's two cross-references and then clears the dirty bit,
// unconditionally, even on an empty entry vector.


//---------------------------------------------------------------------------------------------
// Damage::Damage() returns `this`.

// ESDamage as a member: the Vehicle embeds one and the Turret one. Both constructors
// run its constructor inline: Damage::Damage, the ESDamage vtable store, then two fields set to -1 and
// 0. It declares no destructor; its owners destroy it through Damage::~Damage.


//---------------------------------------------------------------------------------------------
// The writers of the region vector. Exactly one routine appends to it, linkShapeNodeIntoTree, and it has three callers:
// buildShapeNodeAndSequenceLists (the definition's components, from loadHercShape),
// createShapeRuntimeNode (loadout items, kind 0x45, which never reaches the region vector)
// and createWeaponMountNode (a weapon: kind 0x36, or 0x44 when the item's flag byte is set).  An entry reaches the region
// vector iff its kind is below 0x37; every entry reaches the entry vector.
//
// The 0x50-byte entry, as the three allocators build it and the builder fills it:
//     kind (component row's TYPE code)   code (the row's NAME code)
//     0   link key (the row's PARENT code)   -1 (parent index)
//     tag (row)   max = cur = the row's value   destroyed latch
//     0   pair index (-1)   node (-1)   material index (-1)
//     cursor 0   weight 0 (+= configuration values)   armour record 0
//     Vector of 12-byte link records, block 5
// The 12-byte record: { containee entry, cur, max },
// max = row value x containee max, cur = max. Containee kind 0x40 (Armor) -> the container's armour record;
// any other containee -> appended to the container's links.
enum
{
   SS_DAMAGE_ATTACHED_KIND        = 0x37,
   SS_DAMAGE_ARMOR_KIND           = 0x40
};

// findTableEntryByName: stricmp over the 56 { code, name } pairs
// -1 on a miss. The codes newComponent / newConfiguration store.
Int32 damageFindComponentCode( const char *name );
const char *damageComponentName( Int32 code );

// Damage::appendShapeNodePair grows the pair vector by one 8-byte pair { first, second } and sets dirty.
// Damage::linkShapeNode is linkShapeNodeIntoTree. Both are declared in ssDamageDecl.h.

// buildShapeNodeAndSequenceLists (a Damage member, see ssDamageDecl.h): the damage, a server flag and
// a local flag (the state flag's bit 0); the stack arguments are pushed left to right (-pr): components,
// then configurations, so the components are read from the higher stack slot.  Returns with `ret 8`.

// The other two appenders of the entry vector, which make the live table's 16 + 8 + 4 (loadout entries
// after the definition's, weapons last).
//
// createShapeRuntimeNode: the damage, the code and the kind in registers, then the stack in push order:
// tag, hit points (dword copies), the code of the entry that receives a link record { entry, hp, hp } (< 0 = none),
// and the last stack argument.
// `ret 0x10`; returns the entry. Its one caller is setLoadoutSlotItem (kind 0x45,
// code slot + 0x46). Borland pushes the stack arguments left to right, so the declaration order is
// the reverse of the push order: tag is the first stack argument, displayText the last.
// Damage::createShapeRuntimeNode (ssDamageDecl.h) declares it.

class WeaponArray;
class Weapon;

// createWeaponMountNode( WeaponArray, mount index, Weapon ).
// Its two callers are applyWeaponLoadout and putMountedItem.
// The body reads the array's damage, the mount slot's hard-point row and the
// weapon/type fields itself; none of those values are caller arguments.

// The physical Damage state transitions are ESDamage's
// virtual slots declared above.

#endif
