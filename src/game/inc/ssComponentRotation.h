#ifndef _SSCOMPONENTROTATION_H_
#define _SSCOMPONENTROTATION_H_

#include <types.h>
#include <ssAngles.h>
class WeaponArray;

//
// ssComponentRotation -- the deploy/stow animation and the mount-effect replay.
//
//     UpdateComponentRotation             867 bytes
//     StartPendingMountEffects             77 bytes
//     UpdateComponentRotationAndFollowUp   19 bytes
//
// The receiver is a Turret (inc/turret.h; inc/ssTurretFlyer.h models it as SSTurret): it has a
// manager, a weaponArray, a tick dt and a flag word. Only three offsets are
// still read from a raw base (ssComponentRotationHoles.cpp).
//
// On the wire: the pending-effect bits. unpackUpdate reads one gate flag and
// four unconditional readFlag()s, clearing the byte and ORing bits 0x1, 0x2, 0x4, 0x8;
// packUpdate writes the same four. It is a fixed four-bit field with no count. The loop
// bound in startPendingMountEffects is off the receiving object instead: the
// bound shape definition's mount count (mounts are the weapon array's records, stride 312). So,
// as in the original: with more than four mounts the upper bits are never set; with fewer, the extra wire
// bits are dropped when the byte is cleared; and since `1 << i` is ANDed with a
// zero-extended byte, mount 8 and beyond never get an effect.
// updateComponentRotation touches no BitStream; its one wire-sourced input is a flag member (written at
// which it only tests.
//
// Calling convention: Borland __fastcall, one argument in a register, no result used. updateComponentRotation
// has 0x40 bytes of locals; its callers are advanceDamageBitHistory and one other function.
//

// The flag-word bits, named from releaseResourceReference, whose two mutually
// exclusive arms set them and then call setMaskBits( this, 0x800000 ): 0x10 drives the animation
// thread's rate to +1 until its position reaches 1.0 and ends with the component's nodes hidden;
// 0x20 drives it to -1 until 0.0 and ends with them shown.
#define SS_CR_FLAG_STOW     0x00000010L
#define SS_CR_FLAG_DEPLOY   0x00000020L
#define SS_CR_FLAG_SETTLED  0x00000080L
                                          //   evaluateAiWithLineOfSight
                                          // tests it in its first instruction, so
                                          //   it is what gates the AI on this component

// The constant pool, after the function's `ret`.
#define SS_CR_ONE        1.0f
#define SS_CR_ZERO       0.0f
#define SS_CR_PI         M_PI
                                                  //   read as a double, so the
                                                  //   original source compared against a double
                                                  //   and the float promotes

// Ed 25 72 1c c7 54 55 d5 ff 3f, read by a TBYTE load: the long-double reciprocal of
// the float 0.6, spelled that way because a decimal literal cannot reproduce those ten bytes. The
// emitted instruction is a TBYTE load and a multiply; whether the source wrote `/ 0.6f` is not
// recoverable.
#define SS_CR_RECIP_POINT_SIX   ( 1.0L / (long double) 0.6f )

#define SS_CR_MINUS_ONE  (-1.0f)  // 0xbf800000, an immediate stored rather than a
                                  //   pool entry; its twin 0x3f800000 is separate

// The pool of the angle wrapper. The wrapper is emitted twice (the second at
// with byte-identical constants).
#define SS_CR_WRAP_PI       M_PI
#define SS_CR_WRAP_TWO_PI   SS_TWO_PI_F
                                                     //   DWORD -- a float here, unlike the pi it
                                                     //   is compared against
#define SS_CR_WRAP_MINUS_PI (-M_PI)


// One step of an angle wrap; The receiver is unused and the angle is on the stack.  Turret::pickBestContactId
// calls it for the contact's bearing.
float componentWrapAngleOnce( void *obj, float a );

// Advances the deploy/stow thread, steps the component's angle toward its target,
// rebuilds the component transform and republishes the mounts.  Void.
void componentUpdateRotation( void *turret );   // the receiver is a Turret (inc/turret.h)

// Replays the pending mount effects the wire delivered, then clears the mask.
void componentStartPendingMountEffects( void *turret );   // the receiver is a Turret (inc/turret.h)

// The pair, in that order.  Its only caller is updateVehicleDeltaTimers at
// The arm taken when the object's manager is not slot 1, i.e. on a ghost.
void componentUpdateRotationAndFollowUp( void *turret );   // the receiver is a Turret (inc/turret.h)


#endif //_SSCOMPONENTROTATION_H_
