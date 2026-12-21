#ifndef _SSVEHICLESTATS_H_
#define _SSVEHICLESTATS_H_

#include <ssLoadout.h>
#include <ssWeaponArray.h>

// SSSubsystemRateRecord, SSSubsystemBindRecord and SSVehicleDefRates -- the three types the tail of
// getVehicleDefinition names.
#include <ssSubsystemEnable.h>

//
// The vehicle's aggregate stats -- where the static and runtime halves finally meet.
//
// ssLoadout.cpp models the component slots.  ssWeaponArray.cpp models the weapon mounts.  Until now
// the two have been unconnected, because the thing that joins them is a single original function and
// it is misnamed: getVehicleDefinition fetches no definition.  It recomputes three
// running totals on the vehicle, drawing on both halves:
//
//    vehicle's totalMass     += ssLoadoutSumScaled( loadout, chassisScale )
//                     += sumPartMass( weaponArray )
//
//    vehicle's totalCombatValue  += ssLoadoutSumFlat( loadout )
//                     += sumPartCombatValue( weaponArray )
//
//    vehicle's techLevel        = max( definition's limit, ssLoadoutMaxAgg( loadout ) )
//
// The two floats accumulate.  The original code adds to the member (totalMass, totalCombatValue) and stores it back -- it ADDS to
// whatever is already there.  It does not assign.  So the caller is responsible for zeroing them
// before a full recompute, and a transcription that assigns instead will look correct on the first
// call and diverge on every one after it.  That asymmetry with the max -- which IS a compare-and-
// store -- is the detail most likely to be smoothed over.
//
// The weapon array may be absent.  The original code tests the vehicle's weapon array for null and skips both
// weapon-array terms if it is.  A vehicle with no weapons still gets its loadout totals.
//
// Read from a live vehicle, the three totals had the expected types and plausible values; the first landed
// just under a whole number (57.9999924), which fits repeated float adds rather than one assignment.

//---------------------------------------------------------------------------------------------
// updateVehicleStatValue, transcribed.  The admission rule the server applies to a
// loadout before it will spawn it -- handleUpdateTickEvent's spawn case calls this and destroys the
// vehicle when it answers false, so this decides which loadouts may enter a match.
//
// The original signature.  The callee pops the three caps and takes the receiver in a register: the vehicle is the receiver and the three caps
// arrive on the stack.  The spawn's call site pushes them in this order, so the LAST pushed is the
// first argument:
//
//     third stack argument   (float)(int) of the tech-level global   TECH level cap
//     second stack argument  the mass-cap global                     MASS cap
//     first stack argument   the combat-value-cap global             combat value cap
//
// The tech-level cap is an integer in memory converted to float here; the other
// two are already floats.  That asymmetry is reproduced rather than smoothed over.
//
// FOUR tests, in the order the original code applies them:
//
//     1.  cap 0x6cacd4 != 0  ->  requires  cap >= vehicle techLevel
//     2.  Always            ->  requires  vehicle mass <= definition maxMass
//     3.  cap 0x6cacdc != 0  ->  requires  cap >= vehicle mass
//     4.  cap 0x6cacd8 != 0  ->  requires  cap >= vehicle combatValue
//
// TEST 2 IS unconditional, and that is the whole point of reading this function rather than
// guessing at it.  Both the "cap is zero" branch (a short forward jump) and
// the "cap test passed" branch (to 0x479d67, 7 bytes past 0x479d60) land on the SAME
// address.  It is not an alternative to test 1; it is what follows it either way.  A per-chassis

// The rounding the original code applies to BOTH sides of all four comparisons:
//
//     ( x + 0.05f ) * 10.0f ; truncated by _ftol ; converted back ; times (long double) 0.1
//
// i.e. round to one decimal place, with _ftol's truncation toward zero doing the rounding once the
// 0.05 has been added.  The constants are at ds:0x479ea0 (0.05f), ds:0x479ea4 (10.0f) and the TBYTE
// at ds:0x479ea8, whose ten bytes are cd cc cc cc cc cc cc cc fb 3f -- the long double 0.1.
//
// Why it is not cosmetic.  A vehicle massing 58.04 and a cap of 58.0 both round to 58.0 and the

#endif
