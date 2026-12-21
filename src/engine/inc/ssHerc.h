#ifndef _SSHERC_H_
#define _SSHERC_H_

//
// ssHerc.h -- the original Herc value still named by number: the object type of a spawned Herc.
// A Herc is 0xd20 bytes (allocated by
// handlePlayerVehicleSelect and by the 'HERC' class's create() thunk).
//
namespace SSHercLayout
{
   enum
   {
      SpawnObjectType    = 0x00038200   // spawnIntoWorld
   };
}

#endif
