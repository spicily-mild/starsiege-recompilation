
#ifndef _SSWEAPONARRAY_H_
#define _SSWEAPONARRAY_H_


// The mount record is 312 bytes and its interior is not modelled, so the stride is carried explicitly
// (the lea/shl/sub multiply in both walkers, `add $0x138` in maxMountedItemRange).




// isWeaponReadyToFire is not a pure predicate: on success it deducts ammo, resets the energy
// accumulator and sets the next fire time.
//
// One trigger pull: the exact compare against 0.0f decides now-versus-scheduled per shot.

// A weapon group: member[] is a membership flag per mount (not a list of mount indices) and
// `selected` is a mount index.  skipCooldown is the group's firing mode: 0 ripples the group
// (readyTime = now + sum / (n * n)), 1 fires it as one (readyTime = now).
struct SSWeaponGroup
{
   bool  member[12];               // does mount i belong to this group
   Int32 selected;                 // the selected mount index, -1 when the group is empty
   enum FiringMode { FireRipple = 0, FireSalvo = 1, FireSingle = 2 };   // group 3 alone is FireSingle
   Int32 skipCooldown;             // the firing mode, a FiringMode
   float readyTime;                // the group is idle until `now` reaches this
   Int32 count;                    // the bound the selection wraps against
   void  setMountCount( Int32 mounts );
   Int32 countOccupiedSlots() const;
};

#define SS_WEAPON_GROUP_SLOTS   12

// selectNextOccupiedSlot steps forward from the currently selected mount, wrapping modulo count,
// until a member turns up; it commits and returns it.  With no members (or a count <= 0) the
// selection is stored as -1 and -1 is returned.

// There are four group records; group 3 is a scratch group the selection machinery never visits,
// so selectFirstAvailableWeapon searches only the first three.
#define SS_WEAPON_GROUP_RECORDS 4

// selectFirstAvailableWeapon picks the first usable weapon and makes it current. Scans mounts in index order; for
// the first one holding a weapon, finds the lowest-numbered group containing that mount, makes it
// the current group, selects the mount and normalises. If nothing is found it still normalises the
// current group's selection. Returns the selected mount index, which may be -1.

// Cycles to the next weapon worth firing, within the current group. It advances first
// (selectNextOccupiedSlot, then getWeaponGroupSelected), then: tier 1, the first member mount
// (from the current selection, wrapping) whose weapon is ready sooner than the group's own readyTime
// wins at once; tier 2, otherwise the earliest readiness time wins, seeded from a 1e21 sentinel.

// updateWeaponGroupCooldown recomputes the group's readyTime as sum / (n*n), not the plain average: a group of N
// weapons ripples N times faster than one. With skipCooldown set readyTime = now; with no members
// readyTime = 0.




class BitStream;



#define SS_TYPE_LIST_MAX  12

// The 13 bytes setRecordAndFlag / packMountTypeList move with a three-dword copy and a byte: a
// struct assignment, the count byte first.
struct SSMountTypeList
{
   UInt8 bytes[ 1 + SS_TYPE_LIST_MAX ];
};


// Called as the member WeaponArray::setTypeList (inc/weaponArray.h).



//---------------------------------------------------------------------------------------------
// Weapon group action codes and the $hudPref:: names. The original bodies are
// WeaponArray::handleWeaponGroupAction( void*, ... ) and Vehicle::loadHudPrefs, both defined in ssWeaponArray.cpp.


#define SS_HUDPREF_RANGE_MIN      0.01f
#define SS_HUDPREF_RANGE_MAX      1.0f
#define SS_HUDPREF_RANGE_DEFAULT  1.0f

#define SS_HUDPREF_SENSOR_ACTIVE  "$hudPref::sensorActive"
#define SS_HUDPREF_SENSOR_RANGE   "$hudPref::sensorRange"
#define SS_HUDPREF_GROUP_SELECTED "$hudPref::weaponGroup%dSelected"
#define SS_HUDPREF_GROUP_MODE     "$hudPref::weaponGroup%dMode"
#define SS_HUDPREF_GROUP_WEAPON   "$hudPref::weaponGroup%dWeapon%d"
#define SS_HUDPREF_CURRENT_GROUP  "$hudPref::weaponGroup"


#endif
