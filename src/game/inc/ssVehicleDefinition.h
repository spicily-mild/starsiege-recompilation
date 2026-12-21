#ifndef _SSVEHICLEDEFINITION_H_
#define _SSVEHICLEDEFINITION_H_

//
// The vehicle definition record the Vehicle holds, and the tables findGlobalRecordByKey scans.
// Include after simBase.h (for Int32/UInt8/UInt16), as ssLoadout.h requires.
//
// There are four registries, each a `Vector<void*>` (count, capacity, blockSize
// as a short, flags, array) built with block size 5:
//
//   All chassis (hercs, tanks, drones, flyers), appended by
//                  newHerc, newDrone, newTank, newFlyer;
//                  scanned by findVehicleDefinition; its count is the connect-accept
//                  "number of vehicle chasses available"
//   Hercs only, appended by newHerc; scanned by
//                  findGlobalRecordByKey and checked by the Herc constructor
//   Tanks and drones together, appended by newDrone and
//                  newTank; scanned by findVehicleShapeRecordByKey, used by Tank::Tank
//   flyers         not read
//
// The three scanners are one 53-byte routine over three tables (ssFindVehicleDefinition in
// ssWeaponArray.cpp). newHerc appends the same object to the all-chassis and the herc table, so for
// a herc id the two lookups agree; they differ on a non-herc id, where findGlobalRecordByKey
// returns NULL. Each derived vehicle constructor validates the requested id against its own
// family's table and falls back to key 1 on a miss.
//
// Expected counts from the original scripts: 33 in the herc table, 82 in the all-chassis table
// (33 herc + 19 tank + 19 drone + 11 flyer); one more was observed live.
//
// loadHercShape reads four fields of the record the Vehicle holds. setHercBase
// copies the definition's mount-point count and default weapon count, and fills the Vehicle's
// mount-state array with that many UInt16 read from the definition: one per mount point.
//

#include <ssLoadout.h>


// The original record. Offsets read out of the image.

// The four inline tVectors.  Each is 16 bytes: count, capacity, block, array
// Strides measured live on two definitions and again from the handler code.

// The two variadic default lists are indexed from 1 by their console handlers, so element zero is
// never written; setHercBase copies from the first live element.
                                               //        into a local and handed to
                                               //        setRecordAndFlag( the vehicle's weapon array, ... ),
                                               //        i.e. to the WeaponArray
                                               //        straight into the vehicle's mount-state array


// The two registries (original: the herc table and array, the chassis table and
// array; count, array).


// The herc-only membership table (the counterpart of the herc count). The rebuild's registry
// (ssVehicleDefs.cpp) is the all-chassis one and exposes no family marker, so this table is built
// by registration, as the original one is, and starts empty: ssHercDefTableAdd( id )
// is called by cmdNewHerc. While it is empty ssHercDefTableHas() answers SS_HERCDEF_UNKNOWN
// rather than "no".



// constructVehicleDefinitionRecord, the Herc constructor:
//
//     this->key = 1;                                     ; the default is key 1, datHerc_tr_apoc
//     for( i = 0; i < [0x738874]; i++ )
//         if( key == registry[i]->key ) { this->key = key; break; }
//     this->definition = findGlobalRecordByKey( this->key );
//
// An id absent from the herc table (a tank's, a drone's, a typo) becomes key 1. With the table
// unregistered the key is returned unchanged and out_wasDefaulted says so.

#endif
