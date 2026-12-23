#ifndef _SSPROJECTILE_H_
#define _SSPROJECTILE_H_

#include <simDamageEv.h>
#include <math.h>

//
// ssProjectile.h -- the game-layer rules inside the projectile class (updateProjectileMotion,
// and its neighbours): the records they read, the constants they compare against and
// the small decision functions. The engine primitives they reach (SimContainer, CollisionSurface,
// `test`, `collide`) are the ones this tree has. A Projectile is 0x488 bytes (`push 0x488; call
// operator_new`, in both arms of the creator).
//

#define SS_BLAST_OWNER_HAS_TEAM_MASK   0x200      // the original tests it in the byte holding bits 8..15, so 0x200
#define SS_BLAST_OWNER_HAS_TEAM_BYTE   0x800000


#define SS_OBJECT_IS_VEHICLE_LIKE   0x200    // same bit as SS_BLAST_OWNER_HAS_TEAM_MASK

#define SS_HIT_OBJECT_IS_VEHICLE   0x200

#define SS_IMPACT_EVENT_DELAY   1.0f
#define SS_PROJDEF_TERMINATES_AT_TARGET   2       // definition field == 2
#define SS_PROJ_THRUST_HALF_STEP   0.5f

#define SS_OBJECT_IS_VEHICLE_LIKE    0x200     // object type bit
#define SS_IMPACT_DEBRIS_MASS         120.0f    // 0x42f00000, SimDebrisCloud arg 1
#define SS_IMPACT_DEBRIS_TYPEMASK     1
#define SS_IMPACT_DEBRIS_IMPULSE      100.0f    // 0x42c80000
#define SS_IMPACT_DEBRIS_ANGLE        ((float)(M_PI / 3.0)) // 60 degrees, original 0x3f860a92
#define SS_IMPACT_DEBRIS_SPAWN_TO     10.0f     // 0x41200000

#define SS_LAUNCH_CLIENT_EXTENT_SCALE  0.15
#define SS_LAUNCH_SERVER_EXTENT        1.0f
#define SS_LAUNCH_TRACKING_LIFE_BONUS  200.0f
#define SS_LAUNCH_DIR_EPSILON_P4       1e-12f


// The guidance constants.
#define SS_GUIDE_TURN_GATE        0.1f     // the forward component must exceed it
#define SS_GUIDE_YAW_GAIN        -6.0f
#define SS_GUIDE_PITCH_GAIN       6.0f
#define SS_GUIDE_HALF_STEP        0.5f     // the same shape as the thrust step's
#define SS_GUIDE_LEAD_BIAS        0.01f    // the lead denominator's constant term
#define SS_GUIDE_CLEARANCE_MULT   2.0f
#define SS_GUIDE_ROLL_GATE        0.9f

#endif
