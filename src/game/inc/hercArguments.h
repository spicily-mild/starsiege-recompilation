//
// hercArguments.h -- Herc's processArguments virtual: the spawn arguments
// the record lookup reads, and the table it scans.
#ifndef _SS_HERC_SLOTS2_H_
#define _SS_HERC_SLOTS2_H_
class Herc;

#include <sim.h>
#include <ml.h>
#include <tVector.h>

// The key arrives in a register.  A linear scan of the herc definition table, matching the record's key.
// Returns NULL when nothing matches and the caller does not check.
extern void  *findGlobalRecordByKey( long key );

typedef void ( *SSHc2SlotVoidInt )( Herc *self, Int32 arg );

// The herc definition-record table, (array and count).  The original
// code fills it in newHerc; here it is filled by registration and starts empty, so
// findGlobalRecordByKey answers NULL until someone has a original-layout record to add.
class VehicleDefinition;                                   // inc/ssVehicleDefClasses.h
extern VectorPtr<VehicleDefinition *> gSsHercDefinitions;    // (count) / (array); ssHercInit.cpp

#endif // _SS_HERC_SLOTS2_H_
