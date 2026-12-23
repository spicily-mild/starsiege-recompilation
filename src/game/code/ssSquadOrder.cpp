#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssVehicleOrder.h>
#include <turret.h>


// Already in the image (build/link/rebuilt.map), declared here with their tree signatures.
struct SSHcSetTargetOps;
struct SSHcSetTargetInputs;
struct SSSetTargetActions;

// The vehicle's order list is the typed member Vehicle::orderList.
typedef VectorPtr<Vehicle::Order *> SSOrderList;

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
// The global object vector the console callbacks push the objects they looked up onto (localNavIgnoreObject
// and localNavIgnoreEverything); its appender is Vector<>::push_back. The rebuild's stand-in is the POD
// SSAiGlobalObjectVector (aiManeuverFiring.cpp defines it, because a real Vector global would run a
// constructor the image does not have), so this file, which never includes that POD's header, declares
// the same symbol with the type it has in the original source.
extern VectorPtr<SimObject *> gSSAiTrackedObjects;

// Which count names the formation: -1 for an untargetable object, the attacker count for a vehicle,
// the tracked-object count for a static shape, else 0. Each test is BitSet32::test on a copy of the
// type word, which is re-read for each test.
//@WRITTEN 0x004bf018 getAttachmentTargetId
Int32 getAttachmentTargetId( SimObject *target )
{
   SimObject *obj = target;
   if( !obj->getType().test( SSTargetableObjectType ) )
      return -1;
   if( obj->getType().test( SimVehicleObjectType ) )
      return ( (Vehicle *) obj )->touchList.size();
   if( obj->getType().test( SSStaticShapeObjectType ) )
      return ( (StaticShape *) obj )->m_trackedObjects.size();
   return 0;
}

//=============================================================================================
// The task controller.
//=============================================================================================



