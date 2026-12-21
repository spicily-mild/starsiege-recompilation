//
// ssSplineUpdateEvent.cpp -- SplineUpdateEvent (0x473), the spline camera's waypoint event.  The original unit is
// its own: getClass, the static initialiser that registers it (TaggedClass),
// and pack/unpack.
//

#include <grdFile.h>
#include <simAction.h>
#include <simBase.h>
#include <simEv.h>
#include <bitstream.h>
#include <netPacketStream.h>
#include <cameraEvents.h>

IMPLEMENT_PERSISTENT_TAG( SplineUpdateEvent, SplineUpdateEventType );

// SplineUpdateEvent (0x473): pack and unpack are inline in the class body.


