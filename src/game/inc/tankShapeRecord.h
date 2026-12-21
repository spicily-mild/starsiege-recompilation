#ifndef _SSTANKSLOTSCLOSE_H_
#define _SSTANKSLOTSCLOSE_H_

#include <base.h>
#include <types.h>
#include <tVector.h>

//
// ssTankSlotsClose -- the one closed row of the old Tank slot table, taken whole, and nothing else.
//
//     FindVehicleShapeRecordByKey   53 B of code, 53 B of REAL extent
//
// No float pool.
//
//     @findVehicleShapeRecordByKey$qqrl     latent  referrers [ssTankSlots.obj]
//
// which is what `-pr` makes of that plain declaration: __fastcall, the key in a register.  One spelling;
// no second demanded spelling exists for the VA.
//
// ssTankSlots.obj is still absent.  Nothing here lands it.
//
// The routine is the fourth copy of one scan.  inc/ssVehicleDefinition.h section 1 records the
// same 53 bytes (herc table), the all-chassis table and the flyer
// table); only the two tables differ.  Here they are the count (the Vector's
// first dword) and the array ( the Vector's fourth dword) -- the tanks-AND-DRONES registry, appended
// by newTank and newDrone.
//
// It is transcribed, not bound to ssFindVehicleDefinition, and the difference is observable:
// ssFindVehicleDefinition (ssWeaponArray.cpp) adds a null-array test and skips null
// entries; the original scan has neither (the load of the entry and the load of its second dword
// dereference the entry untested).  A null entry faults here exactly as it does there.
//
// The table is built by registration and starts empty.
// The wiring line is deliberately not made (the definition code lives elsewhere):
// elsewhere): cmdNewTank and cmdNewDrone, after the definition is created, call
// ssTkShapeRecordTableAdd( record ).  Until that exists every lookup misses, and a miss on an
// Empty table is LOUD -- see the last section.
//

//---------------------------------------------------------------------------------------------
// THE table.  The original object is a Vector<void*> (inc/tVector.h shape): count, capacity
// blockSize (short), flags, array.  The two fields the scan reads are
// count (reloaded every trip) and array (reloaded every trip, and again at
// for the answer).  The fixed backing store replaces resize(): growth is observable
// only through capacity, which no original code reads; an append past the store is dropped and the
// count stops, so a wrap can never make the scan answer for the wrong key.
//---------------------------------------------------------------------------------------------

// A registered vehicle shape record, as far as the scan reads it: the key.
struct SSTkShapeRecord
{
   Int32 unreadWord;                                          // not read by the key lookup
   Int32 key;
};

// The registry itself (block size 5): newTank / newDrone append to it inline.
extern VectorPtr<void *> gSsTankDefinitions;

// The inline element accessors of the registry (the original VectorPtr<T>::operator[] shape: the walk
// reloads the array pointer every trip).  Shared by findVehicleShapeRecordByKey and Tank::Tank(long,long).
static inline void            *&tkShapeAt ( Int32 i ) { return gSsTankDefinitions[ i ]; }
static inline SSTkShapeRecord *&tkRecordAt( Int32 i ) { return (SSTkShapeRecord *&) tkShapeAt( i ); }


//---------------------------------------------------------------------------------------------
// The one loud condition.  Not an ops hook -- the original routine calls nothing -- but a seam all
// the same: an empty table in a running game means the registration above was never wired, and a
// silent NULL there reads exactly like "no such tank".  Tank::processArguments
// dereferences the answer without a test, so the silent version would be a fault
// with no name.  One bit, for the one site that can raise it (the miss tail), plus a
// note naming the routine, the VA and the key.  A miss on a NON-empty table is the
// original behaviour and is NOT announced.
//---------------------------------------------------------------------------------------------


#endif
