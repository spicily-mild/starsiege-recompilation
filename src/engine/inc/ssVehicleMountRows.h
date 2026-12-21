// ssVehicleMountRows.h -- the mount point and hard point rows of a vehicle definition (the VehicleDefinition's two vectors;
// ssVehicleDefClasses.h) and the vehicle's slot element that points at one.  Apart from VehicleDefinition so
// that the Vehicle (its Vector<MountPoint>) and the turret definition (its Vector<HardPointDefinition>,
// datPlugin.h) need not see the definition class, whose four by-value Vectors complete Vector<ComponentDefinition>
// and Vector<ConfigurationDefinition> in every includer.
#ifndef _SSVEHICLEMOUNTROWS_H_
#define _SSVEHICLEMOUNTROWS_H_

#include <types.h>

// THE 16-byte row of Vector<MountPointDefinition> (VehicleDefinition::mountPointDefinitions; the array pointer is its fourth dword).
// newMountPoint memsets 0x10 bytes and fills all four fields; the readers address
// the row through the definition's array: setHercBase and the ghost create arm
// read only the vector's count, and setLoadoutSlotItem reads two of its members off
// the row a vehicle slot record points at (resizeNodeArrayForShape stores &array[ i ]).
struct MountPointDefinition
{
   Int32  key;                    // _atol(arg1), the find-or-create key
   Int32  sizeClass;                // arg2's first letter: S/s 0, M/m 1, L/l 2, anything else 3
   Int32  nameCode;               // findTableEntryByName(arg3) -- a CODE, not an interned id
   UInt32 allowedComponentTypes;                // cleared, then OR of findMountableTypeByName(arg4..)
};

// The 8-byte element of the vehicle's slot vector (array): the mount point row the slot sits on
// (resizeNodeArrayForShape stores &mountPoints[ i ]) and the component code installed in it, 0 when empty.
class MountPoint
{
public:
   const MountPointDefinition *desc;   // &definition.mountPoints[ i ]
   Int32                         code;   // the installed component code, 0 when empty (setLoadoutSlotItem / clearLoadoutSlot)
   Int32 describeSingleMountedType() const;
};

// The vehicle's slot vector header (count, array), with the Vector<T>::operator[] the original readers inline (no bounds check).
// THE 92-byte row of Vector<HardPointDefinition> (VehicleDefinition::hardPoints).  newHardPoint
// and newHardPointExt memset 0x5c bytes and share the key lookup; hardPointDamage
// writes `damage` of the current row and hardPointSpecial `special`.  Hard point id n is the
// n-th weapon's mount (buildWeaponSlotsFromInventory walks the array with this 92-byte stride).
struct HardPointDefinition
{
   Int32  key;                    // _atol(arg1), the find-or-create key
   Int32  sizeClass;                // arg2's first letter: S/s 0, M/m 1, L/l 2, else 3
   Int32  restAngleKind;            // arg3 selects SSMount::getMountRestAngles' orientation case
   Int32  mountCode;              // findTableEntryByName(arg4) -- a CODE (stored)
   float  damage;                 // newHardPoint stores -1.0f; hardPointDamage overwrites
   char   nodeName[ 32 ];  // copied to SSMount::nodeName by resolveMountNodeName
   float  positionOffset[ 3 ];      // args 5, 6, 7; added to the mount transform
   float  minimumAimAngles[ 3 ];    // { radians( arg8 ), 0, radians( arg10 ) }
   float  maximumAimAngles[ 3 ];    // { radians( arg9 ), 0, radians( arg11 ) }
   Int32  special;
};

#endif
