#ifndef _SSDATPLUGININLINE_H_
#define _SSDATPLUGININLINE_H_

//
// ssDatPluginInline.h -- the DatPlugin class and its four current-record Vector cursors.
//
// bcc32 -Jg emits every member of a class template the moment the instance is named, even by a pointer
// (borland-pitfalls 27).  Vector<MountPointDefinition> and its three siblings are named only by the cursors
// below, so they live here and only a file that builds or drives the plugin includes this header.  The
// weapon, turret and component records stay in ssDatPlugin.h.
//
// DatPlugin is the original console plugin that owns the data / datablock commands (PK0396; the
// vehicle, component, weapon, inventory and allow* definition commands that scripts.vol calls while
// it loads). The callback and init are
// DatPlugin members.
//
//     vtable, six slots, this tree's SimConsolePlugin order:
//         [0] consoleCallback  (ONE function, a jump table)
//         [1] ~DatPlugin
//         [2] setManager  SimConsolePlugin's
//         [3] init             (117 addCommand calls, id-dispatched, callback 0, owner this)
//         [4] startFrame  its own `ret` (the bytes after it are padding)
//         [5] endFrame  its own `ret`
//     constructor (a body of its own, called from EarthSiegeGame::init):
//         SimConsolePlugin(), vptr, the singleton pointer set to this, then twelve dword stores
//         of zero.
//
// The constructor clears twelve of them and leaves six of the others as whatever
// operator new returned. Reproduced: those six have no store here.
//
// Slot meanings proven by round 2 (every creator arm stores them, every field arm
// reads one): in order, the hard point row hardPointDamage / hardPointSpecial write, the HercDefinition,
// the TankDefinition (a drone is one too), the FlyerDefinition, the definition the last
// creator built whatever its family, and then that definition's four embedded
// Vector headers.
// Round 3 (PK0396 step 3): the sensor record, the reactor row, the armour record,
// the shield row, the component entry (every component creator ends with it; Info1 / Info2
// read it unguarded but for a null test that prints "must do ... first").  The turret definition and the weapon type (both written by the PK0396 round 4 arms).
#include <simConsolePlugin.h>
#include <datPlugin.h>
#include <ssVehicleDefClasses.h>

class DatPlugin : public SimConsolePlugin
{
  public:
   SSWeaponTypeDefinition *m_curWeapon;   // cleared; the weapon type newWeapon built or found (0x17c bytes, SSWeaponTypeDefinition below)
   HardPointDefinition *m_curHardPoint;  // NOT cleared; the hard point row hardPointDamage / hardPointSpecial write (newHardPoint sets it)
   UInt32 m_curMountPoint;       // NOT cleared
   HercDefinition *m_curHerc;     // cleared; the HercDefinition newHerc built or found (the original record, 0x1a8 bytes)
   TankDefinition *m_curTank;     // NOT cleared; the TankDefinition newTank / newDrone built or found (0x1a8 bytes)
   FlyerDefinition *m_curFlyer;   // cleared; the FlyerDefinition newFlyer built or found (0x244 bytes)
   UInt8 *m_curSensor;     // cleared; the sensor record newSensor built (0x118 bytes), sensorMode's row base
   SSTurretDefinition *m_curTurret;       // cleared; the turret definition newTurret built or found (0x40 bytes)
   UInt8 *m_curReactor;    // cleared; the reactor type row newReactor built (0xc4 bytes)
   UInt8 *m_curArmor;      // cleared; the armour record newArmor built (0x160 bytes), armorInfoSpecial's target
   UInt8 *m_curShield;     // cleared; the shield type row newShield built (0xc4 bytes)
   UInt32 m_field38;       // NOT cleared
   UInt8 *m_curEntry;      // cleared; the current component entry (Info1 / Info2 fill it): the record the last creator built
   VehicleDefinition *m_curVehicle;   // cleared; the definition the LAST creator set, whatever its family (droneExplosion, vehiclePilotable, translucentCockpit, the list commands write it)
   Vector<MountPointDefinition> *m_curMountVec;   // cleared; the current definition's mount point Vector
   Vector<HardPointDefinition> *m_curHardVec;     // cleared; the current definition's hard point Vector
   Vector<ComponentDefinition> *m_curCompVec;     // NOT cleared; the current definition's component Vector
   Vector<ConfigurationDefinition> *m_curConfigVec;   // NOT cleared; the current definition's configuration Vector

   // The byte-pointer slots above, viewed as the records they hold.
   SSComponent    *curEntry()  const { return (SSComponent *) m_curEntry; }
   ArmorDefinition *curArmor()  const { return (ArmorDefinition *) m_curArmor; }
   SensorDefinition *curSensor() const { return (SensorDefinition *) m_curSensor; }

   // The ids registerHercCommands passes to addCommand, each read from its id load, with the
   // jump-table (121 entries, index = id) arm of each.  Arms are in the callback's
   // source order only where they are written; see DatPlugin::consoleCallback for the owed ones.
   enum CommandId
   {
      Cmd_newHerc                      =   1,
      Cmd_hercBase                     =   2,
      Cmd_hercPos                      =   3,
      Cmd_hercRot                      =   4,
      Cmd_hercAnim                     =   5,
      Cmd_hercFootprint                =   6,
      Cmd_hercCpit                     =   7,
      Cmd_hercColl                     =   8,
      Cmd_hercAI                       =   9,
      Cmd_newTank                      =  10,
      Cmd_TankBase                     =  11,
      Cmd_TankPos                      =  12,
      Cmd_TankRot                      =  13,
      Cmd_TankCpit                     =  14,
      Cmd_TankColl                     =  15,
      Cmd_tankAnim                     =  16,
      Cmd_tankSound                    =  17,
      Cmd_tankSlide                    =  18,
      Cmd_tankAI                       =  19,
      Cmd_vehicleArtillery             =  20,
      Cmd_newDrone                     =  21,
      Cmd_droneBase                    =  22,
      Cmd_dronePos                     =  23,
      Cmd_droneRot                     =  24,
      Cmd_droneColl                    =  25,
      Cmd_droneAnim                    =  26,
      Cmd_droneSound                   =  27,
      Cmd_droneSlide                   =  28,
      Cmd_droneExplosion               =  29,
      Cmd_newFlyer                     =  30,
      Cmd_FlyerBase                    =  31,
      Cmd_FlyerPos                     =  32,
      Cmd_FlyerRot                     =  33,
      Cmd_FlyerCpit                    =  34,
      Cmd_FlyerColl                    =  35,
      Cmd_FlyerExhaust                 =  36,
      Cmd_FlyerExhaustOffset           =  37,
      Cmd_FlyerAI                      =  38,
      Cmd_FlyerNav                     =  39,
      Cmd_FlyerSound                   =  40,
      Cmd_translucentCockpit           =  41,
      Cmd_defaultWeapons               =  42,
      Cmd_defaultMountables            =  43,
      Cmd_newTurret                    =  44,
      Cmd_turretBase                   =  45,
      Cmd_turretAI                     =  46,
      Cmd_vehiclePilotable             =  47,
      Cmd_newHardPoint                 =  48,
      Cmd_newMountPoint                =  49,
      Cmd_hardPointSpecial             =  50,
      Cmd_hardPointDamage              =  51,
      Cmd_newHardPointExt              =  52,
      Cmd_newComponent                 =  53,
      Cmd_newConfiguration             =  54,
      Cmd_newWeapon                    =  55,
      Cmd_weaponInfo1                  =  56,
      Cmd_weaponInfo2                  =  57,
      Cmd_weaponMuzzle                 =  58,
      Cmd_weaponGeneral                =  59,
      Cmd_weaponShot                   =  60,
      Cmd_weaponAmmo                   =  61,
      Cmd_weaponEnergy                 =  62,
      Cmd_newMissile                   =  63,
      Cmd_newBullet                    =  64,
      Cmd_newEnergy                    =  65,
      Cmd_newBeam                      =  66,
      Cmd_newMine                      =  67,
      Cmd_newBomb                      =  68,
      Cmd_newMountable                 =  69,
      Cmd_mountInfo1                   =  71,
      Cmd_mountInfo2                   =  72,
      Cmd_newEngine                    =  73,
      Cmd_engineInfo1                  =  74,
      Cmd_engineInfo2                  =  75,
      Cmd_newSensor                    =  76,
      Cmd_sensorInfo1                  =  77,
      Cmd_sensorInfo2                  =  78,
      Cmd_sensorMode                   =  79,
      Cmd_newReactor                   =  80,
      Cmd_reactorInfo1                 =  81,
      Cmd_reactorInfo2                 =  82,
      Cmd_newShield                    =  83,
      Cmd_shieldInfo1                  =  84,
      Cmd_shieldInfo2                  =  85,
      Cmd_newModulator                 =  86,
      Cmd_newAmplifier                 =  87,
      Cmd_newCapacitor                 =  88,
      Cmd_newBooster                   =  89,
      Cmd_newRepair                    =  90,
      Cmd_newCloak                     =  91,
      Cmd_cloakInfo1                   =  92,
      Cmd_cloakInfo2                   =  93,
      Cmd_newECM                       =  94,
      Cmd_newThermal                   =  95,
      Cmd_newBattery                   =  96,
      Cmd_newArmor                     =  97,
      Cmd_armorInfo1                   =  98,
      Cmd_armorInfo2                   =  99,
      Cmd_armorInfoSpecial             = 100,
      Cmd_newComputer                  = 101,
      Cmd_computerInfo1                = 102,   // never registered (init skips from newComputer to newBooster); the jump table sends it to the shared Info1 arm. Name inferred from the newX / XInfo1 / XInfo2 id pattern
      Cmd_computerInfo2                = 103,   // never registered; the jump table sends it to the shared Info2 arm
      Cmd_newFormation                 = 104,
      Cmd_inventoryComponentSet        = 105,
      Cmd_inventoryComponentAdjust     = 106,
      Cmd_inventoryWeaponSet           = 107,
      Cmd_inventoryWeaponAdjust        = 108,
      Cmd_inventoryVehicleSet          = 109,
      Cmd_inventoryVehicleAdjust       = 110,
      Cmd_inventoryPilotSet            = 111,
      Cmd_inventoryList                = 112,
      Cmd_getPlanet                    = 113,
      Cmd_addComponentToPlanetSalvage  = 114,
      Cmd_addWeaponToPlanetSalvage     = 115,
      Cmd_addComponentToStashSalvage   = 116,
      Cmd_addWeaponToStashSalvage      = 117,
      Cmd_allowVehicle                 = 118,
      Cmd_allowComponent               = 119,
      Cmd_allowWeapon                  = 120
   };

   void printArgsJoined( int argc, const char *argv[] );   // the inventory arms' echo of the call (non-virtual)

   DatPlugin();
   virtual ~DatPlugin();
   virtual const char *consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] );
   virtual void init();
   virtual void startFrame() {}
   virtual void endFrame() {}
};


extern DatPlugin *gDatPlugin;

#endif // _SSDATPLUGININLINE_H_
