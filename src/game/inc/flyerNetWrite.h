//
// flyerNetWrite.h -- the vehicle-state bits Flyer::packUpdate tests (the mask bits are Vehicle::NetMask's).
//
// The state word's bits 0x02 and 0x04 are cleared at the end of every pack, in two separate statements,
// as on Herc and Tank; Vehicle::packUpdate sets them again at its top (0x02 = the client this packet goes
// to owns the vehicle, 0x04 = a copy of 0x02), so each means something for one packet only.
#ifndef _SS_FLYER_NET_WRITE_H_
#define _SS_FLYER_NET_WRITE_H_
class Vehicle;
class Flyer;

#include <sim.h>
#include <ml.h>

enum FlyerPackState
{
   FlyerPackRecipientOwns = 0x02,       // Vehicle::packUpdate: the receiving client owns this vehicle
   FlyerPackOwnerLayout   = 0x04        // its copy: the writer sends the owner's layout (the angles and rates under one gate)
};

#endif // _SS_FLYER_NET_WRITE_H_
