#ifndef _SSVEHICLETICKEVENT_H_
#define _SSVEHICLETICKEVENT_H_

// SSVehicleTickEvent -- split out of ssVehicleTick.h so a translation unit that only needs the event record does not also
// take that header's constant pool.
#include <simBase.h>

// The event the two sub-dispatchers (updateArtilleryState, updateWeaponChargeAndMounts) receive: a
// SimEvent followed by the sub-type both of them switch on and the float payload they read.  The
// layout is SSObjectEvent's (ssObjectEvent.h) with the second word as a float.
class SSVehicleTickEvent : public SimEvent
{
public:
   Int32 subType;   // EvSubType20: BOTH sub-dispatchers switch on this
   float value;   // EvFloat24: the float payload
};

#endif
