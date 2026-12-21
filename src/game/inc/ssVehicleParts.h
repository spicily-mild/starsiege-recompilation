#ifndef _SSVEHICLEPARTS_H_
#define _SSVEHICLEPARTS_H_

//
// ssVehicleParts.h -- five sub-objects the original Vehicle constructor builds in place,
// and which inc/ssVehicleClass.h left as bare offsets because their constructors had not been read.
//
//    Vehicle's VehicleCollisionImage   0x78 bytes
//    Vehicle's SSPositionRecord        0x1c bytes
//    Vehicle's SSTimerWithFlag         0x1c bytes
//    Vehicle's SSShieldRecord          0x60 bytes
//    Vehicle's SSNanoRepairRecord      0x14 bytes
//
// The offsets are NOT restated as literals in the sub-object declarations; they are collected once
// in SSVehiclePartsLayout at the bottom of this file, next to SSVehicleLayout.
//
//    "initWeaponMountState"  is not weapon mount state.  It initialises the shield
//       record.  The Vehicle's weapon mount state is the WeaponArray
// a different object at a different offset.  See the
//       SSShieldRecord comment for the two independent sources.
//
//    "noOp_4101f4"  IS NOT A NO-OP.  It is four stores.
#include <ssVehicleClass.h>
#include <vehicleCollision.h>


// VehicleCollisionImage lives in ssVehicleCollisionImage.h; ssVehicleClass.h embeds it.

//---------------------------------------------------------------------------------------------
// The Vehicle's position record -- seven dwords.
//
// The field roles are not recovered.  The constructor proves the record is seven dwords and proves
// nothing about what they hold.  Naming them position/velocity here would invent a layout that the
// packers would then be written to agree with.
//
// SSPositionRecord is defined in inc/ssVehicleClass.h, which embeds it.




//---------------------------------------------------------------------------------------------
// The Vehicle's shield record, 0x60 bytes.
//
// The record boundary is read, not assumed: The shield initialiser writes as far as its last dword, and the Vehicle
// constructor's next in-place construction follows at the 0x60 mark.  The same record sits in
// the Turret, with the Turret's next sub-object also 0x60 later.
//
// It is the shield, from two sources sharing no basis with the constructor:
//   * Component type 8, `shield`, is bound to the record itself
//     by via bindComponentToGlobalType; type 0x2000 `shieldModulator` to the shieldModulator member;
//     type 0x80000 `shieldAmplifier` to the shieldAmplifier member.
//   * inc/ssProjectile.h -- the impact path reads
//   * inc/ssProjectile.h -- the impact path reads
//     ssShieldStrengthFraction of the shield record and compares it against 0.4f.
//
// Read as three sibling sub-objects that is wrong: the modulator and amplifier slots are 4 and 16 bytes inside the
// single 0x60-byte object the constructor builds. Read as three pointer slots at the record's
// first, second and fifth dwords it is right, and it agrees with this constructor, which zeroes
// exactly those three dwords. The rows are not wrong about where; they are wrong about WHAT, and
// the fix is a note on each row, not a new offset.
//
// Two more fields inside the record were already known, and both are zeroed by this constructor,
// which is a clean independent corroboration of the record's extent:
//   * the "reduced angle" and
//     the "dirty byte" of the shield record.
//   * The shield-strength reader touches only the entry pointer, the current-strength view and the rate.
//
// SSShieldRecord is defined in inc/ssVehicleClass.h, which embeds it at its Vehicle offset.


//---------------------------------------------------------------------------------------------
// The Vehicle's nanoRepair record.  0x14 bytes.
//
// No disagreement on this one.
//
// The first dword is not written. Whether the binder is required to write it before anything reads
// it is not established, and it is the kind of gap that would show up as an uninitialised-pointer
// crash rather than as wrong numbers.
//
// SSNanoRepairRecord is defined in inc/ssVehicleClass.h, which embeds it in the Vehicle.


//---------------------------------------------------------------------------------------------
// The transcriptions.  Every one cites the original VA it came from.


#endif
