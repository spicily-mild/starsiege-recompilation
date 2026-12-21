#ifndef _SSAREADETACH_H_
#define _SSAREADETACH_H_
#include <ssDamageDecl.h>


#include <types.h>
#include <sim.h>
#include <simBase.h>
#include <simCollision.h>
#include <simDamageEv.h>
#include <m_mat3.h>
#include <m_point.h>

// SSBlastAlertTimer / ssArmAndResetTimer. With these headers bcc32 warns that functions
// containing local classes are not expanded inline (ssBits' local union); the warning is advisory.
#include <ssAreaDamage.h>
#include <ssObjectEvent.h>
#include <esPartEvents.h>
#include <ssVehicleDefClasses.h>
// forward declarations
class CMDConsole;
class CollisionSurfaceList;
class Point3F;
class TaskCommandEvent;
class ESDamage;

class SSObjectEvent;
class Vehicle;
class SimCollisionInfo;
struct SimDamageEvent;
class SimObject;
struct SimQuery;


//---------------------------------------------------------------------------------------------
// Event and sub-code constants, each read out of a compare in this cluster.
//---------------------------------------------------------------------------------------------
enum
{

   SS_AREA_DAMAGE_INTERNAL    = SimDamageEvent::Internal,

   SS_AREA_EFFECT_DAMAGE_TYPE = SimDamageEvent::Collision,

   // The two projectile ids applyAreaDamageAndImpulse treats specially.
   SS_PROJECTILE_ARC_SPECIAL  = 0x2b,     // 43
   SS_PROJECTILE_REGION_SPECIAL = 0x2a,   // 42

   SS_MSG_SUBCODE_AREA_DAMAGE = 0x12,


   SS_GHOST_REF_AREA_DAMAGE   = 0x07,

   SS_CHAT_AREA_DAMAGE_ID     = 0x1e,
   SS_CHAT_OBJECT_EVENT_ID    = 0x02
};


//---------------------------------------------------------------------------------------------
// Typed views of the original records this cluster reaches, declared at the original offsets. The
// vehicle is Vehicle (ssVehicleClass.h) and the Damage object is ESDamage (ssDamageCtor.h).
//---------------------------------------------------------------------------------------------

class SSScratchCollisionImage : public SimCollisionImage
{
public:
   Int32 sphereTestsDone;
};


//---------------------------------------------------------------------------------------------
// The float constants of applyAreaDamageAndImpulse.
//---------------------------------------------------------------------------------------------
#define SS_AREA_FF_MULTIPLAYER   0.01f
#define SS_AREA_FF_SINGLEPLAYER  0.1f
#define SS_AREA_ARC_THRESHOLD    25.0f
#define SS_AREA_RAND_SCALE       2.3283064e-10f
#define SS_AREA_RAND_A_FLOOR     0.7f
#define SS_AREA_RAND_B_FLOOR     0.2f
#define SS_AREA_RAND_D_FLOOR     0.5f
#define SS_AREA_RAND_C_FLOOR     0.05f
#define SS_AREA_IMPULSE_SCALE    ( 1.0f / 150.0f )
#define SS_AREA_IMPULSE_CLAMP_SQ 36.0f
#define SS_AREA_IMPULSE_CLAMP    6.0f
#define SS_AREA_ALIGN_FACTOR     10.0f
#define SS_AREA_IMPULSE_MIN_SQ   0.1f
#define SS_AREA_CHAT_PROB_DAMAGE 0.1f
#define SS_AREA_CHAT_PROB_OBJEV  0.2f

const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );


#endif
