#ifndef _SSAREADAMAGE_H_
#define _SSAREADAMAGE_H_

#include <sim.h>
#include <simBase.h>
#include <simContainer.h>
// simCollision.h has everything this file needs; simCollisionImages.h needs the shape headers.
#include <simCollision.h>
#include <simDamageEv.h>
#include <m_collision.h>
#include <m_mat3.h>
#include <ssSubsystemRecords.h>

//
// ssAreaDamage.h -- the blast path: who a blast hits and how much of it reaches each of them.
//
// ssDamage.h owns the applier (what damage does once it reaches a vehicle's damage table). This file
// owns what comes before: the broad-phase query, the per-surface distance rule, the falloff that turns
// one blast into a per-object damage value, and the impulse. The route is damageArea ->
// postBlastIfDamageThresholdMet -> applyBlastInRadius -> deliverBlastToObjects.
//

//---------------------------------------------------------------------------------------------
// applyBlastInRadius: the broad phase.
//
//     root = manager->vtbl[0x68]( 7 )              ; SimRootContainerId
//     query.id = <exclusion id>, .type = -1, .mask = <mask>
//     query.box = [ centre - r, centre + r ]       ; r on all six faces
//     root->vtbl[0x8c]( query, &candidates )       ; findIntersections
//     if( candidates.count ) deliverBlastToObjects( centre, baseDir, ev, r, scale, &candidates, manager )
//
// The original code never writes query.detail, as isPositionObstructed in ssProjectile.h; this
// transcription writes DefaultDetail instead of reading an uninitialised value.
// The mask is the datum (the obstruction mask is 0x200).

// The original routine (projectile.cpp): the type mask is the same datum.
extern UInt32 gProjectileBlastMask;
void applyBlastInRadius( const Point3F *centre, const Point3F &baseDir, UInt32 mask,
                         float radius, float impulseScale, SimDamageEvent *ev,
                         SimObjectId excludeId, SimManager *manager );

// The reciprocal square root is the fast estimate `0x5f400000 - (bits >> 1)` as a float, no Newton step,
// several percent of error (the constant is not 0x5f3759df); it is transcribed, not improved.
#define SS_HIT_ARC_MIN_LEN_SQ   0.1f

//---------------------------------------------------------------------------------------------
// scaleSubsystemRateByLevel: where the arc's interpolated factor and 1.0f
// are passed; the outside-the-arc exit returns the event's damageValue without entering.
// It returns a damage value, not a multiplier. Its constant pool is 0.0f, 1.0f, 0.01f, 0.75f, 0.25f
// at.
//
//     return the event's damageValue unchanged if null, or if the damage entry's destroyed byte is set
//     level  = (float)(Int32) hit->level ; if level == 0 it becomes 1     ; guards the final divide
//     dmg    = level * hit->damage
//     budget = arc->blendScale * arc->shieldLevel * factor
//     rate   = ssSubsysLevelFactor( &arc->level ) * arc->shieldTypeEntry->rateScale
//     if arc->modulatorTypeEntry:  rate *= lerp( 1-d, 1+d, factor ) with d = (arc->blendScale - 1) * modulatorTypeEntry->bendFactor
//     rate   = max( rate, 0.01f ) ; budget *= rate
//     one of two arms, chosen by hit->defId > 0, moves an overspill into `acc`
//     arc->shieldLevel -= dmg / ( arc->blendScale * rate ) ; floored at 0
//     return acc / level
//
// The return is an accumulated share and the side effect is a spent pool. In the lerp the first term
// is (1 - d)(1 - factor) and the second (1 + d)factor. The original code resolves hit->defId through the
// global definition table inside this function; here the resolved record is a parameter, as in
// ssApplyDamageToNodeParts.

#define SS_SUBSYS_MIN_RATE     0.01f  // used as a floor AND as a divisor guard
#define SS_SUBSYS_SPLIT_ACC    0.75f
#define SS_SUBSYS_SPLIT_KEEP   0.25f

// SSShieldAttachment::amplifierFactor (ssSubsystemRecords.h).

// SSShieldRecord::absorbDamage( const SimDamageEvent *, float ) (ssVehicleClass.h); it
// returns the accumulated share and spends the record's strength.


//---------------------------------------------------------------------------------------------
// armAndResetTimer: ten bytes (sets a flag, calls Timer::reset), not the
// 40 its span claims; an unrelated function begins right after. The live member is
// SSBlastAlertTimer::armAndReset; the vehicle embeds the timer
// and applyAreaDamageAndImpulse arms it on a hostile blast.
#include <ssBlastAlertTimer.h>

#endif
