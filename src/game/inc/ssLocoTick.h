#ifndef _SSLOCOTICK_H_
#define _SSLOCOTICK_H_

class SSAiTaskOwner;
class Tank;
class Vehicle;

class WeaponArray;

//
// ssLocoTick.h -- the two callers of the Tank locomotion cluster, and the view-rate helper:
//
//    Tank::maybeUpdateLocomotionAnimation   376 B, the per-tick locomotion dispatcher
//    Tank::advanceObjectTick                733 B, the 30 Hz tick body
//    SsTkApplyTwoTimerRates                 217 B + a 16-byte pool
//
// Both callers are __fastcall with `this` in a register and nothing else, and return void. The scratch push
// at is a 4-byte frame slot that nothing reads back. The Tank's offsets differ from the
// Herc's: reset timer, ghost-mode byte, elapsed dt
// and cheap-placement latch (each at its own place in the Herc).
//

#include <ssTankLoco.h>

// Declared here, defined elsewhere (the other entry points come in through <ssTankLoco.h>).
bool  isSubsystemUsable( void *ctx, float delta );

extern UInt8 gSSEditEventState;
extern Int32 gSsScopeFrame;
extern UInt8 gSSSuspended;

#endif // _SSLOCOTICK_H_
