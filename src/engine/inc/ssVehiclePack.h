//
// ssVehiclePack.h -- the herc ghost writer: Vehicle::packUpdate,
// Herc::packUpdate and the leaf packers they call, the mirror of ssVehicleGhost.cpp's
// reader (Vehicle::unpackUpdate, Herc::unpackUpdate).  Bodies in
// ssVehiclePack.cpp; Herc::packUpdate (herc.h) is the whole body, with
// the GhostManager; the client id is gm->getOwner()->getId(), the original's chain of two member loads.
//
#ifndef _SSVEHICLEPACK_H_
#define _SSVEHICLEPACK_H_

#include <types.h>
#include <simNetObject.h>

// Original destruction vector wire widths and independently observed scales.
#define SS_DESTRUCTION_IMPULSE_WIRE_BITS       10
#define SS_DESTRUCTION_POINT_WIRE_BITS          8
#define SS_DESTRUCTION_IMPULSE_ENCODE_SCALE   0.1f
#define SS_DESTRUCTION_IMPULSE_DECODE_SCALE  10.0f
#define SS_DESTRUCTION_POINT_ENCODE_SCALE    10.0f
#define SS_DESTRUCTION_POINT_DECODE_SCALE     0.1f
// forward declarations (TF2b)
namespace Net { class GhostManager; }
class ESDamage;
class Herc;
class SSShieldRecord;
class Vehicle;
class WeaponArray;

class BitStream;

// Vehicle::packUpdate (formerly the free ssVehiclePackCore), declared in ssVehicleClass.h.

// Herc::packUpdate (declared in herc.h): it chains Vehicle::packUpdate first, as the original body does.

// detectPositionChange is SSPositionRecord::detectChange (inc/ssVehicleClass.h): quantise
// pos into the record; `changed` when any of the three raw values moved, `needFull` when x or y left
// its 0x3000 band (the 22-bit form).
class SSPositionRecord;               // inc/ssVehicleClass.h

// packPosition.


// Vehicle::buildScopeAndCameraInfo and
// updateScopeRangeExtents; the pass counter stamped on the vehicle.
// (There is no free ssVehicleBuildScope.)
extern Int32 gSsScopeFrame;

#endif
