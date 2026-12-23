#ifndef _ESNAVMARKERINLINE_H_
#define _ESNAVMARKERINLINE_H_

//
// esNavMarkerInline.h -- the one esNavMarker.h declaration whose return type names a template instance.
//
// bcc32 -Jg emits every member of Vector<Sensor::Blip> the moment the instance is named, even in a prototype, and
// that needs the complete Sensor::Blip (borland-pitfalls 27).  esNavMarker.h forward-declared the blip and so did not
// compile on its own; only a file that calls Vehicle::buildMatchingObjectList includes this header.
//

#include <esNavMarker.h>
#include <ssVehicleClass.h>

// With `rebuild` the vehicle's contact vector is refilled with one blip per displayable marker of its team;
// either way the vector is returned.

#endif // _ESNAVMARKERINLINE_H_
