#ifndef _SSSUBSYSTEMSTATE_H_
#define _SSSUBSYSTEMSTATE_H_
#include <ssLoadout.h>
#include <ssDamageDecl.h>

//
// ssSubsystemState.h -- the power/reactor state block the original Vehicle carries, and
// the routines that operate on it.
//
//   SsInitSubsystemStateBlock      the constructor
//   Reactor::levelFraction         returns the stored fraction verbatim
//   Reactor::setLevelClamped
//   Reactor::consumeFailureTickIfDue
//   SsSubsystemCapacity            returns a float
//   IsSubsystemUsable
//   Reactor::addCallbackEntry
//   Reactor::removeCallbackEntry
//   SsSubsystemTickerReset         DeltaTimer::DeltaTimer
//   SsSubsystemTickerSet           DeltaTimer::set
//   SsSubsystemTickerClear         DeltaTimer::reset
//   SsSubsystemTickerUpdate        DeltaTimer::update
//
// The record is a power plant: the receiver of the "reactor" arm and the "battery" arm of
// applyLoadoutSlotByCode, and the shared context of five more (nanoRepair, capacitor, turbineBoost,
// rocketBooster, shieldCapacitor): a capacity, a stored charge, and a list of consumers that draw off it.
//
// Its first member, type, is a pointer to the reactor's type-registry entry (tested for null by six routines),
// not a scalar: applyLoadoutToAllMounts is passed its address as a context, as are advanceObjectTick
// and the five loadout arms.
//
// The Vector is this tree's own Vector<T> (tVector.h), field for field; default block size 5.
// sizeof(Reactor::Consumer) == 16.
#include <tVector.h>
#include <bitset.h>
#include <timer.h>
#include <ssSubsystemEnable.h>
#if STARSIEGE_VERSION >= 1004
#include <bitstream.h>
#endif

class BitStream;
class SimManager;
namespace Net { class GhostManager; }


//---------------------------------------------------------------------------------------------
//
// The record's reactor and battery pointers point at the base of an original registry row.  Every
// reader in this cluster addresses the columns from that base.
//
// Both registries allocate with operator new and construct in line with the same two byte stores, so
// the head is one class and the two rows extend it.  The head holds the component-registry columns
// Info1/Info2 fill through registerOrReplaceEntry; nothing in this cluster reads them.
//---------------------------------------------------------------------------------------------
#if STARSIEGE_VERSION >= 1004
// 1.004 sends a row's float columns as 32-bit integers of 1/1024ths.  The reader is an inline taking
// the integer (its argument is what sits in EDI across the conversion in every unpack); the writer
// compiles alike either way.
inline Int32 floatToFixed( float value ) { return Int32( value * 1024.0f ); }
inline float fixedToFloat( Int32 value ) { return value * ( 1.0f / 1024.0f ); }
#endif

class MountableDefinition
{
public:
#if STARSIEGE_VERSION >= 1004
   // 1.004 makes the row a class with virtuals, the base of the fifteen row classes below (their
   // names are 1.004's type descriptors): a virtual table at 0 and a byte at 4 every find-or-create
   // clears, so every column moves 8.  The base's pack and unpack are empty (0x0040ef08, 0x0040ef0c);
   // each row class overrides both in its class body, writing and reading its float columns as
   // fixed-point integers (floatToFixed, fixedToFloat).  The first argument is the version number of the
   // game at the other end (the ghost manager's remoteVersion, which the vehicle's component pack and
   // unpack at 0x00483544 / 0x004835a0 pass through); no override reads it.
   virtual void pack( UInt32, BitStream * )   {}
   virtual void unpack( UInt32, BitStream * ) {}
   // Set by every newX command of 1.004's DatPlugin::consoleCallback once it has filled the row; a row
   // already defined is left alone unless the game's own data scripts are executing (the byte at
   // 0x006d9058, set around exec("console.cs") and exec("datLoad.cs")).
   UInt8  defined;
#endif
   Int32  id;             // written by con_allowVehicle after the find-or-create
   UInt32 typeBit;
   UInt8  reservedAfterTypeBit[ 4 ];
   float  channelDDefault;   // armour rows: the channel-D coefficient used when the material tag matches no special row
   UInt8  reservedAfterChannelD[ 4 ];
   Int32  chatVoiceVariant;   // the computer row's column Vehicle::postTeamAdjustedChatMessage tests: 1 shifts the chat tags in 0x72bf0..0x72cb7 up by 200, 2 shifts 0x72cb8..0x72d1b down by 200 (what the two variants name is not recovered)
   UInt8  reservedAfterChatVoice[ 12 ];
   UInt8  isArmorRow;         // 0 on construction
   UInt8  reservedAfterIsArmor[ 139 ];
   UInt8  flagB0;         // 1 on construction

   MountableDefinition()
   {
      isArmorRow = 0;
      flagB0 = 1;
#if STARSIEGE_VERSION >= 1004
      defined = 0;
#endif
   }
};

// newReactor's row, 0xc4 bytes.
class ReactorDefinition : public MountableDefinition
{
public:
   float outputRate;   // Output (charge per second), argv[2]
   float baseCapacity;          // Battery (capacity), argv[3]
   float defBC;
   float meltdownDamage;          // Meltdown (the self-blast damage), argv[4] or 250.0f
#if STARSIEGE_VERSION >= 1004
   // 0x005521f0 / 0x0055227c
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( outputRate ), 32 );
      stream->writeInt( floatToFixed( baseCapacity ), 32 );
      stream->writeInt( floatToFixed( defBC ), 32 );
      stream->writeInt( floatToFixed( meltdownDamage ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      outputRate = fixedToFloat( stream->readInt( 32 ) );
      baseCapacity = fixedToFloat( stream->readInt( 32 ) );
      defBC = fixedToFloat( stream->readInt( 32 ) );
      meltdownDamage = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

// newBattery's row, 0xb8 bytes.
class BatteryDefinition : public MountableDefinition
{
public:
   float capacity;          // the capacity added to the reactor's, argv[3]
#if STARSIEGE_VERSION >= 1004
   // 0x00552148 / 0x00552174
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( capacity ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      capacity = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

// newShield's row: a type value of 8, then the four script columns (newShield: charge limit, charge
// rate, decay time, constant).
class ShieldDefinition : public MountableDefinition
{
public:
   float capacity;       // argv[2], the charge limit (newShield 331: 1600); scales it into the shield maximum
   float rechargeRate;   // argv[3], charge per second (40); the `rate` pushes to the callback sink
   float defBC;          // argv[4]
   float efficiency;     // argv[5], the term reads (1.95)
#if STARSIEGE_VERSION >= 1004
   // 0x00469db4 / 0x00469e40
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( capacity ), 32 );
      stream->writeInt( floatToFixed( rechargeRate ), 32 );
      stream->writeInt( floatToFixed( defBC ), 32 );
      stream->writeInt( floatToFixed( efficiency ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      capacity = fixedToFloat( stream->readInt( 32 ) );
      rechargeRate = fixedToFloat( stream->readInt( 32 ) );
      defBC = fixedToFloat( stream->readInt( 32 ) );
      efficiency = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

// newArmor's row, 0x160 bytes. Only the two capability columns the armour binder reads
// are named; the bytes between are Info1 / Info2's and the creator's.
// One armorInfoSpecial row: the armour's answer to one projectile type.
struct SSArmorSpecialRow
{
   float shrug;        // armorInfoSpecial argv[2]
   float effective;    // armorInfoSpecial argv[3]
   Int32 projectileId; // armorInfoSpecial argv[1]
};

class ArmorDefinition : public MountableDefinition
{
public:
   // The three damage classes' columns, in newArmor's argv order 3..8.  The shrug names are datarmor.cs's
   // (Con_shrug, Elec_shrug, Thrm_shrug); the "effective" column of each class is named by pairing with
   // armorInfoSpecial's shrug / effective; no reader recovered.
   float concussiveShrug;        // newArmor argv[3]
   float concussiveEffective;    // newArmor argv[6]
   UInt8 reservedAfterConcussive[ 4 ];           // not written by newArmor
   float electricalShrug;        // newArmor argv[4]
   float electricalEffective;    // newArmor argv[7]
   UInt8 reservedAfterElectrical[ 4 ];           // not written by newArmor
   float thermalShrug;           // newArmor argv[5]
   float thermalEffective;       // newArmor argv[8]
   UInt8 reservedAfterThermal[ 4 ];           // not written by newArmor
   SSArmorSpecialRow specialRows[ 10 ];   // armorInfoSpecial rows, 12 bytes each (the loader does not bound the index)
   Int32 specialRowCount;        // rows armorInfoSpecial has appended; newArmor clears it
   float queryValue;  // read for the vehicle state query
   float balanceRate;    // hit points per second moved from the fullest entry into the emptiest; the binder's is "this is positive"
   float repairRate;     // hit points per second repaired on the emptiest entry; the binder's is "this is positive"
#if STARSIEGE_VERSION >= 1004
   // 0x0040ef54 / 0x0040efc0: only the last three columns go over the wire.
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( queryValue ), 32 );
      stream->writeInt( floatToFixed( balanceRate ), 32 );
      stream->writeInt( floatToFixed( repairRate ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      queryValue = fixedToFloat( stream->readInt( 32 ) );
      balanceRate = fixedToFloat( stream->readInt( 32 ) );
      repairRate = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};


// newEngine's row (built by findOrCreateVehicleAllowEntry; the same head constructor).  The script row
// is newEngine( 139, 6000, 7000, 1.00 ): the three columns take 6000, 7000 and 1.0.
class EngineDefinition : public MountableDefinition
{
public:
   float speedFactor;        // argv[2] -- the factor of rate04 (recomputeSubsystemRateLimits)
   float accelSteeringFactor;        // argv[3] -- the factor of rate0c, rate10 and rate14
   float lossLerpBC;     // argv[4] -- the load lerp target of updateSteeringLocomotion's rate
#if STARSIEGE_VERSION >= 1004
   // 0x00411da4 / 0x00411e10
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( speedFactor ), 32 );
      stream->writeInt( floatToFixed( accelSteeringFactor ), 32 );
      stream->writeInt( floatToFixed( lossLerpBC ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      speedFactor = fixedToFloat( stream->readInt( 32 ) );
      accelSteeringFactor = fixedToFloat( stream->readInt( 32 ) );
      lossLerpBC = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};


inline float SSSubsystemRateRecord::accelerationAt( float speed ) const
{
   if( typeEntry == 0 )
      return 0.0f;
   float load = ( speed > 0.0f ? speed : -speed ) * inverseRate;
   float blend = ( 1.0f - load ) + load * typeEntry->lossLerpBC;
   return ( component->curHits * invMaxHits + 1.0f ) * blend * 0.5f * posAccelRate;
}

// The Herc throttle controller's rate: the same lerp as accelerationAt, with no null check on the component and
// the acceleration or the braking rate chosen by the caller.
inline float SSSubsystemRateRecord::engineRate( float speed, bool accelRate ) const
{
   if( typeEntry == 0 )
      return 0.0f;
   const float load = ( speed > 0.0f ? speed : -speed ) * inverseRate;
   const float lossFactor = ( 1.0f - load ) + load * typeEntry->lossLerpBC;
   return ( component->curHits * invMaxHits + 1.0f ) * lossFactor * 0.5f * ( accelRate ? posAccelRate : negAccelRate );
}

//---------------------------------------------------------------------------------------------
// The component rows the creator arms extend MountableDefinition with. Each is one registry's row
// (the registry address is in ssDatPlugin.cpp); the columns are the creator's float stores, named
// by offset where no reader of them has been recovered.
//---------------------------------------------------------------------------------------------
class ECMDefinition : public MountableDefinition
{
public:
   float radius;   // the half-extent of the box the ECM scan queries around the position
   float strength; // the chance at the centre that a radar-homing missile inside the radius loses its target
   float drainRate;    // the `rate` the enable arm hands Reactor::addCallbackEntry: drawn per second from the reactor while the ECM is on
   float queryValue;   // what the vehicle state query returns for the ECM
#if STARSIEGE_VERSION >= 1004
   // 0x00410520 / 0x004105ac
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( radius ), 32 );
      stream->writeInt( floatToFixed( strength ), 32 );
      stream->writeInt( floatToFixed( drainRate ), 32 );
      stream->writeInt( floatToFixed( queryValue ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      radius = fixedToFloat( stream->readInt( 32 ) );
      strength = fixedToFloat( stream->readInt( 32 ) );
      drainRate = fixedToFloat( stream->readInt( 32 ) );
      queryValue = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class ThermalDiffuserDefinition : public MountableDefinition
{
public:
   float radius;   // as ECMDefinition::radius, for heat-homing missiles
   float strength; // as ECMDefinition::strength
   float drainRate;    // as ECMDefinition::drainRate: the shared enable body reads it at the same displacement
   float queryValue;   // what the vehicle state query returns for the thermal row
#if STARSIEGE_VERSION >= 1004
   // 0x00410af8 / 0x00410b84
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( radius ), 32 );
      stream->writeInt( floatToFixed( strength ), 32 );
      stream->writeInt( floatToFixed( drainRate ), 32 );
      stream->writeInt( floatToFixed( queryValue ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      radius = fixedToFloat( stream->readInt( 32 ) );
      strength = fixedToFloat( stream->readInt( 32 ) );
      drainRate = fixedToFloat( stream->readInt( 32 ) );
      queryValue = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class CloakDefinition : public MountableDefinition
{
public:
   float drainLimit;   // newCloak arg 2 / 100. setEffectFlagAndPlay's drain rate rises once the cloak record's bound mass exceeds it
   float defB8; float defBC;
   float dropRollLevel;   // newCloak argv[5]. The health fraction at or below which the cloak tick rolls to drop the cloak
   float rollScale;    // newCloak argv[6]. The cloak binder stores its reciprocal as invRollScale, 1.0e8f when it is not positive
#if STARSIEGE_VERSION >= 1004
   // 0x0041196c / 0x00411a14
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( drainLimit ), 32 );
      stream->writeInt( floatToFixed( defB8 ), 32 );
      stream->writeInt( floatToFixed( defBC ), 32 );
      stream->writeInt( floatToFixed( dropRollLevel ), 32 );
      stream->writeInt( floatToFixed( rollScale ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      drainLimit = fixedToFloat( stream->readInt( 32 ) );
      defB8 = fixedToFloat( stream->readInt( 32 ) );
      defBC = fixedToFloat( stream->readInt( 32 ) );
      dropRollLevel = fixedToFloat( stream->readInt( 32 ) );
      rollScale = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

// The sensor row newSensor builds (0x118 B, ssDatPlugin.cpp Cmd_newSensor / Cmd_sensorMode): the range
// factor, then the
// active and the passive mode row, 12 floats each; the second float of a row (SS_SENSOR_MODE_RANGE_INDEX) is its range.
#define SS_SENSOR_MODE_RANGE_INDEX 1
struct SSSensorModeRow
{
   float values[ 12 ];
};
class SensorDefinition : public MountableDefinition
{
public:
   float           rangeFactor;
   SSSensorModeRow modes[ 2 ];   // active, passive
#if STARSIEGE_VERSION >= 1004
   // 0x00552fdc / 0x005532f0: the range factor, then both mode rows column by column, unrolled
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( rangeFactor ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 0 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 1 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 2 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 3 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 4 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 5 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 6 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 7 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 8 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 9 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 10 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 0 ].values[ 11 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 0 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 1 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 2 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 3 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 4 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 5 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 6 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 7 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 8 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 9 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 10 ] ), 32 );
      stream->writeInt( floatToFixed( modes[ 1 ].values[ 11 ] ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      rangeFactor = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 0 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 1 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 2 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 3 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 4 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 5 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 6 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 7 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 8 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 9 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 10 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 0 ].values[ 11 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 0 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 1 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 2 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 3 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 4 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 5 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 6 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 7 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 8 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 9 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 10 ] = fixedToFloat( stream->readInt( 32 ) );
      modes[ 1 ].values[ 11 ] = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class ShieldModulatorDefinition : public MountableDefinition
{
public:
   float defB4;
#if STARSIEGE_VERSION >= 1004
   // 0x00469d0c / 0x00469d38
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( defB4 ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      defB4 = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class ShieldAmplifierDefinition : public MountableDefinition
{
public:
   float defB4;
#if STARSIEGE_VERSION >= 1004
   // 0x00469c5c / 0x00469c88
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( defB4 ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      defB4 = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class CapacitorDefinition : public MountableDefinition
{
public:
   float capacity;       // newCapacitor argv[3]. The binder seeds the record's level with it and pushes it as the drain cap; the clamp bounds the level by it times the entry's health
   float rechargeRate;   // newCapacitor argv[4].  The `rate` the binder pushes to Reactor::addCallbackEntry
   float overdrawDamageChance;   // newCapacitor argv[5]. SSScaledRecord::drawFromSubsystemReserve damages the vehicle when a unit-interval roll is below it
#if STARSIEGE_VERSION >= 1004
   // 0x0040fe60 / 0x0040fecc
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( capacity ), 32 );
      stream->writeInt( floatToFixed( rechargeRate ), 32 );
      stream->writeInt( floatToFixed( overdrawDamageChance ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      capacity = fixedToFloat( stream->readInt( 32 ) );
      rechargeRate = fixedToFloat( stream->readInt( 32 ) );
      overdrawDamageChance = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

// The computer's row: the 0xcc-byte record built by newComputer from <zoom> <scan range> <lead>
// <labels> <closest> <auto>. The last four are health-fraction thresholds: a 't' column stores 0.0f (any live computer qualifies) and an
// 'f' column stores 2.0f (never), and the computer record's gates compare the entry's health fraction against them.
class ComputerDefinition : public MountableDefinition
{
public:
   float zoom;               // argv[3], kept within 0..1 (the arm abandons otherwise, /)
   float scanRange;          // argv[4]
   float leadThreshold;      // argv[5]; read by the aim reticle's lead gate
   float labelsThreshold;    // argv[6]; read by the name-tag gate
   float closestThreshold;   // argv[7] ("targetClosest"): gate
   float autoThreshold;      // argv[8]: gate (ssSSHasSufficientCharge)
#if STARSIEGE_VERSION >= 1004
   // 0x0040f930 / 0x0040f9f8
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( zoom ), 32 );
      stream->writeInt( floatToFixed( scanRange ), 32 );
      stream->writeInt( floatToFixed( leadThreshold ), 32 );
      stream->writeInt( floatToFixed( labelsThreshold ), 32 );
      stream->writeInt( floatToFixed( closestThreshold ), 32 );
      stream->writeInt( floatToFixed( autoThreshold ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      zoom = fixedToFloat( stream->readInt( 32 ) );
      scanRange = fixedToFloat( stream->readInt( 32 ) );
      leadThreshold = fixedToFloat( stream->readInt( 32 ) );
      labelsThreshold = fixedToFloat( stream->readInt( 32 ) );
      closestThreshold = fixedToFloat( stream->readInt( 32 ) );
      autoThreshold = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class BoosterDefinition : public MountableDefinition
{
public:
   float performanceScale;   // newBooster argv[3].  SSTurbineBoostRecord::locoSubsystemPerformanceFactor scales its excess over 1.0f by the booster entry's health fraction
   float capacity;           // argv[4]. The binder seeds the record's charge with it and pushes it as the drain cap; the level-over-capacity gauge divides by it
   float drainRate;          // argv[5]. The charge spent per second while the booster is active
   float rechargeRate;       // argv[6].  The `rate` the binder pushes to Reactor::addCallbackEntry
#if STARSIEGE_VERSION >= 1004
   // 0x0040f4cc / 0x0040f558
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( performanceScale ), 32 );
      stream->writeInt( floatToFixed( capacity ), 32 );
      stream->writeInt( floatToFixed( drainRate ), 32 );
      stream->writeInt( floatToFixed( rechargeRate ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      performanceScale = fixedToFloat( stream->readInt( 32 ) );
      capacity = fixedToFloat( stream->readInt( 32 ) );
      drainRate = fixedToFloat( stream->readInt( 32 ) );
      rechargeRate = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};

class RepairModDefinition : public MountableDefinition
{
public:
   float repairRate;   // newRepair argv[3]. The nano repair tick multiplies it by the elapsed time and the entry's health fraction to get the amount repaired
   float drainRate;    // newRepair argv[4]. The `rate` the binder pushes to Reactor::addCallbackEntry
#if STARSIEGE_VERSION >= 1004
   // 0x00410f10 / 0x00410f5c
   void pack( UInt32, BitStream *stream )
   {
      stream->writeInt( floatToFixed( repairRate ), 32 );
      stream->writeInt( floatToFixed( drainRate ), 32 );
   }
   void unpack( UInt32, BitStream *stream )
   {
      repairRate = fixedToFloat( stream->readInt( 32 ) );
      drainRate = fixedToFloat( stream->readInt( 32 ) );
   }
#endif
};


// The three registries (engine, reactor and battery):
// VectorPtr<row *>, count, array. Wiring the battery (con_allowVehicle's newBattery case,
// applyLoadoutSlotByCode's 0x4000 arm) adds its capacity to the reactor block, which moves every
// charge and drain this record computes.
extern VectorPtr<ReactorDefinition *> gSsReactorTypeRows;
extern VectorPtr<BatteryDefinition *> gSsBatteryTypeRows;
extern VectorPtr<EngineDefinition *>     gSsEngineRegistry;


//---------------------------------------------------------------------------------------------
// The failure ticker -- embedded.
// A fixed-period timer whose "fired" events queue up in a shift register rather than a count.  The
// Turret's record (it constructs one with a period of 1.0f) is its second user.
// It is Core/inc/timer.h's DeltaTimer (timer.cpp):
//
//      field      DeltaTimer
//      accum      elapsed
//      period     period
//      enabled    repeat  (bool, one byte under -a4)
//      pending    tripped
//
//      ssSubsystemTickerReset   DeltaTimer::DeltaTimer()
//      ssSubsystemTickerSet     DeltaTimer::set
//      ssSubsystemTickerClear   DeltaTimer::reset()
//      ssSubsystemTickerUpdate  DeltaTimer::update
//
// The record embeds the engine's class, so every operation on it runs the engine's code.
typedef DeltaTimer SSSubsystemFailureTicker;


//---------------------------------------------------------------------------------------------
// The record.
//---------------------------------------------------------------------------------------------
// The battery binding: a one-pointer object whose inline constructor nulls it.  The original
// state-block constructor builds it between the ticker and the drains vector, through its address.
class SSBatteryRef
{
public:
   const BatteryDefinition *row;   // the bound battery registry row, 0 when unbound
   SSBatteryRef() { row = 0; }
};

class Reactor
{
public:
   //---------------------------------------------------------------------------------------------
   // The drain entry, Reactor::Consumer (the original's type descriptor names Vector<Reactor::Consumer>),
   // 16 bytes: what addCallbackEntry appends and isSubsystemUsable spends. addCallbackEntry copies its
   // arguments into a 16-byte local and then four dwords of it into the array. The call site passes
   // cap = 0.0f, rate = 0.005f.
   struct Consumer
   {
      // The cap, in the same units as *level (not a rate): compared against *level, subtracted from
      // *level; the capacitor binder pushes type->defB4 here and seeds *level with the same value, and the
      // shield's setEnabledState pushes a scaled maximum.  0.0f is the sentinel for "no cap":
      // a capless entry draws its full rate every tick.
      float cap;

      // The rate per second, multiplied by the frame
      // delta isSubsystemUsable takes.
      float rate;

      // The key and the accumulator the drain fills. addCallbackEntry matches on it
      // and so does removeCallbackEntry; it is added to through,
      // so it is a float*.
      float *level;

      // An optional "was this drain satisfied" byte, written only when non-null: 1 when the tick met total
      // demand, 0 when it was rationed.  A byte; storing a bool through an Int32* would clobber three
      // neighbours.
      UInt8 *satisfied;
   };

   // The reactor's type-registry entry. Written by bindEntryAndPrecomputeRate_007637e4
   // out of the reactor registry (entries 0xc4 bytes each). NULL means "no reactor installed"
   // and every routine here early-outs on it, including the inlined copy in the vehicle code.
   const ReactorDefinition *type;

   // The stored charge, as a fraction of capacity() in [0,1]. Written by
   // the clamp, the battery rebind, the tick and the ghost unpack.
   float level;

   // Recharge enabled, a byte. Cleared by the constructor and by the tick's
   // early-out; tested by the tick. Its only writer outside this
   // cluster is the Herc's reactor-latch routine, which
   // mirrors ghost bit 0x40 into it (ssHercObject.cpp makes that store by raw offset).
   UInt8 rechargeEnabled;

   SSSubsystemFailureTicker ticker;

   // The battery's type-registry entry, or NULL, from a different registry than the reactor's: the
   // battery registry.  Written only by the entry binder it is passed to.
   // Its second capacity column is added to the reactor's to make the capacity.
   SSBatteryRef battery;

   // The installed reactor component, or NULL: the slot's damage entry, at its base.  Written from
   // applyLoadoutSlotByCode's component argument.  Its destroyed byte (queued) disables the whole
   // record; its current hits scale the recharge.
   const Damage::Component *component;

   // 1.0f / component->maxHits, guarded by `> 0.0f`.  Not written by the constructor: the tick
   // multiplies by it under a `component != 0` guard, and the binder is the only thing that sets both
   // together.
   float invMaxHits;

   // The drain list. Constructed with block size 5; destroyed by
   // ~Vehicle (the delete flag's bit 0
   // clear means "embedded member, do not operator delete").
   Vector<Reactor::Consumer> drains;

   // A one-shot latch, cleared by the constructor.  Read and set to 1 after an inlined copy of the
   // tick's own early-out test.  What it gates is not recovered.
   // The inlined disabled test: no component bound, or the bound entry's queued byte set (the original
   // copies re-read it).
   bool isDisabled() const { return component == 0 || component->queued != 0; }
   // The bound component's remaining hits as a fraction of its maximum, 0 with none bound (HudMtrRadar::onRender).
   float scaledComponentHits() const { return component ? component->curHits * invMaxHits : 0.0f; }
   UInt8 destroyedAnnounced;

   // unpackOptionalIntField.  The ghost reader of the charge level: one
   // optional 7-bit sample blended in, level = level * 0.7f + clamp( n / 126.0f, 0, 1 ) * 0.3f.
   // Called from Vehicle::unpackUpdate with the GhostManager; it and the create flag are
   // never read. Defined in ssVehicleGhost.cpp beside its caller.
   void unpackOptionalIntField( Net::GhostManager *gm, BitStream *bs, bool create );

   // packChargeLevelIfFlagged.  The ghost writer of the charge level, the mirror of
   // the reader above: one flag ( mask & 0x40 ), then 7 bits of ( Int32 )( level fraction * 126.0f +
   // 0.5f ) when it is set. Returns 0 (the mask bits it leaves dirty). The GhostManager is passed and
   // never read. Called from Vehicle::packUpdate. Defined in ssVehicleGhost.cpp.
   UInt32 packChargeLevelIfFlagged( Net::GhostManager *gm, UInt32 mask, BitStream *bs );

   // capacity = reactor->defB8 + (battery ? battery->defB4 : 0.0f), or 0.0f with no
   // reactor; it returns a float on the x87 stack and seven call sites consume it.
   float capacity() const;

   // The reactor entry binder, reached from applyLoadoutSlotByCode's reactor arm with ( the reactor
   // record, the item code, the vehicle's damage entry ).
   void bindReactorEntry( Int32 key, const Damage::Component *entry );

   // The constructor (the original Reactor, 0x3c B; the Vehicle embeds one and the Turret one).
   // Its drain Vector is destroyed with the member.
   Reactor();
   void addCallbackEntry( float *level, UInt8 *satisfied,
                         float cap, float rate );
   void removeCallbackEntry( float *level );
   float levelFraction() const;
   void setLevelClamped( float value );
   bool consumeFailureTickIfDue();
   void bindBatteryBlock( Int32 key );
   float totalDrainRate() const;
};


//---------------------------------------------------------------------------------------------
// The routines
//---------------------------------------------------------------------------------------------


// The stored fraction, or 0.0f when there is no reactor or the capacity is zero;
// nothing is scaled, it returns the stored value verbatim.

// level = clamp(v, 0, 1).

// Upsert keyed on `level`. cap and rate are the two stack arguments, in original
// order: cap first, rate second.

// Erase the first entry whose `level` matches. A no-op when there is no match.

// Pop one queued failure tick, if the charge is under 0.25f.

// The ticker's methods are DeltaTimer's (ctor, set(period, repeat, startScale),
// reset(), update(dt)); the queue is popped by DeltaTimer's inline `operator
// bool()`, which shifts the queue right and returns the old bit 0.

// The per-tick charge/spend pass. Also declared in ssVehicleTick.h as
// `bool isSubsystemUsable( void *ctx, float delta );` and called from ssVehicleTick.cpp; the
// definition is in ssSubsystemState.cpp. The `void *` is kept so the declarations are one symbol.
bool  isSubsystemUsable( void *ctx, float delta );

// The sum of the drain list's rates. No caller in the image (no xref,
// code or data).

// The battery binder (applyLoadoutSlotByCode's battery arm): rebind the battery by
// key and rescale `level` so the absolute charge is kept, clamped to 1.0f.


// Find-or-create by id in the reactor / battery registry; a new row is
// constructed and appended, and its id is the caller's to write.
ReactorDefinition *findOrCreateReactorTypeRow( Int32 key );
BatteryDefinition *findOrCreateBatteryTypeRow( Int32 key );

#endif
