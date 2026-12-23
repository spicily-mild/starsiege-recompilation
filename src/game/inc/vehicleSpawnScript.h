#ifndef _SSSPAWNHOOKS_H_
#define _SSSPAWNHOOKS_H_

//
// vehicleSpawnScript.h -- the routines spawnIntoWorld and initSpawnedVehicle call.
//
// Include after simBase.h (or base.h + types.h): the scalar names come from types.h.
#include <ssTimeSlice.h>

// SimTrigger::callScript's analogue on a vehicle.
// __cdecl varargs: the callers clean the stack.  `fn` is a pointer to a script-name slot
// (`char **`), and callers pass the addresses of the slots inside the object's script block.
// Returns whatever the console returned, or 0 when the slot or the function is empty.
const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );

// The server-manager test, then bit 0 of the vehicle state word, then
// Vehicle::notifyLastAttachedObject( obj, 0 ) -- if the attached-object vector is non-empty, it
// sets the guard, calls a virtual on the last element and clears the guard.
// That routine reads the count with no guard, so the vector must have been constructed first.

#endif
