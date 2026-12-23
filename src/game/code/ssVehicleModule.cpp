// ssVehicleModule.cpp: the Vehicle module as one unit. Its code starts with the header
// statics, then the chat wrappers, and its data is the statics followed by the string pool; the
// vtables that follow are emitted by the classes' own units. Every function is here, in address order: Vehicle's
// constructor, destructor and lifecycle, onAdd, processEvent, the in-game command handler, the
// trigger, sensor-contact, targeting, loadout, part-detach, ghost-pack, script and chat functions.
//
// It is one unit because the original's string pool holds each function's literals in the order of
// its code. Left out: Order::accept, whose out-of-line push_back thunk comes out
// right only in its own unit (ssSquadOrder.cpp), and the compiler-generated destructors and Vector
// instances that close the module. The header statics of ssSubsystemQueries.h .. ssRunTimer.h and
// ssChatFlood.h lead (armour first). For Vehicle::explode read inc/ssExplode.h first.
#include <grdFile.h>
#include <ssAngles.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssChatFlood.h>
#include <ssSubsystemStateFlags.h>
#include <ssExplode.h>
#include <vehicleRenderImage.h>
#include <ssActionCoordinator.h>
#include <ssGroundLightLevel.h>
#include <ssCampaignSquadState.h>
#include <herc.h>
#include <simGame.h>
#include <ssLocoTerrain.h>
#include <ssTeamRelation.h>
#include <ssHercQuery.h>
#include <ssVehicleOrder.h>
#include <weaponArray.h>
#include <simCameraOrbit.h>
#include <ssVehicleDefInline.h>
#include <triggerCommand.h>
#include "FearPlayerPSC.h"
#include <ssPlayerRep.h>
#include <netGhostManager.h>
#include <BayesNet.h>
#include <ssDeathPredicate.h>
#include <ssAiManeuver.h>
#include <ssHudManager.h>
#include <simTerrain.h>
#include <staticBase.h>
#include <ssTeamBalance.h>
#include <chatScheduler.h>
#include <esNavMarkerInline.h>
#include <applyLoadoutSlot.h>
#include <ssPartDestruction.h>
#include <simPreLoadManager.h>
#include <simDropPoint.h>
#include <esDropPointGroup.h>
#include <ssSubsysSensor.h>
#include <projectile.h>
#include <ssAreaDetach.h>
#include <ssVehicleImpactDir.h>
#include <ssMissionStatistics.h>
#include <partDetach.h>
#include <ssSensorNet.h>
#include <ssTickTargetGate.h>
#include <simLightGrp.h>
#include <simSetIterator.h>
#include <forceScopeHandler.h>
#include <oneShotScoper.h>
#include <ssMountGroup.h>
#include <ssRandomScale.h>
#include <aiBayesNet.h>
#if STARSIEGE_VERSION >= 1004
#include <netCSDelegate.h>      // updateArtilleryState's kick
#endif

extern OneShotScoperList gOneShotScopers;   // oneShotScoper.cpp

using namespace SSVehicleImpactDirLayout;
using namespace SSMountGroupLayout;


#define SS_SN_ON_SERVER( v ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == (v)->getManager() )
class Reactor;
// computeAimSolutionInLocalSpace's immediates (inc/ssAimTracking.h's SSAimTrackingConst, whose const floats would put
// header data at the start of this module's _DATA).
enum
{
   kManagerTypeId = 0x800,
   kQuantizeBy    = 2000,
   kInterceptMode = 2,                  // solveInterceptPoint's 6th arg
   kBuiltMatFlags = 3                   // Matrix_HasRotation | Matrix_HasTranslation, inc/m_mat3.h:44
};
Int32 findNextVisibleMarker( Int32 current, UInt8 team, SimManager *manager );
Int32 findPrevVisibleMarker( Int32 current, UInt8 team, SimManager *manager );
void clearGlobalObjectVector( void );
const char  *describeLoadoutItemTag( UInt32 typeBit );
// The same body with the opposite sense: both teams set and NOT hostile.
static inline bool maskTeamsAllied( UInt8 aMask, UInt8 bMask )
{
   if( !aMask || !bMask )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( aMask ) ] & bMask ) == 0;
}
extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
class Vehicle;
class Herc;
class SSWeaponTypeDefinition;
class ActionCoordinator;
ActionCoordinator *findHudObject( SimManager *manager );
extern UInt8 gSSEditEventStateCopy;
extern UInt8 gSSSuspended;
#define SS_TICK_ON_SERVER( v ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == (SimManager *) ( v )->getManager() )

class SSHEWarpMovementToEventTransformEv : public SimEvent      // 0x405 / 0x446: a SimEvent carrying a TMat3F
{
public:
   TMat3F transform;
};

class SSWeaponTypeDefinition;
class Herc;
class Vehicle;
extern const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );
#define kCameraLockFocus "$camera::lockFocus"
#define kSimCanvas "simCanvas"
#define kGuiLoadMapView "guiLoad(\"MapView.gui\");"
#define kClientInMapView "$Client::InMapView"
#define kSquadmate1 "PlayerSquad\\squadmate1"
#define kSquadmate2 "PlayerSquad\\squadmate2"
#define kSquadmate3 "PlayerSquad\\squadmate3"
#define kSquadmateFmt "PlayerSquad\\squadmate%i"
#define kZero          0.0f
#define kQuarter       0.25f
#define kZoomBase      0.6f
#define kTriggerRadius 1500.0f

static inline void orderSquadmate( SimManager *manager, const char *name, float a, float b )
{
   SimObject *obj = manager->findObject( name );
   if( obj )
      ( (Vehicle *) obj )->maybePostRandomChatMessage( 0, 2, a, b, 0 );
}

// The "installed and undamaged" gates below are inlines in the original body ("blocked"
// materialised in a register and tested): entry absent, or its destroyed byte
// (Damage::Component::queued) set.
static inline bool scaledRecordBlocked( SSScaledRecord *rec )
{
   return rec->damageEntry == 0 || rec->damageEntry->queued != 0;
}

static inline bool turboRecordBlocked( SSTurbineBoostRecord *rec )
{
   return rec->damageEntry == 0 || rec->damageEntry->queued != 0;
}

static inline bool enabledRecordBlocked( SSEnabledRecord *rec )
{
   return rec->damageEntry == 0 || rec->damageEntry->queued != 0;
}

// "installed and undamaged": the component is bound, its Damage entry exists and is not destroyed.
static inline bool computerOnline( SSComputerRecord *rec )
{
   return rec->typeRow != 0 && rec->damageEntry != 0 && rec->damageEntry->queued == 0;
}

static inline float scanRecordLevel( SSComputerRecord *rec )
{
   if( computerOnline( rec ) )
      return rec->damageEntry->curHits * rec->invMaxHits;
   return kZero;
}


static const Int32 kOnAddFirstClientStream  = 0x801;              // 2049, the first client's
                                                                  //   PacketStream on the server
static const Int32 kOnAddPscObjectId        = PlayerPSCId;        // 0x27c (636), as in the original
static const int   kOnAddIdRadix            = 10;
#define kOnAddLightRange 9.0f
#define kOnAddSaveGameMsgDelay 0.5f
static const int   kOnAddSaveGameMessage    = 0x16;
inline void Vehicle::setOwnerPsc( PlayerPacketStreamClient *psc ) { ownerPsc = psc; psc->ssSetControlObject( this ); }

extern Random ssAreaRandom;

#define SS_AREA_RAND_A_SPAN  0.100000024f
#define SS_AREA_RAND_B_SPAN  0.3f
#define SS_AREA_RAND_D_SPAN  0.5f
#define SS_AREA_RAND_C_SPAN  0.05f


// The inlined distance of getUpdatePriority: a copy of a, b subtracted in place, measured with the
// approximate m_Point3F_lenf.
static inline float pointDistf( const Point3F *a, const Point3F *b )
{
   Point3F t = *a;
   t -= *b;
   return t.lenf();
}

// The module's statics, in the original order.
UInt8 gSSEditEventState = 0;                // never cleared by the script resolver; written by the 0x419 edit event
float ssVehicleShapeDetailScale = 1.0f;
float ssVehicleShadowRenderFactor = 1.0f;
UInt8 ssPrefBackturnReversed = 0;               // zero before any preference file is read
bool  gSquawkEnabled = true;                    // the squawkEnabled console command
BYTE  gSquawkChatEnabled = 1;
#if STARSIEGE_VERSION >= 1004
// 1.004: set while a pilot's death runs the part destruction walk, so resolveCurrentTargetId
// credits the last attacker even when it is on an allied team.
bool  ssCreditAlliedAttacker = false;
#endif
Int32 gSsScopeFrame = 0;                        // incremented once per scope pass; stamped into every scoped vehicle

// The module's globals with constructors, in definition order: the static initialiser builds them in this order, then
// the static below, and the exit routine destroys the registry.
Random ssGameRandom;
VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;            // the all-chassis registry, block size 5
Random ssAreaRandom;

// The per-slot list lengths Vehicle::inspectWrite publishes for Vehicle::inspectRead to skip by.
// Twelve slots: the slot bound clearInvalidLoadoutSlots walks.
Int32 ssInspectSlotListLen[ 12 ];

// Set by the static initializer; read by getUpdatePriority.
Int32 gSSVehicleUpdateRange = m_sqrt( 3.0f ) * 1200.0f;

UInt8 gHudPrefsTwoMountModeToggled = 0;

// The two chooser tables: arrays of inc/SimPartDebris.h's
// SimDebrisPartInfo, every record's sixth slot pointing at ssVehicleShapeDetailScale (1.0f, shared
// by all ten records). The secondary table has four records because the two abut; the primary
// ends where string data begins, giving six. Both end in a catch-all whose radius
// is 1e10, as SimPartDebris.h requires.

SimDebrisPartInfo ssExplodeChooserSecondary[ 4 ] =
{
   // id            mass     radius     p       detailScaleMin  shapeDetailScale
   { 0x0005dfecL,   150.0f,      5.0f,  0.10f,  0.5f,  &ssVehicleShapeDetailScale },
   { 0x0005dfe9L,   150.0f,      5.0f,  1.00f,  0.5f,  &ssVehicleShapeDetailScale },
   { 0x0005dfeaL,   400.0f,     20.0f,  1.00f,  1.0f,  &ssVehicleShapeDetailScale },
   { 0x0005dfebL,   500.0f,      1e10f, 1.00f,  1.0f,  &ssVehicleShapeDetailScale }
};

SimDebrisPartInfo ssExplodeChooserPrimary[ 6 ] =
{
   { 0x0005dff4L,   150.0f,      5.0f,  0.00f,  0.5f,  &ssVehicleShapeDetailScale },
   { 0x0005dff1L,   150.0f,      5.0f,  0.50f,  0.5f,  &ssVehicleShapeDetailScale },
   { 0x0005dfe9L,   150.0f,      5.0f,  1.00f,  0.5f,  &ssVehicleShapeDetailScale },
   { 0x0005dff2L,   400.0f,     20.0f,  0.50f,  1.0f,  &ssVehicleShapeDetailScale },
   { 0x0005dfeaL,   400.0f,     20.0f,  1.00f,  1.0f,  &ssVehicleShapeDetailScale },
   { 0x0005dff3L,   500.0f,      1e10f, 1.00f,  1.0f,  &ssVehicleShapeDetailScale }
};

// The all-chassis registry's first record whose key matches. The registry is the
// global Vector; the original loop dereferences each record without a null guard.
//@WRITTEN 0x00468654 ssVehicleDefRecord
extern "C" VehicleDefinition *ssVehicleDefRecord( Int32 in_id )
{
   for( Int32 i = 0; i < gSsVehicleDefinitions.size(); i++ )
      if( gSsVehicleDefinitions[ i ]->definitionId == in_id )
         return gSsVehicleDefinitions[ i ];
   return 0;
}

//@WRITTEN 0x0046868c Vehicle::Vehicle
Vehicle::Vehicle()
 : SimMovement()
{
   // The members are constructed in declaration order, which is increasing offset order, as the
   // original constructor calls them; the body constructs none. The three flag sets
   // (commandFlags, statusFlags, vehicleStateFlags) and orderFlags are zeroed again by the body.

   // The scalar run, in the original order.
   this->taskController = 0;                                 // the AI task owner
   highlightLight     = 0;
   this->ghostParent = 0;
   this->controlAxes[ 0 ] = 0;                                 // the four control axes
   this->controlAxes[ 1 ] = 0;
   this->controlAxes[ 2 ] = 0;
   this->controlAxes[ 3 ] = 0;
   this->mountRecords = 0;
   this->scopeFrameStamp = 0;
   ownerPsc          = 0;
   this->inDemoPlayback = 0;
   this->demoRecordingActive = 0;
   this->isCampaignSquadMate = 0;
   this->initStateDone = 0;

   // The "already destroyed" latch, a full dword.
   destructionState = 0;

   commandFlags      = 0;                                      // the second of each pair (the first is BitSet32's constructor)
   statusFlags     = 0;
   vehicleStateFlags = 0;
   this->idString[ 0 ] = 0;                                 // the id string _itoa fills
   vehicleDefinition = 0;
   this->reservedFlagByte = 0;

   // The owner: -1 is the original value; onAdd's adoption arm reads it, and the spawn path stores
   // the client id before registration.
   ownerClientId = -1;
   weaponArray       = 0;
   this->regionSoundIds = 0;
   lockToneSfxHandle   = 0;
   previewMode = 0;                                    // gates onAdd's binding
   team           = 1;
   dropPointIndex   = NoDropPoint;
   scopeRange = 0.6f;
   this->scopeEasing = 0;
   aimAngles.set( 0.0f, 0.0f, 0.0f );
#if STARSIEGE_VERSION >= 1004
   // 1.004: each limit a tenth of a degree inside, in float arithmetic.
   aimLimits.set( 59.9f * float( M_PI ) / 180.0f, 0.0f, 49.9f * float( M_PI ) / 180.0f );
   weaponAimAngles.set( 0.0f, 0.0f, 0.0f );
   aimLimitsFull.set( 74.9f * float( M_PI ) / 180.0f, 0.0f, 59.9f * float( M_PI ) / 180.0f );
#else
   aimLimits.set( float( M_PI / 3.0 ), 0.0f, float( M_PI * 50.0 / 180.0 ) );   // pi/3, 50 deg (exact: 0x3f860a92, 0x3f5f66f3)
   weaponAimAngles.set( 0.0f, 0.0f, 0.0f );
   aimLimitsFull.set( float( M_PI * 75.0 / 180.0 ), 0.0f, float( M_PI / 3.0 ) );   // 75 deg, pi/3
#endif
   this->aimSolutionEnabled = 0;
   this->sensorRefreshPending = 0;
   this->hudAttached = 0;
   viewShakeOffset.set( 0.0f, 0.0f, 0.0f );
   impactDirection.set( 0.0f, 0.0f, 0.0f );
   esShapeInstance = 0;
   this->clientRenderImage = 0;

   // TMat3F::identity() on the published transform, then the identical sequence on a second.
   publishedTransform.identity();

   eyeTransform.identity();
   cockpitPoint.set( 0.0f, 0.0f, 0.0f );

   skinName  = 0;
   this->regionRecord = 0;                                 // the pilot damage entry
   this->electroHull = 0;
   this->laserTargeting = 0;
   this->fieldStabilizer = 0;
   this->lifeSupport = 0;
   this->lastAttackerId = 0;
   regionPoint.set( 0.0f, 0.0f, 0.0f );

   // trackedTarget is the holder ssSetSubsystemSinkAndSource hands to the enable record; a
   // reader null-tests it and otherwise dereferences it, so it must start null. Store order is
   // original: trackedTarget, confirmedTarget, targetDisplayName, then reservedTargetWord.
   this->trackedTarget = 0;
   this->confirmedTarget = 0;
   this->targetDisplayName = 0;
   this->reservedTargetWord = 0;
   this->orderTargetMarkerId = -1;
   throttleScale   = 1.0f;
   this->terrainObject = 0;
   navMarker      = 0;
   // stable build: the nav-marker one-shot pair starts defined. Stock 1.004 never set it here, so
   // the first packVehicleState sent a leftover byte as the flag (and leftover floats); the server
   // ignores them without NAV_MARKER_REQUEST. Same bits on the wire, now false and (0,0).
   navMarkerPending = false;
   navMarkerAt.set( 0.0f, 0.0f );
#line 354
   this->destroyedPartCodes = 0;
   this->lockReportSource = 0;
   inHighlightSet = 0;
   showDisplayNameToHostileViewers = 0;
   this->lockReportLatch = 0;
   this->bestTargetScore   = 0.0f;
   this->netRetreat   = 0.0f;
   this->reservedAiFloat = 1.0f;
   this->aimSolveMode = SS_AI_AIM_BODY;
   this->gaitMode = 1;
   this->formationIndex = 0;
   this->formationTargetId = 0;
   this->formationSlot = 0;
   orderFlags       = 0;                                    // (then the bit below)

   // The four bitfield assignments, each through a reloaded pointer. Bit 0 stays clear.
   orderFlags.set( 0x200, true );
   vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, true );
   vehicleStateFlags.set( SS_VEHICLE_STATE_SELECTION_TRACKED, true );
   vehicleStateFlags.set( SS_VEHICLE_STATE_POWER_ON_AT_STARTUP, true );

   // Five reserved Point3Fs, each zeroed inline.
   reservedPoints[ 0 ].set( 0.0f, 0.0f, 0.0f );
   reservedPoints[ 1 ].set( 0.0f, 0.0f, 0.0f );
   reservedPoints[ 2 ].set( 0.0f, 0.0f, 0.0f );
   reservedPoints[ 3 ].set( 0.0f, 0.0f, 0.0f );
   reservedPoints[ 4 ].set( 0.0f, 0.0f, 0.0f );
   aimConvergencePoint.set( 0.0f, 0.0f, 0.0f );
   mountState.mountedTypeMask = 0;
   this->scriptNamesStale = 1;
   objName        = 0;

   // The script-name slots (~Vehicle delete[]s each). The slot is written by neither
   // the constructor nor the destructor.
   this->scriptOnAdd = 0;
   this->scriptOnAttacked = 0;
   this->scriptOnEnabled = 0;
   this->scriptOnDisabled = 0;
   this->scriptOnDestroyed = 0;
   this->scriptOnArrived = 0;
   this->scriptOnNewLeader = 0;
   this->scriptOnNewTarget = 0;
   this->scriptOnScan = 0;
   this->scriptOnSpot = 0;
   this->scriptOnTargeted = 0;
   this->scriptOnMessage = 0;
   this->pilotSkillNet = 0;
   this->detectionNet = 0;
   this->aggressionNet = 0;
   this->scriptOnAction = 0;

   memset( this->mountState.mountCodeBytes, 0, 0x18 );

   // One sixteen-byte clear over the three stats and addedMass.
   memset( &totalMass, 0, 0x10 );

   this->esDamageRecord.setArmorRecord( &this->armorRecord );     // an inline setter: the argument is spilled and reloaded
   ammoPack    = 0;
   this->lockWarningArmed = 0;
   this->missileLockDeadline = 1e31f;
   ecmRecord.setOwner( this );                   // inline setter
   thermalRecord.setOwner( this );
   this->altVelocity.active = 0;
   this->altVelocity.velocity.set( 0.0f, 0.0f, 0.0f );
   this->altVelocity.lastProgressTime = 0.0f;

   this->artilleryAmmoWarned = 0;
   this->displayOnly = 0;
   this->nameTagEnabled = false;
   aiProfileId   = 0;
   createDisplayName = 0;
   pilotRecord = 0;
   vehicleFileName  = 0;

   statusFlags.set( SS_VEHICLE_STATUS_RADAR_VISIBLE, true );

   // Five Timer::reset on the Timers built above, in the original (non-numeric) order.
   eventChatterTimer.reset();
   damageChatterTimer.reset();
   chatterTimer.reset();
   lockWarnTimer.reset();
   reservedTimer.reset();

   // The game generator is reseeded by every Vehicle. The two chatter periods are Darkstar's
   // inline Random::getFloat( min, max ): the pool constant is its `min`, the local its `range`
   // (the same draw as loadVehicleAiAndAmbient's).
   ssGameRandom.setSeed( (unsigned int) GetTickCount() );
   noTargetChatterPeriod = ssGameRandom.getFloat( 30.0f, 60.0f );
   hasTargetChatterPeriod = ssGameRandom.getFloat( 15.0f, 30.0f );

   // runGuardedCallback's re-entry byte (it returns while it is set).
   inOrderCallback = 0;
   this->zigzag   = 0.0f;
   this->chatterAllowed = 1;
   this->hudSpeedScaleCached = 0;
   this->hudSpeedScaleBits = 0;

   // definitionId is not written here: the Vehicle constructor never stores it (the Herc's
   // writes -1), so a bare Vehicle leaves it uninitialised, as in the original. Also not written here,
   // on purpose: initSpawnedVehicle and the Herc's resetVehicleMovementState.
}

// Vehicle::~Vehicle. The original Herc, Tank and Flyer destructors
// each end in a call to this one.
//@WRITTEN 0x00468f80 Vehicle::~Vehicle
Vehicle::~Vehicle()
{
   operator delete( taskController );
   taskController = 0;

   // The four control axes Vehicle::onAdd allocates: scalar operator delete, no destructor call
   // (the embedded Timer has none), then nulled, in axis order.
   operator delete( controlAxes[ 0 ] );
   controlAxes[ 0 ] = 0;
   operator delete( controlAxes[ 1 ] );
   controlAxes[ 1 ] = 0;
   operator delete( controlAxes[ 2 ] );
   controlAxes[ 2 ] = 0;
   operator delete( controlAxes[ 3 ] );
   controlAxes[ 3 ] = 0;

   delete clientRenderImage;                         // virtual deleting dtor (flags 3)
   clientRenderImage = 0;
   delete [] vehicleFileName;
   vehicleFileName = 0;
   delete [] createDisplayName;
   createDisplayName = 0;
   // The fourteen owned strings, freed in this order and not nulled.
   delete [] objName;
   delete [] scriptOnAdd;
   delete [] scriptOnAttacked;
   delete [] scriptOnEnabled;
   delete [] scriptOnDisabled;
   delete [] scriptOnDestroyed;
   delete [] scriptOnArrived;
   delete [] scriptOnScan;
   delete [] scriptOnSpot;
   delete [] scriptOnNewLeader;
   delete [] scriptOnNewTarget;
   delete [] scriptOnTargeted;
   delete [] scriptOnMessage;
   delete [] scriptOnAction;

   delete detectionNet;                                             // ~BayesNetInstance, no null test, field not nulled
   delete pilotSkillNet;
   delete aggressionNet;

   delete weaponArray;                                              // null-tested, vtbl (3); field NOT nulled

   // The per-mount state array (initSpawnedVehicle makes it). The pointer is tested once; the loop
   // bound is re-read from the definition on every pass and the definition is not null-tested.
   if( mountRecords )
   {
      for( Int32 i = 0; i < vehicleDefinition->hardPoints.size(); i++ )
      {
         delete mountRecords[ i ].targetingBayesNet;                         // deleting dtor, flags 3, null-safe
         mountRecords[ i ].targetingBayesNet = 0;
      }
      delete [] mountRecords;
      mountRecords = 0;
   }

   // Each attached order is released with the scalar operator delete (no destructor call), last
   // first, then popped; the vector itself is destroyed with the other members below.
   while( orderList.size() )
   {
      operator delete( orderList.last() );
      orderList.pop_back();
   }
   // The members are destroyed after this body in the reverse of the order the constructor built
   // them, which the compiler emits (they are declared in that order in inc/ssVehicleClass.h),
   // then ~SimMovement.
}

//@WRITTEN 0x004692e8 loadPersistentChecked
Persistent::Base *loadPersistentChecked(StreamIO &stream)
{
   Persistent::Base::Error err;
   Persistent::Base *obj = Persistent::Base::load(stream, &err);
   Vehicle *vehicle = dynamic_cast<Vehicle *>(obj);
   if(!vehicle || err)
   {
      if(obj)
         delete obj;
      return NULL;
   }
   return vehicle;
}

//@WRITTEN 0x00469334 loadPersistentFromMemory
Persistent::Base *loadPersistentFromMemory(unsigned long size, void *memory)
{
   MemRWStream stream(size, memory);
   return loadPersistentChecked(stream);
}

//@WRITTEN 0x0046935c loadVehicleDefinition
Vehicle *loadVehicleDefinition(const char *name, SimManager *manager)
{
   Vehicle *vehicle = NULL;

   if(strlen(name) > 0)
   {
      char path[256];
      Persistent::Base::Error err;

      sprintf(path, "vehicles\\%s", name);
      Persistent::Base *obj = Persistent::Base::fileLoad(path, &err);
      vehicle = dynamic_cast<Vehicle *>(obj);
      if(!vehicle || err)
      {
         if(obj)
            delete obj;

         sprintf(path, "training\\%s", name);
         obj = Persistent::Base::fileLoad(path, &err);
         vehicle = dynamic_cast<Vehicle *>(obj);
         if(!vehicle || err)
         {
            if(obj)
               delete obj;

            vehicle = NULL;
            ResourceManager *rm = SimResource::get(manager);
            if(rm)
            {
               void *memory = rm->lock(path);
               if(memory)
                  vehicle = static_cast<Vehicle *>(loadPersistentFromMemory(rm->getSize(name), memory));
            }
         }
      }
   }
   return vehicle;
}

// Vehicle::getVehicleDefinition. Totals the mass, combat value and tech level from
// the added mass, the vehicle definition, the loadout sums and the weapon array's part-type walks,
// then binds the two subsystems. Everything is skipped when the definition id is not positive.
// The sums accumulate, and each max re-evaluates its right-hand side for the store, so each walk
// runs twice. A miss in the registry lookup reads through NULL as in the original.
//@WRITTEN 0x0046948c Vehicle::getVehicleDefinition
void Vehicle::getVehicleDefinition()
{
   totalMass = addedMass;
   totalCombatValue = 0.0f;
   techLevel = 0;

   if( definitionId <= 0 )
      return;

   totalMass = ( (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) )->mass + totalMass;
   totalCombatValue = ( (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) )->combatValue + totalCombatValue;
   techLevel = ( ( (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) )->techLevel > techLevel )
                 ? ( (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) )->techLevel
                 : techLevel;

   totalMass = loadoutScaledSum() + totalMass;
   totalCombatValue = loadoutFlatSum() + totalCombatValue;
   techLevel = ( loadoutMaxAgg() > techLevel )
                 ? loadoutMaxAgg() : techLevel;

   if( weaponArray )
   {
      totalMass = weaponArray->sumPartMass() + totalMass;
      totalCombatValue = weaponArray->sumPartCombatValue() + totalCombatValue;
      techLevel = ( weaponArray->maxPartTypeTechLevel() > techLevel )
                    ? weaponArray->maxPartTypeTechLevel() : techLevel;
   }

   subsystemRates.bindSubsystemDefinition( totalMass,
                                       (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) );
   cloakRecord.bindSubsystemDefinition( totalMass,
                              (const VehicleDefinition *) ssVehicleDefRecord( definitionId ) );
}

//@WRITTEN 0x0046960c Vehicle::spawnIntoWorld
void Vehicle::spawnIntoWorld()
{
   subsystemDrainLevel = 0.0f;
   latchedFlagByte = 1;                        // a BYTE in the original code, and a UInt8 here
   reservedSpawnId = -1;
   destructionRegionId = -1;
   cockpitNodeIndex = NoCockpit;
   cockpitDetailIndex = NoCockpit;

   // That virtual is the cockpit-node setup, not the damage-region table build,
   // which is the next slot, called later. It runs initCockpitNodes, which chooses the fallback
   // transform index, then finds the "cam" (else "camera") node and detail in the shape. Keep this
   // first call even though spawnIntoWorld dispatches the same slot again; both are in the
   // original path.
   initializeCockpitNodes();

   // Applies the loadout to every mount: the stores land on the weapon array (the loadout), which
   // keeps the damage record, the reactor state and the vehicle id, binds each mount to its shape
   // node, and applies the weapon loadout (which appends the weapon damage entries). The original
   // call has no null test; registered vehicles constructed the array.
   weaponArray->applyLoadoutToAllMounts(
                                         esShapeInstance,
                                         &esDamageRecord,
                                         (Int32) getId(),
                                         &reactorState );
   // Adds this to set 12 (SimTimerSetId), which initializeServer replaces with the SSTimerSet; it
   // routes by the type word spawnIntoWorld wrote just before this call. Every vehicle takes this
   // call, player or AI, so it is how an AI herc reaches its 30 Hz tick. Unconditional on the
   // registered spawn path. Below, the server test asks the tree's own manager.
   addToSet( SimTimerSetId );

   if( !( SimGame::get()->getManager( SimGame::SERVER ) == manager ) )
   {
      // Set 625, the client-only one.
      addToSet( 0x271 );
   }

   // The "squad" branch. Both arms of the server test above fall into it, and it carries its own
   // server test: on a client with ghost bit 0 set, the object named "squad" is cast to a set and
   // this is added to it, which is addToSet reached by name instead of by id.
   if( testGhostBit( 0x1 ) && !( SimGame::get()->getManager( SimGame::SERVER ) == manager ) )
   {
      // findObject by name, the cast (no null test on the object), then the set's add.
      SimSet *squad = dynamic_cast<SimSet *>( manager->findObject( "squad" ) );
      if( squad )
         squad->addObject( this );
   }

   // The control axes. Every one of the three blocks is guarded on its pointer in the original
   // code; in the setters' argument order the first value is component 0.
   {
      if( controlAxes[ 3 ] )
      {
         controlAxes[ 3 ]->initModeFlags( false, 1.0f, 2.3f );
         controlAxes[ 3 ]->setMode2Vector( false, 0.0f, 0.0f, 0.0f );
         controlAxes[ 3 ]->setMode0Vector( false, 1.5f, 3.0f, 0.0f );

         // A field-by-field copy of axis 3 onto axis 2: every declared member of TimedTransition,
         // so it is written as the assignment it is. The original code does not test axis 2
         // before writing through it; the two are allocated together.
         *controlAxes[ 2 ] = *controlAxes[ 3 ];
      }

      if( controlAxes[ 1 ] )
      {
         controlAxes[ 1 ]->initModeFlags( false, 1.0f,  2.3f );
         controlAxes[ 1 ]->setMode2Vector( false, 0.0f,  0.0f, 0.0f );
         controlAxes[ 1 ]->setMode1Vector( false, 0.0f,  0.0f, 0.0f );
         controlAxes[ 1 ]->setMode0Vector( false, 4.0f, 10.0f, 0.0f );
      }

      if( controlAxes[ 0 ] )
      {
         // The first argument is true on all three vector calls in this block, and only in this block.
         controlAxes[ 0 ]->initModeFlags( false, 1.0f, 1.0f );
         controlAxes[ 0 ]->setMode2Vector( true,     2.0f, 0.0f, 0.0f );
         controlAxes[ 0 ]->setMode1Vector( true,     2.0f, 0.0f, 0.0f );
         controlAxes[ 0 ]->setMode0Vector( true,  9999.0f, 0.0f, 0.0f );
                                                                   // 0x461c3c00 is 9999.0f exactly
      }
   }

   // ssSetSubsystemSinkAndSource: the shield record gets the reactor state as its sink and
   // trackedTarget as its source (two stores).
   shieldRecord.setSinkAndSource( &reactorState, &trackedTarget );

   // addCallbackEntry: an upsert into the reactor state's Vector of 16-byte entries { cap, rate,
   // level pointer, satisfied pointer }; the search key is the level pointer. The level is a
   // float accumulator and the satisfied flag a byte; the drain writes through both. The fourth
   // argument is a cap, not a second rate: 0.0f is the "no limit" sentinel. The two stack
   // arguments are pushed left to right, so the call is ( ..., 0, 0.005f ).
   reactorState.addCallbackEntry( &subsystemDrainLevel,
                       &subsystemDrainSatisfied,
                       0.0f,                           // `6a 00` -- cap: NO limit
                       0.005f );                       // rate, per sec

   // clampUnitFractionAndApply: writes one float of the reactor state and reads nothing.
   reactorState.setLevelClamped( 0.75f );

   // The reactor-latch virtual with the argument ((flags & 0x40) != 0): true on this path, so
   // the two tail stores set rather than clear. The client sound arm inside the callee is
   // not reproduced.
   setReactorLatch( testGhostBit( 0x40 ) );

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      // Enable the shield record, then clamp it to its limit. The order is the original one: the
      // enable runs first, the limit is computed after it, the clamp last; hoisting the limit
      // into a local before the enable would be wrong the moment the enable changed the type
      // entry. On an unbound record the enable takes its early-out and does nothing, and the
      // clamp stores 0.0f; the enable has work only once a loadout slot has installed a shield.
      shieldRecord.setEnabled( true );

      // The limit, inline as in the original: the bound component's capacity, 0.0f while unbound, times
      // 1.0f. The record is the member, never null.
      shieldRecord.recordClampToLimit( shieldRecord.capacity() * 1.0f );
   }

   // A small message event (class tag 0x401, message 6) is built and posted: the virtual
   // (postCurrentEvent) stamps it with its source and hands it to the object's manager.
   SimMessageEvent::post( this, 6 );

   // The skin, with no null test on the instance. buildMaterialWildcard makes the "<abbrev>_*"
   // wildcard from the definition's tag, lower-cased. The loadSkinMaterials return value is
   // discarded as in the original.
   esShapeInstance->buildMaterialWildcard( vehicleDefinition->tag );
   if( skinName != 0 )
   {
      esShapeInstance->loadSkinMaterials( skinName, SimResource::get( manager ) );
      esShapeInstance->selectSkinMaterialsRecursive();
   }
   if( vehicleDefinition->translucent )
      esShapeInstance->setTranslucentZTestOnly( false );

   // runSpawnHookOnAuthoritativeSide( this ): the same server test this function
   // already answers, asked inside the callee. The payload needs an object that is both
   // server-owned and has ghost bit 0 set; on the server that bit test fails and on a client the
   // manager test does, so it returns early on both.
   runSpawnHookIfAuthoritative();

   // The damage-region table build virtual. It calls
   // buildDamageRegionNodeTables, clears three vital-region flags, points the sound ids at a
   // global Vector and fills that Vector with nulls only while it is empty.
   initializeDamageRegions();

   // The pilot entry (component code 0x43, 67), which ssOnAddInit.cpp reads: a vehicle whose pilot
   // entry is flagged destroyed accepts no control input. Damage::isKeyMapped and
   // Damage::findEntryByCode each take the Damage object itself, whose cached code index they rebuild
   // and clear.
   regionRecord = esDamageRecord.isKeyMapped( 0x43 )
                     ? esDamageRecord.findEntryByCode( 0x43 )
                     : 0;

   controlInputScale = 1.0f;

   // Server only: the per-mount state array. The original code allocates it with
   // vector_new_ldtc_ and an element constructor that is a bare `ret`, so it is an array new of
   // records with an empty constructor. The WeaponArray is dereferenced with no null test, as
   // original: the herc's constructor always stores one.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      if( weaponArray->mounts.size() > 0 && mountRecords == 0 )
      {
         mountRecords = new SSVehicleMountSpawnRecord[ (UInt32) weaponArray->mounts.size() ];

         for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
         {
            mountRecords[ i ].weaponTag = IDWEA_BLAS;
            mountRecords[ i ].aimPoint()->set( 0.0f, 0.0f, 0.0f );
            mountRecords[ i ].targetingBayesNet = 0;
            mountRecords[ i ].netRange   = 0.0f;
            mountRecords[ i ].netWeaponLock   = 0.0f;
            mountRecords[ i ].netWeaponReady   = 0.0f;
            mountRecords[ i ].netFire   = 0.0f;
            mountRecords[ i ].float2C = 1.0f;
            mountRecords[ i ].aimSolved = 0;
         }
      }
   }

   // Server only: loadVehicleAiAndAmbient (in ssVehicleAiLoad.cpp).
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      loadVehicleAiAndAmbient();

   // Server only, and only when bit 0 of the vehicle state flags is clear: the vehicle's own nav
   // marker. It is created visible and hidden again right after, and both go through
   // setMaskBits(0xFFFFFFFF), so a spawn costs two whole-object resends to net zero, as in the original.
   // attachToSet = false and useGivenZ = true skip esPlaceNavMarker's terrain query and its event,
   // which is why the terrain argument can be null.
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager && !vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
   {
      esPlaceNavMarker( this,
                        false,
                        true,
                        Point2F( 0.0f, 0.0f ) );

      navMarker->setDisplayable( false );          // no null test: esPlaceNavMarker has just set it
   }

   // A pending order-marker id (the mailbox global, written by ESNavMarkerEvent's unpack) is
   // refreshed once, then reset to -1.
   if( ssOrderMarkerMailbox >= 0 )
   {
      esRefreshOrderTarget( this, ssOrderMarkerMailbox );
      ssOrderMarkerMailbox = -1;
   }

   // The aggregate-stat recompute (mass, combat value, tech level) and the two subsystem binds.
   getVehicleDefinition();

   surfaceContactSeen = 0;
}

// The request arrives as a byte and is compared raw against a 0/1 normalisation of
// bit 0x20. The parameter itself stays in its home slot and is re-read at every use; a local copy
// of it (volatile or not) is what the original code does not have.
//@WRITTEN 0x00469c24 Vehicle::setEffectFlagAndPlay
void Vehicle::setEffectFlagAndPlay( bool request )
{

   if( getManager() == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      if( cloakBitSet() == request )
         return;

      if( request == 0 )
         cloakRecord.armEffectUnlessSuppressed( getManager()->getCurrentTime() );
      else if( !cloakRecord.markSubsystemDueAfterHalfSecond( getManager()->getCurrentTime() ) )
         return;

      setMaskBits( NetMaskCloak );
      // The owned arm skips the render-image write.
   }
   else
   {
      // The falling edge clears the cloak-requested command bit.
      if( request == 0 && statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) &&
          commandFlags.test( SS_VEHICLE_COMMAND_CLOAK_REQUESTED ) )
         commandFlags.clear( SS_VEHICLE_COMMAND_CLOAK_REQUESTED );

      if( testGhostBit( SS_VEHICLE_STATE_LOCALLY_OWNED ) &&
          getManager() != 0 )
      {
         // Sfx::Manager::Play( manager, SS_SN_SFX_CLOAK_TOGGLE ) inlined: the same sound on both
         // edges, through two textually separate branches.
         if( request != 0 && !statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) )
            Sfx::Manager::Play( getManager(), SS_SN_SFX_CLOAK_TOGGLE );
         else if( request == 0 && statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) )
            Sfx::Manager::Play( getManager(), SS_SN_SFX_CLOAK_TOGGLE );
      }

      if( clientRenderImage != 0 )
         clientRenderImage->groundMaterialEnabled = request;
   }

   // BOTH ARMS: the flag bit follows the request, then the drain is (un)registered.
   statusFlags.set( SS_VEHICLE_STATUS_CLOAKED, request );
   cloakRecord.setEffectCallbackRegistered( request,
                                    &reactorState );
}

// Vehicle's reactor-latch virtual. It is held by the Vehicle, Herc and
// Flyer tables; the Tank's slot calls it and then starts or stops the engine loop. On a client's
// locally controlled ghost it plays the reactor-on or reactor-off sound on the edge; always
// stores the status bit and the recharge flag. The recharge flag is what
// handleVehicleControlAxisEvent tests before it lets a speed or yaw axis through
// (ssOnAddInit.cpp), so a ghost that never runs this ignores its own input. Play is
// Sfx::Manager::Play inlined (a findObject of SimSoundFXObjectId, a null test); its handle is
// discarded.
//@WRITTEN 0x00469db0 Vehicle::setReactorLatch
void Vehicle::setReactorLatch( bool on )
{
   if( manager != 0
       && manager != SimGame::get()->getManager( SimGame::SERVER )
       && testGhostBit( 0x1 )
       && !displayOnly )
   {
      if( on && !testStatusFlagU( 0x40 ) )
         Sfx::Manager::Play( manager, IDSFX_REACTOR_ON );
      else if( !on )
      {
         if( testStatusFlagU( 0x40 ) )
            Sfx::Manager::Play( manager, IDSFX_REACTOR_OFF );
      }
   }
   statusFlags.set( 0x40, on );
   reactorState.rechargeEnabled = on;
}

//@WRITTEN 0x00469e90 Vehicle::findRegionNode
TS::ShapeInstance::NodeInstance *Vehicle::findRegionNode(
   Int32 regionKey, Int32 index )
{
   // The table is read twice through the definition (for the test, again for the
   // slot): no table local.  The index parameter itself is replaced when negative.
   if( !vehicleDefinition->regionNodeIndices )
      return 0;
   Vector<int> *regionNodes =
      ( *vehicleDefinition->regionNodeIndices )[ regionKey - firstDamageRegion ];
   if( index < 0 )
      index = regionNodes->size() - 1;

   const Int32 id = ( *regionNodes )[ index ];
   // the shape pointer is read only on the found path (after the test)
   if( id >= 0 )
      return esShapeInstance->getNode( id );
   return 0;

}

// The definition owns two separate vectors. Their rows are built once; the node links and the
// vehicle's vital mask are rebuilt for every spawned instance.
//@WRITTEN 0x00469ee4 Vehicle::buildDamageRegionNodeTables
void Vehicle::buildDamageRegionNodeTables( Int32 firstRegion, Int32 lastRegion,
                                                     Int32 detailSubtrahend )
{
   firstDamageRegion = firstRegion;
   damageRegionCount = lastRegion - firstRegion + 1;

   // The original code keeps the shape's detail-entry count and takes the subtrahend from the stack
   // argument at each use, and it re-reads the shape through the instance at each findNode.
   Int32 index;                                // shared by the two index loops below
   Int32 i;                                    // the register loop counter shared by the suffix loop and the detail loops
   const Int32 detailEntries = esShapeInstance->getShape().fDetails.size();
   bool bareName = false;
   Int32 id;

   if( vehicleDefinition->regionNodeIndices == 0 )
   {
      vehicleDefinition->regionNodeIndices = new SSRegionNodeIndexLists;
      SSRegionNodeIndexLists *regions = vehicleDefinition->regionNodeIndices;
      for( i = 0; i < detailEntries - detailSubtrahend + 1; i++ )
      {
         if( i == detailEntries - detailSubtrahend )
            bareName = true;
         for( Int32 region = firstRegion; region <= lastRegion; region++ )
         {
            if( i == 0 )
            {
               regions->increment();
               regions->last() = new Vector<int>( VectorDefaultBlockSize );
            }
            const char *name = g_ssDamageRegionNames[ region ];
            const Int32 nameLength = strlen( name );
            char *nodeName = new char[ nameLength + 2 ];
            strcpy( nodeName, name );
            if( !bareName )
            {
               if( nodeName[ nameLength - 1 ] == '1' )
                  nodeName[ nameLength - 1 ] = 'A';
               if( nodeName[ nameLength - 1 ] == '2' )
                  nodeName[ nameLength - 1 ] = 'B';
               nodeName[ nameLength ] = (char) ( '0' + i );
               nodeName[ nameLength + 1 ] = 0;
            }
            int nodeId = esShapeInstance->getShape().findNode( nodeName );
            Vector<int> *row = ( *regions )[ region - firstRegion ];
            row->push_back( nodeId );
            delete[] nodeName;
         }
      }
   }

   if( vehicleDefinition->auxiliaryNodeIndices == 0 )
   {
      vehicleDefinition->auxiliaryNodeIndices = new SSRegionNodeIndexLists;
      SSRegionNodeIndexLists *aux = vehicleDefinition->auxiliaryNodeIndices;
#ifdef __clang__
      static char nodeName[] = "Aux_**";     // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
      char *nodeName = "Aux_**";                       // a writable literal: edited in place
#endif
#line 999
      char firstLetter = 'A';
      char firstDigit = '0';
      nodeName[ 4 ] = firstLetter;
      nodeName[ 5 ] = firstDigit;
      for( ;; )
      {
         id = esShapeInstance->getShape().findNode( nodeName );
         if( id < 0 )
            break;
         aux->increment();
         aux->last() = new Vector<int>( VectorDefaultBlockSize );
         while( id >= 0 )
         {
            aux->last()->push_back( id );
            nodeName[ 5 ]++;
            id = esShapeInstance->getShape().findNode( nodeName );
         }
         nodeName[ 4 ]++;
         nodeName[ 5 ] = firstDigit;
      }
   }

   TS::ShapeInstance::NodeInstance *node;
   for( index = 0; index < damageRegionCount; index++ )
   {
      node = findRegionNode( index + firstDamageRegion, 0 );
      for( i = 0; i < detailEntries - detailSubtrahend - 1; i++ )
      {
         if( node != 0 )
         {
            TS::ShapeInstance::NodeInstance *next = findRegionNode( index + firstDamageRegion, i + 1 );
            node->fpNextDetail = next;
            node = next;
         }
         else
            break;
      }
   }

   node = esShapeInstance->getDetail( 0 );
   for( i = 1; i < detailEntries - detailSubtrahend; i++ )
   {
      TS::ShapeInstance::NodeInstance *next = esShapeInstance->getDetail( i );
      node->fpNextDetail = next;
      node = next;
   }

   for( index = 0; vehicleDefinition->auxiliaryNodeIndices->size() > index; index++ )
   {
      Vector<int> *ids = ( *vehicleDefinition->auxiliaryNodeIndices )[ index ];
      TS::ShapeInstance::NodeInstance *next = 0;
      id = ( *ids )[ 0 ];
      node = esShapeInstance->getNode( id );
      for( Int32 i = 1; ids->size() > i; i++ )
      {
         id = ( *ids )[ i ];
         next = esShapeInstance->getNode( id );
         node->fpNextDetail = next;
         node = next;
      }
   }

   vitalRegions.setSize( damageRegionCount );
   memset( vitalRegions.address(), 1, damageRegionCount );
}

// Vehicle::setImpactDirection. Rotates the caller's vector into the object's own
// frame, stores it in impactDirection, normalises it in place, and marks the field for
// replication. It is Tank's override without the hull-yaw inverse: the multiply writes straight
// into the field, with no temporary. Every field touched is Vehicle's own.
//@WRITTEN 0x0046a3b8 Vehicle::setImpactDirection
void Vehicle::setImpactDirection( const Point3F *dir )
{
   // The RMat3F( invTransform ) slice is a temporary of the multiply's argument list, made after
   // *dir is bound: a `const RMat3F *` parameter would have taken the address with no copy. The
   // frame is that one copy and nothing else, which is why the multiply writes into the field.
   m_mul( *dir, RMat3F( invTransform ), &impactDirection );

   // Point3F::normalizef() inlined, in place on the field.
   impactDirection.normalizef();

   // The same bit Tank's override sets (bit 17).
   setMaskBits( MaskImpactDir );
}

// Once per component: `x*x < 1e-12f`, the float arriving through a parameter slot. A NaN
// component reads as negligible.
static inline bool shakeNegligible( float v )
{
   return IsZero( v );
}

static inline bool shakeAllNegligible( Point3F *p )
{
   return shakeNegligible( p->x ) && shakeNegligible( p->y ) && shakeNegligible( p->z );
}

// Once per component: the draw is the dword zero-extended, times 2^-32, times the span (a
// parameter slot), plus -0.2f. One rounding, at the store.
static inline float shakeDraw( float lo, float hi )
{
   register float range = hi - lo;
   return (double) (UInt32) ssAreaRandom.getInt() * SS_RANDOM_UNIT_F * range + lo;
}

//@WRITTEN 0x0046a40c Vehicle::updateViewShake
void Vehicle::updateViewShake()
{
   Point3F target;
   target.x = 0.0f;
   target.y = 0.0f;
   target.z = 0.0f;

   // Is the impulse negligible? A zero impulse skips the new target and the offset just decays
   // (offset *= 0.7).
   if( !shakeAllNegligible( &impactDirection ) )
   {
      target.x = shakeDraw( -0.2f, 0.2f );
      target.y = shakeDraw( -0.2f, 0.2f );
      target.z = shakeDraw( -0.2f, 0.2f );

      // target -= impulse * 0.6.
      target.x = -impactDirection.x * 0.6f + target.x;
      target.y = -impactDirection.y * 0.6f + target.y;
      target.z = -impactDirection.z * 0.6f + target.z;

      // The impulse is consumed.
      impactDirection.set( 0.0f, 0.0f, 0.0f );
   }

   // Take the old offset out of the point.
   cockpitPoint -= viewShakeOffset;

   // The low pass: offset = 0.3*target + 0.7*offset.
   viewShakeOffset.x = 0.3f * target.x + 0.7f * viewShakeOffset.x;
   viewShakeOffset.y = 0.3f * target.y + 0.7f * viewShakeOffset.y;
   viewShakeOffset.z = 0.3f * target.z + 0.7f * viewShakeOffset.z;

   // Put the new offset back.
   cockpitPoint += viewShakeOffset;
}

#define SS_MARKER_AT( set, i )   ( (ESNavMarker *) (*( set ))[ ( i ) ] )

// The order-target refresh: the lookup of the current marker by the
// order-target id (animated back with flag 0 when it resolves), then the id becomes
// find{Next,Prev}VisibleMarker( id, team, manager ). The lookup is its own routine,
// shared by these two refreshers, esRefreshOrderTarget and the radar's drawTargetHudOverlay.
//@WRITTEN 0x0046a64c Vehicle::refreshOrderTargetEntry
ESNavMarker *Vehicle::refreshOrderTargetEntry()
{
   // Stable build (memstar mapviewRenderFixUnk, ExeFixes.cpp:1925, 1.004 0x46c070 = this 16-byte function, 1.000 0x4690b8): the map view's
   // task list (drawTaskListEntries) asks the control object, which is null while the player has no vehicle; the retail code read
   // orderTargetMarkerId through the null this. A null vehicle has no order target. (Borland keeps a test of this.)
   if( this == 0 )
      return 0;
#line 1150
   return esFindVisibleMarkerById( orderTargetMarkerId, getManager() );
}

//@WRITTEN 0x0046a65c Vehicle::refreshOrderTargetAndNextMarker
void Vehicle::refreshOrderTargetAndNextMarker()
{
   ESNavMarker *cur = refreshOrderTargetEntry();
   if( cur )
      cur->advanceAnimation( false );
   orderTargetMarkerId = findNextVisibleMarker( orderTargetMarkerId, (UInt8) team,
                                                           getManager() );
}

//@WRITTEN 0x0046a690 Vehicle::refreshOrderTargetAndPrevMarker
void Vehicle::refreshOrderTargetAndPrevMarker()
{
   ESNavMarker *cur = refreshOrderTargetEntry();
   if( cur )
      cur->advanceAnimation( false );
   orderTargetMarkerId = findPrevVisibleMarker( orderTargetMarkerId, (UInt8) team,
                                                           getManager() );
}

// esRefreshOrderTarget. The order-target id is the vehicle's marker id; the manager
// only resolves the set. A validate-and-store: it writes back the id it was handed if that id
// names a marker that exists and is displayable, and -1 otherwise. The id comes from a one-slot
// mailbox global that the client's marker-event unpack fills and the next spawn reads, so two
// events between spawns lose the first.
//@WRITTEN 0x0046a6c4 esRefreshOrderTarget
void esRefreshOrderTarget( Vehicle *vehicle, Int32 newMarkerId )
{
   // The animation step runs only when the current target still resolves, and it uses the order
   // target before the write below.
   ESNavMarker *current = vehicle->refreshOrderTargetEntry();
   if( current )
      current->advanceAnimation( false );

   ESNavMarker *candidate = esFindVisibleMarkerById( newMarkerId, vehicle->getManager() );

   if( candidate )
      vehicle->orderTargetMarkerId = candidate->markerId;
   else
      vehicle->orderTargetMarkerId = -1;
}

//@WRITTEN 0x0046a708 Vehicle::buildMatchingObjectList
Vector<Sensor::Blip> *Vehicle::buildMatchingObjectList( bool rebuild )
{
   if( !rebuild )
      return &sensorBlipList;
   sensorBlipList.clear();
   Int32 id = -1;
   for( Int32 next = findNextVisibleMarker( -1, (UInt8) team, getManager() ); next > id;
        next = findNextVisibleMarker( id, (UInt8) team, getManager() ) )
   {
      id = next;
      ESNavMarker *marker = esFindVisibleMarkerById( next, getManager() );
      if( marker )
      {
         sensorBlipList.increment();
         Sensor::Blip *blip = &sensorBlipList.last();
         blip->position = marker->getTransform().p;
         blip->objectFlags = marker->getType();
         blip->objectId = marker->getId();
         blip->teamMask = teamMaskFromColourCode( marker->colorIndex );
         blip->distance = pointDistf( &transform.p, &blip->position );
      }
   }
   return &sensorBlipList;
}

// requestNavMarkerDrop. The point is passed by value. It raises the command flag the
// control stream sends (bit 17), marks the request record pending and stores the point;
// packVehicleState sends it, clears the flag and the pending byte, and the receiving side places
// the marker with esPlaceNavMarker. playerDropNavMarker (the console command) is its only caller.
//@WRITTEN 0x0046a844 Vehicle::requestNavMarkerDrop
void Vehicle::requestNavMarkerDrop( Point2F at )
{
   commandFlags.set( SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST );
   navMarkerPending = true;
   navMarkerAt = at;
}

// buildDisplayName. Server only: the nav marker is named "<suffix> <team tag>" and told the team.
//@WRITTEN 0x0046a870 Herc::buildDisplayName
void Herc::buildDisplayName()
{
   char buffer[ 84 ];

   if( navMarker == 0 )
      return;
   if( manager == 0 )
      return;
   if( manager != SimGame::get()->getManager( SimGame::SERVER ) )
      return;

   const char *tag = getDisplayName( -1 );
   if( tag == 0 )
      tag = SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
   const char *suffix = SimTagDictionary::getString( manager, IDSTR_NAV );
   Int32 length = strlen( suffix );
   sprintf( buffer, "%s ", suffix );
   strncpy( buffer + length + 1, tag, 0x50 - ( length + 2 ) );
   navMarker->setName( buffer );
   navMarker->setColorIndex( teamColourCodeFromMask( (UInt8) team ) );
   navMarker->setTeamMask( (UInt8) team );
}

// The PlayerManager (id 0x273) of a manager, cast without a null test.
static inline PlayerManager *esFindPlayerManager( SimManager *m )
{
   return dynamic_cast<PlayerManager *>( m->findObject( PlayerManagerId ) );
}

// esPlaceNavMarker. Creates the vehicle's nav marker once, names it, makes it
// displayable, sends it a transform event, and, with attachToSet, posts the marker order event
// for the player manager's entry for this vehicle. attachToSet gates the event and useGivenZ the
// terrain query; initSpawnedVehicle passes attachToSet = false and useGivenZ = true, so both
// halves are skipped there, and its next call hides the marker again (two whole-object resends
// per spawn, to net zero). The terrain query and the event are reached from the other callers
// (drawEntry, handleAttachedObjectStateChange).
//@WRITTEN 0x0046a94c esPlaceNavMarker
void esPlaceNavMarker( Vehicle *vehicle, bool attachToSet, bool useGivenZ, Point2F at )
{
   // Create the marker once: the allocation and the constructor call are separate and guarded by
   // a null test; a failed allocation stores the null anyway and addObject / deleteNotify run on
   // it (original, not guarded here).
   if( !vehicle->navMarker )
   {
      vehicle->navMarker = new ESNavMarker;
      vehicle->getManager()->addObject( vehicle->navMarker );
      vehicle->deleteNotify( vehicle->navMarker );    // the owner is told when the marker dies
   }

   static_cast<Herc *>( vehicle )->buildDisplayName();

   vehicle->navMarker->setDisplayable( true );

   // A SimObjectTransformEvent (type 0x405) on the stack; the copy is the vehicle's TMat3F.
   SimObjectTransformEvent ev;
   ev.tmat  = (const TMat3F &) vehicle->transform;

   if( !useGivenZ )
   {
      // The position is replaced (x and y from the caller, z zeroed) and z is then taken from the
      // terrain surface under it. The cast result is not tested: a missing object 8 calls
      // getSurfaceInfo on null.
      ev.tmat.p.x = at.x;
      ev.tmat.p.y = at.y;
      ev.tmat.p.z = 0.0f;

      CollisionSurface info;
      SimTerrain *terrain = dynamic_cast<SimTerrain *>( vehicle->getManager()->findObject( (SimObjectId) 8 ) );
      if( terrain->getSurfaceInfo( at, &info ) )     // the two stack floats as the Point2F
         ev.tmat.p.z = info.position.z;
   }

   vehicle->navMarker->processEvent( &ev );

   if( attachToSet )
   {
      // The rep whose controlled vehicle is this one (findEntryByVehicle), then
      // postNavMarkerEvent( manager, marker, &rep->id, 1 ).
      esPostNavMarkerOrderEvent( vehicle->getManager(), vehicle->navMarker,
                                 (const Int32 *) esFindPlayerManager( vehicle->getManager() )->findEntryByVehicle( vehicle ),
                                 1 );
   }
}

// Deletes the vehicle's attached nav marker.
//@WRITTEN 0x0046aac4 Vehicle::deleteAttachedObject
void Vehicle::deleteAttachedObject()
{
   SimObject *attached = (SimObject *) navMarker;
   if( !attached )
      return;

   // stable build: 1.004 cleared the shared link here always; a trackedTarget, task
   // target or Flyer nav slot on the marker then outlived it without a notify. Kept while another slot holds it:
   // onDeleteNotify then clears those slots (navMarker is already 0 by then).
   releaseNotifyRef( attached, NotifyRefNavMarker );
#line 1328

   // RE-READ, deliberately (the original load is repeated).
   ( (SimManager *) getManager() )->deleteObject(
                       (SimObject *) navMarker );

   navMarker = 0;
}

// The writer of Vehicle::unpackFlaggedIntField; the two are one codec. The
// vehicle's lockClientId and lockMode go out as: a flag, the ten bits of the client id biased by
// -0x800 only when the flag went out set, and two bits of mode, unconditionally. The client id
// is a PlayerManager entry id (2048-based), the mode one of four values (targeted by, dropped as
// a target, missile lock by, incoming from), so the record says who is targeting this vehicle and
// how, for the pilot's HUD. 0x800 is a legal value ("targeted by nobody identifiable"): it
// encodes as flag set and ten zero bits, a different wire value from 0, which is a clear flag.
//@WRITTEN 0x0046aaf4 Vehicle::packTargetIdAndMode
void Vehicle::packTargetIdAndMode( BitStream *bs )
{
   if( bs->writeFlag( lockClientId != 0 ) )
   {
      Int32 id = lockClientId;                        // re-read after the call
      id -= 0x800;
      bs->writeInt( id, 10 );
   }
   bs->writeInt( lockMode, 2 );
}

// The reader of Vehicle::packTargetIdAndMode. The mode read is unconditional,
// not inside the flag; reading it as gated would eat two bits too few whenever the flag is clear.
// A clear flag means zero and the zero is written, not left alone. The field is a value in
// { 0 } U [ 0x800, 0xbff ], and the bias is applied here, not left to the caller. The result goes
// to applyEnabledStateChange.
//@WRITTEN 0x0046ab44 Vehicle::unpackFlaggedIntField
void Vehicle::unpackFlaggedIntField( BitStream *bs )
{
   if( bs->readFlag() )
      lockClientId = bs->readInt( 10 ) + 0x800;
   else
      lockClientId = 0;                // writes the zero explicitly rather than leaving the field alone
   lockMode = bs->readInt( 2 );
   applyEnabledStateChange( lockClientId, lockMode );
}

// A vehicle is told that somebody has targeted it, dropped it, locked a missile on it,
// or fired one at it (mode 0..3; clientId is the notifier's 2048-based PlayerManager id, 0 and
// 0x800 meaning nobody). On the server it records both into two replicated fields and, for two
// of the modes, turns the two subsystem-enable records on or off. On the client it posts the
// combat-voice callout for the mode and keeps a one-slot record of who holds a missile lock.
// The player lookup and the string fetches are dead (their results are never read) but are
// calls with a cost, so they are kept; the name is never passed to the post.
// The callouts' on-screen text goes through a formatter the original build compiles to nothing
// (its arguments are still evaluated); lockText stands for it.
inline void lockText( char *, const char *, const char * ) {}
void Vehicle::applyEnabledStateChange( Int32 clientId, Int32 mode )
{
   char text[ 256 ];
   // Server arm. The manager pair is re-evaluated here, never cached.
   if( SS_VEH_ON_SERVER( this ) )
   {
      // The stores go out mode first, the reverse of the argument order.
      lockMode   = mode;
      lockClientId = clientId;

      setMaskBits( NetMaskTargetAndMode );

      if( isLocallyOwned() == false )
         return;

      // Only mode 3, and before the gate below, so it fires even with neither enable record present.
      if( mode == SSSS_LOCK_INCOMING )
         taskController->setStateIfPermitted( 1 );

      // Either record present.
      if( ( mountState.mountedTypeMask & ( SS_MOUNTED_TYPE_ECM | SS_MOUNTED_TYPE_THERMAL_DIFFUSER ) ) == 0 )
         return;

      // Modes 0 and 2 leave both records alone; the two arms differ only in the state they pass.
      switch( mode )
      {
         case SSSS_LOCK_INCOMING:
            if( ( mountState.mountedTypeBytes[ 0 ] & SS_MOUNTED_TYPE_ECM ) != 0 )
               ecmRecord.setEcmEnabledState( 1,
                                     &reactorState );
            if( ( mountState.mountedTypeBytes[ 1 ] & ( SS_MOUNTED_TYPE_THERMAL_DIFFUSER >> 8 ) ) != 0 )
               thermalRecord.setThermalEnabledState( 1,
                                     &reactorState );
            break;

         case SSSS_LOCK_UNTARGETED:
            if( ( mountState.mountedTypeBytes[ 0 ] & SS_MOUNTED_TYPE_ECM ) != 0 )
               ecmRecord.setEcmEnabledState( 0,
                                     &reactorState );
            if( ( mountState.mountedTypeBytes[ 1 ] & ( SS_MOUNTED_TYPE_THERMAL_DIFFUSER >> 8 ) ) != 0 )
               thermalRecord.setThermalEnabledState( 0,
                                     &reactorState );
            break;
      }
   }
   // Client arm, in two halves (a named notifier, then an anonymous one) that differ only in
   // bookkeeping. Each ends in its own post, with a zero name, so the post falls back to its
   // default; mode 3 inside its repeat window returns past it.
   else if( clientId != 0 && clientId != 0x800 )
   {
      // The lookup by id; its result is never read.
      PlayerRep *rep = PlayerManager::get( getManager() )->findEntryById( clientId );

      Int32 message = 0;
      switch( mode )
      {
         case SSSS_LOCK_TARGETED:
         {
            lockText( text, SimTagDictionary::getString( IDSTR_TARGETED_BY ), rep->name );

            // The callout is suppressed while the this stands in any trigger volume.
            if( touchList.size() < 1 )
            {
               message = IDCV_TARGETED;
               lockReportSource = clientId;
            }
            break;
         }
         case SSSS_LOCK_UNTARGETED:
            lockText( text, SimTagDictionary::getString( IDSTR_UNTARGETED_BY ), rep->name );
            if( clientId == lockReportSource )
            {
               lockReportSource = 0;
               lockReportLatch  = 0;
            }
            break;

         case SSSS_LOCK_MISSILE:
            lockText( text, SimTagDictionary::getString( IDSTR_MISSILE_LOCK_BY ), rep->name );
            if( lockReportLatch == 0 )
            {
               lockReportSource = clientId;
               message = IDCV_MISSILE_LOCK;
               lockReportLatch  = 1;
            }
            break;

         case SSSS_LOCK_INCOMING:
         {
            Timer *timer = &lockWarnTimer;
            if( timer->getElapsed() < SSSS_LOCK_REPEAT_SECONDS )
               return;
            timer->reset();
            lockText( text, SimTagDictionary::getString( IDSTR_INCOMING_BY ), rep->name );
            message = IDCV_WRN_MISSILE;
            break;
         }
      }
      postTeamAdjustedChatMessage( message, 0 );
   }
   else
   {
      Int32 message = 0;
      switch( mode )
      {
         case SSSS_LOCK_TARGETED:
         {
            lockText( text, SimTagDictionary::getString( IDSTR_TARGETED ), 0 );
            if( touchList.size() < 1 )
            {
               lockReportSource = -1;
               message = IDCV_TARGETED;
            }
            break;
         }
         case SSSS_LOCK_UNTARGETED:
            lockText( text, SimTagDictionary::getString( IDSTR_UNTARGETED ), 0 );
            if( clientId == lockReportSource )
            {
               lockReportSource = 0;
               lockReportLatch  = 0;
            }
            break;

         case SSSS_LOCK_MISSILE:
            lockText( text, SimTagDictionary::getString( IDSTR_MISSILE_LOCK ), 0 );
            if( lockReportLatch == 0 )
            {
               lockReportSource = -1;
               lockReportLatch  = 1;
               message = IDCV_MISSILE_LOCK;
            }
            break;

         case SSSS_LOCK_INCOMING:
         {
            Timer *timer = &lockWarnTimer;
            if( timer->getElapsed() < SSSS_LOCK_REPEAT_SECONDS )
               return;
            timer->reset();
            lockText( text, SimTagDictionary::getString( IDSTR_INCOMING ), 0 );
            message = IDCV_WRN_MISSILE;
            break;
         }
      }
      postTeamAdjustedChatMessage( message, 0 );
   }
}

// A field stabilizer is mounted and its component is not destroyed.
static inline bool stabilizerReady( Vehicle *vehicle )
{
   return ( vehicle->mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_FIELD_STABILIZER >> 16 ) ) != 0
          && vehicle->fieldStabilizer->queued == 0;
}

void Vehicle::advanceNetObjectSubsystems( float delta )
{
   SS_TICK_TARGET_GATE( this )                             // block 1, inline as in the original

   // Client only.
   if( !SS_VEH_ON_SERVER( this ) )
   {
      pullOffQueuedParts();

      for( Int32 i = 0; i < animationThreads.size(); i++ )
         animationThreads[ i ].thread->AdvanceTime( delta );
   }

   // The drain, and the edge it detects.
   {
      UInt8 hadCharge = turbineBoostRecord.boostActive;

      turbineBoostRecord.drainSubsystemCharge( delta );

      if( !SS_VEH_ON_SERVER( this ) &&
          hadCharge != 0 &&
          turbineBoostRecord.boostActive == 0 )
      {
         // The event is built on the stack and handed straight to updateArtilleryState, not
         // through processEvent.
         SimMessageEvent ev;
         ev.message = ( ( mountState.mountedTypeBytes[ 2 ] & 1 ) != 0 ) ? 15 : 16;

         (void) updateArtilleryState( (SSVehicleTickEvent *) ( &ev ) );
      }
   }

   // Server only.
   if( SS_VEH_ON_SERVER( this ) )
   {
      // The manager's own time, not the delta.
      cloakRecord.maybeTriggerRandomEffect( this,
                                    getManager()->getCurrentTime() );

      // One stack byte for both callees, not reset between them.
      UInt8 flag;

      if( armorRecord.repairAndBalance( &esDamageRecord, &flag, delta ) )
         setMaskBits( NetMaskDamageState );
      if( flag != 0 )
         setMaskBits( NetMaskRegionStates );

      if( nanoRepairRecord.tryConsumeSubsystemCharge( &esDamageRecord,
                                         this, delta, &flag ) )
         setMaskBits( NetMaskDamageState );
      if( flag != 0 )
         setMaskBits( NetMaskRegionStates );

      // The ramp: 0.08 per second always, plus 1.0 per second while a field stabilizer is
      // mounted and intact, clamped to 1.0.
      controlInputScale = SSSS_RAMP_SLOW_PER_SECOND * delta
                         + controlInputScale;

      if( stabilizerReady( this ) )
         controlInputScale = SSSS_RAMP_FAST_PER_SECOND * delta
                            + controlInputScale;

      // A NaN is left alone.
      if( controlInputScale > SSSS_RAMP_FAST_PER_SECOND )
         controlInputScale = SSSS_RAMP_FAST_PER_SECOND;
   }

   // The two proximity enable records. The arms differ only in the third argument: the server
   // passes the root container it just looked up (manager id 7), the client passes 0.
   if( SS_VEH_ON_SERVER( this ) )
   {
      SimContainer *peer = (SimContainer *) getManager()->findObject( 7 );

      ecmRecord.updateEcmProximity( &transform.p,
                                  peer, delta, &reactorState );
      thermalRecord.updateThermalProximity( &transform.p,
                                  peer, delta, &reactorState );
   }
   else if( isLocallyOwned() )
   {
      ecmRecord.updateEcmProximity( &transform.p,
                                  0, delta, &reactorState );
      thermalRecord.updateThermalProximity( &transform.p,
                                  0, delta, &reactorState );
   }

   // The sensor sweep and the weapon tick, under two different gates that both begin with the
   // same definition test; the test is not hoisted, and the second gate is not the first's else.
   if( vehicleDefinition->restricted == 0 &&
       !SS_VEH_ON_SERVER( this ) &&
       isLocallyOwned() )
   {
      sensorRecord.updateContacts( this, 0,
                                transform.p, delta );
      announceSubsystemFailure();
   }

   if( vehicleDefinition->restricted == 0 &&
       weaponArray != 0 )
      updateWeaponFiring();

   // Client only: the missile-lock warning tone.
   if( SS_VEH_ON_SERVER( this ) )
      return;

   if( commandFlags.test( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE ) )
   {
      // Arm the warning once; the deadline is manager time + 5 seconds.
      if( lockWarningArmed == 0 )
      {
         lockWarningArmed = 1;
         missileLockDeadline = getManager()->getCurrentTime() + SSSS_LOCK_WARN_SECONDS;

         if( lockToneSfxHandle == 0 )
         {
            // The SFX manager is manager id 0x15; a NULL manager stores a zero handle.
            lockToneSfxHandle =
                  (UInt32) Sfx::Manager::Play( getManager(), (DWORD) IDSFX_SPOT_ON );
         }
      }

      // The cone test; it runs whether or not the arm above fired.
      Point3F d;
      if( !getTrackedTargetPosition( &d.x ) )
      {
         commandFlags.clear( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE );
      }
      else
      {
         // The division comes first, with no zero guard.
         float k = laserTargeting->curHits / laserTargeting->maxHits;

         // The transform position is subtracted from the target position.
         d -= publishedTransform.p;

         // Written as `limit < dsq` on purpose: a NaN must clear, and `dsq > limit` would not.
         if( SSSS_LOCK_CONE_SCALE * k * k < m_asm_dot3( &d, &d ) )
            commandFlags.clear( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE );
      }

      // The deadline. The flag is tested again because the block above can have cleared it.
      if( commandFlags.test( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE ) &&
          missileLockDeadline < getManager()->getCurrentTime() &&
          lockToneSfxHandle != 0 )
      {
         // Stop the warning tone and start the second one; the manager is looked up for each.
         Sfx::Manager *sfx = Sfx::Manager::find( getManager() );
         if( sfx != 0 )
         {
            sfx->selectHandle( (SFX_HANDLE) lockToneSfxHandle );
            sfx->stop();
            sfx->release();
         }
         lockToneSfxHandle = 0;

         Sfx::Manager::Play( getManager(), (DWORD) IDSFX_SPOT_LOCK );   // the handle is not kept
      }
   }

   // Disarm when the bit is clear; the deadline goes back to the 1e31 sentinel, the value
   // readTimerIfRunning hands back for a stopped timer.
   if( commandFlags.test( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE ) )
      return;

   lockWarningArmed = 0;
   missileLockDeadline = SSSS_TIMER_NEVER;

   if( lockToneSfxHandle != 0 )
   {
      Sfx::Manager *sfx = Sfx::Manager::find( getManager() );
      if( sfx != 0 )
      {
         sfx->selectHandle( (SFX_HANDLE) lockToneSfxHandle );
         sfx->stop();
         sfx->release();
      }
      lockToneSfxHandle = 0;
   }
}

// A sensor sweep on request (the third argument 1, where the tick passes 0) from the
// vehicle's position, with no elapsed time. Nothing in the image calls it.
//@ 0x0046b500
void Vehicle::requestSensorSweep()
{
   sensorRecord.updateContacts( this, 1, transform.p, 0 );
}

//---------------------------------------------------------------------------------------------
#define kOnAddCleanupSetName "MissionCleanup"
#define kOnAddPlayerPscName "PlayerPSC"
#define kOnAddOrbitCameraName "orbitCamera"

//@WRITTEN 0x0046b534 Vehicle::onAdd
bool Vehicle::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   // Server: joins the "MissionCleanup" set.
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
      addToSet( kOnAddCleanupSetName );

   netFlags.clear( ScopeAlways );
   netFlags.set( Ghostable );

   // Adoption: owner == -1 and not a ghost.
   if( (UInt32) ownerClientId == 0xffffffff && !isGhost() )
   {
      ownerClientId = (Int32) getManager()->getId();
      vehicleStateFlags.set( 0x30 );
   }

   // Bit 0 of the state flags: this manager owns the vehicle; the other bits are kept.
   vehicleStateFlags.set( SS_VEHICLE_STATE_LOCALLY_OWNED, (Int32) getManager()->getId() == ownerClientId );

   if( !weaponArray ) return false; getManager()->addObject( weaponArray );   // stable build: never set up (newObject of the bare class)
   deleteNotify( weaponArray );

   // A preview vehicle skips to the common tail.
   if( previewMode == 0 )
   {
      // Server and not ours: the owning client's PlayerPacketStreamClient, found by name in that
      // client's PacketStream (a SimGroup). No null test on either lookup, as in the original.
      if( getManager() == SimGame::get()->getManager( SimGame::SERVER )
          && !vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
      {
         SimGroup *stream = (SimGroup *) getManager()->findObject( (SimObjectId) ownerClientId );
         ownerPsc = (PlayerPacketStreamClient *) stream->findObject( kOnAddPlayerPscName );
      }

      // Client only.
      if( getManager() != SimGame::get()->getManager( SimGame::SERVER ) )
      {
         // Found by id; the result is not tested, as in the original.
         PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) getManager()->findObject( kOnAddPscObjectId );
         {
            psc->cacheFrameTimeSeconds();

            if( isLocallyOwned() )
            {
               ownerPsc = psc;
               ownerPsc->ssSetControlObject( this );
            }

            // In demo playback: not the server and the stream mode is Playback.
            this->inDemoPlayback = psc->ssIsPlaybackView();

            // Recording a demo that has not started (the stream's record-pending byte).
            this->demoRecordingActive = psc->ssIsRecordPending();
         }
      }

      // A saved-game client ghost not in playback view: resolve the server object it mirrors
      // through the first client stream's ghost manager, by this ghost's net index, and keep it
      // as a Vehicle.
      if( this->inDemoPlayback == 0
          && gCampaignRoster.saveGameLoaded != 0
          && isGhost()
          && SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
      {
         SimManager *server = SimGame::get()->getManager( SimGame::SERVER );
         Net::GhostManager *gm = ( (Net::PacketStream *) server->findObject( (SimObjectId) kOnAddFirstClientStream ) )->getGhostManager();
         this->ghostParent = dynamic_cast<Vehicle *>( gm->resolveGhostParent( getNetIndex() ) );
      }
   }

   // Every path.
   if( getId() == 0 )
      getManager()->assignId( this, 0 );
   this->lastAttackerId = (Int32) getId();
   this->altVelocity.lastProgressTime = getManager()->getCurrentTime();
   itoa( (int) getId(), (char *) this->idString, kOnAddIdRadix );

   // Client: a white point light of range 9; the last two calls re-read the member.
   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
   {
      highlightLight = new TS::Light;
      TS::Light *light = highlightLight;
      light->setType( TS::Light::LightPoint );
      highlightLight->setIntensity( ColorF( 1.0f, 1.0f, 1.0f ) );
      highlightLight->setRange( 9.0f );
   }

   // Server: the AI task owner.
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      taskController = new SSAiTaskOwner;
   }

   // The four control axes unless the owner is the server manager.
   if( ownerClientId != ServerManagerId )
   {
      controlAxes[ 0 ] = new TimedTransition;
      controlAxes[ 1 ] = new TimedTransition;
      controlAxes[ 2 ] = new TimedTransition;
      controlAxes[ 3 ] = new TimedTransition;
   }

   // A saved-game client ghost that is ours posts message 0x16 to itself half a second ahead.
   if( getManager() != SimGame::get()->getManager( SimGame::SERVER )
       && gCampaignRoster.saveGameLoaded != 0
       && isLocallyOwned()
       && isGhost() )
   {
      SimMessageEvent::post( this, getManager()->getCurrentTime() + 0.5f, 0x16 );
   }

   // Client and ours: the "orbitCamera" object, when it is a SimCameraOrbit, has its orbit reset.
   if( getManager() != SimGame::get()->getManager( SimGame::SERVER )
       && isLocallyOwned() )
   {
      SimCameraOrbit *orbit = dynamic_cast< SimCameraOrbit * >( getManager()->findObject( kOnAddOrbitCameraName ) );
      if( orbit )
         orbit->resetOrbit();
   }

   return true;
}

// Vehicle::onRemove. Runs from SimManager::unregisterObject while the manager is
// still set. Which fields are nulled after release is as in the original (the highlight-set flag and
// the nav marker are not); the skin and the light are deleted without a null test.
//@WRITTEN 0x0046ba90 Vehicle::onRemove
void Vehicle::onRemove()
{
   saveHudSensorPrefs();

   if( weaponArray )
   {
      clearNotify( weaponArray );
      if( weaponArray->getManager() )
      {
         UInt8 mountTypes[ 13 ];
         memset( mountTypes, 0, 13 );
         mountTypes[ 0 ] = (UInt8) weaponArray->mounts.size();
         weaponArray->applyWeaponLoadout( mountTypes );
         weaponArray->deleteObject();
      }
      else
         delete weaponArray;
      weaponArray = 0;
   }

   if( explosionCarrierDebris )
      clearNotify( (SimObject *) explosionCarrierDebris );
   explosionCarrierDebris = 0;                                         // stored even when null

   delete [] skinName;
   skinName = 0;

   if( inHighlightSet )
      removeFromSet( (SimObjectId) SS_HIGHLIGHT_SET_ID );

   delete ( (UInt8 *) highlightLight );                                 // scalar delete, no null test
   highlightLight = 0;

   if( navMarker )
      manager->deleteObject( (SimObject *) navMarker );

   if( lockToneSfxHandle )
   {
      Sfx::Manager *sfx = Sfx::Manager::find( manager );
      if( sfx )
      {
         sfx->selectHandle( (SFX_HANDLE) lockToneSfxHandle );
         sfx->stop();
         sfx->release();
      }
      lockToneSfxHandle = 0;                                                // also when the lookup failed
   }

   if( gCampaignRoster.saveGameLoaded != 0
       && ownerClientId == kOnAddFirstClientStream )
      clearGlobalObjectVector();

   Parent::onRemove();
}

// Vehicle::onGroupAdd. Only the owned ghost on a client. The name "player" moves to
// this vehicle (a previous holder, found on the manager or else in GhostGroup, becomes
// "oldPlayer"), the client's ActionCoordinator (no null test) enters the play screen, and
// focusCamera("player") is evaluated. The parent's onGroupAdd is not called.
//@WRITTEN 0x0046bbe8 Vehicle::onGroupAdd
void Vehicle::onGroupAdd()
{
   if( isLocallyOwned()
    && SimGame::get()->getManager( SimGame::SERVER ) != manager
    && isGhost() )
   {
      SimObject *ghosts = manager->findObject( "GhostGroup" );
      SimObject *old    = manager->findObject( "player" );
      if( old == 0 && ghosts != 0 )
         old = ( (SimGroup *) ghosts )->findObject( "player" );
      if( old )
         old->assignName( "oldPlayer" );
      assignName( "player" );
      ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->enterPlayScreen();
      Console->evaluate( "focusCamera(\"player\");", false, 0, 0 );
   }
}

// Vehicle::onDeleteNotify. SimContainer::onDeleteNotify runs first. Then one of: the
// tracked target went (a server's locally controlled vehicle posts the attack order to itself,
// anything else clears the target), or the terrain, the weapon array or the explosion carrier
// went. The nav marker and the AI task controller are tested after every arm.
//@WRITTEN 0x0046bcb0 Vehicle::onDeleteNotify
void Vehicle::onDeleteNotify( SimObject *object )
{
   Parent::onDeleteNotify( object );

   if( object == trackedTarget )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager
          && isLocallyOwned() )
      {
         ssPostSquadOrder( 1, this, SS_SQUAD_CMD_ATTACK, 0, 0, 0 );
         // stable build: the attack order runs at once (runGuardedCallback ->
         // OrderAttack::execute -> setTrackedTarget( 0 )), but it is refused when this vehicle is itself being
         // deleted (Herc::processEvent: isRemoved), is a wreck (handleObjectEventWithChatter: destroyed type)
         // or is inside another order (runGuardedCallback drops it). 1.004 then kept trackedTarget on the
         // object that is freed right after this call, and the next setTrackedTarget / tick read it.
         if( trackedTarget == object )
         {
            if( isRemoved() )
               trackedTarget = 0;
            else
               setTrackedTarget( 0 );
         }
#line 1954
      }
      else
      {
         setTrackedTarget( 0 );
         if( (bool) isLocallyOwned() )
            if( computerRecord.exceedsAutoThreshold() )
               sensorRefreshPending = 1;
      }
   }
   else if( object == terrainObject )
   {
      terrainObject = 0;
      positionRecord.terrain = 0;
   }
   else if( object == weaponArray )
      weaponArray = 0;
   else if( object == explosionCarrierDebris )
   {
      eyeTransform = explosionCarrierDebris->transform;                  // 13 dwords, before the clear
      explosionCarrierDebris = 0;
   }

   if( object == (SimObject *) navMarker )
      navMarker = 0;

   if( taskController )
      taskController->clearTaskOnTargetDeleted( object );
}

// Vehicle::processEvent. Dispatches on the event type through a 25-entry jump table
// (types 0x453..0x46b) of which sixteen entries are the default arm.
//@WRITTEN 0x0046be20 Vehicle::processEvent
bool Vehicle::processEvent( const SimEvent *event )
{
   switch( event->type )
      {
      case SS_EV_IN_GAME_COMMAND:  return handleInGameCommand( (const SimActionEvent *) event );

      case SS_EV_WEAPON_CHARGE:  return updateWeaponChargeAndMounts( (SSVehicleTickEvent *) event );

      case SS_EV_DAMAGE_CHANGED:  return damageChanged( (DamageChangedEvent *) event );

      case SS_EV_TRIGGER_VOLUME:
         return checkTriggerVolumes( (SSTriggerVolumeEvent *) event );

      case SS_EV_TASK_COMMAND:  return applyTaskCommandToController( (TaskCommandEvent *) event );

      case SS_EV_DETACH_AND_DELETE:  return notifyDetachAndDeleteObject( (SSObjectEvent *) event );

      case LocalNavigationTimedOutEventType:  return notifyThenDeleteAttachedObject( (SSVehicleTickEvent *) event );

      case ESDestroyEventType:  return pullOffPartForEvent( (ESDestroyEvent *) event );

      case ESRegenEventType:  return detachAllParts( (ESRegenEvent *) event );

      case SS_EV_ARTILLERY:  return updateArtilleryState( (SSVehicleTickEvent *) event );

      case IssueOrderEventType:  return handleObjectEventWithChatter( (SSObjectEvent *) event );

      case SS_EV_RUN_TRIGGER:  return runTriggerForEventSource( (SSTriggerSourceEvent *) event );

      case SS_EV_SET_CONTROL_OBJECT:
         {
         SimGui::TSControl *o = (SimGui::TSControl *) this->getManager()->findObject( HudManagerId );
         if( o ) o->setObject( this, 0 );   // stable build: a server has no view                                      // SimGui::TSControl::setObject
         break;
         }

      case SS_EV_POP_ACTION_MAP:
         popObjectActionMap();
         break;                                                       // return discarded

      case SS_EV_ENTER_VEHICLE:
         {
         this->loadControlActionMap();                                                // virtual

         // The singleton, literal "Camera", and objectName.
         Console->setVariable( "Camera", this->getName() );

         if( !this->inDemoPlayback )
            // The static setter is called through the instance.
            SimGui::HudManager::get()->setViewportFlags( false, false );
         break;
         }

      case SimEditEventType:
         {
         const SimEditEvent *editEvent = (const SimEditEvent *) event;
         if( editEvent->editorId == 0x1f )
         {
            // One byte of the event into two globals, kept in step by this arm.
            gSSEditEventState = editEvent->state;
            gSSEditEventStateCopy = gSSEditEventState;
         }
         break;
         }

      case NavMarkerEventType:
         {
         const ESNavMarkerEvent *navEvent = (const ESNavMarkerEvent *) event;
         if( navEvent->marker )
         {
            navEvent->marker->setDisplayable( navEvent->flag );
            esRefreshOrderTarget( this, navEvent->marker->markerId ); // reload after callback
         }
         break;
         }

      case SS_EV_SET_TRANSFORM:
         {
         // The event carries a TMat3F, passed by value.
         this->setPosition( ( (SSHEWarpMovementToEventTransformEv *) event )->transform, true );

         this->publishedTransform = ( (SSHEWarpMovementToEventTransformEv *) event )->transform;
         break;
         }

      // Every other type goes to SimObject::processEvent.
      default:
         return SimObject::processEvent( event );
      }

   return true;
}

enum ScanTargetOutcome                 // IDACTION_SCAN_TARGET: what the scan reports, a later failed test overwriting an earlier one
{
   ScanOk = 0,
   ScanOutOfRange = 1,
   ScanBehind = 2,
   ScanComputerDamaged = 3,
   ScanNoTarget = 4
};

enum VehicleTickSubType                   // SSVehicleTickEvent::subType, named by what its arm does
{
   TickDestroyed = 0,
   TickWeaponDestroyed = 5,
   TickFindTerrain = 6,
   TickPilotHit = 7,
   TickPilotDeath = 8,
   TickShieldCapNotReady = 9,
   TickShieldCapBackfire = 10,
   TickShieldCapUse = 11,
   TickReactorCapNotReady = 12,
   TickReactorCapBackfire = 13,
   TickReactorCapUse = 14,
   TickTurbineBoostOff = 15,
   TickRocketBoostOff = 16,
   TickArtilleryMissed = 17,
   TickArtilleryHit = 18,
   TickArtilleryOutOfRange = 19,
   TickArtilleryInRange = 20,
   TickReactorDestroyed = 21,
   TickSPClientInit = 22,
   TickTargetDestroyed = 23,
   TickResetPartsAndSubsystems = 24
#if STARSIEGE_VERSION >= 1004
   ,
   TickKickCheater = 25                  // 1.004: the server kicks a client whose vehicle failed the check
#endif
};

// Vehicle::processEvent's 0x401 arm: a 25-case sub-dispatcher on the event's subtype
// through a jump table. Cases 2, 3 and 4 share a handler, case 21 sits out of order, and case 5
// falls through into case 6. Eight cases only play a sound, five run scripts, one marks the
// vehicle destroyed, one runs the single-player console bring-up, one posts a chat line and one
// re-posts itself half a second later. It returns true except for subtype 1 and any above 0x18.
// Cases 8 and 21 destroy the vehicle through Damage::applyAmount, whose by-value entry is one
// register candidate more in each: 1.004's case 25 pushes case 21's below the cut, where it is
// stored before the call and loaded as the argument.
//@WRITTEN 0x0046c0c0 Vehicle::updateArtilleryState
bool Vehicle::updateArtilleryState( SSVehicleTickEvent *ev )
{
   // Subtype 1 has no arm and takes the default.
   switch( ev->subType )
   {
      //--- 0 ---------------------------------------------------------------------------------
      case TickDestroyed:
         destructionState = Removed;
         break;

      //--- 2, 3, 4 ---------------------------------------------------------------------------
      case ImpactHardLanding:
      case ImpactWall:
      case ImpactVehicle:
         respondToImpact( ev->subType );
         break;

      //--- 5 (falls through into 6) ----------------------------------------------------------
      case TickWeaponDestroyed:
         if( destructionState == 0 )
         {
            if( eventChatterTimer.getElapsed() > 5.0f )
            {
               eventChatterTimer.reset();
               postTeamAdjustedChatMessage( IDCV_WEAPON_DESTROYED, 0 );
            }
         }

      //--- 6 ---------------------------------------------------------------------------------
      case TickFindTerrain:
         if( terrainObject == 0 )
         {
            SimTerrain *cast;
            terrainObject = cast = dynamic_cast< SimTerrain * >(
               ( getManager() )->findObject( 8 ) );

            if( cast != 0 )
            {
               positionRecord.setTerrain( cast );
               deleteNotify( terrainObject );
            }
            else
            {
               // The cast failed: post this same subtype 6 back half a second later.
               SimMessageEvent::post( this, ( getManager() )->getCurrentTime() + 0.5f, TickFindTerrain );
            }
         }
         break;

      //--- 7 ---------------------------------------------------------------------------------
      case TickPilotHit:
         Sfx::Manager::Play( getManager(), IDSFX_PILOT_HIT );
         break;

      //--- 8 ---------------------------------------------------------------------------------
      case TickPilotDeath:
         // The fade and chat arm runs when the object is not on the server manager and is ours.
         if( SimGame::get()->getManager( SimGame::SERVER ) != getManager()
             && isLocallyOwned() )
         {
            findHudObject( getManager() )
               ->beginFade( ColorF( 0.3f, 0.0f, 0.01f ), 1, 0.1f );

            PlayerManager::get( getManager() )->postChatTextEvent(
               SimTagDictionary::getString( IDSTR_PILOT_DEATH ) );
            return true;
         }

         if( destructionState == 0 )
         {
            Damage::Component *entry;
            if( ( getType() & SSFlyerObjectType ) )
            {
               if( esDamageRecord.isKeyMapped( 0x24 ) )
                  entry = esDamageRecord.findEntryByCode( 0x24 );
               else
                  entry = esDamageRecord.findEntryByCode( 0x25 );
            }
            else if( ( getType() & SSTankObjectType ) )
            {
               if( esDamageRecord.isKeyMapped( 0x0d ) )
                  entry = esDamageRecord.findEntryByCode( 0x0d );
               else
                  entry = esDamageRecord.findEntryByCode( 0x0e );
            }
            else
               entry = esDamageRecord.findEntryByCode( 0 );

            esDamageRecord.destroyedVec.clear();
            esDamageRecord.applyAmount( entry, 9.999999848243207e+30f );
#if STARSIEGE_VERSION >= 1004
            ssCreditAlliedAttacker = true;
            areaRunPartDestructionWalk( 0 );
            ssCreditAlliedAttacker = false;
#else
            areaRunPartDestructionWalk( 0 );
#endif
         }
         break;

      //--- 21 (the table points backwards) -------------------------------------
      case TickReactorDestroyed:
         if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
         {
            postTeamAdjustedChatMessage( IDCV_REACTOR_DESTROYED, 0 );
            return true;
         }

         if( destructionState == 0 )
         {
            Damage::Component *entry;
            if( ( getType() & SSFlyerObjectType ) )
            {
               if( esDamageRecord.isKeyMapped( 0x24 ) )
                  entry = esDamageRecord.findEntryByCode( 0x24 );
               else
                  entry = esDamageRecord.findEntryByCode( 0x25 );
            }
            else if( ( getType() & SSTankObjectType ) )
            {
               if( esDamageRecord.isKeyMapped( 0x0d ) )
                  entry = esDamageRecord.findEntryByCode( 0x0d );
               else
                  entry = esDamageRecord.findEntryByCode( 0x0e );
            }
            else
               entry = esDamageRecord.findEntryByCode( 0 );

            // The component word is read twice, as in the original.
            if( reactorState.isDisabled() )
               vehicleStateFlags |= SS_VEHICLE_STATE_COMPONENT_GONE;

            esDamageRecord.destroyedVec.clear();
            esDamageRecord.applyAmount( entry, 9.999999848243207e+30f );
            areaRunPartDestructionWalk( 0 );
         }
         break;

      //--- 9 .. 16 : eight sound-only cases --------------------------------------------------
      case TickShieldCapNotReady:
         Sfx::Manager::Play( getManager(), IDSFX_SHIELD_CAP_NOTREADY );
         break;
      case TickShieldCapBackfire:
         shieldCapacitorRecord.level = 0.0f;
         Sfx::Manager::Play( getManager(), IDSFX_SHIELD_CAP_BACKFIRE );
         break;
      case TickShieldCapUse:
         Sfx::Manager::Play( getManager(), IDSFX_SHIELD_CAP_USE );
         break;
      case TickReactorCapNotReady:
         Sfx::Manager::Play( getManager(), IDSFX_REACTOR_CAP_NOTREADY );
         break;
      case TickReactorCapBackfire:
         capacitorRecord.level = 0.0f;
         Sfx::Manager::Play( getManager(), IDSFX_REACTOR_CAP_BACKFIRE );
         break;
      case TickReactorCapUse:
         Sfx::Manager::Play( getManager(), IDSFX_REACTOR_CAP_USE );
         break;
      case TickTurbineBoostOff:
         Sfx::Manager::Play( getManager(), IDSFX_TURBINE_BOOST_OFF );
         break;
      case TickRocketBoostOff:
         Sfx::Manager::Play( getManager(), IDSFX_ROCKET_BOOST_OFF );
         break;

      //--- 17 --------------------------------------------------------------------------------
      case TickArtilleryMissed:
         if( trackedTarget != 0 )
         {
            char buf[ 32 ];
            itoa( ( trackedTarget )->getId(), buf, 10 );
            callVehicleScript( this, 4, &scriptOnMessage, idString,
                                 "ArtilleryMissed", buf );
         }
         break;

      //--- 18 --------------------------------------------------------------------------------
      case TickArtilleryHit:
         if( trackedTarget != 0 )
         {
            char buf[ 32 ];
            itoa( ( trackedTarget )->getId(), buf, 10 );
            callVehicleScript( this, 4, &scriptOnMessage, idString,
                                 "ArtilleryHit", buf );
            commandFlags.set( 0x10000, false );
         }
         break;

      //--- 19 --------------------------------------------------------------------------------
      case TickArtilleryOutOfRange:
         if( trackedTarget != 0 )
         {
            char buf[ 32 ];
            itoa( ( trackedTarget )->getId(), buf, 10 );
            callVehicleScript( this, 4, &scriptOnMessage, idString,
                                 "ArtilleryOutOfRange", buf );

            // A NaN falls through, as a zero does.
            if( getPrimaryPartThreshold() == 0.0f )
            {
               // The attack order is handed to the vehicle's own processEvent.
               ssPostSquadOrder( 1, this, SS_SQUAD_CMD_ATTACK, 0, 0, 0 );
            }
         }
         break;

      //--- 20 --------------------------------------------------------------------------------
      case TickArtilleryInRange:
         if( trackedTarget != 0 )
         {
            char buf[ 32 ];
            itoa( ( trackedTarget )->getId(), buf, 10 );
            callVehicleScript( this, 4, &scriptOnMessage, idString,
                                 "ArtilleryInRange", buf );
         }
         break;

      //--- 22 --------------------------------------------------------------------------------
      case TickSPClientInit:
         if( inDemoPlayback == 0 )
         {
            if( Console->isFunction( "onSPClientInit" ) )
            {
               Console->evaluate( "focusServer();",    true, 0, 0 );
               Console->evaluate( "onSPClientInit();", true, 0, 0 );
               Console->evaluate( "focusClient();",    true, 0, 0 );
            }
         }
         break;

      //--- 23 --------------------------------------------------------------------------------
      case TickTargetDestroyed:
         if( destroyedTargetId != 0 )
         {
            char buf[ 32 ];
            itoa( destroyedTargetId, buf, 10 );
            callVehicleScript( this, 4, &scriptOnMessage, idString,
                                 "TargetDestroyed", buf );
            destroyedTargetId = 0;
         }
         break;

      //--- 24 --------------------------------------------------------------------------------
      case TickResetPartsAndSubsystems:
         commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED, false );
         resetPartsAndSubsystems();
         break;

#if STARSIEGE_VERSION >= 1004
      //--- 25 (1.004) -----------------------------------------------------------------------
      case TickKickCheater:
         {
         Net::CSDelegate *delegate = (Net::CSDelegate *) getManager()->findObject( SimCSDelegateId );
         PlayerRep *rep = PlayerManager::get( getManager() )->findEntryByVehicle( this );
         if( delegate && rep )
         {
            delegate->kick( rep->id, SimTagDictionary::getString( IDSTR_ADN_KICK_CHEATER ) );
            Console->printf( "cheater kicked, vehicle definition id=%i (%s)",
                             vehicleDefinition->definitionId,
                             SimTagDictionary::getString( vehicleDefinition->displayNameTag ) );
         }
         }
         break;
#endif

      default:
         return false;
   }
   return true;
}

// Vehicle event 0x469: formats the event source's SimObjectId as decimal into an
// eight-byte stack buffer and calls the object's trigger script with four arguments. Always
// returns true.
bool Vehicle::runTriggerForEventSource( SSTriggerSourceEvent *ev )
{
   char idText[ 8 ];

   itoa( ev->source->getId(), idText, 10 );

   const char *teamName = getDisplayName( -1 );

   // The script slot is passed by address, the id string as a plain buffer.
   callVehicleScript( this, 4,
                        &scriptOnScan,
                        idString,
                        idText,
                        teamName );
   return true;
}

// Vehicle event 0x451: latches the event's byte, whatever it is, into the vehicle
// (the byte Vehicle::processQuery's query 0x496 returns raw). Always returns true.
//@WRITTEN 0x0046ca54 ssVehicleEvent46ca54
bool Vehicle::damageChanged( DamageChangedEvent *ev )
{
   latchedFlagByte = ev->entering;
   return true;
}

// Vehicle event 0x452: a trigger volume was entered or left. The two paths are not
// mirror images. Enter appends {id, type} to the touch list, sets mask bit 8, applies the
// proximity gate, then calls the script with three arguments. Leave finds the id in the list and
// removes it, then applies the same gate, with no mask bit and no script call.
// The proximity gate: when the other object's owner is the server manager the change is applied
// only if the other position minus ours is under kTriggerRadius; otherwise always. The third
// argument of applyEnabledStateChange is 0 on enter and 1 on leave.
// The distance is written out at both uses: an inline helper makes bcc32 spill the vehicle and
// the event. The touch list is a member expression at every use, not a hoisted reference.
static inline float trigDistance( const Point3F &them, const Point3F &self )
{
   Point3F d = them;
   d -= self;
   return d.len();
}

bool Vehicle::checkTriggerVolumes( SSTriggerVolumeEvent *ev )
{
   char idText[ 12 ];
   if( ev->entering )
      {
      // The pair is built in two stack slots first and copied in afterwards, so the resize cannot
      // invalidate it.
      Vector<Targeteur> &touch = touchList;
      Targeteur pair( ev->vehicle->getId(), ev->vehicle->ownerClientId );
      touch.push_back( pair );

      setMaskBits( NetMaskRegionStates );

      // The owner and the position are re-read from the event.
      if( ev->vehicle->ownerClientId != ServerManagerId ||
          trigDistance( ev->vehicle->transform.p, transform.p ) < kTriggerRadius )
         applyEnabledStateChange( ev->vehicle->ownerClientId, 0 );

      // The script callback, three arguments.
      itoa( ev->vehicle->getId(), idText, 10 );
      callVehicleScript( this, 3, &scriptOnTargeted, idString, idText );
      }
   else
      {
      // Leave: a linear scan for the leaving object's id; the loop is left after one removal.
      SimObjectId leavingId = ev->vehicle->getId();
      for( Targeteur *p = touchList.begin(); p != touchList.end(); p++ )
         {
         if( p->id != leavingId )
            continue;

         touchList.erase( p );

         if( ev->vehicle->ownerClientId != ServerManagerId ||
             trigDistance( ev->vehicle->transform.p, transform.p ) < kTriggerRadius )
            applyEnabledStateChange( ev->vehicle->ownerClientId, 1 );
         break;
         }
      }
   return true;
}

// The manager is an inline parameter here: the callers keep it in a frame home or a register for the
// findObject call (handleInGameCommand's ignore toggle, postTeamAdjustedChatMessage's tail).
inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}

//@WRITTEN 0x0046cc8c Vehicle::handleInGameCommand
bool Vehicle::handleInGameCommand( const SimActionEvent *ev )
{
   bool  record = false;                                            // BL
   PlayerPacketStreamClient *psc;
   bool notSaveGame = !gCampaignRoster.saveGameLoaded;

   // The arms are in the original body order, not id order.
   switch( ev->action )
      {
      // Map view. Three early returns of true.
      case IDACTION_MAP_VIEW:
         {
         // The client's PlayerPacketStreamClient by id, through the manager's virtual findObject.
         psc = (PlayerPacketStreamClient *) getManager()->findObject( PlayerPSCId );
         // Not the server and the stream is in playback mode, as in Vehicle::onAdd.
         bool blocked = !psc->ssIsServer()
            && psc->getOwner()->getStreamMode() == Net::PacketStream::PlaybackMode;
         if( blocked )
            return true;

         if( Console->getBoolVariable( kCameraLockFocus, false ) )
            return true;
         psc;

         // findObject by name, then the inline dynamic_cast to SimGui::Canvas.
         SimGui::Canvas *holder = dynamic_cast<SimGui::Canvas *>( getManager()->findObject( kSimCanvas ) );
         if( holder->getContentControl()->getTag() != IDGUI_MAP_VIEW )
            {
            Console->evaluate( kGuiLoadMapView, true, 0, 0 );
            Console->setBoolVariable( kClientInMapView, true );
            }
         return true;
         }

      case IDACTION_TOGGLE_NAME_TAG:
         nameTagEnabled = !nameTagEnabled;
         break;

      // The sample's sign, not a toggle.
      case IDACTION_SET_NAME_TAG:
         nameTagEnabled = ev->fValue > kZero;
         break;

      // A bare set; it does not set the record flag.
      case IDACTION_DROP_MARKER:
         commandFlags |= SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST;
         break;

      // The six weapon actions share one arm; the action id is passed on, so the callee does the
      // sub-selection. The record flag is set before the call.
      case IDACTION_WEAPON_SELECT:
      case IDACTION_WEAPON_GROUP_SELECT:
      case IDACTION_WEAPON_ADJ:
      case IDACTION_WEAPON_GROUP_ADJ:
      case IDACTION_WEAPON_MODE_SELECT:
      case IDACTION_WEAPON_GROUP_TOGGLE:
         record = true;
         weaponArray->handleWeaponGroupAction( ev->action,
                                    ev->fValue );
         break;

      // No record flag.
      case IDACTION_USE_SPECIAL:
         postLoadoutActionEvents( ev->fValue );
         break;

      // Single-player only. The five byte writes are in original order.
      case IDACTION_GENERAL_COMMAND:
         {
         if( notSaveGame )
            break;
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
                        getManager()->findObject( HudManagerId ) );
         if( hud )
            {
            gSSOrderMenuGeneral = 1;
            gSSOrderMenuActive  = 1;
            gSSOrderMenuSquad[ 0 ]  = 0;
            gSSOrderMenuSquad[ 1 ]  = 0;
            gSSOrderMenuSquad[ 2 ]  = 0;
            hud->refreshHudElementIfShown( 0x10 );
            }
         break;
         }

      // Single-player only.
      case IDACTION_ORDER_SQUADMATE_1:
         {
         if( notSaveGame )
            break;
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
                        getManager()->findObject( HudManagerId ) );
         if( hud == 0 )
            break;
         gSSOrderMenuGeneral = 0;
         gSSOrderMenuActive  = 1;
         gSSOrderMenuSquad[ 0 ]  = 1;
         hud->refreshHudElementIfShown( 0x10 );

         orderSquadmate( SimGame::get()->getManager( SimGame::SERVER ), kSquadmate1, 1.0f, 1.0f );
         break;
         }

      // Single-player only.
      case IDACTION_ORDER_SQUADMATE_2:
         {
         if( notSaveGame )
            break;
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
                        getManager()->findObject( HudManagerId ) );
         if( hud == 0 )
            break;
         gSSOrderMenuGeneral = 0;
         gSSOrderMenuActive  = 1;
         gSSOrderMenuSquad[ 1 ]  = 1;
         hud->refreshHudElementIfShown( 0x10 );

         orderSquadmate( SimGame::get()->getManager( SimGame::SERVER ), kSquadmate2, 1.0f, 1.0f );
         break;
         }

      // Single-player only.
      case IDACTION_ORDER_SQUADMATE_3:
         {
         if( notSaveGame )
            break;
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
                        getManager()->findObject( HudManagerId ) );
         if( hud == 0 )
            break;
         gSSOrderMenuGeneral = 0;
         gSSOrderMenuActive  = 1;
         gSSOrderMenuSquad[ 2 ]  = 1;
         hud->refreshHudElementIfShown( 0x10 );

         orderSquadmate( SimGame::get()->getManager( SimGame::SERVER ), kSquadmate3, 1.0f, 1.0f );
         break;
         }

      // Single-player only. The loop runs 1..3 over "PlayerSquad\squadmate%i" and, unlike the
      // three single arms, uses (0.3f, 0.5f); the manager is fetched once, outside the loop.
      case IDACTION_ORDER_ALL_SQUADMATES:
         {
         if( notSaveGame )
            break;
         SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
                        getManager()->findObject( HudManagerId ) );
         if( hud == 0 )
            break;
         gSSOrderMenuGeneral = 0;
         gSSOrderMenuActive  = 1;
         gSSOrderMenuSquad[ 0 ]  = 1;
         gSSOrderMenuSquad[ 1 ]  = 1;
         gSSOrderMenuSquad[ 2 ]  = 1;
         hud->refreshHudElementIfShown( 0x10 );

         {
         SimManager *manager = SimGame::get()->getManager( SimGame::SERVER );
         Int32 i;
         for( i = 1; i < 4; i++ )
            {
            Vehicle *mate = (Vehicle *) manager->findObject( avar( kSquadmateFmt, i ) );
            if( mate != 0 )
               mate->maybePostRandomChatMessage( 0, 2, 0.3f, 0.5f, 0 );
            }
         }
         break;
         }

      // One xor of a command flag, and no record flag.
      case IDACTION_CAMOUFLAGE:
         commandFlags ^= 0x40;
         break;

      case IDACTION_USE_SHIELD_CAPACITOR:
         {
         if( shieldCapacitorRecord.typeRow == 0 )
            break;
         if( scaledRecordBlocked( &shieldCapacitorRecord ) )
            break;
         record = true;
         commandFlags |= SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON;
         computeSecondarySubsystemStatus();
         break;
         }

      case IDACTION_USE_REACTOR_CAPACITOR:
         {
         if( capacitorRecord.typeRow == 0 )
            break;
         if( scaledRecordBlocked( &capacitorRecord ) )
            break;
         record = true;
         commandFlags |= SS_VEHICLE_COMMAND_CAPACITOR_ON;
         computeSubsystemStatusCode();
         break;
         }

      // No record flag on this arm.
      case IDACTION_TURBO:
         {
         if( turbineBoostRecord.typeRow == 0 )
            break;
         if( turboRecordBlocked( &turbineBoostRecord ) )
            break;
         if( commandFlags.test( 0x20 ) )
            break;
         if( testStatusFlagU( 0x10 ) )
            break;
         commandFlags |= SS_VEHICLE_COMMAND_TURBINE_BOOST_ON;
         break;
         }

      // No gate, no record flag.
      case IDACTION_TARGET_SELECTED:
         pickTargetByRay();
         break;

      // The record flag is set before the first gate, so a this without the mounted-type bit
      // still records the command. The second gate reads the very bit the else branch writes:
      // once set, this action does nothing more.
      case IDACTION_SPOT:
         {
         record = true;
         if( ( mountState.mountedTypeBytes[ 1 ] & 0x08 ) == 0 )
            break;
         if( commandFlags.test( 0x10000 ) )
            break;

         if( trackedTarget == 0 )
            {
            if( !( ev->fValue > kZero ) )
               break;
            ssPostChatMessage( getManager(),
                                    getManager()->getId(),
                                    IDCH_COMPUTER,
                                    SimTagDictionary::getString( IDSTR_LTADS_REQUIRES_TARGET ),
                                    0, 0 );
            break;
            }

         commandFlags.set( 0x10000, ev->fValue > kZero );
         break;
         }

      // An outcome index 0..4 selects the text and voice through a five-entry jump table. The
      // later tests overwrite the earlier outcome, so "computer damaged" wins over "out of range"
      // wins over "behind". SSComputerRecord::scanRange is called twice with the same argument and the
      // results multiplied, not cached; the comparison is range squared against the squared
      // distance, with no square root.
      case IDACTION_SCAN_TARGET:
         {
         record = true;
         Int32 outcome = ScanOk;

         if( trackedTarget == 0 )
            {
            outcome = ScanNoTarget;
            }
         else
            {
            Point3F pos;
            if( !getTrackedTargetPosition( &pos.x ) )
               outcome = ScanBehind;

            pos -= publishedTransform.p;

            if( m_asm_dot3( &pos, &pos ) > computerRecord.scanRange()
                                           * computerRecord.scanRange() )
               outcome = ScanOutOfRange;

            if( !computerOnline( &computerRecord ) )
               outcome = ScanComputerDamaged;
            }

         // `voice` starts at 0 and only two arms set it. Outcome above 4 would post the pooled
         // empty string; it is unreachable.
         {
         const char *text  = "\0";   // the pool holds two NUL bytes here: a "" would leave one
         Int32       voice = 0;

         switch( outcome )
            {
            case ScanOk:
               voice = IDCV_SCANNING;
               text  = SimTagDictionary::getString( IDSTR_SCANNING );
               break;

            case ScanOutOfRange:
               {
               // scanRecordLevel is an inline over the computer record.
               if( !( scanRecordLevel( &computerRecord ) >= kQuarter ) )
                  voice = IDCV_COMPUTER_DAMAGED;
               text = SimTagDictionary::getString( IDSTR_SCAN_OUT_OF_RANGE );
               break;
               }

            case ScanBehind:
               text = SimTagDictionary::getString( IDSTR_SCAN_BEHIND );
               break;

            case ScanComputerDamaged:
               voice = IDCV_COMPUTER_DAMAGED;
               text  = SimTagDictionary::getString( IDSTR_SCAN_COMPUTER_DAMAGED );
               break;

            case ScanNoTarget:
               text = SimTagDictionary::getString( IDSTR_SCANNING_REQUIRES_TARGET );
               break;
            }

         Int32 zero = 0;                                   // a frame temporary, as in the original
         ssPostReferencedChatMessage( getManager(),
                                 getManager()->getId(),
                                 IDCH_COMPUTER,
                                 text, zero );

         if( voice != 0 )
            postTeamAdjustedChatMessage( voice, 0 );

         if( outcome != ScanOk )
            break;

         commandFlags |= 0x8000;
         refreshTargetDisplayTags();
         }
         break;
         }

      case IDACTION_SENSOR_MODE_TOGGLE:
         record = true;
         sensorRecord.toggleMode();
         break;

      case IDACTION_SENSOR_RANGE_TOGGLE:
         record = true;
         sensorRecord.stepDetailScaleUp();
         break;

      // The sample clamped to [0.01f, 1.0f], min then max, both bounds immediates.
      case IDACTION_SENSOR_RANGE_SET:
         {
         record = true;
         float value = ev->fValue;
         float lo    = 0.01f;                                        // 0x3c23d70a
         float hi    = 1.0f;                                         // 0x3f800000
         // Borland's min/max templates return a reference.
         sensorRecord.detailScale = max( lo, min( value, hi ) );
         break;
         }

      // One arm for both; the enemy/friendly choice is handed on as the second argument. No record.
      case IDACTION_TARGET_CLOSEST_ENEMY:
      case IDACTION_TARGET_CLOSEST_FRIENDLY:
         if( !computerRecord.exceedsClosestThreshold() )
            break;
         updateSensorContactsAndEffects( ev->action == IDACTION_TARGET_CLOSEST_ENEMY );
         break;

      // The sample's sign picks next or previous, and the enemy/friendly flag is recomputed in
      // each branch. No record flag.
      case IDACTION_TARGET_ADJ_ENEMY:
      case IDACTION_TARGET_ADJ_FRIENDLY:
         if( !computerRecord.exceedsClosestThreshold() )
            break;
         if( ev->fValue > kZero )
            targetNextContact( ev->action == IDACTION_TARGET_ADJ_ENEMY );
         else
            targetPrevContact( ev->action == IDACTION_TARGET_ADJ_ENEMY );
         break;

      // One xor, then the record flag.
      case IDACTION_REACTOR:
         commandFlags ^= 0x80;
         record = true;
         break;

      case IDACTION_NAVPOINT_NEXT:
         record = true;
         refreshOrderTargetAndNextMarker();
         break;

      case IDACTION_NAVPOINT_PREV:
         record = true;
         refreshOrderTargetAndPrevMarker();
         break;

      // The sample is truncated to an integer for the marker id.
      case IDACTION_NAVPOINT_SET:
         record = true;
         esRefreshOrderTarget(
            this,
            (Int32) ev->fValue );
         break;

      // target = 0.6f + ( f(computer) - 0.6f ) * max( 0.0f, sample ). 0.6f is also what
      // SSComputerRecord::zoomFactor returns when the computer is missing, so a destroyed computer pins
      // the target there.
      case IDACTION_ZOOM_SET:
         {
         record = true;
         // Borland's reference-returning max: the 0.0f is a frame temporary and the sample is
         // passed by reference.
         setZoomTarget( ( computerRecord.zoomFactor() - kZoomBase )
                          * max( 0.0f, ev->fValue )
                          + kZoomBase );
         break;
         }

      // t = scopeRange + ( f(computer) - 0.6f ) * sample, clamped above to 0.6f (an immediate) and
      // then below to f(computer), evaluated a second time. The upper clamp comes first, so when
      // f(computer) exceeds 0.6f the lower bound wins.
      case IDACTION_ZOOM_ADJ:
         {
         record = true;
         float t = ( computerRecord.zoomFactor() - kZoomBase )
                   * ev->fValue;
         t = scopeRange + t;
         t = min( 0.6f, t );                                         // 0x3f19999a
         t = max( computerRecord.zoomFactor(), t );
         setZoomTarget( t );
         break;
         }

      // The six shield actions share one arm. The whole event is handed on together with "is this
      // this on the server manager"; if the shield's on-byte then went from clear to set,
      // the shield-on sound is played.
      case IDACTION_SHIELD:
      case IDACTION_SHIELD + 1:
      case IDACTION_SHIELD + 2:
      case IDACTION_SHIELD + 3:
      case IDACTION_SHIELD + 4:
      case IDACTION_SHIELD_ROTATION_SET:
         {
         record = true;
         UInt8 wasOn = shieldRecord.switchedOn;

         shieldRecord.dispatchSubsystemToggleOrRelease( ev,
            SimGame::get()->getManager( SimGame::SERVER )
               == getManager() );

         if( wasOn != 0 )
            break;
         if( shieldRecord.switchedOn == 0 )
            break;

         Sfx::Manager::Play( getManager(),
                             IDSFX_SHIELD_ON );
         break;
         }

      // The enabled flag is read again after the call to choose the announcement; the callee
      // writes it. The record flag is set between the argument setup and the call.
      case IDACTION_ECM_TOGGLE:
         {
         if( ecmRecord.typeRow == 0 )
            break;
         if( enabledRecordBlocked( &ecmRecord ) )
            break;

         SSEnabledRecord *rec = &ecmRecord;
         Reactor *reactor = &reactorState;
         record = true;
         rec->setEcmEnabledState( !rec->enabled, reactor );

         if( rec->enabled )
            postTeamAdjustedChatMessage( IDCV_ECM_ON, 0 );
         else
            postTeamAdjustedChatMessage( IDCV_ECM_OFF, 0 );
         break;
         }

      // The same shape, a different setEnabledState instance.
      case IDACTION_THERMAL_DIFFUSER_TOGGLE:
         {
         if( thermalRecord.typeRow == 0 )
            break;
         if( enabledRecordBlocked( &thermalRecord ) )
            break;

         SSEnabledRecord *rec = &thermalRecord;
         Reactor *reactor = &reactorState;
         record = true;
         rec->setThermalEnabledState( !rec->enabled, reactor );

         if( rec->enabled )
            postTeamAdjustedChatMessage( IDCV_TDIFF_ON, 0 );
         else
            postTeamAdjustedChatMessage( IDCV_TDIFF_OFF, 0 );
         break;
         }

#if STARSIEGE_VERSION >= 1004
      // 1.004: "Ignore target chat on/off": the tracked target's player is added to or taken off
      // the chat scheduler's ignore list. No record flag.
      case IDACTION_IGNORE_TOGGLE:
         {
         if( trackedTarget == 0 )
            break;
         Vehicle *target = dynamic_cast<Vehicle *>( trackedTarget );
         if( target == 0 )
            break;
         SimObjectId player = target->ownerClientId;
         ChatScheduler *chat = ChatScheduler::find( getManager() );
         chat->ignorePlayer( player, !chat->isIgnored( player ) );
         break;
         }
#endif

      // Every unhandled id returns false without visiting the record tail.
      default:
         return false;
      }

   if( record && demoRecordingActive )
      recordCommandPacket( ev );

   return true;
}

// Vehicle::processEvent's 0x420 arm (a SimTriggerEvent: its action is the subtype); it switches on it and only Heal (3) and Reload (4)
// do anything. Heal is a mount refit: it snapshots the drain, resets the charge state
// and, on failure, looks for a slot to build a Weapon into. Reload is the ammo/charge
// integrator; its two loops are not mirror images, so both are written out. Anything else
// returns false.
//@WRITTEN 0x0046da64 Vehicle::updateWeaponChargeAndMounts
bool Vehicle::updateWeaponChargeAndMounts( SSVehicleTickEvent *ev )
{
   switch( ev->subType )
   {
      case SimTriggerEvent::Heal:
      {
         ESDamage *damage = &esDamageRecord;

         // The snapshot before anything changes; it is compared for equality only, at the end.
         const UInt32 drainBefore = damage->packRegionDamageStates();

         if( damage->resetWeaponChargeState( 0, ev->value ) )
         {
            setMaskBits( NetMaskDamageState );
            this->areaRunPartDestructionWalk( (SimDamageEvent *) 0 );   // = ssTickBigVehicleWalk( this, 0 ), whose (void *) cast clang refuses
            // falls through to the drain compare
         }
         else if( ev->value > 0.0f )
         {
            Int32 i;
            WeaponArray *wa = weaponArray;

            // Two guards: a null array, and an array that is already full.
            if( wa != 0 && wa->weaponCount() < wa->mounts.size() )
            {
               // The slot search stops on an empty slot only when the type-list flag is clear or
               // the slot's type id byte is non-zero, i.e. an empty slot with something to build.
               // The flag and the id list are read through the vehicle's own pointer each time.
               for( i = 0; i < wa->mounts.size(); i++ )
               {
                  // The bound is re-tested inside getMountItem; a failure yields a null item.
                  Weapon *item = wa->getMountItem( i );

                  if( item == 0
                      && ( weaponArray->hasTypeListFC == 0
                           || weaponArray->typeList.bytes[ i + 1 ] != 0 ) )
                     break;
               }

               // Running off the end is a no-op that skips the drain compare. So do a null array,
               // a clear type-list flag and an unknown type id: they return true at once.
               if( i == wa->mounts.size() )
                  break;

               WeaponArray *waNow = weaponArray;
               if( waNow == 0 )
                  break;
               if( waNow->hasTypeListFC == 0 )
                  break;

               // The type id is an unsigned byte.
               const Int32 typeId = waNow->typeList.bytes[ i + 1 ];
               if( findGlobalTypeById( typeId ) == 0 )
                  break;

               // The constructor is skipped on a null allocation, the rest is not: a original
               // hazard, reproduced rather than guarded.
               Weapon *weapon = new Weapon( typeId );

               Weapon *slot = 0;
               getManager()->addObject( weapon );

               // Puts the new weapon in the slot; nothing is removed on this path.
               wa->putMountedItem( i, weapon, &slot );

               setMaskBits( NetMaskMountState );
            }
         }

         // The snapshot after, compared for equality with the one before.
         if( esDamageRecord.packRegionDamageStates() != drainBefore )
            setMaskBits( NetMaskRegionStates );

         break;
      }

      // The ammo/charge integrator.
      case SimTriggerEvent::Reload:
      {
         // clamp( dt / 100, -1, +1 ), the divide done as a multiply by an 80-bit 0.01. dt is
         // re-read from the event at every use, so no local copy of it is taken. A NaN dt lands
         // on -1.0f.
         float step;
         if( ev->value > 99.0f )
            step = 1.0f;
         else if( ev->value < -99.0f )
            step = -1.0f;
         else
            step = (float) ( 0.01L * (long double) ev->value );   // TBYTE pool literal

         if( ev->value > 0.0f )
         {
            // The charge loop. The array pointer is hoisted here and reloaded in the decay loop.
            WeaponArray *wa = weaponArray;
            for( Int32 i = 0; i < wa->mounts.size(); ++i )
            {
               Weapon *item = wa->getMountItem( i );

               if( item == 0 )
                  continue;
               if( item->typeDefinition->usesAmmo == 0 )
                  continue;

               const Int32 ceiling = item->ammoCapacity;
               Int32 delta = (Int32) ( (long double) ceiling * (long double) step );
               // The delta is floored at 1 before the add.
               if( delta < 1 )
                  delta = 1;
               delta += item->ammoCount;
               if( delta > ceiling )
                  delta = ceiling;
               item->ammoCount = delta;
               setMaskBits( NetMaskPartDamage );
            }
         }
         else
         {
            // The decay loop is not the mirror of the one above: no floor on the delta, and the
            // clamp is on the sum at zero.
            for( Int32 i = 0; i < weaponArray->mounts.size(); ++i )
            {
               Weapon *item = weaponArray->getMountItem( i );

               if( item == 0 )
                  continue;
               if( item->typeDefinition->usesAmmo == 0 )
                  continue;

               Int32 value = (Int32) ( (long double) item->ammoCapacity * (long double) step )
                             + item->ammoCount;
               if( value <= 0 )
                  value = 0;
               item->ammoCount = value;
               setMaskBits( NetMaskPartDamage );
            }
         }
         break;
      }


      default:
         return false;
   }

   return true;
}

//@WRITTEN 0x0046dd70 Vehicle::processQuery
// The weapon array is handed the typed `collision` (so `query` stays in its own register), the light is
// read from highlightLight twice, the
// light and collision arms `break` to one final `return true`, the weapon-array test is nested in the detail test, and the
// detail goes to the image through a named local and is read again for the test.
bool Vehicle::processQuery(SimQuery *query)
{
   switch (query->type) {
   case SS_QUERY_VEHICLE_STATE:
      return fillStateQueryReply( (SSVehicleStateQuery *)query );
   case SS_QUERY_TARGET:
      return fillTargetQueryReply( (SSTargetQueryReply *)query);
   case SS_QUERY_MOUNT_NODE:
      return copyTransformAndVelocityToRecord( (SSMountNodeQuery *)query );
   case SimObjectTransformQueryType:
      return nativeObjectTransform( (SimObjectTransformQuery *)query);
   case SS_Q_TAKE_LATCHED_FLAG: {
      bool value = latchedFlag;
      latchedFlagByte = 0;
      return value;
   }
   case SimLightQueryType: {
      if (destructionState) return false;
      highlightLight->setPosition(transform.p);
      SimLightQuery *lights = (SimLightQuery *)query;
      lights->count = 1;
      lights->light[0] = highlightLight;
      lights->ambientIntensity.set(0.0f, 0.0f, 0.0f);
      break;
   }
   case SimCollisionImageQueryType: {
      SimCollisionImageQuery *collision = (SimCollisionImageQuery *)query;
      collision->count = 1;
      collision->image[0] = &collisionImage;
      Int32 detail = collision->detail;
      collisionImage.queryContext = detail;
      collisionImage.transform = transform;
      if (collision->detail == SimCollisionImageQuery::High)
         if (weaponArray) {
            weaponArray->updateAllMountTransforms(&weaponAimAngles, &publishedTransform, false);
            weaponArray->processQuery(collision);
         }
      break;
   }
   default:
      return SimObject::processQuery(query);
   }
   return true;
}

//@WRITTEN 0x0046dec4 Vehicle::nativeObjectTransform
bool Vehicle::nativeObjectTransform( SimObjectTransformQuery *query )
{
   if (destructionState == 0) {
      query->tmat = transform;
      if (esShapeInstance)
         query->centerOffset = esShapeInstance->getShape().fCenter;
      else
         query->centerOffset.set(0.0f, 0.0f, 0.0f);
   } else if (explosionCarrierDebris) {
      query->tmat = explosionCarrierDebris->getTransform();
      float elapsed = getManager()->getCurrentTime() - explosionCarrierDebris->getLastUpdateTime();
      query->tmat.p += explosionCarrierDebris->getLinearVelocity() * elapsed;
      if (esShapeInstance)
         query->tmat.p -= esShapeInstance->getShape().fCenter;
   } else if (SimGame::get()->getManager(SimGame::SERVER) != getManager() &&
              isLocallyOwned()) {
      query->tmat = eyeTransform;
      if (esShapeInstance)
         query->tmat.p -= esShapeInstance->getShape().fCenter;
   } else {
      query->tmat = transform;
   }
   return true;
}

// Query 0x493. A reply built almost entirely out of flag bits: eight updates of one
// flag dword, in the original order, and the order matters (the ECM step overwrites a bit an
// earlier step set from a vehicle flag). The armor float is added unconditionally; the ECM and
// thermal diffuser ones are gated on the record's leading byte. The velocity test has two
// comparands, the squared length against 1e-12f and the length against 5.5f. The short arm
// ORs one bit and leaves the other two as they were.
//@ 0x0046e084
bool Vehicle::fillStateQueryReply( SSVehicleStateQuery *query )
{
   // The shared reply header.
   query->objectType = getType();
   query->teamMask   = (UInt8) team;

   {
      // The armor float plus a float from the type record.
      query->signatureWeight = ssArmorQueryValue(&armorRecord)
         + vehicleDefinition->rcs;
   }

   query->flags = 0;

   // Inverted: the bit is set when the vehicle flag is clear.
   query->flags.set( SS_STATEQ_NOT_REACTOR_LATCHED,
                  !statusFlags.test(0x40) );

   query->flags.set( SS_STATEQ_CLOAKED,
                  statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) );

   query->flags.set( SS_STATEQ_SHIELD_ENABLED,
                  shieldRecord.enabled );

   query->flags.set( SS_STATEQ_ACTIVE_RADAR,
                  statusFlags.test(0x800) );

   query->flags.set( SS_STATEQ_STATUS_BIT12,
                  statusFlags.test(0x1000) );

   query->flags.set( SS_STATEQ_HIGHLIGHTED,
                  inHighlightSet );

   {
      const float len = (float) m_Point3F_lenf( &lVelocity );

      if( len * len >= SS_STATEQ_LENSQ_EPSILON )                 // a short move takes the other arm
      {
         query->flags.set( SS_STATEQ_LEN_LT_5_5,
                        len < SS_STATEQ_LEN_THRESHOLD );

         // The complement of the bit above, read back through the field as the original does.
         query->flags.set( SS_STATEQ_LEN_GE_5_5,
                        !query->flags.test( SS_STATEQ_LEN_LT_5_5 ) );
      }
      else
      {
         // An OR, not a read/modify/write: the length bits are left alone.
         query->flags |= SS_STATEQ_SHORT_MOVE;
      }
   }

   if( ecmRecord.enabled )
   {
      query->ecmScale = ssEcmQueryValue(&ecmRecord);

      // An unconditional set; it overwrites the bit the status step wrote above.
      query->flags.set( SS_STATEQ_STATUS_BIT12, true );
   }

   if( thermalRecord.enabled )
   {
      query->diffuserScale = ssThermalQueryValue(&thermalRecord);

      query->flags.set( SS_STATEQ_DIFFUSER, true );
   }

   return true;
}

//@WRITTEN 0x0046e2a0 Vehicle::fillTargetQueryReply
bool Vehicle::fillTargetQueryReply( SSTargetQueryReply *query )
{
   query->objectType    = getType();
   query->teamMask      = (UInt8) team;
   query->definitionBase = vehicleDefinition->displayNameTag;
   query->ownerClientId = ownerClientId;
   query->shapeInstance = esShapeInstance;

   // A virtual; the base answer is zero and Herc's returns its stored thread.
   query->animationThread = getAnimationThread();

   return true;
}

// Copies the transform, linear and angular velocity and the region point into the
// mount-node query record.
bool Vehicle::copyTransformAndVelocityToRecord( SSMountNodeQuery *query )
{
   query->tmat = transform;
   *(Point3F *) query->linearVelocity = lVelocity;
   *(Point3F *) query->angularVelocity = aVelocity;
   query->nodePosition = regionPoint;
   return true;
}

// chooseDropPointTransform. Delivers the vehicle's spawn transform as a
// SimObjectTransformEvent through its processEvent. The request is three-way: -2 takes the group
// arm (any drop point of the team's group, through chooseUnoccupiedDropPoint, which delivers for
// itself), any other value the index arm (a specific drop point of the global set, no occupancy
// test), and when neither finds a drop point the identity transform is delivered.
//@WRITTEN 0x0046e354 Vehicle::chooseDropPointTransform
void Vehicle::chooseDropPointTransform()
{
   float lo;
   float hi;
   float terrainZ;

   TMat3F tmat;
   tmat.identity();

   if( dropPointIndex == DropPointInGroup )
   {
      // The group arm.
      char name[ 64 ];
      if( gServerSettings.teamsEnabled )
         sprintf( name, "MissionGroup\\DropPointGroup%d", bitMaskToIndex( (UInt8) team ) + 1 );
      else
         sprintf( name, "MissionGroup\\DropPointGroup" );

      // the named group when it exists and is not empty, else the global set of every drop point
      SimSet *set = dynamic_cast< ESDropPointGroup * >( getManager()->findObject( name ) );
      if( !set || set->size() <= 0 )
         set = dynamic_cast< SimSet * >( getManager()->findObject( SimDropPointSetId ) );

      if( set )
         if( chooseUnoccupiedDropPoint( set, getManager() ) )
            return;
   }
   else
   {
      // The index arm.
      SimSet *set = dynamic_cast< SimSet * >( getManager()->findObject( SimDropPointSetId ) );
      if( set && set->size() != 0 )
      {
         // $Client::DropPointName overrides the index when it names a drop point
         const char *dropPointName = Console->getVariable( "$Client::DropPointName" );
         SimDropPoint *dropPoint = 0;
         if( strlen( dropPointName ) > 0 )
            dropPoint = dynamic_cast< SimDropPoint * >( getManager()->findObject( dropPointName ) );
         if( !dropPoint )
         {
            Int32 index = dropPointIndex % set->size();
            dropPoint = static_cast< SimDropPoint * >( (*set)[ index ] );
         }

         SimObjectTransformQuery q;
         if( dropPoint->processQuery( &q ) )                        // here the answer IS tested
            tmat = q.tmat;

         // The terrain clamp.
         lo = vehicleDefinition->collisionCenter[ 2 ];
         hi = lo;
         lo -= vehicleDefinition->collisionRadius;
         hi += vehicleDefinition->collisionRadius;
         if( getTerrainHeight( &tmat.p.x, &terrainZ ) )
            if( tmat.p.z + hi > terrainZ && !( tmat.p.z + lo >= terrainZ ) )
               tmat.p.z = terrainZ - lo + SSDropPointSnapEps;
      }
   }

   // Deliver the transform (the identity when nothing was found).
   SimObjectTransformEvent event( tmat );
   processEvent( &event );
}

// Draws from the shield capacitor's reserve at the shield's rate; the status code is
// 0xb when the draw succeeds and 0xa otherwise, and on the server the shield flag is set and a
// ghost reference record is created with it. The server test is made twice.
//@WRITTEN 0x0046e654 Vehicle::computeSecondarySubsystemStatus
void Vehicle::computeSecondarySubsystemStatus()
{
   Int32 code;
   if( shieldCapacitorRecord.drawFromSubsystemReserve( &shieldRecord.strength, this,
         shieldRecord.getSubsystemRateIfPresent(),
         (void *) SimGame::get()->getManager( SimGame::SERVER ) == getManager() ) )
      code = 0xb;
   else
      code = 0xa;

   if( (void *) SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      shieldRecord.clampDirty = 1;
      createGhostRefRecord( code );
   }
}

// The status code starts at 0xc; when the reactor's capacity exceeds 0.01 the reactor
// capacitor is drawn from for the level, the code becomes 0xe or 0xd by the result, and the level
// is stored clamped. On the server the mask bit is set and a ghost reference record is created.
#define kTcCapacityFloor 0.01

//@WRITTEN 0x0046e6d0 Vehicle::computeSubsystemStatusCode
void Vehicle::computeSubsystemStatusCode()
{
   Int32 code = 0xc;
   const float cap = reactorState.capacity();
   float lvl = reactorState.levelFraction() * cap;

   if( cap > kTcCapacityFloor )
   {
      if( capacitorRecord.drawFromSubsystemReserve( &lvl, this, cap,
                                        (void *) SimGame::get()->getManager( SimGame::SERVER ) == getManager() ) )
         code = 0xe;
      else
         code = 0xd;
      reactorState.setLevelClamped( lvl / cap );
   }

   if( (void *) SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
   {
      setMaskBits( NetMaskReactorCharge );
      createGhostRefRecord( code );
   }
}

//@WRITTEN 0x0046e79c Vehicle::createGhostRefRecord
void Vehicle::createGhostRefRecord( Int32 kind )
{
   // stable build: the owner's ghost index is looked up first and the record is allocated only when there is
   // one.  The original allocated it first and returned without freeing it when idx < 0 (a vehicle with no owner
   // stream, e.g. every AI vehicle: 0x24 bytes lost per hit, shield or capacitor use).  What is posted, and when,
   // is unchanged; no switch, as nothing but the leaked memory differs.
   Net::PacketStream *found   = (Net::PacketStream *) getManager()->findObject(
                                        ownerClientId );
   Int32 idx = found ? found->getGhostManager()->getGhostIndex( this ) : -1;

   // Signed: a ghost index of 0 is accepted.
   if( idx < 0 )
      return;

#line 3468
   // The record is a SimMessageEvent; every field store below is the original one, in order.
   SimMessageEvent *rec = new SimMessageEvent;                 // operator new(0x24); the inlined constructor chain
                                                               // stores the vtables, type 0x401 and the zeroed fields (no null test: the original code faults)

   rec->flags |= 0x19UL;
                                                               //   Ordered | ToGhost
   rec->message = kind;
#line 3486

   // The event's address: the ghost index and the owner's manager id.
   rec->address.set( idx, ownerClientId );

   // The manager is re-loaded rather than reused.
   getManager()->postCurrentEvent( rec );
}


// Constructs the Vehicle's embedded collision image. The type is ApplicationType (7)
// and the priority also 7, two different fields with the same value. The 2 goes to the first
// member of this class, past the base. The transform and the sphere centres are left unwritten:
// processQuery copies the vehicle's transform in on every collision-image query, and
// createCollisionImages writes the spheres.
VehicleCollisionImage::VehicleCollisionImage()
{
   // The stores are in original order, including the 2 between the two sevens.
   type         = SimCollisionImage::ApplicationType;    // = 7
   queryContext = 2;
   priority     = 7;                                     // = 7 -- a different field, same value
   shapeImage       = 0;
   sphereImage      = 0;
   extraSphereImage = 0;
   shapeAlways  = 0;                                     // a byte
}

// Deletes the shape image, the sphere image and the extra sphere through their
// virtual deleting destructors, then the base.
VehicleCollisionImage::~VehicleCollisionImage()
{
   delete (SimCollisionImage *) shapeImage;
   delete (SimCollisionImage *) sphereImage;
   delete (SimCollisionImage *) extraSphereImage;
}

// Collision against another image. The sphere takes the line radius and centre for a
// line and the other pair otherwise, radius first. The shape image answers a sphere, tube or line
// only when the query context is the sweep's (3) or shapeAlways is set; everything else is
// answered by the sphere(s), whose transform is the vehicle's, through the other image's collide.
// No guard on the sphere pointer, as in the original: a herc whose shape the loader refused never runs
// createCollisionImages and never reaches here.
//@WRITTEN 0x0046e8e4 VehicleCollisionImage::collide
bool VehicleCollisionImage::collide( SimCollisionImage *other, CollisionSurfaceList *list )
{
   if( other->getType() == SimCollisionImage::Line )
   {
      sphereImage->radius   = lineRadius;
      sphereImage->center = lineCentre;
   }
   else
   {
      sphereImage->radius   = otherRadius;
      sphereImage->center = otherCentre;
   }

   switch( other->getType() )
   {
      case SimCollisionImage::Sphere:
      case SimCollisionImage::Tube:
      case SimCollisionImage::Line:
         if( shapeImage && ( queryContext == 3 || shapeAlways ) )
         {
            shapeImage->shapeInst->animateDetail(
               shapeImage->collisionDetail );
            shapeImage->transform = transform;
            return shapeImage->collide( other, list );
         }
   }

   list->tWorld = other->transform;
   buildImageTransform( other, &list->tLocal );
   sphereImage->transform = transform;
   bool r = other->collide( (SimCollisionImage *) sphereImage, list );
   if( extraSphereImage )
   {
      extraSphereImage->transform = transform;
      r |= other->collide( (SimCollisionImage *) extraSphereImage, list );
   }
   return r;
}

// Builds the sphere image and the shape image from the shape instance, the centre and
// the radius (the first act of initHercCollisionAndPhysics). The server arm uses the centre and
// radius for both sphere pairs; the client arm takes the line pair from the shape and blends the
// other pair 0.8 / 0.2 with it. The shape image's "coll0" detail has its first object hidden
// (not active, not visible). The shape-image block is written out in both arms, as in the original. The
// original code dereferences the detail's node with no null test; no original vehicle shape lacks
// the detail.
//@WRITTEN 0x0046e9f4 VehicleCollisionImage::createCollisionImages
void VehicleCollisionImage::createCollisionImages( TSShapeInstance *inst, bool isServer,
                                                     Point3F centre, float radius )
{
   sphereImage = new SimCollisionSphereImage;

   if( isServer )
   {
      lineRadius      = radius;
      lineCentre      = centre;
      otherRadius     = radius;
      otherCentre     = centre;

      shapeImage = new SimCollisionTS3Image;
      shapeImage->shapeInst = inst;
      shapeImage->collisionDetail =
         inst->getShape().findDetail( "coll0" );

      if( inst->getDetail( shapeImage->collisionDetail )
             ->fObjectList.size() != 0 )
      {
         TSShapeInstance::ShapeObjectInstance *first = (TSShapeInstance::ShapeObjectInstance *)
            inst->getDetail( shapeImage->collisionDetail )->fObjectList[ 0 ];
         first->fActive  = false;
         first->fVisible = false;
      }
   }
   else
   {
      lineRadius      = inst->getShape().fRadius;
      lineCentre      = inst->getShape().fCenter;
      otherRadius     = 0.8f * radius + 0.2f * lineRadius;
      otherCentre.x = 0.8f * centre.x + 0.2f * lineCentre.x;
      otherCentre.y = 0.8f * centre.y + 0.2f * lineCentre.y;
      otherCentre.z = 0.8f * centre.z + 0.2f * lineCentre.z;

      shapeImage = new SimCollisionTS3Image;
      shapeImage->shapeInst = inst;
      shapeImage->collisionDetail =
         inst->getShape().findDetail( "coll0" );

      if( inst->getDetail( shapeImage->collisionDetail )
             ->fObjectList.size() != 0 )
      {
         TSShapeInstance::ShapeObjectInstance *first = (TSShapeInstance::ShapeObjectInstance *)
            inst->getDetail( shapeImage->collisionDetail )->fObjectList[ 0 ];
         first->fActive  = false;
         first->fVisible = false;
      }
   }
}

//@ 0x0046ebc4
void VehicleCollisionImage::createStackedCollisionImages( TSShapeInstance *inst, bool isServer,
                                                          Point3F centre, float radius )
{
   createCollisionImages( inst, isServer, centre, radius );
   otherRadius = radius;
   otherCentre = centre;
   extraSphereImage = new SimCollisionSphereImage;
   extraSphereImage->center = otherCentre;
   extraSphereImage->center.y += otherRadius;
   extraSphereImage->radius = otherRadius;
   otherCentre.y -= otherRadius;
}

// The string copy both inspector bodies inline: a null test on the argument (never folded for an
// array argument), new char[ strlen + 1 ], strcpy.
static inline char *strNew( const char *s )
{
   return !s ? 0 : strcpy( new char[ strlen( s ) + 1 ], s );
}

//@WRITTEN 0x0046ec58 Vehicle::inspectRead
void Vehicle::inspectRead( Inspect *insp )
{
   // The skin item, present when the shape has a wildcard-matched texture. The name read is
   // applied through the shape instance and, when non-empty, replaces the skin name with a copy
   // (the old array is deleted first; an empty read leaves it dangling, as in the original).
   char skin[ 96 ];
   Point3F unused( 0.0f, 0.0f, 0.0f );                                       // stored and never read
   char wildcardName[ 256 ];
   esShapeInstance->shapeCopyWildcardTextureName( wildcardName );
   if( wildcardName[ 0 ] )
   {
      insp->read( IDITG_SKIN_NAME, skin );
      esShapeInstance->buildMaterialWildcard( vehicleDefinition->tag );
      esShapeInstance->loadSkinMaterials( skin, SimResource::get( getManager() ) );
      delete [] skinName;
      if( skin[ 0 ] )
         skinName = strNew( skin );
   }

   Bool flag;
   Int32 profile;
   // stable build: inspectWrite publishes the pilot list only when ownerClientId == ServerManagerId; the
   // read took it unconditionally, so for a player vehicle every later field was read from the wrong place
   // and its data could not be changed in the tree or mission editor.  The read has the write's test now.
   // (memstar ExeFixes.cpp:245-262 NOPs the write's test and then hides the field again in 1.004.)
   if( ownerClientId == ServerManagerId )
   {
      insp->readIStringPairList( IDSTR_V_PILOT, profile );
      setAiProfileAndReload( profile );
   }
#line 3671

   if( vehicleDefinition->restricted == 0 )
   {
      ( (SimObject *) weaponArray )->inspectRead( insp );
      setMaskBits( NetMaskMountState );
   }

   insp->read( IDITG_INIT_POWER, flag );
   vehicleStateFlags.set( SS_VEHICLE_STATE_POWER_ON_AT_STARTUP, flag );
   setReactorLatch( flag );

   insp->readDivider();
   team = insp->readFieldTemplateHeader();

   char name[ 84 ];
   insp->read( IDCOMEDIT_ITG_CLASSNAME, name );
   delete [] objName;
   // The copy's null test of the frame buffer's address is always true; this compiler folds it away for an array argument.
   objName = strNew( name );

   insp->readDivider();
   char shown[ 84 ];
   insp->read( IDITG_CURMAXMASS, shown );
   insp->read( IDITG_CURMAXTOPSPEED, shown );
   insp->read( IDITG_CURMAXENERGY, shown );

   Int32 i = 0;
   for( ; i < mountState.mountPointSlots.size(); i++ )
   {
      Int32 selected;
      insp->read( IDITG_MOUNTPOINT1 + i, selected, ssInspectSlotListLen[ i ], (Inspect::SimTagValPair *) 0 );
      const Int32 key = mountState.mountCodes[ i ]; const Int32 current = !key ? -1 : findRegistryEntryByKey( key )->secondLabelTag;
      if( current == selected )
         continue;
      if( selected == -1 )
      {
         setLoadoutSlotItem( i, 0 );
         continue;
      }
      VectorPtr<SSComponent *> &reg = g_ssComponentEntries;                  // the registry itself (not a view)
      for( Int32 j = 0; j < reg.size(); j++ )
         if( reg[ j ]->secondLabelTag == selected )
         {
            setLoadoutSlotItem( i, reg[ j ]->key );
            break;
         }
   }
}

//@WRITTEN 0x0046f068 Vehicle::inspectWrite
void Vehicle::inspectWrite( Inspect *insp )
{
   // The skin item: present when the shape has a wildcard-matched texture.
   char wildcardName[ 256 ];
   esShapeInstance->shapeCopyWildcardTextureName( wildcardName );
   if( wildcardName[ 0 ] )
      insp->write( IDITG_SKIN_NAME, wildcardName );

   if( ownerClientId == ServerManagerId )
   {
      // The AI profile registry: the pilot category of the campaign data blocks. Each record
      // contributes its name, or the entry's own string when it has none, valued by its record id.
      Int32 n = 0;
      Vector<DataBlockManager::Entry> &registry = gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_PILOT ];
      Inspect::IStringValPair *list = new Inspect::IStringValPair[ registry.size() + 1 ];
      list[ n ].string = SimTagDictionary::getString( getManager(), IDSTR_NONE );
      list[ n ].val    = -1;
      n++;
      for( Int32 i = 0; i < registry.size(); i++ )
      {
         const CampaignState *record = (const CampaignState *) registry[ i ].object;
         if( record->name )
            list[ n ].string = record->name;
         else
            list[ n ].string = registry[ i ].name;
         list[ n ].val = record->recordId;
         n++;
      }
      insp->writeIStringPairList( IDSTR_V_PILOT, aiProfileId, n, list );
      delete [] list;
   }

   if( vehicleDefinition->restricted == 0 )
      ( (SimObject *) weaponArray )->inspectWrite( insp );

   insp->write( IDITG_INIT_POWER, testGhostBit( SS_VEHICLE_STATE_POWER_ON_AT_STARTUP ) );
   insp->writeDivider();
   insp->writeFieldTemplateBlock( team );
   insp->write( IDCOMEDIT_ITG_CLASSNAME, (Inspect::IString) objName );
   insp->writeDivider();

   char text[ 256 ];
   sprintf( text, "%5.2f  /  %5.2f %s",
            (double) totalMass,
            (double) ssVehicleDefRecord( definitionId )->maxMass,
            ssVehicleDefRecord( definitionId )->maxMass < totalMass
               ? "<-- TOO MUCH MASS!" : "" );
   // write( IString )'s null test of the frame buffer's address is always true; this compiler folds it away for an array argument.
   insp->write( IDITG_CURMAXMASS, (Inspect::IString) text );

   sprintf( text, "%5.2f  /  %5.2f",
            (double) ( subsystemRates.energyValue() > vehicleDefinition->maxSpeed
                          ? vehicleDefinition->maxSpeed : subsystemRates.energyValue() ),
            (double) vehicleDefinition->maxSpeed );
   // The null test is folded away, as above.
   insp->write( IDITG_CURMAXTOPSPEED, (Inspect::IString) text );

   sprintf( text, "%5.2f  /  %5.2f",
            (double) energyExtraSum(),
            (double) ( reactorState.type ? reactorState.type->outputRate : 0.0f ) );
   // The null test is folded away, as above.
   insp->write( IDITG_CURMAXENERGY, (Inspect::IString) text );

   for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
   {
      const Int32 key = mountState.mountCodes[ i ];
      Int32 current;                                                         // stored from each arm, not through a ternary
      if( !key )
         current = -1;
      else
         current = findRegistryEntryByKey( key )->secondLabelTag;
      bool listed = false;
      VectorPtr<SSComponent *> &reg = g_ssComponentEntries;
      Inspect::SimTagValPair *list = new Inspect::SimTagValPair[ reg.size() ];
      Int32 n = 0;
      list[ n ].tag = IDSTR_NONE;
      list[ n ].val = -1;
      n++;
      for( Int32 j = 0; j < reg.size(); j++ )
      {
         const SSComponent *e = reg[ j ];
         const MountPointDefinition *desc = mountState.mountPointSlots[ i ].desc;
         if( ( desc->allowedComponentTypes & e->typeBit ) == 0 || desc->sizeClass < e->sizeCode )
            continue;
         Int32 tag = e->secondLabelTag;
         if( tag == current )
            listed = true;
         list[ n ].tag = tag;
         list[ n ].val = tag;
         n++;
      }
      if( !listed && current != -1 )
      {
         list[ n ].tag = current;
         list[ n ].val = current;
         n++;
      }
      ssInspectSlotListLen[ i ] = n;
      insp->write( IDITG_MOUNTPOINT1 + i, current, n, list );
      delete [] list;
   }
}

// The neighbour reads of buildScopeAndCameraInfo.
static inline Vehicle *asVehicle( SimObject *o )
{
   return (Vehicle *) o;
}

static inline const Point3F &positionOf( SimObject *o )
{
   return ( (SimMovement *) o )->getTransform().p;
}

static inline const Point3F &velocityOf( SimObject *o )
{
   return ( (SimMovement *) o )->getLinearVelocity();
}

static inline UInt32 typeOf( SimObject *o ) { return (UInt32) o->getType(); }

// Eligible = Ghostable and not ScopeAlways on the net flags, as a bool.
// The team-hostility test, inline as in the original: both masks non-zero, then the hostility row of
// the first mask's index tested against the second.
Int32 bitMaskToIndex( UInt8 mask );

static inline bool masksHostile( UInt8 aMask, UInt8 bMask )
{
   return ( !aMask || !bMask ) ? false : ( g_ssTeamHostility[ bitMaskToIndex( aMask ) ] & bMask ) != 0;
}

// The per-object tail the force-scope and near loops repeat: a vehicle-type object gets this
// pass's frame stamp, and one that is not this vehicle, when no saved game is loaded, counts as
// a hostile in scope. A macro, because bcc32 declines to expand an inline function holding
// these nested ifs and would leave a call the original code does not have.
// SS_SC_STAMP( obj, sv_ ): the tail on an already-declared vehicle pointer sv_.
#define SS_SC_STAMP( obj, sv_ )                                                              \
   if( ( obj )->getType() & SimVehicleObjectType ) \
   {                                                                                         \
      sv_->scopeFrameStamp = gSsScopeFrame;                              \
      if( !gCampaignRoster.saveGameLoaded                                        \
          && sv_ != this                                  /* cmp esi,[v] */       \
          && masksHostile( (UInt8) sv_->team, (UInt8) team ) )                    \
         hostiles++;                                                                      \
   }

static inline ForceScopeHandler *findForceScope( SimManager *m )
{
   ForceScopeHandler *h = (ForceScopeHandler *) m->findObject( SimForceScopeHandlerId );
   return h;
}

//@WRITTEN 0x0046f708 Vehicle::buildScopeAndCameraInfo
void Vehicle::buildScopeAndCameraInfo( Net::GhostManager *gm, CameraInfo *cam )
{
   // The manager is re-read at every use, as in the original.
   SimContainer *root = (SimContainer *) getManager()->findObject( SimRootContainerId );
   gSsScopeFrame++;

   cam->pos = transform.p;
   Point3F fwd;
   getForwardVector( &fwd );
   cam->orientation = fwd;
   cam->camera = this;
   cam->fov    = updateScopeRangeExtents();

   // Edit mode: everything ghostable is in scope.
   if( gSSEditEventState )
   {
      for( SimSetIterator it( getManager() ); *it; ++it )
      {
         SimNetObject *o = dynamic_cast< SimNetObject * >( *it );
         if( !o || !o->isScopeEligible() )
            continue;
         gm->objectInScope( o );
         if( o->getType() & SimVehicleObjectType )
         {
            asVehicle( o )->scopeFrameStamp = gSsScopeFrame;
         }
      }
      return;
   }

   gm->objectInScope( this );
   scopeFrameStamp = gSsScopeFrame;
   Int32 hostiles = 0;

   // The force-scope list. The handler's vector is read raw: the count is re-read every pass and
   // the array at every use.
   {
      VectorPtr<SimNetObject *> *vec = &findForceScope( getManager() )->objects;
      // (the original code has no null test: an absent handler faults)
      for( Int32 i = 0; i < vec->size(); i++ )
      {
         gm->objectInScope( (*vec)[ i ] );
         if( (*vec)[ i ]->getType() & SimVehicleObjectType )
         {
            Vehicle *sv_ = (Vehicle *) (*vec)[ i ];
            sv_->scopeFrameStamp = gSsScopeFrame;
            if( !gCampaignRoster.saveGameLoaded && sv_ != this )
            {
               if( masksHostile( (UInt8) sv_->team, (UInt8) team ) )
                  hostiles++;
            }
         }
      }
   }

   // The near query: radius 1200.0f normally, 3000.0f when a saved game is loaded or a demo
   // plays back; type mask 0x4200.
   const bool live = !( gCampaignRoster.saveGameLoaded || SimGame::isPlayback );
   const float half = live ? 1200.0f : 3000.0f;
   const Point3F ext( half, half, half );
   SimContainerQuery q;
   q.id     = 0;
   q.type   = (UInt32) -1;
   q.mask   = 0x4200;
   q.detail = 0;
   q.box.fMin = transform.p;  q.box.fMin -= ext;
   q.box.fMax = transform.p;  q.box.fMax += ext;
   SimContainerList list;
   root->findIntersections( q, &list );
   // The distance gate applies only when `live` is set: the squared distance against a local
   // 1200^2, else only an object of a flyer type. The list is walked by pointer, the end
   // re-computed every pass.
   float maxD2 = 1440000.0f;
   SimContainer **it;
   for( it = list.begin(); it != list.end(); it++ )
   {
      SimContainer *o = *it;
      if( !o->isScopeEligible() )
         continue;
      Vehicle *mo = (Vehicle *) o;
      if( !live )
      {
         const Point3F d = getTransform().p - mo->getTransform().p;
         const float d2 = m_dot( d, d );                                 // m_asm_dot3; stored, reloaded
         if( d2 > maxD2
             && !( mo->getType() & SSFlyerObjectType ) )
            continue;
      }
      gm->objectInScope( o );
      SS_SC_STAMP( o, mo )
   }

   // With no hostile in scope, the nearest hostile player: over the PlayerManager's rep vector,
   // a rep whose team is hostile to this vehicle's and whose controlled vehicle is non-null and
   // not this one; the nearest (squared distance below the best, starting at 1.0e11f) is scoped
   // and stamped.
   if( !gCampaignRoster.saveGameLoaded && hostiles == 0 )
   {
      PlayerManager *pm = PlayerManager::get( getManager() );
      if( pm )
      {
         float best = 1.0e11f;
         Vehicle *bestV = 0;
         // The end is recomputed every pass.
         for( PlayerRep **it = pm->playerReps.begin(); it != pm->playerReps.end(); it++ )
         {
            if( masksHostile( (*it)->team,
                                  (UInt8) team )
                && (*it)->vehicle != 0
                && this != (*it)->vehicle )
            {
               const Point3F d = (*it)->vehicle->getTransform().p - getTransform().p;
               const float d2 = m_dot( d, d );
               if( d2 < best )
               {
                  best  = d2;
                  bestV = (*it)->vehicle;
               }
            }
         }
         if( bestV )
         {
            gm->objectInScope( bestV );
            bestV->scopeFrameStamp = gSsScopeFrame;
         }
      }
   }

   // The effects query: box = pos +- 1000.0f, mask 0x21400100; the list is reused.
   q.box.fMin = transform.p;  q.box.fMin -= Point3F( 1000.0f, 1000.0f, 1000.0f );
   q.box.fMax = transform.p;  q.box.fMax += Point3F( 1000.0f, 1000.0f, 1000.0f );
   q.mask = 0x21400100;
   list.clear();
   root->findIntersections( q, &list );
   for( it = list.begin(); it != list.end(); it++ )
   {
      SimContainer *o = *it;
      if( !o->isScopeEligible() )
         continue;
      if( o->getType() & SimProjectileObjectType )
      {
         // In scope when ahead of the camera; else when it is not moving away from the camera
         // and its velocity points along the view. The difference is formed afresh for each
         // dot, as in the original.
         Vehicle *mo = (Vehicle *) o;
         const Point3F &p = mo->getTransform().p, &vel = mo->getLinearVelocity();
         // One scope call reached two ways.
         if( m_dot( p - cam->pos, cam->orientation ) > 0.0f
             || ( !( m_dot( p - cam->pos, vel ) > 0.0f )
                  && m_dot( vel, cam->orientation ) > 0.0f ) )
            gm->objectInScope( o );
      }
      else
      {
         // With the speed-scale byte set, scoped only when the client already holds a ghost of it.
         Vehicle *v = (Vehicle *) o;
         if( v->hudSpeedScaleBytes[ 2 ] && gm->getGhostIndex( v ) == -1 )
            continue;
         gm->objectInScope( v );
      }
   }

   // The one-shot scopers, inline as in the original (bcc32 does not expand a function containing `for`).
   // The list is walked by pointer, the end re-computed every pass. A scoper is skipped beyond
   // 250000.0f squared distance; in scope when it is ahead of the camera or within 900.0f.
   for( OneShotScoper **so = gOneShotScopers.begin(); so != gOneShotScopers.end(); so++ )
   {
      OneShotScoper *s = *so;
      if( !s->isScopeEligible() )
         continue;
      const Point3F *at = &s->at;
      const Point3F d = *at - cam->pos;
      const float r2 = m_dot( d, d );
      if( r2 > 250000.0f )
         continue;
      const float facing = m_dot( d, cam->orientation );                 // stored, reloaded
      if( facing > 0.0f || !( r2 >= 900.0f ) )
         gm->objectInScope( s );
   }
}

// Vehicle::getUpdatePriority; Tank and Herc inherit it. 9999.0f when the camera
// position equals the vehicle's or the camera object is this vehicle; 8888.0f when the camera
// object is a vehicle tracking this one; otherwise 1 - distance / range, times 0.7f when the
// vehicle is not in front of the camera, plus skips * 0.05f. The range is an integer the module's
// static initializer sets to _ftol( sqrtf( 3.0f ) * 1200.0f ) = 2078.

//@WRITTEN 0x00470464 Vehicle::getUpdatePriority
float Vehicle::getUpdatePriority( CameraInfo *camInfo, DWORD, int updateSkips )
{
#define SS_VPOS ( transform.p ) // the transform's p, read in place
   if( camInfo->pos == SS_VPOS || (void *) camInfo->camera == this )
      return 9999.0f;
   if( camInfo->camera && ( camInfo->camera->getType() & SimVehicleObjectType ) && ( (Vehicle *) camInfo->camera )->trackedTarget == this )
      return 8888.0f;

   float priority = 1.0f - pointDistf( &SS_VPOS, &camInfo->pos ) / gSSVehicleUpdateRange;

   Point3F ahead = SS_VPOS;
   ahead -= camInfo->pos;
   if( !( m_dot( ahead, camInfo->orientation ) > 0.0f ) )
      priority *= 0.7f;

   priority = updateSkips * 0.05f + priority;
   return priority;
}

// The inlined distance helper: a copy of a, b subtracted in place, the copy measured with the
// approximate m_Point3F_lenf.
static inline float distf( const Point3F &a, const Point3F &b )
{
   Point3F t = a;
   t -= b;
   return t.lenf();
}

// Restarts the weapon array's charge clocks, then caches the tracked target as the
// confirmed one.
//@WRITTEN 0x00470640 Vehicle::cacheCurrentTargetAsPrevious
void Vehicle::cacheCurrentTargetAsPrevious()
{
   weaponArray->restartChargeClocks();
   confirmedTarget = trackedTarget;
}


namespace
{
   enum
   {
      TcEntryLive       = 0x800200,
      TcRootContainer   = 7,
      TcRayMask         = 0x12002,
      TcTargetableBit   = 0x10000,
   };

   #define kRayReach 2000.0f

   // Hostile or friendly; both bytes must be non-zero or the answer is false either way. As
   // original, bitMaskToIndex answers -1 for a mask that is not 1/2/4/8 and the row read is the
   // byte before the table.
   inline bool tcRelation( UInt8 ownTeam, UInt8 otherTeam, bool wantHostile )
   {
      if( ownTeam == 0 || otherTeam == 0 )
         return false;
      return wantHostile ? ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) != 0 )   // unbounded, as in the original
                         : ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) == 0 );
   }

   inline bool tcRelationSpecShape( UInt8 ownTeam, UInt8 otherTeam, bool wantHostile )
   {
      if( ownTeam == 0 || otherTeam == 0 )
         return false;
      return wantHostile ? ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) != 0 )     // unbounded, as in the original
                         : ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) == 0 );
   }

   inline void tcLock( Vehicle *vehicle, Sensor::Blip *e )
   {
      SimObject *obj = vehicle->getManager()->findObject( e->objectId );
      vehicle->setTrackedTarget( obj );
   }

}

// The aimed mount's forward vector (the second row of its world transform), staged
// through a local and stored to out. Only the mount transform differs by chassis, so it is the
// virtual call, as the original body makes it.
//@WRITTEN 0x0047065c Vehicle::getForwardVector
Point3F *Vehicle::getForwardVector( Point3F *out )
{
   Point3F row;
   TMat3F m;                                                          // 0x34 bytes
   computeAimedMountWorldTransform( &m );
   row.x = m.m[ 1 ][ 0 ];
   row.y = m.m[ 1 ][ 1 ];
   row.z = m.m[ 1 ][ 2 ];
   out->x = row.x;
   out->y = row.y;
   out->z = row.z;
   return out;
}

// No target gives false. Otherwise the target's position is copied to outPos when it
// is non-null (optional), and the answer is whether the target is in front: dot( forward vector,
// target position - published position ) > 0.0f, false for an unordered compare.
//@WRITTEN 0x004706a0 Vehicle::getTrackedTargetPosition
bool Vehicle::getTrackedTargetPosition( float *outPos )
{
   if( trackedTarget == 0 )
      return false;

   Point3F dir;
   getForwardVector( &dir );

   Point3F rel = ( (SimMovement *) trackedTarget )->transform.p;
   if( outPos )
   {
      *(Point3F *) outPos = rel;
   }

   rel -= publishedTransform.p;     // (fsubr: Point3F::operator-=)

   return m_asm_dot3( &dir, &rel ) > 0.0f;
}

// The selected weapon is ready to fire at the tracked target. The vehicle needs a
// tracked target the confirmed one agrees with and a selected weapon; the weapon's type must be
// a charging one whose charge has run the type's charge time, an ammo weapon needs ammunition
// left, and the answer is then whether the target is in front.
//@WRITTEN 0x00470750 Vehicle::tryFireSelectedWeapon
bool Vehicle::tryFireSelectedWeapon()
{
   if( !trackedTarget || trackedTarget != confirmedTarget )
      return false;
   Weapon *weapon = weaponArray->getSelectedWeapon();
   if( weapon )
   {
      if( weapon->typeDefinition->hasChargeTime
         ? weapon->getManager()->getCurrentTime() - weapon->chargeStartTime >= weapon->typeDefinition->chargeTime
         : false )
      {
         if( !weapon->typeDefinition->usesAmmo || weapon->ammoCount > 0 )
            return getTrackedTargetPosition( 0 );
      }
   }
   return false;
}

// Whether the tracked target is still the confirmed one. Six exits, and only the last
// two touch the lock warning. A client vehicle answers true without looking any further.
//@WRITTEN 0x004707d8 Vehicle::checkTargetStillCurrent
bool Vehicle::checkTargetStillCurrent()
{
   if( trackedTarget == 0 )
      return false;

   if( trackedTarget != confirmedTarget )
   {
      cacheCurrentTargetAsPrevious();
      lockWarningSent = 0;
      return false;
   }

   if( !SS_SN_ON_SERVER( this ) )
      return true;

   if( subsystemDrainSatisfied == 0 )
   {
      cacheCurrentTargetAsPrevious();
      return false;
   }

   // The two callees are called directly, and the target's type word is read by value through
   // SimObject::getType().
   if( weaponArray->anyMountReady() &&
       getTrackedTargetPosition( 0 ) )
   {
      // One warning per lock: the latch is tested first, and only a this-type target is told.
      // Mode 2 is the missile-lock mode.
      if( lockWarningSent == 0 &&
          ( trackedTarget->getType() & SimVehicleObjectType ) )
      {
         ( (Vehicle *) trackedTarget )->applyEnabledStateChange( ownerClientId, SSSS_LOCK_MISSILE );
         lockWarningSent = 1;
      }
      return true;
   }

   lockWarningSent = 0;
   return false;
}

Int32 bitMaskToIndex( UInt8 teamMask );

// stable build: see ssVehicleClass.h. The Flyer slots are read in ssFlyerMovement.cpp
// (ssFlyerNavHoldsRef: dynamic_cast to Flyer, false for a Herc or Tank). Pointer compares only, no dereference.
bool ssFlyerNavHoldsRef( Vehicle *vehicle, SimObject *obj, Int32 exceptSlot );

bool Vehicle::notifyRefHeldElsewhere( SimObject *obj, Int32 slot )
{
   if( slot != NotifyRefTracked && trackedTarget == obj )
      return true;
   if( slot != NotifyRefTask && taskController && (SimObject *) taskController->targetBlock.target == obj )
      return true;
   if( slot != NotifyRefNavMarker && navMarker && (SimObject *) navMarker == obj )
      return true;
   return ssFlyerNavHoldsRef( this, obj, slot );
}

void Vehicle::releaseNotifyRef( SimObject *obj, Int32 slot )
{
   if( obj != 0 && !notifyRefHeldElsewhere( obj, slot ) )
      clearNotify( obj );
}

#line 4249
// Used by ssHudMtrAimReticle.cpp
namespace SimGui { extern bool gHudReticleTargetChanged; extern bool gHudReticleTargetChangedLatch; }



//@WRITTEN 0x004708a0 Vehicle::setTrackedTarget
void Vehicle::setTrackedTarget( SimObject *target )
{
   zigzag   = 0.0f;
   if( target && ( target->getType() & SSShapeGroupObjectType ) )
   {
      SimObject *child = (SimObject *) ( (ShapeGroupRep *) target )->findHighestPriorityChild();
      target = child;
   }
   artilleryAmmoWarned = 0;

   if( target && target->isRemoved() )
      target = 0;
   else if( target == trackedTarget )
      return;

   if( !target && trackedTarget )
      chatterTimer.reset();

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager && testGhostBit( 1 ) )
   {
      SimGui::gHudReticleTargetChanged = SimGui::gHudReticleTargetChangedLatch = 1;
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager && testGhostBit( 1 ) && !target )
   {
      Point3F neutral;
      if( vehicleDefinition->isArtillery )
         neutral.set( 0, 0, 0 );
      else
         neutral.set( -0.17700000f, 0, 0 );
      scaleAndClampControlAxes( &neutral );
      scaleControlAxesBackToInput();
      setMaskBits( NetMaskRangePair );
   }

   confirmedTarget = 0;
   if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
      commandFlags.clear( 0x10000 );
   destroyedTargetId = 0;

   if( trackedTarget )
   {
      if( trackedTarget->getType() & SSDestroyedVehicleObjectType
       || ( trackedTarget->getType() & SSStaticShapeObjectType
         && ( (UInt8) (UInt32) ( (Vehicle *) trackedTarget )->ghostParent & 2 ) ) )
         destroyedTargetId = trackedTarget->getId();

      if( !trackedTarget->isRemoved() )
      {
         // stable build (after a crash with 200 AI): the vehicle has
         // ONE delete-notify link to an object (SimObjectList::pushBack dedups), shared by trackedTarget, the
         // AI task's targetBlock.target, the nav marker and a Flyer's nav slots. 1.004 cleared it here always
         // (then cleared the task only without HoldPosition = SS_VEHICLE_ORDER_TASK_SUPPRESS), so a task or a
         // Flyer nav slot still holding the object was never told of its deletion and kept a freed pointer
         // (the crash: clearNotify on it in setTargetObject). The task is cleared first (stock's own
         // arm, stock condition), then the link is dropped only when no other slot holds the object.
#line 4305
         if( taskController && !orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS ) )
            taskController->clearTaskOnTargetDeleted( trackedTarget );
         releaseNotifyRef( trackedTarget, NotifyRefTracked );
#line 4307
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            TargeteurChangedEvent ev( this, 0 );
            trackedTarget->processEvent( &ev );
         }
      }
   }

   targetDisplayName = 0;
   trackedTarget = target;
   SSTargetQueryReply query;
   query.type = SS_QUERY_TARGET;
   query.teamMask = 0;
   query.definitionBase = 0;
   query.displayText = 0;
   query.definitionBase = 0;
   query.ownerClientId = 0;
   if( trackedTarget && trackedTarget->processQuery( &query ) )
   {
      {
         DamageChangedEvent ev;
         ev.type       = SS_EV_DAMAGE_CHANGED;
         ev.entering   = 1;
         trackedTarget->processEvent( &ev );
      }
      deleteNotify( trackedTarget );
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      {
         TargeteurChangedEvent ev( this, 1 );
         trackedTarget->processEvent( &ev );
      }
      else
      {
         if( teamsHostile( (UInt8) team, query.teamMask ) )
         {
            Sfx::Manager::Play( getManager(), IDSFX_ENEMY_SELECT );
         }
         else
         {
            Sfx::Manager::Play( getManager(), IDSFX_FRIENDLY_SELECT );
         }

         if( query.objectTypeBytes.teamDisplayFlags & 0x02 )
         {
            Vehicle *v = static_cast<Vehicle *>( trackedTarget );
            targetDisplayName = v->getDisplayName( team );
         }
         else if( query.objectTypeBytes.stateDisplayFlags & 0x20 )
         {
            StaticShape *s = static_cast<StaticShape *>( trackedTarget );
            targetDisplayName = s->getDisplayName( team );
         }
         else if( query.displayText )
            targetDisplayName = query.displayText;
      }
   }
   else
      trackedTarget = 0;

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager && demoRecordingActive )
      recordTargetChange();

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager && destroyedTargetId )
      SimMessageEvent::post( this, 0x17 );
}

// The next contact after the current target, wrapping. Two things a tidier reading
// would change: the first candidate tested is cur+2, not cur+1 (the search advances once and the
// loop body advances again before its test), so the current target itself is re-tested before
// the clear; and a target not in the vector leaves the search at the end, where the advance goes
// past it and the walk leaves the array. Both are reproduced.
//@WRITTEN 0x00470dd8 Vehicle::targetNextContact
void Vehicle::targetNextContact( bool wantEnemy )
{

   if( trackedTarget == 0 )
   {
      updateSensorContactsAndEffects( wantEnemy );
      return;
   }

   Vector<Sensor::Blip> &contacts = sensorRecord.contacts;   // the original body holds the vector's address throughout
   if( contacts.size() == 0 )
   {
      setTrackedTarget( 0 );
      return;
   }

   Sensor::Blip *p = contacts.address();
   while( p != contacts.end() )
   {
      if( trackedTarget->getId() == p->objectId )
         break;
      p++;
   }

   p++;
   if( p == contacts.end() )
      p = contacts.address();

   while( trackedTarget->getId() != p->objectId )
   {
      p++;
      if( p == contacts.end() )
         p = contacts.address();
      // live, then the enemy arm (only when wantEnemy), then the friendly arm (only when !wantEnemy); one shared lock.
      if( p->objectFlags.test( TcEntryLive ) &&
          ( ( wantEnemy && tcRelation( (UInt8) team, p->teamMask, true ) ) ||
            ( !wantEnemy && tcRelation( (UInt8) team, p->teamMask, false ) ) ) )
      {
         setTrackedTarget( getManager()->findObject( p->objectId ) );
         return;
      }
   }
   setTrackedTarget( 0 );
}

// The previous contact: Vehicle::targetNextContact mirrored, with its wrap before the step.
// The first candidate is cur-2, and a target not in the vector starts from end-1 and never meets
// the condition (the walk stays inside the array and runs until some entry qualifies).
//@WRITTEN 0x00470f54 Vehicle::targetPrevContact
void Vehicle::targetPrevContact( bool wantEnemy )
{

   if( trackedTarget == 0 )
   {
      updateSensorContactsAndEffects( wantEnemy );
      return;
   }

   Vector<Sensor::Blip> &contacts = sensorRecord.contacts;   // the original body holds the vector's address throughout
   if( contacts.size() == 0 )
   {
      setTrackedTarget( 0 );
      return;
   }

   Sensor::Blip *p = contacts.address();
   while( p != contacts.end() )
   {
      if( trackedTarget->getId() == p->objectId )
         break;
      p++;
   }

   if( p == contacts.address() )
      p = contacts.end();
   p--;

   while( trackedTarget->getId() != p->objectId )
   {
      if( p == contacts.address() )
         p = contacts.end();
      p--;
      // live, then the enemy arm (only when wantEnemy), then the friendly arm (only when !wantEnemy); one shared lock.
      if( p->objectFlags.test( TcEntryLive ) &&
          ( ( wantEnemy && tcRelation( (UInt8) team, p->teamMask, true ) ) ||
            ( !wantEnemy && tcRelation( (UInt8) team, p->teamMask, false ) ) ) )
      {
         setTrackedTarget( getManager()->findObject( p->objectId ) );
         return;
      }
   }
   setTrackedTarget( 0 );
}

// Refreshes the sensor contacts, then locks the first qualifying contact in vector
// order; none clears the target. wantEnemy is a byte.
//@WRITTEN 0x004710c8 Vehicle::updateSensorContactsAndEffects
void Vehicle::updateSensorContactsAndEffects( UInt8 wantEnemy )
{
   sensorRecord.updateContacts( this, 1,
                             transform.p, 0.0f );

   // The pick is branched on in place, not a returned bool.
   Vector<Sensor::Blip> &contacts = sensorRecord.contacts;
   for( Sensor::Blip *e = contacts.address(); e != contacts.end(); e++ )
   {
      if( e->objectFlags.test( TcEntryLive ) &&
          ( ( wantEnemy && tcRelationSpecShape( (UInt8) team, e->teamMask, true ) ) ||
            ( !wantEnemy && tcRelationSpecShape( (UInt8) team, e->teamMask, false ) ) ) )
      {
         setTrackedTarget( getManager()->findObject( e->objectId ) );
         return;
      }
   }
   setTrackedTarget( 0 );
}

// A linear scan of the
// touch list for an element whose type (second dword) equals the key; the end is re-read every
// pass. Its one caller is Vehicle::packUpdate, where it decides one bit of the else arm. No
// range guards, as in the original.
//@WRITTEN 0x004711e0 Vehicle::touchListHasType
bool Vehicle::touchListHasType( Int32 key ) const
{
   for( const Targeteur *p = touchList.begin(); p != touchList.end(); p++ )
      if( p->type == key )
         return true;
   return false;
}

// One routine, emitted twice by the
// original compiler over two different vectors, and written twice. The index of the pair with
// the given id (the key is at offset 0, stride 8), or -1 on a miss; the caller turns the -1
// into 0.
//@ 0x00471214
Int32 Vehicle::indexOfIdInTouchList( Int32 id )
{
   Int32 i = 0;
   Targeteur *pair = touchList.address();

   for( ; i < touchList.size(); i++, pair++ )
      if( pair->id == id )
         return i;

   return -1;
}

// Resolve a vehicle's display name from its viewer relation and owner.
// The original comparison uses the full -1 mask sentinel before narrowing the mask to a byte.
//@WRITTEN 0x00471238 Vehicle::getDisplayName
const char *__fastcall Vehicle::getDisplayName( Int32 viewerTeamMask ) const
{
   if( ownerClientId != ServerManagerId || viewerTeamMask == -1 ||
       teamsFriendly( (UInt8) viewerTeamMask, (UInt8) team ) ||
       showDisplayNameToHostileViewers )
   {
      if( ownerClientId != ServerManagerId )
      {
         if( PlayerManager::get( getManager() )->findEntryById( ownerClientId ) ) return PlayerManager::get( getManager() )->findEntryById( ownerClientId )->name;   // stable build: the owner may have left
      }
      if( pilotRecord && pilotRecord->name )
         return pilotRecord->name;
      if( createDisplayName )
         return createDisplayName;
   }

   return SimTagDictionary::getString( getManager(), vehicleDefinition->displayNameTag );
}

// Who the original credits: the vehicle's own id, unless the last attacker is set,
// differs from it and resolves to an object; that object's id is returned when it is not a
// vehicle-like type, or when it is and its team is not friendly to this vehicle's.
//@WRITTEN 0x00471318 Vehicle::resolveCurrentTargetId
Int32 Vehicle::resolveCurrentTargetId()
{
   // One exit, as in the original; the manager's findObject is called directly, the type word is read
   // through SimObject::getType(), and the team test is inline.
   Int32 result = getId();

   if( lastAttackerId != 0
       && lastAttackerId != getId() )
   {
      SimObject *o = ( getManager() )
                        ->findObject( (SimObjectId) lastAttackerId );
      if( o != 0 )
      {
         if( o->getType() & SS_PD_VEHICLE_LIKE_TYPES )
         {
            UInt8 a = (UInt8) ( (Vehicle *) o )->team;
            if( !maskTeamsAllied( a, (UInt8) team )
#if STARSIEGE_VERSION >= 1004
                || ssCreditAlliedAttacker
#endif
              )
               result = lastAttackerId;
         }
         else
            result = lastAttackerId;
      }
   }
   return result;
}
#undef SS_VPOS

// Vehicle::saveHudSensorPrefs. Client only, never during a loaded save, only for the
// vehicle whose owner is this client and not when displayOnly is set: the sensor toggle and
// range are written to the console prefs, then the weapon-group prefs.
//@WRITTEN 0x004713b4 Vehicle::saveHudSensorPrefs
void Vehicle::saveHudSensorPrefs()
{
   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager()
       && gCampaignRoster.saveGameLoaded == 0 )
      if( getManager()->getId() == ownerClientId
          && displayOnly == 0 )
   {
      Console->setIntVariable( "$hudPref::sensorActive", sensorRecord.getMode() );
      Console->setFloatVariable( "$hudPref::sensorRange", sensorRecord.detailScale );
      saveWeaponGroupPrefs();
   }
}

// saveWeaponGroupPrefs. With a WeaponArray, for groups 0..3 whose record exists:
// $hudPref::weaponGroup%dSelected = the repaired selection, $hudPref::weaponGroup%dMode = the
// group's mode, and, except for group 3, one $hudPref::weaponGroup%dWeapon%d bool per mount from
// getSlot; then $hudPref::weaponGroup = the current group. Every read of the weapon array is a
// fresh load from the vehicle.
//@WRITTEN 0x0047142c Vehicle::saveWeaponGroupPrefs
void Vehicle::saveWeaponGroupPrefs()
{
   char name[ 80 ];
   if( weaponArray == 0 )
      return;
   for( Int32 g = 0; g <= 3; g++ )
   {
      SSWeaponGroupSlots *grp = weaponArray->getWeaponGroup( g );
      if( grp )
      {
         sprintf( name, "$hudPref::weaponGroup%dSelected", g );
         Console->setIntVariable( name, grp->getSelected() );
         sprintf( name, "$hudPref::weaponGroup%dMode", g );
         Console->setIntVariable( name, grp->skipCooldown );
         if( g != 3 )
            for( Int32 m = 0; m < weaponArray->mounts.size(); m++ )
            {
               sprintf( name, "$hudPref::weaponGroup%dWeapon%d", g, m );
               Console->setBoolVariable( name, grp->getSlot( m ) );
            }
      }
   }
   Console->setIntVariable( "$hudPref::weaponGroup", weaponArray->currentGroup );
}

//@WRITTEN 0x00471518 Vehicle::loadHudPrefs
void Vehicle::loadHudPrefs()
{
   char name[ 80 ];

   if( getManager() != SimGame::get()->getManager( SimGame::SERVER )
       && !gCampaignRoster.saveGameLoaded
       && getManager()->getId() == ownerClientId
       && !displayOnly )
   {
      sensorRecord.setModeAndRefresh(
                             Console->getIntVariable( SS_HUDPREF_SENSOR_ACTIVE, 0 ) );

      float range = Console->getFloatVariable( SS_HUDPREF_SENSOR_RANGE, SS_HUDPREF_RANGE_DEFAULT );
      const float lowest = SS_HUDPREF_RANGE_MIN;
      const float highest = SS_HUDPREF_RANGE_MAX;
      sensorRecord.detailScale = max( lowest, min( range, highest ) );

      if( weaponArray )
      {
         for( Int32 group = 0; group <= 3; group++ )
         {
            SSWeaponGroupSlots *grp = weaponArray->getWeaponGroup( group );
            if( grp )
            {
               sprintf( name, SS_HUDPREF_GROUP_SELECTED, group );
               grp->setSelected( Console->getIntVariable( name, 0 ) );
               sprintf( name, SS_HUDPREF_GROUP_MODE, group );
               grp->skipCooldown = Console->getIntVariable( name, 0 );

               if( group != 3 )
                  for( Int32 mount = 0; mount < weaponArray->mounts.size(); mount++ )
                  {
                     sprintf( name, SS_HUDPREF_GROUP_WEAPON, group, mount );
                     grp->setSlot( mount, Console->getBoolVariable( name, true ) );
                  }
            }
         }
         weaponArray->currentGroup = Console->getIntVariable( SS_HUDPREF_CURRENT_GROUP, 0 );
      }
   }

   if( isGhost()
       && ( gCampaignRoster.saveGameLoaded || !gHudPrefsTwoMountModeToggled )
       && isLocallyOwned()
       && SimGame::get()->getManager( SimGame::SERVER ) != getManager()
       && weaponArray
       && weaponArray->mounts.size() == 2 )
   {
      weaponArray->handleWeaponGroupAction( IDACTION_WEAPON_MODE_SELECT, 1.0f );
      gHudPrefsTwoMountModeToggled = 1;
   }
}

// Vehicle event 0x402: pops the vehicle's action map off the manager's action
// handler. The gate and the key are computed twice, with the call between; that duplication is
// original and is kept.
//@WRITTEN 0x00471758 Vehicle::popObjectActionMap
void Vehicle::popObjectActionMap()
{
   if( actionMap.operator bool() )
   {
      SimManager *manager = getManager();
      ( (SimActionHandler *) manager->findObject( 1 ) )
         ->pop( this, (SimActionMap *) actionMap );
   }
}

// Vehicle::getRegionPoint. The Tank, the Flyer and the Herc override the slot with a
// thunk that remaps the 0..2 enum into their own region keys and tail-calls this body.
//   no region node indices, or a code other than negative, 3 or 4: the fallback point is copied out
//   code 4: a random key drawn from the vital window
//   code < 0 (or the drawn key): getMountedItemCenter( this, -code - 1, out, 1 )
//   code 3 (or a drawn key >= 0): the shape-node search below
// The search walks the definition's hard-point count over the weapon array's mount vector, takes
// the first node whose object list holds more than one object, casts that list's last object to
// a PluginObjectInstance, and carries the centre of its shape instance's first object's box
// through the three transforms into `out`.
//@WRITTEN 0x004717ac Vehicle::getRegionPoint
void Vehicle::getRegionPoint( Int32 code, Point3F *out )
{
   if( vehicleDefinition->regionNodeIndices == 0 || !( code < 0 || code == SS_AI_AIM_WEAPON || code == SS_AI_AIM_RANDOM ) )
   {
      *out = regionPoint;
   }
   else
   {
      if( code == SS_AI_AIM_RANDOM )
         code = -ssAreaRandom.getInt( 0, damageRegionCount ) - firstDamageRegion - 1;   // getInt(min, max) spills its `range`

      if( code < 0 )
         getMountedItemCenter( -code - 1, &out->x, 1 );
      else
      {
         ESShapeInstance *shape = esShapeInstance;
         TS::ShapeInstance::NodeInstance *node = 0;
         const Vector<HardPointDefinition> &hardPoints = vehicleDefinition->hardPoints;
         const Int32 bound = hardPoints.size();
         for( Int32 i = 0; i < bound; i++ )
         {
            HardPoint *slot = weaponArray->mountAt( i );
            if( slot != 0 )
            {
               Int32 index = slot->mount.nodeIndex;
               if( index >= 0 )
                  node = shape->getNode( index );
               if( node != 0 )
               {
                  if( node->fObjectList.size() > 1 )
                     break;
                  node = 0;
               }
            }
         }

         TS::ShapeInstance::PluginObjectInstance *plugin = 0;
         if( node != 0 )
         {
            shape->animateDetail( shape->collisionDetailLevel );
            plugin = dynamic_cast<TS::ShapeInstance::PluginObjectInstance *>( node->fObjectList.last() );
         }

         if( node != 0 && plugin != 0 )
         {
            TS::ShapeInstance *item = (TS::ShapeInstance *) plugin->fpItem;
            Box3F box;
            item->getNode( 0 )->fObjectList[ 0 ]->getBox( item, box );
            Point3F centre = box.fMin + box.fMax;                  // the sum goes through a temporary
            centre *= 0.5f;
            Point3F inShape, inPlugin;
            m_mul( centre, item->fRootDeltaTransform, &inShape );
            m_mul( inShape, plugin->fObjectOffset, &inPlugin );
            m_mul( inPlugin, *node->fpTransform, out );
         }
         else
            *out = regionPoint;
      }
   }
}

// The charge-readiness idiom, written once and read twice at each original site: now - chargeStart
// >= chargeTime.
static inline bool weaponChargeReady( Weapon *w )
{
   if( w->typeDefinition->hasChargeTime == 0 )
      return false;
   return w->getManager()->getCurrentTime() - w->chargeStartTime >= w->typeDefinition->chargeTime;
}

// A mount's weapon, or null past the array's count. There is no null test on the records
// pointer. Both walkers re-read the count inside the iteration and substitute a null item when
// the index has gone out of range; dead while the loop bound holds, and it is what the function
// does.
static inline Weapon *mountItemChecked( WeaponArray *wa, Int32 i )
{
   return wa->getMountItem( i );
}

// updateWeaponFiring. Two independent twelve-mount walks over one bitmask, chosen
// between by the manager identity test. Only the first walk fires anything; the second plays
// per-mount effects, and a third tail fires the current weapon group instead of individual
// mounts. A destroyed vehicle does not fire. The fire request mask is a per-mount bitmask, not a
// boolean: the loop shifts a bit through it and clears each bit as it fires.
//
// The array's allowUnchargedFire byte set through the vehicle: an inline member with a by-value parameter, so the
// restore loads the saved byte before the array pointer, as in the original.
inline void Vehicle::setAllowUnchargedFire( bool allow )
{
   weaponArray->allowUnchargedFire = allow;
}

void Vehicle::updateWeaponFiring()
{
   // The destroyed latch.
   if( destructionState != 0 )
      return;

   // The original code calls both manager getters every time and caches nothing.
   if( SS_SN_ON_SERVER( this ) )
   {

      // The firing walk.
      (void) checkTargetStillCurrent();

      if( vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) )
         return;

      // The mask pointer is reloaded at every use; written as one pointer, the object it points
      // at is re-read at each use anyway.
      UInt8 *mask = &weaponArray->fireRequestMask;
      if( *mask == 0 )
         return;

      UInt8 bit      = 1;
      UInt8 anyFired = 0;

      // The shift is the loop's step, the one target of both skip arms.
      for( Int32 i = 0; i < SS_SN_MOUNT_COUNT; bit = (UInt8)( bit << 1 ), i++ )
      {
         Weapon *w = mountItemChecked( weaponArray, i );   // the array is re-read every iteration

         if( !w )
            *mask &= (UInt8) ~bit;

         if( ( *mask & bit ) == 0 )
            continue;

         if( !weaponArray->isMountReloadComplete( i ) )
            continue;

         // Set before the shot and even if every arm below declines, so the flag that drives
         // setEffectFlagAndPlay means "a loaded mount was asked", not "a round left the barrel".
         anyFired = 1;

         SimObject *target = trackedTarget;

         const Point3F *aim = 0;
         Point3F        solved;
         Point3F        aimPoint;

         // solveInterceptPoint( weapon, this, target, &out, 0.0f, 2 ).
         if( w->solveInterceptPoint( this, trackedTarget, &solved, 0.0f,
                                      SS_AI_AIM_BODY ) )
         {
            TMat3F muzzle;
            computeAimedMountWorldTransform( &muzzle );

            // Row 1 of the rotation (the +Y axis) is the aim direction, the transform's p the
            // origin.
            aimPoint.x = muzzle.m[1][0];
            aimPoint.y = muzzle.m[1][1];
            aimPoint.z = muzzle.m[1][2];

            // A second copy of the position, which is then turned into a difference.
            Point3F d;
            d.x = muzzle.p.x;
            d.y = muzzle.p.y;
            d.z = muzzle.p.z;

            // This is `d - solved`, not `solved - d`; the length is the same either way.
            d.x -= solved.x;
            d.y -= solved.y;
            d.z -= solved.z;

            float dist = m_Point3F_len( &d );

            // origin + dist * direction: the distance to the intercept point is walked out along
            // the muzzle's own axis, so the point handed to fireMountIfReady is on the barrel line
            // at the target's range, not the intercept point itself.
            aimPoint.x = dist * aimPoint.x;
            aimPoint.y = dist * aimPoint.y;
            aimPoint.z = dist * aimPoint.z;

            aimPoint.x = muzzle.p.x + aimPoint.x;
            aimPoint.y = muzzle.p.y + aimPoint.y;
            aimPoint.z = muzzle.p.z + aimPoint.z;

            aim = &aimPoint;
         }

         // The warning goes to the target, not to this this; the target's type word is read by
         // value through SimObject::getType(), the callee direct.
         if( w->typeDefinition->hasChargeTime != 0 &&
             target != 0 &&
             ( target->getType() & SimVehicleObjectType ) )
         {
            ( (Vehicle *) target )->applyEnabledStateChange( ownerClientId,
                                       SSSS_LOCK_INCOMING );
         }

         // The charging byte is tested twice in a row in the original code; the second test is dead,
         // so there is one test here.


         // Three arms; the reactor drain's satisfied byte is read twice on the way to them, and
         // both reads are kept. One condition, branched on directly; the projectile definition's
         // guided flag is the isGuided byte.
         if( !( ( w->typeDefinition->hasChargeTime == 0 ||
                  ( w->typeDefinition->hasChargeTime
                    ? w->getManager()->getCurrentTime() - w->chargeStartTime >= w->typeDefinition->chargeTime
                    : false ) ) &&
                ( w->projectileDef->isGuided == 0 ||
                  subsystemDrainSatisfied != 0 ) ) )
         {
            if( subsystemDrainSatisfied == 0 )
            {
               // The array's allowUnchargedFire byte is forced to 1 across the call and restored
               // after it. It is sent on the wire, so this is a scoped override of a replicated
               // flag. The restore re-reads the this's array rather than reusing the pointer.
               bool savedFlag = weaponArray->allowUnchargedFire;
               setAllowUnchargedFire( true );
               weaponArray->fireMountIfReady( i, this, 0, 0, SS_AI_AIM_BODY );
               setAllowUnchargedFire( savedFlag );
            }
            else
            {
               // Plain.
               weaponArray->fireMountIfReady( i, this, 0, 0, SS_AI_AIM_BODY );
            }
         }
         else
         {
            // The only arm that passes the aim point and the target through.
            weaponArray->fireMountIfReady( i, this,
                                  aim, target, SS_AI_AIM_BODY );
         }

         // One ghost mask bit per mount, shifted by the mount index.
         setMaskBits( (UInt32)( NetMaskMountFlag0 << i ) );

         // The request bit is cleared with xor, not and-not: they agree here, but differ if the
         // callee set the bit again, which fireMountIfReady is in a position to do.
         *mask ^= bit;
      }

      if( anyFired )
         setEffectFlagAndPlay( 0 );
   }
   else
   {
      // The arm a remote or non-authoritative this takes; it never calls fireMountIfReady. A
      // locally owned ghost that is not a demo-playback view fires the current weapon group from
      // its own button.
      if( !vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) ||
          inDemoPlayback != 0 )
      {
         // The effect-only walk.
         (void) checkTargetStillCurrent();

         // The mask pointer is computed once here and used for the whole loop, unlike the first
         // walk which reloads it.
         UInt8 *mask = &weaponArray->fireRequestMask;
         if( *mask == 0 )
            return;

         UInt8 bit = 1;
         for( Int32 i = 0; i < SS_SN_MOUNT_COUNT; i++ )
         {
            Weapon *w = mountItemChecked( weaponArray, i );

            // An empty slot retires its request bit rather than leaving it set.
            if( !w )
               *mask &= (UInt8) ~bit;

            if( ( *mask & bit ) != 0 )
            {
               weaponArray->startMountedWeaponEffect( i );
               *mask ^= bit;
            }
            bit = (UInt8)( bit << 1 );
         }
      }
      else
      {
         // The group-fire tail. Here the return value of checkTargetStillCurrent is kept; it is
         // the only one of its three call sites in this function that keeps it.
         bool haveTarget = checkTargetStillCurrent();

         if( !statusFlags.test( SS_VEHICLE_STATUS_FIRE_HELD ) )
            return;

         // The out parameter is null here, so it must be optional.
         haveTarget = haveTarget && getTrackedTargetPosition( 0 );

         weaponArray->fireCurrentWeaponGroup( haveTarget );
         return;
      }
   }
}


// Solves the aim in the aimed node's local space. Blocked while the aim-driven state
// bit is set. With aim solving enabled and a selected weapon (a null weapon returns outright),
// the intercept point is solved with the quantized round-trip time, carried through the inverse
// of the published transform and of the aim node's transform, and turned into a frame (up, dir,
// right) whose Euler x and z, scaled by the aim limits, give the aim angles, clamped to the
// limits. The Euler y is never read. When aim solving is disabled or the solve fails, a timer
// fallback runs. The two inverses are TMat3F::inverse, called rather than expanded.
//@WRITTEN 0x00471e28 Vehicle::computeAimSolutionInLocalSpace
void Vehicle::computeAimSolutionInLocalSpace()
{
   Int32 aimBlocked = ( vehicleStateByte( 0 ) & SS_VEHICLE_STATE_AIM_DRIVEN ) != 0;
   if( aimBlocked )
      return;

   // The two failure exits differ: this one and the solveInterceptPoint failure run the timer
   // arm, while a null weapon returns outright.
   if( aimSolutionEnabled != 0 )
   {
      Weapon *weapon = weaponArray->getSelectedWeapon();

      if( weapon == 0 )
         return;

      // kManagerTypeId is not interpreted. The cast is used without a null check, as in the original;
      // a guard would change which inputs reach solveInterceptPoint.
      Net::PacketStream *rec = dynamic_cast<Net::PacketStream *>( getManager()->findObject( kManagerTypeId ) );

      // An unsigned divide and conversion: both terms are DWORDs. The connection is a named local.
      DNet::VC *vc = rec->getVC();
      const float quantizedTime = ( rec->getUpdateDelay() + vc->getAverageRTT() ) / kQuantizeBy;

      Point3F aim, local, up, dir, right;
      if( weapon->solveInterceptPoint( this, trackedTarget,
                                   &aim, quantizedTime, kInterceptMode ) )
      {
         TMat3F m1 = publishedTransform;

         m1.inverse();

         TMat3F m2 = esShapeInstance->getTransform( aimNodeIndex );

         m2.inverse();

         // Two m_mul calls, each with its own destination; the first result is the second's input.
         m_mul( aim, m1, &local );
         m_mul( local, m2, &dir );

         dir.normalize();

         // A literal (1,0,0) built one component at a time.
         Point3F xAxis;
         xAxis.set( 1.0f, 0.0f, 0.0f );

         m_cross( xAxis, dir, &right );
         right.normalize();

         // The second cross takes dir first and right second; the operand order fixes the
         // handedness of the frame.
         m_cross( dir, right, &up );

         // The flags are stored first, before any row, and the value is 3 (rotation and
         // translation bits); the translation bit is meaningless on an RMat3F but is written as
         // original. The rows go in ascending order: row 0 = up, row 1 = dir, row 2 = right.
         RMat3F frame;
         frame.flags = kBuiltMatFlags;
         frame.m[ 0 ][ 0 ] = up.x;    frame.m[ 0 ][ 1 ] = up.y;    frame.m[ 0 ][ 2 ] = up.z;
         frame.m[ 1 ][ 0 ] = dir.x;   frame.m[ 1 ][ 1 ] = dir.y;   frame.m[ 1 ][ 2 ] = dir.z;
         frame.m[ 2 ][ 0 ] = right.x; frame.m[ 2 ][ 1 ] = right.y; frame.m[ 2 ][ 2 ] = right.z;

         EulerF angles;
         angles.set( frame );

         // Multiply then divide, in that order; the intermediate differs from scale/divisor
         // precomputed. .y is never read.
         aimAngles.x =
            angles.x * aimLimits.x / aimLimitsFull.x;
         aimAngles.z =
            angles.z * aimLimits.z / aimLimitsFull.z;

         // The clamp limit is the same field as the scale; both are read back out of the object
         // into locals first. Written in the original branch order, the middle arm nested inside
         // the first.
         {
            const float v   = aimAngles.x;
            const float lim = aimLimits.x;
            aimAngles.x = ( v >= lim ) ? lim : ( ( -lim >= v ) ? -lim : v );
         }
         {
            const float v   = aimAngles.z;
            const float lim = aimLimits.z;
            aimAngles.z = ( v >= lim ) ? lim : ( ( -lim >= v ) ? -lim : v );
         }

         return;
      }
      // solveInterceptPoint returned false: fall through to the timer arm.
   }

   // The timer fallback, reached with aim solving disabled or the solve failed. The timer order
   // is descending: control axis 3 drives the yaw and axis 2 the pitch, the higher one read first.
   {
      TimedTransition *t1 = controlAxes[ 3 ];
      aimAngles.x =
         ssAxisSample( t1 ) * t1->sampleScale * aimLimits.x;

      TimedTransition *t2 = controlAxes[ 2 ];
      aimAngles.z =
         ssAxisSample( t2 ) * t2->sampleScale * aimLimits.z;
   }
}

// When the hud-attached byte is clear, the HUD's TSControl is pointed at this
// vehicle. Nothing in the image calls it.
//@WRITTEN 0x004728fc Vehicle::attachVehicleToHudView
void Vehicle::attachVehicleToHudView()
{
   const UInt8 attached = hudAttached;     // a local, as in the original
   if( !attached )
      ( (SimGui::TSControl *) getManager()->findObject( HudManagerId ) )
         ->setObject( this, 0 );
}

// The object under the aim ray: a 2000-unit segment along row 1 of the aimed mount's
// transform, from its origin, through the root container's findLOS, first at High (3), then, if
// that misses or hits an object without the targetable bit, again at Normal (2). A hit with the
// bit locks it; otherwise the target is cleared. One SimCollisionInfo serves both queries. The
// root container is not null-tested, and the query's detail word is never written, as in the original.
//@WRITTEN 0x00472924 Vehicle::pickTargetByRay
void Vehicle::pickTargetByRay()
{
   SimContainer *root = (SimContainer *)
      getManager()->findObject( TcRootContainer );

   SimContainerQuery q;
   q.id     = getId();
   q.type   = (UInt32) -1;
   q.mask   = TcRayMask;

   TMat3F mat;
   computeAimedMountWorldTransform( &mat );

   q.box.fMin = mat.p;
   m_mul( Point3F( 0.0f, kRayReach, 0.0f ), mat, &q.box.fMax );

   SimCollisionInfo info;
   if( root->findLOS( q, &info, SimCollisionImageQuery::High ) )
   {
      if( info.object->getType().mask() & TcTargetableBit )        // by value
      {
         setTrackedTarget( info.object );
         return;
      }
   }

   q.box.fMin = mat.p;
   m_mul( Point3F( 0.0f, kRayReach, 0.0f ), mat, &q.box.fMax );

   if( root->findLOS( q, &info, SimCollisionImageQuery::Normal ) )
   {
      if( info.object->getType().mask() & TcTargetableBit )        // by value
      {
         setTrackedTarget( info.object );
         return;
      }
   }
   setTrackedTarget( 0 );
}

//@WRITTEN 0x00472ab4 Vehicle::initializeCockpitNodes
void Vehicle::initializeCockpitNodes()
{
   eyeTransform.identity();
   aimAngles.set( 0.0f, 0.0f, 0.0f );
   cockpitPoint =
      *(const Point3F *) vehicleDefinition->cockpitOffset;

   // The names are string literals edited in place through a pointer:
   // "cockpit_" and "head0" are writable data.
#ifdef __clang__
   static char cockpit[] = "cockpit_";       // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
   char *cockpit = "cockpit_";
#endif
#line 5181
   int first = -1;
   int node;
   cockpit[ 7 ] = 0;
   while( ( node = shapeHandle->findNode( cockpit ) ) != -1 )
   {
      if( first == -1 )
         first = node;
      if( clientRenderImage )
         clientRenderImage->animationNodeIndicesByDetail.push_back( node );
      if( cockpit[ 7 ] == 0 )
         cockpit[ 7 ] = '1';
      else
         cockpit[ 7 ]++;
   }

   if( first != -1 )
   {
      aimNodeIndex = first;
      if( clientRenderImage )
         clientRenderImage->previewAnimationSequenceIndex = getPreviewAnimationSequenceIndex();
   }
   else
   {
      aimNodeIndex = shapeHandle->findNode( "head0" );
      if( clientRenderImage )
         clientRenderImage->previewAnimationSequenceIndex = -1;
   }

   if( clientRenderImage )
   {
#ifdef __clang__
      static char head[] = "head0";          // clang: a writable array (clang drops stores to a literal, 1.004 edits it in place)
#else
      char *head = "head0";
#endif
#line 5212
      head[ 4 ] = '0';
      int index;
      while( ( index = shapeHandle->findNode( head ) ) != -1 )
      {
         clientRenderImage->additionalAnimationNodeIndicesByDetail.push_back( index );
         head[ 4 ]++;
      }
   }

   hudAttached = 0;
   regionPoint =
      esShapeInstance->getTransform( aimNodeIndex ).p;
}

// Stores its argument, sets the busy byte and copies the manager
// clock (SimManager::getCurrentTime) to the previous-time member.
//@WRITTEN 0x00472ca0 Vehicle::setZoomTarget
void Vehicle::setZoomTarget( float value )
{
   scopeRangeTarget = value;
   scopeEasing = 1;
   scopeEasedAt =
      (float) getManager()->getCurrentTime();
}

//---------------------------------------------------------------------------------------------
// The camera range, eased toward the sensor's current value:
//   r = the range the computer allows now                     the range the computer allows now
//   range = max( range, r )
//   if( still easing ) {
//      target = max( target, r )
//      step = 1.3333334f * ( now - previousTime ); d = target - current
//      d > 0 (0.0f):  d > step ? current += step : ( current = target, easing = 0 )
//      else:          -step > d ? current -= step : ( current = target, easing = 0 )
//   }
//   previousTime = now ; return current
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00472cc8 Vehicle::updateScopeRangeExtents
float Vehicle::updateScopeRangeExtents()
{
   SimManager *mgr = getManager();
   const float now = (float) mgr->getCurrentTime();
   const float r   = computerRecord.zoomFactor();
   if( !( scopeRange >= r ) )
      scopeRange = r;
   if( scopeEasing )
   {
      if( !( scopeRangeTarget >= r ) )
         scopeRangeTarget = r;
      const float dt   = now - scopeEasedAt;
      const float d    = scopeRangeTarget - scopeRange;
      const float step = 1.3333334f * dt;
      if( d > 0.0f )
      {
         if( d > step )
            scopeRange = step + scopeRange;
         else
         {
            scopeRange = scopeRangeTarget;
            scopeEasing = 0;
         }
      }
      else
      {
         if( -step > d )
            scopeRange -= step;                                     // fsubr: mem - st
         else
         {
            scopeRange = scopeRangeTarget;
            scopeEasing = 0;
         }
      }
   }
   scopeEasedAt = now;
   return scopeRange;
}

//=============================================================================================
//  1.  applyAreaDamageAndImpulse
//
//  Herc::processEvent's 0x433 arm, and applyAreaEffect's per-volume call
//  below.  It is the APPLIER: it takes a SimDamageEvent that has already been aimed at this
//  vehicle and turns it into damage-table changes, an impulse, and a part-destruction walk.
//
//  It arrives as void* only because the dispatcher that calls it is untyped.
//
//  Returns true on every path.
//  `ret`.  Six of the early exits jump to that same instruction.
//=============================================================================================
//@WRITTEN 0x00472de8 Vehicle::applyAreaDamageAndImpulse
bool Vehicle::applyAreaDamageAndImpulse( SimDamageEvent *ev )
{

   // Resolve the blast's owner through this object's manager.
   SimObject *ownerObj = getManager()->findObject( ev->origin );

   if( ownerObj != 0 && ( ownerObj->getType() & SimVehicleObjectType ) != 0 )
      {
      Vehicle *owner = (Vehicle *) ownerObj;
      // Two gates, both on the owner, not on the victim.
      VehicleDefinition *ownerDef = (VehicleDefinition *) owner->vehicleDefinition;

      if( ownerDef->isArtillery != 0
          && owner->trackedTarget == this )
         {
         // A 0x401 message event, sub-code 0x12, built ON THE
         // Stack and dispatched synchronously through the owner's own processEvent slot.
         SimMessageEvent msg;
         msg.message = SS_MSG_SUBCODE_AREA_DAMAGE;
         owner->processEvent( &msg );
         }

      // A blast cannot friendly-fire its own emitter.
      if( ev->origin != (SimObjectId) getId() )
         {
         // ssTeamRelation.h's teamsHostile, INLINED:
         //          if( !a || !b ) r = 0
         //          else r = ( table[ bitMaskToIndex(a) ] & b ) != 0
         // ssTeamRelation.cpp derived the polarity of that table from this function'S branch, so
         // calling it here is not circular -- it is the same predicate, and the tree's version was
         // written before this one was read.
         if( !teamsHostile( (UInt8) team, (UInt8) ev->team ) )
            {
            // Friendly FIRE.  Two arms, and which one runs is
            // decided by the save-game / single-player flag.  See the header for
            // the duplicate-definition defect on that byte.
            if( gCampaignRoster.saveGameLoaded == 0 )
               {
               // Multiplayer.  $server::TeamDamage overrides the scaling wholly.
#if STARSIEGE_VERSION >= 1004
               // 1.004: team damage is off unless the server sets it.
               if( !Console->getBoolVariable( "$server::TeamDamage", false ) )
#else
               if( !Console->getBoolVariable( "$server::TeamDamage", true ) )
#endif
                  ev->damageValue = SS_AREA_FF_MULTIPLAYER * ev->damageValue;
               }
            else
               {
               // Single player.  The owner's tracked target is consulted a second time, and this arm is
               // skipped when it is this vehicle -- so damage a squadmate's own attachment does
               // to it is not scaled at all.
               if( owner->trackedTarget != this )
                  ev->damageValue = SS_AREA_FF_SINGLEPLAYER * ev->damageValue;
               }
            }
         }
      }

   // The same predicate, a second time, on the same two values,
   // now arming a timer.  It is not hoisted in the original code and it is not hoisted here: the
   // first copy can only be reached through the owner gate above and this one is unconditional,
   // so they are not the same test even though they compute the same thing.
   // and nothing else, so the original site really does pass only the timer.  The `reset` below is the
   // callee's own hardcoded call, which the tree's transcription lifted into a
   // parameter; it is a constant of the function, not of this call site.
   if( teamsHostile( (UInt8) team,
                       (UInt8) ev->team ) )
      blastAlertTimer.start();

   // And a third time, gated on being the server.  Reproduced as
   // three separate tests rather than collapsed, for the reason above; a reader who collapses
   // them arms the timer once where the original code arms it twice.
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
      {
      if( teamsHostile( (UInt8) team,
                          (UInt8) ev->team ) )
         blastAlertTimer.start();      // the same pair as above
      }

   // The before state of every region, kept for the tail.
   UInt32 statesBefore = esDamageRecord.packRegionDamageStates();
   UInt8  changed = false;                                               // resetWeaponChargeState's byte is stored as it is

   // The one damage-type test in the whole function.
   if( ev->damageType == SS_AREA_DAMAGE_INTERNAL )
      {
      // The internal arm.  The sign of damageValue chooses
      // between two entirely different routes, and a NaN (an unordered compare) goes
      // down the negative branch.  Left as in the original.
      if( ev->damageValue < 0.0f )
         {
         // The region the vehicle's own region base names.
         float negAmount;
         register Damage::Component *entry = esDamageRecord.findEntryByCode( firstDamageRegion );
         if( entry != 0 )
            {
            esDamageRecord.destroyedVec.clear();

            // The entry table's OWN vtable slot, loaded from the vtable pointer
            // of the embedded entry table -- a virtual on the table, not on the vehicle.  The
            // register shuffle is two `xchg`es and lands
            //     the table is the receiver, the entry is the first argument, the last is 0
            // with the three stack dwords pushed amount, 0, 1 -- so `amount` is the leftmost
            // stack parameter.  Undecidable-INDIRECT to fastcall_call_audit.py because the callee
            // is a slot; the order is taken from the rule, not from the callee, and is flagged
            // here for that reason.
            negAmount = -ev->damageValue;
            ( &esDamageRecord )->apply( entry, 0, negAmount, 0, 1 );
            changed = true;
            }
         }
      else
         {
         // One stack argument, the raw damageValue.
         changed = esDamageRecord.resetWeaponChargeState( 1, ev->damageValue );
         }
      }
   else
      {
      // The general arm.  `cone` is a damage value, not a factor: absorbDamageInArc has three exits
      // and none of them returns the interpolated factor.  With no subsystem the rate is scaled by
      // 1.0f, below the threshold the result is the event's own damageValue, and inside the arc it
      // is scaled by the factor.  Replacing the call with ssHitArcFactor would swap a damage value
      // for a multiplier, and both are floats, so nothing would fail to compile.
      float cone = shieldRecord.absorbDamageInArc( ev, &transform );

      // One projectile id gets its own rule.
      if( ev->projectileId == SS_PROJECTILE_ARC_SPECIAL && cone > SS_AREA_ARC_THRESHOLD )
         {
         // The predicate is ( flags & 2 ) && the field stabiliser's entry is not destroyed: a present,
         // undamaged field
         // stabiliser takes the gentler arm, a factor in [0.7, 0.8) rather than [0.2, 0.5).
         bool stabiliserOk = ( mountState.mountedTypeBytes[ 2 ] & 0x02 ) != 0
                          && fieldStabilizer->queued == 0;

         if( stabiliserOk )
            {
            float spanA = SS_AREA_RAND_A_SPAN;
            controlInputScale =
               ( (double) (UInt32) ssAreaRandom.getInt() * SS_AREA_RAND_SCALE * spanA
                 + SS_AREA_RAND_A_FLOOR ) * controlInputScale;
            }
         else
            {
            float spanB = SS_AREA_RAND_B_SPAN;
            controlInputScale =
               ( (double) (UInt32) ssAreaRandom.getInt() * SS_AREA_RAND_SCALE * spanB
                 + SS_AREA_RAND_B_FLOOR ) * controlInputScale;
            }
         }

      // A second projectile id, a different flag bit, a different
      // record, and this time the answer is a REGION'S HIT points rather than a scale.
      //
      // The sentinel is -1.0f (imm 0xbf800000) and the arm below tests `> 0.0f`, so "no region
      // was found" and "the region is at zero" both fall through.  That is the original behaviour
      // and it is not tidied.
      float regionHp = -1.0f;

      if( ev->projectileId == SS_PROJECTILE_REGION_SPECIAL )
         {
         // It is the same predicate as the 0x2b gate, with the opposite effect, and
         // getting that round the wrong way is the mistake this comment exists to stop.
         //
         //
         // The second jump lands PAST the arm, so `byte == 0` skips and `byte != 0` falls through
         // and runs. So intact life support suppresses this projectile's extra region damage, and
         // losing it exposes the region.
         //
         // This was written the other way round on the first pass and caught by re-reading the
         // two jump displacements; recorded so the next reader knows the trap is real.
         if( ( ( mountState.mountedTypeBytes[ 2 ] & 0x20 ) == 0 || lifeSupport->queued != 0 )
             && regionRecord != 0 )
            {
            // The -1 means "use the collision's own imageIndex", NOT "use a default
            // target" -- and applyAreaEffect below is what writes that imageIndex.
            if( esDamageRecord.hitRegionKey( ev, -1 ) == firstDamageRegion )
               {
               regionHp = esDamageRecord.findEntryByCode( firstDamageRegion )->curHits;      // the entry's current hit points
               }
            }
         }

      // The distribution proper: ssApplyDamageToNodeParts with partId = -1 and the arc-scaled damage as
      // the amount. Not collapsed into the real function: it takes nine parameters where this call passes
      // four, and the other five are derived inside it from the source, which is this
      // SimDamageEvent: collisionInfo, damageType and
      // projectileId.
      changed = esDamageRecord.applyDamageToNodeParts( ev, -1, cone );

      // The delta arm.  Only reached when the region lookup above
      // produced a positive hit-point figure.
      if( regionHp > 0.0f && regionRecord != 0 )
         {
         // The SAME region is looked up a second time, after the distribution has
         // run, so the subtraction is (before - after): how much this blast actually took off.
         regionHp = regionHp - esDamageRecord.findEntryByCode( firstDamageRegion )->curHits;

         // Two independent random factors, applied in original order:
         // the delta is scaled first, then a share of the arc factor is added.  The delta lives in
         // regionHp's own slot throughout.
         float spanD = SS_AREA_RAND_D_SPAN;
         regionHp = ( (double) (UInt32) ssAreaRandom.getInt() * SS_AREA_RAND_SCALE * spanD
                      + SS_AREA_RAND_D_FLOOR ) * regionHp;
         float spanC = SS_AREA_RAND_C_SPAN;
         regionHp = ( (double) (UInt32) ssAreaRandom.getInt() * SS_AREA_RAND_SCALE * spanC
                      + SS_AREA_RAND_C_FLOOR ) * cone + regionHp;

         // The second call of the same virtual.  Its second argument is a vehicle member --
         // a record, where the Internal arm's was an entry.  The shuffle here is one `xchg` and
         // so the call lands with the entry table as receiver, that member second and 0 last.
         esDamageRecord.applyAmount( regionRecord, regionHp );
         changed = true;

         setMaskBits( NetMaskDamageState );
         createGhostRefRecord( SS_GHOST_REF_AREA_DAMAGE );

         // Server only.  Stack arguments pushed 0.1f, 0, 0 -- decidable, so the
         // probability is the fourth parameter and the two zeroes are the fifth and sixth.  The
         // callee agrees: it reads the highest of the three.
         if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
            maybePostRandomChatMessage( SS_CHAT_AREA_DAMAGE_ID, 1,
                                        SS_AREA_CHAT_PROB_DAMAGE, 0, 0 );
         }
      }

   // Nothing below runs if nothing changed, including the
   // impulse.  A blast that is absorbed entirely does not push.
   if( changed )
      {
   // The event's momentum vector, divided by this vehicle's mass.
   // The expression is mv.x / mass, not the other way round.
   Point3F imp;
   imp = ev->mv;
   float mass = coefficient.mass;
   imp.x /= mass;
   imp.y /= mass;
   imp.z /= mass;

   // Then by 1/150.  Written as three separate multiplications
   // pairs in original order, x then y then z.
   imp.x = SS_AREA_IMPULSE_SCALE * imp.x;
   imp.y = SS_AREA_IMPULSE_SCALE * imp.y;
   imp.z = SS_AREA_IMPULSE_SCALE * imp.z;

   // Both arguments are the same address (the stack pointer has moved by 4
   // between the two `lea`s), so it is |v|^2.  Same trap as in ssHercEvents.cpp.
   float lenSq = m_dot( imp, imp );

   // Clamp the magnitude to 6, and set the square to 36 to match.
   if( lenSq > SS_AREA_IMPULSE_CLAMP_SQ )
      {
      imp.normalizef();
      imp.x = SS_AREA_IMPULSE_CLAMP * imp.x;
      imp.y = SS_AREA_IMPULSE_CLAMP * imp.y;
      imp.z = SS_AREA_IMPULSE_CLAMP * imp.z;
      lenSq = SS_AREA_IMPULSE_CLAMP_SQ;
      }

   // The impulse against the vehicle's own velocity.
   float align = m_dot( imp, lVelocity );

   if( lenSq > SS_AREA_IMPULSE_MIN_SQ )
      {
      // align^2 is formed first, then lenSq*10*10.
      if( align * align < lenSq * SS_AREA_ALIGN_FACTOR * SS_AREA_ALIGN_FACTOR )
         applyImpulse( imp );
      }

   // A separate, larger threshold on the same magnitude, and a
   // different receiver: the vehicle's own virtual.  Not an else of the above.
   if( lenSq > SS_AREA_ARC_THRESHOLD )
      setImpactDirection( &imp );

   // The tail is the death path, the part-destruction walk (about 3.2 KB). It is not
   // written yet, so this arm calls a function that does not exist and the chain from a lethal blast
   // to a pulled-off part is open.
   areaRunPartDestructionWalk( ev );

   setMaskBits( NetMaskDamageState );

   // The after state, compared to the before state taken at the top as a raw
   // integer compare, not a float compare.  ssDamageEntries.h says the value is a packed
   // field of two-bit health levels, which is why an integer comparison is the right one.
   if( statesBefore != esDamageRecord.packRegionDamageStates() )
      setMaskBits( NetMaskRegionStates );
      }

   return true;
}

// pullOff. Vehicle::processEvent's 0x453 arm, a pure forwarder:
// it computes one world position, vehicle->[0x4a0] + ev->[0x24] (the p member of the second
// TMat3F), and hands everything to pullOff. The sum is built in a temporary and copied to a
// named local before the call; both are kept. Always returns true.
bool Vehicle::pullOffPartForEvent( ESDestroyEvent *ev )
{

   // The sum is built in a temporary and copied out with three
   // integer moves: Point3F's by-value operator+.
   Point3F pos = publishedTransform.p + ev->offset;

   // The argument order here is the cluster'S own proof of the
   // LEFT-TO-RIGHT RULE; see the header.  The first pushed argument (&ev[0x30]) is first and therefore leftmost,
   // and the callee hands the second stack word to applyImpulse as a vector while using the first as a
   // scalar.  A right-to-left reading passes the integer 1 where the Point3F* belongs.
   //
   // The vehicle register is NOT reloaded before the call -- it still holds the vehicle from entry.  Same
   // register-flow trap ssHercEvents.h records for A4 and E5.
   pullOffPart( ev->part,
                         pos,
                         ev->direction,
                         1 );

   return true;
}

//=============================================================================================
//  8.  fwd_detachAllParts
//
//  Vehicle::processEvent's 0x466 arm.  The part code is read as a ZERO-EXTENDED BYTE, so
//  the part code is unsigned and a code above 0x7f does not become negative.  The vehicle register is not touched
//  and still holds the vehicle.
//
//  Always returns true.
//=============================================================================================
//@ 0x004734d4
bool Vehicle::detachAllParts( ESRegenEvent *ev )
{

   detachAllPartsOf( ev->part );
   return true;
}

// Calls pullOff for each code in the list with a zero
// position and direction, then frees the list and clears it. The code goes in as a whole
// dword; the callee reads DL.
//@WRITTEN 0x004734e0 Vehicle::pullOffQueuedParts
void Vehicle::pullOffQueuedParts()
{
   if( destroyedPartCodes == 0 )
      return;

   Int32 n = destroyedPartCodes[ 0 ];
   for( Int32 i = 0; i < n; i++ )
   {
      Int32 code = destroyedPartCodes[ i + 1 ];
      pullOffPart( code, Point3F( 0.0f, 0.0f, 0.0f ),
                            Point3F( 0.0f, 0.0f, 0.0f ), 0 );
   }

   ::operator delete[]( destroyedPartCodes );
   destroyedPartCodes = 0;
}

// The shape-instance object types used by getMountedItemCenter.
typedef TS::ShapeInstance::PluginObjectInstance SSMlPluginObj;

typedef TS::ShapeInstance::ShapeObjectInstance  SSMlShapeObj;

//@WRITTEN 0x00473560 Vehicle::getMountedItemCenter
void Vehicle::getMountedItemCenter( Int32 regionKey,
                               float *centreOut, Int32 objectSpace )
{
   ESShapeInstance *inst;
   TS::ShapeInstance::NodeInstance *node;
   const Point3F *itemOffset;
   SSMlShapeObj *asShapeObj;
   Point3F p;
   Box3F box;
   Point3F centre;

   // The readiness guard; returns without writing centreOut.
   if( !vehicleDefinition->regionNodeIndices )
      return;

   // Which shape instance: the server keeps it in the scratch collision image, the client in the render image.
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
      inst = (ESShapeInstance *) collisionImage.shapeImage->shapeInst;
   else
      inst = clientRenderImage->shapeInstance;

   // animateDetail( inst, inst->[0x1b0] ).
   inst->animateDetail( inst->collisionDetailLevel );

   // Index -1 selects the last id in its region row.
   node = findRegionNode( regionKey, -1 );

   if( !node || node->fObjectList.empty() )
   {
      if( !node )
      {
         // Three stores, each reloading centreOut.
         centreOut[0] = 0;
         centreOut[1] = 0;
         centreOut[2] = 0;
         return;
      }

      // The simple mount: the node transform's own position.
      p = node->fpTransform->p;
      if( (UInt8) objectSpace )
         *(Point3F *) centreOut = p;
      else
         m_mul( p, publishedTransform, (Point3F *) centreOut );
      return;
   }

   // The node's first object instance against the two original object-instance types.
   asShapeObj = dynamic_cast<SSMlShapeObj *>( node->fObjectList[ 0 ] );

   if( asShapeObj )
   {
      asShapeObj->getBox( inst, box );
      itemOffset = &asShapeObj->fObject.fObjectOffset;
   }
   else
   {
      SSMlPluginObj *asPluginObj = dynamic_cast<SSMlPluginObj *>( node->fObjectList[ 0 ] );

      if( !asPluginObj )
      {
         centreOut[0] = 0;
         centreOut[1] = 0;
         centreOut[2] = 0;
         return;
      }

      // Plugin arm: the box source is the plugin's RenderItem chain (see ssMlGetPluginObjectBox).
      TS::ShapeInstance *source = (TS::ShapeInstance *) asPluginObj->fpItem;   // the render item is a shape instance
      source->getNode( 0 )->fObjectList[ 0 ]->getBox( source, box );
      itemOffset = &asPluginObj->fObjectOffset.p;
   }

   // The common tail: centre = ( box.fMin + box.fMax ) * 0.5 + itemOffset.
   float sumX, sumY, sumZ;
   sumX = box.fMin.x + box.fMax.x;
   sumY = box.fMin.y + box.fMax.y;
   sumZ = box.fMin.z + box.fMax.z;
   centre.x = sumX;
   centre.y = sumY;
   centre.z = sumZ;
   centre.x = 0.5f * centre.x;
   centre.y = 0.5f * centre.y;
   centre.z = 0.5f * centre.z;
   centre.x = itemOffset->x + centre.x;
   centre.y = itemOffset->y + centre.y;
   centre.z = itemOffset->z + centre.z;

   m_mul( centre, *node->fpTransform, &p );

   if( (UInt8) objectSpace )
      *(Point3F *) centreOut = p;
   else
      m_mul( p, publishedTransform, (Point3F *) centreOut );
}

//---------------------------------------------------------------------------------------------
// getMountedItemBounds, called by processAnimationTriggerFrames. It uses the mounted
// region's last node. An absent node or a node without object instances returns the unit box;
// otherwise the first object is queried as a shape object, then as a plugin object and its item's
// first node object.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x004737d4 Vehicle::getMountedItemBounds
void Vehicle::getMountedItemBounds( Int32 code, Box3F *box )
{
   if( vehicleDefinition->regionNodeIndices == 0 )
      return;
   TS::ShapeInstance *si;
   if( SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
      si = collisionImage.shapeImage->shapeInst;
   else
      si = (TS::ShapeInstance *) clientRenderImage->shapeInstance;
   si->animateDetail( ( (ESShapeInstance *) si )->collisionDetailLevel );

   const TS::ShapeInstance::NodeInstance *node = findRegionNode(code, -1 );
   if( node == 0 || node->fObjectList.empty() )
   {
      box->fMin.set( -1.0f, -1.0f, -1.0f );
      box->fMax.set( 1.0f, 1.0f, 1.0f );
      return;
   }
   TS::ShapeInstance::ShapeObjectInstance *shapeObj =
      dynamic_cast<TS::ShapeInstance::ShapeObjectInstance *>( node->fObjectList[ 0 ] );
   if( shapeObj )
   {
      shapeObj->getBox( si, *box );
      return;
   }
   TS::ShapeInstance::PluginObjectInstance *plugin =
      dynamic_cast<TS::ShapeInstance::PluginObjectInstance *>( node->fObjectList[ 0 ] );
   if( plugin )
   {
      TS::ShapeInstance *item = (TS::ShapeInstance *) plugin->fpItem;
      const TS::ShapeInstance::NodeInstance *itemNode = item->getNode( 0 );
      TS::ObjectInstance *first = itemNode->fObjectList[ 0 ];
      first->getBox( item, *box );
      return;
   }
   box->fMin.set( -1.0f, -1.0f, -1.0f );
   box->fMax.set( 1.0f, 1.0f, 1.0f );
}

// Twin of the function below except the tail call, which is the clear half
// (the node-level detach); pullOff's common tail calls it. Int32 `code`, as there.
//@WRITTEN 0x0047392c Vehicle::pullOffPartByType
void Vehicle::pullOffPartByType( Int32 code )
{
   if( ( vehicleDefinition )->regionNodeIndices == 0 || destructionState != 0 )
      return;
   TS::ShapeInstance::NodeInstance *node = findRegionNode(code, -1 );
   TS::PartInstance::pullOff( node, false );
}

// The write-1 half of the node pair: looks the node up by type index (no null
// test on the result) and calls putOn( node, 0 ).
// `code` is an Int32, not a UInt8: the body hands it to the lookup untouched, which only a
// full-width parameter compiles to. The result is a named local before the call, which keeps
// the scratch register.
//@WRITTEN 0x00473958 Vehicle::detachPartByType
void Vehicle::detachPartByType( Int32 code )
{
   if( ( vehicleDefinition )->regionNodeIndices == 0 || destructionState != 0 )
      return;
   TS::ShapeInstance::NodeInstance *node = findRegionNode(code, -1 );
   TS::PartInstance::putOn( node, false );
}

// pullOff. It takes the vehicle, `code` (a UInt8), then `pos`, `dir` (handed to
// applyImpulse) and a flag; It has two forwarders.
// flag != 0: builds real debris, one SimPartDebris per pulled part (given the part's world
// transform, the vehicle's velocity and an impulse away from `pos`), then a cloud object handed
// to the manager. flag == 0: just pulls every part off the shape, with no allocation. Both fall
// into a common tail.
// The guards return before the Vector is constructed, so no destructor runs for it. The identity
// matrix is stored in the compiler's order (the first row before the second); do not sort it. The marshalling
// of the 52-byte transform onto the stack is the by-value argument.
// The new void*[n] array and every SimPartDebris in it go to constructPartDebrisCloud, which the
// manager then owns; with n == 0 neither is made. A global is cleared before every
// operator new, once per part.
//@WRITTEN 0x00473984 Vehicle::pullOffPart
void Vehicle::pullOffPart( Int32 code, const Point3F &pos,
                           const Point3F &dir, bool flag )
{
   // Both guards precede the vector; see above.
   if( !vehicleDefinition->regionNodeIndices )
      return;

   if( destructionState )
      return;

   Vector<TS::PartInstance *> parts( 5 );                      // dx = 5: Vector<TS::PartInstance*>::Vector(short)

   // Only the LOW BYTE of the flag is tested.
   ResourceManager *tag;
   if( flag )
      tag = SimResource::get( getManager() );

   // The same `detail count - 2` detachAllParts computes; second independent site.
   const Int32 n = esShapeInstance->getShape().fDetails.size() - 2;
   Int32 d;                                                    // the detail loop's counter, again in the plain arm
   TS::ShapeInstance::NodeInstance *node;                      // the region node, in both arms

   if( flag )
   {
      //--- the debris arm ---------------------------------------------------------------------

      clientRenderImage->resetMaterialList();

      // The type-7 container is the sampler's stack argument.
      SimContainer *rootContainer = static_cast<SimContainer *>(
            getManager()->findObject( SimRootContainerId ) );

      float groundLightLevel;
      const bool haveLightLevel =
            sampleGroundLightLevel( &groundLightLevel, &publishedTransform,
                                      esShapeInstance, rootContainer );

      for( d = 0; d < n; d++ )
         esShapeInstance->animateDetail( d );

      // The lookup's result is the second argument to the shape-level pull-off.
      node = findRegionNode( code, 0 );
      TS::PartInstance::pullOff( esShapeInstance, node, parts, true,
                                 *tag );

      TMat3F world;                                             // declared before debris: debris[ i ] stays indexed
      SimPartDebris **debris;
      if( parts.size() )
         debris = new SimPartDebris *[ parts.size() ];

      for( Int32 i = 0; i < parts.size(); i++ )
      {

         TS::PartInstance *part = parts[ i ];
         m_mul( part->fRootDeltaTransform, publishedTransform, &world );
         part->fRootDeltaTransform.identity();

         ssExplodeChooserSecondary[ 0 ].p = 0.0f;               // once per part

         SimPartDebris *obj = debris[ i ] = new SimPartDebris( part, ssExplodeChooserSecondary, SSDM_DEBRIS_PARAM );

         obj->setPosition( world, true );
         obj->setLinearVelocity( lVelocity );

         // pos minus the world transform's position -- the impulse points AWAY from
         // the blast.
         obj->applyImpulse( Point3F( pos.x - world.p.x, pos.y - world.p.y, pos.z - world.p.z ), dir );

         if( haveLightLevel )
            obj->setLighting( groundLightLevel );
      }

      if( parts.size() )
         getManager()->addObject( new SimPartDebrisCloud( debris, parts.size() ) );
   }
   else
   {
      //--- the plain arm ----------------------------------------------------------------------
      // No allocation, no debris; each part is simply pulled off the node tree.
      for( d = 0; d < n; d++ )
      {
         node = findRegionNode( code, d );
         if( node )
            TS::PartInstance::pullOff( node, false );
      }
   }

   // The common tail.  Both arms reach it; the two early guards do not.
   pullOffPartByType( code );
   // ~Vector<TS::PartInstance*>( &parts, 2 ) runs at scope exit.
}

// the part flags as the BitSet32 the original code tests.  A derived view carries the bool-returning
// member the original's flag test goes through; it adds no data and is never constructed.
class SSDMPartFlagsVehicle : public Vehicle
{
public:
   bool cloakBitSet() const { return statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ); }
};

// detachAllParts. For each detail but the last two, looks up the object of that
// type and puts it on (putOn( o, 0 )), then detaches the part by type, resets the shape's detail and,
// when the part flag is set, calls a no-op.
// The count is a local. `code` is an Int32 kept whole. The flag test is an inline bool
// accessor over BitSet32::test, whose result is converted to bool a second time.
//@WRITTEN 0x00473c78 Vehicle::detachAllPartsOf
void Vehicle::detachAllPartsOf( Int32 code )
{
   if( !vehicleDefinition->regionNodeIndices || destructionState )
      return;
   int n = esShapeInstance->getShape().fDetails.size() - 2;
   for( int i = 0; i < n; i++ )
   {
      TS::ShapeInstance::NodeInstance *node = findRegionNode( code, i );
      if( node )
         TS::PartInstance::putOn( node, false );
   }
   detachPartByType( code );
   esShapeInstance->clearThreadOptimizations();
   if( cloakBitSet() )
      clientRenderImage->clearMaterialOverrideActive();
}

//@WRITTEN 0x00473d14 Vehicle::markDestroyed
void Vehicle::markDestroyed( Int32 value )
{
   destructionState = value;
   type = SS_DESTROYED_VEHICLE_TYPE;
   throttleCommand = 0.0f;
   if( pilotRecord )
      pilotRecord->active = 0;

   if( gCampaignRoster.saveGameLoaded && aiProfileId == -1
    && SimGame::get()->getManager( SimGame::SERVER ) == getManager()
    && !testVehicleStateFlag( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
   {
      gCampaignRoster.pilots[ SS_CAMPAIGN_PLAYER_SLOT ]->active = 0;
   }

   if( getManager() == SimGame::get()->getManager( SimGame::SERVER ) )
    if( gCampaignRoster.saveGameLoaded )
    if( getManager()->findObject( SS_DESTROY_SQUAD_NAME ) == static_cast<SimObject *>( this ) )
   {
      SimMessageEvent::post( PlayerManager::get( SimGame::get()->getManager( SimGame::CLIENT ) ), getManager()->getCurrentTime() + SS_DESTROY_MESSAGE_DELAY,
                            SS_DESTROY_MESSAGE_CODE );
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) != getManager() )
   {
      ChannelEvent *event = new ChannelEvent;
      event->eventKey = IDCH_COMPUTER;
      event->operation = SS_CHANNEL_EVENT_STOP_PLAYBACK;
      event->flags.set( SimEvent::Guaranteed ); event->flags.set( SimEvent::Ordered );
      event->time = manager->getCurrentTime();
      manager->postCurrentEvent( ChatSchedulerId, event );
   }
}


//=============================================================================================
// THE driver -- native Vehicle owner, driven by the replicated region id.
//=============================================================================================
//@WRITTEN 0x00473eec Vehicle::explode
void Vehicle::explode( Int32 componentId )
{
   // Sampled once at the top into a stack byte; read again below.
   bool spinDebris = ( type & SS_EXPLODE_FLAG_SPIN_DEBRIS ) != 0;
   int  j;

   // The type record's explode field must be non-null or explode does nothing at all.
   if( vehicleDefinition->regionNodeIndices == 0 )
      return;

   // Range test, then the console line.
   if( firstDamageRegion > componentId || !( firstDamageRegion + damageRegionCount > componentId ) )
   {
      CMDConsole::getLocked()->printf( SS_EXPLODE_RANGE_ERROR );
      return;
   }

   // Already destroyed.
   if( destructionState != 0 )
      return;

   // Constructed after all early-return guards; destructor at scope exit.
   Vector<TS::PartInstance *> parts( VectorDefaultBlockSize );
   TMat3F partToWorld;

   ResourceManager *resources = SimResource::get( manager );

   markDestroyed( Destroyed );

   // ActionCoordinator::onPlayerDestroyed.
   if( isLocallyOwned() )
      static_cast<ActionCoordinator *>( manager->findObject( ActionCoordinatorId ) )->onPlayerDestroyed( this );

   // The same bit tested a second time.
   if( isLocallyOwned() )
   {
      // Original tests both spawn slots; either -1 jumps to the identity arm
      if( cockpitNodeIndex != NoCockpit && cockpitDetailIndex != NoCockpit )
      {
         TMat3F ejectInverse;
         TMat3F refToEject;

         // 13-dword copy of the eject node's transform.  The third slot is never tested.
         ejectInverse = esShapeInstance->getTransform( aimNodeIndex );

         // TMat3F::inverse() inline (m_mat3.h).
         ejectInverse.inverse();

         // Unconditional (the guard above covers -1).
         esShapeInstance->animateDetail( cockpitDetailIndex );

         refToEject = esShapeInstance->getTransform( cockpitNodeIndex );

         // Offset 0x2c of the copy is p.y.  Literal and unexplained.
         refToEject.p.y = 0.0f;

         // Only the result pointer has a parameter temp: m_mul wrapper.
         m_mul( refToEject, ejectInverse, &ejectToReference );
      }
      else
      {
         ejectToReference.identity();
      }


      reactorState.removeCallbackEntry( &subsystemDrainLevel );
      subsystemDrainSatisfied = 0;
   }

   // Unconditional.
   clientRenderImage->resetMaterialList();

   // Three consecutive slots: lightingCoeff, root, hasLighting.
   float lightingCoeff;
   SimContainer *root = (SimContainer *) manager->findObject( SimRootContainerId );
   bool hasLighting = sampleGroundLightLevel( &lightingCoeff, &publishedTransform, esShapeInstance, root );

   // The original reloads the shape instance's detail field on each test; do not cache it.
   int d;
   for( d = 0; d < esShapeInstance->collisionDetailLevel; d++ )
      esShapeInstance->animateDetail( d );

   // The counter is reset and reused, not a literal 0.
   d = 0;
   TS::ShapeInstance::NodeInstance *startNode = esShapeInstance->getDetail( d );

   // The same counter is findRegionNode's index.
   TS::ShapeInstance::NodeInstance *breakNode = findRegionNode( componentId, d );
   if( !breakNode )
      breakNode = startNode;

   // Zeroed first, then the restricted test, then three guards, then the lookup.
   TS::ShapeInstance::NodeInstance *carrier = 0;
   // The restricted byte jumps forward to the breakNode arm, so the guarded
   // lookup is the fall-through arm.
   if( !vehicleDefinition->restricted )
   {
      if( esShapeInstance != 0 && clientRenderImage != 0
          && clientRenderImage->animationNodeIndicesByDetail.size() != 0 )
         carrier = esShapeInstance->getNode( clientRenderImage->animationNodeIndicesByDetail[ d ] );
   }
   else
      carrier = breakNode;

   bool carrierPlaced = false;

   // Re-tests the same byte.
   if( vehicleDefinition->restricted )
   {
      TS::PartInstance::breakShape( esShapeInstance, startNode, SS_EXPLODE_BREAK_PROBABILITY,
                                    parts, *resources );
   }
   else
   {
      TS::PartInstance::breakShape( esShapeInstance, startNode, breakNode, parts, true, *resources );
   }

   // Plain expression.
   // a ternary (fiery -> constant 1; else a compare and set), not an || chain.
   bool primaryRegion = vehicleDefinition->fieryDeath ? true : ( componentId == firstDamageRegion );

   // Four ternaries, four stores.
   // Four scalar locals in the original slot order, not one struct.
   Int32 explosionId = primaryRegion ? SS_EXPLODE_EXPLOSION_PRIMARY : SS_EXPLODE_EXPLOSION_SECONDARY;
   float spawnImpulse = primaryRegion ? SS_EXPLODE_IMPULSE_PRIMARY : SS_EXPLODE_IMPULSE_SECONDARY;
   float expireProbability = primaryRegion ? SS_EXPLODE_EXPIRE_P_PRIMARY : SS_EXPLODE_EXPIRE_P_SECONDARY;
   SimDebrisPartInfo *chooser = primaryRegion ? ssExplodeChooserPrimary : ssExplodeChooserSecondary;

   chooser[ 0 ].p = SS_EXPLODE_DETAIL_P_BASE - SS_EXPLODE_DETAIL_P_SCALE * SimDebrisCloud::detailScale;

   // Unchecked result.  parts.size() is re-read everywhere (no partCount).
   SimPartDebris **debris = new SimPartDebris *[ parts.size() ];

   for( j = 0; j < parts.size(); j++ )
   {
      TS::PartInstance *part = parts[ j ];

      // Inputs are non-local (temps), the result is a local.  fRootDeltaTransform is the part's root delta.
      m_mul( part->fRootDeltaTransform, publishedTransform, &partToWorld );

      SimPartDebris *piece = debris[ j ] = new SimPartDebris( part, chooser, SS_EXPLODE_DEBRIS_TIMEOUT );

      // Matrix by value, force = true.
      piece->setPosition( partToWorld, true );

      piece->setLinearVelocity( getLinearVelocity() );

      // SimDebris::setLighting -> image.setLighting (two inline levels).
      if( hasLighting )
         piece->setLighting( lightingCoeff );

      // No node-count test and no breakNode null test.
      if( part->getNode( 1 )->fNode.fName == breakNode->fNode.fName )
      {
         // Accumulates across parts (Point3F::operator+= / -=).
         destructionImpulsePoint += publishedTransform.p;
         destructionImpulsePoint -= partToWorld.p;

         piece->applyImpulse( destructionImpulsePoint, destructionImpulse );

         // Random::getFloat( 0, 1 ) < expireProbability; secondary catch-all id never expires.
         if( piece->getDebrisId() != SS_EXPLODE_SECONDARY_CATCHALL_ID
             && ssAreaRandom.getFloat( 0.0f, 1.0f ) < expireProbability )
            piece->setDuration( 0.0f );
      }
      else if( vehicleDefinition->explosionImpulse != 0.0f )
      {
         // BitSet32 conversion operator, then & mask (no != 0).
         if( getType() & SS_EXPLODE_FLAG_RANDOM_IMPULSE )
         {
            float magnitude = vehicleDefinition->explosionImpulse * piece->getMass();
            piece->applyImpulse( Point3F( ssAreaRandom.getFloat( -magnitude, magnitude ) * 0.5f,
                                          ssAreaRandom.getFloat( -magnitude, magnitude ) * 0.5f,
                                          ssAreaRandom.getFloat( -magnitude, magnitude ) * 0.5f ) );
         }
         else
         {
            // Straight up, through the two-argument form with the accumulated point.
            piece->applyImpulse( destructionImpulsePoint,
                                 Point3F( 0, 0, vehicleDefinition->explosionImpulse * piece->getMass() ) );
         }
      }

      // TMat3F::identity() on the part's embedded transform, every path.
      part->fRootDeltaTransform.identity();

      // At most one part carries the explosion.
      if( !carrierPlaced && carrier )
      {
         int k;
         for( k = 0; k < part->getNumNodes(); k++ )
         {
            if( part->getNode( k )->fNode.fName != carrier->fNode.fName )
               continue;

            // SimDebris::setExplosion, header inline (spawnTimeout fabs, expire=false).
            piece->setExplosion( explosionId, spawnImpulse );

            piece->setBounceSound( SS_EXPLODE_BOUNCE_SOUND, SS_EXPLODE_BOUNCE_VEL_THRESH,
                                   SS_EXPLODE_BOUNCE_REFRACTORY );

            if( componentId == firstDamageRegion )
            {
               piece->setDuration( 0.0f );
            }
            else
            {
               explosionCarrierDebris = piece;

               // getFloat() * 3pi - 3pi/2, three draws x, y, z, on the member.
               if( spinDebris )
                  explosionCarrierDebris->setAngulerVelocity(
                     Point3F( ssAreaRandom.getFloat() * SS_EXPLODE_SPIN_RANGE - SS_EXPLODE_SPIN_HALF_RANGE,
                              ssAreaRandom.getFloat() * SS_EXPLODE_SPIN_RANGE - SS_EXPLODE_SPIN_HALF_RANGE,
                              ssAreaRandom.getFloat() * SS_EXPLODE_SPIN_RANGE - SS_EXPLODE_SPIN_HALF_RANGE ) );

               // Direct call: no parameter temps.
               if( isLocallyOwned() )
                  m_mul( ejectToReference, *part->getNode( k )->fpTransform, &brokenNodeToWorld );
            }

            carrierPlaced = true;
            break;
         }
      }
   }

   SimPartDebrisCloud *cloud = new SimPartDebrisCloud( debris, parts.size() );
   manager->addObject( cloud );

   if( explosionCarrierDebris )
      deleteNotify( explosionCarrierDebris );

   // Inline table lookup, then Sfx::Manager::PlayAt inline.
   if( regionSoundIds != 0 && regionSoundIds->size() > componentId - firstDamageRegion )
   {
      Int32 soundId = (*regionSoundIds)[ componentId - firstDamageRegion ];
      if( soundId )
         Sfx::Manager::PlayAt( manager, (DWORD) soundId, getTransform(), Point3F( 0, 0, 0 ) );
   }

   // ~Vector<TS::PartInstance*> (the instance is the shared one).
}

//@WRITTEN 0x00474ee4 Vehicle::breakIntoPartDebris
void Vehicle::breakIntoPartDebris()
{
   if( destructionState )
      return;

   Vector<TS::PartInstance *> parts( VectorDefaultBlockSize );
   ResourceManager *rm = SimResource::get( manager );
   markDestroyed( Destroyed );
   if( isLocallyOwned() )                                                   // two nested bool accessors
      static_cast<ActionCoordinator *>( manager->findObject( ActionCoordinatorId ) )->onPlayerDestroyed( this );
   clientRenderImage->resetMaterialList();

   Int32 d;
   for( d = 0; d < esShapeInstance->collisionDetailLevel; d++ )
      esShapeInstance->animateDetail( d );

   d = 0;
   TS::ShapeInstance::NodeInstance *start = esShapeInstance->getDetail( d );
   TS::PartInstance::breakShape( esShapeInstance, start, 0,
                                 parts, true, *rm );

   Int32 explosionId = IDDTS_SHOCK_M;
   SimDebrisPartInfo *chooser = ssExplodeChooserSecondary;
   float impulse     = 600.0f;
   chooser[ 0 ].p = 0.8f - 0.6f * SimDebrisCloud::detailScale;

   Int32 partCount = parts.size();
   if( partCount )
   {
      TS::PartInstance *part = parts[ 0 ];
      TMat3F world;
      m_mul( part->fRootDeltaTransform, publishedTransform, &world );
      SimPartDebris *debris = new SimPartDebris( part, chooser, 1000.0f );
      debris->setPosition( world, true );
      debris->setLinearVelocity( getLinearVelocity() );
      part->fRootDeltaTransform.identity();
      debris->setExplosion( explosionId, impulse );
      manager->addObject( debris );
   }
}

//@ 0x00475134
void Vehicle::onRegionDestroyed( Int32 regionKey, SimDamageEvent *ev )
{
   //------------------------------------------------------------------------------------------
   // The destroyed latch, read on entry.  A vehicle that is already dead does
   // nothing here -- which is what makes the walk's second and third pullOff calls on the same
   // tick no-ops once the first one has killed it.
   //------------------------------------------------------------------------------------------
   if( destructionState != 0 )
      return;

   //------------------------------------------------------------------------------------------
   // THE PER-TYPE RECORD'S readiness guard.  ssExplode.h records the same test on
   // the same two fields -- "explode field non-null or explode returns immediately" -- from a different
   // function.  Two readings, and this one is a third site.
   //------------------------------------------------------------------------------------------
   if( vehicleDefinition->regionNodeIndices == 0 )
      return;

   //------------------------------------------------------------------------------------------
   // The death predicate.
   //
   // Written out rather than calling ssDpRegionIsFatal, because the original code cannot tell
   // "outside the window" from "not vital": the first two tests return and the third branches to
   // the part-shedding arm.  Collapsing them into one bool would send an out-of-window key down
   // the shedding path, which detaches a part and posts an event to every ghost.
   //------------------------------------------------------------------------------------------
   if( firstDamageRegion > regionKey )
      return;
   if( firstDamageRegion + damageRegionCount <= regionKey )
      return;

   if( vitalRegions[ regionKey - firstDamageRegion ] != 0 )
   {
      //------------------------------------------------------------------------------------------
      // The fatal arm.  The vehicle is destroyed.
      // The one call here writes the destroyed latch (inc/ssDamageState.h lists this site among its callers).
      // Nothing else in either of these two functions writes it.
      //------------------------------------------------------------------------------------------
      markDestroyed( Destroyed );

      // The state word.  ssSpawnState.cpp writes 0x3a16 or 0 to the same field at spawn
      // depending on the flags & 2; 0x3002 is the destroyed value and is NOT one of those two.
      collisionMask = SSDP_DESTROY_STATE_WORD;

      // The linear velocity, zeroed.  The `lea` is issued before the state
      // word store and the three zero stores after it; the order is immaterial and is kept anyway.
      lVelocity.set( 0.0f, 0.0f, 0.0f );

      desiredSpeed = 0.0f;

      //------------------------------------------------------------------------------------------
      // It is the vital region that killed the vehicle, and it is written here and in no
      // other branch.
      //------------------------------------------------------------------------------------------
      destructionRegionId = regionKey;

      if( ev != 0 && ev->collisionInfo != 0 )
      {
         // The impulse force is the damage event's momentum vector, verbatim.
         destructionImpulse = ev->mv;

         // The impulse point is the collision point through the collision transform,
         // less the object transform's own position -- i.e. it is stored object-RELATIVE.
         // ssExplode.h:136 calls this field "Point3F added to the impulse point", which is the same
         // relationship seen from the consumer's end: explode adds back what this took off.
         CollisionSurfaceList &surfaces = ev->collisionInfo->surfaces;
         m_mul( surfaces[ 0 ].position, surfaces.tWorld, &destructionImpulsePoint );
         destructionImpulsePoint -= publishedTransform.p;
      }
      else
      {
         // Both vectors zeroed, force first, in ascending order within each.
         destructionImpulse.set( 0.0f, 0.0f, 0.0f );
         destructionImpulsePoint.set( 0.0f, 0.0f, 0.0f );
      }

      //------------------------------------------------------------------------------------------
      // THE SELF-blast is gated on the first region.
      //
      // The field is RE-READ off the vehicle rather than compared against the parameter, which is not
      // a distinction without a difference: markVehicleDestroyed is a 467-byte routine that posts
      // events, and this is the original code's own re-read after it.  Kept as a re-read.
      //
      // Only the region window's first index blows up.  On a Herc that is region 0, and regions 1 and
      // 4..11 kill the vehicle silently -- destroyed, no blast.  ssExplode.cpp:204 reads the same
      // test of that member in a different function for a different decision.
      //------------------------------------------------------------------------------------------
      if( destructionRegionId != firstDamageRegion )
         return;

      //------------------------------------------------------------------------------------------
      // The SimDamageEvent, built on the stack, in original store order.
      //
      // Two ordering facts a tidier transcription loses:
      //   * the team is written before the origin, in that order.
      //   * the origin is written twice -- 0, then the vehicle's id.
      // Neither changes the outcome; both are kept because rule 3 says original order, and because the
      // second write of the origin is what proves the first is not a different field.
      //
      // Zeroing the whole struct first is a deliberate, labelled divergence.  The original code leaves
      // the time and the hv words as stack garbage; reading an uninitialised value is
      // undefined in this tree, and zero is the one choice that cannot be wrong for a reason this
      // file made up.  ssAreaDamage.h makes the identical call about the same callee's query.detail
      // and records it the same way.
      //------------------------------------------------------------------------------------------
      SimDamageEvent bev;                                       // inlined ctor chain
      bev.origin       = getId();
      bev.damageType   = SSDP_BLAST_DAMAGE_TYPE;

      //------------------------------------------------------------------------------------------
      //------------------------------------------------------------------------------------------
      if( reactorState.type != 0 )
      {
         bev.damageValue = reactorState.type->meltdownDamage;

         //------------------------------------------------------------------------------------------
         // THE SELF-BLAST.
         //
         // The two floats are the radius and the impulse scale; the order is settled from the callee's frame,
         // not from the push direction alone.  applyBlastInRadius takes five stack dwords; the first push is the
         // radius.  A right-to-left reading would make the manager the radius, which is the kind of nonsense
         // that makes this one decidable.
         //
         //     radius = shape->[0x70]->[0x04] * 2.0f       -- a bound off the shape instance
         //     scale  = mass * 0.125f     -- ssHercEvents.h:189 names that field the MASS
         //
         // So a heavier machine throws its neighbours harder and a bigger one reaches further, which is
         // consistent and is NOT how the identification was made.
         //------------------------------------------------------------------------------------------
         // The base direction is a ZERO Point3F built on the stack after the pushes: a temporary in the argument list.

         // The mask comes at run time; ssAreaDamage.h read that address
         // as data and this uses the value it found rather than re-deriving it.
         applyBlastInRadius( &transform.p,
                             Point3F( 0.0f, 0.0f, 0.0f ),
                             gProjectileBlastMask,
                             esShapeInstance->getShape().fRadius * SSDP_BLAST_RADIUS_SCALE,
                             coefficient.mass * SSDP_BLAST_IMPULSE_SCALE,
                             &bev,
                             getId(),
                             getManager() );
      }
   }
   else
   {
      //---------------------------------------------------------------------------------------
      // THE NON-VITAL ARM -- the part comes off and the vehicle lives.  226 bytes.
      //---------------------------------------------------------------------------------------

      // The fifth `pullOff`: re-tests the same two guards, then
      // lookupObjectByTypeIndex(vehicle, key, -1) -> the TS node-level detach.
      pullOffPartByType( regionKey );

      // `ret 4`, so the pushed 0 is the callee's to clean.  centre is a Point3F out.
      Point3F centre;
      getMountedItemCenter( regionKey, &centre.x, 0 );

      // The contact offset, relative to the part's centre.  ev is NULL on six of the
      // walk's seven callers and its collisionInfo is null on more, so both are tested.
      Point3F offset;
      if( ev != 0 && ev->collisionInfo != 0 )
      {
         // m_mul( ci->[0x1c] + 4, &ci->[0x20], &offset ) -- the winning surface's
         // point through the collision transform.  CDECL: the three pushes are right to left.
         CollisionSurfaceList &surfaces = ev->collisionInfo->surfaces;
         m_mul( surfaces[ 0 ].position, surfaces.tWorld, &offset );

         // The result is offset - centre, all three.
         offset -= centre;
      }
      else
      {
         offset.set( 0.0f, 0.0f, 0.0f );
      }

      //---------------------------------------------------------------------------------------
      // Tell every ghost.  One 0x453 event per connection that has this vehicle
      // ghosted, posted through the manager.  Vehicle::processEvent's 0x453 arm forwards to the real pullOff
      // so this is the server half of a detach that ssDetachMisc.cpp already has the client
      // half of.  The two were transcribed from opposite ends and meet here.
      //---------------------------------------------------------------------------------------
      SimSet *ghostManagers = (SimSet *) getManager()->findObject( GhostManagerSetId );

      // The count is RE-READ every iteration, and the test is at the bottom
      // of the loop with a jump in -- a `for` whose condition is evaluated first.
      for( Int32 i = 0; i < ghostManagers->size(); i++ )
      {
         Net::GhostManager *conn = (Net::GhostManager *) (*ghostManagers)[ i ];

         // -1 means this connection does not have the object ghosted.  The original
         // test is `index == -1` and NOT `index < 0`.
         Int32 ghostIndex = conn->getGhostIndex( this );
         if( ghostIndex == -1 )
            continue;

         // original HAZARD: the null test exists, and its failure path falls into the
         // common tail below with the pointer still NULL.  Reproduced, not repaired.
         ESDestroyEvent *e = new ESDestroyEvent;

         // The common tail, entered with e == 0 on the allocation-failure path.
         e->flags.set( SimEvent::Guaranteed | SimEvent::ToGhost );
         e->part = (UInt8) regionKey;
         e->offset = offset;

         if( ev != 0 )
         {
            // ev->mv, the momentum vector, straight through.
            e->direction = ev->mv;
         }
         else
         {
            e->direction.set( 0.0f, 0.0f, 0.0f );
         }

         // The third dword is computed before any of the three is stored, so the
         // conn dereference happens even if the stores were to fault.  Original order kept.
         e->address.set( ghostIndex, conn->getOwner()->getId() );

         // manager->vtbl[0x54]( e )
         getManager()->postCurrentEvent( (SimEvent *) e );
      }
   }
}

// detachPartAndNotifyGhosts. Returns if the vehicle is destroyed, has no
// shape, or the key is outside the key range. Otherwise detaches the part by type, then
// for each GhostManager in set 0x24 (GhostManagerSetId, not null-tested) that has a ghost index for
// the vehicle posts an ESRegenEvent (Guaranteed|ToGhost, the key) addressed to its owner stream.
// A null new is not guarded: the stores go through it.
//@WRITTEN 0x00475578 Vehicle::detachPartAndNotifyGhosts
void Vehicle::detachPartAndNotifyGhosts( Int32 key )
{
   if( destructionState )
      return;
   if( vehicleDefinition->regionNodeIndices == 0 )
      return;
   if( firstDamageRegion > key )
      return;
   if( firstDamageRegion + damageRegionCount <= key )
      return;

   detachPartByType( key );

   SimSet *set = (SimSet *) getManager()->findObject( (SimObjectId) GhostManagerSetId );

   // An index loop, as in the original, not an iterator pair.
   for( Int32 i = 0; i < set->size(); i++ )
   {
      Net::GhostManager *gm = (Net::GhostManager *) ( *set )[ i ];
      Int32 idx = gm->getGhostIndex( this );
      if( idx == -1 )
         continue;

      ESRegenEvent *ev = new ESRegenEvent;                       // inline ctor (round 38 CD: plain new)

      ev->flags.set( SimEvent::Guaranteed | SimEvent::ToGhost );
      ev->part              = (UInt8) key;
      ev->address.set( idx, gm->getOwner()->getId() );               // SimAddress::set inlined: pObject 0
      getManager()->postCurrentEvent( ev );
   }
}

//---------------------------------------------------------------------------------------------
//
// SS_PD_ON_SERVER: SimGame::get()->getManager( 1 ) compared with the object's manager at every site,
// re-evaluated each time.  A macro: a bool inline adds a conversion, and the original sites
// branch straight off the compare.  ssEventIsManagerOne is the same expression out of line.
//
// The flag words are BitSet32s: a direct test is one conversion of BitSet32::test (it returns
// UInt32), and a test through the bool accessor converts a second time.
//---------------------------------------------------------------------------------------------
#define SS_PD_ON_SERVER( v ) \
   ( SimGame::get()->getManager( SimGame::SERVER ) == ( v )->getManager() )

// teamsHostile's body, inline as the original walk has it: both
// masks spilled to a frame byte pair, the two zero tests, bitMaskToIndex, the team relation row.
Int32 bitMaskToIndex( UInt8 mask );


static inline bool maskTeamsHostile( UInt8 aMask, UInt8 bMask )
{
   if( !aMask || !bMask )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( aMask ) ] & bMask ) != 0;
}

static inline bool componentGone( const SSSubsystemRateRecord *record )
{
   return record->component == 0 || record->component->queued != 0;
}
static inline bool componentGone( const Reactor *record )
{
   return record->component == 0 || record->component->queued != 0;
}

//---------------------------------------------------------------------------------------------
// THE queue.  The two damage queues are the same shape as
// every other vector in this image: count, capacity, block size and flags at
// the first words, and the array of pointers.
//
// NOT declared as the tree's tVector, on this project's rule that a recovered routine must not
// reach into one of THIS TREE'S objects at a original offset.  The arithmetic says they are the
// same thing and swapping is a one-line change.
//---------------------------------------------------------------------------------------------
struct SSPDVector
{
   Int32   count;
   Int32   capacity;
   Int16   blockSize;
   Int16   flags;
   void  **array;
};

//---------------------------------------------------------------------------------------------
// The shield charge, computed twice, identically.
//
//     entry = [ &vehicle[0xa04] + 0x54 ]        ; the DamageEntry backing the shield
//     charge = entry ? entry->[0x1c] * [ &vehicle[0xa04] + 0x58 ] : 0.0f
//
// The original code does not hoist it.  Two identical computations, one per threshold, and the
// second runs after the first has already been compared.  Written as two calls.
//
// Inline, as in the original (both copies sit in the walk), and
// the entry word is read twice.
//---------------------------------------------------------------------------------------------
static inline float pdShieldCharge( SSShieldRecord &subsys )
{
   return subsys.damageEntry
          ? subsys.damageEntry->curHits * subsys.invMaxHits
          : SS_PD_ZERO;
}

#define SS_PD_SHIELD_CHARGE( v ) \
   ( (v)->shieldRecord.damageEntry ? (v)->shieldRecord.damageEntry->curHits * (v)->shieldRecord.invMaxHits : 0.0f )

// The attacker order, inline in the walk: the vehicle and the attacker ride in
// the inline's parameter slots.  A plain `new` of the 0x1c record; the inline constructors make the two table
// stores, and all three field stores run on the null path as in the original.
static inline void pdIssueAttackOrder( Vehicle *target, Int32 attacker )
{
   Vehicle::OrderAttack *rec = new Vehicle::OrderAttack;
   rec->kind     = 2;
   rec->targetId = attacker;
   rec->heading  = 0;
   target->runGuardedCallback( rec );
}

//=============================================================================================
// Vehicle::areaRunPartDestructionWalk
//=============================================================================================
bool Vehicle::areaRunPartDestructionWalk( SimDamageEvent *ev )
{

   //-------------------------------------------------------------------------------------
   // Prologue and the destruction guard.
   //
   // `alreadyReset` is a byte, zeroed before anything else and used by
   // the weapon arm to run applyToAllComponents exactly once per call however many weapon keys
   // the queue holds.
   //-------------------------------------------------------------------------------------
   if( destructionState )
      return false;

   UInt8 alreadyReset = 0;

   //-------------------------------------------------------------------------------------
   // Cache the two servo health ratios.
   //
   // Server **OR** ghost: a server does it; a client
   // does it only when the ghost bit is set.  The double test pair is one `if`.
   //
   //-------------------------------------------------------------------------------------
   if( SS_PD_ON_SERVER( this ) || isLocallyOwned() )
   {
      leftServos  =
         esDamageRecord.hasEntryWithCode( 0x41 );
      rightServos =
         esDamageRecord.hasEntryWithCode( 0x42 );
   }

   //-------------------------------------------------------------------------------------
   // The two shield warnings.
   //
   // The gate is the opposite way round from the block above, and that is read off the branch,
   // not assumed: the branch jumps PAST the block when the manager matches.  So
   // this is client-SIDE ONLY, on a ghost (the ghost bit set), and only while the "shield out"
   // bit 0x200 is still clear.
   //
   // Bits 0x200 and 0x100 are set into the DWORD of the state flags and read back through the next BYTE,
   // which is the same word one byte up.  Written the way the original does it.
   //-------------------------------------------------------------------------------------
   if( !SS_PD_ON_SERVER( this )
       && isLocallyOwned()
       && !vehicleStateFlags.test( SS_PD_STATE_SHIELD_OUT ) )
   {
      // The two compares below are written as plain C and that is deliberate.  Both take the
      // unordered path into the warning arm in the original image, so on this compiler
      //     charge == 0.0f   is TRUE for a NaN
      //     charge <  0.25f  is TRUE for a NaN
      // Borland C++ 5.02 under borland.MAK's flags lowers `==` and `<` on floats to exactly that
      // idiom, so the plain operators reproduce the original behaviour and an isnan() guard would
      // Diverge from it.  This is a claim about this compiler's codegen, not about IEEE; a
      // strict-IEEE compiler would take the other branch for a NaN and the note is here so that
      // is caught rather than discovered.
      if( (Int32) shieldRecord.shieldComponent != 0
          && shieldRecord.currentCharge() == SS_PD_ZERO )
      {
         vehicleStateFlags |= SS_PD_STATE_SHIELD_OUT;
         if( (Int32) shieldRecord.shieldComponent != 0 )
            postTeamAdjustedChatMessage( IDCV_DES_SHIELD, 0 );
      }
      // Reached both when the subsystem word is null AND when the charge is not
      // exactly zero -- two different jumps into the same block.
      else if( !vehicleStateFlags.test( SS_PD_STATE_SHIELD_LOW )    // bit 0x100
               && shieldRecord.currentCharge() < SS_PD_SHIELD_LOW )
      {
         vehicleStateFlags |= SS_PD_STATE_SHIELD_LOW;
         if( (Int32) shieldRecord.shieldComponent != 0 )
            postTeamAdjustedChatMessage( IDCV_SHIELD_CRITICAL, 0 );
      }
   }

   //-------------------------------------------------------------------------------------
   // The queue walk.
   //
   // The vector pointer is computed ONCE and kept in a stack slot; the count is
   // re-read from it on every iteration and the array is re-read on every use.  That
   // matters: the arms call out to applyToAllComponents, setShape, deleteMountedItem and pullOff,
   // any of which may append to or resize the queue, and the original code re-reads rather than
   // caching.  The three re-reads inside the weapon arm are
   // reproduced as three re-reads for the same reason.
   //
   // The loop does not remove anything. a transcription that pops as it goes would run each
   // entry once instead of once per call.
   //-------------------------------------------------------------------------------------
   VectorPtr<Damage::Component *> *queue = &esDamageRecord.destroyedVec;
   for( Int32 i = 0; i < queue->size(); ++i )
   {
      // elem = queue->array[i]; the dispatch is on the element's key.
      //
      // A switch, as in the original: bcc32's lowering of three case runs (0..0x32, 0x38..0x3f,
      // 0x43), and the compares are UNSIGNED: a negative key takes no arm (the old `key < 0x33`
      // sent it to the part arm).  The bodies are in the original layout order: weapon, part, pilot.
      switch( (*queue)[ i ]->code )
      {
         case SSDamageKeyWeaponMount0: case SSDamageKeyWeaponMount0 + 1:
         case SSDamageKeyWeaponMount0 + 2: case SSDamageKeyWeaponMount0 + 3:
         case SSDamageKeyWeaponMount0 + 4: case SSDamageKeyWeaponMount0 + 5:
         case SSDamageKeyWeaponMount0 + 6: case SSDamageKeyWeaponMount7:
      {
         //-------------------------------------------------------------------------
         // The weapon arm, keys 0x38..0x3f.
         //
         // `key - 0x38` is a mount index, 0..7.  That is what settles the range: see the header.
         //
        // The delete is not server-GATED.  The branch lands
        // after the gated part but before deleteMountedItem -- so a client running this walk
         // still strips the mount and still raises mask bit 0x80.  A transcription that puts the
         // whole arm inside the server test loses the client's own copy of the strip.
         //-------------------------------------------------------------------------
         if( SS_PD_ON_SERVER( this ) )
         {
            if( !alreadyReset )
               weaponArray->updateAllMountTransforms(
                  &weaponAimAngles,
                  &publishedTransform, false );
            alreadyReset = 1;

            // Re-read.  The index is (key - 0x38) and `ev` rides along.
            shedMountDebris( (*queue)[ i ]->code - SS_PD_KEY_WEAPON_FIRST,
                                      ev );
         }

        // Re-read a third time.
         weaponArray->deleteMountedItem( (*queue)[ i ]->code - SS_PD_KEY_WEAPON_FIRST );
         setMaskBits( NetMaskMountState );
         break;
      }
         case SSDamageKeyHead: case SSDamageKeyPelvis: case SSDamageKeyLeftPod:
         case SSDamageKeyRightPod: case SSDamageKeyLeftThigh: case SSDamageKeyRightThigh:
         case SSDamageKeyLeftLeg: case SSDamageKeyRightLeg: case SSDamageKeyLeftCalf:
         case SSDamageKeyRightCalf: case SSDamageKeyLeftFoot: case SSDamageKeyRightFoot:
         case SSDamageKeyTopPod: case SSDamageKeyTankHead: case SSDamageKeyBody:
         case SSDamageKeyLeftTread: case SSDamageKeyLeftTreadB: case SSDamageKeyRightTread:
         case SSDamageKeyRightTreadB: case SSDamageKeyRearTread: case SSDamageKeyTread:
         case SSDamageKeyBumper: case SSDamageKeyCargoA: case SSDamageKeyCargoB:
         case SSDamageKeyTopPodA: case SSDamageKeyTopPodB: case SSDamageKeyLeftPodFront:
         case SSDamageKeyRightPodFront: case SSDamageKeyLeftPodRear: case SSDamageKeyRightPodRear:
         case SSDamageKeyLeftLegA: case SSDamageKeyLeftLegB: case SSDamageKeyLeftLegC:
         case SSDamageKeyRightLegA: case SSDamageKeyRightLegB: case SSDamageKeyRightLegC:
         case SSDamageKeyFlyerHead: case SSDamageKeyFlyerBody: case SSDamageKeyLeftWingA:
         case SSDamageKeyLeftWingB: case SSDamageKeyRightWingA: case SSDamageKeyRightWingB:
         case SSDamageKeyLeftFlyerPodA: case SSDamageKeyLeftFlyerPodB: case SSDamageKeyRightFlyerPodA:
         case SSDamageKeyRightFlyerPodB: case SSDamageKeyLeftFlyerFootA: case SSDamageKeyLeftFlyerFootB:
         case SSDamageKeyRightFlyerFootA: case SSDamageKeyRightFlyerFootB: case SSDamageKeyTail:
      {
         //-------------------------------------------------------------------------
         // The part arm, keys 0x00..0x32.
         //
         // The key is re-fetched through the vector before use, exactly as in the
         // weapon arm.
         //-------------------------------------------------------------------------
         Int32 partKey = (*queue)[ i ]->code;

         if( SS_PD_ON_SERVER( this ) )
            onRegionDestroyed( partKey, ev );

         // FOUR keys, compared in the original order 0x2a, 0x2c, 0x2b, 0x2d -- which
         // is NOT ascending and is preserved.  NOT server-gated: a ghost raises the bit too.
         if( partKey == SS_PD_PART_MASKED_A || partKey == SS_PD_PART_MASKED_C
             || partKey == SS_PD_PART_MASKED_B || partKey == SS_PD_PART_MASKED_D )
            setMaskBits( NetMaskRegionDrain );
         break;
      }
         case SS_PD_KEY_PILOT:                                  // 0x43
      {
         //-------------------------------------------------------------------------
         // The pilot arm, key 0x43.
         //
         // The arm is transcribed because the campaign reaches it and because it is 299 of these
         // 3,212 bytes, not because anything in a deathmatch runs it.
         //-------------------------------------------------------------------------
         if( SS_PD_ON_SERVER( this ) )
         {
            // SERVER: schedule the pilot event 2.5 s out and post it to SELF.
            SimMessageEvent::post( this,getManager()->getCurrentTime() + SS_PD_PILOT_DELAY, SS_PD_EVSUB_PILOT );
         }
         else if( isLocallyOwned() )
         {
            // CLIENT: fade the HUD (ActionCoordinator::beginFade: colour, mode,
            // duration, then startTime), then post the same event.
            findHudObject( getManager() )
               ->beginFade( ColorF( 0.3f, 0.0f, 0.01f ), 2, 2.5f );

            SimMessageEvent::post( this,getManager()->getCurrentTime() + SS_PD_PILOT_DELAY, SS_PD_EVSUB_PILOT );
         }
         break;
      }
      }
      // Default: no arm. Keys 0x33..0x37, 0x40, 0x41, 0x42 and everything from 0x44 up fall
      // straight out of the switch. That is the original dispatch, not an omission here.


   }

   //-------------------------------------------------------------------------------------
   // The two subsystem latches.  Server ONLY.
   //
   // Both are the same five steps: a byte latch that stops it firing twice, a component pointer
   // that is missing OR carrying a non-zero queued flag, the latch set, and a 0x401 sub-code 0x15 event
   // scheduled three seconds out and posted to self.  The first additionally creates a ghost
   // reference record when this is not itself a ghost.
   //
   // They are chained, not independent: the second block is tried when the
   // first does not fire, and skipped entirely when it does.  Two `if`s written as `if / else if`
   // would be wrong only if the first could fall through after posting, and it cannot: it
   // jumps unconditionally past the second.
   //
   // `p == 0 || p->[0x20] != 0` is "the component is missing or destroyed".
   //
   // Named for the offset and nothing more is claimed.
   //-------------------------------------------------------------------------------------
   // `if / else if` on two `&&` conditions, as compiled; the component test is the bool the compiler makes.
   if( SS_PD_ON_SERVER( this ) )
   {
      if( reactorState.destroyedAnnounced == 0
          && componentGone( &reactorState ) )
      {
         reactorState.destroyedAnnounced = 1;

         if( !vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) )
            createGhostRefRecord( SS_PD_EVSUB_SUBSYSTEM );

         SimMessageEvent::post( this,getManager()->getCurrentTime() + SS_PD_SUBSYSTEM_DELAY, SS_PD_EVSUB_SUBSYSTEM );
      }
      else if( subsystemRates.destroyedAnnounced == 0
               && componentGone( &subsystemRates ) )
      {
         subsystemRates.destroyedAnnounced = 1;

         SimMessageEvent::post( this,getManager()->getCurrentTime() + SS_PD_SUBSYSTEM_DELAY, SS_PD_EVSUB_SUBSYSTEM );
      }
   }

   // The eight weapon keys (0x38..0x3f, index key - 0x38), swept only once destroyed. This is the
   // second read of the destruction state; the guard above returned when it was set, so reaching here with it set
   // means the queue walk set it. A zero queued flag means the entry is not queued, so this restores
   // the shape state of the weapons that survived.
   if( destructionState != 0 )
   {
      Int32 code = SS_PD_KEY_WEAPON_FIRST;
      for( ; code <= SS_PD_KEY_WEAPON_LAST; ++code )
      {
        // The Damage object's own reverse index (which rebuilds and clears it when dirty), called as the
         // original walk calls it, not through a caller-local copy of the table.  No null check on the found entry
        // (it is dereferenced at once): isKeyMapped having answered true is the callee's guarantee.
         if( esDamageRecord.isKeyMapped( code )
             && esDamageRecord.findEntryByCode( code )->queued == 0 )
            shedMountDebris( code - SS_PD_KEY_WEAPON_FIRST, ev );
      }
   }

   //-------------------------------------------------------------------------------------
   // The second queue, Damage's second vector.
   //
   // The server test is inside the loop, recomputed on every iteration, and the count
   // is re-read from the vector on every iteration too.  Hoisting either is a behaviour change if
   // the callee can change the manager or the queue; written as in the original.
   //-------------------------------------------------------------------------------------
   {
      VectorPtr<Damage::Component *> &detachQueue = esDamageRecord.restoredVec;
      Int32       j           = 0;

      while( j < detachQueue.size() )
      {
         if( SS_PD_ON_SERVER( this ) )
            detachPartAndNotifyGhosts( detachQueue[ j ]->code );
         ++j;
      }
   }

   //-------------------------------------------------------------------------------------
   // THE "I WAS HIT" script and chatter.  Server, alive, with an event.
   //
   // Four gates in a row and every one of them is separate:
   //     the manager is manager 1
   //     the destruction state is still zero  -- the third read of the latch
   //     ev is not null
   //     ev->damageType is General(0) or Collision(1)
   //
   // The damageType test is == 0 || == 1, and
   // inc/simDamageEv.h's enum names those two General and Collision.  Fire, Concussion,
   // Electrical, Thermal and Internal all skip this block.
   //-------------------------------------------------------------------------------------
   if( SS_PD_ON_SERVER( this )
       && destructionState == 0
       && ev != 0
       && ( (ev)->damageType == 0 || (ev)->damageType == 1 ) )
   {
      char idText[ 8 ];

      // CDECL, right to left: the pushes are 0xa, then the buffer, then the id, so
      // the id is the first parameter.  The id is the event's origin, or this object's own when
      // the event carries none.
      itoa( (ev)->origin ? (ev)->origin : getId(), idText, 10 );

      // CDECL, five arguments, right to left.  argc is 3 and the two argv strings
      // are the object's own name and the id just formatted.
      // The first is a char* SLOT's address and the second a char BUFFER's.  Hence the two
      // different casts.
      callVehicleScript( this, 3,
                           &scriptOnAttacked,
                           idString,
                           idText );

      // No oftener than every 15 seconds.  The compare is strict, so exactly
      // 15.0f does NOT chatter.
      if( damageChatterTimer.getElapsed() > SS_PD_CHATTER_PERIOD )
      {
         // teamsHostile inlined; see the header.
         if( maskTeamsHostile( (UInt8) team, (ev)->team ) )
            maybePostRandomChatMessage( SS_PD_MSG_HIT_HOSTILE, 2, 0.1f, 0.0f, 0 );
         else if( (ev)->projectileId != -1 )                              // projectileId
            maybePostRandomChatMessage( SS_PD_MSG_HIT_UNKNOWN, 2, 0.1f, 0.0f, 0 );
      }
   }

   //-------------------------------------------------------------------------------------
   // The attacker record.  Ten gates, all AND, all separate.
   //
   //     the type word has the 0x208000 bits
   //     the manager is manager 1
   //     a ghost, on a server
   //     no tracked target
   //     the task-suppress order flag clear
   //     areAllPartsIntact()     FALSE
   //     ev != 0
   //     the two teams are hostile
   //     the attacker is not this object
   //     the attacker is not already recorded
   //
   // The 0x1c-byte record is a second two-vtable object, with a kind
   // in its second dword, the attacker id in its third and the rest cleared.  Its allocation has the same null path
   // Hazard as the 0x401 event: the null is kept and the three stores go through it.
   //-------------------------------------------------------------------------------------
   if( ( type.mask() & SS_PD_ATTACKER_TYPES )
       && SS_PD_ON_SERVER( this )
       && isLocallyOwned()
       && trackedTarget == 0
       && !orderFlags.test( SS_VEHICLE_ORDER_TASK_SUPPRESS )
       && !areAllPartsIntact()
       && ev != 0 )
   {
      if( maskTeamsHostile( (UInt8) team, ((SimDamageEvent *) ev)->team ) )
      {
         Int32 attacker = ((SimDamageEvent *) ev)->origin ? ((SimDamageEvent *) ev)->origin : getId();

         if( attacker != getId()
             && !idIsInSelection( attacker ) )
         {
            pdIssueAttackOrder( this, attacker );
         }
      }
   }

   //-------------------------------------------------------------------------------------
   // THE LAST-ATTACKER field.
   //
   // It is NOT server-gated and NOT inside any of the blocks above.
   //-------------------------------------------------------------------------------------
   if( ev != 0 && ((SimDamageEvent *) ev)->origin != 0 )
      lastAttackerId = ((SimDamageEvent *) ev)->origin;

   //-------------------------------------------------------------------------------------
   // The death block.
   //
   // The fourth read of the destruction state, and the one that matters.  Everything below runs only if the
   // this was destroyed during this call -- the entry guard proved it was alive on the way in.
   // This is where a Starsiege death is turned into a score, a script call, a HUD message and a
   // removal, and it is 537 of the 3,212 bytes.
   //
   // 0x273 and 0x28b are object ids handed to the manager's findObject virtual.  0x273
   // is the object postMissionStatusMessage is asked of -- ssScoring.h transcribes that routine
   // and calls its receiver the PlayerManager, which agrees.
   //-------------------------------------------------------------------------------------
   if( destructionState != 0
       && SS_PD_ON_SERVER( this ) )
   {
      yawVelocity = 0.0f;

      // 0x273 = 627 is the original PlayerManager's object id, and since
      // R4 also this tree's PlayerManagerId (FearDcl.h; it was 713, and the literal then answered
      // null integrator: H5 row 8, damageObjectRoute / r15pDamageRoute hosting).
      PlayerManager *playerManager = (PlayerManager *) ( getManager() )->findObject(
                                                   (SimObjectId) PlayerManagerId );

      if( playerManager != 0 )
      {
         // Who gets the kill.  The event's origin if there is one, otherwise the
         // victim's own current target -- which is ssScoring.h's resolveCurrentTargetId and the
         // divergence that file already records.
         Int32 killerId;
         if( ev != 0 && ((SimDamageEvent *) ev)->origin != 0 )
            killerId = ((SimDamageEvent *) ev)->origin;
         else
            killerId = resolveCurrentTargetId();

         // The scoring entry.  deaths++ on the victim, kills++ on the killer when
         // hostile; the frag and spawn limits live inside it.
         playerManager->postMissionStatusMessage( killerId, getId() );

         // Resolve the killer as an object and pick a display tag from its flags.
         // getType() by value at each test (each copies the BitSet32).
         // The killer is its own local: the original code spills it for the
         // chatter call (the chatter's receiver is THE killer, not the victim).
         SimObject *killer = getManager()->findObject( (SimObjectId) killerId );
         const char *displayName = 0;
         if( killer != 0 )
         {
            if( killer->getType() & SS_PD_VEHICLE_LIKE_TYPES )
            {
               Vehicle *killerVehicle = (Vehicle *) killer;
               killerVehicle->maybePostRandomChatMessage( SS_PD_MSG_KILLER, 2, 1.0f, 0.0f, 0 );
               displayName = killerVehicle->getDisplayName( -1 );
            }
            else if( killer->getType() & SS_PD_SHAPE_NAMED_TYPES )
               displayName = static_cast<StaticShape *>( killer )->getDisplayName( -1 );
         }

         // 0x800 is a type the message is NOT sent for.
         if( displayName != 0 && ownerClientId != ServerManagerId )
            postTextEvent( getManager(),
                               ownerClientId, displayName );

         // A second buffer, not the one the hit script used.
         char killerText[ 8 ];
         itoa( killerId, killerText, 10 );

         forEachSelectedObject();

         // The death script.  Same shape as the hit script, different function
         // pointer, different in the two places.
         // The script name is a char* SLOT's address, as at the hit script.
         callVehicleScript( this, 3,
                              &scriptOnDestroyed,
                              idString,
                              killerText );

         //-----------------------------------------------------------------------------
         // A 0x2c-BYTE event, a different class from the 0x24-byte 0x401 one.
         // Constructed as ChannelEvent, separate from the 0x401 record.
         //
         // The original event initializes its destination, reads manager time, then resets the
         // destination through SimManager::postCurrentEvent( id, event ) (address.set( id ), then
         // postEvent( event, true )).
         //-----------------------------------------------------------------------------
         ChannelEvent *dev = new ChannelEvent;

         // Again the null path is original: everything below runs whether or not dev is null.
         dev->eventKey = getId();
         dev->operation = SS_CHANNEL_EVENT_BLOCK_OPERATION;
         dev->flags.set( SimEvent::Guaranteed );
         dev->flags.set( SimEvent::Ordered );
         dev->address.set( ChatDispatcherId, ServerManagerId );
         dev->time = getManager()->getCurrentTime();
         getManager()->postCurrentEvent( ChatDispatcherId, dev );

         // The victim's own death line.  senderOverride is 1 here and 0 at every
         // other site in this function.
         maybePostRandomChatMessage( SS_PD_MSG_DIED, 1, 1.0f, 0.0f, 1 );

         // ssDamageState.cpp's target setter; clearing the target is what a dead this
         // does.
         setTrackedTarget( 0 );

         // Single player only.  This is gSaveGameLoaded
         // (esBasePlugin.cpp:634), the same byte maybePostRandomChatMessage bails on.
         if( gCampaignRoster.saveGameLoaded )
            gMissionStatistics.recordDestroyedObject(
               getManager(), killerId, this );
      }
   }

   //-------------------------------------------------------------------------------------
   // The 0x28b object and its HUD slot.
   //
   // NOT gated on anything: this runs on every call, dead or alive, server or client.
   //
   // The cast is __DynamicCast with five CDECL arguments, right to left, source type record
   // The same source record ssHercEvents.h and ssAreaDetach.h both record -- and
   // target, which is a third target for that source and is not resolved to a class
   // name here.  The vtable argument is the object's own first dword, or 0 when it is null.
   //-------------------------------------------------------------------------------------
   {
      SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>(
         getManager()->findObject( (SimObjectId) SS_PD_PREVIEW_MANAGER_ID ) );

      // A null check the original code actually has.  It tests the result, unlike the
      // casts in ssAreaDetach.cpp and ssDetachMisc.cpp.  Reproduced.
      if( hud != 0 )
         SimGui::refreshHudElementsInGroup( hud, SS_PD_HUD_GROUP_ID );
   }

   // The ammo multiplier and mask bit 0x100: recompute the loadout restriction level (2 or 1),
   // push it into the weapon array (the ammo-pack multiplier setter) and
   // tell the ghosts if it changed.
   if( weaponArray != 0 )
   {
      if( weaponArray->setAmmoMultiplier( getLoadoutRestrictionLevel() ) )
         setMaskBits( NetMaskPartDamage );
   }

   //-------------------------------------------------------------------------------------
   // The result.
   //
   // "The destroyed-entry queue is not empty", read from the SAME spilled pointer the walk used
   // and re-read after everything above.  unpackUpdate is the caller that tests it.
   //-------------------------------------------------------------------------------------
   return queue->size() != 0;
}

// announceSubsystemFailureOnClient. On a client, when the failure tick is due,
// posts the team-adjusted chat message IDCV_LOW_ENERGY (the voice id).
//@WRITTEN 0x00476358 Vehicle::announceSubsystemFailure
void Vehicle::announceSubsystemFailure()
{
   if( getManager()->isServer() )
      return;
   if( !reactorState.consumeFailureTickIfDue() )
      return;
   postTeamAdjustedChatMessage( IDCV_LOW_ENERGY, 0 );
}

//---------------------------------------------------------------------------------------------
// postTeamAdjustedChatMessage( vehicle, message tag, text ).  The tree's callers pass 0 for the text; the third
// parameter keeps its Int32 spelling so the existing forwarders -- ssPdPostTeamAdjustedChatMessage,
// ssTickPostTeamChat -- mangle to it.
//     destroyed latch set -> return
//     team record == 1 and the tag in the first range -> tag += 200
//     else == 2 and the tag in the second range        -> tag -= 200
//     SERVER: findObject( owner client ) (result unused); text defaults to "";
//             an owner client above 0x800 -> postChatMessage_i010( mgr, client, 0x6f158, text, tag )
//     CLIENT: a ChatEvent built on the stack and handed to the chat recipient list
//             (findObject( 0x287 ) -> updateChatRecipientList).
// The tree's ChatScheduler owns the original receiver and its registered id.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00476388 Vehicle::postTeamAdjustedChatMessage
void Vehicle::postTeamAdjustedChatMessage( Int32 tag, Int32 textArg )
{
   const char *text = (const char *) textArg;
   if( destructionState != 0 )
      return;

   // Stable build: a vehicle without a computer has no type row ("No computer" crash; memstar ExeFixes.cpp:1170,
   // NoComputerFix tests [vehicle+0xAFC] and leaves the function).
   if( !computerRecord.typeRow )
      return;

#line 7187
   if( computerRecord.typeRow->chatVoiceVariant == 1 && tag > IDCV_FIRST_HUMAN_CV && tag < IDCV_LAST_HUMAN_CV )
      tag += 0xc8;
   else if( computerRecord.typeRow->chatVoiceVariant == 2 && tag > IDCV_FIRST_CYBRID_CV && tag < IDCV_LAST_CYBRID_CV )
      tag -= 0xc8;

   if( getManager()->isServer() )
   {
      (void) getManager()->findObject( (SimObjectId) ownerClientId );
      const Int32 client = ownerClientId;
      if( !text )
         text = "";
      if( client > ServerManagerId )
         ssPostReferencedChatMessage( getManager(), client, IDCH_COMPUTER, text, tag );
      return;
   }

   // The original pool holds a second empty string here that no code refers to; an unused local keeps the pool in the original's order.
   const char *unusedEmpty = "";
   ChatEvent ev;
#if STARSIEGE_VERSION >= 1004
   // 1.004: the line is addressed from and to the manager, not the vehicle.
   ev.recipient = getManager()->getId();
   ev.senderId = getManager()->getId();
#else
   ev.recipient = ev.senderId = getId();
#endif
   ev.senderTeamMask = (UInt8) team;
   ev.channelId = IDCH_COMPUTER;
   if( text )
      strcpy( ev.text, text );
   else
      ev.text[ 0 ] = 0;
   ev.messageReference = tag;
   ChatScheduler *recipients = ChatScheduler::find( getManager() );
   if( recipients )
      recipients->scheduleChatEvent( &ev );
}

// Vehicle::shedMountDebris. __fastcall: the vehicle, the mount index and a
// SimDamageEvent or NULL. Spawns the debris for the item on one weapon mount and throws it; the
// walk's weapon arm and its eight-weapon sweep call it, and each deletes the mounted item right
// after. The Turret twin is Turret::shedMountDebris. It does not write the destruction state and
// calls nothing that does.
//@WRITTEN 0x004764b0 Vehicle::shedMountDebris
void Vehicle::shedMountDebris( Int32 mountIndex, SimDamageEvent *ev )
{
   // The inline mount accessor: bounded above only, as in the original, so a negative index
   // reads backwards from the array (the walk's weapon arm computes `key - 0x38` with no clamp).
   Weapon *item = weaponArray->getMountItem( mountIndex );

   // original HAZARD: this byte is read unconditionally, including on the item == 0
   // path.  Non-zero means the mount has already shed its item -- no debris, no impulse, no scoper.
   if( item->instanced != 0 )
      return;

   // manager->findObject( 7 ): held for the ground-light sample below.
   SimContainer *rootContainer = (SimContainer *) getManager()->findObject( SimRootContainerId );

   // A null-tested allocation whose failure path carries on with the null pointer.
   // 10.0f is the spawn timeout and 0 the ghost flag (Borland pushes stack arguments left to right).
   SimDebris *debris = new SimDebris( IDDEF_WEAPON_DEBRIS, -1, SSDP_DEBRIS_TIMEOUT, false );

   debris->setShape( item->typeDefinition->modelName, SSDP_DEBRIS_MASS, -1, -1.0f );

   // The mount's world transform, passed to setPosition by value.
   debris->setPosition( *item->getMountWorldTransform() );

   // The debris inherits the VEHICLE's linear velocity, not the mount's.
   debris->setLinearVelocity( lVelocity );

   // The ground light under the vehicle becomes the debris's lighting coefficient.
   float groundLightLevel;
   if( sampleGroundLightLevel( &groundLightLevel, &publishedTransform, esShapeInstance,
                                 rootContainer ) )
      debris->setLighting( groundLightLevel );

   Point3F at;
   Vector3F impulse;

   if( ev != 0 && ev->collisionInfo != 0 )
   {
      // A real hit: the point is where the blast touched, the impulse the event's
      // momentum vector.
      m_mul( ev->collisionInfo->surfaces[ 0 ].position,
             ev->collisionInfo->surfaces.tWorld, &at );

      // The transform is fetched again, as a second call.
      at -= item->getMountWorldTransform()->p;
      at *= SSDP_DEBRIS_POINT_SCALE;

      impulse = ev->mv;
      impulse *= SSDP_DEBRIS_MV_SCALE;
   }
   else
   {
      // No event: pushed away from the vehicle's own position, the SAME vector being
      // the point and the impulse.
      at = transform.p;
      at -= item->getMountWorldTransform()->p;
      impulse = at;
      impulse *= SSDP_DEBRIS_LIFT;
   }

   // BC 5.02 compiles this `<` so that a NaN lands in the first arm, as in the original.
   if( impulse.z < 0.0f )
      impulse.z = SSDP_DEBRIS_LIFT;
   else
      impulse.z = SSDP_DEBRIS_LIFT + impulse.z;

   debris->applyImpulse( at, impulse );

   // The spin is halved, not set.
   Vector3F spin = debris->aVelocity;
   spin *= SSDP_DEBRIS_SPIN_SCALE;
   debris->setAngulerVelocity( spin );

   // A second null-tested allocation whose failure path carries on; the null goes
   // straight to manager->addObject.
   OneShotScoper *scoper = new OneShotScoper( debris, item->getMountWorldTransform()->p );
   getManager()->addObject( scoper );
}

//@WRITTEN 0x00476810 Vehicle::colCollisionImpulse
void Vehicle::colCollisionImpulse( Vehicle *other, const Point3F &velocity )
{
   const bool hostile = teamsHostile( (UInt8) team, (UInt8) other->team );
   float scaleBack = 1.0f;
   float scaleOut  = 1.0f;
   float speed = m_dot( velocity, velocity );
   float otherSpeed = m_dot( other->lVelocity,
          other->lVelocity );


   VehicleCollisionEvent ev;
   ev.type   = SS_EV_AREA_EFFECT;
   ev.mode   = VehicleCollisionEvent::NotifyIfClosing;
   ev.strike = 1;
   ev.velDir = velocity;
   ev.velDir -= other->lVelocity;
   ev.relSpeed = ev.velDir.lenf();
   if( ev.relSpeed < 0.1f )
      ev.relSpeed = 0.1f;
   ev.velDir /= ev.relSpeed;
   ev.posDir = transform.p;
   ev.posDir -= other->transform.p;
   ev.distance = ev.posDir.lenf();
   ev.posDir *= 1.0f / ev.distance;
   ev.radiusDiff = esShapeInstance->getShape().fCenter.z      // the original read is the shape's fCenter.z
                 - other->esShapeInstance->getShape().fCenter.z;
   if( m_dot( ev.velDir, ev.posDir ) < 0.0f )
   {
      ev.mass     = coefficient.mass;
      ev.originId = getId();
      ev.scale    = scaleOut;
      const float myShield    = electroHull ? electroHull->curHits / electroHull->maxHits : 0.0f;
      const float otherShield = other->electroHull ? other->electroHull->curHits / other->electroHull->maxHits : 0.0f;
      if( ( mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
         ev.scale = ( ( 1.0f - myShield ) * 1.0f + 2.5f * myShield ) * ev.scale;
      if( ( other->mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
         ev.scale = ( ( 1.0f - otherShield ) * 1.0f + 0.5f * otherShield ) * ev.scale;
      if( !hostile )
      {
         ev.mode   = VehicleCollisionEvent::NotifyNever;
         ev.strike = 0;
      }
      other->triggerAreaEffect( &ev );

      if( gCampaignRoster.saveGameLoaded && isCampaignSquadMate
          && !( other->vehicleStateFlags.test( SS_VEHICLE_STATE_LOCALLY_OWNED ) ) )
      {
         Point3F push = transform.p;
         push -= other->transform.p;
         push.z = 0;
         const float len = push.len();
         if( len > 0.0f )
         {
            push /= len;
            push *= 10.0f;
            const float saved = coefficient.invMass;
            coefficient.invMass = 1.0f;
            applyImpulse( push );
            coefficient.invMass = saved;
         }
      }

      ev.mass = other->coefficient.mass;
      ev.velDir *= -1.0f;
      ev.posDir *= -1.0f;
      ev.radiusDiff = -1.0f * ev.radiusDiff;
      ev.originId = other->getId();
      ev.scale    = scaleBack;
      if( ( mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
         ev.scale = ( ( 1.0f - myShield ) * 1.0f + myShield * 0.5f ) * ev.scale;
      if( ( other->mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
         ev.scale = ( ( 1.0f - otherShield ) * 1.0f + otherShield * 2.5f ) * ev.scale;
      if( !hostile )
         ev.mode = VehicleCollisionEvent::NotifyAlways;
      triggerAreaEffect( &ev );
   }
}

//---------------------------------------------------------------------------------------------
// applyGroundImpactEffect.  Arguments: the vehicle, the other object, the world contact point and a "first
// contact" byte.
//   speed = |velocity| - 18.0f ; the other carries type bit 0x1000 -> it is the target, and a
//     target whose cached value is not above 10.0f gives the 18.0f back;
//   not first, or speed < 0.0f -> the impact virtual( 2 ) and return;
//   damage = mass * speed * 2.0f; spare = no target, or the target lacks flag 2;
//   a SimDamageEvent to the other's processEvent: origin the vehicle's id, mv = point - the vehicle's
//   position, damage
//     0.25f * damage (2.5f times that with the vehicle's 0x80 flag), type 1 (Collision), and a NEW
//     SimCollisionInfo (0x98 B) with object = this vehicle, image 0 -- deleted after the call;
//   damage *= 0.5f with the 0x80 flag; applyAreaEffect( v, point, the vehicle's id,
//     the shape's collision radius, damage );
//   the impact virtual( 2 ) unless (spare and a target that, after the event, has flag 2 set).
// The event type is the tree's SimDamageEventType, not the literal 0x433 (ssAreaDetach.h's rule).
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00476dc4 Vehicle::colGroundImpact
void Vehicle::colGroundImpact( SimObject *other, const float *worldPoint, bool first )
{
   Point3F vel = altVelocity.velocity;
   float speed = vel.lenf();
   speed -= 18.0f;
   SimShape *target = 0;
   if( other->getType().mask() & 0x1000 )
   {
      target = (SimShape *) other;
      if( !( target->getSustainableDamage() > 10.0f ) )
         speed = 18.0f + speed;
   }
   if( !first || speed < 0.0f )
   {
      respondToImpact( ImpactHardLanding );
      return;
   }
   float damage = coefficient.mass * speed * 2.0f;
   const bool spare = ( target == 0 || target->isNotDestroyed() );

   SimDamageEvent ev;
   ev.origin = getId();
   ev.mv = *(const Point3F *) worldPoint;
   ev.mv -= transform.p;
   ev.damageValue = 0.25f * damage;
   if( ( mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
      ev.damageValue = 2.5f * ev.damageValue;
   ev.damageType = SimDamageEvent::Collision;
   ev.collisionInfo = new SimCollisionInfo;
   ev.collisionInfo->object = this;
   ev.collisionInfo->image  = 0;
   other->processEvent( &ev );
   delete ev.collisionInfo;

   if( ( mountState.mountedTypeBytes[ 2 ] & ( SS_MOUNTED_TYPE_ELECTRO_HULL >> 16 ) ) )
      damage = 0.5f * damage;
   applyAreaEffect( worldPoint, getId(),
                      esShapeInstance->getShape().fRadius, damage );
   if( !spare || target == 0 || target->isNotDestroyed() )
      respondToImpact( ImpactHardLanding );
}

// Vehicle::respondToImpact (the Flyer, Herc and Tank overrides end by calling it): tell every connection that ghosts this vehicle something, with a code.  Each ghost manager
// in the set at GhostManagerSetId that holds a ghost index for it gets a guaranteed, ordered, to-ghost SimMessageEvent carrying the code,
// addressed to that ghost index on the connection's client id.  The allocation's null result is not checked (the original code
// guards only the constructor).
//@WRITTEN 0x00477020 Vehicle::respondToImpact
void Vehicle::respondToImpact( Int32 code )
{
   SimSet *set = (SimSet *) manager->findObject( GhostManagerSetId );
   for( Int32 i = 0; i < set->size(); i++ )                                 // the bound re-read every pass
   {
      Net::GhostManager *gm = (Net::GhostManager *) (*set)[ i ];
      Int32 ghostIndex = gm->getGhostIndex( this );
      if( ghostIndex == -1 )
         continue;
      SimMessageEvent *ev = new SimMessageEvent;
      ev->flags |= ( SimEvent::Guaranteed | SimEvent::Ordered | SimEvent::ToGhost );
      ev->message = code;
      ev->address.set( ghostIndex, gm->getOwner()->getId() );
      manager->postCurrentEvent( ev );
   }
}

//---------------------------------------------------------------------------------------------
// B4, triggerAreaEffect.  658 bytes, whole.
//
// TRAP -- TWO stack-relative reads are taken after a push has moved the stack pointer.
//
//               the second address is the SAME as the first.  m_asm_dot3 is
//               called with the velocity twice; it is |v|^2, not a dot of two different vectors.
//
//               the second read is the original's second local.  Reading it as
//               the third word hands applyAreaEffect the wrong local.
//
//               point the two preceding blocks built.
//
// Argument order to applyAreaEffect.  Two register arguments (the vehicle, the point), one more in the third register
// (the event's key), and two stack dwords.  Borland __fastcall pushes stack arguments LEFT TO
// Right, so the first push is the leftmost stack parameter: 1.25f times the event's radius is the fourth
// parameter and the strength term is the fifth.  Written out here so the order can be re-derived
// without re-reading the site.
//---------------------------------------------------------------------------------------------
// A point transformed into world space, returned by value.  The original call passes &fCenter and &transform (the
// reference parameters of an inline calling m_mul) and copies the result twice (out -> return temporary -> base); no header of
// this tree has such a by-value form, so it is declared here, next to its only user.
static inline Point3F transformPoint( const Point3F &p, const TMat3F &mat )
{
   Point3F out;
   m_mul( p, mat, &out );
   return out;
}

//@WRITTEN 0x00477108 Vehicle::triggerAreaEffect
bool Vehicle::triggerAreaEffect( const VehicleCollisionEvent *ev )
{
   // The gate, and it returns TRUE.
   if( destructionState != 0 )
      return true;

   // Which velocity.
   Point3F vel;
   if( altVelocity.active )
      vel = altVelocity.velocity;
   else
      vel = lVelocity;

   // Three-way on the event's mode, unsigned: 0 tests the geometry, 1 always notifies,
   // 2 and everything else skip.
   switch( ev->mode )
   {
      case VehicleCollisionEvent::NotifyIfClosing:
         // Both arguments of the first call are the same address -- see the TRAP note above.
         if( !( m_asm_dot3( &vel, &vel ) < 0.1f )
             && !( m_dot( ev->velDir, vel ) < 0.0f ) )
            break;
         // fall through to the notify arm

      case 1:
         respondToImpact( ImpactVehicle );
         break;

      case 2:
         break;
   }

   // The impulse.
   Point3F imp = ev->velDir;

   float share = ( ev->relSpeed * 2.0f * ev->mass ) / ( ev->mass + coefficient.mass );
   imp *= 1.2f * share;

   // The SAME byte that chose the velocity adds the alternate velocity back in.
   if( altVelocity.active )
      imp += altVelocity.velocity;

   applyImpulse( imp );
   setImpactDirection( &imp );                            // virtual

   // The second half is entirely gated on one byte of the event.
   if( ev->strike )
   {
      float strength = ( ev->relSpeed - 2.0f ) * ev->mass * 2.0f;
      strength *= ev->scale;
      if( strength > 0.0f )
      {
         // m_Point3F_TMat3F_mul( node, transform, out ).
         Point3F point, base;
         base = transformPoint( esShapeInstance->getShape().fCenter, transform );
         base.z += ev->radiusDiff;
         point = ev->posDir;
         point *= ev->distance;
         point += base;

         float radius = 1.25f * ev->distance;
         applyAreaEffect( &point.x, ev->originId, radius, strength );
      }
   }

   return true;
}

//=============================================================================================
//  2.  applyAreaEffect
//
//  triggerAreaEffect's (ssHercEvents.cpp B4) tail call.  It is a SELF-DAMAGE sphere: it asks the
//  vehicle for its own collision volumes, tests each against a sphere at `point`, and posts a
//  damage event AT itself for every volume the sphere overlaps.  `vehicle` is held in a register at entry and is
//  never reloaded, so it is both the querier and the receiver -- read, not assumed.
//
//  Returns nothing.  `ret 8` with AL never written; the tail leaves ~SimCollisionImage's result
//  Returns nothing; the existing declaration in ssHercEvents.cpp already has it void.
//=============================================================================================
// The scratch is the shape image (shapeImage typed SimCollisionTS3Image *), read through shapeImage
// three times with no local; the loop counter is declared outside the `for`.
//@WRITTEN 0x004773b0 Vehicle::applyAreaEffect
void Vehicle::applyAreaEffect( const float *point, Int32 id, float scaledRadius, float strength )
{
   // The origin object, by id, through this vehicle's manager.
   SimObject *ownerObj = getManager()->findObject( id );

   // inc/simDamageEv.h's constructor, inlined.
   SimDamageEvent ev;

   // origin, then mv = thisVehicle.position - point.
   ev.origin = (SimObjectId) id;
   ev.mv = transform.p;
   ev.mv -= *(const Point3F *) point;

   // The fifth parameter is the damage (divided below by the
   // first volume's surface count); the fourth is the sphere's radius.
   ev.damageValue = strength;
   ev.damageType  = SS_AREA_EFFECT_DAMAGE_TYPE;

   // operator new( 0x98 ), the constructor only when the block
   // came back, then the fields are stored through the pointer either way (the original hazard).
   ev.collisionInfo = new SimCollisionInfo;
   ev.collisionInfo->object = ownerObj;     // the blast's owner
   ev.collisionInfo->image  = 0;

   // The owner's team, when it is a vehicle.
   Vehicle *teamHolder = dynamic_cast<Vehicle *>( ownerObj );
   if( teamHolder != 0 )
      ev.team = teamHolder->team;

   // The sphere is a stack object here.
   SimCollisionSphereImage sphere;
   sphere.center = *(const Point3F *) point;
   sphere.radius   = scaledRadius;
   sphere.transform.identity();

   // The query context is saved here and restored at the end: the 0x407 query arm of
   // Vehicle::processQuery overwrites it.
   Int32 saved55C = collisionImage.queryContext;

   // The collision-image query, detail set Normal then High.
   SimCollisionImageQuery q;
   q.detail = SimCollisionImageQuery::High;
   processQuery( &q );

   // The first volume is swapped for the scratch image: its
   // transform is copied across, the scratch's flag cleared, and the slot repointed.
   collisionImage.shapeImage->transform = q.image[ 0 ]->transform;
   collisionImage.shapeImage->collisionLevel = SimCollisionTS3Image::CollideBBox;
   q.image[ 0 ] = collisionImage.shapeImage;
   Int32 i;

   // THE LOOP.
   for( i = 0; i < q.count; i++ )
      {
      // The sphere is the first argument and the volume the second.
      if( SimCollisionImage::test( &sphere, q.image[ i ], &ev.collisionInfo->surfaces ) )
         {
         // The loop counter is the imageIndex the applier resolves to a damage region.
         ev.collisionInfo->imageIndex = i;

         if( i == 0 && ev.collisionInfo->surfaces.size() != 0 )
            ev.damageValue /= ev.collisionInfo->surfaces.size();
         if( i != 0 && ev.collisionInfo->surfaces.size() != 0 )
            ev.collisionInfo->surfaces.setSize( 1 );

         // Re-read a third time, after the truncation may have changed it.
         if( ev.collisionInfo->surfaces.size() != 0 )
            applyAreaDamageAndImpulse( &ev );
         }

      // Cleared whether or not the test hit, at the bottom of every iteration.
      ev.collisionInfo->surfaces.clear();
      }

   // Put everything back.
   collisionImage.shapeImage->collisionLevel = SimCollisionTS3Image::CollideFaces;
   collisionImage.queryContext = saved55C;

   // The surface vector's destructor and the free, then ~SimCollisionImage
   // on the sphere (the local's destructor).
   delete ev.collisionInfo;
}

//---------------------------------------------------------------------------------------------
// GetTerrainHeightEnsuringTerrain( vehicle, const float *pos, float *zOut ).
//
// THE "ENSURING" is a synchronous message to the vehicle itself.  When the terrain object is null the original
// code builds a 0x401 event on the stack (two vtable stores and the message set to 6) and hands it to the vehicle's
// processEvent (not a post).  0x401 is SimMessageEventType (inc/simEvDcl.h:93, SimTypeRange + 1,
// a shared id below the per-game range) and the message field is SimMessageEvent::message; the base fields
// are SimEvent's constructor defaults.  Message 6 is what makes the vehicle resolve and cache its
// terrain -- the original code re-reads the terrain pointer straight after and does not test the return.
// esDropPointGroup.cpp:516 reads the same routine the same way ("posts a SimMessageEvent to the
// vehicle to force its cached terrain into existence").
//
// Then getSurfaceInfo( terrain, {x,y} ) (ssLtGetSurfaceInfo) and, on true, *zOut =
// surface.position.z.  z is written ONLY
// on the true arm; the false arm leaves the caller's float alone.  The (x,y) goes to two slots and
// then into the temporary: Point2F's constructor's by-value parameters.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047769c Vehicle::getTerrainHeight
bool Vehicle::getTerrainHeight( const float *pos, float *zOut )
{
   if( terrainObject == 0 )
   {
      SimMessageEvent ev;
      ev.message = 6;
      processEvent( &ev );
   }

   CollisionSurface surface;
   if( terrainObject && terrainObject->getSurfaceInfo( Point2F( pos[0], pos[1] ), &surface ) )
   {
      *zOut = surface.position.z;
      return true;
   }
   return false;
}

// The terrain normal under a point. With no cached SimTerrain it
// posts a SimMessageEvent( 0x401, message 6 ) to the vehicle's own processEvent, which fills the
// cache; otherwise getSurfaceInfo( Point2F( pos.x, pos.y ), &surface ): on a hit out =
// surface.normal and true, else false.
//@WRITTEN 0x0047774c Vehicle::terrainNormalAt
bool Vehicle::terrainNormalAt( const Point3F *pos, Point3F *outNormal )
{
   SimTerrain *cached = terrainObject;
   if( cached == 0 )
   {
      SimMessageEvent ev;
      ev.message = 6;
      processEvent( &ev );
   }
   if( terrainObject )
   {
      CollisionSurface surface;
      if( terrainObject->getSurfaceInfo( Point2F( pos->x, pos->y ), &surface ) )
      {
         *outNormal = surface.normal;
         return true;
      }
   }
   return false;
}


// Vehicle::packVehicleState and Vehicle::unpackVehicleState: 1.004 has them in the vehicle net module.
#if STARSIEGE_VERSION < 1004
#include "ssVehicleState.inl"
#endif


enum ClientMessageKind
{
   ClientMsgAction = 0,
   ClientMsgDemoState = 1,
   ClientMsgTarget = 2,
   ClientMsgFireRequest = 3,
   ClientMsgWeaponGroups = 4,
   ClientMsgSelectedSlot = 5,
   ClientMsgDisplayTags = 6
};

// The server's reader of one client-to-server message: a kind byte, then
//   0 an action event (value, action) the vehicle processes, 1 the class's own demo record, 2 a target as a ghost id
//   (0 clears it), 3 the fire-request mask byte, 4 the weapon groups, 5 the selected slot of the current group, 6 the display tags.
// Vehicle::packWeaponGroups / Vehicle::sendWeaponGroupSelection / Vehicle::recordTargetChange write the halves of 2, 4 and 5.
//@WRITTEN 0x00478c5c Vehicle::unpackClientMessage
bool Vehicle::unpackClientMessage( StreamIO *stream )
{
   UInt8 kind;
   stream->read( 1, &kind );
   switch( kind )
   {
      case ClientMsgAction:
      {
         SimActionEvent event;
         stream->read( 4, &event.fValue );
         stream->read( 4, &event.action );
         processEvent( &event );
         break;
      }
      case ClientMsgDemoState:
         readDemoState( stream );
         break;
      case ClientMsgTarget:
      {
         Int32 id;
         stream->read( 4, &id );
         if( id == 0 )
            setTrackedTarget( 0 );
         else
         {
            Net::GhostManager *gm = (Net::GhostManager *) getManager()->findObject( GhostManagerId );
            setTrackedTarget( (SimObject *) gm->resolveGhost( id ) );
         }
         break;
      }
      case ClientMsgFireRequest:
      {
         UInt8 *mask = &weaponArray->fireRequestMask;
         stream->read( 1, mask );
         break;
      }
      case ClientMsgWeaponGroups:
         unpackWeaponGroupsFromStream( stream );
         break;
      case ClientMsgSelectedSlot:
      {
         UInt8 selected;
         stream->read( 1, &selected );
         weaponArray->getWeaponGroup( weaponArray->currentGroup )->setSelected( selected );
         break;
      }
      case ClientMsgDisplayTags:
         refreshTargetDisplayTags();
         break;
   }
   return true;
}

// recordCommandPacket.  stream = recordPacketEvent( the owner stream, v ) ; if stream:
// write(1, 0), write(4, the event's fValue), write(4, its action) -- the sub-tag 0 record ssRecordArms.cpp's
// reader consumes, same order.
//@WRITTEN 0x00478db0 Vehicle::recordCommandPacket
void Vehicle::recordCommandPacket( const SimActionEvent *ev )
{
   StreamIO *stream = ownerPsc->recordPacketEvent( this );
   if( !stream )
      return;
   UInt8 sub = 0;
   stream->write( 1, &sub );
   float sampleValue = ev->fValue;
   stream->write( 4, &sampleValue );
   Int32 actionId = ev->action;
   stream->write( 4, &actionId );
}

// sendWeaponGroupSelection.  Two demo records through recordPacketEvent
// (the owner stream, v): sub-tag 3 + the fire mask byte, then -- on a second stream that is NOT
// null-tested -- sub-tag 5 + the current group's repaired selection, as one byte each
// (four bytes in all).  ssRecordArms.cpp's reader takes sub-tags 3 and 5.
//@WRITTEN 0x00478e14 Vehicle::sendWeaponGroupSelection
void Vehicle::sendWeaponGroupSelection()
{
   StreamIO *s = ownerPsc->recordPacketEvent( this );
   if( s == 0 )
      return;
   UInt8 fireMaskSubTag = 3;
   s->write( 1, &fireMaskSubTag );
   UInt8 mask = weaponArray->fireRequestMask;
   s->write( 1, &mask );
   StreamIO *s2 = ownerPsc->recordPacketEvent( this );
   Int32 selected = weaponArray->getWeaponGroup(
      weaponArray->currentGroup )->getSelected();
   UInt8 groupSubTag = 5;
   s2->write( 1, &groupSubTag );
   UInt8 sel = (UInt8) selected;
   s2->write( 1, &sel );
}

// recordTargetChangePacket.  The sub-tag 2 record: write(1, 2) then the target's
// ghost index as four bytes, or four zero bytes with no target.  The reader is
// ssRecordArms.cpp's sub-tag 2 arm ("DWORD ghostIndex; 0 -> target NULL").
//@ 0x00478ebc
void Vehicle::recordTargetChange()
{
   StreamIO *stream = ownerPsc->recordPacketEvent( this );
   if( !stream )
      return;
   UInt8 sub = 2;
   stream->write( 1, &sub );
   if( trackedTarget )
   {
      Int32 ghost = ( (SimNetObject *) trackedTarget )->getNetIndex();
      stream->write( 4, &ghost );
   }
   else
   {
      Int32 zero = 0;
      stream->write( 4, &zero );
   }
}

// A1.
//
// It puts no bits on the ghost wire, and that is the first thing to say about it because the batch
// exists to get the wire right.  Its destination is the DEMO RECORDER:
//
//
// and recordPacketEvent (66 bytes, read in full) is `classifyRecordingConnection` ->
// bail if 0 -> `getRecorderStream` -> write ONE byte, the classification, through the
// stream's virtual write -> return the stream.  Every write below goes through that same virtual
// with a length of 1, so this is a BYTE stream into a recorded packet and not a BitStream write.
//
// packUpdate's call site confirms it costs the record nothing:
//
//
// -- BOTH paths reach the same join, so the gate is object state and no reader ever sees it.
//
// The byte layout: 4, then 3, then per group ( k, then up to k index bytes ).
//
// The group count is the literal 3, not a field, and it
// is also the outer loop's bound.  ssWeaponArray.h records that there are FOUR group records and
// that only three are searched; this writer agrees with the three.
//
// The loop is wrong in the original code and must be reproduced.  It counts the occupied slots (k),
// then iterates index 0..k-1 and emits an index only when THAT index is occupied:
//
//     Write (byte)k
//     getWeaponGroupSlot( group, index )
//     Write (byte)index
//
// So a group whose members are not a prefix under-writes: two members at indices 0 and 5 write a
// count of 2 and one index byte.  A tidied transcription that walked group->count instead produces
// a different byte count and desynchronises the reader.  The bug is the content.
//@WRITTEN 0x00478f2c Vehicle::packWeaponGroups
void Vehicle::packWeaponGroups()
{
   StreamIO *const s = ownerPsc->recordPacketEvent( this );
   if( !s )
      return;

   UInt8 tag = 4;
   s->write( 1, &tag );

   Int32 groups = 3;                             // a literal, also the outer bound
   UInt8 groupByte = (UInt8) groups;
   s->write( 1, &groupByte );

   for( Int32 g = 0; g < groups; g++ )
   {
      SSWeaponGroupSlots *group = weaponArray->getWeaponGroup( g );
      const Int32    k     = group->countOccupiedSlots();

      UInt8 countByte = (UInt8) k;
      s->write( 1, &countByte );

      // The bug, reproduced: `i < k`, where a correct writer would say `i < group->count`.
      for( Int32 i = 0; i < k; i++ )
      {
         if( !group->getSlot( i ) )
            continue;                            // no byte for a non-member
         UInt8 idx = (UInt8) i;
         s->write( 1, &idx );
      }
   }
}

// The receiving half of Vehicle::packWeaponGroups: a group count, then per group
// the table cleared, a member count and that many slot indices (demoRecorderStream.cpp's reader of the demo stream's tag 4).
//@WRITTEN 0x00479020 Vehicle::unpackWeaponGroupsFromStream
void Vehicle::unpackWeaponGroupsFromStream( StreamIO *stream )
{
   UInt8 count;
   stream->read( 1, &count );
   for( Int32 g = 0; g < count; g++ )
   {
      SSWeaponGroupSlots *group = weaponArray->getWeaponGroup( g );
      group->clearTable();
      UInt8 members;
      stream->read( 1, &members );
      for( Int32 i = 0; i < members; i++ )
      {
         UInt8 slot;
         stream->read( 1, &slot );
         group->setSlot( slot, true );
      }
   }
}

// notifyPlayerRemoved. Called by onPlayerRemove for a dropping client's vehicle
// and by processEvent's 0x44c arm for a respawn teardown. A vehicle already
// destroyed (a non-zero destruction state) was scored by the death walk and is skipped; a live one is marked
// destroyed with value 2 and scored as a death through postMissionStatusMessage, then the death
// script runs and the tracked target is cleared (in a saved campaign the destroyed object is
// recorded too). Same tail as the death walk's.
//@WRITTEN 0x004790b8 Vehicle::notifyPlayerRemoved
void Vehicle::notifyPlayerRemoved()
{
   if( destructionState != 0 )
      return;

   markDestroyed( Removed );

   PlayerManager *pm = (PlayerManager *) ( getManager() )->findObject(
                                                (SimObjectId) PlayerManagerId );
   Int32 target = resolveCurrentTargetId();
   pm->postMissionStatusMessage( target, getId() );

   char text[ 8 ];                                                    // the original frame is 8 bytes (_itoa of an id)
   itoa( target, text, 10 );
   forEachSelectedObject();
   callVehicleScript( this, 3,
                        &scriptOnDestroyed,
                        idString,
                        text );
   setTrackedTarget( 0 );

   if( gCampaignRoster.saveGameLoaded )
      gMissionStatistics.recordDestroyedObject(getManager(), target, this);
}

//---------------------------------------------------------------------------------------------
// The three loadout walks (getVehicleDefinition and two others).
// Each finds the definition of the vehicle's definition id (findVehicleDefinition; none ->
// 0.0f from the pool, or 0), then walks the definition's mount count over the UInt16
// codes, looking each non-zero code up in the component registry.
// The first two return a float SUM in st(0), the third a MAX.
//---------------------------------------------------------------------------------------------
// Sum of the entry's third value, multiplied by the definition's mass limit when the entry's byte is set.
// The codes are indexed off the vehicle (the original's strength-reduced index), each read once into a local.
//@WRITTEN 0x00479158 Vehicle::loadoutScaledSum
float Vehicle::loadoutScaledSum()
{
   VehicleDefinition *def = ssVehicleDefRecord( definitionId );
   if( !def )
      return 0.0f;
   float sum = 0.0f;
   for( Int32 i = 0; i < def->mountPointDefinitions.size(); i++ )
   {
      const UInt16 code = mountState.mountCodes[ i ];
      if( code )
      {
         SSComponent *e = findRegistryEntryByKey( code );
         if( e )
            sum += e->scaleFlag ? e->scaledSum * def->maxMass
                                : e->scaledSum;
      }
   }
   return sum;
}

// Sum of the entry's value; a code with no registry entry adds the pooled 0.0f.
//@WRITTEN 0x004791d0 Vehicle::loadoutFlatSum
float Vehicle::loadoutFlatSum()
{
   VehicleDefinition *def = ssVehicleDefRecord( definitionId );
   if( !def )
      return 0.0f;
   float sum = 0.0f;
   for( Int32 i = 0; i < def->mountPointDefinitions.size(); i++ )
   {
      const UInt16 code = mountState.mountCodes[ i ];
      if( code )
      {
         SSComponent *e = findRegistryEntryByKey( code );
         sum += e ? e->flatSum : 0.0f;
      }
   }
   return sum;
}

// The largest entry value (a code with no entry counts 0); 0 with no definition.
// The store happens on equal too, and re-tests the entry.
//@WRITTEN 0x00479244 Vehicle::loadoutMaxAgg
Int32 Vehicle::loadoutMaxAgg()
{
   VehicleDefinition *def = ssVehicleDefRecord( definitionId );
   if( !def )
      return 0;
   Int32 best = 0;
   for( Int32 i = 0; i < def->mountPointDefinitions.size(); i++ )
   {
      const UInt16 code = mountState.mountCodes[ i ];
      if( code )
      {
         SSComponent *e = findRegistryEntryByKey( code );
         // A max() MACRO's expansion: the operand is evaluated again for the store.
         best = ( best > ( e ? e->maxAgg : 0 ) ) ? best
                                                 : ( e ? e->maxAgg : 0 );
      }
   }
   return best;
}

//@WRITTEN 0x004792b0 Vehicle::resizeNodeArrayForShape
void Vehicle::resizeNodeArrayForShape()
{
   Int32 i;                                                                         // one counter for both loops
   mountState.mountPointSlots.setSize( vehicleDefinition->mountPointDefinitions.size() );
   for( i = 0; i < mountState.mountPointSlots.size(); i++ )                                    // count re-read every trip
   {
      mountState.mountPointSlots[ i ].desc = &vehicleDefinition->mountPointDefinitions[ i ];   // definition and slot array re-read each trip, shl 4
      mountState.mountPointSlots[ i ].code = 0;
   }
   for( i = 0; i < mountState.mountPointSlots.size(); i++ )
      setLoadoutSlotItem( i, mountState.mountCodes[ i ] );
}

//@WRITTEN 0x00479334 Vehicle::applyLoadoutSlotByCode
void Vehicle::applyLoadoutSlotByCode( UInt32 typeBit, Int32 code, Damage::Component *entry )
{
   switch( typeBit )
   {
      case CompTypeReactor:     reactorState.bindReactorEntry( code, entry );                                    break;
      case CompTypeBattery:   reactorState.bindBatteryBlock( code );                                       break;
      case CompTypeSensor:    sensorRecord.bindSensor( code, entry );                                         break;
      case CompTypeShield:      shieldRecord.bindShield( code, entry );                                         break;
      case CompTypeEngine:      subsystemRates.bindEngineEntry( code, entry );                                          break;
      case CompTypeCloak:     cloakRecord.bindCloak( code, entry );                                                 break;
      case CompTypeEcm:     ecmRecord.bindEcm( code, entry );                                                  break;
      case CompTypeThermal:    thermalRecord.bindThermal( code, entry );                                              break;
      case CompTypeArmor:      armorRecord.bindArmor( code );                                                  break;
      case CompTypeTurboBoost:
      case CompTypeTurboBoostAlt:  turbineBoostRecord.bindBooster( code, entry, &reactorState );                 break;
      case CompTypeNanoRepair:   nanoRepairRecord.bindRepair( code, entry, &reactorState );                    break;
      case CompTypeShieldModulator:   shieldRecord.bindModulator( code, entry );                                      break;
      case CompTypeShieldAmplifier:  shieldRecord.bindAmplifier( code, entry );                                      break;
      case CompTypeShieldCapacitor: shieldCapacitorRecord.bindCapacitor( code, entry, &reactorState );            break;
      case CompTypeCapacitor:   capacitorRecord.bindCapacitor( code, entry, &reactorState );                  break;
      case CompTypeComputer:     computerRecord.bindComputer( code, entry );                                     break;
      case CompTypeElectroHull: electroHull = entry;                                                            break;
      case CompTypeLaserTargeting:    laserTargeting = entry;                                                         break;
      case CompTypeAmmoPack: ammoPack = entry;                                                              break;
      case CompTypeFieldStabilizer:  fieldStabilizer = entry;                                                        break;
      case CompTypeLifeSupport: lifeSupport = entry;                                                            break;
      case 0x400000:                                                                                    break;
   }
   getVehicleDefinition();
}

//@WRITTEN 0x00479618 Vehicle::getLoadoutRestrictionLevel
Int32 Vehicle::getLoadoutRestrictionLevel()
{
   if( ( mountState.mountedTypeBytes[ 3 ] & 1 ) && ammoPack && !ammoPack->queued )
      return 2;
   return 1;
}

//@WRITTEN 0x00479644 Vehicle::rebuildLoadoutTypeMask
void Vehicle::rebuildLoadoutTypeMask()
{
   mountState.mountedTypeMask = 0;
   for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
      if( mountState.mountPointSlots[ i ].code )
         mountState.mountedTypeMask |= findRegistryEntryByKey( mountState.mountPointSlots[ i ].code )->typeBit;
   if( weaponArray && weaponArray->setAmmoMultiplier( getLoadoutRestrictionLevel() ) )
      setMaskBits( NetMaskPartDamage );
}

//@WRITTEN 0x004796b4 Vehicle::clearLoadoutSlot
void Vehicle::clearLoadoutSlot( Int32 slot )
{
   if( mountState.mountPointSlots[ slot ].code )
   {
      SSComponent *item = findRegistryEntryByKey( mountState.mountPointSlots[ slot ].code );
      applyLoadoutSlotByCode( item->typeBit, 0, 0 );
      esDamageRecord.removeEntryByCode( slot + 0x46 );
      mountState.mountPointSlots[ slot ].code = 0;
      mountState.mountCodes[ slot ] = 0;
      rebuildLoadoutTypeMask();
      getVehicleDefinition();
   }
}

//@WRITTEN 0x00479718 Vehicle::setLoadoutSlotItem
bool Vehicle::setLoadoutSlotItem( Int32 slot, Int32 code )
{
   if( slot >= mountState.mountPointSlots.size() )
      return false;
   if( code == 0 )
   {
      clearLoadoutSlot( slot );
      return true;
   }
   SSComponent *item = findRegistryEntryByKey( code );
   if( !item )
      return false;
   if( ( item->typeBit & mountState.mountPointSlots[ slot ].desc->allowedComponentTypes )
       && item->sizeCode <= mountState.mountPointSlots[ slot ].desc->sizeClass )
   {
      clearLoadoutSlot( slot );
      mountState.mountPointSlots[ slot ].code = code;
      mountState.mountCodes[ slot ] = (UInt16) code;
      rebuildLoadoutTypeMask();
      Damage::Component *entry = 0;
      if( isLocallyOwned() || SimGame::get()->getManager( SimGame::SERVER ) == getManager() )
         entry = (Damage::Component *) esDamageRecord.createShapeRuntimeNode( slot + 0x46, 0x45, item->secondLabelTag, item->hitPoints,
                                                                   mountState.mountPointSlots[ slot ].desc->nameCode, describeLoadoutItemTag( item->typeBit ) );
      applyLoadoutSlotByCode( item->typeBit, code, entry );
      if( weaponArray && weaponArray->setAmmoMultiplier( getLoadoutRestrictionLevel() ) )
         setMaskBits( NetMaskPartDamage );
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// clearInvalidLoadoutSlots.  For the twelve slots, the damage entry of code
// slot + 0x46 in the entry table (findEntryByCode): present, quantity byte
// non-zero and none of the flag bits 0x34 in its first byte -> clearLoadoutSlot( v, slot ).
// Called from pruneDeadSquadPlayers.
//---------------------------------------------------------------------------------------------
// clearLoadoutSlot is Vehicle::clearLoadoutSlot (ssVehicleClass.cpp), the original body.
//@WRITTEN 0x0047985c Vehicle::clearInvalidLoadoutSlots
void Vehicle::clearInvalidLoadoutSlots()
{
   for( Int32 i = 0; i < 12; i++ )
   {
      Damage::Component *e = esDamageRecord.findEntryByCode( i + 0x46 );
      if( e && e->queued && !( e->key & 0x34 ) )
         clearLoadoutSlot( i );
   }
}

// receiver uses its native name field. Member form is inferred from
// the receiver ABI. The 256-byte buffer and unbounded copies match the original routine.
//@WRITTEN 0x00479894 Vehicle::lookupVehicleScript
void Vehicle::lookupVehicleScript( const char *fn, const char *name, char **result )
{
   *result = NULL;
   char function[ 256 ];
   if( name )
   {
      strcpy( function, name );
      strcat( function, "::" );
      strcat( function, fn );
      if( Console->isFunction( function ) )
         *result = strnew( function );
   }
   if( !*result && objName )
   {
      strcpy( function, objName );
      strcat( function, "::" );
      strcat( function, fn );
      if( Console->isFunction( function ) )
         *result = strnew( function );
   }
   if( !*result )
   {
      if( Console->isFunction( fn ) )
         *result = strnew( fn );
   }
}

//---------------------------------------------------------------------------------------------
// E4.  fnResolve, whatever the database calls it.
//
//   rebuild:
//     Thirteen operator delete[]
//     Thirteen fnLookup( obj, str, name, &slot )
//
// The gate is an or, not an and, and it is the one thing here a reader is likely to get backwards:
// the global forces a rebuild even on an object whose rebuilt flag is clear.  Only that flag is cleared at
// the end, so while the global is set every call rebuilds.
//
// The name is read once, before the loop, from the object -- so a fnLookup that renamed the object
// mid-list would not be seen by the remaining twelve.  Tribes' SimTrigger::fnResolve does
// the same thing (`const char *name = getName();` above its six calls).
//
//@WRITTEN 0x00479a98 ssResolveVehicleScriptNames
void Vehicle::resolveScriptNames()
{
   if( gSSEditEventState || scriptNamesStale )
   {
      // The free half, unrolled in the original order.  operator delete[] on a null is a no-op, and
      // the original code relies on that: it pushes the slot unconditionally, with no null test.
      // The original code does not null the slot here: between the free half and the rebuild half all
      // thirteen slots are dangling, and nothing runs between them.
      delete [] scriptOnAdd;
      delete [] scriptOnAttacked;
      delete [] scriptOnEnabled;
      delete [] scriptOnDisabled;
      delete [] scriptOnDestroyed;
      delete [] scriptOnArrived;
      delete [] scriptOnScan;
      delete [] scriptOnSpot;
      delete [] scriptOnNewLeader;
      delete [] scriptOnNewTarget;
      delete [] scriptOnTargeted;
      delete [] scriptOnMessage;
      delete [] scriptOnAction;

      const char *name = getName();                  // read once before the rebuild half

      // The rebuild half, in the original order.
      lookupVehicleScript( "vehicle::onAdd", name, &scriptOnAdd );
      lookupVehicleScript( "vehicle::onAttacked", name, &scriptOnAttacked );
      lookupVehicleScript( "vehicle::onEnabled", name, &scriptOnEnabled );
      lookupVehicleScript( "vehicle::onDisabled", name, &scriptOnDisabled );
      lookupVehicleScript( "vehicle::onDestroyed", name, &scriptOnDestroyed );
      lookupVehicleScript( "vehicle::onArrived", name, &scriptOnArrived );
      lookupVehicleScript( "vehicle::onScan", name, &scriptOnScan );
      lookupVehicleScript( "vehicle::onSpot", name, &scriptOnSpot );
      lookupVehicleScript( "vehicle::onNewLeader", name, &scriptOnNewLeader );
      lookupVehicleScript( "vehicle::onNewTarget", name, &scriptOnNewTarget );
      lookupVehicleScript( "vehicle::onTargeted", name, &scriptOnTargeted );
      lookupVehicleScript( "vehicle::onMessage", name, &scriptOnMessage );
      lookupVehicleScript( "vehicle::onAction", name, &scriptOnAction );

      scriptNamesStale = 0;
      // gSSEditEventState is NOT cleared -- the original code does not touch it.
   }
}


//---------------------------------------------------------------------------------------------
// E1.
//
// The copy loop fills a local array of sixteen slots, and that array is what execute gets; the caller's vector
// is only the copy's source.  That is exactly SimTrigger::callScript's `const char *argv[16]` in
// common/Sim/Code/simTrigger.cpp.  The original loop compares only against argc, so argc > 16 would walk off the
// frame; a clamp is added below and marked, because reproducing a stack overrun is not transcription.  No call
// site can reach it: all 29 sites in the image push a literal argc of at most 5 (the 5 is notifyArtilleryFired).
//
// It is tested before fnResolve, so a client does not even rebuild its name table here.
//
// Tribes' SimTrigger::callScript tests `netFlags.test(SimNetObject::Ghostable)` between the server
// guard and fnResolve and returns NULL for a ghost.  The original code has no such test.
//
// This is SimTrigger::callScript without the Ghostable test: the manager's own isServer(), va_start taken before
// fnResolve, the sixteen-slot argv, and Console->execute( argc, argv ) with its default privilege 0.  The
// resolver invokes the recovered native lookup for all thirteen script names.
//@WRITTEN 0x00479c7c callVehicleScript
const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... )
{
   if( !obj->getManager()->isServer() )
      return 0;

   const char *argv[ 16 ];
   va_list     args;
   va_start( args, fn );

   ( (Vehicle *) obj )->resolveScriptNames();
   if( !*fn )
      return 0;

   argv[ 0 ] = *fn;
   for( int i = 1; i < argc; i++ )
      argv[ i ] = va_arg( args, const char * );
   va_end( args );
   return Console->execute( argc, argv );
}

// A stat rounded to one decimal.  The quotient is a float: the left side of a comparison of two of them is spilled across
// the right side's __ftol as 4 bytes, between the two truncations' ints.
#define SS_STAT_ROUND1( x ) ( (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) / 10.0f )

// Does the vehicle's loadout pass the server's three stat caps?  Each cap is skipped when zero;
// the definition's own mass capacity (from findVehicleDefinition, NOT null-tested) is tested on every call, between
// the tech level and the mass cap.  Every comparison is between the two values rounded to one decimal.
//@WRITTEN 0x00479cec updateVehicleStatValue
bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat )
{
   m_fpuSetControlState( 0x0f7f );
   if( capTech != 0.0f )
   {
      if( SS_STAT_ROUND1( vehicle->techLevel ) > SS_STAT_ROUND1( capTech ) )
         return false;
   }
   if( SS_STAT_ROUND1( ssVehicleDefRecord( vehicle->definitionId )->maxMass )
       < SS_STAT_ROUND1( vehicle->totalMass ) )
      return false;
   if( capMass != 0.0f )
   {
      if( SS_STAT_ROUND1( vehicle->totalMass ) > SS_STAT_ROUND1( capMass ) )
         return false;
   }
   if( capCombat != 0.0f )
   {
      if( SS_STAT_ROUND1( vehicle->totalCombatValue ) > SS_STAT_ROUND1( capCombat ) )
         return false;
   }
   return true;
}

// May a component with these
// additions be fitted?  combat cap (non-zero) below the rounded combat value + addCombat -> false;
// then mass cap (non-zero) below the rounded mass + addMass -> false; else true.
//@WRITTEN 0x00479eb4 Vehicle::statsFitCaps
bool Vehicle::statsFitCaps( float capMass, float addMass, float capCombat,
                            float addCombat )
{
   m_fpuSetControlState( 0x0f7f );
   if( capCombat != 0.0f )
   {
      if( SS_STAT_ROUND1( addCombat + totalCombatValue ) > SS_STAT_ROUND1( capCombat ) )
         return false;
   }
   if( capMass != 0.0f )
   {
      if( SS_STAT_ROUND1( addMass + totalMass ) > SS_STAT_ROUND1( capMass ) )
         return false;
   }
   return true;
}

// Picks the warning tag for the stats screen. Tech cap > 0.1 and below
// the rounded tech level -> 0x1fcc5; the definition's mass limit (from findVehicleDefinition, not null-tested)
// below the rounded mass -> 0x1fcc4; mass cap > 0.1 and below the mass ->
// 0x1fcc4; combat cap > 0.1 and below the combat value -> 0x1fcc6; else NULL. Tags through
// tagToString.
//@WRITTEN 0x00479fb8 Vehicle::statsWarningTag
const char *Vehicle::statsWarningTag( float capTech, float capMass, float capCombat )
{
   m_fpuSetControlState( 0x0f7f );
   if( capTech > 0.1f )
   {
      if( SS_STAT_ROUND1( techLevel ) > SS_STAT_ROUND1( capTech ) )
         return SimTagDictionary::getString( IDSTR_ERR_EXCEED_TECH );
   }
   if( SS_STAT_ROUND1( ssVehicleDefRecord( definitionId )->maxMass )
       < SS_STAT_ROUND1( totalMass ) )
      return SimTagDictionary::getString( IDSTR_ERR_EXCEED_MASS );
   if( capMass > 0.1f )
   {
      if( SS_STAT_ROUND1( totalMass ) > SS_STAT_ROUND1( capMass ) )
         return SimTagDictionary::getString( IDSTR_ERR_EXCEED_MASS );
   }
   if( capCombat > 0.1f )
   {
      if( SS_STAT_ROUND1( totalCombatValue ) > SS_STAT_ROUND1( capCombat ) )
         return SimTagDictionary::getString( IDSTR_ERR_EXCEED_COMBAT );
   }
   return 0;
}

// The same two checks as the component-fit test, with the
// warning tag as the answer -- combat 0x1fd45, mass 0x1fd46, NULL when both fit.
//@WRITTEN 0x0047a1a0 Vehicle::addStatsWarningTag
const char *Vehicle::addStatsWarningTag( float capMass, float addMass,
                                         float capCombat, float addCombat )
{
   m_fpuSetControlState( 0x0f7f );
   if( capCombat != 0.0f )
   {
      if( SS_STAT_ROUND1( addCombat + totalCombatValue ) > SS_STAT_ROUND1( capCombat ) )
         return SimTagDictionary::getString( IDSTR_ERR_EXCEED_TEAM_COMBAT );
   }
   if( capMass != 0.0f )
   {
      if( SS_STAT_ROUND1( addMass + totalMass ) > SS_STAT_ROUND1( capMass ) )
         return SimTagDictionary::getString( IDSTR_ERR_EXCEED_TEAM_MASS );
   }
   return 0;
}
#undef SS_STAT_ROUND1

//---------------------------------------------------------------------------------------------
// findLocalPlayerObject.  The manager's "GhostGroup", then that group's "player"
// through the SAME virtual (SimGroup::findObject(const char *)) with no cast first, then
// __DynamicCast to Vehicle.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047a2b4 findLocalPlayerVehicle
Vehicle *findLocalPlayerVehicle( SimManager *manager )
{
   SimObject *group = manager->findObject( "GhostGroup" );
   if( group )
      return dynamic_cast<Vehicle *>( ( (SimGroup *) group )->findObject( "player" ) );
   return 0;
}

// A8. The receiver owns the type word, manager, membership byte, and
// TS::Light pointer. In the client case the Light is initialized by Vehicle::onAdd.
// The current helper preserves the exact mask/shift, null-manager and server-copy returns, and
// remove-before-enable call order from the original body.
void Vehicle::setObjectHighlightMarker( bool enable, Int32 styleIndex )
{
   if( enable )
   {
      SimObject::type |= SS_HIGHLIGHT_ENABLED;
      SimObject::type &= ~SS_HIGHLIGHT_STYLE_MASK;
      SimObject::type |= ( (UInt32) styleIndex ) << SS_HIGHLIGHT_STYLE_SHIFT;
   }
   else
      SimObject::type &= ~SS_HIGHLIGHT_ENABLED;

   SimManager *manager = getManager();
   if( !manager )
      return;
   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
      return;

   if( inHighlightSet )
   {
      removeFromSet( (SimObjectId) SS_HIGHLIGHT_SET_ID );
      inHighlightSet = 0;
   }
   if( !enable )
      return;

   ColorF colour = teamColour( styleIndex );
   highlightLight->setIntensity( colour );
   addToSet( (SimObjectId) SS_HIGHLIGHT_SET_ID );
   inHighlightSet = 1;
}

// Returns a float sum for updateVehicleStatsDisplay and inspectWrite: a float
// of every part's type record, plus a float of the shield record when there is
// one, plus the pooled 0.005f. With a definition the parts are the mounted items' type
// records, the array re-read from the vehicle at each test; with none, the WeaponArray's
// inline id list when its flag is set (a count byte, then the ids, through
// findGlobalTypeById), with no id-0 skip and no null test, unlike sumPartMass/sumPartCombatValue.
//@WRITTEN 0x0047a3d0 Vehicle::energyExtraSum
float Vehicle::energyExtraSum()
{
   float sum = 0;
   if( vehicleDefinition )
   {
      for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
      {
         Weapon *w = weaponArray->mountedItem( i );
         if( w )
            sum += w->typeDefinition->energyExtra;
      }
   }
   else if( weaponArray->hasTypeListFC )
   {
      const UInt8 *list = weaponArray->typeList.bytes;
      Int32 i = 0;
      for( const UInt8 *id = list + 1; i < list[ 0 ]; i++, id++ )
      {
         SSWeaponTypeDefinition *t = findGlobalTypeById( *id );
         sum += t->energyExtra;
      }
   }
   SSShieldComponent *shield = shieldRecord.shieldComponent;
   if( shield )
      sum += shield->rechargeRate;
   sum += 0.005f;
   return sum;
}

//---------------------------------------------------------------------------------------------
// PlaceObjectOnTerrainWithHeading( vehicle ); the pool holds 0.1f.
//
// The cheap twin of alignToTerrainHeading (section 1).  The same first half
// instruction for instruction -- owner transform and point, heading from row 0, euler (0,0,h),
// position from the owner's point, makeMatrix in place, `or [xf],2`, ground snap -- and then NO
// relaxation loop: it publishes at once.  Two differences from the twin, both read:
//     the lift is 0.1f, not the twin's 0.5f
//     the publish copies the transform to the stack BY value and calls setTransformChecked with
//     force = 1 directly; no collision-bit juggling, no task clear
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047a4a0 Vehicle::placeObjectOnTerrainWithHeading
void Vehicle::placeObjectOnTerrainWithHeading()
{
   TMat3F  ownerXf;
   Point3F ownerPoint;
   taskController->copyOwnerTransformAndPoint( &ownerXf, &ownerPoint.x );

   TMat3F *xf = &publishedTransform;

   float heading = computeHeadingFromVector( &ownerXf );

   // 0, 0, heading -- two separately zeroed registers, then the reload.
   EulerF angles;
   angles.x = 0.0f;
   angles.y = 0.0f;
   angles.z = heading;

   // The owner's point becomes the transform's position.
   xf->p = ownerPoint;

   angles.makeMatrix( xf );
   xf->flags |= RMat3F::Matrix_HasTranslation;

   // The ground snap.  The fallback is the OWNER's transform z, not
   // zero and not the owner's point.
   float groundZ;
   if( getTerrainHeight( &publishedTransform.p.x, &groundZ ) )
      publishedTransform.p.z = groundZ + SS_LT_PLACE_LIFT;
   else
      publishedTransform.p.z = ownerXf.p.z;

   // Publish, by value, force = 1.
   setPosition( publishedTransform, true );
}

//@WRITTEN 0x0047a580 Vehicle::alignToTerrainHeading
void Vehicle::alignToTerrainHeading()
{
   // Prologue.  The owner's transform and the point the owner
   // nominates, both filled by one call.
   TMat3F  ownerXf;
   Point3F ownerPoint;
   taskController->copyOwnerTransformAndPoint( &ownerXf, &ownerPoint.x );

   TMat3F *xf = &publishedTransform;

   // The heading is ROW 0 of the owner's transform, as an angle.
   float heading = computeHeadingFromVector( &ownerXf );

   // The euler triple, stored 0, 0, heading in that order.
   EulerF angles;
   angles.x = 0.0f;
   angles.y = 0.0f;
   angles.z = heading;

   // The owner's point becomes the transform's position.
   xf->p = ownerPoint;

   // Build the rotation IN place in the vehicle's published transform, then mark it.
   angles.makeMatrix( xf );
   xf->flags |= RMat3F::Matrix_HasTranslation;

   Int32 iteration = 0;

   // Snap z to the ground.  The fallback is not zero: when the terrain
   // will not answer, z takes the OWNER's z, not the ground.
   float groundZ;
   if( getTerrainHeight( &publishedTransform.p.x, &groundZ ) )
      publishedTransform.p.z = groundZ + SS_LT_GROUND_LIFT;
   else
      publishedTransform.p.z = ownerXf.p.z;

   // Clear collision bit 2 for the duration of the queries, as testImage does around
   // its own query, and put it back at the end.
   collisionMask &= ~2;

   Point3F step;                      // computed on iteration 0 and reused

   // The image list, block size five (the closing brace is the destructor).
   SimMovement::ImageList imageList;

   // The first query: the receiver is the vehicle and the point its own position.
   getImageList( publishedTransform.p, &imageList );

   // An unconditional jump to the loop TAIL, so the first thing after the query is the
   // empty test and not the walk.
   while( !imageList.empty() && iteration < SS_LT_PUSH_ITERATIONS )
   {
      // THE WALK.  base and end are recomputed from the count every time round
      // because the count changes underneath it.
      SimMovement::ObjectImage *entry = imageList.begin();
      while( entry != imageList.end() )
      {
         // The mask is BIT 0x200, NOT BIT 1 -- SimVehicleObjectType.
         if( entry->object->getType() & SimVehicleObjectType )
         {
            // How far apart the two surfaces are: centre distance minus
            // the two radii (the other object's sphere through its image, this one's through its
            // own).  The slack test is in the original polarity: the entry is kept unless the compare is ordered and
            // true, so a NaN separation counts as an overlap.
            float radii = ( (VehicleCollisionImage *) entry->image )->sphereImage->radius;
            radii += collisionImage.sphereImage->radius;
            if( m_dist( transform.p, static_cast< SimMovement * >( entry->object )->transform.p ) - radii
                > SS_LT_OVERLAP_SLACK )
            {
               // Remove this entry (memmove down, count decremented)
               // and do not advance: the next entry has slid into this slot.
               imageList.erase( entry );
               continue;
            }
         }

         ++entry;
      }

      // Everything filtered out -> done; a second, identical test to the one above.
      if( imageList.empty() )
         break;

      // The push direction, on the first iteration only: afterwards `step` keeps the
      // value it was given here, which is what makes the escape a straight line.
      if( iteration == 0 )
      {
         // Copy the position, then subtract the OWNER's position.
         step = publishedTransform.p;
         step -= ownerXf.p;
         step.z = 0.0f;

         // Normalise, then scale all three -- including the z that is now zero.
         step.normalizef();
         step.x = SS_LT_PUSH_STEP * step.x;
         step.y = SS_LT_PUSH_STEP * step.y;
         step.z = SS_LT_PUSH_STEP * step.z;
      }

      // Take the step.
      publishedTransform.p += step;

      // And re-snap to the ground, the same two arms as at entry.
      if( getTerrainHeight( &publishedTransform.p.x, &groundZ ) )
         publishedTransform.p.z = groundZ + SS_LT_GROUND_LIFT;
      else
         publishedTransform.p.z = ownerXf.p.z;

      ++iteration;

      // Re-query.  The count is zeroed by hand; the array and block
      // size are kept.
      imageList.clear();
      getImageList( publishedTransform.p, &imageList );
   }

   // publish: a by-value copy of the vehicle's own transform, force = 1.
   setPosition( publishedTransform, true );

   // The collision bit goes back.
   collisionMask |= 2;

   taskController->clearTaskTargetFields();
}

// resolveTeamDisplayTag, defined as Vehicle::getDisplayName (ssVehicleClass.cpp).
// A team mask argument (-1 = none). Answers the object's display-name string: for an
// owning client other than 0x800 the player's name (PlayerManager::findEntryById( client ) + 4, so
// a null entry gives NULL + 4); otherwise, unless the viewer's team is hostile and the object not
// flagged, the object's name records; else the tag resolved
// from the vehicle definition. PlayerManager is found by this tree's PlayerManagerId, not 627.
// refreshTargetDisplayTags. The tracked target is re-read for each arm and
// not null-tested (every caller has one): a target with type bit 0x200 gets its display flag set and the
// vehicle's target display tag =
// resolveTeamDisplayTag( t, the vehicle's team ); a SimShapeObjectType target forces the preferred display
// name, then resolves it for the vehicle's team.
//@WRITTEN 0x0047a8ec Vehicle::refreshTargetDisplayTags
void Vehicle::refreshTargetDisplayTags()
{
   if( trackedTarget->getType().mask() & 0x200 )
   {
      Vehicle *target = static_cast<Vehicle *>( trackedTarget );
      target->showDisplayNameToHostileViewers = 1;
      targetDisplayName = target->getDisplayName( team );
   }
   if( trackedTarget->getType().mask() & SimShapeObjectType )
   {
      StaticShape *shape = static_cast<StaticShape *>( trackedTarget );
      shape->m_forcePreferredDisplayName = true;
      targetDisplayName = shape->getDisplayName( team );
   }
}

//@ 0x0047a95c
void Vehicle::recordDemoState()
{
}

//@ 0x0047a960
void Vehicle::readDemoState( StreamIO *stream )
{
}

//---------------------------------------------------------------------------------------------
// GetPrimaryPartThreshold.
// The constant is 0.0f; the caller compares the result against it (Vehicle::getPrimaryPartThreshold( vehicle ) == zero).
//
// The shape: four guarded hops, and every failure returns the pool's 0.0f through the SAME load -- one
// exit, four ways in:
//   the vehicle's datablock (inc/ssDetachMisc.h:336 records it as SSDMOffDatablock from two other call sites);
//   a byte flag in it, zero -> 0.0f;
//   the weapon array, null -> 0.0f;
//   its mount count, a guard and not an index (<= 0 -> 0.0f);
//   the first mount component, reached through two pointer hops with no indexing, null -> 0.0f;
//   then the float read through two more pointers.
// The count is tested and then never used again.  Written as the original code has it: a non-empty test
// followed by an unindexed read.
//
// No field is given a name it has not earned: only the datablock is named, because the tree already
// recovered it elsewhere.
// The chain is declared as views below (offsets only, each named for the offset).  The original body is member-access
// codegen over a chain of objects: `this->datablock->isArtillery && this->weapons`, then an inline `primary()` on the
// weapon array -- which is why the weapon array is loaded twice (the inline's `this` is fresh) -- returning
// `count > 0 ? array->obj : 0`.  So the count/array pair is a Vector and the unindexed read above is element 0.
//---------------------------------------------------------------------------------------------

//@WRITTEN 0x0047a964 Vehicle::getPrimaryPartThreshold
float Vehicle::getPrimaryPartThreshold()
{
   if( vehicleDefinition->isArtillery && weaponArray )
   {
      Weapon *o = weaponArray->mountedItem( 0 );
      if( o )
         return o->projectileDef->range;
   }
   return 0.0f;
}

//---------------------------------------------------------------------------------------------
// DropToTerrainIfInFormation.
// byte-exact.  If the task owner exists and its maneuver state is formation, place the vehicle on the
// terrain with its heading (ssLocoTerrain.cpp's Vehicle::placeObjectOnTerrainWithHeading),
// Its one caller is PlayerManager's handleUpdateTickEvent, which
// the tree does not yet transcribe, so nothing calls this yet.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047a9b4 Vehicle::dropToTerrainIfInFormation
void Vehicle::dropToTerrainIfInFormation()
{
   if( taskController && taskController->stateBlock.state == ManeuverFormation )
      placeObjectOnTerrainWithHeading();
}

//=============================================================================================
//
//   ComputeHeadingFromVector   108 code bytes + a 4-byte 0.0f pool
//
//=============================================================================================
//
// The argument is a TMat3F*, not the object.  inc/m_mat3.h:39 puts `Int32 flags` first, so the
// matrix elements start after it and the transform's first element IS m[0][0].  inc/ssAiGeometry.h section 1
// records the correction that was drafted against this reading and then refuted -- the reading in
// inc/ssAiManeuver.h:435 was right all along.
//
// The original source copies the whole first row (via RMat3F::getRow), tests x
// then y against zero in that order (`||`: x != 0 jumps into the atan2 arm, y == 0 jumps to the
// 0.0f return), and passes a Point2F copy of the row to atan2( y, x ).
//
//@WRITTEN 0x0047a9d0 computeHeadingFromVector
float computeHeadingFromVector( const RMat3F *transform )
{
   const RMat3F *tm = transform;
   Point3F row;
   tm->getRow( 0, &row );
   if( row.x != 0.0f || row.y != 0.0f )
   {
      Point2F p = row;                                        // the first two floats of the row
      return (float) atan2( (double) p.y, (double) p.x );
   }
   return 0.0f;
}

// the quaternion is expanded into the same 0x28-byte rotation matrix
// passed to the same routine. Neither operation has a fallback in the original routine.
//@WRITTEN 0x0047aa40 headingFromQuaternion
float headingFromQuaternion( const QuatF *rotation )
{
   RMat3F matrix;
   rotation->makeMatrix( &matrix );
   return computeHeadingFromVector( &matrix );
}

//---------------------------------------------------------------------------------------------
// serializeToMemory.
//
// The stream calls bind to the tree'S MemRWStream without adjustment, and the argument order is
// what proves the binding rather than the names:
//
//     open( 0x200, &scratch )
//     inc/memstrm.h:52   void open( UInt32 totalSize, void *frontPtr )
//
//     read( length, destination )   (through the stream's virtual)
//     inc/memstrm.h:47   Bool read( int size, void *d )
//
// Size first, pointer second, in both -- which is the same order MemRWStream's two-argument
// constructor uses, and the same order loadPersistentFromMemory passes its own two
// arguments in when it builds a MemRWStream from them.  Three sites, one convention.
//
// The scratch buffer is 0x200 bytes and there is no overflow path.  The frame is 0x21c: 0x200 of
// buffer on the stack and the 0x1c-byte MemRWStream above it.  An object that serialises to more than 512
// bytes simply fails to write past the end -- MemRWStream::write returns false and the original code
// never looks.  Reproduced; the constant is the original's and not a choice made here.
void serializePersistentToMemory( void *object, UInt8 **outBytes, Int32 *outLen )
{
   *outBytes = 0;
   *outLen   = 0;

   char scratch[ 512 ];

   MemRWStream stream;
   stream.open( sizeof( scratch ), scratch );

   ( (Persistent::Base *) object )->store( stream, 0 );

   *outLen = stream.getPosition();

   //------------------------------------------------------------------------------------------
   // Nothing written means nothing allocated -- *outBytes stays NULL and the caller's
   // `if( !bytes || !len )` guards see it.
   //------------------------------------------------------------------------------------------
   if( *outLen != 0 )
   {
      stream.setPosition( 0 );
      *outBytes = new UInt8[ *outLen ];
      stream.read( *outLen, *outBytes );
   }

   stream.close();
   // This is ~StreamIO with a zero flag, i.e. the non-deleting destructor of the local.
}

static inline Weapon *mountWeaponAt( WeaponArray *weaponArray, Int32 i )
{
   if( i < weaponArray->mounts.size() )
      return weaponArray->mounts[ i ].mount.shippedWeapon;

   return 0;
}

// The group id of a mount: the weapon's type id (Weapon::typeId); same type, same group.
static inline Int32 mountGroupOf( Weapon *weapon )
{
   return weapon->typeId;
}

#define VEHICLE_FILE_NAME_FALLBACK_BUFFER_SIZE 64  // The original generated-name buffer is 64 bytes.

namespace SimGui
{

void setVehicleFileName( Vehicle *vehicle, const char *vehicleName );

// lazily builds and returns the cached .veh/.fvh filename.
// The original C++ symbol identity is unknown; this is a typed local SimGui free-function API.
//@WRITTEN 0x0047ab0c SimGui::getOrCreateVehicleFileName
const char *getOrCreateVehicleFileName( Vehicle *vehicle )
{
   if( !vehicle->vehicleFileName )
      setVehicleFileName( vehicle, 0 );
   return vehicle->vehicleFileName;
}

// The original C++ symbol identity is unknown; this local SimGui helper names its effect.
//@WRITTEN 0x0047ab2c SimGui::setVehicleFileName
void setVehicleFileName( Vehicle *vehicle, const char *vehicleName )
{
   delete [] vehicle->vehicleFileName;

   char generated[ VEHICLE_FILE_NAME_FALLBACK_BUFFER_SIZE ];
   if( vehicleName && *vehicleName )
   {
      // Both suffixes have four characters; sizeof keeps the original +5 allocation including NUL.
      Int32 length = strlen( vehicleName );
      vehicle->vehicleFileName = new char[ length + sizeof(".veh") ];
      strcpy( vehicle->vehicleFileName, vehicleName );
      strcat( vehicle->vehicleFileName, ".veh" );
   }
   else
   {
      const char *source = SimTagDictionary::getString( vehicle->vehicleDefinition->displayNameTag );
      if( !source )
      {
         sprintf( generated, "Vehicle %d", vehicle->definitionId );
         source = generated;
      }
      Int32 length = strlen( source );
      vehicle->vehicleFileName = new char[ length + sizeof(".fvh") ];
      strcpy( vehicle->vehicleFileName, source );
      strcat( vehicle->vehicleFileName, ".fvh" );
   }
}

}  // namespace SimGui

// Start sequence `sequence` on a new thread of the shape instance (rate +1 or -1) unless the list already has
// it, and queue the ghost update on the server copy.
//@WRITTEN 0x0047ac30 Vehicle::playSequenceAndReplicate
void Vehicle::playSequenceAndReplicate( Int32 sequence, bool forward )
{
   Int32 i; if( !esShapeInstance || sequence < 0 || sequence >= esShapeInstance->getShape().fSequences.size() ) return;   // stable build: a number the shape does not have

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      setMaskBits( NetMaskAnimationThreads );

   for( i = 0; i < animationThreads.size(); i++ )
      if( animationThreads[ i ].seq == sequence )
         return;

   Vehicle::AnimationThread pair;
   pair.seq = sequence;
   pair.thread = esShapeInstance->CreateThread();
   pair.thread->SetSequence( sequence );
   pair.thread->setTimeScale( forward ? 1.0f : -1.0f );
   animationThreads.push_back( pair );
}

// Drop sequence `sequence` from the list and destroy its thread; the server copy queues the ghost update first.
//@WRITTEN 0x0047ad08 Vehicle::markGhostsDirty
void Vehicle::markGhostsDirty( Int32 sequence )
{
   Int32 i;

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      setMaskBits( NetMaskAnimationThreads );

   for( i = 0; i < animationThreads.size(); i++ )
      if( animationThreads[ i ].seq == sequence )
      {
         esShapeInstance->DestroyThread( animationThreads[ i ].thread );
         animationThreads.erase( &animationThreads[ i ] );
         break;
      }
}

//---------------------------------------------------------------------------------------------
// getMountedShapeField_0x4c: the weapon array's count, or 0 with no array.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047adb4 Vehicle::weaponArrayCount
Int32 Vehicle::weaponArrayCount()
{
   // A conditional expression: the original RE-READS weaponArray for the
   // call (an if/return pair compiles to one load and `test`).
   return weaponArray ? weaponArray->weaponCount()
                           : 0;
}

//=============================================================================================
//
//   Vehicle::mountGroupIdByOrdinal
//
//=============================================================================================
//
// Member taking the ordinal.  Returns Int32: the group id, or -1.
//
// The ordinal counts only non-NULL slots, so it is not the slot index.  One counter advances
// inside the non-null arm and one outside it.  The two
// counters are the whole point of the function: a reimplementation indexing directly would answer
// for a different mount whenever any earlier slot is empty.
//
// And this is the one member of the cluster that caches its bound.  It reads the count
// ONCE before the loop and the loop re-reads that copy, while the fetch guard inside
// re-reads the live value.  Both come
// from the same dword, so no behaviour turns on it -- recorded because the group walk next door
// does NOT cache, and a reader comparing the two would otherwise think one of them was tidied.
Int32 Vehicle::mountGroupIdByOrdinal( Int32 ordinal )
{
   const Int32 count = weaponArray->mounts.size();

   Int32 k = 0;

   for( Int32 i = 0; i < count; i++ )
   {
      Weapon *s = mountWeaponAt( weaponArray, i );

      if( !s )
         continue;                                       // NULL slots are NOT counted

      if( k == ordinal )
         return mountGroupOf( s );

      k++;                                               // inside the non-null arm
   }

   return SsMountGroupNone;
}

//@ 0x0047ae40
Int32 Vehicle::countLiveEntriesInTable()
{
   Int32 count = 0;
   for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
   {
      const Int32 code = mountState.mountPointSlots[ i ].code;
      if( code != 0 && esDamageRecord.hasEntryWithCode( i + SS_SLOT_NODE_CODE_BASE ) > 0.0f )
         count++;
   }
   return count;
}

//---------------------------------------------------------------------------------------------
// nthLiveEntryCodeInTable, at its original shape: the vehicle and n.
// The loadout slot records (a count, then 8-byte records with the code in the second dword) are walked;
// an empty slot is skipped without a lookup, a slot whose damage entry (code
// slot + 0x46 in the table, hasEntryWithCode) has no positive ratio is skipped
// and the n-th counted slot's code is the answer; -1 when there is none.
// The count is re-read every pass.  ssLoadoutSlot.cpp's ssNthSlotCodeWithPositiveRatio is the
// earlier model of the same rule (slots, count and the ratio as parameters); its marker moved here.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047ae88 Vehicle::nthLiveEntryCodeInTable
Int32 Vehicle::nthLiveEntryCodeInTable( Int32 n )
{
   Int32 seen = 0;
   for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
   {
      const Int32 code = mountState.mountPointSlots[ i ].code;
      if( code == 0 )
         continue;
      if( !( esDamageRecord.hasEntryWithCode( i + 0x46 ) > 0.0f ) )
         continue;
      if( seen == n )
         return code;
      seen++;
   }
   return -1;
}

//---------------------------------------------------------------------------------------------
// notifyArtilleryFired.  The `ArtilleryFired` script trigger:
//     _itoa( the tracked target's id, a, 10 ) ; _itoa( arg, b, 10 )
//     invokeTriggerFunction( v, 5, the vehicle's trigger table, "ArtilleryFired", a, b )
// The tracked target is NOT null-tested.  Called from a projectile's onAdd.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047aee4 Vehicle::notifyArtilleryFired
void Vehicle::notifyArtilleryFired( Int32 shot )
{
   char target[ 32 ];
   char param[ 32 ];
   itoa( trackedTarget->getId(), target, 10 );
   itoa( shot, param, 10 );
   callVehicleScript( this, 5, &scriptOnMessage,
                        idString, "ArtilleryFired", target, param );
}

// The weapon array's mount component, bounds-tested against its own count (the mount array element's
// component field).
static inline Weapon *mountComponent( WeaponArray *weaponArray, Int32 i )
{
   return i < weaponArray->mounts.size() ? weaponArray->mounts.address()[ i ].mount.shippedWeapon : 0;
}

// notifyArtilleryOutOfAmmo. A callee of updateVehicleComponentsAndAi with no other
// body. Returns 1 if already announced; otherwise scans the mounts for an artillery
// piece with rounds left and, if there is none, sets the byte and invokes the trigger script
// "ArtilleryOutOfAmmo".
//@WRITTEN 0x0047af44 Vehicle::notifyArtilleryOutOfAmmo
bool Vehicle::notifyArtilleryOutOfAmmo()
{
   if( artilleryAmmoWarned != 0 )
      return true;

   bool empty = true;
   for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
   {
      Weapon *comp = mountComponent( weaponArray, i );
      if( comp != 0 && comp->typeDefinition->usesAmmo != 0 && comp->ammoCount > 0 )
      {
         empty = false;
         break;
      }
   }

   if( empty )
   {
      artilleryAmmoWarned = 1;
      callVehicleScript( this, 3, &scriptOnMessage, idString, "ArtilleryOutOfAmmo" );
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// maybePostRandomChatMessage.  The
// one-draw rule and unsigned 64-bit integer arithmetic remain grounded in that transcription.
// The postChatMessage_i009 call pushes 0, then
// the message, then the loudness, so p4 = 0, p5 = message, p6 = loudness.
//---------------------------------------------------------------------------------------------
extern Random ssGameRandom;                                                     // Random::getInt is called as a member
#define SSCA_RAND_SCALE  ( 1.0f / 4294967296.0f )

// How many of the three companion pilot slots are bound and active; the original routine expands it twice.
static inline Int32 countLiveChatterSlots()
{
   Int32 live = 0;
   if( gCampaignRoster.pilots[ 1 ] && gCampaignRoster.pilots[ 1 ]->active ) live++;
   if( gCampaignRoster.pilots[ 2 ] && gCampaignRoster.pilots[ 2 ]->active ) live++;
   if( gCampaignRoster.pilots[ 3 ] && gCampaignRoster.pilots[ 3 ]->active ) live++;
   return live;
}

// One unit-interval draw from the game stream times `scale`; the original routine expands it twice, the second time with
// the scale copied into its own frame slot.
static inline float scaleRandomDraw( float scale )
{
   return (float) ssGameRandom.getInt() * SSCA_RAND_SCALE * scale;
}

//@WRITTEN 0x0047afe8 Vehicle::maybePostRandomChatMessage
bool Vehicle::maybePostRandomChatMessage( Int32 baseIndex, Int32 weight,
                                            float probability, float loudnessScale, Int32 senderOverride )
{
   // one chain, every failing test leaves through the same return of 0.
   if( !gCampaignRoster.saveGameLoaded
       || probability == 0.0f
       || !gSquawkEnabled
       || !chatterAllowed )
      return false;

   if( pilotRecord && pilotRecord->recordId != 0 && pilotRecord->recordId < 16 )
   {
      // The live-slot count is in line twice.
      if( countLiveChatterSlots() != 0 && probability != 1.0f )
         probability = probability / (float) countLiveChatterSlots();

      // The span weight / probability is the inline's `scale`.
      float draw = scaleRandomDraw( (float) weight / probability );

      if( (float) weight > draw )
      {
         const Int32 index = (Int32) draw;

         PlayerManager *players = PlayerManager::get( getManager() );

         // The cast result is dereferenced without a null test in the original routine.
         for( PlayerRep **it = players->playerReps.begin(); it != players->playerReps.end(); it++ )
         {
            PlayerRep *rep = *it;
            Int32 speaker = rep->id;

            const float loudness = scaleRandomDraw( loudnessScale );

            ssPostChatMessage( getManager(), speaker, senderOverride ? senderOverride : getId(),
                               0, pilotRecord->quickChat[ baseIndex + index ], loudness );

            damageChatterTimer.reset();
            chatterTimer.reset();
            return true;
         }
      }
   }

   return false;
}

// One `slot` serves the scan and the chosen mount (its uses outrank the byte `inRun`),
// and the description is a `DWORD` as in HudMtrWeapDisplay::onAdd's twin loop.
//@WRITTEN 0x0047b21c Vehicle::postLoadoutActionEvents
void Vehicle::postLoadoutActionEvents( float sample )
{
   Int32 run   = 0;
   Int32 first = 0;
   const Int32 count = vehicleDefinition->mountPointDefinitions.size();
   UInt8 inRun = 0;
   MountPoint *slot;

   for( Int32 i = 0; i < count; i++ )
   {
      slot = mountSlotAt( i );
      DWORD descTag = slot->describeSingleMountedType();
      if( !descTag )
      {
         if( !inRun )
         {
            first = i;
            inRun++;
         }
         run++;
      }
      else if( inRun )
         break;
   }

   if( !( (float) run > sample ) )
      return;

   slot = mountSlotAt( first + sample );
   if( slot->code == 0 )
      return;

   SSComponent *comp = findRegistryEntryByKey( slot->code );
   Int32 action = 0;
   float value  = 0.0f;
   switch( (Int32) comp->typeBit )
   {
      case CompTypeCapacitor:   action = IDACTION_USE_REACTOR_CAPACITOR;  break;
      case CompTypeTurboBoost:
      case CompTypeTurboBoostAlt:  action = IDACTION_TURBO;  break;
      case CompTypeCloak:     action = IDACTION_CAMOUFLAGE;  break;
      case CompTypeLaserTargeting:    value  = 1.0f;  action = IDACTION_SPOT;  break;
      case CompTypeEcm:     action = IDACTION_ECM_TOGGLE;  break;
      case CompTypeThermal:    action = IDACTION_THERMAL_DIFFUSER_TOGGLE;  break;
      case CompTypeShieldCapacitor: action = IDACTION_USE_SHIELD_CAPACITOR;  break;
      default:       break;
   }
   if( action == 0 )
      return;

   SimActionEvent ev;
   ev.action = action;
   ev.fValue = value;
   handleInGameCommand( &ev );
}

//@WRITTEN 0x0047b394 Vehicle::onPreLoad
void Vehicle::onPreLoad( SimPreLoadManager *loader )
{
   loader->preLoadTSShape( SimTagDictionary::getString( IDDTS_NAVMARKER ) );
   if( vehicleDefinition && vehicleDefinition->shapeName[ 0 ] )
      loader->preLoadTSShape( vehicleDefinition->shapeName );
   WeaponArray *wa = weaponArray;
   if( wa == 0 )
      return;
   SSMountTypeList list = wa->typeList;
   for( Int32 i = 0; i < list.bytes[ 0 ]; i++ )
   {
      if( list.bytes[ i + 1 ] == 0 )
         continue;
      SSWeaponTypeDefinition *t = findGlobalTypeById( list.bytes[ i + 1 ] );

      if( t->muzzleA )
         loader->preLoadTSShape( t->muzzleA );
      if( t->muzzleB )
         loader->preLoadTSShape( t->muzzleB );
      SSProjectileDefinitionRecord *proj = findProjectileDefinitionRecord( t->projectileId );
      if( proj->opaqueShapeName )
         loader->preLoadTSShape( proj->opaqueShapeName );
      if( proj->translucentShapeName )
         loader->preLoadTSShape( proj->translucentShapeName );
      if( proj->hasTexture )
      {
         if( proj->opaqueTexture[ 0 ] )
            loader->preLoad( proj->opaqueTexture );
         if( proj->translucentTexture[ 0 ] )
            loader->preLoad( proj->translucentTexture );
      }
   }
}

//---------------------------------------------------------------------------------------------
// A one-line getter, called from updateTrackedHeading.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0047b4c4 Vehicle::getGhostParent
Vehicle *Vehicle::getGhostParent()
{
   return ghostParent;
}

// pushOrClearIdList_264: an id already listed -> nothing; id 0 clears the list (count = 0);
// otherwise push_back (resize past the capacity), and when the id is the tracked
// target's id the vehicle is sent a 0x464 squad order: speak 1, code 2 (Attack),
// target 0, through its own processEvent.
//@WRITTEN 0x0047b4cc Vehicle::pushOrClearOwnerIds
void Vehicle::pushOrClearOwnerIds( unsigned int id )
{
   for( Vector<unsigned int>::iterator it = ownerIds.begin(); it != ownerIds.end(); it++ )
      if( *it == id )
         return;
   if( id == 0 )
   {
      ownerIds.clear();
      return;
   }
   ownerIds.push_back( id );
   if( trackedTarget && id == (unsigned int) trackedTarget->getId() )
   {
      ssPostSquadOrder( 1, this, SS_SQUAD_CMD_ATTACK, 0, 0, 0 );
   }
}

// selectionContains. A linear search of the selection's Int32 vector
// for objectId. The cursor is loaded once, the end recomputed every pass.
//@WRITTEN 0x0047b5ac Vehicle::idIsInSelection
bool Vehicle::idIsInSelection( Int32 objectId )
{
   Vector<unsigned int>::iterator it = ownerIds.begin();
   while( it != ownerIds.end() )
   {
      if( objectId == *it )
         return 1;
      it++;
   }
   return 0;
}

//@WRITTEN 0x0047b5e0 Vehicle::eraseAllOwnerIds
void Vehicle::eraseAllOwnerIds( UInt32 id )
{
   for( Vector<unsigned int>::iterator it = ownerIds.begin(); it != ownerIds.end(); it++ )
      if( *it == id )
         ownerIds.erase( it );
}

//@WRITTEN 0x0047b658 Vehicle::getLoadoutRestrictionMode
UInt32 Vehicle::getLoadoutRestrictionMode()
{
   // A conditional expression: that is the form that compiles to the original byte compare
   // (an if/else loads the byte into a register first) and to the shared tail.
   const UInt32 mode = gServerSettings.allowMixedTech ? 3
                     : ( ( vehicleDefinition->techMask & 2 ) ? 2 : 1 );
   return mode | 4;
}

// resetPartsAndSubsystems. Zeroes every mounted item's ammo counter
// and energy accumulator, re-reading the weapon array for the bound every iteration and
// bounds-testing the index inside, as ssVehicleTick's other mount walks do. Then, when the shield record
// is non-null, markDirtyAndClampToLimit( rec, 0.0f ); when the subsystem block
// is non-null, clampUnitFractionAndApply( 0.0f ); and on manager 1 only,
// createGhostRefRecord( vehicle, 0x18 ).
//@WRITTEN 0x0047b680 Vehicle::resetPartsAndSubsystems
void Vehicle::resetPartsAndSubsystems()
{
   if( weaponArray != 0 )
   {
      for( Int32 i = 0; i < ( weaponArray )->mounts.size(); i++ )
      {
         Weapon *item = weaponArray->getMountItem( i );    // re-read; inline accessor

         if( item != 0 )
         {
            item->ammoCount = 0;
            item->energyLevel = 0.0f;
         }
      }
   }

   if( shieldRecord.shieldComponent != 0 )
      shieldRecord.recordClampToLimit( 0.0f );

   if( reactorState.type != 0 )
      reactorState.setLevelClamped( 0.0f );

   if( SS_TICK_ON_SERVER( this ) )
      createGhostRefRecord( 0x18 );
}

// Vehicle::scaleControlAxesBackToInput is inline in the class body.
