// ssVehicleDefClasses.h -- the original vehicle definition classes (the Vehicle's definition member points at one), at their own
// offsets, only the members the recovered routines read.  The tree's VehicleDefinitionCacheEntry
// (ssVehicleDefinition.h) is a logical record at other offsets, so it cannot stand in for them.
//
//   VehicleDefinition  0x188 B  no base; Vector<MountPointDefinition>, Vector<HardPointDefinition>
//                                Vector<ComponentDefinition>, Vector<ConfigurationDefinition>
//   HercDefinition     0x1a8 B  : VehicleDefinition
//   TankDefinition     0x1a8 B  : VehicleDefinition
//   FlyerDefinition    0x244 B  : VehicleDefinition
#ifndef _SSVEHICLEDEFCLASSES_H_
#define _SSVEHICLEDEFCLASSES_H_

#include <types.h>
#include <ssDamage.h>
#include <damage.h>
#include <m_point.h>
#include <tVector.h>
#include <ssVehicleMountRows.h>


// The rows of Vector<ComponentDefinition> and Vector<ConfigurationDefinition> are the damage
// builder's input and are defined with it, in damage.h.


class SSRegionNodeIndexLists;      // the table's body is in ssVehicleDefInline.h: naming VectorPtr<> here emits its 18 members into every includer
extern "C" SSRegionNodeIndexLists *ssVehicleNodeTableNew( Int32 elements );

// The original definition classes. VehicleDefinition (sizeof 0x188, no base),
// HercDefinition (0x1a8), TankDefinition
// (0x1a8) and FlyerDefinition (0x244),
// each ONE base VehicleDefinition at +0. The vtable is the destructor alone.
// A drone is a TankDefinition (newDrone stores the Tank vtable); there is no DroneDefinition
// descriptor.
//
// The constructor is inline in the four creator arms of DatPlugin::consoleCallback (newHerc, newTank
//  newDrone, newFlyer): the VehicleDefinition vtable, the four Vector constructors
// (block size 5), seven stores, then the derived vtable.  The derived classes add only members and a destructor that
// runs ~VehicleDefinition.
class VehicleDefinition
{
public:
   VehicleDefinition();
   virtual ~VehicleDefinition();

   // vptr
   Int32 definitionId;                      // the definition's key (newHerc/newTank/newFlyer/newDrone arg 1; findVehicleDefinition compares it)
   Int32 techMask;   // the tech letter: a 7, c 1, h 2, x 4 (newHerc); newDrone never writes it, newFlyer stores 7
   UInt8 restricted;
   UInt8 pilotable0D;               // creators 1, newDrone 0, vehiclePilotable
   Int32 displayNameTag;                    // hercBase / TankBase / FlyerBase arg 1
   char  tag[ 5 ];
   char  shapeName[ 35 ];    // ..arg 3, the shape name; loadHercShape reads it
   float cockpitOffset[ 3 ];            // hercCpit / TankCpit / FlyerCpit
   Point3F collisionCenter;           // the herc collision sphere's centre: createCollisionImages' second..fourth
                                    //        arguments (three members of the definition)
   float collisionRadius;              // ..and its radius, the first stack argument
   float mass;   // the aggregate-stat seed
   float maxMass;                 // ..arg 5
   float combatValue;
   Int32 techLevel;
   float rcs;                     // ..arg 6 (the last three base arguments land reversed)
   Int32 family;                  // 0 herc, 1 tank and drone, 2 flyer
   float maxPosAcceleration;        // hercPos/TankPos/FlyerPos maxPosAcc; caps engine rate0c
   float maxNegAcceleration;
   float minSpeed;                   // read by the herc task-init
   float maxSpeed; // maxForPosVel/maxFlyVel; caps engine rate04
   float maxReverseSpeed;                   // hercPos / TankPos arg 4
   float minYawVelocity;                     // hercRot / TankRot arg 1, radians
   float steeringRateBase;                     // ..arg 2
   float steeringRateSlope;                     // ..arg 3 less the stored value
   char  aiNames[ 4 ][ 32 ];
                                    //        do NOT clear them (operator new, observedBugs D2 (f)), so before the AI command ran
                                    //        a record holds heap contents here
   UInt8 isArtillery;   // set by the vehicleArtillery console command.  Gate on the OWNER's definition (applyAreaDamageAndImpulse
                                    //       and the type-record byte also tests it).  The
                                    //         setTrackedTarget bridge reads it as a byte
   UInt8 fieryDeath;
   UInt8 translucent;
   float explosionImpulse;
   Vector<MountPointDefinition>     mountPointDefinitions; // count / array
   Vector<HardPointDefinition>      hardPoints;      // count / array
   Vector<ComponentDefinition>      components;
   Vector<ConfigurationDefinition>  configurations;
   UInt8  defaultWeapons[ 12 ];  // the default weapon types, read by the Flyer initialiser
   UInt16 defaultMountables[ 12 ]; // [ mountPointDefinitions.size() ] default mountable codes
   bool   allowed;               // the permission flag buildConnectPacket's vehicle run sends
   SSRegionNodeIndexLists *regionNodeIndices;  // region-key to shape-node-index lists
   SSRegionNodeIndexLists *auxiliaryNodeIndices;       // auxiliary table (initSpawnedVehicle)

};

class HercDefinition  : public VehicleDefinition
{
public:
   float animSpeedFirst;
   float animSpeedSecond;                  // ..arg 2
   float animSpeedThird;                  // ..arg 3
   float animAngle;                // ..arg 4, radians
   float terrainBoxOffsetZ;
   float minToMaxSpeedRatio;
   float minToReverseSpeedRatio;
   Int32 footprintBitmapTag;              // hercFootprint's arg; newHerc stores 0x55d20 / 0x55d22. A BYTE on a tank (same offset).
};

class TankDefinition  : public VehicleDefinition
{
public:
   float rotLimit;                    // TankRot arg 4, radians
   float animSpeedFirst;                  // tankAnim arg 1
   float animSpeedSecond;                  // ..arg 2
   float minToMaxSpeedRatio;
   float minToReverseSpeedRatio;
   float slide;
   Int32 soundId;                  // tankSound arg 1; newTank -1
   UInt8 soundFlag;              // tankSound arg 2; newTank 0
};

// A pod's offset: three floats with no constructor.  The original creator arm builds no array for the four
// of them, so the type cannot be Point3F, whose empty constructor would run once per element.
struct FlyerPodOffset
{
   float x, y, z;
};

class FlyerDefinition : public VehicleDefinition
{
public:
   char    exhaustShapeT[ 32 ];   // an inline name: the first byte tests it, its address is preLoaded (Flyer::onPreLoad)
   char    exhaustShapeNT[ 32 ];
   Int32   podCount;             // how many pods the shape has (at most four): the loops' bound (~Flyer, loadShape)
   FlyerPodOffset podOffsets[ 4 ];   // the per-pod offset added to the pod's mount point
   Int32   startupSound;                // the looping sound the chain starts from
   Int32   shutdownSound;                // the sound the chain ends on
   Int32   flySound;
   Int32   damagedFlySound;
   float   settleExtent;         // half the settle probe box
   float   maxClimbSpeed;           // FlyerPos maxLiftVel: positive upward speed limit
   float   maxFallVelocity;         // FlyerPos maxFallVel: negative vertical-speed floor
   float maxFlightSpeed; // FlyerPos maxFlyVel; bit-copied to the base
   float   speedRange;           // FlyerPos arg6
   float   pitchRate;            // FlyerRot arg1, radians
   float   rollRate;             // FlyerRot arg2
   float   yawRate;              // FlyerRot arg3
   float   liftScale;            // FlyerPos arg2: the scale on the up vector's z
   float   pitchLimit;           // the ground navigation's pitch clamp / scale
   float   rollLimit;
   float   approachRange;        // the first range band's edge; also the range the approach speed is normalised by
   float   secondBandRange;            // the second band's edge
   float   thirdBandRange;            // the third band's edge
};


//---------------------------------------------------------------------------------------------
// The constructor and destructors, as the original image has them.  The derived classes declare NEITHER: their constructors are the
// compiler's (the derived vtable store after the base constructor) and so are their virtual destructors:
// ~VehicleDefinition( this, 0 ) and the deleting tail, no vptr store.
//
// VehicleDefinition::VehicleDefinition is expanded in line in each creator arm: the
// VehicleDefinition vtable, then the four Vector constructors in member order (block size 5 each), then the body's seven
// stores in this order.  The derived constructors are the final vtable store and the arm's own stores.
// ~VehicleDefinition deletes the two Vector<int>* tables when present, then the four lists in reverse
// order (each ~Vector<> called with flag 2).  The derived destructors are
// ~VehicleDefinition( this, 0 ) and the deleting-destructor tail.
//---------------------------------------------------------------------------------------------
inline VehicleDefinition::VehicleDefinition()
{
   // stable build: no flyer command sets the radius, so a flyer's was leftover heap bytes; the drop point
   // placement (esDropPointGroup.cpp) read it as a height, and a large one put a Banshee outside the world and ended the
   // server (retail 1.000 0x57a1fe, dump R-064). hercColl and TankColl overwrite all four.
   collisionCenter[ 0 ] = collisionCenter[ 1 ] = collisionCenter[ 2 ] = 0.0f;
   collisionRadius = 0.0f;
#line 167
   allowed = 1;
   regionNodeIndices = 0;
   auxiliaryNodeIndices = 0;
   restricted = 0;
   translucent = 0;
   pilotable0D = 1;
   isArtillery = 0;
}

// ~VehicleDefinition is defined in ssDatPlugin.cpp: its body deletes the two Vector<int> tables, and naming that
// complete type here changes which Vector<long> members every includer instantiates.


// findVehicleDefinition: the first definition in the all-chassis registry whose key matches,
// or null (ssDatPlugin.cpp).  The registry holds every definition the four creator arms of DatPlugin made.
extern "C" VehicleDefinition *ssVehicleDefRecord( Int32 id );
// (The registry itself, `VectorPtr<VehicleDefinition *> gSsVehicleDefinitions`, is declared by the
// files that read it: naming that template-id here would make every includer instantiate it, which changes unrelated code.)

#endif
