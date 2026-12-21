//--------------------------------------------------------------------------- 
//
// simCamera.h
//
//--------------------------------------------------------------------------- 

#ifndef _SIMCAMERA_H_
#define _SIMCAMERA_H_

#include <sim.h>
#include <simNetObject.h>

//--------------------------------------------------------------------------- 

struct SimCameraMountEvent : public SimEvent
{
   SimObject *prevCamera;  // previous camera
   SimObject *data;        // object of interest, path object, etc...
   SimCameraMountEvent() { 
      type = SimCameraMountEventType; 
      prevCamera = NULL;
   }
};

struct SimCameraUnmountEvent : public SimEvent
{
   SimCameraUnmountEvent() { type = SimCameraUnmountEventType; }
};


struct SimCameraRemountEvent : public SimEvent
{
   SimObject *data;        // object of interest, path object, etc...
   SimCameraRemountEvent() { 
      type = SimCameraRemountEventType; 
      data = NULL;
   }
};


//--------------------------------------------------------------------------- 

// SimCameraNetEvent and the Tribes SimCamera class (simCamera.cpp, moved to notapplicable/ in R1)
// were declared here.  Starsiege.exe has neither (no RTTI descriptor, no tag 'SCAM'/'SCNE');
// its cameras are SimCameraOrbit/Spline/Fly/Edit/Easy (CM 2026-10-07).  The three mount events
// above are original (SimCameraMountEvent, SimCameraUnmountEvent,
// SimCameraRemountEvent).

//--------------------------------------------------------------------------- 

#endif
