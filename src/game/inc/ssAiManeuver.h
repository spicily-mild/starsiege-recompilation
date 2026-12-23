#ifndef _SSAIMANEUVER_H_
#define _SSAIMANEUVER_H_

//---------------------------------------------------------------------------------------------
// ssAiManeuver.h -- the AI task / manoeuvre cluster. Every function is Borland __fastcall with the
// AI task owner (SSAiTaskOwner, ssOnAddInit.h; reached through the vehicle's task owner member) in a register. The float pool of
// each function sits right after its `ret`, so the json extents run past the real ones.
//
//    UpdateFacingFromVelocity                     2377 B
//    UpdateAiCooldownAndRange (B)                 1090 B
//    UpdateAiCooldownAndRange                     1028 B
//    ShouldAbortAttackRun                          570 B
//    ComputeApproachHeadingForState                560 B
//    ComputeHeadingErrorWrapped                    392 B
//    InitBankPreferenceForTask                     197 B
//    UpdateDistanceToOwner                         131 B
//    DispatchManeuverByType                         82 B
//    ScanForFiringOpportunityIfCoolDownElapsed      58 B
//    SetTaskTargetAndStamp (SSAiTaskOwner::setTaskTargetAndStamp)  444 B
//    PushPreviousTaskTarget                         46 B
//
// The two attack bodies are not twins: they share a head (the cooldown-expiry check, the
// heading dot test, the speed/stopping-distance query and the range-abort push) and have different
// bodies. One is an attack run (gated on the task's attack flag, calls computeAiThrottle and
// shouldAbortAttackRun); the other is a steering body (a turn command from the task's turn member, a
// m_Point3F_RMat3F_mul against the owner's rotation, clamps against the task's two tables).
// setTaskTargetAndStamp calls them from adjacent arms (indices 2 and 3) of the switch on
// the task type.
//
// A TMat3F is `Int32 flags; float m[3][3]; Point3F p` (inc/m_mat3.h): m, p, so a
// vehicle's position is its transform plus 0x28.
//---------------------------------------------------------------------------------------------

#include <sim.h>
#include <ml.h>
#include <ssOnAddInit.h>

// The entry points keep their original `void *` task parameter; this is the typed view of it.
inline Vehicle *maneuverVehicleOf( void *vehicle ) { return (Vehicle *) vehicle; }

// The two 80-bit pool entries of the file are not bit patterns: each is the reciprocal of a
// difference of two floats in the same pool (1 / (float(pi/2) - float(pi/12)),
// 1 / (float(20 degrees) - float(pi))). They are written as `1.0L / (a - b)`, the
// only spelling that reproduces the bytes.

// Stamps the task, runs the per-tick manoeuvre, and dispatches on the task type.

// Pushes the task type down into the previous-type member, installs a new task type, and optionally
// re-enters the root with the stamp incremented.

// ssAimTracking.h declares the same spelling;
// it is defined here because every field it touches is named in SSAiTaskOwner and it calls
// SSAiTaskOwner::pushPreviousTaskTarget.

// The body is in ssSubsysSensor.cpp; ssSubsysSensor.h and ssAiStateNet.h declare the same
// spelling. Declared again so that this file does not pull in a subsystem header.

// The ten of the batch, in the order the root's jump table reaches them.

// setTaskTargetAndStamp and computeApproachHeadingForState each build a
// 0x24-byte LocalNavigationArrivedEvent (inc/aiManeuverTasks.h) on the stack and deliver it through
// the owner's processEvent virtual. They differ in the type only: 0x467 and 0x455. The
// SimAddress triple is (0, -1, 0) and the payload is the task's payload member.

// Declared here, defined elsewhere.
float computeHeadingFromVector( const RMat3F *transform );
                                    // m[0][0]) of the TMat3F at `transform`, or 0.0f when both are
                                    // zero.  Argument is a TMat3F*, NOT the object.
float headingFromQuaternion( const QuatF *rotation );

                                    // outSpeed is m_Point3F_lenf of the owner's velocity. The
                                    // other is -(speed*speed) / (k * X), a stopping distance, and it is
                                    // 9999.0f when the denominator is zero (0x461c3c00).

// That is SSAiTaskOwner::shouldAbortAttackRun (inc/ssOnAddInit.h).

                                    // three register arguments, returns a float in ST0.  outA and
                                    // outB are two-float slots (8 bytes each on the caller's frame),
                                    // so they are 2D, not Point3F.

float perpDot2D( SSAiTaskOwner *taskOwner, float *a, float *b );
                                    // It returns a float, which the caller uses seventeen instructions
                                    // later (an fmulp); read as a void call it
                                    // would silently drop the sign of the steering term.


// The six arms of the manoeuvre table all take `(void *taskOwner, UInt8 go)`, DL
// forwarded by the dispatcher. Indices 1-3 are declared in aiManeuverTasks.h, 4-6 in ssAiManeuverDecl.h.
// Index 2 (SSAiTaskOwner::fwdUpdateMaintainRangeTask), is a forwarding stub that is not bare: it
// sets two task fields (one to 1, one to 5.0f), then calls the maintain-range task with two floats pushed (350.0f as
// argument one, 150.0f as argument two: the last push is the first cdecl argument), and DL passes
// straight through to it.

#endif
