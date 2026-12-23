#ifndef _SSLOCOSTATE_H_
#define _SSLOCOSTATE_H_
class Vehicle;
class TimedTransition;

#include <sim.h>
#include <ml.h>

//
// ssLocoState.h -- the locomotion controllers, whose definitions are in ssLocoState.cpp:
//
//    Steering controller: the yaw axis into steerCommand, a yaw rate into yawVelocity
//    Throttle controller: the speed axis into throttleCommand, a target speed, an
//                acceleration and the integrated forward speed
//    Client only: one SimMovement tick, the transform published, the two aim angles'
//                ghost interpolation advanced
//
// Their signatures are those ssMissionLoco.h already declares. The first two run on both sides, before
// the server/client split.
//

// SimMovement's time-slice setter; it stamps a time member and sets the byte
// a flag when the value changed. The argument is a float on the stack.

// updateLinearVelocity, updatePosition, updateRotation. The second argument is an
// out TMat3F (updatePosition and updateRotation take it in registers), declared `void *` as in
// ssLocoTerrain.h.

// Returns 1.0f unless the reference has both a def and its enable byte; then
// ( def[0xb4] - 1.0f ) * record[0x1c] * scale + 1.0f.

extern UInt8 ssMissionStartFlag;
extern UInt8 gSSEditEventStateCopy;

#endif // _SSLOCOSTATE_H_
