#ifndef _SSDATPLUGIN_H_
#define _SSDATPLUGIN_H_

//
// datPlugin.h -- the records the DatPlugin console commands build (weapon type, turret, formation, component rows)
// and their registries.  The DatPlugin class itself is in ssDatPluginInline.h; see there for the layout notes.
//
#include <types.h>
#include <string.h>
#include <tVector.h>
#include <m_point.h>
#include <ssSubsystemState.h>
#include <ssVehicleMountRows.h>

class SSWeaponTypeDefinition;
class SSTurretDefinition;
struct SSComponent;                // ssLoadout.h

//=============================================================================================
// Every layout is read from the writes of the original arm that builds it (the addresses are in
// ssDatPlugin.cpp next to each store) and sized by the arm's operator new. The component rows extend
// MountableDefinition (ssSubsystemState.h), the 0xb4-byte head every creator's constructor makes with the same
// two byte stores (the first = 0, the second = 1).
//=============================================================================================

// The vehicle definition's component and configuration rows (ComponentDefinition / ConfigurationDefinition) are in
// ssVehicleDefClasses.h with the definition classes that own the Vectors.

//---------------------------------------------------------------------------------------------
// The turret definition, 0x40 bytes (newTurret `push 0x40`).  The hard point Vector at
// The vector is built first (Vector<HardPointDefinition>'s constructor), then two members
// and a flag are cleared; the rest is not.  The record sits in the turret registry
// and DatPlugin's turret slot; newHardPoint appends to the Vector through the hard-point slot.
//---------------------------------------------------------------------------------------------
class SSTurretDefinition
{
public:
   Int32  turretId;                   // newTurret's _atol(argv[1]); the registry scan compares it
   Int32  idTag;
   char  *shapeName;             // strnew(turretBase arg 2); the constructor clears it
   char  *hulkName;              // strnew(arg 3); cleared by the constructor
   float  xSection;              // (float) _atol(arg 4) -- an integer read, not atof
   float  activeDistance;
   float  turretVelocity;
   float  checkFrequency;
   Int32  teamMask;              // arg 8 is a team index 0..3 -> 1 << index (a byte), else 0
   char  *fireNet;               // turretAI's strnew(arg 1); cleared by the constructor
   Int32  mountCount;              // _atol( arg 9 ); Turret walks its weapon-array mounts to this count (shapeFlagsChanged, startPendingMountEffects)
   UInt8  reArmable;
   Vector<HardPointDefinition> hardPoints;   // Vector<HardPointDefinition>, block size 5

   SSTurretDefinition()
   {
      shapeName = 0;
      hulkName = 0;
      fireNet = 0;
   }
};

//---------------------------------------------------------------------------------------------
// The weapon type, 0x17c bytes (newWeapon `push 0x17c`), the record findGlobalTypeById
// returns.  The constructor
// (inline in the arm) builds the three shot rows with their element constructor (a bare
// `ret`) through vector_new, THEN memsets the whole record to zero and sets the permission byte.
// Offsets are the arms' own stores; ssWeaponDefs.cpp's ssWeaponFillRecord documents the same
// columns from the stand-in side.
//---------------------------------------------------------------------------------------------
struct SSWeaponShot                // 16 bytes: a muzzle offset and the delay before the shot
{
   Point3F offset;
   float delay;
   SSWeaponShot() {}
};

class SSWeaponTypeDefinition
{
public:
   Int32 weaponId;                     // newWeapon's _atol(argv[1])
   Int32 techLevel;                   // weaponInfo2 arg 1 (tech level)
   float combatValue;
   float mass;
   char  smallBmp[ 32 ];
   char  smallDisabledBmp[ 32 ];           // weaponInfo1 arg 4
   char  largeBmp[ 32 ];           // weaponInfo1 arg 5
   char  largeDisabledBmp[ 32 ];           // weaponInfo1 arg 6
   Int32 optionalInfo;                  // newWeapon: 0, then _atol(arg 7) when argc == 8
   Int32 classMask;              // newWeapon arg 6: 7 by default, C 1, H 2, X 4, A 7
   Int32 fireSound;
   Int32 shortNameTag;
   Int32 longNameTag;
   Int32 sizeClass;              // newWeapon arg 3: S 0, M 1, L 2, else 3
   Int32 projectileId;               // weaponAmmo / weaponEnergy arg 1
   char  modelName[ 32 ];          // newWeapon arg 2 ("internal" -> empty)
   float valueCC;
   float refireDelay;
   bool  usesAmmo;
   UInt8 hasChargeTime;
   UInt8 chargeFlagD6;             // weaponGeneral arg 3 starts with T
   bool  generalOptionFlag;                   // weaponGeneral: 0 for arg 4 starting with F, else 1
   UInt8 hasMuzzle;
   char  muzzleA[ 32 ];       // weaponMuzzle arg 1 ("none" -> empty)
   char  muzzleB[ 32 ];
   UInt8 muzzleFlag;           // weaponMuzzle arg 3 starts with T
   float muzzleColour[ 3 ];     // weaponMuzzle args 4..6, each x 1/255
   float muzzleScale;
   float chargeTime;
   Int32 startingAmmo;
   Int32 ammoCapacity;
   Int32 ammoPerShot;
   float energyLimit;
   float energyExtra;
   Int32 shotCount;             // how many weaponShot rows are filled (at most 3)
   SSWeaponShot shots[ 3 ];     // weaponShot rows
   bool  allowed;               // 1 on construction; allowWeapon writes it

   SSWeaponTypeDefinition()
   {
      memset( this, 0, 0x17c );
      allowed = 1;
   }
};

//---------------------------------------------------------------------------------------------
// The registries and finders of the creators above.  Each finder is one original function: the
// registry scan by id, else a new row appended (the head constructor's two byte stores run in the
// arm's operator new).  The id is the caller's to write.
//---------------------------------------------------------------------------------------------
extern VectorPtr<SSTurretDefinition*> gSsTurretDefinitions;
extern VectorPtr<SSWeaponTypeDefinition*> gSsWeaponTypes;
extern VectorPtr<ECMDefinition*>       gSsEcmRegistry;
extern VectorPtr<BoosterDefinition*>   gSsBoosterRegistry;
extern VectorPtr<CapacitorDefinition*> gSsCapacitorRegistry;
extern VectorPtr<ThermalDiffuserDefinition*>   gSsThermalRows;
extern VectorPtr<RepairModDefinition*>    gSsRepairRows;
extern VectorPtr<CloakDefinition*>     gSsCloakRows;
extern VectorPtr<ShieldModulatorDefinition*> gSsModulatorRows;
extern VectorPtr<ShieldAmplifierDefinition*> gSsAmplifierRows;

ThermalDiffuserDefinition       *findOrCreateThermalTypeRow( Int32 key );
RepairModDefinition        *findOrCreateRepairTypeRow( Int32 key );
CloakDefinition         *findOrCreateCloakTypeRow( Int32 key );
SSTurretDefinition     *findTurretDefinition( Int32 key );
SSWeaponTypeDefinition *findGlobalTypeById( Int32 typeId );                             // findGlobalTypeById over gSsWeaponTypes; returns an SSWeaponTypeDefinition
Int32                   findWeaponIdByShortNameTag( Int32 shortNameTag );             // over gSsWeaponTypes: the weapon id, 0 on a miss

#endif // _SSDATPLUGIN_H_
