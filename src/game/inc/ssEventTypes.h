//---------------------------------------------------------------------------------------------
// ssEventTypes.h -- the type number of every Starsiege net event class.
//
// The type is the 32-bit value an event stores as its type and the wire sends as the class tag. The Darkstar
// block 0x400..0x429 keeps its names in simEvDcl.h (SimTimeEventType ... SimRegisterTextureEventType) and
// esfEvDcl.h (SimDamageEventType); this header names the Starsiege block 0x445..0x475. Each enumerator is
// the event class name plus `Type`. A name that only some event consumers know (the Vehicle's own SS_EV_*
// arms) stays in ssHercEvents.h.
//
// A light header on purpose: it includes nothing, so any unit may take it without changing its object.
//---------------------------------------------------------------------------------------------
#ifndef _SSEVENTTYPES_H_
#define _SSEVENTTYPES_H_

enum
{
   SimCameraOrbitEventType          = 0x445,
   SimCameraEasyEventType           = 0x447,
   WeaponArrayMountEventType        = 0x44a,
   VehicleCreateRequestEventType    = 0x44c,
   PlayerAddEventType               = 0x44d,
   PlayerRemoveEventType            = 0x44e,
   ChatEventType                    = 0x450,
   ESDestroyEventType               = 0x453,
   PlayerReadyEventType             = 0x456,
   PlayerSelectVehicleEventType     = 0x457,
   PlayerInfoEventType              = 0x458,
   RecordingMarkerEventType         = 0x459,
   FadeEventType                    = 0x45a,
   MissionInfoEventType             = 0x45b,
   GameStatusEventType              = 0x45d,
   MissionEndNotifyEventType        = 0x45e,
   ScoreColumnInfoEventType         = 0x45f,
   ScoreRowInfoEventType            = 0x460,
   ScoreInfoRequestEventType        = 0x461,
   PlayerResumeEventType            = 0x462,
   PlayerSuicideEventType           = 0x463,
   IssueOrderEventType              = 0x464,
   ServerPriorityMessageEventType   = 0x465,
   ESRegenEventType                 = 0x466,
   LocalNavigationTimedOutEventType = 0x467,
   HostilitiesChangedEventType      = 0x468,
   HudTimerEventType                = 0x46a,
   NavMarkerEventType               = 0x46b,
   ChannelEventType                 = 0x46c,
   RecordingTimeoutEventType        = 0x46d,
   HudMapViewOffsetEventType        = 0x46e,
   GameInfoEventType                = 0x46f,
   CDAudioCommandEventType          = 0x471,
   PreLoadEventType                 = 0x472,
   SplineUpdateEventType            = 0x473,
   SimCameraOrbitKilledByEventType  = 0x474,
   CameraLockFocusEventType         = 0x475
};

#endif
