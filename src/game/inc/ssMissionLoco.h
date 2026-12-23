#ifndef _SSMISSIONLOCO_H_
#define _SSMISSIONLOCO_H_

class SSAiTaskOwner;
class Vehicle;

class Herc;

#include <sim.h>
#include <ml.h>

//
// ssMissionLoco -- the mission-status and locomotion cluster.
//
//    MaybeUpdateLocomotionAnimation_49dc  631 B  one vehicle's locomotion for a tick:
//                terrain placement, a movement-mode dispatch and a state replication (it touches no
//                animation; a near-identical twin exists)
//    GetMountedItemCenter                 623 B
//    UpdateViewShake                      552 B  draws a new random shake target,
//                low-passes the current offset towards it and moves vehicle[0x4e0] by the difference
//
// The spellings are the ones the callers already use: ssTickMaybeUpdateLocomotionAnimation and
// ssTickUpdateViewShake (inc/ssVehicleTick.h), Vehicle::getMountedItemCenter (inc/ssDeathPredicate.h).
// The float pools after the functions are all read: 0.0f, 0.5f, and six
// floats (1e-12f, 2^-32, -0.2f, 0.6f, 0.3f, 0.7f).
//

// Original object fields this cluster reads:
//
//    SimObject::type: bit 0x200 is tested on the AI target's copy --
//            the bit ssAreaDetach.cpp reads as "this object carries a team mask".
//    SimNetObject::netFlags; bit 1 (IsGhost) selects the client arm.
//    vehicleDefinition; its minYawVelocity is the dead-band limit, a later field
//            the readiness guard.
//    scopeFrameStamp, the scope-pass stamp compared against.
//    taskController (SSAiTaskOwner): stateBlock.state == 7 at the head and again on the way
//            back from the cheap placement; targetBlock.target is read for its type bits and stamp.
//    throttleCommand / steerCommand, zeroed by the original chained store
//            `[0x9b4] = [0x500] = [0xcd8] = [0x4f4] = [0x4f0] = 0.0f`.
//    yawVelocity, zeroed inside the dead band by an integer store.
//    trackedUpdatePending: chooses which of the two client-side updates runs.
//    movementMode: scales the 24-byte dispatch record .
//    The address handed to the helper as its second argument (the contactNormal member).
//    lastTickCheapPlaced: byte latch, "the last tick used the cheap placement".
//    (collision entity; its shape member is a shape instance), the shape-instance pointer (TS::ShapeInstance *) and
//    (shape holder; its instance member is the shape instance) are read by getMountedItemCenter.


// client only: its caller (ssVehicleTick.cpp) gates the call on ( vehicle[0x4c] & 2 ).

// Its caller gates the call on ( vehicle[0x210] == 0 && vehicle[0x430] == 0 ).

// The fourth parameter is read as a byte and
// selects object space over world space.


// Callees, declared and defined elsewhere (the TU does not link on its own).

// -- already spelled elsewhere; same name, no new alias ---------------------------------------
                                                              //   ssVehicleTick.h:236,
                                                              //   ssPartDestruction.h:261, ...
                                                              //   ssAreaDetach.h:601
// Both of the next two are inc/ssVehicleTick.h:305 and :306.
                                                              //   inc/ssDeathPredicate.h:328
                                                              //   m_mul( Point3F, TMat3F, Point3F*)
                                                              //   cdecl: pushed right to left
// -- no other spelling in the tree ------------------------------------------------------------
// It returns UInt32 (ssSpawnState.h's spelling); the call discards it.
// Declared here rather than including that header, which drags in a cluster.
// Herc::replicateSpawnStateAndMark, declared in herc.h.
                                                              //   Defined at
                                                              //   ssSpawnState.cpp:357

// The movement-mode dispatch table: 24-byte records indexed by vehicle[0xc54]
// (address computed as base + 24*n; the loaded dword is called). The first slot is called on the server
// side and the fourth on the client side. Not modelled as an array: it holds original function pointers.

// -- the original globals, declared extern and defined elsewhere (one original byte must not become
//    two C++ objects) -----------------------------------------------------------------------
extern UInt8 ssMissionStartFlag;
extern UInt8 gSSEditEventState;

// the scope pass counter: defined in ssVehicleScope.cpp (also declared in ssVehiclePack.h).
extern Int32 gSsScopeFrame;

#endif // _SSMISSIONLOCO_H_
