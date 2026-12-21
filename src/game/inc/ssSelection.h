#ifndef _SSSELECTION_H_
#define _SSSELECTION_H_

#include <sim.h>
#include <simBase.h>
class Vehicle;

//
// ssSelection.h -- the selection marker hand-off.
//
//     Vehicle::forEachSelectedObject   281 bytes
//
// It is a single-shot hand-off, not a traversal: if this object carries the marker bit, it gives the
// marker to the first vehicle-like peer in its SimGroup that does not already carry it, by building
// a 0x464 order record and handing it to the reorder routine, then returns. Both callers (notifyPlayerRemoved,
// and the part-destruction walk) reach it right after
// `_itoa(objectId, buf, 10)` with one argument, in a register.
//
// Object layout: id, group (handed to SimSetIterator), manager, type
// (tested for 0x200), SimSet::objectList.element_count, its array. SS_SELECTION_MARKER
// is a flag word on the Starsiege object, beyond this tree's model of it, so the code does
// the same byte arithmetic: a byte test of 0x4 on the flag word's top byte, the same bit as
// 0x04000000 / ~0x04000000 on the flag dword. The value 0x04000000
// is also a flag (Vehicle::setObjectHighlightMarker): a different word, not the same flag.
//
// The predicate, in the original order:
//     1.  this->orderFlags & 0x04000000 must be set
//     2.  this->group->objectList.size() must be non-zero
//     3.  per member: member->type & 0x200 must be set
//     4.  per member: member->orderFlags & 0x04000000 clear
//
// The 0x464 record (built here and in updateSensorState): the vtable
// (written three times: a constructor chain), type 0x464,
// three zeroed dwords, one -1, the order code (0x04000000 here, unread by
// which uses its own constant), a 1 (the only field the reorder routine reads). Three more dwords
// are left unwritten here, and on this path nothing reads them.
//
// reorderChildrenAndNotify clears the marker on every group member via a
// __DynamicCast, calls SimSet::reOrder, sets the marker on the argument iff order.flag2c is non-zero,
// and makes one trigger call (argc 2).
//
// The call to reorderChildrenAndNotify is not modelled: Vehicle::forEachSelectedObject is transcribed whole.
#ifndef SS_OBJECT_IS_VEHICLE_LIKE
#define SS_OBJECT_IS_VEHICLE_LIKE   0x200          // see inc/ssProjectile.h:396
#endif

#define SS_SELECTION_MARKER         0x04000000     // byte 3 bit 2 of the selection dword

// whole: give the marker to the first unmarked
// vehicle-like peer in the vehicle's group by posting the 0x464 record through.

#endif
