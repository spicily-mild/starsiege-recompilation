#ifndef _SSVEHICLETICK_H_
#define _SSVEHICLETICK_H_
#include <ssDamageDecl.h>

#include <sim.h>
#include <simBase.h>
#include <ml.h>

class Vehicle;                 // inc/ssVehicleClass.h
class Herc;                     // inc/ssHercObject.h
class WeaponArray;             // inc/weaponArray.h
class Weapon;                  // inc/weaponArray.h
class CMDConsole;                       // inc/console.h
class SSShieldRecord;                  // inc/ssVehicleClass.h
class ESDamage;                 // inc/ssDamageCtor.h

class SSWeaponTypeDefinition;           // inc/ssDatPlugin.h

//
// The vehicle tick cluster:
//
//    UpdateArtilleryState           a 25-case sub-dispatcher on the event's subtype
//                (reached from Vehicle::processEvent's 0x401 arm); returns true on 23 cases, false for
//                subtype 1 and every subtype above 0x18
//    UpdateWeaponChargeAndMounts    reached from the 0x420 arm; only subtypes 3
//                and 4 do anything, the rest return false
//    AdvanceAimingObjectTick        the 30 Hz tick body, called by
//                ssTickAt30Hz_i003 and selectEpsilonAndCompare_i003, neither of which reads a return
//    SetFacingFromVector2D
//    ReapplyOwnTransform_49e8
//
// The signatures are the ones ssHercEvents.h already declares.  Each function's float
// pool follows its `ret`.
//

// Original object members this cluster reads (each is a typed member of the class the tree declares):
//
// The vehicle (Vehicle): a flag byte whose bits 0|1 make advanceAimingObjectTick return at once;
// SimObject::manager; SimObject::type (this cluster rewrites 0x10000/0x20000/0x40000 and reads
// 0x200000 and 0x2000000); SimNetObject::netFlags (bit 1 selects client-side behaviour four times);
// destructionState, the "already destroyed" marker (case 0 writes 2 into it); the embedded Damage
// object (one of its members is cleared to 0 immediately before its slot-8 call); a byte that blocks
// the aim solution and the single-player script arm; the owner client id, compared against 0x800;
// weaponArray; the script id string callVehicleScript is handed; a script-name slot (char **) inside
// the script block; a second early-out byte for the tick; a TMat3F; commandFlags (&= ~0x10000 and
// &= ~0x80 here); vehicleStateFlags (bit 0 = locally simulated, bit 4 blocks the aim solution, and
// 0x800 is ORed in as a DWORD); trackedTarget (its id is what the scripts report) and a pending
// destroyed-target id, cleared after it is reported; the cached object of manager id 8, or 0; two
// timers (getElapsed / reset); a shared area passed by reference as context to several subsystem
// binders; fields cleared by event 0x401 subtypes 13 and 10; trackedUpdatePending, which picks
// updateTrackedHeading over interpolateGhostVelocity; the float handed to every per-tick subsystem
// callee (three callees take it where a delta belongs; not independently established).
//
// The WeaponArray: the mount count bounds all three loops; the mounts sit in a block with a stride of
// 312 bytes; each mount holds the item pointer, a byte gating the empty-slot search and the
// construction, and a byte per index for the part type id.
// A Weapon (the mount item): the type record; the counter charge and decay move; its ceiling, the
// value the step is scaled from; a byte in the type record which, when clear, makes the mount skipped.
// The event: both sub-dispatchers switch on the subtype word, not the type; the next field is the
// float payload.
// The subsystem record setFacingFromVector2D writes: a float, radians, normalised into [0, 2pi); and
// a byte set to 1 unconditionally and before the length test.


#include <ssVehicleTickEvent.h>

// (The constants of these functions live in the code segment pools; none is emitted as data.)



// Hooks this cluster needs and does not own. ssEventSetMaskBits / ssEventOperatorNew /
// ssEventSetTransformChecked / ssEventIsManagerOne are inc/ssHercEvents.h's, ssFastInvSqrtApprox
// is inc/ssAreaDamage.h's and callVehicleScript is inc/ssSpawnHooks.h's; the names are reused so
// there is one hook and one eventual definition.
// The setter is SimMovement::setPosition (inc/simMovement.h).
const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );

// -- engine calls
SSWeaponTypeDefinition *findGlobalTypeById( Int32 typeId );
// the part-destruction walk: it takes a pointer and returns a bool (false when its guard flag is
// already set). Both call sites below pass a literal 0.
// Borland's mangling omits the return type, so a declaration that disagrees on it still links.
#define ssTickBigVehicleWalk( v, z )  ( (v) )->areaRunPartDestructionWalk( (void *) (z) )
bool  isSubsystemUsable( void *ctx, float delta );
                                                               //   argument is the WeaponArray;
                                                               //   this is the second call site
                                                               //   and it agrees


// The RTTI cast is __DynamicCast, five __cdecl arguments; two distinct casts here.

// a global byte.  When it is non-zero advanceAimingObjectTick takes a three-way
// early exit and the whole 30 Hz body is skipped. What sets it is not known. Defined in the .cpp
// because no other file in the tree names it.
extern UInt8 gSSSuspended;

#endif  // _SSVEHICLETICK_H_
