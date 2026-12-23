#ifndef _SSPARTDESTRUCTION_H_
#define _SSPARTDESTRUCTION_H_

#include <sim.h>
#include <ml.h>
#include <ssTags.h>
// forward declarations (TF2b)
class Vehicle;
struct SimDamageEvent;

//
// ssPartDestruction, the part-destruction walk (Vehicle::areaRunPartDestructionWalk).
//
// The death chain: applyAreaDamageAndImpulse -> this -> pullOff -> the vehicle's blast member -> packUpdate
// -> unpackUpdate -> explode. It has seven callers; six pass ev == NULL (computeDropPlacement,
// updateArtilleryState twice, updateWeaponChargeAndMounts, computeDropPlacementTimed, and
// unpackUpdate, which tests the result). Only applyAreaDamageAndImpulse passes the SimDamageEvent,
// so everything gated on `ev` is damage attribution: who to blame, who to tell, which chatter line.
//
// The second parameter is a SimDamageEvent: damageType, projectileId (tested == -1),
// origin, team.
//

// Flag bits the walk sets on the vehicle's replicated state word (vehicleStateFlags).
#define SS_PD_STATE_SHIELD_LOW  0x100UL   // Vehicle::vehicleStateFlags, set by the walk when the shield charge falls under SS_PD_SHIELD_LOW
#define SS_PD_STATE_SHIELD_OUT  0x200UL   // the same word, set when the shield charge is exactly zero

// The switch is a subtracting compare chain, not a jump table:
//     key <  0x33          the part arm
//     key in [0x38,0x40)   the weapon arm (key - 0x38 is the mount index)
//     key == 0x43          the pilot arm
//     anything else        no arm (keys 0x33..0x37 and 0x40..0x42 reach none)
// The damage key (Damage::Component::code) of every part. Keys 0x33..0x37 have no part.
enum
{
   SSDamageKeyHead = 0x00,
   SSDamageKeyPelvis = 0x01,
   SSDamageKeyLeftPod = 0x02,
   SSDamageKeyRightPod = 0x03,
   SSDamageKeyLeftThigh = 0x04,
   SSDamageKeyRightThigh = 0x05,
   SSDamageKeyLeftLeg = 0x06,
   SSDamageKeyRightLeg = 0x07,
   SSDamageKeyLeftCalf = 0x08,
   SSDamageKeyRightCalf = 0x09,
   SSDamageKeyLeftFoot = 0x0a,
   SSDamageKeyRightFoot = 0x0b,
   SSDamageKeyTopPod = 0x0c,
   SSDamageKeyTankHead = 0x0d,
   SSDamageKeyBody = 0x0e,
   SSDamageKeyLeftTread = 0x0f,
   SSDamageKeyLeftTreadB = 0x10,
   SSDamageKeyRightTread = 0x11,
   SSDamageKeyRightTreadB = 0x12,
   SSDamageKeyRearTread = 0x13,
   SSDamageKeyTread = 0x14,
   SSDamageKeyBumper = 0x15,
   SSDamageKeyCargoA = 0x16,
   SSDamageKeyCargoB = 0x17,
   SSDamageKeyTopPodA = 0x18,
   SSDamageKeyTopPodB = 0x19,
   SSDamageKeyLeftPodFront = 0x1a,
   SSDamageKeyRightPodFront = 0x1b,
   SSDamageKeyLeftPodRear = 0x1c,
   SSDamageKeyRightPodRear = 0x1d,
   SSDamageKeyLeftLegA = 0x1e,
   SSDamageKeyLeftLegB = 0x1f,
   SSDamageKeyLeftLegC = 0x20,
   SSDamageKeyRightLegA = 0x21,
   SSDamageKeyRightLegB = 0x22,
   SSDamageKeyRightLegC = 0x23,
   SSDamageKeyFlyerHead = 0x24,
   SSDamageKeyFlyerBody = 0x25,
   SSDamageKeyLeftWingA = 0x26,
   SSDamageKeyLeftWingB = 0x27,
   SSDamageKeyRightWingA = 0x28,
   SSDamageKeyRightWingB = 0x29,
   SSDamageKeyLeftFlyerPodA = 0x2a,
   SSDamageKeyLeftFlyerPodB = 0x2b,
   SSDamageKeyRightFlyerPodA = 0x2c,
   SSDamageKeyRightFlyerPodB = 0x2d,
   SSDamageKeyLeftFlyerFootA = 0x2e,
   SSDamageKeyLeftFlyerFootB = 0x2f,
   SSDamageKeyRightFlyerFootA = 0x30,
   SSDamageKeyRightFlyerFootB = 0x31,
   SSDamageKeyTail = 0x32,
   SSDamageKeyPartLimit      = 0x33,   // keys below this take the part arm
   SSDamageKeyWeaponMount0   = 0x38,   // 0x38..0x3f: weapon mount (key - 0x38)
   SSDamageKeyWeaponMount7   = 0x3f,
   SSDamageKeyPilot          = 0x43    // named "Pilot" by the original component table
};

#define SS_PD_KEY_WEAPON_FIRST SSDamageKeyWeaponMount0   // .. 0x3f inclusive, the eight weapon mounts
#define SS_PD_KEY_WEAPON_LAST  SSDamageKeyWeaponMount7
#define SS_PD_KEY_PILOT        SSDamageKeyPilot

// The four flyer pod keys in the part arm that additionally raise ghost mask bit 0x10.
#define SS_PD_PART_MASKED_A    SSDamageKeyLeftFlyerPodA
#define SS_PD_PART_MASKED_B    SSDamageKeyLeftFlyerPodB
#define SS_PD_PART_MASKED_C    SSDamageKeyRightFlyerPodA
#define SS_PD_PART_MASKED_D    SSDamageKeyRightFlyerPodB

// SimObject::type masks the walk tests (BitSet32 mask()).
#define SS_PD_VEHICLE_LIKE_TYPES   0x4200     // bits 9 and 14: a killer that is a vehicle (ssScoring.h SS_TARGET_TYPE_MASK)
#define SS_PD_SHAPE_NAMED_TYPES    0x801000   // StaticShape (0x1000) or turret (0x800000): a killer with a display name
#define SS_PD_ATTACKER_TYPES       0x208000

// Object ids the walk looks up through the manager (findObject).
#define SS_PD_PREVIEW_MANAGER_ID   0x28b      // the object ssPdDynamicCast resolves (SS_PROJ_PREVIEW_MGR_TAG, ssProjectile.h)

// Number of damage keys the per-damage code -> slot index covers (Damage::slotByCode is memset to 0xff over this many bytes).
#define SS_DAMAGE_CODE_SLOTS       0x52

// The original RTTI type records the walk's __DynamicCast names: SimObject (source) and SimGui::HudManager (target).

// The HUD group the walk refreshes after the cast.
#define SS_PD_HUD_GROUP_ID         0x0c

// The float pool after the function: 0.0, 0.25, 2.5, 3.0, 15.0.
#define SS_PD_ZERO             0.0f
#define SS_PD_SHIELD_LOW       0.25f   // below this the shield is "low"
#define SS_PD_PILOT_DELAY      2.5f    // the pilot key's event, now + 2.5 s
#define SS_PD_SUBSYSTEM_DELAY  3.0f    // both subsystem latches, now + 3.0 s
#define SS_PD_CHATTER_PERIOD   15.0f   // damage chatter no oftener than this


// These post nothing in a deathmatch: it bails when gSaveGameLoaded is 0.
#define SS_PD_MSG_HIT_HOSTILE  0x1a
#define SS_PD_MSG_HIT_UNKNOWN  0x22
#define SS_PD_MSG_KILLER       0x20
#define SS_PD_MSG_DIED         0x2c

#define SS_PD_EVSUB_PILOT      0x08
#define SS_PD_EVSUB_SUBSYSTEM  0x15

// The vehicle's destruction latch is read four times
// and the reads are not redundant: the first returns false at once when set, and the
// queue walk between them can set it, which is when the death block (scoring, the death script,
// the 0x286 event, the removal) runs. Reading it once into a local makes that block dead code.

// Returns "the destroyed-entry queue is not empty" (the vehicle's queue count != 0, read after
// the walk); the early guard returns false without reading it.


// What the walk calls. Declared with raw pointers where the tree's own versions take a model type.
// cdecl varargs, defined in ssSpawnHooks.cpp as callVehicleScript. `fn` is a char**:
// the two sites pass the addresses of two vehicle members
const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );

// The two team-hostility sites are ssTeamRelation.h's teamsHostile inlined.
bool  teamsHostile( UInt8 aMask, UInt8 bMask );

// The damage table; the tree's own versions take a model type (SSEntryTable), so a byte base
// cannot be cast to it.

// -- parts, mounts and shapes --
class SimDamageEvent;
                                                                           //   ssWeaponArray.cpp
                                                                           //   has it; that one
                                                                           //   takes a model
// is left as an adapter: ssWeaponArray.h's SSWeaponArray is a logical struct whose
// members are not at the original offsets, so casting vehicle->[0x318] to it
// would compile and read the wrong slots.
class WeaponArray;

// -- allocation and timing --

// -- chat, tags and the HUD --
                                       // ssTickPostTeamChat and Vehicle::postTeamAdjustedChatMessage name
                                       // the same address and have no body; this one is local.
class ActionCoordinator;
ActionCoordinator *findHudObject( SimManager *manager );
void  postTextEvent( SimManager *manager, Int32 typeTag, const char *displayName );
namespace SimGui { class HudManager; void refreshHudElementsInGroup( HudManager *hud, Int32 group ); }

// -- scoring and death --
                                       // membership test on object ids; called, not read.


// -- the C runtime and RTTI, both cdecl --

#endif  // _SSPARTDESTRUCTION_H_
