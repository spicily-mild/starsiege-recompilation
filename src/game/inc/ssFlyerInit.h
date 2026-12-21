#ifndef _SSFLYERINIT_H_
#define _SSFLYERINIT_H_
class Vehicle;

#include <sim.h>
#include <ml.h>
#include <tVector.h>
#include <ssVehicleDefClasses.h>

//
// ssFlyerInit: the Flyer's definition lookup and its initState.
//
// The Flyer constructor validates the requested id against the flyer registry (the vector newFlyer
// appends to, scanned by findGlobalRecordBySecondKey), falling back to key 1 on a miss.  The scan is
// inlined in the constructor; findFlyerDefinition is the flyer's copy of the per-family lookup.
//
// initState is the flyer's setHercBase.  Its two copy loops are bounded by the definition's hard-point
// count and mount-point count, and read the default-weapon bytes and default-mountable codes; the weapon
// list goes out as a pascal string (length byte first), so the WeaponArray's setter takes `UInt8 buf[1+n]`.
//
// Three original hazards, all reproduced:
//   1  The transform's flags dword is read uninitialised: the code masks it before anything writes it.
//      A transcription cannot reproduce the garbage, only the masking.
//   2  The weapon buffer can overrun: the count is a byte and the frame leaves room for 15 hard points.
//      The original data never exceeds that, so it is latent.
//   3  The WeaponArray allocation is null-tested and the null is stored anyway.
//
// The class is Flyer, base Vehicle.  The vehicle offsets are the ordinary ones (the definition record,
// the WeaponArray, the mount-code array): this is a Vehicle-layout function that lives in the Flyer's file.
//
// Nothing here is wired: the callers are untranscribed Flyer constructors.
//


//---------------------------------------------------------------------------------------------
// Returns the record, or NULL.
//
//---------------------------------------------------------------------------------------------

// The registry itself (block size 5): newFlyer appends to it inline.
extern VectorPtr<void *> gSsFlyerDefinitions;

FlyerDefinition *findFlyerDefinition( Int32 key );


//---------------------------------------------------------------------------------------------
// The Flyer's initState takes no arguments.  The body is the
// member SSFiFlyer::initState in ssFlyerInit.cpp; this spelling forwards to it.
//---------------------------------------------------------------------------------------------


#endif
