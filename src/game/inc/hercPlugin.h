#ifndef _SSHERCPLUGIN_H_
#define _SSHERCPLUGIN_H_

//
// hercPlugin.h -- HercPlugin, the original game-layer console plugin, moved out of
// ssSquadOrder.cpp (which defines its members) so that EarthSiegeGame::init can new it in the
// original position.
//
#include <types.h>
#include <simConsolePlugin.h>
#include <resManager.h>
#include <g_pal.h>
#include <ssSquadOrder.h>
                                  // typedef is what makes main (the only other includer) emit Vector<FormationDefinition>

//
// The class, from its rtti descriptor: name "HercPlugin"
// sizeof 0xa4, destructor, one typed member Resource<GFXPalette> (descriptor)
// at its own place.  Six vtable slots, in this tree's SimConsolePlugin
// order:
//     [0] consoleCallback       -- below
//     [1] ~HercPlugin                                      -- below
//     [2] setManager  SimConsolePlugin's
//     [3] init -- below
//     [4] startFrame  SimConsolePlugin's
//     [5] endFrame  its own `ret`                       -- below
//
// THE layout, every byte accounted for:
//     SimConsolePlugin (vptr, manager, console)
//     four dwords and a byte, cleared by init's tail
//                     and read by NO instruction of the callback (tools/plugin_fields.py idiom: every
//                     `this` displacement of the callback differs per command)
//     palette (Resource<GFXPalette>, the RTTI member); the constructor clears it
// is its default constructor, the destructor's
//                    releaseResourceHandle( &palette, 0 ) its destructor
//     char[0x80], the buffer the value-returning arms sprintf into and return
//     0x24 + 0x80 == 0xa4 == the sizeof the descriptor states and operator new is given.
//
// The constructor is inline in init: operator new(0xa4),
// SimConsolePlugin(), vptr, the Resource() member, then registerPlugin.  It has no body of
// its own in the image, so it carries no written marker here.  Compiler-GENERATED/inline INSTANCES:
// that constructor; the Resource<GFXPalette> constructor and destructor inlined into it and into
// ~HercPlugin; and the `delete` in the scalar-deleting destructor.
//
// Registration. The original init news the plugin among the other plugins (between the two 0xc plugins
// at the vtables of FearMissionPlugin / ShellOpenPlugin). EarthSiegeGame::init
// (main.cpp) does the same in the same place: new HercPlugin and SimGame::registerPlugin,
// which sets the manager and console members and runs init() (ssSquadOrder.cpp). SimGame's setManager keeps the manager member on the
// Focused world's manager, as in the original.
class HercPlugin : public SimConsolePlugin
{
  public:
   UInt32               m_reserved[ 4 ];    // cleared by init; no reader in the callback
   UInt8                m_reservedByte;          // cleared by init (a BYTE store)
   Resource<GFXPalette> m_palette;          // the descriptor's one typed member
   char                 m_text[ 128 ];     // the arms' return buffer

   // The ids registerVehicleConsoleCommands passes to addCommand (each read from its
   // id load), with the jump-table (60 entries) target of each.  Ids 0, 2, 4, 5,
   // 6, 7, 11, 12, 13, 47 and 57 have no name and, like goto (3) and nightVision (15), index the
   // shared exit, which returns NULL.  Ids 1 and 53 have arms but no name.
   enum CommandId
   {
      Cmd_createVehAccessKey            =  1,
      Cmd_goto                          =  3,
      Cmd_CollisionDetail               =  8,
      Cmd_drop                          =  9,
      Cmd_redrop                        = 10,
      Cmd_fov                           = 14,
      Cmd_nightVision                   = 15,
      Cmd_order                         = 16,
      Cmd_orderSquadMate                = 17,
      Cmd_getVehicleName                = 18,
      Cmd_getVehicleAvailableMass       = 19,
      Cmd_setVehicleSpecialIdentity     = 20,
      Cmd_setShapeVisibility            = 21,
      Cmd_addVehicleMass                = 22,
      Cmd_setTurretOwner                = 23,
      Cmd_setHercOwner                  = 24,
      Cmd_setPilotId                    = 25,
      Cmd_getComponentCount             = 26,
      Cmd_getComponentId                = 27,
      Cmd_getWeaponCount                = 28,
      Cmd_getWeaponId                   = 29,
      Cmd_componentIsInPlanetInventory  = 30,
      Cmd_weaponIsInPlanetInventory     = 31,
      Cmd_setVehicleRadarVisible        = 32,
      Cmd_setCombatCamera               = 33,
      Cmd_setDominantCamera             = 34,
      Cmd_setFlybyCamera                = 35,
      Cmd_setTowerCamera                = 36,
      Cmd_setPlayerCamera               = 37,
      Cmd_setOrbitCamera                = 38,
      Cmd_cameraLockFocus               = 39,
      Cmd_combatCamera                  = 40,
      Cmd_targetPrimaryCamera           = 41,
      Cmd_targetSecondaryCamera         = 42,
      Cmd_freeLookCamera                = 43,
      Cmd_flybyCamera                   = 44,
      Cmd_towerCamera                   = 45,
      Cmd_orbitPlayer                   = 46,
      Cmd_forceScope                    = 48,
      Cmd_getTargetId                   = 49,
      Cmd_dumpDamage                    = 50,
      Cmd_getTerrainHeight              = 51,
      Cmd_forceCommandPopup             = 52,
      Cmd_dataDump                      = 53,
      Cmd_cloneVehicle                  = 54,
      Cmd_localNavIgnoreObject          = 55,
      Cmd_localNavIgnoreEverything      = 56,
      Cmd_getVehicleTechBase            = 58,
      Cmd_violate                       = 59
   };

   HercPlugin() {}                          // Inline in init -- see the note above
   // no destructor declared: the compiler-generated one is the original (see below)
   const char *consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] );
   void init();
   void loadAllVehicleDefinitions();        // the "$CreateVehAccessKey" arm's loop
   void endFrame();
};


#endif // _SSHERCPLUGIN_H_
