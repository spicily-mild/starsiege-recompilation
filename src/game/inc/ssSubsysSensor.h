#ifndef _SSSUBSYSSENSOR_H_
#define _SSSUBSYSSENSOR_H_

class SSAiTaskOwner;
class SSTurbineBoostRecord;
class SSShieldRecord;
class SSVehicleCloakRecord;
class SSEnabledRecord;
class SSComputerRecord;
class SSScaledRecord;
class Reactor;
class Sensor;
class SimObject;

#include <sim.h>
#include <ssSquadCommands.h>
#include <ml.h>
#include <m_point.h>
#include <ssVehicleTick.h>
// forward declarations (TF2b)
class Point3F;
class Vehicle;

//
// ssSubsysSensor -- the subsystem and sensor cluster, three functions, 3,550 real bytes.
//
//     1,571 real bytes
//     1,220 real bytes
//     759 real bytes
//
// The two tick entry points keep the names ssVehicleTick.h declares; Vehicle::applyEnabledStateChange keeps
// ssTriggerCommand.cpp's spelling. The callees below belong to other files or the engine.
//


// While the artillery-hold order flag is set, updateVehicleComponentsAndAi skips the mount transforms and the per-mount AI pass.
#define SS_VEHICLE_ORDER_ARTILLERY_HOLD   SquadCommandHoldFire

// The artillery record is built on the stack and handed straight to updateArtilleryState; its subtype is 15 or 16.
// Lock mode 1 posts nothing: its arm never assigns the message id, so the shared tail posts id 0.


// The lock modes, from the callers: checkTriggerVolumes enter (0) and leave (1), checkTargetStillCurrent (2),
// updateWeaponFiring and updateVehicleComponentsAndAi (3). A mode of 4 or more arrives only from the wire.
enum
{
   SSSS_LOCK_TARGETED    = 0,
   SSSS_LOCK_UNTARGETED  = 1,
   SSSS_LOCK_MISSILE     = 2,
   SSSS_LOCK_INCOMING    = 3
};



// The manager type ids dispatched through manager->vtable[0x68].


// The constant pools, each after its routine's `ret`.
#define SSSS_LOCK_REPEAT_SECONDS    3.0f
#define SSSS_RAMP_SLOW_PER_SECOND   0.08f
#define SSSS_RAMP_FAST_PER_SECOND   1.0f
#define SSSS_LOCK_WARN_SECONDS      5.0f
#define SSSS_LOCK_CONE_SCALE        2250000.0f
#define SSSS_SENSOR_ZERO            0.0f
#define SSSS_SENSOR_HOLD_SECONDS    10.0f
#define SSSS_SHIELD_LOW_FRACTION    0.1
#define SSSS_HEAT_THRESHOLD         0.5f
#define SSSS_CHAT_HOLD_SECONDS      60.0f
#define SSSS_CHAT_PROBABILITY       0.6f
#define SSSS_TIMER_NEVER            1e31f
                                              // readTimerIfRunning returns for a stopped timer


// The simulation step: a double holding 0.1; updateSensorState returns at once if it equals 0.0f.
// No writer was found.
extern double gSSSimStep;

// The three flags updateSensorState gates on, defined elsewhere: the mission-running byte
// (ssMissionLifecycle.cpp; it returns when clear), a byte it returns on when set (never written; ssHercEvents.cpp),
// and the squawk-chat flag set by the `squawkChat` console command (esBasePlugin.cpp).
extern UInt8 ssMissionStartFlag;
extern UInt8 gSSEditEventState;
extern UInt8 gSquawkChatEnabled;

// The callees are declared with the signatures their call sites prove. ssVehicleTick.h and ssDetachMisc.h
// declare the rest; ssSSSfxPlay returns the handle that advanceNetObjectSubsystems stores, so it is not ssTickSfxPlay's void.

// Shared by all three functions.
enum
{
   SSSS_OWNER_PERMIT_BIT = 0x2
};


// The three transcriptions. Vehicle::applyEnabledStateChange's second argument is the notifier's
// player-manager client id (2048-based, resolved with findEntryById on manager object 0x273);
// its third is a four-valued mode, 0 enter and 1 leave at ssTriggerCommand.cpp's two call sites.

#endif  // _SSSUBSYSSENSOR_H_
