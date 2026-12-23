#ifndef _SSSERVERCONSOLEPLUGIN_H_
#define _SSSERVERCONSOLEPLUGIN_H_

//
// esBasePlugin.h -- ESBasePlugin, moved
// out of esBasePlugin.cpp (which defines its members) so that EarthSiegeGame::init can new it
// in the original position.
//
#include <types.h>
#include <simConsolePlugin.h>
#include <m_random.h>
#include <ssOrderList.h>
//

// The server console plugin's own fields.  The class is the one behind all the server command
// handlers; EarthSiegeGame::init (main.cpp) news it and registers it with registerPlugin, and
// init() adds the commands with `this` as their callback.  The constructor seeds the Random twice,
// Random(0x8377) then setSeed(GetTickCount()), so the compile-time seed is discarded.
// consoleCallback (esBasePlugin.cpp) is the one switch the commands dispatch through.
class ESBasePlugin : public SimConsolePlugin
{
  public:
   bool   m_showMem;
   bool   m_postProduction;              // "ESBasePlugin::postProduction"
   char   m_text[130];
   Random m_random;

   // The command ids registerServerCommands passes to addCommand (each read from its id load).
   // Ids 1, 13 and 24 have no name; they, playVoice (70) and loadSinglePlayMission (100) all index
   // the jump table's shared exit, which returns "true".
   enum CommandId
   {
      Cmd_initializeServer                     =   0,
      // 1    (no name registered; jump-table entry -> the shared exit)
      Cmd_resetPlayerManager                   =   2,
      Cmd_resetGhostManager                    =   3,
      Cmd_resetSimTimer                        =   4,
      Cmd_getPosition                          =   5,
      Cmd_setPosition                          =   6,
      Cmd_orbitCamera                          =   7,
      Cmd_playerFocusCamera                    =   8,
      Cmd_focusCamera                          =   9,
      Cmd_unFocusCamera                        =  10,
      Cmd_smoothCameraPath                     =  11,
      Cmd_warpObject                           =  12,
      // 13   (no name registered; jump-table entry -> the shared exit)
      Cmd_tagGetString                         =  14,
      Cmd_forceFrameRender                     =  15,
      Cmd_newNavigation                        =  16,
      Cmd_showMem                              =  17,
      Cmd_purgeDebris                          =  18,
      Cmd_damage                               =  19,
      Cmd_damageDetail                         =  20,
      Cmd_dropPod                              =  21,
      Cmd_setDropPodParams                     =  22,
      Cmd_snow                                 =  23,
      // 24   (no name registered; jump-table entry -> the shared exit)
      Cmd_cycleCamera                          =  25,
      Cmd_createServer                         =  26,
      Cmd_CheckForDups                         =  27,
      Cmd_loadExplosionTables                  =  28,
      Cmd_players                              =  29,
      Cmd_GoFullWhenBoth640x480                =  30,
      Cmd_GoToShellRes                         =  31,
      Cmd_GoToSimRes                           =  32,
      Cmd_ForceToShellRes                      =  33,
      Cmd_record                               =  34,
      Cmd_fadeEvent                            =  35,
      Cmd_ffEvent                              =  36,
      Cmd_editWG                               =  37,
      Cmd_notifyMissionEnd                     =  38,
      Cmd_missionEndConditionMet               =  39,
      Cmd_toggleFPS                            =  40,
      Cmd_getKills                             =  41,
      Cmd_getDeaths                            =  42,
      Cmd_getPing                              =  43,
      Cmd_getName                              =  44,
      Cmd_getMarkerName                        =  45,
      Cmd_getObjectName                        =  46,
      Cmd_getObjectId                          =  47,
      Cmd_getSquad                             =  48,
      Cmd_getTeam                              =  49,
      Cmd_getTeamNameFromTeamId                =  50,
      Cmd_getTeamColorFromBits                 =  51,
      Cmd_getTeamBitsFromColor                 =  52,
      Cmd_setTeam                              =  53,
      Cmd_getTeamAvgPing                       =  54,
      Cmd_getTeamKills                         =  55,
      Cmd_getTeamDeaths                        =  56,
      Cmd_getVehicleHUDName                    =  57,
      Cmd_getHUDName                           =  58,
      Cmd_isShutdown                           =  59,
      Cmd_isCloaked                            =  60,
      Cmd_getDistance                          =  61,
      Cmd_getGroupDistance                     =  62,
      Cmd_randomInt                            =  63,
      Cmd_randomfloat                          =  64,
      Cmd_healObject                           =  65,
      Cmd_damageObject                         =  66,
      Cmd_damageArea                           =  67,
      Cmd_reloadObject                         =  68,
      Cmd_playSound                            =  69,
      Cmd_playVoice                            =  70,
      Cmd_serverInitScoreBoard                 =  71,
      Cmd_messageBox                           =  72,
      Cmd_localMessageBox                      =  73,
      Cmd_serverResetScores                    =  74,
      Cmd_isSafe                               =  75,
      Cmd_GetLeader                            =  76,
      Cmd_setNavMarker                         =  77,
      Cmd_PlayerDropNavMarker                  =  78,
      Cmd_getConnectedClient                   =  79,
      Cmd_ban                                  =  80,
      Cmd_PM_getPlayerCount                    =  81,
      Cmd_PM_getPlayer                         =  82,
      Cmd_PM_getPlayerNum                      =  83,
      Cmd_PM_vehicleIdToPlayerNum              =  84,
      Cmd_PM_playerNumToVehicleId              =  85,
      Cmd_getConnection                        =  86,
      Cmd_fileWrite                            =  87,
      Cmd_getDate                              =  88,
      Cmd_getTime                              =  89,
      Cmd_getCurrentTime                       =  90,
      Cmd_setHostile                           =  91,
      Cmd_listHostilities                      =  92,
      Cmd_flushConsoleScheduler                =  93,
      Cmd_getFancyDeathMessage                 =  94,
      Cmd_showVersion                          =  95,
      Cmd_strlen                               =  96,
      Cmd_strAlign                             =  97,
      Cmd_TRMissionObjStatus                   =  98,
      Cmd_missionObjStatus                     =  99,
      Cmd_loadSinglePlayMission                = 100,
      Cmd_setHudTimer                          = 101,
      Cmd_playAnimSequence                     = 102,
      Cmd_stopAnimSequence                     = 103,
      Cmd_setAnimSequence                      = 104,
      Cmd_isGroupDestroyed                     = 105,
      Cmd_objectsWithinRadius                  = 106,
      Cmd_addSquadOrder                        = 107,
      Cmd_removeSquadOrder                     = 108,
      Cmd_addGeneralOrder                      = 109,
      Cmd_removeGeneralOrder                   = 110,
      Cmd_TRForceToDebrief                     = 111,
      Cmd_forceToDebrief                       = 112,
      Cmd_SquadVictoryYell                     = 113,
      Cmd_squawkEnabled                        = 114,
      Cmd_squawkChatEnabled                    = 115,
      Cmd_clientCursorOn                       = 116,
      Cmd_clientCursorOff                      = 117,
      Cmd_setHudMapViewOffset                  = 118,
      Cmd_setGameInfo                          = 119,
      Cmd_Pick                                 = 120,
      Cmd_PickVehicle                          = 121,
      Cmd_PickStaticShape                      = 122,
      Cmd_joinServer                           = 123,
      Cmd_copyVolToDisk                        = 124,
      Cmd_flushVolFromDisk                     = 125,
      Cmd_loadMissionSoundVolume               = 126,
      Cmd_cdAudioNew                           = 127,
      Cmd_cdAudioCycle                         = 128,
      Cmd_cdAudioStop                          = 129,
      Cmd_cdAudioFadeStop                      = 130,
      Cmd_cdAudioStoponEndCurTrack             = 131,
      Cmd_cdAudioGetVolume                     = 132,
      Cmd_registerCdAudioTrack                 = 133,
      Cmd_preLoad                              = 134,
      Cmd_preLoadFile                          = 135,
      Cmd_preLoadMaterialList                  = 136,
      Cmd_preLoadDTS                           = 137,
      Cmd_PreLoadExplosionTables               = 138,
      Cmd_PreLoadEcho                          = 139,
      Cmd_roundingErrorTest                    = 140,
      Cmd_FPU_showCW                           = 141,
      Cmd_FPU_setCW                            = 142,
      Cmd_isMultiplayer                        = 143,
      Cmd_setStaticShapeShortName              = 144,
      Cmd_setStaticShapeLongName               = 145,
      Cmd_lockUserInput                        = 146,
      Cmd_getVehicleNavMarkerLocation          = 147,
      Cmd_getVehicleNavMarkerId                = 148,
      Cmd_dist                                 = 149,
      Cmd_stopPlayerVehicle                    = 150,
      Cmd_setWidescreen                        = 151,
      Cmd_setHudLabel                          = 152,
      Cmd_heapCheck                            = 153,
      Cmd_resetLastHitBy                       = 154,
      Cmd_getCurrentTargetID                   = 155,
      Cmd_getShieldDirStr                      = 156,
      Cmd_flushDustManager                     = 157,
      Cmd_getCDRomDrive                        = 158,
      Cmd_checkForFile                         = 159,
      Cmd_checkDirectXVersion                  = 160,
      Cmd_checkDisk                            = 161,
      Cmd_getWindowTitle                       = 162,
      Cmd_getNavMarkerStatus                   = 163,
      Cmd_setHudChatDisplayType                = 164,
      Cmd_regOk                                = 165,
      Cmd_regEqual                             = 166,
      Cmd_checkDiskFreeSpace                   = 167,
      Cmd_createSSMutex                        = 168,
      Cmd_convertSpaces                        = 169,
      Cmd_appendSearchPath                     = 170,
      Cmd_isEqualIP                            = 171
#if STARSIEGE_VERSION >= 1004
      ,
      Cmd_ignorePlayer                         = 172     // 1.004: "ignorePlayer"
#endif
   };

   ESBasePlugin();
   const char *consoleCallback( CMDConsole *console, int id, int argc, const char *argv[] );
   void init();
   void startFrame();
   void endFrame();
};

#endif // _SSSERVERCONSOLEPLUGIN_H_
