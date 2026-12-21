#ifndef _SSAISTATENET_H_
#define _SSAISTATENET_H_

class SSAiTaskOwner;
class WeaponArray;
class Weapon;
class Vehicle;
class SimObject;

#include <types.h>
#include <m_point.h>
#include <ml.h>

//
// ssAiStateNet.h -- Vehicle::aiEvaluateStateNetwork (declared in
// ssVehicleClass.h) and the helpers it calls.
//
// Despite the name, nothing here is on the wire. The network is a Bayesian belief network held at
// The Vehicle's network: the function writes evidence into its input nodes (each a probability pair, p at one
// offset and 1.0f - p at the next), calls the evaluator (BayesNetInstance::evaluateNetwork)
// and returns the winning mode, 1..6, or 0 when there is no AI entry record. The sibling
// evaluateAiSubNetwork (ssAiLeaves.h) works the same way on a second network.
//
// __fastcall with the vehicle in a register and no stack parameters; it returns an Int32 (the caller compares
// it with the AI task's expected value). Its multi-argument calls are __cdecl.
//

WeaponArray *classifyTargetVisibility( SimObject *simMovement );     // the Ghidra name is wrong
// The two receiver vtable slots are Vehicle::computeAimedMountWorldTransform / getContactNormal.

float objectHealthFraction( SimObject *object );

#endif //_SSAISTATENET_H_
