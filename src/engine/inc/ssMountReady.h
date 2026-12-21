#ifndef _SSMOUNTREADY_H_
#define _SSMOUNTREADY_H_
class Vehicle;
class WeaponArray;
class Turret;

#include <sim.h>

//
// ssMountReady.h -- the weapon-mount ready predicate and its three original wrappers (bodies in
// ssMountReady.cpp):
//
//    WeaponArray::anyMountReady        126 B; returns a bool and reads no ammunition
//    Turret::updateMountReadyFlags    172 B; writes a float ready flag per mount, no angle
//    Vehicle::updateMountReadyFlags    189 B; clears nothing
//
// A mount is ready when `(now - weapon->lastFire) >= definition->refireInterval`; `now` is the manager's current time (getCurrentTime())
// of the simulation. The mount records are 312 bytes apart, the elements of the WeaponArray's `mounts` vector, whose size
// counts them. A Vehicle's WeaponArray is its weaponArray member; a Turret's
// is its own weaponArray member.
//

// sole caller (updateVehicleComponentsAndAi). The Vehicle keeps a pointer (mountRecords)
// to 56-byte records whose netWeaponLock is the float.

#endif
