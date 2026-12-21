
#ifndef _FEARDCL_H_
#define _FEARDCL_H_

#include <simEvDcl.h>
#include "esfEvDcl.h"

#define PlayerManagerId         	       SimRangeNum(EsIdRange, 15)      // 627 = 0x273
#define ChatDispatcherId                  SimRangeNum(EsIdRange, 34)
#define ChatSchedulerId                   SimRangeNum(EsIdRange, 35)      // 647 = 0x287
#define SnowfallId                  	 SimRangeNum(EsIdRange, 16)
#define PlayerPSCId                 	 SimRangeNum(EsIdRange, 24)       // 636 = 0x27c
#define ActionCoordinatorId               SimRangeNum(EsIdRange, 17)
#define LagIndicatorId                    SimRangeNum(EsIdRange, 18)      // 630 = 0x276, the HudBitmapCtrl the lag timer shows
#define MarkerSetId                       SimRangeNum(EsIdRange, 19)      // 631 = 0x277, the set of nav markers (inferred from its users)
#define ChatDisplayId                     SimRangeNum(EsIdRange, 22)      // 634 = 0x27a, SimGui::HudMtrChatRecieve
#define HudLayoutId                       SimRangeNum(EsIdRange, 23)      // 635 = 0x27b, the hudLayout.prf object
#define JoinDelegateId                    SimRangeNum(EsIdRange, 29)
#define HudManagerId                      SimRangeNum(EsIdRange, 39)      // 651 = 0x28b, SimGui::HudManager (a TSControl)

// object types
#define CorpseObjectType               (1 << 30)   // purgeDebris deletes the objects that carry it

// persist tags

// Snowfall's original persist tag: a original server ghosts a mission's Snowfall (dm_avalanche) to every
// client by this number.
#define SnowfallPersTag                (258)

#define ESPalettePersTag               (272)

// From the original persist table at: ESNavMarker is 262, the Herc 257.
#define ESNavMarkerPersTag             (262)
#define SSHercObjectPersTag            (257)

#endif
