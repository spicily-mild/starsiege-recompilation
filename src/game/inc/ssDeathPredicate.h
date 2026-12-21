#ifndef _SSDEATHPREDICATE_H_
#define _SSDEATHPREDICATE_H_

#include <ssEventTypes.h>
#include <sim.h>
#include <ml.h>
struct SimDamageEvent;
class Vehicle;
struct SimDamageEvent;
class SimDebris;
struct SimEvent;
class SimManager;
class SimMovement;
class SimObject;
class SimSet;


// The original constants, at the addresses that hold them.
#define SSDP_DESTROY_STATE_WORD   0x3002
#define SSDP_BLAST_DAMAGE_TYPE    2             // simDamageEv.h's enum: General, Collision, FIRE
extern UInt32 gProjectileBlastMask;
#define SSDP_DEBRIS_TIMEOUT       10.0f
#define SSDP_DEBRIS_MASS          0x320

// The two float pools, by address.
#define SSDP_BLAST_RADIUS_SCALE   2.0f
#define SSDP_BLAST_IMPULSE_SCALE  0.125f
#define SSDP_DEBRIS_POINT_SCALE   1.5f
#define SSDP_DEBRIS_MV_SCALE      0.6f
#define SSDP_DEBRIS_LIFT          1000.0f
#define SSDP_DEBRIS_SPIN_SCALE    0.5f


// The death decision.  A vehicle dies when a vital damage region is destroyed; which regions are
// vital is a per-chassis byte table, set to 1 for every region and cleared by each chassis for
// the ones that may be shed.  It is called once, server-side, from the part-destruction walk's
// part arm, so a weapon coming off cannot kill a vehicle.  A fatal region records the explosion
// region, and the vehicle blasts its surroundings only when it is the window's first index.
// `ev` is the walk's SimDamageEvent and is NULL on six of the walk's seven callers, so it is tested
// before every use.


#endif  // _SSDEATHPREDICATE_H_
