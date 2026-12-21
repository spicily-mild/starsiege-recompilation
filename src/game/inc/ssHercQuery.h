#ifndef _SSHERCQUERY_H_
#define _SSHERCQUERY_H_

class Vehicle;
class Herc;

#include <FearDcl.h>
#include <sim.h>
#include <simBase.h>
#include <ts_shapeInst.h>

//
// ssHercQuery.h -- the Herc's processQuery slot and the
// query answerers shared with Vehicle: the query type tags, the original query records and the
// constants the answerers compare against.
//
// The tags 0x400..0x406 are the engine's own (inc/simEvDcl.h, SimTypeRange == 0x400); 0x492..0x495
// are Starsiege's. A TMat3F is 52 bytes, so the position of a node record sits 0x28 in.
//

// The query type tags this slot dispatches on.
enum
{
   SS_QUERY_OBJECT_TRANSFORM = 0x401,   // SimObjectTransformQueryType
   SS_QUERY_WEAPON_ARRAY = 0x492,   // Starsiege's own; forwarded to the weapon array's slot 9
   SS_QUERY_VEHICLE_STATE        = 0x493,   // Starsiege's own; Vehicle::processQuery -> fills SSVehicleStateQuery
   SS_QUERY_TARGET       = 0x494,   // Starsiege's own; Vehicle::processQuery -> fills SSTargetQueryReply
   SS_QUERY_MOUNT_NODE   = 0x495    // Starsiege's own; Herc -> node position, Vehicle -> copy of the record
};

// The vehicle's state word bit 0 is SS_VEHICLE_STATE_LOCALLY_OWNED (inc/ssVehicleClass.h): the transform
// answerer returns the eye transform instead of the world transform when it is set.

// 0x401.  inc/simEv.h's SimObjectTransformQuery.
struct SSObjectTransformQuery
{
   Int32   type;                 // SS_QUERY_OBJECT_TRANSFORM
   TMat3F  tmat;
   float   centerOffset[ 3 ];    // Point3F
};

// 0x495.  A Starsiege record: the first two fields are the SimObjectTransformQuery ones.
struct SSMountNodeQuery
{
   Int32   type;                 // SS_QUERY_MOUNT_NODE
   TMat3F  tmat;
   float   linearVelocity[ 3 ];  // from the vehicle's linear velocity
   float   angularVelocity[ 3 ];        // from the vehicle's aVelocity
   Point3F nodePosition;          // from the vehicle's node position, then overwritten with the reference
                                 //        node's world position; in the other arm only a single component has 0.0f added
};

// The 0x493 record.  No Dynamix struct matches it.
struct SSVehicleStateQuery
{
   Int32   type;
   Int32   objectType;           // SimObject::type, copied whole
   UInt8   teamMask;
   float   signatureWeight;              // armorDefinitionFloat + the definition's signature weight
   float   ecmScale;              // the ECM sub-object's float, if it is installed
   float   diffuserScale;              // the diffuser sub-object's float, if it is installed
   BitSet32 flags;               // built bit by bit; see SS_STATEQ_*
};

// The 0x493 flag word, bit by bit, in the order the original code writes them.
enum
{
   SS_STATEQ_NOT_REACTOR_LATCHED = 0x0001,  // set when the reactor-latched status bit is clear
   SS_STATEQ_SHORT_MOVE  = 0x0004,  // set when |velocity|^2 < 1e-12f; this arm skips bits 0x08 and 0x10
                                    // rather than clearing them
   SS_STATEQ_LEN_LT_5_5  = 0x0008,  // |velocity| < 5.5f
   SS_STATEQ_LEN_GE_5_5  = 0x0010,  // the complement of the bit above, computed by re-reading it
   SS_STATEQ_ACTIVE_RADAR     = 0x0020,  // the active radar status bit
   SS_STATEQ_CLOAKED     = 0x0040,  // the cloaked status bit
   SS_STATEQ_STATUS_BIT12     = 0x0080,  // status bit 12; overwritten with 1 afterwards if the ECM
                                    // sub-object is installed (the last write wins)
   SS_STATEQ_SHIELD_ENABLED    = 0x0100,  // the shield enabled flag is set
   SS_STATEQ_DIFFUSER    = 0x0200,  // set when the diffuser sub-object is installed
   SS_STATEQ_HIGHLIGHTED    = 0x0400   // the highlighted flag is set
};

// The two float literals of the 0x493 answerer: the first is compared against the square of the
// length, the second against the length itself.
#define SS_STATEQ_LENSQ_EPSILON   1e-12f
#define SS_STATEQ_LEN_THRESHOLD   5.5f

// The 0x494 target record (answerer), read by setTrackedTarget. inc/ssDamageState.h's
// compact SSTargetQuery is a separate helper input, not an overlay of this object.
class SSTargetQueryReply : public SimQuery
{
public:
   union
   {
      Int32 objectType;          // written as one dword
      struct
      {
         UInt8 stateDisplayFlags; // bit 0x20 -> the state display tag
         UInt8 teamDisplayFlags;  // bit 0x02 -> the team display tag
         UInt8 objectTypeHighBytes[ 2 ];
      } objectTypeBytes;
   };
   UInt8   teamMask;
   Int32   ownerClientId;
   Int32   definitionBase;       // from the vehicle's definition
   const char *displayText;      // setTrackedTarget consumes this as its fallback display name
   TS::ShapeInstance *shapeInstance; // the typed base of the constructed ES instance
   TS::ShapeInstance::Thread *animationThread; // the vehicle's animation slot
};


// A global float the camera answerer uses as a far-plane override when it is greater
// than 0.0f. Its initialiser is -1.0f, "unset", so the default path is the 1e7f literal.
extern float gSSCameraFarPlaneOverride;
#define SS_CAMERA_FAR_PLANE_DEFAULT   1e7f
#define SS_CAMERA_NEAR_PLANE_ON       0.4f
#define SS_CAMERA_NEAR_PLANE_OFF      1.0f      // this arm is dead

// The two epsilons of the tick, doubles narrowed to float before the call (a float store to the stack)
// to takeTimeSliceIfElapsed, so the value that arrives is the float nearest the double.
#define SS_EPS_FLAG_SET     1e-06
#define SS_EPS_FLAG_CLEAR   0.01


// Vehicle's answer to the 0x495 query; the velocity slot receives the vehicle's linear velocity.

// fills the 0x493 record (Vehicle::fillStateQueryReply, inc/ssVehicleClass.h) and
// another, the 0x494 record; the latter answers the target query, not a collision query.


#endif
