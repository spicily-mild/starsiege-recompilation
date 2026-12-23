#ifndef _SSANIMRATE_H_
#define _SSANIMRATE_H_
class Herc;

//
// ssAnimRate -- the two animation-sequence hubs on the Herc.
//
//    UpdateRateScaledSeq4A  1065 bytes, drives the herc's 8/pi turn-rate member, continues into the next body
//    UpdateRateScaledSeq4B  1239 bytes, drives the herc's 4/pi turn-rate member, continues into the next body
//
// Both are __fastcall( this = the Herc ) and dispatch on mode 1, 2, 3 over
// the herc's animation mode word. They differ in the entry test of mode 1 (state 5 on |yawRate| >
// the definition's limit for A, state 4 on <= for B), the matching restart guard, and the rate mode 2
// assigns. The float compares are written so the fall-through arm carries the ordered comparison
// (the branches are taken on NaN); do not negate one. The sign tests on the yaw rate differ at zero:
// `>= 0.0f` at three sites, `> 0.0f` at the tail.
//
// A register is an outgoing argument: it forms the sequence index handed to the sequence setter
// (-1 means leave it alone). The definition's limit is on the definition record the herc holds, not the
// vehicle's own member. A dead comparison is not reproduced.
//
#include <types.h>
#include <ssAngles.h>

// ssLtApplyAnimSequenceChange; its second argument is a flag.
#include <ssLocoTerrain.h>


// The herc members these routines read are typed: see SSHercObject (movementMode, nextMovementMode, modeInverseRate, transitionAnimRate,
// targetSpeed, prevYawVelocity, snapshotThrottle, threadTimeScale, animationThread), Vehicle (desiredSpeed, forwardSpeed, yawVelocity,
// subsystemRates.steeringRate) and HercDefinition (minSpeed, maxSpeed, minYawVelocity, steeringRateBase, steeringRateSlope, animAngle).

// 0x2b8cbccc; a squared-magnitude threshold (1e-6).

// 0x3fdf66f3: 100 degrees per second in radians, the clamp
// on the derived rate. `1.74533f` is 0x3fdf66f9, a different number.
#define SS_AR_RATE_CLAMP     SS_DEGREES( 100.0 )


// The continuations, declared in herc.h:
// Herc::refreshAnimSequence( this = the Herc ), restarts the thread's sequence.
// Herc::selectMovementAnimSequence, the 8/pi continuation.
// Herc::updateAnimChannelCommon, the 4/pi continuation.
// Herc::advanceAnimationAndResetRoot( this = the Herc, a sequence index, -1 = unchanged ).

// The hubs, declared in herc.h: Herc::updateRateScaledSeq4A, Herc::updateRateScaledSeq4B
// "Seq4A" and "Seq4B" are ssSequenceTimings.h's OffScaledSeq4A and OffScaledSeq4B.

#endif // _SSANIMRATE_H_
