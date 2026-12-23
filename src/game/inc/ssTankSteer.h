#ifndef _SSTANKSTEER_H_
#define _SSTANKSTEER_H_
class Tank;
class Vehicle;

//
// ssTankSteer.h -- Tank::steerTowardDesiredHeading and classifySignedInputRange
// both defined in code/ssTankLoco.cpp, which includes this header and declares
// them through ssTankLoco.h as well, so a drifted signature cannot become a second mangled symbol.
//

#include <sim.h>
#include <ml.h>

#include <tank.h>

// __fastcall, four floats (`ret 0x10`), result in AL.  "Has the heading arrived": the
// caller (advanceGroundMovement, after it wraps the heading into (-pi, pi]) snaps [0xc88] to the
// target and clears the rate when it answers true.  Three arms, written as the image has them:
//     rate == 0:  true
//     rate  > 0:  ( prev < target && cur >= target ) || ( prev > cur && cur >= target )
//                 || ( prev > cur && target > prev )
//     rate  < 0:  the mirror.
// Arms two and three cover a turn that crossed the +-pi seam; collapsing them to one range test is a
// different program on the tick that wraps.  A NaN rate answers true (the first test is a not-equal branch
// on the compare, which an unordered compare does not take).
extern bool  classifySignedInputRange( float prev, float cur,
                                           float target, float rate );

// atan2( m[0][1], m[0][0] ) of a matrix's first row.  Called with &vehicle[0x478], a
// TMat3F; the callee reads three of the matrix's dwords.
extern float  computeHeadingFromVector( const RMat3F *transform );

// Tank::steerTowardDesiredHeading, is declared in ssTankLoco.h (bare ret, the first register = the
// vehicle, float result on the x87 stack).  err = [0xc50] (desired heading) - heading of the
// transform; within one degree it releases the latch [0xc48] and returns 0.0f.  Otherwise
// err is wrapped by ONE step of 2*pi, the rate cap is the inline tkSteeringRateCap (1.7453293f
// maximum), and [0xcb4] = [0xc88] - out * [0xc2c], [0xcac] = 1.  In the clamp the err > step and
// err <= step arms both yield +-cap and differ only in how it is rounded to the stack slot (the
// image loads the last stack argument, not the first); do not replace it with err/dt.  That member on a Tank is not the
// Herc's time-slice field.

#endif
