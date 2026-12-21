#ifndef _SSMOUNTGROUP_H_
#define _SSMOUNTGROUP_H_
class Vehicle;
class WeaponArray;
class Turret;

//
// ssMountGroup.h -- the weapon-mount group walk (see ssMountReady.h for the weapon-array layout):
//
//    Next mount in the same group, Turret   -> Turret::nextMountInSameGroup
//    Next mount in the same group, Vehicle  -> Vehicle::nextMountInSameGroup
//    All mounts idle                        -> Turret::allMountsIdle
//    Mount group id by ordinal              -> Vehicle::mountGroupIdByOrdinal
//
// The Turret and Vehicle walks differ in their loop bound: a Turret bounds its loop on the count of
// a second object while the fetch is checked against the weapon array's own count, so the two can
// disagree and the overshoot yields NULL; on a Vehicle both are the same dword, so the guard never
// fires. The guard is still written on both, as in the original.
//
// The group id is the Int32 member of the Weapon; the definition's idle byte is the one tested (not
// the fires byte next to it); the Weapon's pointer member is tested only for NULL.
//

#include <ssMountReady.h>

namespace SSMountGroupLayout
{
   enum
   {
      // The sentinel both group walks return: -1.
      SsMountGroupNone = -1
   };
}

// All four are __fastcall members with a bare `ret`, declared as free functions taking the receiver first.

// Returns the slot index of the next mount in the same group as slot `n`, scanning
// forward from n+1 and then wrapping to [0, n). The wrap excludes n itself (the second loop's bound is
// the argument), so a group of one returns -1 rather than n. Two callers, both in
// evaluatePartAiContribution.

// The Vehicle twin: the forward loop is bounded by the weapon array's own count.
// Two callers, both in gatherPartStateForComponent.

// True when every present mount has its definition's idle byte set and its own pointer NULL; a
// mount whose idle byte is clear makes it return false. One caller, teardownVehicleMounts.

// Returns the group id of the `ordinal`-th non-null mount, or -1: the ordinal
// counts only non-null slots (the increment is inside the non-null arm, the other increment at
// outside it). One caller, gameConsoleCallback, script-facing.

#endif
