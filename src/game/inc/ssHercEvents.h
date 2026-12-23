#ifndef _SSHERCEVENTS_H_
#define _SSHERCEVENTS_H_

//
// The Herc and Vehicle event / query dispatchers and their helpers:
//
//   A1  Herc::processEvent
//   A2  dispatchByMovementState_i003
//   A3  tickAt30Hz_i003
//   A4  syncRegistrationWithId
//   A5  warpMovementToEventTransform
//   B1  updateSubsystemEnableState
//   B2  Vehicle::processEvent
//   B3  Vehicle::processQuery
//   B4  triggerAreaEffect
//
// B1, B4 and A5 end in float pools after the `ret` (listed below). Two jump tables sit inside
// function bodies: A1 (11 entries, event types 0x401..0x40b) and B2
// (25 entries, 0x453..0x46b).
//
// Every field is addressed at the original offset. A 13-dword copy is a TMat3F (52 bytes: flags,
// nine floats, a Point3F p after them), so the position read is `tracked->transform.p`.
//
// Events dispatch on the type word and queries on the first word. The event head is { vtable, type,
// flags } with the payload from the fifth dword up; the same bytes are ints in one event class and
// floats in another, so the .cpp reads by offset through sI/sF/sB.
#include <types.h>
// forward declarations (TF2b)
struct SSVehicleQueryBlock;
// forward declarations (TF2b)
class SSHEWarpMovementToEventTransformEv;
class Herc;
class SSShieldRecord;
class Vehicle;
class SSVehicleTickEvent;
class SimContainer;
struct SimEvent;
class SimMovement;
class SimObject;
struct SimQuery;
namespace SimGui { class HudManager; class TSControl; }

class RMat3F;
class TMat3F;
class Point3F;

enum
{
   // Herc::processEvent's own 11-entry table.  Six of the eleven are the default arm.
   SS_EV_MOVEMENT_STATE      = 0x401,   // -> A2
   SS_EV_FORWARD_IF_NOT_DESTROYED        = 0x403,   // -> B2, but only when the vehicle is not destroyed
   SS_EV_WARP_TRANSFORM      = 0x405,   // -> A5
   SS_EV_TICK                = 0x40a,   // -> A3 + B1 + A4
   SS_EV_CONTROL_AXIS        = 0x40b,   // -> Vehicle::handleVehicleControlAxisEvent, ssOnAddInit.cpp

   // The comparison tree above 0x414, Herc::processEvent.
   SS_EV_HUD_ATTACH          = 0x414,
   SS_EV_HUD_DETACH          = 0x415,
   SS_EV_AREA_DAMAGE         = 0x433,
   SS_EV_WEAPON_ARRAY_MOUNT  = 0x44a,   // -> the WeaponArrayMountEvent arm
   SS_EV_AREA_EFFECT         = 0x44b,   // -> B4

};

enum
{
   // Vehicle::processEvent's own cases (B2).
   SS_EV_ARTILLERY           = 0x401,
   SS_EV_POP_ACTION_MAP      = 0x402,
   SS_EV_SET_CONTROL_OBJECT  = 0x403,
   SS_EV_IN_GAME_COMMAND     = 0x40b,
   SS_EV_ENTER_VEHICLE       = 0x414,
   SS_EV_WEAPON_CHARGE       = 0x420,
   SS_EV_SET_TRANSFORM       = 0x446,
   SS_EV_DAMAGE_CHANGED      = 0x451,
   SS_EV_TRIGGER_VOLUME      = 0x452,
   // ... plus the 25-entry table covering 0x453..0x46b; see the .cpp.
   SS_EV_TASK_COMMAND        = 0x454,
   SS_EV_DETACH_AND_DELETE   = 0x455,
   SS_EV_OBJECT_CHATTER      = 0x464,
   SS_EV_RUN_TRIGGER         = 0x469
};

// Query type codes of Vehicle::processQuery (B3): the eight cases the shared dispatcher handles.
enum
{
   SS_Q_TAKE_LATCHED_FLAG      = 0x496    // -> read-and-clear of the vehicle's latched flag
};

// Constants, by the function that uses them:
//   imm 0x3d088889   = 1/30 exactly     A3, pushed as a raw dword, no pool
//   imm 0x3e800000   = 0.25f            A5, the two startTimedTransition calls
//   1e-12f           B1, IsZero(det)
//   1.0f             B1, the numerator of 1/det
//   0.0f             B1, the level floor
//   1e-5f            B1, the dt floor
//   0.15f            B1, the low-level threshold
//   0.1f             B4, the speed-squared gate
//   0.0f             B4
//   2.0f             B4
//   1.2f             B4, the impulse scale
//   1.25f            B4, applyAreaEffect's fourth argument scale
//   2.0f             A5, the search-box half extent scale
//   10.0f            A5, the per-retry Z step
//   0.0f             A5
//   1.0f             A5
//   gSaveGameLoaded  A1, gates the tenth HUD element (id 0x10: campaign-only)

// The call is SimMovement::setPosition (inc/simMovement.h).

// A1.  Herc::processEvent. The return value is not uniform: three arms return a
// constant, four inherit their callee's return, and the 0x405 arm inherits A5's (always false).

// A2.  Both arms receive the event in a register; the false arm returns whatever
// updateArtilleryState returns and writes no AL of its own.

// A3.  One hard-coded 1/30. Three byte-identical copies exist
// differing only in the advance* they call, so the shared body is
// a helper and the callee is a parameter.


// A5.  Always returns false.

// B1 is SSShieldRecord::updateEnableState (inc/ssVehicleClass.h): the record in the first register,
// the vehicle's TMat3F in the second, the delta time on the stack (the callee pops it).

// B3. Its default case is SimObject::processQuery and its return is
// inherited.

// B4.  Returns true on every path, including the vehicle's early-out.


#endif
