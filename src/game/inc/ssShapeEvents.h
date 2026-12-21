//
// ssShapeEvents.h -- message ids used by StaticShape's native event handlers.
//
#ifndef _SSSHAPEEVENTS_H_
#define _SSSHAPEEVENTS_H_

#include <types.h>

//---------------------------------------------------------------------------------------------
// The four message ids event 0x401 handles.  Read out of the comparison chain; every
// other id falls through to the parent handler.
//---------------------------------------------------------------------------------------------
enum
{
   SS_SHAPEMSG_SET_DESTROYED   = 0x00,
   SS_SHAPEMSG_SPAWN_SLOT_2    = 0x82,
   SS_SHAPEMSG_SPAWN_SLOT_3    = 0x83,
   SS_SHAPEMSG_REAPPLY_XFORM   = 0x84
};

#endif
