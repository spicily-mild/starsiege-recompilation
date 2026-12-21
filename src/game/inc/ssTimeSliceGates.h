#ifndef _SSTIMESLICEGATES_H_
#define _SSTIMESLICEGATES_H_
class Flyer;
class Tank;

//
// ssTimeSliceGates -- the Tank's and the Flyer's tick gate, plus the weapon-array charge stamp.
//
//    Tank  time-slice gate      91 bytes
//    Flyer time-slice gate      91 bytes
//    WeaponArray charge stamp   77 bytes
//
// The two gates are the same shape over different objects: they differ only by 0x50 in the
// displacement of the three-float block they address (a Tank member block and a Flyer one),
// so they are separate functions, not one routine emitted twice. The
// Tank's block is the one inc/ssTankLoco.h names (elapsed, now, previous now); the Flyer's is the
// 16-byte block initFlyerState memsets. Each gate has two callers (tickAt30Hz and
// selectEpsilonAndCompare); 1/30 s is pushed as
// 0x3d088889, and the epsilons are 1e-6 (when the gate flag is set) and 0.005.
//
// stamps each mount's charging weapon with the clock: for each mount record,
// for each mount record, the item is the mount's weapon (312-byte records); if( its definition's flag ) the item's stamp = the manager's clock.
// That clock is in seconds and the stamp is the left-hand side of the readiness rule
// in ssWeaponArray.h (`clock - chargeStart >= chargeTime`). Its caller cacheCurrentTargetAsPrevious
// restarts the charge clocks before copying the target to the previous target; the other caller is
// releaseResourceReference.
//
// All three are __fastcall. The gates take this and one stack float (the interval, popped by the callee);
// the stamp takes the weapon array and returns nothing. The gates end with a float compare,
// so a NaN takes the "not elapsed" branch: written as `if( !( delta >= interval ) )
// return false;`. Three stores are integer moves, so a signalling NaN in the clock is carried
// unchanged; the one FPU store (a subtract into the elapsed time) is float arithmetic. No
// null guard on the manager, as in the original.
//

#include <types.h>


// Tank.  __fastcall( this = Tank *, a stack float interval ), returns a bool.

// Flyer.  __fastcall( this = Flyer *, a stack float interval ), returns a bool.


// __fastcall( this = the WeaponArray, i.e. the vehicle's weapon array member ).  Returns nothing. Takes the
// weapon array, not the vehicle, as every walker in ssWeaponArray.h does.

#endif //_SSTIMESLICEGATES_H_
