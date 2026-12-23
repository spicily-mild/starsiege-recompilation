#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them
#include <ssAngles.h>
#include <simAction.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>
#include <simTagDictionary.h>
#include <ssDatPluginInline.h>
#include <ssSquadOrder.h>
#include <ssTeamRelation.h>
#include <ssShieldBinding.h>
#include <ssProjectileDefinitionStore.h>
#include <ssVehicleDefInline.h>
#include <ssMissionBriefState.h>
#include <applyLoadoutSlot.h>
#include <ssMountNode.h>

#if STARSIEGE_VERSION >= 1004
// Set while the game executes its own data scripts (exec("console.cs") at start-up, exec("datLoad.cs")
// on the host and main-menu screens): only then do the definition commands run, and only then may a
// row already defined be defined again.
bool gDatScriptsLoading = false;
#endif
DatPlugin *gDatPlugin = 0;

//---------------------------------------------------------------------------------------------
//---------------------------------------------------------------------------------------------
Int32 damageFindComponentCode( const char *name );

// gSsWeaponTypes (ssHercInit.cpp), gSsArmorRegistry (ssArmorSubsystem.cpp), gSsBoosterRegistry (ssTurbineBoostSubsystem.cpp),
// gSsComputerRegistry (ssComputerSubsystem.cpp), gSsCapacitorRegistry (ssCapacitorSubsystem.cpp), gSsEcmRegistry (ssEcmSubsystem.cpp),
// gSsThermalRows (ssThermalSubsystem.cpp) and gSsRepairRows (ssNanoRepairRecord.cpp) are statics of the modules that own their addresses.
// gSsTurretDefinitions is defined in turret.cpp: the original Turret registration initialiser constructs it.


namespace
{

   // The keyword argument of allowVehicle / allowComponent / allowWeapon, in the order stricmp tests
   // them (0: not a keyword, the argument is an id).
   enum VehicleAllowKeyword
   {
      VehicleAllowAll = 1,        // "all"
      VehicleAllowTanks,          // "all_tanks"
      VehicleAllowHercs,          // "all_hercs"
      VehicleAllowHuman,          // "all_human"
      VehicleAllowCybrid,         // "all_cybrid"
      VehicleAllowDisplay = 0x14  // "display"
   };

   enum ComponentAllowKeyword
   {
      ComponentAllowAll = 1,        // "all"
      ComponentAllowCommon,         // "all_common"
      ComponentAllowAlien,          // "all_alien"
      ComponentAllowHuman,          // "all_human"
      ComponentAllowCybrid,         // "all_cybrid"
      ComponentAllowDisplay = 0x14  // "display"
   };

   enum WeaponAllowKeyword
   {
      WeaponAllowAll = 1,        // "all"
      WeaponAllowCommon,         // "all_common"
      WeaponAllowAlien,          // "all_alien"
      WeaponAllowHuman,          // "all_human"
      WeaponAllowCybrid,         // "all_cybrid"
      WeaponAllowAmmo,           // "all_ammo"
      WeaponAllowEnergy,         // "all_energy"
      WeaponAllowLocking,        // "all_locking"
      WeaponAllowDisplay = 0x14  // "display"
   };

   // The turret's team index 0..3 as the bit 1 << index, else 0 (turretBase).
   inline UInt8 datTeamBit( Int32 team )
   {
      return ( team >= 0 && team < 4 ) ? (UInt8) ( 1 << team ) : 0;
   }

   inline void datSetPoint( float *v, float x, float y, float z )   // the Point3F member assignment the arms expand in line
   {
      v[ 0 ] = x;
      v[ 1 ] = y;
      v[ 2 ] = z;
   }
}

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
extern VectorPtr<ShieldDefinition *> gSsShieldTypeRows;
extern VectorPtr<MountableDefinition *> gSsSensorRegistry;
extern VectorPtr<ArmorDefinition *> gSsArmorRegistry;
extern VectorPtr<VehicleDefinition *> gSsHercDefinitions;
extern SSFormationTable gSSFormations;
extern "C" void *armorFindOrCreate( Int32 key );
extern "C" void *ssSensorFindOrCreate( Int32 key );
extern "C" void *ssComputerFindOrCreate( Int32 key );
void registerOrReplaceEntry( Int32 key, SSComponent *entry, SimManager *manager );
extern "C" Int32  ssComponentEntryCount( void );
extern "C" Int32  ssComponentEntryKey( Int32 index );
extern "C" UInt32 ssComponentEntryTechMask( Int32 index );
extern "C" Int32  ssComponentEntryTag( Int32 index );
extern "C" bool *ssComponentEntryAllowedByte( Int32 index );
Int32 weaponTypeRecordCount();
extern "C" Int32  ssWeaponTypeIndexById( Int32 typeId );
extern "C" Int32  ssWeaponTypeKey( Int32 index );
extern "C" UInt32 ssWeaponTypeClassMask( Int32 index );
extern "C" Int32  ssWeaponTypeTag( Int32 index );
extern "C" UInt8  ssWeaponTypeAmmoFlag( Int32 index );
extern "C" UInt8  ssWeaponTypeLockFlag( Int32 index );
extern "C" bool *ssWeaponTypeAllowedByte( Int32 index );
SSComponent *findRegistryEntryByKey( Int32 key );
extern VectorPtr<void *> gSsTankDefinitions;
extern VectorPtr<void *> gSsFlyerDefinitions;

#define DAT_DEG_TO_RAD SS_DEG_TO_RAD


// The minimum of two operands taken through references, as the projectile arms' clamp does.
template<class T> inline const T &dpMin( const T &a, const T &b ) { return a < b ? a : b; }

//@WRITTEN 0x00411150 DatPlugin::DatPlugin
DatPlugin::DatPlugin()
{
   gDatPlugin = this;
   m_curHerc = 0;
   m_curWeapon = 0;
   m_curReactor = 0;
   m_curSensor = 0;
   m_curShield = 0;
   m_curArmor = 0;
   m_curHardVec = 0;
   m_curMountVec = 0;
   m_curTurret = 0;
   m_curEntry = 0;
   m_curVehicle = 0;
   m_curFlyer = 0;
}

// Prints the "you called it like this" line of the inventory and salvage commands: the command
// name and up to three arguments; any other argc prints nothing.
//@WRITTEN 0x004111a8 DatPlugin::printArgsJoined
void DatPlugin::printArgsJoined( int argc, const char *argv[] )
{
   switch( argc )
   {
      case 1:
         Console->printf( "%s", argv[ 0 ] );
         break;
      case 2:
         Console->printf( "%s(%s);", argv[ 0 ], argv[ 1 ] );
         break;
      case 3:
         Console->printf( "%s(%s, %s);", argv[ 0 ], argv[ 1 ], argv[ 2 ] );
         break;
      case 4:
         Console->printf( "%s(%s, %s, %s);", argv[ 0 ], argv[ 1 ], argv[ 2 ], argv[ 3 ] );
         break;
   }
}

// Registers every command on the plugin's console, with the plugin as the owner.
//@WRITTEN 0x0041122c DatPlugin::init
void DatPlugin::init()
{
   console->addCommand( Cmd_defaultWeapons, "defaultWeapons", this );
   console->addCommand( Cmd_defaultMountables, "defaultMountables", this );
   console->addCommand( Cmd_newHerc, "newHerc", this );
   console->addCommand( Cmd_hercBase, "hercBase", this );
   console->addCommand( Cmd_hercPos, "hercPos", this );
   console->addCommand( Cmd_hercRot, "hercRot", this );
   console->addCommand( Cmd_hercAnim, "hercAnim", this );
   console->addCommand( Cmd_hercFootprint, "hercFootprint", this );
   console->addCommand( Cmd_hercCpit, "hercCpit", this );
   console->addCommand( Cmd_hercColl, "hercColl", this );
   console->addCommand( Cmd_hercAI, "hercAI", this );
   console->addCommand( Cmd_vehiclePilotable, "vehiclePilotable", this );
   console->addCommand( Cmd_newTank, "newTank", this );
   console->addCommand( Cmd_TankBase, "TankBase", this );
   console->addCommand( Cmd_TankPos, "TankPos", this );
   console->addCommand( Cmd_TankRot, "TankRot", this );
   console->addCommand( Cmd_TankCpit, "TankCpit", this );
   console->addCommand( Cmd_TankColl, "TankColl", this );
   console->addCommand( Cmd_tankAnim, "tankAnim", this );
   console->addCommand( Cmd_tankSound, "tankSound", this );
   console->addCommand( Cmd_tankSlide, "tankSlide", this );
   console->addCommand( Cmd_tankAI, "tankAI", this );
   console->addCommand( Cmd_vehicleArtillery, "vehicleArtillery", this );
   console->addCommand( Cmd_newDrone, "newDrone", this );
   console->addCommand( Cmd_droneBase, "droneBase", this );
   console->addCommand( Cmd_dronePos, "dronePos", this );
   console->addCommand( Cmd_droneRot, "droneRot", this );
   console->addCommand( Cmd_droneColl, "droneColl", this );
   console->addCommand( Cmd_droneAnim, "droneAnim", this );
   console->addCommand( Cmd_droneSound, "droneSound", this );
   console->addCommand( Cmd_droneSlide, "droneSlide", this );
   console->addCommand( Cmd_droneExplosion, "droneExplosion", this );
   console->addCommand( Cmd_newFlyer, "newFlyer", this );
   console->addCommand( Cmd_FlyerBase, "FlyerBase", this );
   console->addCommand( Cmd_FlyerPos, "FlyerPos", this );
   console->addCommand( Cmd_FlyerRot, "FlyerRot", this );
   console->addCommand( Cmd_FlyerCpit, "FlyerCpit", this );
   console->addCommand( Cmd_FlyerColl, "FlyerColl", this );
   console->addCommand( Cmd_FlyerExhaust, "FlyerExhaust", this );
   console->addCommand( Cmd_FlyerExhaustOffset, "FlyerExhaustOffset", this );
   console->addCommand( Cmd_FlyerAI, "FlyerAI", this );
   console->addCommand( Cmd_FlyerNav, "FlyerNav", this );
   console->addCommand( Cmd_FlyerSound, "FlyerSound", this );
   console->addCommand( Cmd_translucentCockpit, "translucentCockpit", this );
   console->addCommand( Cmd_newTurret, "newTurret", this );
   console->addCommand( Cmd_turretBase, "turretBase", this );
   console->addCommand( Cmd_turretAI, "turretAI", this );
   console->addCommand( Cmd_newHardPoint, "newHardPoint", this );
   console->addCommand( Cmd_newMountPoint, "newMountPoint", this );
   console->addCommand( Cmd_newHardPointExt, "newHardPointExt", this );
   console->addCommand( Cmd_hardPointSpecial, "hardPointSpecial", this );
   console->addCommand( Cmd_hardPointDamage, "hardPointDamage", this );
   console->addCommand( Cmd_newComponent, "newComponent", this );
   console->addCommand( Cmd_newConfiguration, "newConfiguration", this );
   console->addCommand( Cmd_newWeapon, "newWeapon", this );
   console->addCommand( Cmd_weaponInfo1, "weaponInfo1", this );
   console->addCommand( Cmd_weaponInfo2, "weaponInfo2", this );
   console->addCommand( Cmd_weaponMuzzle, "weaponMuzzle", this );
   console->addCommand( Cmd_weaponGeneral, "weaponGeneral", this );
   console->addCommand( Cmd_weaponShot, "weaponShot", this );
   console->addCommand( Cmd_weaponAmmo, "weaponAmmo", this );
   console->addCommand( Cmd_weaponEnergy, "weaponEnergy", this );
   console->addCommand( Cmd_newBullet, "newBullet", this );
   console->addCommand( Cmd_newMissile, "newMissile", this );
   console->addCommand( Cmd_newEnergy, "newEnergy", this );
   console->addCommand( Cmd_newBeam, "newBeam", this );
   console->addCommand( Cmd_newMine, "newMine", this );
   console->addCommand( Cmd_newBomb, "newBomb", this );
   console->addCommand( Cmd_newMountable, "newMountable", this );
   console->addCommand( Cmd_mountInfo1, "mountInfo1", this );
   console->addCommand( Cmd_mountInfo2, "mountInfo2", this );
   console->addCommand( Cmd_newEngine, "newEngine", this );
   console->addCommand( Cmd_engineInfo1, "engineInfo1", this );
   console->addCommand( Cmd_engineInfo2, "engineInfo2", this );
   console->addCommand( Cmd_newSensor, "newSensor", this );
   console->addCommand( Cmd_sensorInfo1, "sensorInfo1", this );
   console->addCommand( Cmd_sensorInfo2, "sensorInfo2", this );
   console->addCommand( Cmd_sensorMode, "sensorMode", this );
   console->addCommand( Cmd_newReactor, "newReactor", this );
   console->addCommand( Cmd_reactorInfo1, "reactorInfo1", this );
   console->addCommand( Cmd_reactorInfo2, "reactorInfo2", this );
   console->addCommand( Cmd_newShield, "newShield", this );
   console->addCommand( Cmd_shieldInfo1, "shieldInfo1", this );
   console->addCommand( Cmd_shieldInfo2, "shieldInfo2", this );
   console->addCommand( Cmd_newModulator, "newModulator", this );
   console->addCommand( Cmd_newAmplifier, "newAmplifier", this );
   console->addCommand( Cmd_newCapacitor, "newCapacitor", this );
   console->addCommand( Cmd_newComputer, "newComputer", this );
   console->addCommand( Cmd_newBooster, "newBooster", this );
   console->addCommand( Cmd_newRepair, "newRepair", this );
   console->addCommand( Cmd_newCloak, "newCloak", this );
   console->addCommand( Cmd_cloakInfo1, "cloakInfo1", this );
   console->addCommand( Cmd_cloakInfo2, "cloakInfo2", this );
   console->addCommand( Cmd_newArmor, "newArmor", this );
   console->addCommand( Cmd_armorInfo1, "armorInfo1", this );
   console->addCommand( Cmd_armorInfo2, "armorInfo2", this );
   console->addCommand( Cmd_armorInfoSpecial, "armorInfoSpecial", this );
   console->addCommand( Cmd_newECM, "newECM", this );
   console->addCommand( Cmd_newThermal, "newThermal", this );
   console->addCommand( Cmd_newBattery, "newBattery", this );
   console->addCommand( Cmd_newFormation, "newFormation", this );
   console->addCommand( Cmd_inventoryComponentSet, "inventoryComponentSet", this );
   console->addCommand( Cmd_inventoryComponentAdjust, "inventoryComponentAdjust", this );
   console->addCommand( Cmd_inventoryWeaponSet, "inventoryWeaponSet", this );
   console->addCommand( Cmd_inventoryWeaponAdjust, "inventoryWeaponAdjust", this );
   console->addCommand( Cmd_inventoryVehicleSet, "inventoryVehicleSet", this );
   console->addCommand( Cmd_inventoryVehicleAdjust, "inventoryVehicleAdjust", this );
   console->addCommand( Cmd_inventoryPilotSet, "inventoryPilotSet", this );
   console->addCommand( Cmd_inventoryList, "inventoryList", this );
   console->addCommand( Cmd_getPlanet, "getPlanet", this );
   console->addCommand( Cmd_addComponentToPlanetSalvage, "addComponentToPlanetSalvage", this );
   console->addCommand( Cmd_addWeaponToPlanetSalvage, "addWeaponToPlanetSalvage", this );
   console->addCommand( Cmd_addComponentToStashSalvage, "addComponentToStashSalvage", this );
   console->addCommand( Cmd_addWeaponToStashSalvage, "addWeaponToStashSalvage", this );
   console->addCommand( Cmd_allowVehicle, "allowVehicle", this );
   console->addCommand( Cmd_allowComponent, "allowComponent", this );
   console->addCommand( Cmd_allowWeapon, "allowWeapon", this );
}

//@WRITTEN 0x00411bcc getOrCreateProjectileDefinitionRecord
SSProjectileDefinitionRecord *getOrCreateProjectileDefinitionRecord(Int32 id)
{
   SSProjectileDefinitionRecord *record = findProjectileDefinitionRecord(id);
   if( !record ) {
      record = new SSProjectileDefinitionRecord;
      // Original continues through memset and the stores after allocation failure.
      memset(record,0,sizeof(*record));
      record->id = id;
      record->impactSoundId = -1;
      record->shieldImpactSoundId = -1;
      record->terrainImpactSoundId = -1;
      // increment performs count++ before resize and does not hide resize failure.
      gSsProjectileDefinitions.increment();
      gSsProjectileDefinitions.last() = record;
   }
   return record;
}

// Runs one console command by id.  An id with no arm, and an arm that falls out, returns NULL.
// Several ids share a handler (the tank and drone commands, the weaponInfo families).
//@WRITTEN 0x00411c58 DatPlugin::consoleCallback
const char *DatPlugin::consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] )
{
   switch( id )
   {
      //------------------------------------------------------------------ 104 newFormation
      // newFormation( <name>, ( x, y, heading ) x up to 10 ): the 0xc0-byte formation record
      // appended to the formation table gSSFormations -- this is the only copy of the arm
      // (name length test, the slot loop and its overflow message, the radians conversion).
      case Cmd_newFormation:
      {
         FormationDefinition rec;
         if( strlen( argv[ 1 ] ) > 0x1f )
         {
            Console->printf( "newFormation: formation name \"%s\" is too long, %d chars max", argv[ 1 ], 0x1f );
            break;
         }
         strcpy( rec.name, argv[ 1 ] );
         for( int k = 2, n = 0; k < argc; k += 3, n++ )
         {
            if( n < 10 )
            {
               rec.point[ n ] = Point3F( (float) atof( argv[ k ] ), (float) atof( argv[ k + 1 ] ), 0 );
               rec.heading[ n ] = (float) ( atof( argv[ k + 2 ] ) * SS_TWO_PI * ( 1.0L / 360.0L ) );
            }
            else
               Console->printf( "newFormation: formation \"%s\" has too many slots, %d max", argv[ 1 ], 10 );
         }
         gSSFormations.push_back( rec );
         break;
      }

      // The planet inventory commands share one shape: they need a loaded save game and the right
      // argument count (else they print the call and the usage line), then act on the campaign's
      // planet (-1 is the stash).  inventoryList prints its "no inventory" line for a missing
      // planet and then reads the table through the null pointer.
      case Cmd_inventoryComponentSet:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryComponentSet: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryComponentSet(planet, component, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryComponentSet(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->setComponentQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryComponentAdjust:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryComponentAdjust: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryComponentAdjust(planet, component, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryComponentAdjust(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->adjustComponentQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryWeaponSet:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryWeaponSet: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryWeaponSet(planet, weapon, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryWeaponSet(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->setWeaponQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryWeaponAdjust:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryWeaponAdjust: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryWeaponAdjust(planet, weapon, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryWeaponAdjust(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->adjustWeaponQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryVehicleSet:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryVehicleSet: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryVehicleSet(planet, vehicle, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryVehicleSet(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->setChassisQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryVehicleAdjust:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryVehicleAdjust: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryVehicleAdjust(planet, vehicle, amount)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet = 0;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryVehicleAdjust(%s, %s, %s): not a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            planet->adjustChassisQuota( atoi( argv[ 2 ] ), atoi( argv[ 3 ] ) );
         }
         break;

      case Cmd_inventoryPilotSet:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryPilotSet: no save game loaded" );
            break;
         }
         if( argc != 4 )
         {
            printArgsJoined( argc, argv );
            con->printf( "inventoryPilotSet(planet, pilot, available)" );
            break;
         }
         {
            SaveGame::Inventory *planet = 0;
            planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
            {
               con->printf( "inventoryPilotSet(%s, %s, %s): not stash or a valid planet", argv[ 1 ], argv[ 2 ], argv[ 3 ] );
               break;
            }
            Int32 pilotId = atoi( argv[ 2 ] );
            if( pilotId == 0 )
            {
               pilotId = gCampaignRoster.findRecordIdByName( argv[ 2 ] );
               if( pilotId == -1 )
               {
                  con->printf( "inventoryPilotSet: %s not the name of a pilot", argv[ 2 ] );
                  break;
               }
            }
            if( stricmp( argv[ 3 ], "true" ) == 0 )
               planet->setQuotaFlag( pilotId, 1 );
            else if( stricmp( argv[ 3 ], "false" ) == 0 )
               planet->setQuotaFlag( pilotId, 0 );
            else
               con->printf( "inventoryPilotSet: third parameter should be true/false" );
         }
         break;

      case Cmd_inventoryList:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "inventoryList: no save game loaded" );
            break;
         }
         if( argc != 3 )
         {
            con->printf( "inventoryList(planet, component/weapon/vehicle id)" );
            break;
         }
         {
            Int32 planetId = atoi( argv[ 1 ] );
            SaveGame::Inventory *planet;
            if( planetId == -1 )
               planet = &gCampaignRoster.stashVehicleQuota;
            else
               planet = gCampaignRoster.campaign->findPlanetByName( argv[ 1 ] );
            if( planet == 0 )
               con->printf( "inventoryList: no inventory, somehow" );           // no break: original falls on into the table reads with a null planet
            Int32 entry = atoi( argv[ 2 ] );
            if( entry < 0x400 )
               con->printf( "Component %d: %d", entry, planet->m_componentQuota[ entry ] );
            if( entry < 0x100 )
               con->printf( "Weapon %d: %d", entry, planet->m_weaponQuota[ entry ] );
            if( entry < 0x40 )
               con->printf( "Vehicle %d: %d", entry, planet->m_chassisQuota[ entry ] );
            if( entry < 0x20 )
               con->printf( "Pilot %d: %s", entry, planet->m_quotaFlags[ entry ] ? "true" : "false" );
         }
         break;
         break;

      // getPlanet(): the planet of the current mission brief, or NULL when no brief is loaded.
      case Cmd_getPlanet:
         if( gSsCurrentMissionBrief == 0 )
            break;
         return gSsCurrentMissionBrief->planet;

      case Cmd_addWeaponToPlanetSalvage:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "AddWeaponToSalvage: no save game loaded" );
            break;
         }
         if( argc != 3 )
         {
            printArgsJoined( argc, argv );
            con->printf( "AddWeaponToPlanetSalvage(weapon, amount)" );
            break;
         }
         gCampaignRoster.campaign->inventory.adjustWeaponQuota( atoi( argv[ 1 ] ), atoi( argv[ 2 ] ) );
         break;

      case Cmd_addComponentToPlanetSalvage:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "AddComponentToPlanetSalvage: no save game loaded" );
            break;
         }
         if( argc != 3 )
         {
            printArgsJoined( argc, argv );
            con->printf( "AddComponentToSalvage(component, amount)" );
            break;
         }
         gCampaignRoster.campaign->inventory.adjustComponentQuota( atoi( argv[ 1 ] ), atoi( argv[ 2 ] ) );
         break;

      case Cmd_addWeaponToStashSalvage:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "AddWeaponToStashSalvage: no save game loaded" );
            break;
         }
         if( argc != 3 )
         {
            printArgsJoined( argc, argv );
            con->printf( "AddWeaponToStashSalvage(weapon, amount)" );
            break;
         }
         gCampaignRoster.campaign->alternateInventory.adjustWeaponQuota( atoi( argv[ 1 ] ), atoi( argv[ 2 ] ) );
         break;

      case Cmd_addComponentToStashSalvage:
         if( gCampaignRoster.saveGameLoaded == 0 )
         {
            con->printf( "AddComponentToStashSalvage: no save game loaded" );
            break;
         }
         if( argc != 3 )
         {
            printArgsJoined( argc, argv );
            con->printf( "AddComponentToStashSalvage(component, amount)" );
            break;
         }
         gCampaignRoster.campaign->alternateInventory.adjustComponentQuota( atoi( argv[ 1 ] ), atoi( argv[ 2 ] ) );
         break;

      // defaultWeapons( <weapon type id> ... ): argument i lands in slot i - 1 of the current
      // definition's default weapon list, with no bound on the count.
      case Cmd_defaultWeapons:
      {
         for( int i = 1; i < argc; i++ )
            ( (VehicleDefinition *) m_curVehicle )->defaultWeapons[ i - 1 ] = (UInt8) atoi( argv[ i ] );
         break;
      }

      // defaultMountables( <mountable code> ... ): the same loop over the default mountable codes.
      case Cmd_defaultMountables:
      {
         for( int i = 1; i < argc; i++ )
            ( (VehicleDefinition *) m_curVehicle )->defaultMountables[ i - 1 ] = (UInt16) atoi( argv[ i ] );
         break;
      }

      // newTurret( <id> ): finds or creates the turret definition; it becomes the current turret and
      // its hard point list the current one, so newHardPoint then fills the turret's own list.
      case Cmd_newTurret:
      {
         if( argc != 2 )
         {
            con->printf( "newTurret: baseId" );
            break;
         }
         const Int32 key = atoi( argv[ 1 ] );
         SSTurretDefinition *turret = findTurretDefinition( key );
         if( turret == 0 )
         {
            turret = new SSTurretDefinition;
            turret->turretId = key;
            gSsTurretDefinitions.push_back( turret );
         }
         m_curTurret = turret;
         m_curHardVec = &turret->hardPoints;
         break;
      }

      //------------------------------------------------------------------ 45 turretBase
      // turretBase( idTag, shapeName, hulkName, xSection, activeDistance, turretVelocity,
      // checkFrequency, teamIndex, reArmable ), argc exactly 11.  The two names are strnew'd (a null argument
      // stays null); xSection is read with atoi and converted to float; the team index 0..3 becomes the bit 1 << index, else 0.
      case Cmd_turretBase:
      {
         if( m_curTurret == 0 )
         {
            con->printf( "Must use 'newTurret turretId' first" );
            break;
         }
         if( argc != 11 )
         {
            con->printf( "turretBase: idTag shapeName hulkName xSection activeDistance turretVelocity checkFrequency teamIndex reArmable" );
            break;
         }
         m_curTurret->idTag = atoi( argv[ 1 ] );
         m_curTurret->shapeName = strnew( argv[ 2 ] );
         m_curTurret->hulkName = strnew( argv[ 3 ] );
         m_curTurret->xSection = (float) atoi( argv[ 4 ] );
         m_curTurret->activeDistance = (float) atof( argv[ 5 ] );
         m_curTurret->turretVelocity = (float) atof( argv[ 6 ] );
         m_curTurret->checkFrequency = (float) atof( argv[ 7 ] );
         m_curTurret->teamMask = datTeamBit( atoi( argv[ 8 ] ) );
         m_curTurret->mountCount = atoi( argv[ 9 ] );
         m_curTurret->reArmable = ( atoi( argv[ 10 ] ) != 0 );
         break;
      }

      case Cmd_turretAI:
         if( m_curTurret == 0 )
         {
            con->printf( "Must use 'newTurret turretId' first" );
            break;
         }
         if( argc != 2 )
         {
            con->printf( "turretAI: fireBayesNetName" );
            break;
         }
         m_curTurret->fireNet = strnew( argv[ 1 ] );
         break;
#if STARSIEGE_VERSION >= 1004

      // allowVehicle( <id | keyword>, <bool> ): sets whether a vehicle may be chosen.  The keywords
      // (all, all_tanks, all_hercs, all_human, all_cybrid, display) apply to a family of definitions;
      // otherwise the id names one, and an unknown id is ignored.
      case Cmd_allowVehicle:
      {
         // 1.004: only in the server's manager (ServerManagerId) or a manager whose id is 0
         SimObjectId managerId = manager->getId();
         if( argc != 3 || ( managerId != 0 && managerId != ServerManagerId ) )
         {
            Console->printf( "allowVehicle(<short name or id>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_tanks, all_hercs, all_human, all_cybrid, display" );
            Console->printf( "  examples:" );
            Console->printf( "    allowVehicle(\"all\", true);     #allow all vehicles" );
            Console->printf( "    allowVehicle(5, false);        #don't allow basilisks" );
            Console->printf( "    allowVehicle(\"display\", true); #display all vehicles that are allowed" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = VehicleAllowAll;
         else if( stricmp( argv[ 1 ], "all_tanks" ) == 0 )
            mode = VehicleAllowTanks;
         else if( stricmp( argv[ 1 ], "all_hercs" ) == 0 )
            mode = VehicleAllowHercs;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = VehicleAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = VehicleAllowCybrid;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = VehicleAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            VehicleDefinition *def = ssVehicleDefRecord( id );
            if( def != 0 )
               def->allowed = allow;
            break;
         }
         VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
         for( int j = 0; j < defs->size(); j++ )
         {
            switch( mode )
            {
               case VehicleAllowAll:
                  (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowTanks:
                  if( (*defs)[ j ]->family == 1 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowHercs:
                  if( (*defs)[ j ]->family == 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowHuman:
                  if( ( (*defs)[ j ]->techMask & 2 ) != 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowCybrid:
                  if( ( (*defs)[ j ]->techMask & 1 ) != 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowDisplay:
                  if( (*defs)[ j ]->allowed == allow )
                     Console->printf( "%d, %s", (*defs)[ j ]->definitionId,
                                      SimTagDictionary::getString( (*defs)[ j ]->displayNameTag ) );
                  break;
            }
         }
         break;
      }

      // allowComponent( <id | keyword>, <bool> ): sets whether a component may be chosen.  The
      // keywords (all, all_common, all_alien, all_human, all_cybrid, display) apply to a group of
      // entries; otherwise the id names one, and an unknown id is ignored.
      case Cmd_allowComponent:
      {
         // 1.004: only in the server's manager (ServerManagerId) or a manager whose id is 0
         SimObjectId managerId = manager->getId();
         if( argc != 3 || ( managerId != 0 && managerId != ServerManagerId ) )
         {
            Console->printf( "allowComponent(<short name or id>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_common, all_human, all_cybrid, all_alien, display" );
            Console->printf( "  examples:" );
            Console->printf( "    allowComponent(\"all\", true);     #allow all components" );
            Console->printf( "    allowComponent(133, false);      #don't allow zeta reactor" );
            Console->printf( "    allowComponent(\"display\", true); #display all components that are allowed" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = ComponentAllowAll;
         else if( stricmp( argv[ 1 ], "all_common" ) == 0 )
            mode = ComponentAllowCommon;
         else if( stricmp( argv[ 1 ], "all_alien" ) == 0 )
            mode = ComponentAllowAlien;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = ComponentAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = ComponentAllowCybrid;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = ComponentAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            SSComponent *entry = findRegistryEntryByKey( id );
            if( entry != 0 )
               entry->allowed = allow;
         }
         else
         {
            VectorPtr<SSComponent *> *registry = &g_ssComponentEntries;
            for( int j = 0; j < registry->size(); j++ )
            {
               switch( mode )
               {
                  case ComponentAllowAll:
                     (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowCommon:
                  {
                     int n = 0;
                     if( (*registry)[ j ]->techMask & 2 ) n++;
                     if( (*registry)[ j ]->techMask & 1 ) n++;
                     if( (*registry)[ j ]->techMask & 4 ) n++;
                     if( n > 1 )
                        (*registry)[ j ]->allowed = allow;
                     break;
                  }
                  case ComponentAllowAlien:
                     if( ( (*registry)[ j ]->techMask & 4 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~4u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowHuman:
                     if( ( (*registry)[ j ]->techMask & 2 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~2u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowCybrid:
                     if( ( (*registry)[ j ]->techMask & 1 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~1u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowDisplay:
                     if( (*registry)[ j ]->allowed == allow )
                        Console->printf( "%d, %s", (*registry)[ j ]->key,
                                         SimTagDictionary::getString( (*registry)[ j ]->secondLabelTag ) );
                     break;
               }
            }
         }
         break;
      }

      // allowWeapon( <id | keyword>, <bool> ): the same shape as allowComponent over the weapon types.
      case Cmd_allowWeapon:
      {
         // 1.004: only in the server's manager (ServerManagerId) or a manager whose id is 0
         SimObjectId managerId = manager->getId();
         if( argc != 3 || ( managerId != 0 && managerId != ServerManagerId ) )
         {
            Console->printf( "allowWeapon(<short name or keyword>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_common, all_human, all_cybrid, all_alien" );
            Console->printf( "    all_ammo, all_energy, all_locking" );
            Console->printf( "  examples:" );
            Console->printf( "    allowWeapon(\"all\", true);    #allow all weapons" );
            Console->printf( "    allowWeapon(101, false);      #don't allow lasers" );
            Console->printf( "    allowWeapon(\"display\", true); #display all weapons that are allowed" );
            Console->printf( "...humm that didn't work.  :)" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = WeaponAllowAll;
         else if( stricmp( argv[ 1 ], "all_common" ) == 0 )
            mode = WeaponAllowCommon;
         else if( stricmp( argv[ 1 ], "all_alien" ) == 0 )
            mode = WeaponAllowAlien;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = WeaponAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = WeaponAllowCybrid;
         else if( stricmp( argv[ 1 ], "all_ammo" ) == 0 )
            mode = WeaponAllowAmmo;
         else if( stricmp( argv[ 1 ], "all_energy" ) == 0 )
            mode = WeaponAllowEnergy;
         else if( stricmp( argv[ 1 ], "all_locking" ) == 0 )
            mode = WeaponAllowLocking;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = WeaponAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            SSWeaponTypeDefinition *weapon = (SSWeaponTypeDefinition *) findGlobalTypeById( id );
            if( weapon != 0 )
               weapon->allowed = allow;
            break;
         }
         VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
         for( int j = 0; j < types->size(); j++ )
         {
            if( (*types)[ j ]->weaponId < 100 )
               continue;
            switch( mode )
            {
               case WeaponAllowAll:
                  (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowCommon:
               {
                  int n = 0;
                  if( (*types)[ j ]->classMask & 2 ) n++;
                  if( (*types)[ j ]->classMask & 1 ) n++;
                  if( (*types)[ j ]->classMask & 4 ) n++;
                  if( n > 1 )
                     (*types)[ j ]->allowed = allow;
                  break;
               }
               case WeaponAllowAlien:
                  if( ( (*types)[ j ]->classMask & 4 ) != 0 && ( (*types)[ j ]->classMask & ~4 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowHuman:
                  if( ( (*types)[ j ]->classMask & 2 ) != 0 && ( (*types)[ j ]->classMask & ~2 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowCybrid:
                  if( ( (*types)[ j ]->classMask & 1 ) != 0 && ( (*types)[ j ]->classMask & ~1 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowAmmo:
                  if( (*types)[ j ]->usesAmmo != 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowEnergy:
                  if( (*types)[ j ]->usesAmmo == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowLocking:
                  if( (*types)[ j ]->hasChargeTime != 0
                      || (*types)[ j ]->weaponId == 0x6e
                      || (*types)[ j ]->weaponId == 0x96 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowDisplay:
                  if( (*types)[ j ]->allowed == allow )
                     Console->printf( "%d, %s", (*types)[ j ]->weaponId,
                                      SimTagDictionary::getString( (*types)[ j ]->longNameTag ) );
                  break;
            }
         }
         break;
      }
   }

   // 1.004: the definition commands below run only while the game's own data scripts execute
   if( gDatScriptsLoading )
   switch( id )
   {
#endif

      case Cmd_newBullet:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->muzzleSpeed = atof(argv[3]);
         record->range = atof(argv[4]);
         if( record->muzzleSpeed>0.0f )
            record->lifetime = record->range/record->muzzleSpeed;
         record->impulse = atof(argv[5]);
         record->lightRange = atof(argv[6]);
         record->lightColour.set( (float) ( atof( argv[ 7 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 8 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 9 ] ) * (1.0L / 255.0L) ) );   // the colour triple: three float temporaries, then the stores
         record->damage = atof(argv[10]);
         record->blastRadius = atof(argv[11]);
         record->impactChannels[0] = atof(argv[12]);
         record->impactChannels[1] = atof(argv[13]);
         record->impactChannels[2] = atof(argv[14]);
         record->impactChannels[3] = atof(argv[15]);
         record->impactChannels[4] = atof(argv[16]);
         record->impactChannels[5] = atof(argv[17]);
         record->impactChannels[6] = atof(argv[18]);
         record->impactChannels[7] = atof(argv[19]);
         if( !stricmp(argv[20],"none") ) record->opaqueShapeName[0]=0;
         else strcpy(record->opaqueShapeName,argv[20]);
         if( !stricmp(argv[21],"none") ) record->translucentShapeName[0]=0;
         else strcpy(record->translucentShapeName,argv[21]);
         record->impactEffect = atoi(argv[22]);
         record->shieldImpactEffect = atoi(argv[23]);
         if( argc>24 )
         {
            if( !stricmp(argv[24],"none") ) record->terrainImpactEffect = 0;
            else record->terrainImpactEffect = atoi(argv[24]);
         }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->appliesForce = 1;
         record->maxSpeed = record->muzzleSpeed;
         record->lifetime = dpMin( record->lifetime, 30.0f );
         record->burnInterval = record->lifetime-record->armDuration;
         break;
      }

      case Cmd_newMissile:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->muzzleSpeed = atof(argv[3]);
         record->maxSpeed = atof(argv[4]);
         if( record->maxSpeed<=record->muzzleSpeed ) {
            record->maxSpeed = record->muzzleSpeed;
            record->acceleration = 0.0f;
         }
         else
            record->acceleration = atof(argv[5]);
         record->range = atof(argv[6]);
         record->armDistance = atof(argv[7]);
         if( record->acceleration>0.0f ) {
            float accelerationTime =
               (record->maxSpeed-record->muzzleSpeed)/record->acceleration;
            float accelerationDistance =
               record->muzzleSpeed*accelerationTime +
               0.5f*record->acceleration*accelerationTime*accelerationTime;
            if( record->range-record->armDistance<=accelerationDistance ) {
               float discriminant = record->muzzleSpeed*record->muzzleSpeed;
               discriminant = 2.0f*record->acceleration*
                              (record->range-record->armDistance)+discriminant;
               float deltaSpeed = m_sqrt(discriminant)-record->muzzleSpeed;
               deltaSpeed /= record->acceleration;
               record->burnInterval = deltaSpeed;
            }
            else
               record->burnInterval =
                  (record->range-record->armDistance-accelerationDistance)/
                  record->maxSpeed+accelerationTime;
         } else
            record->burnInterval =
               (record->range-record->armDistance)/record->muzzleSpeed;
         if( record->armDistance>0.0f )
            record->armDuration = record->armDistance/record->muzzleSpeed;
         record->impulse = atof(argv[8]);
         record->lightRange = atof(argv[9]);
         record->lightColour.set( (float) ( atof( argv[ 10 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 11 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 12 ] ) * (1.0L / 255.0L) ) );   // the colour triple: three float temporaries, then the stores
         record->damage = atof(argv[13]);
         record->blastRadius = atof(argv[14]);
         record->impactChannels[0] = atof(argv[15]);
         record->impactChannels[1] = atof(argv[16]);
         record->impactChannels[2] = atof(argv[17]);
         record->impactChannels[3] = atof(argv[18]);
         record->impactChannels[4] = atof(argv[19]);
         record->impactChannels[5] = atof(argv[20]);
         record->impactChannels[6] = atof(argv[21]);
         record->impactChannels[7] = atof(argv[22]);
         switch( argv[23][0] ) {
            case 'H': case 'h': case 'T': case 't': record->homesOnHeat=1; break;
            case 'R': case 'r': record->homesOnRadar=1; break;
         }
         record->turnRate = atof(argv[24]);
         record->rateTimeout = atof(argv[25]);
         record->turnJitter = atof(argv[26]);
         record->cruises = argv[27][0]=='T' || argv[27][0]=='t' ? 1 : 0;
         record->followsTerrain = argv[28][0]=='T' || argv[28][0]=='t' ? 1 : 0;
         record->proximityFuseRadius = atof(argv[29]);
         record->suppressesForce = argv[30][0]=='T' || argv[30][0]=='t' ? 1 : 0;
         record->passedTargetKind = argv[31][0]=='T' || argv[31][0]=='t' ? 2 : 1;
         if( !stricmp(argv[32],"none") ) record->opaqueShapeName[0]=0;
         else strcpy(record->opaqueShapeName,argv[32]);
         if( !stricmp(argv[33],"none") ) record->translucentShapeName[0]=0;
         else strcpy(record->translucentShapeName,argv[33]);
         record->impactEffect = atoi(argv[34]);
         record->shieldImpactEffect = atoi(argv[35]);
         if( argc>36 )
            {
               if( !stricmp(argv[36],"none") ) record->terrainImpactEffect = 0;
               else record->terrainImpactEffect = atoi(argv[36]);
            }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->gatedByArming = 1;
         record->lifetime = 30.0f;
         record->armDuration = dpMin( record->armDuration, record->lifetime );
         record->burnInterval = dpMin( record->burnInterval, (float) ( (long double)record->lifetime-record->armDuration ) );
         record->rateTimeout = dpMin( record->rateTimeout, record->burnInterval );
         record->isGuided = 1;
         record->emitsSmoke = 1;
         record->animatesShape = 1;
         record->appliesForce = 1;
         record->tracksTarget = 1;
         break;
      }

      case Cmd_newEnergy:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->muzzleSpeed = atof(argv[3]);
         record->range = atof(argv[4]);
         if( record->muzzleSpeed>0.0f )
            record->lifetime = record->range/record->muzzleSpeed;
         record->impulse = atof(argv[5]);
         record->lightRange = atof(argv[6]);
         record->lightColour.set( (float) ( atof( argv[ 7 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 8 ] ) * (1.0L / 255.0L) ),
                                     (float) ( atof( argv[ 9 ] ) * (1.0L / 255.0L) ) );   // the colour triple: three float temporaries, then the stores
         record->damage = atof(argv[10]);
         record->blastRadius = atof(argv[11]);
         record->impactChannels[0] = atof(argv[12]);
         record->impactChannels[1] = atof(argv[13]);
         record->impactChannels[2] = atof(argv[14]);
         record->impactChannels[3] = atof(argv[15]);
         record->impactChannels[4] = atof(argv[16]);
         record->impactChannels[5] = atof(argv[17]);
         record->impactChannels[6] = atof(argv[18]);
         record->impactChannels[7] = atof(argv[19]);
         record->facesCamera = argv[20][0]=='T' || argv[20][0]=='t' ? 1 : 0;
         if( !stricmp(argv[21],"none") ) record->opaqueShapeName[0]=0;
         else strcpy(record->opaqueShapeName,argv[21]);
         if( !stricmp(argv[22],"none") ) record->translucentShapeName[0]=0;
         else strcpy(record->translucentShapeName,argv[22]);
         record->impactEffect = atoi(argv[23]);
         record->shieldImpactEffect = atoi(argv[24]);
         if( argc>25 )
            {
               if( !stricmp(argv[25],"none") ) record->terrainImpactEffect = 0;
               else record->terrainImpactEffect = atoi(argv[25]);
            }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->animatesShape = 1;
         record->maxSpeed = record->muzzleSpeed;
         record->lifetime = dpMin( record->lifetime, 30.0f );
         record->burnInterval = record->lifetime-record->armDuration;
         break;
      }

      case Cmd_newBeam:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->isBeam = 1;
         record->range = atof(argv[3]);
         record->beamLength = atof(argv[4]);
         record->segmentFc = dpMin( record->range, (float) atof( argv[ 5 ] ) );
         record->isGuided = argv[6][0]=='T' || argv[6][0]=='t' ? 1 : 0;
         record->turnRate = atof(argv[7]);
         record->turnJitter = atof(argv[8]);
         record->muzzleSpeed = atof(argv[9]);
         record->impulse = atof(argv[10]);
         float baseValue = atof(argv[11]);
         float variation = atof(argv[12]);
         record->damageMax = (0.01L * variation + 1.0f) * baseValue;
         record->damageMin = (1.0f - 0.01L * variation) * baseValue;
         record->blastRadius = atof(argv[13]);
         record->impactChannels[0] = atof(argv[14]);
         record->impactChannels[1] = atof(argv[15]);
         record->impactChannels[2] = atof(argv[16]);
         record->impactChannels[3] = atof(argv[17]);
         record->impactChannels[4] = atof(argv[18]);
         record->impactChannels[5] = atof(argv[19]);
         record->impactChannels[6] = atof(argv[20]);
         record->impactChannels[7] = atof(argv[21]);
         record->facesCamera = argv[22][0]=='T' || argv[22][0]=='t' ? 1 : 0;
         record->startWidth = atof(argv[23]);
         record->endWidth = atof(argv[24]);
         if( !stricmp(argv[25],"none") ) {
            record->hasTexture = 0;
            record->opaqueTexture[0] = 0;
            record->translucentTexture[0] = 0;
         } else {
            record->hasTexture = 1;
            strcpy(record->opaqueTexture,argv[25]);
            strcpy(record->translucentTexture,argv[26]);
         }
         // Native atof leaves ST0 extended until the original extended 1/255 multiply.
         // All three float stores precede copying the colour into the record.
         datSetPoint( record->beamColour, (float) ( atof( argv[ 27 ] ) * (1.0L / 255.0L) ),
                                       (float) ( atof( argv[ 28 ] ) * (1.0L / 255.0L) ),
                                       (float) ( atof( argv[ 29 ] ) * (1.0L / 255.0L) ) );
         record->beamOpacity = atof(argv[30]);
         record->impactEffect = atoi(argv[31]);
         record->shieldImpactEffect = atoi(argv[32]);
         if( argc>33 )
            {
               if( !stricmp(argv[33],"none") ) record->terrainImpactEffect = 0;
               else record->terrainImpactEffect = atoi(argv[33]);
            }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->beamFlag = 0;
         record->maxSpeed = record->muzzleSpeed;
         record->lightRange = 0.0f;
         break;
      }

      case Cmd_newMine:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->muzzleSpeed = atof(argv[3]);
         record->maxSpeed = atof(argv[4]);
         record->acceleration = atof(argv[5]);
         record->lifetime = atof(argv[6]);
         record->armDuration = atof(argv[7]);
         record->impulse = atof(argv[8]);
         record->proximityRadius = atof(argv[9]);
         record->damage = atof(argv[10]);
         record->blastRadius = atof(argv[11]);
         record->impactChannels[0] = atof(argv[12]);
         record->impactChannels[1] = atof(argv[13]);
         record->impactChannels[2] = atof(argv[14]);
         record->impactChannels[3] = atof(argv[15]);
         record->impactChannels[4] = atof(argv[16]);
         record->impactChannels[5] = atof(argv[17]);
         record->impactChannels[6] = atof(argv[18]);
         record->impactChannels[7] = atof(argv[19]);
         record->turnRate = atof(argv[20]);
         record->proximityFuseRadius = atof(argv[21]);
         if( !stricmp(argv[22],"none") ) record->opaqueShapeName[0]=0;
         else strcpy(record->opaqueShapeName,argv[22]);
         if( !stricmp(argv[23],"none") ) record->translucentShapeName[0]=0;
         else strcpy(record->translucentShapeName,argv[23]);
         record->impactEffect = atoi(argv[24]);
         record->shieldImpactEffect = atoi(argv[25]);
         if( argc>26 )
            {
               if( !stricmp(argv[26],"none") ) record->terrainImpactEffect = 0;
               else record->terrainImpactEffect = atoi(argv[26]);
            }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->gatedByArming = 1;
         record->setsTargetTypeBit = 1;
         record->survivesExpiry = 1;
         // selects30 only on an ordered >=; an unordered compare keeps the lifetime.
         record->lifetime = dpMin( record->lifetime, 30.0f );
         record->burnInterval = record->lifetime-record->armDuration;
         if( record->turnRate>0.0f ) {
            record->isGuided = 1;
            record->turnJitter = record->turnRate;
            record->rateTimeout = 0.0f;
            record->rollCorrection = 1;
            record->passedTargetKind = 2;
            record->tracksTarget = 1;
         }
         record->animatesShape = 1;
         record->appliesForce = 1;
         record->cruises = 1;
         record->followsTerrain = 1;
         record->gatedByOwnerRange = 1;
         record->armDistance = record->armDuration*record->muzzleSpeed;
         record->range = record->lifetime*record->muzzleSpeed;
         record->canCollide = 1;
         break;
      }

      case Cmd_newBomb:
      {
         Int32 recordId = atoi(argv[2]);
         SSProjectileDefinitionRecord *record = getOrCreateProjectileDefinitionRecord(recordId);
         record->maxSpeed = atof(argv[3]);
         record->impulse = atof(argv[4]);
         record->damage = atof(argv[5]);
         record->blastRadius = atof(argv[6]);
         record->impactChannels[0] = atof(argv[7]);
         record->impactChannels[1] = atof(argv[8]);
         record->impactChannels[2] = atof(argv[9]);
         record->impactChannels[3] = atof(argv[10]);
         record->impactChannels[4] = atof(argv[11]);
         record->impactChannels[5] = atof(argv[12]);
         record->impactChannels[6] = atof(argv[13]);
         record->impactChannels[7] = atof(argv[14]);
         record->turnRate = atof(argv[15]);
         if( !stricmp(argv[16],"none") ) record->opaqueShapeName[0]=0;
         else strcpy(record->opaqueShapeName,argv[16]);
         if( !stricmp(argv[17],"none") ) record->translucentShapeName[0]=0;
         else strcpy(record->translucentShapeName,argv[17]);
         record->impactEffect = atoi(argv[18]);
         record->shieldImpactEffect = atoi(argv[19]);
         if( argc>20 )
            {
               if( !stricmp(argv[20],"none") ) record->terrainImpactEffect = 0;
               else record->terrainImpactEffect = atoi(argv[20]);
            }
         else
            record->terrainImpactEffect = record->impactEffect;
         record->lifetime = 30.0f;
         record->burnInterval = 30.0f;
         record->armDuration = 0.0f;
         if( record->turnRate>0.0f ) {
            record->isGuided = 1;
            record->turnJitter = record->turnRate;
            record->rateTimeout = 0.0f;
            record->passedTargetKind = 2;
            record->tracksTarget = 1;
         }
         record->animatesShape = 1;
         record->appliesForce = 1;
         record->armDistance = 0.0f;
         record->range = record->lifetime*record->maxSpeed;
         break;
      }

      // newWeapon( <id>, <model or "internal">, <size S/M/L>, <value>, <value>, <class C/H/X/A> [, <spec id>] ):
      // finds or creates the weapon type with the id and makes it current.  The model "internal"
      // empties the name; the class mask is 7 unless the letter says C, H or X.
      case Cmd_newWeapon:
      {
         const Int32 key = atoi( argv[ 1 ] );
         SSWeaponTypeDefinition *weapon = (SSWeaponTypeDefinition *) findGlobalTypeById( key );
         if( weapon == 0 )
         {
            weapon = new SSWeaponTypeDefinition;
            weapon->weaponId = key;
            gSsWeaponTypes.push_back( weapon );
         }
         m_curWeapon = weapon;
         if( strcmp( argv[ 2 ], "internal" ) == 0 )
            weapon->modelName[ 0 ] = 0;
         else
            strcpy( weapon->modelName, argv[ 2 ] );
         switch( argv[ 3 ][ 0 ] )
         {
            case 'S': case 's':  weapon->sizeClass = 0;  break;
            case 'M': case 'm':  weapon->sizeClass = 1;  break;
            case 'L': case 'l':  weapon->sizeClass = 2;  break;
            default:             weapon->sizeClass = 3;  break;
         }
         weapon->fireSound = atoi( argv[ 4 ] );
         weapon->valueCC = (float) atof( argv[ 5 ] );
         m_curWeapon->shotCount = 0;
         m_curWeapon->classMask = 7;
         switch( argv[ 6 ][ 0 ] )
         {
            case 'c': case 'C':  m_curWeapon->classMask = 1;  break;
            case 'h': case 'H':  m_curWeapon->classMask = 2;  break;
            case 'x': case 'X':  m_curWeapon->classMask = 4;  break;
            case 'a': case 'A':  m_curWeapon->classMask = 7;  break;
            default:  break;
         }
         m_curWeapon->optionalInfo = 0;
         if( argc == 8 )
            m_curWeapon->optionalInfo = atoi( argv[ 7 ] );
         break;
      }

      case Cmd_weaponInfo1:
         if( argc != 7 )
         {
            con->printf( "Give me all arguments dave." );
            break;
         }
         if( m_curWeapon == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         m_curWeapon->shortNameTag = atoi( argv[ 1 ] );
         m_curWeapon->longNameTag = atoi( argv[ 2 ] );
         strcpy( m_curWeapon->smallBmp, argv[ 3 ] );
         strcpy( m_curWeapon->smallDisabledBmp, argv[ 4 ] );
         strcpy( m_curWeapon->largeBmp, argv[ 5 ] );
         strcpy( m_curWeapon->largeDisabledBmp, argv[ 6 ] );
         break;

      //------------------------------------------------------------------ 57 weaponInfo2
      // weaponInfo2( <tech level>, <a>, <b> ): argc exactly 4.
      case Cmd_weaponInfo2:
         if( argc != 4 )
         {
            con->printf( "Give me all arguments dave." );
            break;
         }
         if( m_curWeapon == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         m_curWeapon->techLevel = atoi( argv[ 1 ] );
         m_curWeapon->combatValue = (float) atof( argv[ 2 ] );
         m_curWeapon->mass = (float) atof( argv[ 3 ] );
         break;

      //------------------------------------------------------------------ 58 weaponMuzzle
      // weaponMuzzle( <muzzle a>, <muzzle b>, <T/F>, r, g, b, <scale> ): sets the has-muzzle byte,
      // copies the two names ("none" empties the name), stores the first-letter-T flag, the three colour
      // channels each x 1/255 and
      // the scale.  No argc test.
      case Cmd_weaponMuzzle:
         if( m_curWeapon == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         m_curWeapon->hasMuzzle = 1;
         if( stricmp( argv[ 1 ], "none" ) == 0 )
            m_curWeapon->muzzleA[ 0 ] = 0;
         else
            strcpy( m_curWeapon->muzzleA, argv[ 1 ] );
         if( stricmp( argv[ 2 ], "none" ) == 0 )
            m_curWeapon->muzzleB[ 0 ] = 0;
         else
            strcpy( m_curWeapon->muzzleB, argv[ 2 ] );
         m_curWeapon->muzzleFlag = ( argv[ 3 ][ 0 ] == 'T' || argv[ 3 ][ 0 ] == 't' ) ? 1 : 0;
         datSetPoint( m_curWeapon->muzzleColour,
                     (float) ( atof( argv[ 4 ] ) * (1.0L / 255.0L) ),
                     (float) ( atof( argv[ 5 ] ) * (1.0L / 255.0L) ),
                     (float) ( atof( argv[ 6 ] ) * (1.0L / 255.0L) ) );
         m_curWeapon->muzzleScale = (float) atof( argv[ 7 ] );
         break;

      // weaponGeneral( <a>, <charge time>, <T/F>, <F ...> ): no argc test.
      case Cmd_weaponGeneral:
         if( m_curWeapon == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         m_curWeapon->refireDelay = (float) atof( argv[ 1 ] );
         m_curWeapon->chargeTime = (float) atof( argv[ 2 ] );
         m_curWeapon->hasChargeTime = ( m_curWeapon->chargeTime == 0.0f ) ? 0 : 1;
         if( argv[ 3 ][ 0 ] == 't' || argv[ 3 ][ 0 ] == 'T' )
            m_curWeapon->chargeFlagD6 = 1;
         else
            m_curWeapon->chargeFlagD6 = 0;
         if( argc > 4 && ( argv[ 4 ][ 0 ] == 'f' || argv[ 4 ][ 0 ] == 'F' ) )
            m_curWeapon->generalOptionFlag = 0;
         else
            m_curWeapon->generalOptionFlag = 1;
         break;

      //------------------------------------------------------------------ 60 weaponShot
      // weaponShot( x, y, z [, delay] ): appends a shot row (at most three) -- the muzzle offset
      // is the three atof results (all computed, then stored); the delay is only read when there is a fifth
      // argument AND this is not the first shot.  The shot count then rises by one.
      case Cmd_weaponShot:
         if( m_curWeapon == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         if( m_curWeapon->shotCount >= 3 )
         {
            con->printf( "no room for more shots on this weapon" );
            break;
         }
         datSetPoint( &m_curWeapon->shots[ m_curWeapon->shotCount ].offset.x,
                     (float) atof( argv[ 1 ] ), (float) atof( argv[ 2 ] ), (float) atof( argv[ 3 ] ) );
         if( argc > 4 && m_curWeapon->shotCount != 0 )
            m_curWeapon->shots[ m_curWeapon->shotCount ].delay = (float) atof( argv[ 4 ] );
         m_curWeapon->shotCount++;
         break;

      // weaponAmmo( <kind>, <per unit>, <capacity>, <per shot> ): marks the weapon ammo-fed.
      case Cmd_weaponAmmo:
         m_curWeapon->usesAmmo = 1;
         m_curWeapon->projectileId = atoi( argv[ 1 ] );
         m_curWeapon->ammoCapacity = atoi( argv[ 2 ] );
         m_curWeapon->startingAmmo = atoi( argv[ 3 ] );
         m_curWeapon->ammoPerShot = atoi( argv[ 4 ] );
         break;

      // weaponEnergy( <kind>, <a>, <b> ): marks the weapon energy-fed.
      case Cmd_weaponEnergy:
         m_curWeapon->usesAmmo = 0;
         m_curWeapon->projectileId = atoi( argv[ 1 ] );
         m_curWeapon->energyLimit = (float) atof( argv[ 2 ] );
         m_curWeapon->energyExtra = (float) atof( argv[ 3 ] );
         break;

      // newHerc( <id>, <tech letter> ): finds or creates the herc definition with the id and makes it
      // the current definition.  An id that names a tank, drone or flyer ends the arm.
      case Cmd_newHerc:
      {
         const Int32 key = atoi( argv[ 1 ] );
         VehicleDefinition *found = ssVehicleDefRecord( key );
         HercDefinition *def;
         if( found == 0 )
         {
            def = new HercDefinition;
            def->definitionId = key;
            def->techMask = 7;
            switch( argv[ 2 ][ 0 ] )
            {
               case 'c': case 'C':  def->techMask = 1;  break;
               case 'h': case 'H':  def->techMask = 2;  break;
               case 'x': case 'X':  def->techMask = 4;  break;
               case 'a': case 'A':  def->techMask = 7;  break;
               default:  break;
            }
            def->family = 0;
            gSsHercDefinitions.increment();
            gSsHercDefinitions.last() = def;
            gSsVehicleDefinitions.push_back( def );
            int i;
            for( i = 0; i < 12; i++ )
               def->defaultWeapons[ i ] = 0;
            for( i = 0; i < 12; i++ )
               def->defaultMountables[ i ] = 0;
            def->fieryDeath = 0;
            def->explosionImpulse = 0;
            def->footprintBitmapTag = ( def->techMask == 2 ) ? IDBMP_TR_FOOTPRINT : IDBMP_CY_FOOTPRINT;
         }
         else
         {
#if STARSIEGE_VERSION >= 1004
            if( !gDatScriptsLoading )
               break;
#endif
            def = dynamic_cast< HercDefinition * >( found );
            if( def == 0 )
               break;
         }
         m_curHerc = def;
         m_curVehicle = def;
         m_curHardVec = &def->hardPoints;
         m_curMountVec = &def->mountPointDefinitions;
         m_curCompVec = &def->components;
         m_curConfigVec = &def->configurations;
         break;
      }

      case Cmd_hercBase:
         m_curHerc->displayNameTag = atoi( argv[ 1 ] );
         strcpy( m_curHerc->tag, argv[ 2 ] );
         strcpy( m_curHerc->shapeName, argv[ 3 ] );
         m_curHerc->mass = (float) atof( argv[ 4 ] );
         m_curHerc->maxMass = (float) atof( argv[ 5 ] );
         m_curHerc->rcs = (float) atof( argv[ 6 ] );
         m_curHerc->techLevel = atoi( argv[ 7 ] );
         m_curHerc->combatValue = (float) atof( argv[ 8 ] );
         m_curHerc->terrainBoxOffsetZ = 3.0f;
         break;

      case Cmd_hercPos:
         if( m_curHerc == 0 )
         {
            con->printf( "must do newHerc first" );
            break;
         }
         m_curHerc->maxPosAcceleration = (float) atof( argv[ 1 ] );
         m_curHerc->maxNegAcceleration = -3.0f * m_curHerc->maxPosAcceleration;
         m_curHerc->minSpeed = (float) atof( argv[ 2 ] );
         m_curHerc->maxSpeed = (float) atof( argv[ 3 ] );
         m_curHerc->maxReverseSpeed = (float) atof( argv[ 4 ] );
         m_curHerc->minToMaxSpeedRatio = m_curHerc->minSpeed / m_curHerc->maxSpeed;
         m_curHerc->minToReverseSpeedRatio = m_curHerc->minSpeed / m_curHerc->maxReverseSpeed;
         break;

      case Cmd_hercRot:
         m_curHerc->minYawVelocity = (float) ( atof( argv[ 1 ] ) * DAT_DEG_TO_RAD );
         m_curHerc->steeringRateBase = (float) ( atof( argv[ 2 ] ) * DAT_DEG_TO_RAD );
         m_curHerc->steeringRateSlope = (float) ( atof( argv[ 3 ] ) * DAT_DEG_TO_RAD - m_curHerc->steeringRateBase );
         break;

      //------------------------------------------------------------------ 5 hercAnim
      // Three raw floats and a fourth in radians.
      case Cmd_hercAnim:
         m_curHerc->animSpeedFirst = (float) atof( argv[ 1 ] );
         m_curHerc->animSpeedSecond = (float) atof( argv[ 2 ] );
         m_curHerc->animSpeedThird = (float) atof( argv[ 3 ] );
         m_curHerc->animAngle = (float) ( atof( argv[ 4 ] ) * DAT_DEG_TO_RAD );
         break;

      //------------------------------------------------------------------ 6 hercFootprint
      case Cmd_hercFootprint:
         m_curHerc->footprintBitmapTag = atoi( argv[ 1 ] );
         break;

      //------------------------------------------------------------------ 7 hercCpit
      case Cmd_hercCpit:
         m_curHerc->cockpitOffset[ 0 ] = (float) atof( argv[ 1 ] );
         m_curHerc->cockpitOffset[ 1 ] = (float) atof( argv[ 2 ] );
         m_curHerc->cockpitOffset[ 2 ] = (float) atof( argv[ 3 ] );
         break;

      //------------------------------------------------------------------ 8 hercColl
      case Cmd_hercColl:
         m_curHerc->collisionCenter[ 0 ] = (float) atof( argv[ 1 ] );
         m_curHerc->collisionCenter[ 1 ] = (float) atof( argv[ 2 ] );
         m_curHerc->collisionCenter[ 2 ] = (float) atof( argv[ 3 ] );
         m_curHerc->collisionRadius = (float) atof( argv[ 4 ] );
         break;

      case Cmd_hercAI:
         strcpy( m_curHerc->aiNames[ 0 ], argv[ 1 ] );
         if( argc > 2 )
            strcpy( m_curHerc->aiNames[ 1 ], argv[ 2 ] );
         else
            m_curHerc->aiNames[ 1 ][ 0 ] = 0;
         if( argc > 3 )
            strcpy( m_curHerc->aiNames[ 2 ], argv[ 3 ] );
         else
            m_curHerc->aiNames[ 2 ][ 0 ] = 0;
         if( argc > 4 )
            strcpy( m_curHerc->aiNames[ 3 ], argv[ 4 ] );
         else
            m_curHerc->aiNames[ 3 ][ 0 ] = 0;
         break;

      // A tank definition again, but a drone is created restricted and not pilotable.
      case Cmd_newDrone:
      {
         const Int32 key = atoi( argv[ 1 ] );
         VehicleDefinition *found = ssVehicleDefRecord( key );
         TankDefinition *def;
         if( found == 0 )
         {
            def = new TankDefinition;
            def->restricted = 1;
            def->pilotable0D = 0;
            def->definitionId = key;
            def->allowed = 0;
            def->family = 1;
            gSsTankDefinitions.increment();
            gSsTankDefinitions.last() = def;
            gSsVehicleDefinitions.push_back( def );
            int i;
            for( i = 0; i < 12; i++ )
               def->defaultWeapons[ i ] = 0;
            for( i = 0; i < 12; i++ )
               def->defaultMountables[ i ] = 0;
            def->soundId = -1;
            def->soundFlag = 0;
            def->slide = 1.0f;
            def->fieryDeath = 0;
            def->explosionImpulse = 0;
         }
         else
         {
            def = dynamic_cast< TankDefinition * >( found );
            if( def == 0 )
               break;
         }
         m_curTank = def;
         m_curVehicle = def;
         m_curHardVec = &def->hardPoints;
         m_curMountVec = &def->mountPointDefinitions;
         m_curCompVec = &def->components;
         m_curConfigVec = &def->configurations;
         break;
      }

      // newTank( <id>, <tech letter> ): newHerc's shape with a tank definition.
      case Cmd_newTank:
      {
         const Int32 key = atoi( argv[ 1 ] );
         VehicleDefinition *found = ssVehicleDefRecord( key );
         TankDefinition *def;
         if( found == 0 )
         {
            def = new TankDefinition;
            def->definitionId = key;
            def->techMask = 7;
            switch( argv[ 2 ][ 0 ] )
            {
               case 'c': case 'C':  def->techMask = 1;  break;
               case 'h': case 'H':  def->techMask = 2;  break;
               case 'x': case 'X':  def->techMask = 4;  break;
               case 'a': case 'A':  def->techMask = 7;  break;
               default:  break;
            }
            def->family = 1;
            gSsTankDefinitions.increment();
            gSsTankDefinitions.last() = def;
            gSsVehicleDefinitions.push_back( def );
            int i;
            for( i = 0; i < 12; i++ )
               def->defaultWeapons[ i ] = 0;
            for( i = 0; i < 12; i++ )
               def->defaultMountables[ i ] = 0;
            def->soundId = -1;
            def->soundFlag = 0;
            def->slide = 1.0f;
            def->fieryDeath = 0;
            def->explosionImpulse = 0;
         }
         else
         {
#if STARSIEGE_VERSION >= 1004
            if( !gDatScriptsLoading )
               break;
#endif
            def = dynamic_cast< TankDefinition * >( found );
            if( def == 0 )
               break;
         }
         m_curTank = def;
         m_curVehicle = def;
         m_curHardVec = &def->hardPoints;
         m_curMountVec = &def->mountPointDefinitions;
         m_curCompVec = &def->components;
         m_curConfigVec = &def->configurations;
         break;
      }

      case Cmd_droneExplosion:
         if( m_curVehicle == 0 )
         {
            con->printf( "no vehicle defined" );
            break;
         }
         if( argc != 3 )
         {
            con->printf( "droneExplosion allwaysFieryDeath_t/f extraExplosionImpulse" );
            break;
         }
         m_curVehicle->fieryDeath = ( argv[ 1 ][ 0 ] == 't' || argv[ 1 ][ 0 ] == 'T' || argv[ 1 ][ 0 ] == '1' );
         m_curVehicle->explosionImpulse = (float) atof( argv[ 2 ] );
         break;

      // The flag is true by default, else true when the argument starts with 't', 'T' or '1'.
      case Cmd_vehiclePilotable:
      {
         if( m_curVehicle == 0 )
         {
            con->printf( "no vehicle defined" );
            break;
         }
         UInt8 flag = 1;
         if( argc > 1 )
            flag = ( argv[ 1 ][ 0 ] == 't' || argv[ 1 ][ 0 ] == 'T' || argv[ 1 ][ 0 ] == '1' );
         m_curVehicle->pilotable0D = flag;
         break;
      }

      case Cmd_TankBase:
      case Cmd_droneBase:
         m_curTank->displayNameTag = atoi( argv[ 1 ] );
         strcpy( m_curTank->tag, argv[ 2 ] );
         strcpy( m_curTank->shapeName, argv[ 3 ] );
         m_curTank->mass = (float) atof( argv[ 4 ] );
         m_curTank->maxMass = (float) atof( argv[ 5 ] );
         m_curTank->rcs = (float) atof( argv[ 6 ] );
         m_curTank->techLevel = atoi( argv[ 7 ] );
         m_curTank->combatValue = (float) atof( argv[ 8 ] );
         break;

      case Cmd_TankPos:
      case Cmd_dronePos:
         if( m_curTank == 0 )
         {
            con->printf( "must do newTank first" );
            break;
         }
         m_curTank->maxPosAcceleration = (float) atof( argv[ 1 ] );
         m_curTank->maxNegAcceleration = -m_curTank->maxPosAcceleration;
         m_curTank->minSpeed = (float) atof( argv[ 2 ] );
         m_curTank->maxSpeed = (float) atof( argv[ 3 ] );
         m_curTank->maxReverseSpeed = (float) atof( argv[ 4 ] );
         m_curTank->minToMaxSpeedRatio = m_curTank->minSpeed / m_curTank->maxSpeed;
         m_curTank->minToReverseSpeedRatio = m_curTank->minSpeed / m_curTank->maxReverseSpeed;
         break;

      case Cmd_TankRot:
      case Cmd_droneRot:
         m_curTank->minYawVelocity = (float) ( atof( argv[ 1 ] ) * DAT_DEG_TO_RAD );
         m_curTank->steeringRateBase = (float) ( atof( argv[ 2 ] ) * DAT_DEG_TO_RAD );
         m_curTank->steeringRateSlope = (float) ( atof( argv[ 3 ] ) * DAT_DEG_TO_RAD - m_curTank->steeringRateBase );
         m_curTank->rotLimit = (float) ( atof( argv[ 4 ] ) * DAT_DEG_TO_RAD );
         break;

      //------------------------------------------------------------------ 14 TankCpit
      case Cmd_TankCpit:
         m_curTank->cockpitOffset[ 0 ] = (float) atof( argv[ 1 ] );
         m_curTank->cockpitOffset[ 1 ] = (float) atof( argv[ 2 ] );
         m_curTank->cockpitOffset[ 2 ] = (float) atof( argv[ 3 ] );
         break;

      //------------------------------------------------------------------ 15 TankColl, 25 droneColl
      case Cmd_TankColl:
      case Cmd_droneColl:
         m_curTank->collisionCenter[ 0 ] = (float) atof( argv[ 1 ] );
         m_curTank->collisionCenter[ 1 ] = (float) atof( argv[ 2 ] );
         m_curTank->collisionCenter[ 2 ] = (float) atof( argv[ 3 ] );
         m_curTank->collisionRadius = (float) atof( argv[ 4 ] );
         break;

      //------------------------------------------------------------------ 16 tankAnim, 26 droneAnim
      case Cmd_tankAnim:
      case Cmd_droneAnim:
         m_curTank->animSpeedFirst = (float) atof( argv[ 1 ] );
         m_curTank->animSpeedSecond = (float) atof( argv[ 2 ] );
         break;

      case Cmd_tankSound:
      case Cmd_droneSound:
         m_curTank->soundId = atoi( argv[ 1 ] );
         if( argc > 2 )
            m_curTank->soundFlag = !( argv[ 2 ][ 0 ] == '0' || argv[ 2 ][ 0 ] == 'f' || argv[ 2 ][ 0 ] == 'F' );
         break;

      //------------------------------------------------------------------ 18 tankSlide, 28 droneSlide
      case Cmd_tankSlide:
      case Cmd_droneSlide:
         m_curTank->slide = (float) atof( argv[ 1 ] );
         break;

      //------------------------------------------------------------------ 19 tankAI
      case Cmd_tankAI:
         strcpy( m_curTank->aiNames[ 0 ], argv[ 1 ] );
         if( argc > 2 )
            strcpy( m_curTank->aiNames[ 1 ], argv[ 2 ] );
         else
            m_curTank->aiNames[ 1 ][ 0 ] = 0;
         if( argc > 3 )
            strcpy( m_curTank->aiNames[ 2 ], argv[ 3 ] );
         else
            m_curTank->aiNames[ 2 ][ 0 ] = 0;
         if( argc > 4 )
            strcpy( m_curTank->aiNames[ 3 ], argv[ 4 ] );
         else
            m_curTank->aiNames[ 3 ][ 0 ] = 0;
         break;

      // Sets the flag the Attack order gates on in the current tank definition.
      case Cmd_vehicleArtillery:
         m_curTank->isArtillery = 1;
         break;

      case Cmd_newFlyer:
      {
         const Int32 key = atoi( argv[ 1 ] );
         VehicleDefinition *found = ssVehicleDefRecord( key );
         FlyerDefinition *def;
         if( found == 0 )
         {
            def = new FlyerDefinition;
            def->definitionId = key;
            def->techMask = 7;
            def->family = 2;
            gSsFlyerDefinitions.increment();
            gSsFlyerDefinitions.last() = def;
            gSsVehicleDefinitions.push_back( def );
            int i;
            for( i = 0; i < 12; i++ )
               def->defaultWeapons[ i ] = 0;
            for( i = 0; i < 12; i++ )
               def->defaultMountables[ i ] = 0;
            def->startupSound = 0;
            def->shutdownSound = 0;
            def->flySound = 0;
            def->damagedFlySound = 0;
            def->podCount = 0;
            def->exhaustShapeT[ 0 ] = 0;
            def->exhaustShapeNT[ 0 ] = 0;
            def->fieryDeath = 0;
            def->explosionImpulse = 0;
         }
         else
         {
            def = dynamic_cast< FlyerDefinition * >( found );
            if( def == 0 )
               break;
         }
         m_curFlyer = def;
         m_curVehicle = def;
         m_curHardVec = &def->hardPoints;
         m_curMountVec = &def->mountPointDefinitions;
         m_curCompVec = &def->components;
         m_curConfigVec = &def->configurations;
         break;
      }

      //------------------------------------------------------------------ 31 FlyerBase
      case Cmd_FlyerBase:
         m_curFlyer->displayNameTag = atoi( argv[ 1 ] );
         strcpy( m_curFlyer->tag, argv[ 2 ] );
         strcpy( m_curFlyer->shapeName, argv[ 3 ] );
         m_curFlyer->mass = (float) atof( argv[ 4 ] );
         m_curFlyer->maxMass = (float) atof( argv[ 5 ] );
         m_curFlyer->rcs = (float) atof( argv[ 6 ] );
         m_curFlyer->techLevel = atoi( argv[ 7 ] );
         m_curFlyer->combatValue = (float) atof( argv[ 8 ] );
         break;

      case Cmd_FlyerPos:
         if( m_curFlyer == 0 )
         {
            con->printf( "must do newFlyer first" );
            break;
         }
         m_curFlyer->maxPosAcceleration = (float) atof( argv[ 1 ] );
         m_curFlyer->liftScale = (float) atof( argv[ 2 ] );
         m_curFlyer->maxClimbSpeed = (float) atof( argv[ 3 ] );
         m_curFlyer->maxFallVelocity = (float) atof( argv[ 4 ] );
         m_curFlyer->maxFlightSpeed = (float) atof( argv[ 5 ] );
         m_curFlyer->maxSpeed = m_curFlyer->maxFlightSpeed;
         m_curFlyer->speedRange = (float) atof( argv[ 6 ] );
         break;

      //------------------------------------------------------------------ 33 FlyerRot
      case Cmd_FlyerRot:
         m_curFlyer->pitchRate = (float) ( atof( argv[ 1 ] ) * DAT_DEG_TO_RAD );
         m_curFlyer->rollRate = (float) ( atof( argv[ 2 ] ) * DAT_DEG_TO_RAD );
         m_curFlyer->yawRate = (float) ( atof( argv[ 3 ] ) * DAT_DEG_TO_RAD );
         break;

      //------------------------------------------------------------------ 34 FlyerCpit
      case Cmd_FlyerCpit:
         m_curFlyer->cockpitOffset[ 0 ] = (float) atof( argv[ 1 ] );
         m_curFlyer->cockpitOffset[ 1 ] = (float) atof( argv[ 2 ] );
         m_curFlyer->cockpitOffset[ 2 ] = (float) atof( argv[ 3 ] );
         break;

      //------------------------------------------------------------------ 35 FlyerColl
      case Cmd_FlyerColl:
         m_curFlyer->collisionCenter[ 0 ] = (float) atof( argv[ 1 ] );
         m_curFlyer->collisionCenter[ 1 ] = (float) atof( argv[ 2 ] );
         m_curFlyer->collisionCenter[ 2 ] = (float) atof( argv[ 3 ] );
         m_curFlyer->settleExtent = (float) atof( argv[ 4 ] );
         break;

      // FlyerExhaust( shapeT, shapeNT, numSources ): with three arguments the second shape is a
      // copy of the first.  The source count is the last argument; above four it is stored as 0.
      case Cmd_FlyerExhaust:
         if( argc < 3 || argc > 4 )
         {
            con->printf( "flyerExhaust(shapeT,shapeNT,numSources)" );
            break;
         }
         strcpy( m_curFlyer->exhaustShapeT, argv[ 1 ] );
         if( argc == 4 )
            strcpy( m_curFlyer->exhaustShapeNT, argv[ 2 ] );
         else
            strcpy( m_curFlyer->exhaustShapeNT, m_curFlyer->exhaustShapeT );
         m_curFlyer->podCount = atoi( argv[ argc - 1 ] );
         if( m_curFlyer->podCount <= 4 )
            memset( m_curFlyer->podOffsets, 0, m_curFlyer->podCount * 12 );
         else
            m_curFlyer->podCount = 0;
         break;

      //------------------------------------------------------------------ 37 FlyerExhaustOffset
      // ( index, x, y, z ): ignored unless index < 4 (signed) and argc is 5.
      case Cmd_FlyerExhaustOffset:
      {
         const Int32 index = atoi( argv[ 1 ] );
         if( index >= 4 )
            break;
         if( argc != 5 )
            break;
         m_curFlyer->podOffsets[ index ].x = (float) atof( argv[ 2 ] );
         m_curFlyer->podOffsets[ index ].y = (float) atof( argv[ 3 ] );
         m_curFlyer->podOffsets[ index ].z = (float) atof( argv[ 4 ] );
         break;
      }

      //------------------------------------------------------------------ 38 FlyerAI
      case Cmd_FlyerAI:
         strcpy( m_curFlyer->aiNames[ 0 ], argv[ 1 ] );
         if( argc > 2 )
            strcpy( m_curFlyer->aiNames[ 1 ], argv[ 2 ] );
         else
            m_curFlyer->aiNames[ 1 ][ 0 ] = 0;
         if( argc > 3 )
            strcpy( m_curFlyer->aiNames[ 2 ], argv[ 3 ] );
         else
            m_curFlyer->aiNames[ 2 ][ 0 ] = 0;
         if( argc > 4 )
            strcpy( m_curFlyer->aiNames[ 3 ], argv[ 4 ] );
         else
            m_curFlyer->aiNames[ 3 ][ 0 ] = 0;
         break;

      //------------------------------------------------------------------ 39 FlyerNav
      // FlyerNav( 5 values ): the argc test comes before the null-slot test.
      case Cmd_FlyerNav:
         if( argc != 6 )
         {
            con->printf( "flyerNav: maxlean maxBank" );
            break;
         }
         if( m_curFlyer == 0 )
         {
            con->printf( "must do new flyer first" );
            break;
         }
         m_curFlyer->pitchLimit = (float) atof( argv[ 1 ] );
         m_curFlyer->rollLimit = (float) atof( argv[ 2 ] );
         m_curFlyer->approachRange = (float) atof( argv[ 3 ] );
         m_curFlyer->secondBandRange = (float) atof( argv[ 4 ] );
         m_curFlyer->thirdBandRange = (float) atof( argv[ 5 ] );
         break;

      //------------------------------------------------------------------ 40 FlyerSound
      case Cmd_FlyerSound:
         if( argc != 5 )
         {
            con->printf( "flyerSound: startup shutdown fly damagedFly" );
            break;
         }
         if( m_curFlyer == 0 )
         {
            con->printf( "must do new flyer first" );
            break;
         }
         m_curFlyer->startupSound = atoi( argv[ 1 ] );
         m_curFlyer->shutdownSound = atoi( argv[ 2 ] );
         m_curFlyer->flySound = atoi( argv[ 3 ] );
         m_curFlyer->damagedFlySound = atoi( argv[ 4 ] );
         break;

      //------------------------------------------------------------------ 41 translucentCockpit
      case Cmd_translucentCockpit:
         m_curVehicle->translucent = 1;
         break;

      // newMountPoint( <id>, <size S/M/L>, <name>, <mountable type> ... ): finds or appends the mount
      // point row with the id (at most twelve rows), then sets its size, name and the set of
      // mountable types it permits.
      case Cmd_newMountPoint:
      {
         Int32 i;                                                               // one counter for both loops
         Vector<MountPointDefinition> *vec = m_curMountVec;
         if( vec->size() >= 12 )
         {
            con->printf( "newMountPoint: vehicle already has the max # of mount points (%d)", 12 );
            break;
         }
         const Int32 key = atoi( argv[ 1 ] );
         MountPointDefinition *row = 0;
         for( i = 0; i < vec->size(); i++ )
            if( (*vec)[ i ].key == key )
            {
               row = &(*vec)[ i ];
               break;
            }
         if( row == 0 )
         {
            vec->increment();
            row = &vec->last();
            memset( row, 0, 0x10 );
            row->key = key;
         }
         switch( argv[ 2 ][ 0 ] )
         {
            case 'S': case 's':  row->sizeClass = 0;  break;
            case 'M': case 'm':  row->sizeClass = 1;  break;
            case 'L': case 'l':  row->sizeClass = 2;  break;
            default:             row->sizeClass = 3;  break;
         }
         row->nameCode = damageFindComponentCode( argv[ 3 ] );
         row->allowedComponentTypes = 0;
         for( i = 4; i < argc; i++ )
            row->allowedComponentTypes |= findMountableTypeByName( argv[ i ] );
         m_curMountPoint = (UInt32) row;
         break;
      }

      // newHardPoint( <id>, <size S/M/L>, <position T/B/L/I>, <mount name>, x, y, z, a1, a2, a3, a4 ):
      // finds or appends the hard point row with the id.  The angles interleave: a1 and a3 limit the
      // x and z of one aim limit, a2 and a4 the other.
      case Cmd_newHardPoint:
      {
         const Int32 mountCode = damageFindComponentCode( argv[ 4 ] );
         Vector<HardPointDefinition> *vec = m_curHardVec;
         HardPointDefinition *row = 0;
         const Int32 key = atoi( argv[ 1 ] );
         for( int i = 0; i < vec->size(); i++ )
            if( (*vec)[ i ].key == key )
            {
               row = &(*vec)[ i ];
               break;
            }
         if( row == 0 )
         {
            vec->increment();
            row = &vec->last();
            memset( row, 0, 0x5c );
            row->key = key;
         }
#if STARSIEGE_VERSION >= 1004
         else if( !gDatScriptsLoading )
            break;
#endif
         switch( argv[ 2 ][ 0 ] )
         {
            case 'S': case 's':  row->sizeClass = MountSmall;  break;
            case 'M': case 'm':  row->sizeClass = MountMedium;  break;
            case 'L': case 'l':  row->sizeClass = MountLarge;  break;
            default:             row->sizeClass = MountXLarge;  break;
         }
         switch( argv[ 3 ][ 0 ] )
         {
            case 'I': case 'i':  row->restAngleKind = 4;  break;
            case 'T': case 't':  row->restAngleKind = RestForward;  break;
            case 'B': case 'b':  row->restAngleKind = RestBackward;  break;
            case 'L': case 'l':  row->restAngleKind = RestLeft;  break;
            default:             row->restAngleKind = RestRight;  break;
         }
         row->nodeName[ 0 ] = 0;
         row->mountCode = mountCode;
         row->damage = -1.0f;
         datSetPoint( row->positionOffset, (float) atof( argv[ 5 ] ), (float) atof( argv[ 6 ] ), (float) atof( argv[ 7 ] ) );
         datSetPoint( row->minimumAimAngles, (float) ( atof( argv[ 8 ] ) * DAT_DEG_TO_RAD ), 0.0f, (float) ( atof( argv[ 10 ] ) * DAT_DEG_TO_RAD ) );
         datSetPoint( row->maximumAimAngles, (float) ( atof( argv[ 9 ] ) * DAT_DEG_TO_RAD ), 0.0f, (float) ( atof( argv[ 11 ] ) * DAT_DEG_TO_RAD ) );
         m_curHardPoint = row;
         break;
      }

      //------------------------------------------------------------------ 51 hardPointDamage
      case Cmd_hardPointDamage:
         m_curHardPoint->damage = (float) atof( argv[ 1 ] );
         break;

      // hardPointSpecial writes the hard point newHardPoint last made, with no guard.
      case Cmd_hardPointSpecial:
         m_curHardPoint->special = atoi( argv[ 1 ] );
         break;

      // The same as newHardPoint, except that the mount name is compared with "none" and kept as
      // the node name when it matches.
      case Cmd_newHardPointExt:
      {
         const Int32 mountCode = damageFindComponentCode( argv[ 4 ] );
         Vector<HardPointDefinition> *vec = m_curHardVec;
         HardPointDefinition *row = 0;
         const Int32 key = atoi( argv[ 1 ] );
         for( int i = 0; i < vec->size(); i++ )
            if( (*vec)[ i ].key == key )
            {
               row = &(*vec)[ i ];
               break;
            }
         if( row == 0 )
         {
            vec->increment();
            row = &vec->last();
            memset( row, 0, 0x5c );
            row->key = key;
         }
         switch( argv[ 2 ][ 0 ] )
         {
            case 'S': case 's':  row->sizeClass = 0;  break;
            case 'M': case 'm':  row->sizeClass = 1;  break;
            case 'L': case 'l':  row->sizeClass = 2;  break;
            default:             row->sizeClass = 3;  break;
         }
         switch( argv[ 3 ][ 0 ] )
         {
            case 'I': case 'i':  row->restAngleKind = 4;  break;
            case 'T': case 't':  row->restAngleKind = 0;  break;
            case 'B': case 'b':  row->restAngleKind = 1;  break;
            case 'L': case 'l':  row->restAngleKind = 2;  break;
            default:             row->restAngleKind = 3;  break;
         }
         if( stricmp( argv[ 4 ], "none" ) == 0 )
            strcpy( row->nodeName, argv[ 4 ] );
         row->mountCode = mountCode;
         datSetPoint( row->positionOffset, (float) atof( argv[ 5 ] ), (float) atof( argv[ 6 ] ), (float) atof( argv[ 7 ] ) );
         datSetPoint( row->minimumAimAngles, (float) ( atof( argv[ 8 ] ) * DAT_DEG_TO_RAD ), 0.0f, (float) ( atof( argv[ 10 ] ) * DAT_DEG_TO_RAD ) );
         datSetPoint( row->maximumAimAngles, (float) ( atof( argv[ 9 ] ) * DAT_DEG_TO_RAD ), 0.0f, (float) ( atof( argv[ 11 ] ) * DAT_DEG_TO_RAD ) );
         m_curHardPoint = row;
         break;
      }

      // newComponent( <name>, <type>, <parent>, <mass>, <string tag> ): finds the row with this name
      // or appends one, then writes every field.  A zero tag prints a complaint after the stores.
      case Cmd_newComponent:
      {
         const Int32 nameCode = damageFindComponentCode( argv[ 1 ] );
         const Int32 typeCode = damageFindComponentCode( argv[ 2 ] );
         Vector<ComponentDefinition> *vec = m_curCompVec;
         ComponentDefinition *row = 0;
         for( int i = 0; i < vec->size(); i++ )
            if( (*vec)[ i ].nameCode == nameCode )
            {
               row = &(*vec)[ i ];
               break;
            }
         if( row == 0 )
         {
            vec->increment();
            row = &vec->last();
         }
         row->nameCode = nameCode;
         row->typeCode = typeCode;
         row->parentCode = damageFindComponentCode( argv[ 3 ] );
         row->hitPoints = (float) atof( argv[ 4 ] );
         row->stringTag = atoi( argv[ 5 ] );
         if( row->stringTag == 0 )
            Console->printf( "NewComponent:: no id tag on component %s on vehicle id %d", argv[ 1 ], m_curVehicle->definitionId );
         break;
      }

      // newConfiguration( <containee>, <container>, <value> ): finds the row matching both names or
      // appends one, then stores the two codes and the value.
      case Cmd_newConfiguration:
      {
         const Int32 containee = damageFindComponentCode( argv[ 1 ] );
         const Int32 container = damageFindComponentCode( argv[ 2 ] );
         Vector<ConfigurationDefinition> *vec = m_curConfigVec;
         ConfigurationDefinition *row = 0;
         for( int i = 0; i < vec->size(); i++ )
            if( (*vec)[ i ].containeeCode == containee && (*vec)[ i ].containerCode == container )
            {
               row = &(*vec)[ i ];
               break;
            }
         if( row == 0 )
         {
            vec->increment();
            row = &vec->last();
         }
         row->containeeCode = containee;
         row->containerCode = container;
         row->value = (float) atof( argv[ 3 ] );
         break;
      }

      // newArmor( <id>, <type name, unread>, 9 floats ): registers the armor record; it becomes both
      // the current component entry and the target of armorInfoSpecial.  No argc test.
      case Cmd_newArmor:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ArmorDefinition *rec = (ArmorDefinition *) armorFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( rec->defined && !gDatScriptsLoading )
            break;
         rec->defined = 1;
#endif
         rec->id = key;
         rec->typeBit = CompTypeArmor;
         rec->specialRowCount = 0;
         rec->concussiveShrug = (float) atof( argv[ 3 ] );
         rec->electricalShrug = (float) atof( argv[ 4 ] );
         rec->thermalShrug = (float) atof( argv[ 5 ] );
         rec->concussiveEffective = (float) atof( argv[ 6 ] );
         rec->electricalEffective = (float) atof( argv[ 7 ] );
         rec->thermalEffective = (float) atof( argv[ 8 ] );
         rec->queryValue = (float) atof( argv[ 9 ] );
         rec->balanceRate = (float) atof( argv[ 10 ] );
         rec->repairRate = (float) atof( argv[ 11 ] );
         rec->isArmorRow = 1;
         registerOrReplaceEntry( key, (SSComponent *) rec, manager );
         m_curEntry = (UInt8 *) rec;
         m_curArmor = (UInt8 *) rec;
         break;
      }

      // armorInfoSpecial( <projectile id>, <shrug>, <effective> ): appends a special row to the
      // current armor.  Nothing guards the count: the scripts give each armor two rows.
      case Cmd_armorInfoSpecial:
      {
         const Int32 n = curArmor()->specialRowCount++;
         curArmor()->specialRows[ n ].projectileId = atoi( argv[ 1 ] );
         curArmor()->specialRows[ n ].shrug = (float) atof( argv[ 2 ] );
         curArmor()->specialRows[ n ].effective = (float) atof( argv[ 3 ] );
         break;
      }

      case Cmd_newECM:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ECMDefinition *row = (ECMDefinition *) ecmFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeEcm;
         row->queryValue = (float) atof( argv[ 3 ] );
         row->drainRate = (float) atof( argv[ 4 ] );
         row->radius = (float) atof( argv[ 5 ] );
         row->strength = (float) atof( argv[ 6 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newBattery:
      {
         const Int32 key = atoi( argv[ 1 ] );
         BatteryDefinition *row = findOrCreateBatteryTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeBattery;
         row->capacity = (float) atof( argv[ 3 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      //------------------------------------------------------------------ 95 newThermal
      // newThermal( <id>, <unused>, <a>, <b>, <c>, <d> ): the thermal subsystem row, type bit 0x100; the floats as newECM.
      case Cmd_newThermal:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ThermalDiffuserDefinition *row = findOrCreateThermalTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeThermal;
         row->queryValue = (float) atof( argv[ 3 ] );
         row->drainRate = (float) atof( argv[ 4 ] );
         row->radius = (float) atof( argv[ 5 ] );
         row->strength = (float) atof( argv[ 6 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      // newMountable( <id>, <type name> ): a bare component row with that id and mountable type,
      // registered and made current; the mountableInfo1 and mountableInfo2 commands then fill it.
      case Cmd_newMountable:
      {
         const Int32 key = atoi( argv[ 1 ] );
         MountableDefinition *row = new MountableDefinition;
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = findMountableTypeByName( argv[ 2 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_mountInfo1:
      case Cmd_engineInfo1:
      case Cmd_sensorInfo1:
      case Cmd_reactorInfo1:
      case Cmd_shieldInfo1:
      case Cmd_cloakInfo1:
      case Cmd_armorInfo1:
      case Cmd_computerInfo1:
         if( argc < 7 && argc > 8 )
         {
            con->printf( "mountableInfo1 shortNameTag longNameTag smBmp smDsabldBmp lgBmp lgDsabldBmp" );
            break;
         }
         if( m_curEntry == 0 )
         {
            con->printf( "must do newWeapon first" );
            break;
         }
         curEntry()->firstLabelTag = atoi( argv[ 1 ] );
         curEntry()->secondLabelTag = atoi( argv[ 2 ] );
         strcpy( curEntry()->smallIconA, argv[ 3 ] );
         strcpy( curEntry()->smallIconB, argv[ 4 ] );
         strcpy( curEntry()->largeIconA, argv[ 5 ] );
         strcpy( curEntry()->largeIconB, argv[ 6 ] );
         curEntry()->optionalInfo = 0;
         if( argc == 8 )
            curEntry()->optionalInfo = atoi( argv[ 7 ] );
         break;

      case Cmd_mountInfo2:
      case Cmd_engineInfo2:
      case Cmd_sensorInfo2:
      case Cmd_reactorInfo2:
      case Cmd_shieldInfo2:
      case Cmd_cloakInfo2:
      case Cmd_armorInfo2:
      case Cmd_computerInfo2:
         if( argc != 7 )
         {
            con->printf( "mountableInfo2 techLevel techBase combatValue mass size maxDamage" );
            break;
         }
         if( m_curEntry == 0 )
         {
            con->printf( "must do newMountable first" );
            break;
         }
         curEntry()->maxAgg = atoi( argv[ 1 ] );
         switch( argv[ 2 ][ 0 ] )
         {
            case 'c': case 'C':  curEntry()->techMask = 1;  break;
            case 'h': case 'H':  curEntry()->techMask = 2;  break;
            case 'x': case 'X':  curEntry()->techMask = 4;  break;
            case 'a': case 'A':  curEntry()->techMask = 7;  break;
            default:  break;
         }
         curEntry()->flatSum = (float) atof( argv[ 3 ] );
         curEntry()->scaledSum = (float) atof( argv[ 4 ] );
         switch( argv[ 5 ][ 0 ] )
         {
            case 's': case 'S':  curEntry()->sizeCode = 0;  break;
            case 'm': case 'M':  curEntry()->sizeCode = 1;  break;
            case 'l': case 'L':  curEntry()->sizeCode = 2;  break;
            case 'x': case 'X':  curEntry()->sizeCode = 3;  break;
            default:
               curEntry()->sizeCode = 4;
               Console->printf( "bad size for mountable id %d (%s), must be one of SMLX",
                                curEntry()->key,
                                SimTagDictionary::getString( manager, curEntry()->secondLabelTag ) );
               break;
         }
         curEntry()->hitPoints = (float) atof( argv[ 6 ] );
         break;

      case Cmd_newCloak:
      {
         const Int32 key = atoi( argv[ 1 ] );
         CloakDefinition *row = findOrCreateCloakTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeCloak;
         row->drainLimit = (float) ( atof( argv[ 2 ] ) * 0.01L );
         row->defB8 = (float) atof( argv[ 3 ] );
         row->defBC = (float) atof( argv[ 4 ] );
         row->dropRollLevel = (float) atof( argv[ 5 ] );
         row->rollScale = (float) atof( argv[ 6 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newEngine:
      {
         const Int32 key = atoi( argv[ 1 ] );
         EngineDefinition *rec = engineFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( rec->defined && !gDatScriptsLoading )
            break;
         rec->defined = 1;
#endif
         rec->id = key;
         rec->typeBit = CompTypeEngine;
         rec->speedFactor = (float) atof( argv[ 2 ] );
         rec->accelSteeringFactor = (float) atof( argv[ 3 ] );
         rec->lossLerpBC = (float) atof( argv[ 4 ] );
         registerOrReplaceEntry( key, (SSComponent *) rec, manager );
         m_curEntry = (UInt8 *) rec;
         break;
      }

      case Cmd_newReactor:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ReactorDefinition *rec = findOrCreateReactorTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( rec->defined && !gDatScriptsLoading )
            break;
         rec->defined = 1;
#endif
         rec->id = key;
         rec->typeBit = CompTypeReactor;
         rec->outputRate = (float) atof( argv[ 2 ] );
         rec->baseCapacity = (float) atof( argv[ 3 ] );
         if( argc == 5 )
            rec->meltdownDamage = (float) atof( argv[ 4 ] );   // stable build: was atoi, which cut datReactor.cs's 382.5 to 382
         else
            rec->meltdownDamage = 250.0f;
         m_curReactor = (UInt8 *) rec;
         registerOrReplaceEntry( key, (SSComponent *) rec, manager );
         m_curEntry = (UInt8 *) rec;
         break;
      }

      case Cmd_newShield:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ShieldDefinition *rec = shieldFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( rec->defined && !gDatScriptsLoading )
            break;
         rec->defined = 1;
#endif
         rec->id = key;
         rec->typeBit = CompTypeShield;
         rec->capacity = (float) atof( argv[ 2 ] );
         rec->rechargeRate = (float) atof( argv[ 3 ] );
         rec->defBC = (float) atof( argv[ 4 ] );
         rec->efficiency = (float) atof( argv[ 5 ] );
         m_curShield = (UInt8 *) rec;
         registerOrReplaceEntry( key, (SSComponent *) rec, manager );
         m_curEntry = (UInt8 *) rec;
         break;
      }

      case Cmd_newModulator:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ShieldModulatorDefinition *row = findOrCreateModulatorTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeShieldModulator;
         row->defB4 = (float) atof( argv[ 3 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newAmplifier:
      {
         const Int32 key = atoi( argv[ 1 ] );
         ShieldAmplifierDefinition *row = findOrCreateAmplifierTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeShieldAmplifier;
         row->defB4 = (float) atof( argv[ 3 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newCapacitor:
      {
         const Int32 key = atoi( argv[ 1 ] );
         CapacitorDefinition *row = (CapacitorDefinition *) capacitorFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = findMountableTypeByName( argv[ 2 ] );
         row->capacity = (float) atof( argv[ 3 ] );
         row->rechargeRate = (float) atof( argv[ 4 ] );
         row->overdrawDamageChance = (float) atof( argv[ 5 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

#define DAT_COMPUTER_FLAG( field, idx )                                                 \
         if( tolower( argv[ idx ][ 0 ] ) == 't' )                                       \
            rec->field = 0.0f;                                                          \
         else if( tolower( argv[ idx ][ 0 ] ) == 'f' )                                  \
            rec->field = 2.0f;                                                          \
         else                                                                           \
            rec->field = (float) atof( argv[ idx ] );
      case Cmd_newComputer:
         if( argc == 9 )
         {
            const Int32 key = atoi( argv[ 1 ] );
            ComputerDefinition *rec = (ComputerDefinition *) ssComputerFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
            if( rec->defined && !gDatScriptsLoading )
               break;
            rec->defined = 1;
#endif
            rec->id = key;
            rec->typeBit = findMountableTypeByName( argv[ 2 ] );
            rec->zoom = (float) atof( argv[ 3 ] );
            if( rec->zoom > 1.0f )
               break;
            if( rec->zoom < 0.0f )
               break;
            rec->scanRange = (float) atof( argv[ 4 ] );
            DAT_COMPUTER_FLAG( leadThreshold, 5 )
            DAT_COMPUTER_FLAG( labelsThreshold, 6 )
            DAT_COMPUTER_FLAG( closestThreshold, 7 )
            DAT_COMPUTER_FLAG( autoThreshold, 8 )
            registerOrReplaceEntry( key, (SSComponent *) rec, manager );
            m_curEntry = (UInt8 *) rec;
         }
         break;
#undef DAT_COMPUTER_FLAG

      case Cmd_newBooster:
      {
         const Int32 key = atoi( argv[ 1 ] );
         BoosterDefinition *row = (BoosterDefinition *) boosterFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = findMountableTypeByName( argv[ 2 ] );
         row->performanceScale = (float) atof( argv[ 3 ] );
         row->capacity = (float) atof( argv[ 4 ] );
         row->drainRate = (float) atof( argv[ 5 ] );
         row->rechargeRate = (float) atof( argv[ 6 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newRepair:
      {
         const Int32 key = atoi( argv[ 1 ] );
         RepairModDefinition *row = findOrCreateRepairTypeRow( key );
#if STARSIEGE_VERSION >= 1004
         if( row->defined && !gDatScriptsLoading )
            break;
         row->defined = 1;
#endif
         row->id = key;
         row->typeBit = CompTypeNanoRepair;
         row->repairRate = (float) atof( argv[ 3 ] );
         row->drainRate = (float) atof( argv[ 4 ] );
         registerOrReplaceEntry( key, (SSComponent *) row, manager );
         m_curEntry = (UInt8 *) row;
         break;
      }

      case Cmd_newSensor:
      {
         const Int32 key = atoi( argv[ 1 ] );
         m_curSensor = (UInt8 *) ssSensorFindOrCreate( key );
#if STARSIEGE_VERSION >= 1004
         if( curSensor()->defined && !gDatScriptsLoading )
         {
            m_curSensor = 0;
            break;
         }
         curSensor()->defined = 1;
#endif
         curSensor()->typeBit = CompTypeSensor;
         curSensor()->id = key;
         curSensor()->rangeFactor = (float) atof( argv[ 2 ] );
         registerOrReplaceEntry( key, (SSComponent *) m_curSensor, manager );
         m_curEntry = m_curSensor;
         break;
      }

      case Cmd_sensorMode:
      {
         float *row = ( argv[ 1 ][ 0 ] == 'a' || argv[ 1 ][ 0 ] == 'A' )
            ? curSensor()->modes[ 0 ].values
            : curSensor()->modes[ 1 ].values;
         row[ 0 ]  = (float) atof( argv[ 2 ] );
         row[ 1 ]  = (float) atof( argv[ 3 ] );
         row[ 2 ]  = (float) atof( argv[ 4 ] );
         row[ 3 ]  = (float) atof( argv[ 5 ] );
         row[ 4 ]  = (float) atof( argv[ 6 ] );
         row[ 5 ]  = (float) atof( argv[ 7 ] );
         row[ 6 ]  = (float) atof( argv[ 8 ] );
         row[ 7 ]  = (float) atof( argv[ 9 ] );
         row[ 8 ]  = (float) atof( argv[ 10 ] );
         row[ 9 ]  = (float) atof( argv[ 11 ] );
         row[ 10 ] = (float) atof( argv[ 12 ] );
         row[ 11 ] = (float) atof( argv[ 13 ] );
         break;
      }

#if STARSIEGE_VERSION < 1004
      // 1.004 moves the three allow commands ahead of the data-script gate: the copy above.
      // allowVehicle( <id | keyword>, <bool> ): sets whether a vehicle may be chosen.  The keywords
      // (all, all_tanks, all_hercs, all_human, all_cybrid, display) apply to a family of definitions;
      // otherwise the id names one, and an unknown id is ignored.
      case Cmd_allowVehicle:
      {
         if( argc != 3 )
         {
            Console->printf( "allowVehicle(<short name or id>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_tanks, all_hercs, all_human, all_cybrid, display" );
            Console->printf( "  examples:" );
            Console->printf( "    allowVehicle(\"all\", true);     #allow all vehicles" );
            Console->printf( "    allowVehicle(5, false);        #don't allow basilisks" );
            Console->printf( "    allowVehicle(\"display\", true); #display all vehicles that are allowed" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = VehicleAllowAll;
         else if( stricmp( argv[ 1 ], "all_tanks" ) == 0 )
            mode = VehicleAllowTanks;
         else if( stricmp( argv[ 1 ], "all_hercs" ) == 0 )
            mode = VehicleAllowHercs;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = VehicleAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = VehicleAllowCybrid;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = VehicleAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            VehicleDefinition *def = ssVehicleDefRecord( id );
            if( def != 0 )
               def->allowed = allow;
            break;
         }
         VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
         for( int j = 0; j < defs->size(); j++ )
         {
            switch( mode )
            {
               case VehicleAllowAll:
                  (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowTanks:
                  if( (*defs)[ j ]->family == 1 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowHercs:
                  if( (*defs)[ j ]->family == 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowHuman:
                  if( ( (*defs)[ j ]->techMask & 2 ) != 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowCybrid:
                  if( ( (*defs)[ j ]->techMask & 1 ) != 0 )
                     (*defs)[ j ]->allowed = allow;
                  break;
               case VehicleAllowDisplay:
                  if( (*defs)[ j ]->allowed == allow )
                     Console->printf( "%d, %s", (*defs)[ j ]->definitionId,
                                      SimTagDictionary::getString( (*defs)[ j ]->displayNameTag ) );
                  break;
            }
         }
         break;
      }

      // allowComponent( <id | keyword>, <bool> ): sets whether a component may be chosen.  The
      // keywords (all, all_common, all_alien, all_human, all_cybrid, display) apply to a group of
      // entries; otherwise the id names one, and an unknown id is ignored.
      case Cmd_allowComponent:
      {
         if( argc != 3 )
         {
            Console->printf( "allowComponent(<short name or id>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_common, all_human, all_cybrid, all_alien, display" );
            Console->printf( "  examples:" );
            Console->printf( "    allowComponent(\"all\", true);     #allow all components" );
            Console->printf( "    allowComponent(133, false);      #don't allow zeta reactor" );
            Console->printf( "    allowComponent(\"display\", true); #display all components that are allowed" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = ComponentAllowAll;
         else if( stricmp( argv[ 1 ], "all_common" ) == 0 )
            mode = ComponentAllowCommon;
         else if( stricmp( argv[ 1 ], "all_alien" ) == 0 )
            mode = ComponentAllowAlien;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = ComponentAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = ComponentAllowCybrid;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = ComponentAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            SSComponent *entry = findRegistryEntryByKey( id );
            if( entry != 0 )
               entry->allowed = allow;
         }
         else
         {
            VectorPtr<SSComponent *> *registry = &g_ssComponentEntries;
            for( int j = 0; j < registry->size(); j++ )
            {
               switch( mode )
               {
                  case ComponentAllowAll:
                     (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowCommon:
                  {
                     int n = 0;
                     if( (*registry)[ j ]->techMask & 2 ) n++;
                     if( (*registry)[ j ]->techMask & 1 ) n++;
                     if( (*registry)[ j ]->techMask & 4 ) n++;
                     if( n > 1 )
                        (*registry)[ j ]->allowed = allow;
                     break;
                  }
                  case ComponentAllowAlien:
                     if( ( (*registry)[ j ]->techMask & 4 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~4u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowHuman:
                     if( ( (*registry)[ j ]->techMask & 2 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~2u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowCybrid:
                     if( ( (*registry)[ j ]->techMask & 1 ) != 0 )
                        if( ( (*registry)[ j ]->techMask & ~1u ) == 0 )
                           (*registry)[ j ]->allowed = allow;
                     break;
                  case ComponentAllowDisplay:
                     if( (*registry)[ j ]->allowed == allow )
                        Console->printf( "%d, %s", (*registry)[ j ]->key,
                                         SimTagDictionary::getString( (*registry)[ j ]->secondLabelTag ) );
                     break;
               }
            }
         }
         break;
      }

      // allowWeapon( <id | keyword>, <bool> ): the same shape as allowComponent over the weapon types.
      case Cmd_allowWeapon:
      {
         if( argc != 3 )
         {
            Console->printf( "allowWeapon(<short name or keyword>, <bool>);" );
            Console->printf( "  keywords:" );
            Console->printf( "    all, all_common, all_human, all_cybrid, all_alien" );
            Console->printf( "    all_ammo, all_energy, all_locking" );
            Console->printf( "  examples:" );
            Console->printf( "    allowWeapon(\"all\", true);    #allow all weapons" );
            Console->printf( "    allowWeapon(101, false);      #don't allow lasers" );
            Console->printf( "    allowWeapon(\"display\", true); #display all weapons that are allowed" );
            break;
         }
         const bool allow = ( stricmp( argv[ 2 ], "true" ) == 0 );
         int mode = 0;
         if( stricmp( argv[ 1 ], "all" ) == 0 )
            mode = WeaponAllowAll;
         else if( stricmp( argv[ 1 ], "all_common" ) == 0 )
            mode = WeaponAllowCommon;
         else if( stricmp( argv[ 1 ], "all_alien" ) == 0 )
            mode = WeaponAllowAlien;
         else if( stricmp( argv[ 1 ], "all_human" ) == 0 )
            mode = WeaponAllowHuman;
         else if( stricmp( argv[ 1 ], "all_cybrid" ) == 0 )
            mode = WeaponAllowCybrid;
         else if( stricmp( argv[ 1 ], "all_ammo" ) == 0 )
            mode = WeaponAllowAmmo;
         else if( stricmp( argv[ 1 ], "all_energy" ) == 0 )
            mode = WeaponAllowEnergy;
         else if( stricmp( argv[ 1 ], "all_locking" ) == 0 )
            mode = WeaponAllowLocking;
         else if( stricmp( argv[ 1 ], "display" ) == 0 )
            mode = WeaponAllowDisplay;

         if( mode == 0 )
         {
            const Int32 id = atoi( argv[ 1 ] );
            SSWeaponTypeDefinition *weapon = (SSWeaponTypeDefinition *) findGlobalTypeById( id );
            if( weapon != 0 )
               weapon->allowed = allow;
            break;
         }
         VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
         for( int j = 0; j < types->size(); j++ )
         {
            if( (*types)[ j ]->weaponId < 100 )
               continue;
            switch( mode )
            {
               case WeaponAllowAll:
                  (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowCommon:
               {
                  int n = 0;
                  if( (*types)[ j ]->classMask & 2 ) n++;
                  if( (*types)[ j ]->classMask & 1 ) n++;
                  if( (*types)[ j ]->classMask & 4 ) n++;
                  if( n > 1 )
                     (*types)[ j ]->allowed = allow;
                  break;
               }
               case WeaponAllowAlien:
                  if( ( (*types)[ j ]->classMask & 4 ) != 0 && ( (*types)[ j ]->classMask & ~4 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowHuman:
                  if( ( (*types)[ j ]->classMask & 2 ) != 0 && ( (*types)[ j ]->classMask & ~2 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowCybrid:
                  if( ( (*types)[ j ]->classMask & 1 ) != 0 && ( (*types)[ j ]->classMask & ~1 ) == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowAmmo:
                  if( (*types)[ j ]->usesAmmo != 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowEnergy:
                  if( (*types)[ j ]->usesAmmo == 0 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowLocking:
                  if( (*types)[ j ]->hasChargeTime != 0
                      || (*types)[ j ]->weaponId == 0x6e
                      || (*types)[ j ]->weaponId == 0x96 )
                     (*types)[ j ]->allowed = allow;
                  break;
               case WeaponAllowDisplay:
                  if( (*types)[ j ]->allowed == allow )
                     Console->printf( "%d, %s", (*types)[ j ]->weaponId,
                                      SimTagDictionary::getString( (*types)[ j ]->longNameTag ) );
                  break;
            }
         }
         break;
      }
#endif

      default:
         break;
   }
   return 0;
}

// Tears down the definition registries; the base destructor is the compiler's.
//@WRITTEN 0x00419b24 DatPlugin::~DatPlugin
DatPlugin::~DatPlugin()
{
   typedef Vector<HardPointDefinition> HardPointVector;
   VectorPtr<VehicleDefinition *> *vehicles = &gSsVehicleDefinitions;
   for( Int32 i = 0; i < vehicles->size(); i++ )
      delete (*vehicles)[ i ];
   vehicles->clear();
   vehicles->compact();

   VectorPtr<SSWeaponTypeDefinition*> *weapons = &gSsWeaponTypes;
   for( Int32 i = 0; i < weapons->size(); i++ )
      ::operator delete( (*weapons)[ i ] );
   weapons->clear();
   weapons->compact();

   VectorPtr<SSProjectileDefinitionRecord*> *projectiles = &gSsProjectileDefinitions;
   for( Int32 i = 0; i < projectiles->size(); i++ )
      ::operator delete( (*projectiles)[ i ] );
   projectiles->clear();
   projectiles->compact();

   VectorPtr<SSTurretDefinition*> *turrets = &gSsTurretDefinitions;
   for( Int32 i = 0; i < turrets->size(); i++ )
   {
      SSTurretDefinition *t = (*turrets)[ i ];
      if( t )
      {
         delete[] t->shapeName;
         delete[] t->hulkName;
         delete[] t->fireNet;
         t->hardPoints.~HardPointVector();
         ::operator delete( t );
      }
   }
   turrets->clear();
   turrets->compact();

   VectorPtr<SSComponent*> *components = &g_ssComponentEntries;
   for( Int32 i = 0; i < components->size(); i++ )
      ::operator delete( (*components)[ i ] );
   components->clear();
   components->compact();

   gSsShieldTypeRows.clear();       gSsShieldTypeRows.compact();
   gSsModulatorRows.clear();        gSsModulatorRows.compact();
   gSsAmplifierRows.clear();        gSsAmplifierRows.compact();
   gSsCapacitorRegistry.clear();    gSsCapacitorRegistry.compact();
   gSsRepairRows.clear();           gSsRepairRows.compact();
   gSsBoosterRegistry.clear();      gSsBoosterRegistry.compact();
   gSsSensorRegistry.clear();       gSsSensorRegistry.compact();
   gSsReactorTypeRows.clear();      gSsReactorTypeRows.compact();
   gSsBatteryTypeRows.clear();      gSsBatteryTypeRows.compact();
   gSsEngineRegistry.clear();       gSsEngineRegistry.compact();
   gSsCloakRows.clear();            gSsCloakRows.compact();
   gSsEcmRegistry.clear();          gSsEcmRegistry.compact();
   gSsThermalRows.clear();          gSsThermalRows.compact();
   gSsArmorRegistry.clear();        gSsArmorRegistry.compact();
}

// The virtual destructor of every definition class: the two tables are deleted element by
// element when present, then the four lists in reverse member order.
//@WRITTEN 0x00419dcc VehicleDefinition::~VehicleDefinition
VehicleDefinition::~VehicleDefinition()
{
   if( regionNodeIndices != 0 )
   {
      for( int i = 0; i < regionNodeIndices->size(); i++ )
         delete ( *regionNodeIndices )[ i ];
      delete regionNodeIndices;
   }
   if( auxiliaryNodeIndices != 0 )
   {
      for( int i = 0; i < auxiliaryNodeIndices->size(); i++ )
         delete ( *auxiliaryNodeIndices )[ i ];
      delete auxiliaryNodeIndices;
   }
}

// startFrame / endFrame are inline in the class body.


