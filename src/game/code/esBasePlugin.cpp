//
// esBasePlugin.cpp -- server console commands recovered from Starsiege.exe.
//
// The ten commands the rebuild's startup currently reports as "Unknown command." are ALL in the
// original server table, and total 2595 bytes of handler code:
//
//    forceFrameRender       id 15     10 bytes    <- implemented here
//    showVersion            id 95     43          <- implemented here
//    createSSMutex          id 168    47          <- implemented here
//    clientCursorOn         id 116   153
//    loadExplosionTables    id 28    162
//    ForceToShellRes        id 33    222
//    GoFullWhenBoth640x480  id 30    229
//    regEqual               id 166   264
//    cdAudioNew             id 127   357
//    checkDirectXVersion    id 160  1108
//
// The DirectX and A3D interface and class ids lead the module's _DATA: with initguid
// defined before the headers, each DEFINE_GUID is a definition of an `extern "C" const GUID`, emitted back to
// back in the headers' order: DirectDraw's ten, DirectSound's ten, A3D's three, DirectInput's thirty-seven
// (the relocation table's order says this unit refers to IID_IDirectDrawSurface3 as its own data).  The
// other units only declare them.
#ifdef __clang__
#define INITGUID
#include <initguid.h>   // clang: guiddef.h was already read (port/compat/borland_compat.h), so DEFINE_GUID is made the defining form again
#else
#define INITGUID
#endif
#line 24
#include <dsound.h>
#include <ia3d.h>
#include <ssControlAxisQueries.h>    // the header statics lead the module, in the original order
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#if STARSIEGE_VERSION >= 1004
#include <ssChatFlood.h>          // 1.004: its three chat wrappers follow SSRunTimer's in the series
#include <chatScheduler.h>        // 1.004: ignorePlayer
#endif
#include <grdFile.h>             // default-argument literals .dtb/.dtf/.sae lead the string pool
#include <ssCampaignSquadState.h>
#include <playDelegate.h>
#include <ssMapViewDelegate.h>

#include "simGame.h"
#include "simCamera.h"
#include "simdebris.h"
#include "simExplosion.h"
#include "simFire.h"
#include "registry.h"
#include "gOGLSfc.h"
#include <esfObjectTypes.h>
#include <ESCSDelegate.h>
#include <ssMissionBriefState.h>
#include <ssMissionVolumes.h>

#define SS_STATIC_SHAPE_OBJECT_TYPE ( 1 << 12 )   // the type bit of a StaticShape (StaticShape): the anim sequence arms
#include "simPreLoadManager.h"
#include "simConsoleEvent.h"
#include <staticBase.h>
#include <playerManagerEvents.h>
#include <cdAudio.h>
#include "netGhostManager.h"
#include <ssNavigationInline.h>

// The original image has a 4-byte 1.0f at the head of this unit's data, before its first referred item.
static float sUnknownData_ssServerCommands = 1.0f;

UInt8 gSSSuspended = 0;      // "suspended": the first static of this module's data
// File scope: Borland rejects a linkage specification inside a function body.  This tree
// already recorded that lesson once this session and it was repeated anyway.

// The CD track registry lives in ssMainCommands.cpp; cdAudioCycle resolves names through it.
#include <time.h>
#include "snowfall.h"
#include "esNavMarker.h"
#include <ssScoring.h>
#include <herc.h>
#include <ssTeamRelation.h>
#include <ssAreaDamage.h>
#include "simSetIterator.h"
#include <ssSetWalk.h>
#include <simCameraOrbit.h>
#include <recordingEvents.h>
#include <ssActionCoordinator.h>
#include <FearPlayerPSC.h>
#include <dropPod.h>
#include <ssPlayerRep.h>
#include <simCameraEasy.h>
#include <ssHudManager.h>
#include <weaponArray.h>
#include <hudTimerEvent.h>
#include <hudMtrChatRecieve.h>
#include <ssCdRomInfo.h>


//---------------------------------------------------------------------------------------------
// formatVersionString
//
// Builds "V 001.0NNr", where NN is the two-digit value of the version global.  That global holds 3,
// and its only other reader is writeServerInfoResponse, so it is the protocol version and the
// string is "V 001.003r".
//
// The digits are patched in: it strcpy's the template, sprintf's the number into a scratch buffer,
// then copies the two digits over indices 7 and 8 and re-terminates at 10, which keeps the
// trailing 'r' at index 9.  A single sprintf would give the same string today and a different one
// the moment the template changes.
//
// The function and the global live in ESCSDelegate.cpp, which begins with them.
void formatVersionString( char *buf );

//---------------------------------------------------------------------------------------------
// clientCursorOn / clientCursorOff -- server command ids 116 and 117, which share one case at
// The original code computes its boolean as `id == 116`, i.e.
// "was this clientCursorOn (116)", so the two commands are one handler distinguished by id.
//
// Original, in order:
//
//    if (argc != 1) { printf(console, "%s();", argv[0]); return "False"; }
//    if (!<CLIENT manager>) return;
//    canvas = dynamic_cast<SimGui::Canvas *>(clientManager->findObject("simCanvas"));
//    canvas->setCursorON(id == 116);
//
// The dispatcher fetches the client manager once; getManager(client) here is the same fetch.  The
// cast is to SimGui::Canvas, and findObject is the const char* overload.
//
// The missing NULL check is deliberate: setCursorON is called on the cast result with no test, so
// a world without a "simCanvas" object would fault.
//
//---------------------------------------------------------------------------------------------
// The save-game flag.
//
// Read by con_allowVehicle, dispatchGameUiCommand, buildMapObjectList, gameConsoleCallback and
// updateTrackedHeading, so it is a widely consulted flag, not something local to this command.
// Campaign roster init clears the byte, and the saved-game reader sets it after a successful read.
//
// This handler only fixes the flag's polarity (zero => "true"); con_allowVehicle names it
// outright, failing with "inventoryComponentSet: no save game loaded" when it is zero.  So the byte
// is the roster's saveGameLoaded, and `isMultiplayer` is its inverse: a campaign session is loaded
// exactly when the game is not multiplayer.  The owner is gCampaignRoster.
//

//---------------------------------------------------------------------------------------------
// The server console plugin (the original ESBasePlugin): inc/ssServerConsolePlugin.h.
#include <esBasePlugin.h>
#include "dustManager.h"


//---------------------------------------------------------------------------------------------
// setGameInfo and setHudMapViewOffset -- both called by the mission load.  Each finds the player
// manager (object id 627, found with findObject and dynamic_cast) and hands it one piece of
// scoreboard/HUD state.
//
//     setHudMapViewOffset:  argc != 3 -> printf("setHudMapViewOffset(originX, originY);"); return
//                           !server   -> printf("setHudMapViewOffset requires a server");  return
//                           x = (float) atof(argv[1]) - 4096.0f;
//                           y = (float) atof(argv[2]) + 4096.0f;
//                           saveMapViewAndFlush(pm, x, y);
//
//     setGameInfo:          argc != 2 -> printf("setGameInfo(mesg);");            return
//                           !server   -> printf("setGameInfo requires a server"); return
//                           storeManagerString(pm, argv[1]);
//
// The signs differ between the axes.  4096 is half of Starsiege's 8192-unit terrain square, so this
// is a corner-origin to centre-origin conversion with the y axis flipped, not a rounding constant.
// Writing +4096 on both axes puts the HUD map origin in the wrong quadrant and still looks
// plausible.
//
// saveMapViewAndFlush stores x and y in the globals gServerSettings.worldBoundsX / worldBoundsY
// (PlayerManager.cpp) when the player manager's own manager is the server's, then broadcasts to
// each client.  storeManagerString copies the message into PlayerManager::gameInfo (a char[0x400])
// and broadcasts it, except that a saved-game session carries no game info at all.
//
// TWO divergences, both stated rather than hidden:
//
//  1. The guard.  Original compares getManager(server) against the plugin's own manager -- it refuses
//     when the console's focus is not the server.  This tree registers handlers on the global
//     console rather than through a registered plugin, so the static stand-in's field is NULL and
//     there is nothing to compare; the guard is skipped in that case and enforced whenever a real
//     plugin manager is present.  Reproducing the comparison against the client fallback would make
//     the command refuse unconditionally.
//
//  2. The original code null-checks neither findObject's result nor the cast, and faults if the set
//     is absent.  Checked here.  A fault on a missing set is not behaviour worth reproducing, and
//     the set does not exist until a server world has been created.
//
//---------------------------------------------------------------------------------------------
//---------------------------------------------------------------------------------------------
// squawkEnabled -- handler.  Two arities; only one of them maps.
//
//     argc == 2:  ds:0x6d927d = (stricmp(argv[1], "false") != 0);      return;   (no value)
//     argc == 3:  obj = <SERVER manager>->findObject(argv[1]);         ; by name
//                 if (!obj) { printf(console, "squawkEnabled( squadmateId, t/f );"); return; }
//                 obj->[0xb18] = (stricmp(argv[2], "false") != 0);     return;   (no value)
//     otherwise:  printf(console, "squawkEnabled( squadmateId, t/f );"); return; (no value)
//
// The test is `!= "false"`, NOT `== "true"`.  After stricmp, any argument that is not
// the literal word "false" enables it -- squawkEnabled("no") and squawkEnabled("0") both turn it
// ON.  Preserved; it looks like a typo and is not one worth "fixing".
//
// THE ONE-argument form is implemented: it sets a plain global, which this rebuild can have.  The
// global is named for what it does rather than for the command that sets it, as with
// gSaveGameLoaded.
//
// THE TWO-argument form is not.  It writes a byte of the object with NO dynamic_cast first -- that
// offset gets written on whatever object the name resolves to.  0xb18 sits inside original Vehicle's
// 0xb30, beside the nav-marker field at 0xb1c, so the squadmate flag lives on the vehicle.  This
// tree has neither the field nor a squad concept, so there is nowhere to put it.  Rather than
// accept the command and silently do nothing -- which reads as success -- it says so.  A deliberate
// divergence: a silent no-op here would be indistinguishable from a working command.
//
//=============================================================================================
// ESBasePlugin -- the original server console plugin (code\esBasePlugin.cpp).
//=============================================================================================

enum { SS_SIM_OBJECT_DELETED_OR_REMOVED = 3 };   // SimObject::Deleted | SimObject::Removed (private enumerators of SimObject)

// Pieces of other original modules, defined in their own files.
void forceRenderSingleFrame();
void preLoadCoreShapes( SimPreLoadManager *plm );
const char *maskToTagString( UInt8 mask, SimManager * );
Int32 tagStringToMask( const char *text, SimManager * );
void buildMaskCombinationTable( SimManager * );
bool resolveGroupMaskAndCollectContainers( Int32 groupTag, SimObject *center, bool checkVehicles, float radius );
extern bool gSquawkEnabled;
extern BYTE gSquawkChatEnabled;
#include <ssCpuPreferences.h>

void  initializeServer();

float computeHeadingFromVector( const RMat3F *transform );
Int32 bitMaskToIndex( UInt8 teamMask );

// Defined after consoleCallback, in address order.
static void stripSpaces( char *dst, const char *src );
static void countMatchingObjectsRecursive( SimObject *obj, VectorPtr<SimObject *> *list, Int32 kind );
static inline UInt32 objectTypeBits( const BitSet32 *bits ) { const BitSet32 value = *bits; return value.mask(); }
static inline bool staticObjectNotDestroyed( const SimObject *obj ) { return !( ( (const UInt8 *)obj )[0x1fc] & 2 ); }

// The FPS readout's sample window (endFrame, below), first in the file's data.  Initialised, so _DATA.
static DWORD sEpoch = 0;
static char  sSeeded = 0;
static int   sFrames = 0;
static int   sEmitted = 0;
static int   sRendered = 0;


// The CD track names registerCdAudioTrack records (a Vector of { track, name[32] } records),
// searched by cdAudioCycle.
struct SSCdTrackName
{
   Int32 track;
   char  name[ 32 ];
};
static Vector<SSCdTrackName> sCdTrackNames;
static char sConvertSpacesBuffer[16384];   // stable build: was 1024 with no bound

typedef HRESULT ( WINAPI *SSDirectDrawCreateFn )( GUID *, LPDIRECTDRAW *, IUnknown * );
typedef BOOL ( WINAPI *SSGetDiskFreeSpaceExFn )( LPCSTR, ULARGE_INTEGER *, ULARGE_INTEGER *,
                                                 ULARGE_INTEGER * );

//@@DECL@@
//@WRITTEN 0x004b0678 ESBasePlugin::ESBasePlugin
ESBasePlugin::ESBasePlugin() : m_random( 0x8377 )
{
   // The first flag is NOT initialised here (init() clears it last); the second is.
   m_random.setSeed( GetTickCount() );
   m_postProduction = false;
}

//---------------------------------------------------------------------------------------------
// compareByString -- original, a file static of esBasePlugin.cpp just before
// registerServerCommands: the m_qsort comparator PreLoadEcho uses (cdecl, two const char**).
//@WRITTEN 0x004b06b4 compareByString
static int __cdecl compareByString( const void *a, const void *b )
{
   return stricmp( *(const char **)a, *(const char **)b );
}

//---------------------------------------------------------------------------------------------
// init -- the virtual (`registerServerCommands`), run by
// SimConsolePlugin::init(console, manager) when SimGame::registerPlugin installs the plugin.  The
// original sequence, in order: printf "ESBasePlugin" on the plugin's console, 170 addCommand calls
// with `this` as the callback ("players" and "playerList" both id 29, privilege 1), three Bool
// variables, then the first flag cleared.  Every arm is now written, so every call is made.  Six names
// (getTeamKills, getTeamDeaths, setHudTimer, checkDisk, getCDRomDrive, checkDiskFreeSpace) used to have
// a rebuild-only handler in PlayerManager.cpp / FearPlugin.cpp / ssGameClasses.cpp; the original image
// has exactly one reference to each name string (this function), so those were removed.
//
//@WRITTEN 0x004b06d0 ESBasePlugin::init
void ESBasePlugin::init()
{
//@@INIT_BEGIN@@
   console->printf( "ESBasePlugin" );
   console->addCommand( Cmd_initializeServer, "initializeServer", this );
   console->addCommand( Cmd_resetPlayerManager, "resetPlayerManager", this );
   console->addCommand( Cmd_resetGhostManager, "resetGhostManager", this );
   console->addCommand( Cmd_resetSimTimer, "resetSimTimer", this );
   console->addCommand( Cmd_setPosition, "setPosition", this );
   console->addCommand( Cmd_getPosition, "getPosition", this );
   console->addCommand( Cmd_orbitCamera, "orbitCamera", this );
   console->addCommand( Cmd_smoothCameraPath, "smoothCameraPath", this );
   console->addCommand( Cmd_warpObject, "warpObject", this );
   console->addCommand( Cmd_tagGetString, "tagGetString", this );
   console->addCommand( Cmd_forceFrameRender, "forceFrameRender", this );
   console->addCommand( Cmd_newNavigation, "newNavigation", this );
   console->addCommand( Cmd_showMem, "showMem", this );
   console->addCommand( Cmd_purgeDebris, "purgeDebris", this );
   console->addCommand( Cmd_damage, "damage", this );
   console->addCommand( Cmd_damageDetail, "damageDetail", this );
   console->addCommand( Cmd_dropPod, "dropPod", this );
   console->addCommand( Cmd_setDropPodParams, "setDropPodParams", this );
   console->addCommand( Cmd_snow, "snow", this );
   console->addCommand( Cmd_cycleCamera, "cycleCamera", this );
   console->addCommand( Cmd_createServer, "createServer", this );
   console->addCommand( Cmd_CheckForDups, "CheckForDups", this );
   console->addCommand( Cmd_loadExplosionTables, "loadExplosionTables", this );
   console->addCommand( Cmd_players, "players", this, 1 );
   console->addCommand( Cmd_players, "playerList", this, 1 );
   console->addCommand( Cmd_GoToShellRes, "GoToShellRes", this );
   console->addCommand( Cmd_ForceToShellRes, "ForceToShellRes", this );
   console->addCommand( Cmd_GoToSimRes, "GoToSimRes", this );
   console->addCommand( Cmd_GoFullWhenBoth640x480, "GoFullWhenBoth640x480", this );
   console->addCommand( Cmd_getConnectedClient, "getConnectedClient", this );
   console->addCommand( Cmd_ban, "ban", this );
   console->addCommand( Cmd_record, "record", this );
   console->addCommand( Cmd_ffEvent, "ffEvent", this );
   console->addCommand( Cmd_editWG, "editWG", this );
   console->addCommand( Cmd_missionEndConditionMet, "missionEndConditionMet", this );
   console->addCommand( Cmd_notifyMissionEnd, "notifyMissionEnd", this );
   console->addCommand( Cmd_playerFocusCamera, "playerFocusCamera", this );
   console->addCommand( Cmd_focusCamera, "focusCamera", this );
   console->addCommand( Cmd_unFocusCamera, "unFocusCamera", this );
   console->addCommand( Cmd_toggleFPS, "toggleFPS", this );
   console->addCommand( Cmd_getKills, "getKills", this );
   console->addCommand( Cmd_getDeaths, "getDeaths", this );
   console->addCommand( Cmd_getPing, "getPing", this );
   console->addCommand( Cmd_getName, "getName", this );
   console->addCommand( Cmd_getMarkerName, "getMarkerName", this );
   console->addCommand( Cmd_getObjectName, "getObjectName", this );
   console->addCommand( Cmd_getObjectId, "getObjectId", this );
   console->addCommand( Cmd_getSquad, "getSquad", this );
   console->addCommand( Cmd_getTeam, "getTeam", this );
   console->addCommand( Cmd_getTeamNameFromTeamId, "getTeamNameFromTeamId", this );
   console->addCommand( Cmd_getTeamColorFromBits, "getTeamColorFromBits", this );
   console->addCommand( Cmd_getTeamBitsFromColor, "getTeamBitsFromColor", this );
   console->addCommand( Cmd_setTeam, "setTeam", this );
   console->addCommand( Cmd_getTeamAvgPing, "getTeamAvgPing", this );
   console->addCommand( Cmd_getTeamKills, "getTeamKills", this );
   console->addCommand( Cmd_getTeamDeaths, "getTeamDeaths", this );
   console->addCommand( Cmd_getVehicleHUDName, "getVehicleHUDName", this );
   console->addCommand( Cmd_getHUDName, "getHUDName", this );
   console->addCommand( Cmd_isShutdown, "isShutdown", this );
   console->addCommand( Cmd_isCloaked, "isCloaked", this );
   console->addCommand( Cmd_getGroupDistance, "getGroupDistance", this );
   console->addCommand( Cmd_getDistance, "getDistance", this );
   console->addCommand( Cmd_randomInt, "randomInt", this );
   console->addCommand( Cmd_randomfloat, "randomfloat", this );
   console->addCommand( Cmd_healObject, "healObject", this );
   console->addCommand( Cmd_damageObject, "damageObject", this );
   console->addCommand( Cmd_damageArea, "damageArea", this );
   console->addCommand( Cmd_reloadObject, "reloadObject", this );
   console->addCommand( Cmd_playSound, "playSound", this );      // (R3: FearPlugin's Tribes c_playSound removed)
   console->addCommand( Cmd_playVoice, "playVoice", this );      // (its arm is the shared "true" exit: no case below)
   console->addCommand( Cmd_serverInitScoreBoard, "serverInitScoreBoard", this );
   console->addCommand( Cmd_serverResetScores, "serverResetScores", this );
   console->addCommand( Cmd_messageBox, "messageBox", this );
   console->addCommand( Cmd_localMessageBox, "localMessageBox", this );
   console->addCommand( Cmd_fadeEvent, "fadeEvent", this );
   console->addCommand( Cmd_isSafe, "isSafe", this );
   console->addCommand( Cmd_GetLeader, "GetLeader", this );
   console->addCommand( Cmd_PM_getPlayerCount, "playerManager::getPlayerCount", this );
   console->addCommand( Cmd_PM_getPlayer, "playerManager::getPlayer", this );
   console->addCommand( Cmd_PM_getPlayerNum, "playerManager::getPlayerNum", this );
   console->addCommand( Cmd_PM_vehicleIdToPlayerNum, "playerManager::vehicleIdToPlayerNum", this );
   console->addCommand( Cmd_PM_playerNumToVehicleId, "playerManager::playerNumToVehicleId", this );
   console->addCommand( Cmd_getConnection, "getConnection", this );
   console->addCommand( Cmd_fileWrite, "fileWrite", this );
   console->addCommand( Cmd_getDate, "getDate", this );
   console->addCommand( Cmd_getTime, "getTime", this );
   console->addCommand( Cmd_getCurrentTime, "getCurrentTime", this );
   console->addCommand( Cmd_getFancyDeathMessage, "getFancyDeathMessage", this );
   console->addCommand( Cmd_strlen, "strlen", this );
   console->addCommand( Cmd_strAlign, "strAlign", this );
   console->addCommand( Cmd_showVersion, "showVersion", this );
   console->addCommand( Cmd_setHostile, "setHostile", this );
   console->addCommand( Cmd_listHostilities, "listHostilities", this );
   console->addCommand( Cmd_TRMissionObjStatus, "TRMissionObjStatus", this );
   console->addCommand( Cmd_missionObjStatus, "missionObjStatus", this );
   console->addCommand( Cmd_loadSinglePlayMission, "loadSinglePlayMission", this ); // no arm: the jump table sends id 100 to the shared exit
   console->addCommand( Cmd_convertSpaces, "convertSpaces", this );
   console->addCommand( Cmd_setHudTimer, "setHudTimer", this );
   console->addCommand( Cmd_playAnimSequence, "playAnimSequence", this );
   console->addCommand( Cmd_stopAnimSequence, "stopAnimSequence", this );
   console->addCommand( Cmd_setAnimSequence, "setAnimSequence", this );
   console->addCommand( Cmd_setNavMarker, "setNavMarker", this );
   console->addCommand( Cmd_PlayerDropNavMarker, "PlayerDropNavMarker", this );
   console->addCommand( Cmd_isGroupDestroyed, "isGroupDestroyed", this );
   console->addCommand( Cmd_objectsWithinRadius, "objectsWithinRadius", this );
   console->addCommand( Cmd_addSquadOrder, "addSquadOrder", this );
   console->addCommand( Cmd_removeSquadOrder, "removeSquadOrder", this );
   console->addCommand( Cmd_addGeneralOrder, "addGeneralOrder", this );
   console->addCommand( Cmd_removeGeneralOrder, "removeGeneralOrder", this );
   console->addCommand( Cmd_TRForceToDebrief, "TRForceToDebrief", this );
   console->addCommand( Cmd_forceToDebrief, "forceToDebrief", this );
   console->addCommand( Cmd_SquadVictoryYell, "SquadVictoryYell", this );
   console->addCommand( Cmd_squawkEnabled, "squawkEnabled", this );
   console->addCommand( Cmd_squawkChatEnabled, "squawkChatEnabled", this );
   console->addCommand( Cmd_clientCursorOn, "clientCursorOn", this );
   console->addCommand( Cmd_clientCursorOff, "clientCursorOff", this );
   console->addCommand( Cmd_setHudMapViewOffset, "setHudMapViewOffset", this );
   console->addCommand( Cmd_setGameInfo, "setGameInfo", this );
   console->addCommand( Cmd_joinServer, "joinServer", this );
   console->addCommand( Cmd_copyVolToDisk, "copyVolToDisk", this );
   console->addCommand( Cmd_flushVolFromDisk, "flushVolFromDisk", this );
   console->addCommand( Cmd_loadMissionSoundVolume, "loadMissionSoundVolume", this );
   console->addCommand( Cmd_Pick, "Pick", this );
   console->addCommand( Cmd_PickVehicle, "PickVehicle", this );
   console->addCommand( Cmd_PickStaticShape, "PickStaticShape", this );
   console->addCommand( Cmd_cdAudioNew, "cdAudioNew", this );
   console->addCommand( Cmd_cdAudioCycle, "cdAudioCycle", this );
   console->addCommand( Cmd_cdAudioStop, "cdAudioStop", this );
   console->addCommand( Cmd_cdAudioFadeStop, "cdAudioFadeStop", this );
   console->addCommand( Cmd_cdAudioStoponEndCurTrack, "cdAudioStoponEndCurTrack", this );
   console->addCommand( Cmd_cdAudioGetVolume, "cdAudioGetVolume", this );
   console->addCommand( Cmd_registerCdAudioTrack, "registerCdAudioTrack", this );
   console->addCommand( Cmd_preLoad, "preLoad", this );
   console->addCommand( Cmd_preLoadFile, "preLoadFile", this );
   console->addCommand( Cmd_preLoadDTS, "preLoadDTS", this );
   console->addCommand( Cmd_preLoadMaterialList, "preLoadMaterialList", this );
   console->addCommand( Cmd_PreLoadExplosionTables, "PreLoadExplosionTables", this );
   console->addCommand( Cmd_PreLoadEcho, "PreLoadEcho", this );
   console->addCommand( Cmd_roundingErrorTest, "roundingErrorTest", this );
   console->addCommand( Cmd_FPU_showCW, "FPU_showCW", this );
   console->addCommand( Cmd_FPU_setCW, "FPU_setCW", this );
   console->addCommand( Cmd_isMultiplayer, "isMultiplayer", this );
   console->addCommand( Cmd_setStaticShapeShortName, "setStaticShapeShortName", this );
   console->addCommand( Cmd_setStaticShapeLongName, "setStaticShapeLongName", this );
   console->addCommand( Cmd_lockUserInput, "lockUserInput", this );
   console->addCommand( Cmd_getVehicleNavMarkerLocation, "getVehicleNavMarkerLocation", this );
   console->addCommand( Cmd_getVehicleNavMarkerId, "getVehicleNavMarkerId", this );
   console->addCommand( Cmd_dist, "dist", this );
   console->addCommand( Cmd_setWidescreen, "setWidescreen", this );
   console->addCommand( Cmd_setHudLabel, "setHudLabel", this );
   console->addCommand( Cmd_heapCheck, "heapCheck", this );
   console->addCommand( Cmd_resetLastHitBy, "resetLastHitBy", this );
   console->addCommand( Cmd_getCurrentTargetID, "getCurrentTargetID", this );
   console->addCommand( Cmd_getShieldDirStr, "getShieldDirStr", this );
   console->addCommand( Cmd_stopPlayerVehicle, "stopPlayerVehicle", this );
   console->addCommand( Cmd_flushDustManager, "flushDustManager", this );
   console->addCommand( Cmd_getCDRomDrive, "getCDRomDrive", this );
   console->addCommand( Cmd_checkForFile, "checkForFile", this );
   console->addCommand( Cmd_checkDirectXVersion, "checkDirectXVersion", this );
   console->addCommand( Cmd_checkDisk, "checkDisk", this );
   console->addCommand( Cmd_getWindowTitle, "getWindowTitle", this );
   console->addCommand( Cmd_flushConsoleScheduler, "flushConsoleScheduler", this );
   console->addCommand( Cmd_getNavMarkerStatus, "getNavMarkerStatus", this );
   console->addCommand( Cmd_regOk, "regOk", this );
   console->addCommand( Cmd_regEqual, "regEqual", this );
   console->addCommand( Cmd_setHudChatDisplayType, "setHudChatDisplayType", this );
   console->addCommand( Cmd_createSSMutex, "createSSMutex", this );
   console->addCommand( Cmd_checkDiskFreeSpace, "checkDiskFreeSpace", this );
   console->addCommand( Cmd_appendSearchPath, "appendSearchPath", this );
   console->addCommand( Cmd_isEqualIP, "isEqualIP", this );
#if STARSIEGE_VERSION >= 1004
   console->addCommand( Cmd_ignorePlayer, "ignorePlayer", this );
#endif
   console->addVariable( 0, "suspended", CMDConsole::Bool, &gSSSuspended );
   console->addVariable( 0, "ESBasePlugin::postProduction", CMDConsole::Bool, &m_postProduction );
   console->addVariable( 0, "SimGui::firstPreRender", CMDConsole::Bool, &gSSSimGuiFirstPreRender );
//@@INIT_END@@
   m_showMem = false;
}


//---------------------------------------------------------------------------------------------
// startFrame -- original, the time-scale readout.  Guarded by the second flag byte,
// it looks up the PlayerPacketStreamClient (id 0x27c) and, if it exists, prints the time since
// its stream time base and the configured SimGame::TimeScale.  The two doubles are the promoted
// floats of the printf call.
//@WRITTEN 0x004b151c ESBasePlugin::startFrame
void ESBasePlugin::startFrame()
{
   if( m_postProduction )
   {
      PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
      if( psc )
         Console->printf( "%7.2f   scale = %5.2f", manager->getCurrentTime() - psc->ssGetStreamTimeBase(),
                          Console->getFloatVariable( "SimGame::TimeScale", -999.0f ) );
   }
}

//---------------------------------------------------------------------------------------------
// endFrame (the last virtual), the FPS and
// poly-count readout.  Runs every frame but reports every two seconds: it accumulates a frame count
// and the renderer's own counters (read back out of the console) and, once the sample window is
// long enough, prints the averages and resets.  `$ConsoleWorld::DisplayFPS` gates it.
// A literal, not a `static const`: bcc32 pools the long double in the function's code segment.
#define FPS_MS_TO_SECONDS 0.001L

//@WRITTEN 0x004b1580 ESBasePlugin::endFrame
void ESBasePlugin::endFrame()
{
   if( Console->getBoolVariable( "ConsoleWorld::DisplayFPS", false ) )
   {
      if( sSeeded == 0 )
      {
         sEpoch = GetTickCount();
         sSeeded++;
      }

      DWORD now     = GetTickCount();
      DWORD elapsed = now - sEpoch;

      sFrames++;
      sEmitted  += Console->getIntVariable( "GFXMetrics::EmittedPolys",  0 );
      sRendered += Console->getIntVariable( "GFXMetrics::RenderedPolys", 0 );

      if( elapsed > 2000 && sFrames > 0 )
      {
         // `elapsed` is unsigned, so the conversion goes through a 64-bit intermediate (a 64-bit integer);
         // the 0.001 is a long double literal.  Milliseconds to seconds.
         float seconds = elapsed * FPS_MS_TO_SECONDS;
         float fps     = sFrames / seconds;

         Console->printf( "%1.2f sec. sample, avg fps: %3.2f, avg emitted: %d, avg rendered: %d",
                          seconds, fps, sEmitted / sFrames, sRendered / sFrames );

         // One zero and three stores of it: a chained assignment.
         sFrames = sEmitted = sRendered = 0;
         sEpoch  = now;
      }
   }
}

//---------------------------------------------------------------------------------------------
// consoleCallback (`createServerConsoleCallback`).
//
// One switch on the registered id (172 entries).
// Every arm that falls out returns the shared "true".  The prologue computes, for every command, the
// two worlds' managers and three PlayerManagers: the client manager (getManager(2)), the server manager
// (getManager(1)), the PlayerManager of the plugin's own manager (read with NO null test), and the
// client's and the server's.  Usage messages go to the global Console, not the console argument.
static const char *sRedbookName = "redbook";                                    // cdAudioNew's CDAudio name

#if STARSIEGE_VERSION >= 1004
inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}

#endif
//@WRITTEN 0x004b16a4 ESBasePlugin::consoleCallback
const char *ESBasePlugin::consoleCallback( CMDConsole *console, int id, int argc, const char *argv[] )
{
   SimManager    *clientManager       = SimGame::get()->getManager( SimGame::CLIENT );
   SimManager    *serverManager       = SimGame::get()->getManager( SimGame::SERVER );
   PlayerManager *playerManager       = PlayerManager::get( manager );
   PlayerManager *clientPlayerManager = clientManager ? PlayerManager::get( clientManager ) : 0;
   PlayerManager *serverPlayerManager = serverManager ? PlayerManager::get( serverManager ) : 0;
   bool           playerFocus         = false;                                  // set by playerFocusCamera
   Vehicle       *vehicle;

   switch( id )
   {
      //------------------------------------------------------------------ 170 appendSearchPath
      case Cmd_appendSearchPath:
         loadModule( Console->getVariable( "$consoleWorld::appendedSearchPath" ) );
         break;

      //------------------------------------------------------------------ 115 squawkChatEnabled
      case Cmd_squawkChatEnabled:
         if( argc == 2 )
            gSquawkChatEnabled = ( stricmp( argv[1], "false" ) != 0 );
         break;

      //------------------------------------------------------------------ 114 squawkEnabled
      // The two-argument form writes the squawk byte of whatever the name resolves to, with no
      // cast (original Vehicle's per-squadmate squawk flag, inside Vehicle's unmappedA04).
      case Cmd_squawkEnabled:
         if( argc == 2 )
         {
            gSquawkEnabled = ( stricmp( argv[1], "false" ) != 0 );
            break;
         }
         if( argc == 3 )
         {
            SimObject *obj = ( serverManager ? serverManager->findObject( argv[1] ) : 0 );
            // stable build: the original wrote the byte at 0xb18 of any object, so a wrong id wrote into other memory
            Vehicle *vehicle = obj ? dynamic_cast<Vehicle *>( obj ) : 0;
            if( vehicle )
#line 584
            {
               vehicle->chatterAllowed = ( stricmp( argv[2], "false" ) != 0 );
               break;
            }
            Console->printf( "squawkEnabled( squadmateId, t/f );" );
            break;
         }
         Console->printf( "squawkEnabled( squadmateId, t/f );" );
         Console->printf( "squawkEnabled( t/f );  - for all squadmates" );
         break;

      //------------------------------------------------------------------ 93 flushConsoleScheduler
      // Both worlds: unregister the scheduler, delete it (virtual dtor, flag 3) and
      // add a fresh one.  A world without a scheduler is left alone.
      case Cmd_flushConsoleScheduler:
         if( serverManager )
         {
            SimObject *sched = serverManager->findObject( SimConsoleSchedulerId );
            if( sched )
            {
               serverManager->unregisterObject( sched );
               delete sched;
               serverManager->addObject( new SimConsoleScheduler );
            }
         }
         if( clientManager )
         {
            SimObject *sched = clientManager->findObject( SimConsoleSchedulerId );
            if( sched )
            {
               clientManager->unregisterObject( sched );
               delete sched;
               clientManager->addObject( new SimConsoleScheduler );
            }
         }
         break;

      //------------------------------------------------------------------ 4 resetSimTimer
      case Cmd_resetSimTimer:
         if( serverManager )
            serverManager->eventQueue.setCurrentTime( 0 );
         if( clientManager )
            clientManager->eventQueue.setCurrentTime( 0 );
         break;

      //------------------------------------------------------------------ 76 GetLeader
      // The first member of the set whose type has 0x10200 (SimVehicleObjectType | bit 16).  The
      // error text goes through printf as the format, as in the original ("%group" -> %g).
      case Cmd_GetLeader:
         if( argc == 2 && serverManager )
         {
            SimObject *obj = serverManager->findObject( argv[1] );
            if( obj )
            {
               SimSet *set = dynamic_cast<SimSet *>( obj );
               if( set )
               {
                  for( SSSetWalk walk( set ); *walk; ++walk )
                  {
                     if( ( *walk )->getType().test( SimVehicleObjectType | SSTargetableObjectType ) )
                     {
                        itoa( ( *walk )->getId(), m_text, 10 );
                        return m_text;
                     }
                  }
               }
            }
         }
         Console->printf( "error:  GetLeader( %group );" );
         return "False";

      //------------------------------------------------------------------ 75 isSafe
      // isSafe( team, centerObjectId, radius [, vehicles] ): True when nothing hostile to the team is within the radius of the server
      // world's centre object; a fifth argument selects the vehicles instead of the turrets.  The team is resolved on the
      // plugin's own manager.
      case Cmd_isSafe:
         if( argc >= 4 && serverManager )
         {
            Int32 groupMask = tagStringToMask( argv[1], manager );
            if( groupMask )
            {
               SimObject *center = serverManager->findObject( argv[2] );
               if( center )
               {
                  bool safe;
                  if( argc == 5 )
                     safe = resolveGroupMaskAndCollectContainers( groupMask, center, true, atof( argv[3] ) );
                  else
                     safe = resolveGroupMaskAndCollectContainers( groupMask, center, false, atof( argv[3] ) );
                  if( safe )
                     return "True";
                  return "False";
               }
               else
                  Console->printf( "error: isSafe, param 2 must be object: %s;", argv[2] );
            }
            else
               Console->printf( "error: isSafe, param 1 must be team other than Neutral: %s;", argv[1] );
         }
         Console->printf( "error: isSafe( team, centerObjectId, radius );" );
         return "False";

      //------------------------------------------------------------------ 107..110 squad / general orders
      // setNameInList = setNameInList, removeNameFromList = removeNameFromList
      // the bool picks the general list.  Usage goes to the
      // console argument here.
      case Cmd_addSquadOrder:
         if( argc == 3 )
         {
            const char *label = argv[1];
            const char *exec  = argv[2];
            setNameInList( label, exec, false );
            break;
         }
         console->printf( "addSquadOrder(<label>, <consoleExecStr>)" );
         break;

      case Cmd_removeSquadOrder:
         if( argc == 2 )
         {
            const char *label = argv[1];
            removeNameFromList( label, false );
            break;
         }
         console->printf( "removeSquadOrder(<label>)" );
         break;

      case Cmd_addGeneralOrder:
         if( argc == 3 )
         {
            const char *label = argv[1];
            const char *exec  = argv[2];
            setNameInList( label, exec, true );
            break;
         }
         console->printf( "addGeneralOrder(<label>, <consoleExecStr>)" );
         break;

      case Cmd_removeGeneralOrder:
         if( argc == 2 )
         {
            const char *label = argv[1];
            removeNameFromList( label, true );
            break;
         }
         console->printf( "removeGeneralOrder(<label>)" );
         break;

      //------------------------------------------------------------------ 116/117 clientCursorOn/Off
      // One body, two ids: the cursor goes on for id 0x74.  The cast result (SimGui::Canvas)
      // is used with no null test, as in the original.
      case Cmd_clientCursorOn:
      case Cmd_clientCursorOff:
         if( argc != 1 )
         {
            console->printf( "%s();", argv[0] );
            return "False";
         }
         if( clientManager )
         {
            SimGui::Canvas *canvas =
               dynamic_cast<SimGui::Canvas *>( clientManager->findObject( "simCanvas" ) );
            if( canvas ) canvas->setCursorON( id == Cmd_clientCursorOn );   // stable build: NULL test
         }
         break;

      //------------------------------------------------------------------ 111 TRForceToDebrief (forceToDebrief with a mandatory reason and no objective test)
      case Cmd_TRForceToDebrief:
      {
         if( !gCampaignRoster.saveGameLoaded )
         {
            console->printf( "TRForceToDebrief: must be called from a single player training" );
            break;
         }
         if( argc != 2 )
         {
            console->printf( "TRForceToDebrief(<reason>)" );
            break;
         }
         if( !clientManager )
            break;
         SimGui::Canvas *canvas = dynamic_cast<SimGui::Canvas *>( clientManager->findObject( "simCanvas" ) );
         SimGui::Delegate *delegate = canvas->getDelegate();
         if( !dynamic_cast<SimGui::PlayDelegate *>( delegate ) &&
             !dynamic_cast<SimGui::MapViewDelegate *>( delegate ) )
            break;
         SimGui::Control *top = canvas->getTopDialog();
         if( top && top->getTag() == IDDLG_FORCE_EXIT )
            break;
         console->setVariable( "$Dlg::ForceExit", argv[1] );
         clientPlayerManager->postSequencedEvent( 20.0f );
         canvas->onMessage( 0, IDDLG_FORCE_EXIT );
         break;
      }

      //------------------------------------------------------------------ 112 forceToDebrief
      case Cmd_forceToDebrief:
      {
         enum { ForceExitFailedDialog = IDDLG_FORCE_EXIT_FAIL,
                ForceDebriefFailed = IDSTR_FORCE_DEBRIEF_FAIL, ForceDebriefSucceeded = IDSTR_FORCE_DEBRIEF_SUCCESS };
         if( !gCampaignRoster.saveGameLoaded )
         {
            console->printf( "must be called from a single player game" );
            break;
         }
         if( argc != 2 && argc != 1 )
         {
            console->printf( "forceToDebrief(<reason>)" );
            break;
         }
         if( !clientManager )
            break;
         SimGui::Canvas *canvas = dynamic_cast<SimGui::Canvas *>( clientManager->findObject( "simCanvas" ) );
         SimGui::Delegate *delegate = canvas->getDelegate();
         if( !dynamic_cast<SimGui::PlayDelegate *>( delegate ) &&
             !dynamic_cast<SimGui::MapViewDelegate *>( delegate ) )
            break;
         SimGui::Control *top = canvas->getTopDialog();
         if( top && top->getTag() == IDDLG_FORCE_EXIT )
            break;
         const bool completed = !stricmp( console->evaluate( "missionObjStatus();", true, 0, 0 ), "ALL_COMPLETED" );
         if( argc == 2 )
            console->setVariable( "$Dlg::ForceExit", argv[1] );
         else if( completed )
            console->setVariable( "$Dlg::ForceExit", SimTagDictionary::getString( ForceDebriefSucceeded ) );
         else
            console->setVariable( "$Dlg::ForceExit", SimTagDictionary::getString( ForceDebriefFailed ) );
         clientPlayerManager->postSequencedEvent( 20.0f );
         canvas->onMessage( 0, completed ? IDDLG_FORCE_EXIT : ForceExitFailedDialog );
         break;
      }
      //------------------------------------------------------------------ 113 SquadVictoryYell
      // Single player only.  Squadmates 1..3 by name on the server manager (no null
      // test of the manager), each offered chat line 0x2b on channel 1.
      case Cmd_SquadVictoryYell:
         if( gCampaignRoster.saveGameLoaded )
         {
            for( int i = 1; i < 4; i++ )
            {
               SimObject *mate = ( serverManager ? serverManager->findObject( avar( "PlayerSquad\\squadmate%i", i ) ) : 0 );
               if( mate )
                  ( (Vehicle *) mate )->maybePostRandomChatMessage( 0x2b, 1, 1.0f, 5.0f, 0 );
            }
         }
         break;

      //------------------------------------------------------------------ 71 serverInitScoreBoard
      case Cmd_serverInitScoreBoard:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "focus server first" );
            break;
         }
         if( !serverPlayerManager )
         {
            console->printf( "could not locate player manager on server" );
            break;
         }
         serverPlayerManager->buildScoreboardColumns();
         break;

      //------------------------------------------------------------------ 74 serverResetScores
      case Cmd_serverResetScores:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "focus server first" );
            break;
         }
         if( !serverPlayerManager )
         {
            console->printf( "could not locate player manager on server" );
            break;
         }
         serverPlayerManager->clearAllPlayerScoreFields();
         break;

      //------------------------------------------------------------------ 72 messageBox
      // messageBox( id, mesg [, skipLocal] ): id 0 broadcasts to every rep (team mask 0xf); a client id
      // (< 0xc00) names its rep, and a vehicle's object id resolves the rep owning that vehicle.
      case Cmd_messageBox:
      {
         if( !serverManager || !serverPlayerManager )
         {
            console->printf( "No server running." );
            break;
         }
         if( argc != 3 && argc != 4 )
         {
            console->printf( "messageBox( id, mesg ); - id of 0 implies broadcast" );
            return "false";
         }
         PlayerRep *rep;
         bool skipLocal = false;
         if( argc == 4 )
            skipLocal = ( stricmp( argv[3], "true" ) == 0 );
         Int32 targetId = atoi( argv[1] );
         if( targetId == 0 )
         {
            serverPlayerManager->storeSecondaryManagerString( argv[2], 0xf, 0, skipLocal );
            break;
         }
         if( targetId < 0xc00 )
            rep = serverPlayerManager->findEntryById( targetId );
         else
         {
            Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( targetId ) );
            rep = serverPlayerManager->findEntryByVehicle( vehicle );
         }
         if( !rep )
            return "false";
         serverPlayerManager->storeSecondaryManagerString( argv[2], 0, rep->id, skipLocal );
         break;
      }

      //------------------------------------------------------------------ 73 localMessageBox
      case Cmd_localMessageBox:
         if( argc != 2 || !clientPlayerManager )
         {
            console->printf( "localMessageBox( mesg );" );
            return "false";
         }
         clientPlayerManager->postChatTextEvent( argv[1] );
         break;
      //------------------------------------------------------------------ 79 getConnectedClient
      case Cmd_getConnectedClient:
         if( argc != 1 )
         {
            console->printf( "getConnectedClient();" );
            return "0";
         }
         if( clientManager )
         {
            sprintf( m_text, "%d", clientManager->getId() );
            return m_text;
         }
         return "0";

      //------------------------------------------------------------------ 80 ban
      // ban(playerId, minutes [, reason]): the server world's CSDelegate (id 0x23) bans the player's address for
      // the minutes; the cast result is used with no null test, as in the original.
      case Cmd_ban:
         if( argc != 3 && argc != 4 )
         {
            console->printf( "ban(playerId, minutes, <reason>);" );
            break;
         }
         if( !serverManager )
         {
            console->printf( "no server to ban player from" );
            break;
         }
         {
            ESCSDelegate *delegate = dynamic_cast<ESCSDelegate *>( serverManager->findObject( SimCSDelegateId ) );
            if( argc == 3 )
               delegate->banPlayer( atoi( argv[1] ), atoi( argv[2] ), 0 );
            else
               delegate->banPlayer( atoi( argv[1] ), atoi( argv[2] ), argv[3] );
         }
         break;

      //------------------------------------------------------------------ 34 record
      // record( [name] ): client only.  With the client's PlayerPacketStreamClient already present the arm only reports
      // (recording under way, or too late to start); with none it picks the first free
      // recordings\<name>[n].rec and sets $recorderFileName for the connect that follows.
      case Cmd_record:
      {
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            console->printf( "can only record from client" );
            break;
         }
         PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( (SimObjectId) PlayerPSCId );
         if( psc )
         {
            if( psc->ssIsRecordPending() )
               console->printf( "already recording" );
            else
               console->printf( "you must start recording BEFORE you enter a game" );
            break;
         }
         char name[ 128 ];
         char path[ 128 ];
         if( argc > 1 )
         {
            strncpy( name, argv[1], 100 ); name[ 100 ] = 0;   // stable build: bounded
            for( int i = 0; (int) strlen( name ) > i; i++ )
               if( name[i] == '\\' || name[i] == ' ' )
                  name[i] = '_';
         }
         else
            strcpy( name, "recording" );
         sprintf( path, "recordings\\%s.rec", name );
         int n = 0;
         while( GetFileAttributes( path ) != 0xffffffff )
            sprintf( path, "recordings\\%s%d.rec", name, n++ );
         console->setVariable( "recorderFileName", path );
         console->printf( "Recording file set to \"%s\"", path );
         break;
      }

      //------------------------------------------------------------------ 25 cycleCamera
      // the original PlayerPacketStreamClient (object 0x27c) found with NO cast; absent, the message
      // is printed; otherwise the free-camera flag is toggled through
      // setFreeCameraFlagAndRestoreView( !flag ).  The arm prints nothing else.
      case Cmd_cycleCamera:
      {
         PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( (SimObjectId) PlayerPSCId );
         if( !psc )
         {
            console->printf( "no playerPacketStreamClient, must not be in sim yet" );
            break;
         }
         psc->setFreeCameraFlagAndRestoreView( !gSSFreeCameraFlag );
         break;
      }

      //------------------------------------------------------------------ 2 resetPlayerManager
      // server only (getManager( 1 ) is the plugin's manager, else a message),
      // then findObject( 0x273 ) with NO cast and NO null test, and startMission( pm ).
      case Cmd_resetPlayerManager:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "resetPlayerManager: only works in server" );
            break;
         }
         {
            PlayerManager *pm = (PlayerManager *) manager->findObject( PlayerManagerId );
            pm->startMission();
         }
         break;

      //------------------------------------------------------------------ 3 resetGhostManager
      // Server only (the plugin's manager must be the server's).  The set at id 0x24 is used with no
      // cast; every member gets GhostManager::activate.
      case Cmd_resetGhostManager:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "resetGhostManager: only works in server" );
            break;
         }
         {
            SimSet *set = (SimSet *)manager->findObject( GhostManagerSetId );
            for( SimSet::iterator i = set->begin(); i != set->end(); i++ )
               ( (Net::GhostManager *)*i )->activate();
         }
         break;

      //------------------------------------------------------------------ 29 players / playerList
      // the plugin world's PlayerManager (dynamic_cast);
      // printPlayerList (PlayerManager.cpp), else "no player manager".
      case Cmd_players:
         {
            PlayerManager *pm = dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
            if( pm )
               pm->printPlayerList();
            else
               console->printf( "no player manager" );
         }
         break;

      //------------------------------------------------------------------ 0 initializeServer
      case Cmd_initializeServer:
         initializeServer();
         break;

      //------------------------------------------------------------------ 28 loadExplosionTables
      // Into the plugin's own manager: the focused world, the client at console.cs time.
      case Cmd_loadExplosionTables:
         if( !SimDebrisTable::loaded( manager ) )
            SimDebrisTable::load( "debris_data.dat", manager );
         if( !SimExplosionTable::loaded( manager ) )
            SimExplosionTable::load( "explosion_data.dat", manager );
         if( !SimFireTable::loaded( manager ) )
            SimFireTable::load( "fire_data.dat", manager );
         break;
      //------------------------------------------------------------------ 138 PreLoadExplosionTables
      // The SERVER's preload manager (id 0x30) -- no null test on the server
      // manager -- then the CLIENT's three tables each preload into it (a virtual, onPreLoad),
      // then the two core shapes (preLoadCoreShapes) unconditionally.
      case Cmd_PreLoadExplosionTables:
         {
            SimPreLoadManager *plm = serverManager ? SimPreLoadManager::get( serverManager ) : 0;   // stable build: NULL test
            if( !plm )
               break;
            if( clientManager )
            {
               SimDebrisTable *debris = SimDebrisTable::find( clientManager );
               if( debris )
                  debris->onPreLoad( plm );
               SimExplosionTable *explosions = SimExplosionTable::find( clientManager );
               if( explosions )
                  explosions->onPreLoad( plm );
               SimFireTable *fires = SimFireTable::find( clientManager );
               if( fires )
                  fires->onPreLoad( plm );
            }
            preLoadCoreShapes( plm );
         }
         break;

      //------------------------------------------------------------------ 19 damage
      // The first locally owned Vehicle of the plugin's world has its damage block print the armor and shield status
      // (the same walk as damageDetail below).
      case Cmd_damage:
         {
         for( SimSetIterator it( manager ); *it; ++it )
         {
            vehicle = dynamic_cast<Vehicle *>( *it );
            if( vehicle && vehicle->isLocallyOwned() )
            {
               CMDConsole *out = console;
               vehicle->esDamageRecord.printArmorAndShieldStatus( out, vehicle->getManager() );
               break;
            }
         }
         }
         break;

      //------------------------------------------------------------------ 20 damageDetail
      // The first Vehicle of the plugin's world that is locally owned (state flag bit 0) has its damage block's
      // part-contains description built.
      case Cmd_damageDetail:
         {
         for( SimSetIterator it( manager ); *it; ++it )
         {
            vehicle = dynamic_cast<Vehicle *>( *it );
            if( vehicle && vehicle->isLocallyOwned() )
            {
               CMDConsole *out = console;
               vehicle->esDamageRecord.buildPartContainsDescription( out, vehicle->getManager() );
               break;
            }
         }
         }
         break;

      //------------------------------------------------------------------ 17 showMem
      case Cmd_showMem:
         m_showMem = !m_showMem;
         break;

      //------------------------------------------------------------------ 7 orbitCamera
      // orbitCamera(objName): the named object and the "orbitCamera" camera; a SimSet target goes to
      // the (empty) hook, anything else becomes the camera's target.
      case Cmd_orbitCamera:
         if( argc == 2 )
         {
            SimObject *target = manager->findObject( argv[ 1 ] );
            SimCameraOrbit *orbit = (SimCameraOrbit *) manager->findObject( "orbitCamera" );
            if( target && orbit )
            {
               if( dynamic_cast<SimSet *>( target ) )
                  orbitCameraIgnoreSetTarget( orbit, target );
               else
                  orbit->setTarget( target );
            }
            else
               console->printf( "getPosition: could not find object '%s'", argv[ 1 ] );
         }
         else
            console->printf( "orbitCamera objName" );
         break;

      //------------------------------------------------------------------ 10 unFocusCamera
      // The plugin's world, swapped for the client when it is the server's.  `argc - 1 < 0` is the
      // original guard, so argc == 1 still reads argv[1].  The event (type 0x415)
      // is built on the stack and handed to processEvent.
      case Cmd_unFocusCamera:
         {
            SimManager *mgr = manager;
            if( SimGame::get()->getManager( SimGame::SERVER ) == mgr )
               mgr = SimGame::get()->getManager( SimGame::CLIENT );
            if( !mgr || argc < 1 )
               break;
            SimObject *obj = mgr->findObject( argv[1] );
            if( !obj )
               break;
            SimCameraUnmountEvent ev;
            obj->processEvent( &ev );
         }
         break;

      //------------------------------------------------------------------ 8 playerFocusCamera
      // Sets a local flag and runs focusCamera's body (the arm is that one store and a fall-through).
      case Cmd_playerFocusCamera:
         playerFocus = true;

      //------------------------------------------------------------------ 9 focusCamera
      case Cmd_focusCamera:
         {
            if( playerFocus && Console->getBoolVariable( "$camera::lockFocus", false ) &&
                !Console->getBoolVariable( "$camera::lockFocusOverride", false ) )
               break;
            SimManager *cameraManager = manager;
            if( cameraManager == SimGame::get()->getManager( SimGame::SERVER ) )
               cameraManager = SimGame::get()->getManager( SimGame::CLIENT );
            if( !cameraManager || argc < 2 )
               break;
            Console->setVariable( "$Client::Camera", argv[1] );
            SimGui::TSControl *control = (SimGui::TSControl *) cameraManager->findObject( (SimObjectId) SimGui::HudManagerObjectId );
            SimGroup *ghostGroup = (SimGroup *) cameraManager->findObject( "GhostGroup" );
            if( !control )
               break;
            SimObject *target = cameraManager->findObject( argv[1] );
            if( !target && ghostGroup )
               target = ghostGroup->findObject( argv[1] );
            if( !target )
               {
               console->dbprintf( 2, "FocusCamera: Could not find camera %s", argv[1] );
               return "False";
               }
            Vehicle *vehicle = dynamic_cast<Vehicle *>( target );
            enum { FocusCameraExcludedObjectType = 0x4000 };
            if( vehicle && ( vehicle->getType() & FocusCameraExcludedObjectType ) )
               break;
            SimObject *data = 0;
            if( argc >= 3 )
               {
               data = cameraManager->findObject( argv[2] );
               if( !data && ghostGroup )
                  data = ghostGroup->findObject( argv[2] );
               if( !data )
                  {
                  console->dbprintf( 2, "FocusCamera: Could not find object %s", argv[2] );
                  return "False";
                  }
               }
            if( !target )                                          // the null test is original's, though the lookups above already returned
               break;
            if( target->flags.test( SS_SIM_OBJECT_DELETED_OR_REMOVED ) )
               break;
            control->setObject( target, data );
            PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) cameraManager->findObject( (SimObjectId) PlayerPSCId );
            if( psc )
               psc->writeRecorderStreamEntry( target, data );
         }
         break;

      //------------------------------------------------------------------ 11 smoothCameraPath
      // Proceeds when there is a server OR argc is 2 (so a missing server with argc 2 still reaches
      // findObject, as in the original); the object gets a stack SimMessageEvent with message 0x61b4a.
      case Cmd_smoothCameraPath:
         if( !serverManager || argc != 2 )   // stable build: was &&
            break;
         {
            SimObject *obj = serverManager->findObject( argv[1] );
            if( !obj )
               break;
            SimMessageEvent ev;
            ev.message = IDITG_TANGENT;
            obj->processEvent( &ev );
         }
         break;
      //------------------------------------------------------------------ 6 setPosition
      // objName x y z [zrot [xrot]], the angles in degrees (converted by pi/180).  identity,
      // postRotateX(xrot), postRotateZ(zrot), postTranslate(x,y,z) -- the order the inline matrix
      // code runs in -- then a SimObjectTransformEvent (type 0x405) posted to
      // the object (postCurrentEvent).
      case Cmd_setPosition:
         if( argc > 4 )
         {
            float x, y, z;
            float zrot = 0.0f;
            float xrot = 0.0f;
            sscanf( argv[2], "%f", &x );
            sscanf( argv[3], "%f", &y );
            sscanf( argv[4], "%f", &z );
            if( argc > 5 )
               sscanf( argv[5], "%f", &zrot );
            if( argc > 6 )
               sscanf( argv[6], "%f", &xrot );
            zrot *= (float)( M_PI / 180.0 );
            xrot *= (float)( M_PI / 180.0 );

            SimObject *obj = manager->findObject( argv[1] );
            if( obj )
            {
               TMat3F mat;
               mat.identity();
               mat.postRotateX( xrot );
               mat.postRotateZ( zrot );
               mat.postTranslate( Point3F( x, y, z ) );
               SimObjectTransformEvent::post( obj, mat );
            }
            else
               console->printf( "setPosition: could not find object '%s'", argv[1] );
         }
         else
            console->printf( "setPosition objName x y z [zrot [xrot]]" );
         break;

      //------------------------------------------------------------------ 5 getPosition
      // The transform: read straight from the object when the type has any of 0x3200, else asked for
      // with a SimObjectTransformQuery (0x401), else identity.  With no field argument it prints
      // "(x, y, z, zrot = deg) name" to the console argument and returns "x y z"; otherwise the
      // first letter of argv[2] picks x / y / z, r (radians) or d (degrees, 180/pi),
      // and anything else formats 0.0.
      case Cmd_getPosition:
         if( argc == 1 )
         {
            Console->printf( "getPosition(%%object, [ x | y | z | rot ])" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[1] );
            if( !obj )
            {
               Console->printf( "getPosition() can't find object \"%s\"", argv[1] );
               break;
            }
            TMat3F mat;
            if( obj->getType() & SSSolidObjectTypes )
               mat = static_cast<SimMovement *>( obj )->transform;
            else
            {
               SimObjectTransformQuery q;
               if( obj->processQuery( &q ) )
                  mat = q.tmat;
               else
                  mat.identity();
            }
            if( argc == 2 )
            {
               console->printf( "(%6.3f, %6.3f, %6.3f, zrot = %6.3f) %s", mat.p.x, mat.p.y, mat.p.z,
                                computeHeadingFromVector( &mat ) * ( 180.0 / M_PI ), argv[1] );
               sprintf( m_text, "%f %f %f", mat.p.x, mat.p.y, mat.p.z );
            }
            else
            {
               switch( argv[2][0] )
               {
                  case 'X':
                  case 'x':
                     sprintf( m_text, "%f", mat.p.x );
                     break;
                  case 'Y':
                  case 'y':
                     sprintf( m_text, "%f", mat.p.y );
                     break;
                  case 'Z':
                  case 'z':
                     sprintf( m_text, "%f", mat.p.z );
                     break;
                  case 'R':
                  case 'r':
                     sprintf( m_text, "%f", computeHeadingFromVector( &mat ) );
                     break;
                  case 'D':
                  case 'd':
                     sprintf( m_text, "%f", computeHeadingFromVector( &mat ) * ( 180.0 / M_PI ) );
                     break;
                  default:
                     sprintf( m_text, "%f", 0.0 );
                     break;
               }
            }
            return m_text;
         }

      //------------------------------------------------------------------ 12 warpObject
      // Asks "easyCamera" (on the plugin's world) for its transform and posts it to the object.
      case Cmd_warpObject:
         if( argc == 2 )
         {
            SimObjectTransformQuery q;
            SimObject *cam = manager->findObject( "easyCamera" );
            SimObject *obj = manager->findObject( argv[1] );
            if( cam )
            {
               if( cam->processQuery( &q ) )
               {
                  if( obj )
                     SimObjectTransformEvent::post( obj, q.tmat );
                  else
                     console->printf( "Object %s not found", argv[1] );
               }
               else
                  console->printf( "easyCamera does not recognize query" );
            }
            else
               console->printf( "Object \"easyCamera\" not enabled" );
         }
         else
            console->printf( "warpObject objName" );
         break;

      //------------------------------------------------------------------ 14 tagGetString
      // The dictionary at id 0x1a on the plugin's world (no cast) only gates the lookup.
      case Cmd_tagGetString:
         if( argc == 2 )
         {
            SimObject *dictionary = manager->findObject( SimDefaultTagDictionaryId );
            if( dictionary )
            {
               Int32 tag = atoi( argv[1] );
               console->printf( "%d: %s", tag, SimTagDictionary::getString( manager, tag ) );
            }
            else
               console->printf( "No Tagdictionary loaded" );
         }
         else
            console->printf( "tagGetString id" );
         break;

      //------------------------------------------------------------------ 15 forceFrameRender
      case Cmd_forceFrameRender:
         forceRenderSingleFrame();
         break;

      //------------------------------------------------------------------ 16 newNavigation
      // find the Navigation (id 0x267, by findObject), hand a live one to
      // SimManager::deleteObject, then add a new Navigation
      // through the manager's addObject.
      case Cmd_newNavigation:
         {
            SimObject *old = manager->findObject( 0x267 );
            if( old )
               manager->deleteObject( old );
            manager->addObject( new Navigation );
         }
         break;
      //------------------------------------------------------------------ 21 dropPod
      // Server only.  argc 2..8 except 6:
      //   dropPod(marker [,vehicle])        -- the marker's position: a SimMovement's transform.p,
      //                                        else a SimCollideable's position
      //   dropPod(x, y, z [,vehicle])       -- that position
      //   dropPod(a.x..a.z, b.x..b.z [,vehicle]) -- start a, destination b
      // Fewer than 7 arguments build DropPod( pos, vehicle ), else DropPod( a, b,
      // vehicle ); either is added to the plugin's manager.  The
      // vehicle name is optional everywhere (0 when absent).
      case Cmd_dropPod:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "dropPod:  server side only" );
            break;
         }
         if( argc < 2 || argc > 8 || argc == 6 )
         {
            console->printf( "dropPod(marker,[vehicle]); or dropPod(x,y,z,[vehicle]); or" );
            console->printf( "dropPod(a.x,a.y,a.z,b.x,b.y,b.z,[vehicle]);" );
            break;
         }
         {
            const char *vehicleName = 0;
            Point3F     pos;
            Point3F     start;
            Point3F     dest;
            if( argc == 2 || argc == 3 )
            {
               SimObject     *marker = manager->findObject( argv[1] );
               SimMovement *mover  = dynamic_cast<SimMovement *>( marker );
               if( mover )
                  pos = mover->transform.p;
               else
               {
                  SimCollideable *coll = dynamic_cast<SimCollideable *>( marker );
                  if( coll )
                     pos = coll->getTransform().p;
                  else
                  {
                     console->printf( "dropPod:  not a legal marker" );
                     break;
                  }
               }
               if( argc == 3 )
                  vehicleName = argv[2];
            }
            else if( argc == 4 || argc == 5 )
            {
               pos.x = atof( argv[1] );
               pos.y = atof( argv[2] );
               pos.z = atof( argv[3] );
               if( argc == 5 )
                  vehicleName = argv[4];
            }
            else
            {
               start.x = atof( argv[1] );
               start.y = atof( argv[2] );
               start.z = atof( argv[3] );
               dest.x  = atof( argv[4] );
               dest.y  = atof( argv[5] );
               dest.z  = atof( argv[6] );
               if( argc == 8 )
                  vehicleName = argv[7];
            }
            if( argc < 7 )
               manager->addObject( new DropPod( pos, vehicleName ) );
            else
               manager->addObject( new DropPod( start, dest, vehicleName ) );
         }
         break;

      //------------------------------------------------------------------ 22 setDropPodParams
      // setDropPodParams( dir.x, dir.y, dir.z [, dropHeight [, dropSpeed [, dropNearDist]]] ): the direction
      // (z must not be positive) is normalised into the drop-pod direction, the optional values overwrite the other
      // three drop-pod parameters, and every rep is sent a DropPodParamEvent (0x470) carrying all six.
      case Cmd_setDropPodParams:
      {
         if( argc < 4 || argc > 7 )
         {
            console->printf( "setDropPodParams(dir.x,dir.y,dir.z,[dropHeight],[dropSpeed],[dropNearDist]);" );
            break;
         }
         if( atof( argv[3] ) > 0.0f )
         {
            console->printf( "setDropPodParams:  dir.z must be negative" );
            break;
         }
         gDropPodDefaultDirection.x = atof( argv[1] );
         gDropPodDefaultDirection.y = atof( argv[2] );
         gDropPodDefaultDirection.z = atof( argv[3] );
         gDropPodDefaultDirection.normalize();
         if( argc > 4 )
            gSSDropPodStartDistance = atof( argv[4] );
         if( argc > 5 )
            gSSDropPodSpeed = atof( argv[5] );
         if( argc > 6 )
            gSSDropPodNearRadius = atof( argv[6] );
         Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();
         for( int i = 0; i < reps.size(); i++ )
         {
            Int32 repId = reps[ i ]->id;
            DropPodParamEvent *ev = new DropPodParamEvent;
            ev->direction     = gDropPodDefaultDirection;
            ev->startDistance = gSSDropPodStartDistance;
            ev->speed         = gSSDropPodSpeed;
            ev->nearRadius    = gSSDropPodNearRadius;
            ev->address.set( 0x275, repId );
            manager->postCurrentEvent( ev );
         }
         break;
      }

      //------------------------------------------------------------------ 23 snow
      // The plugin world's Snowfall (original id 0x274), created and added when
      // absent -- before the argument check.  intensity [wind-x wind-y]: wind-y is read with "%i"
      // into the float, as in the original.  setRendering (!v, mask 4), off when
      // intensity^2 < 1e-12.
      case Cmd_snow:
         {
            Snowfall *snow = dynamic_cast<Snowfall *>( manager->findObject( SnowfallId ) );
            if( !snow )
            {
               snow = new Snowfall;
               manager->addObject( snow );
            }
            if( argc != 2 && argc != 4 )
            {
               console->printf( "snow:  intensity [wind-x wind-y]" );
               break;
            }
            float   intensity;
            Point3F wind;
            wind.x = 0.0f;
            wind.y = 0.0f;
            wind.z = 0.0f;
            sscanf( argv[1], "%f", &intensity );
            if( argc > 2 )
            {
               sscanf( argv[2], "%f", &wind.x );
               sscanf( argv[3], "%i", &wind.y );
            }
            snow->setIntensity( intensity );
            if( IsEqual( intensity, 0.0f ) )
               snow->setRendering( false );
            else
               snow->setRendering( true );
            snow->setWind( *(Point2F *)&wind );
         }
         break;

      //------------------------------------------------------------------ 26 createServer
      // serverName [noPlayers] [password]: the name upper-cased in a copy, players default 5 and
      // passed +1; the bring-up is console script, the last focusClient echoed.
      case Cmd_createServer:
         if( argc < 2 )
         {
            console->printf( "createServer serverName [noPlayers] [password]" );
            break;
         }
         {
            char name[ 64 ];
            strncpy( name, argv[1], 63 ); name[ 63 ] = 0;   // stable build: bounded
            int len = strlen( name );
            for( int i = 0; i < len; i++ )
               name[i] = (char)toupper( name[i] );
            int players = 5;
            if( argc > 2 )
               players = atoi( argv[2] );
            const char *password = "";
            if( argc > 3 )
               password = argv[3];
            Console->evaluate( "focusClient();", false );
            Console->evaluate( "deleteServer();", false );
            Console->evaluate( "newServer();", false );
            Console->evaluate( "focusServer();", false );
            Console->evaluate( "newNetProvider(ip);", false );
            Console->evaluatef( "newNetSession(\"%s\",\"%s\",%d,%s);", name, name, players + 1, password );
            initializeServer();
            Console->evaluate( "focusClient();", true );
         }
         break;

      //------------------------------------------------------------------ 27 CheckForDups
      // Every object present in both worlds' top sets, by pointer: " Duplicate entry: id, name,
      // class" -- the avar result is the printf format, as in the original.
      case Cmd_CheckForDups:
         if( !serverManager || !clientManager )
            break;
         console->printf( "Checking managers for duplicate entries" );
         {
            for( SimSet::iterator s = serverManager->begin(); s != serverManager->end(); s++ )
               for( SimSet::iterator c = clientManager->begin(); c != clientManager->end(); c++ )
                  if( *c == *s )
                     console->printf( "%s", avar( " Duplicate entry: %i, %s, %s", ( *s )->getId(),
#ifdef __clang__
                                            ( *s )->getName(), port_rtti_class_name(typeid( **s ).name()) ) );
#else
                                            ( *s )->getName(), typeid( **s ).name() ) );
#endif
#line 1601
         }
         console->printf( "Manager check complete" );
         break;
      //------------------------------------------------------------------ 32 GoToSimRes
      // On the plugin world's "simCanvas" (GWCanvas): only while the size is
      // locked.  The sim resolution from the $pref::GWC::SIM_FS_* or SIM_WIN_* prefs
      // (isFullScreen: the canvas's full-screen size is set and equals the current size), unlockSize, setClientSize;
      // windowed, the window is then kept 50 pixels inside the screen (setPosition).
      case Cmd_GoToSimRes:
         {
            GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
            if( !canvas || !canvas->isSizeLocked() )
               break;
            Point2I size;
            if( canvas->isFullScreen() )
            {
               size.x = Console->getIntVariable( "$pref::GWC::SIM_FS_WIDTH", 640 );
               size.y = Console->getIntVariable( "$pref::GWC::SIM_FS_HEIGHT", 480 );
            }
            else
            {
               size.x = Console->getIntVariable( "$pref::GWC::SIM_WIN_WIDTH", 640 );
               size.y = Console->getIntVariable( "$pref::GWC::SIM_WIN_HEIGHT", 480 );
            }
            canvas->unlockSize();
            canvas->setClientSize( size );
            if( canvas->isFullScreen() )
               break;
            Point2I pos = canvas->getPosition();
            if( pos.x < 0 )
               pos.x = 0;
            if( pos.y < 0 )
               pos.y = 0;
            Point2I maxPos;
            maxPos.x = GetSystemMetrics( SM_CXSCREEN ) - 50;
            maxPos.y = GetSystemMetrics( SM_CYSCREEN ) - 50;
            if( maxPos.x < pos.x )
               pos.x = maxPos.x;
            if( maxPos.y < pos.y )
               pos.y = maxPos.y;
            canvas->setPosition( pos );
         }
         break;

      //------------------------------------------------------------------ 31 GoToShellRes
      // Refuses ("false") when there is no canvas or its size is already locked; otherwise saves
      // the current client size into the FS or WIN prefs, goes to 640x480, locks the size and puts
      // WS_MAXIMIZEBOX back (lockSize clears it) on the window.
      case Cmd_GoToShellRes:
         {
            GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
            if( !canvas || canvas->isSizeLocked() )
               return "false";
            Point2I size = canvas->getClientSize();
            if( canvas->isFullScreen() )
            {
               Console->setIntVariable( "$pref::GWC::SIM_FS_WIDTH", size.x );
               Console->setIntVariable( "$pref::GWC::SIM_FS_HEIGHT", size.y );
            }
            else
            {
               Console->setIntVariable( "$pref::GWC::SIM_WIN_WIDTH", size.x );
               Console->setIntVariable( "$pref::GWC::SIM_WIN_HEIGHT", size.y );
            }
            canvas->setClientSize( Point2I( 640, 480 ) );
            canvas->lockSize();
            LONG style = GetWindowLong( canvas->getHandle(), GWL_STYLE );
            style |= WS_MAXIMIZEBOX;
            SetWindowLong( canvas->getHandle(), GWL_STYLE, style );
         }
         break;

      //------------------------------------------------------------------ 33 ForceToShellRes
      // GoToShellRes without saving the size.
      case Cmd_ForceToShellRes:
         {
            GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
            if( !canvas || canvas->isSizeLocked() )
               return "false";
            canvas->setClientSize( Point2I( 640, 480 ) );
            canvas->lockSize();
            LONG style = GetWindowLong( canvas->getHandle(), GWL_STYLE );
            style |= WS_MAXIMIZEBOX;
            SetWindowLong( canvas->getHandle(), GWL_STYLE, style );
         }
         break;

      //------------------------------------------------------------------ 30 GoFullWhenBoth640x480
      // guaranteeRequestedClientSize = true; centerBloatedWindow = true unless the
      // surface is an OpenGL one; minimum size 320x200
      // (GWWindow::setMinSize).
      case Cmd_GoFullWhenBoth640x480:
         {
            GWCanvas *canvas = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
            if( !canvas )
               return "false";
            canvas->guaranteeReqClientSize( true );
            if( !dynamic_cast<OpenGL::Surface *>( canvas->getSurface() ) )
               canvas->centerBloatedWin( true );
            canvas->setMinSize( Point2I( 320, 200 ) );
         }
         break;
      //------------------------------------------------------------------ 39 missionEndConditionMet
      // endMission on the plugin world's PlayerManager.
      case Cmd_missionEndConditionMet:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
               pm->endMission();
         }
         break;

      //------------------------------------------------------------------ 38 notifyMissionEnd
      // Server only, argc must be 2, then the plugin world's PlayerManager
      // (findObject 0x273, dynamic_cast) gets notifyAllPlayersMissionEnd( argv[1] ): a
      // MissionEndNotifyEvent per rep. It does NOT end the mission (inc/ssScoring.h said it reaches
      // endMission).
      case Cmd_notifyMissionEnd:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "NotifyMissionEnd: only works in server" );
            break;
         }
         if( argc != 2 )
         {
            console->printf( "NotifyMissionEnd <SimTag/Text>" );
            break;
         }
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
               pm->notifyAllPlayersMissionEnd( argv[ 1 ] );
         }
         break;

      //------------------------------------------------------------------ 35 fadeEvent
      // fadeEvent id In/Out duration redF greenF blueF: one FadeEvent to the rep whose client id matches
      // (0: every rep); the result is how many were sent.  The key is left as the constructor leaves it.
      case Cmd_fadeEvent:
      {
         if( argc != 7 )
         {
            console->printf( "fadeEvent id In/Out duration redF greenF blueF" );
            console->printf( "id is playerId to send fade to, 0 for all players" );
            console->printf( "returns no of events sent" );
            break;
         }
         SSAcFade fade;
         fade.mode = ( argv[ 2 ][ 0 ] == 'I' || argv[ 2 ][ 0 ] == 'i' ) ? 1 : 2;
         fade.color.set( (float) atof( argv[ 4 ] ), (float) atof( argv[ 5 ] ), (float) atof( argv[ 6 ] ) );
         fade.duration = (float) atof( argv[ 3 ] );
         Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();
         Int32 targetId = atoi( argv[ 1 ] );
         Int32 sent = 0;
         for( int i = 0; i < reps.size(); i++ )
         {
            if( targetId && reps[ i ]->id != targetId )
               continue;
            FadeEvent *ev = new FadeEvent;
            ev->fade = fade;
            ev->address.set( 0x275, reps[ i ]->id );
            manager->postCurrentEvent( ev );
            sent++;
         }
         sprintf( m_text, "%d", sent );
         return m_text;
      }

      //------------------------------------------------------------------ 36 ffEvent
      // "ffEvent startTime fadeOutDuration endTime fadeInDuration": the demo-playback
      // fade.  Three events go to the plugin's own manager: a RecordingMarkerEvent seeking the recording to
      // endTime (the only construction of that class in the image), a fade OUT of fadeOutDuration ending at startTime, and a fade IN of fadeInDuration
      // starting at endTime.  Times are relative to the PSC's stream time base.
      case Cmd_ffEvent:
      {
         PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( (SimObjectId) PlayerPSCId );
         if( !psc )
         {
            console->printf( "ffEvent: PlayerPacketStreamClient doesn't exist" );
            break;
         }
         if( argc != 5 )
         {
            console->printf( "ffEvent startTime fadeOutDuration endTime fadeInDuration" );
            break;
         }

         RecordingMarkerEvent *marker = new RecordingMarkerEvent;
         marker->type = RecordingMarkerEventType;
         marker->SimEvent::time = (float) atof( argv[ 1 ] ) + psc->ssGetStreamTimeBase();
         marker->address.set( psc );
         marker->mode = 0;
         const float seekTime = (float) atof( argv[ 3 ] ) + psc->ssGetStreamTimeBase();
         marker->time = seekTime;
         manager->postEvent( marker, false );

         const Int32 fadeKey = findHudObject( manager )->getFadeKey();

         FadeEvent *fadeOut = new FadeEvent;
         ColorF black( 0.0f, 0.0f, 0.0f );
         fadeOut->fade.color = black;
         fadeOut->fade.duration = (float) atof( argv[ 2 ] );
         fadeOut->fade.mode = 2;
         fadeOut->SimEvent::time = marker->SimEvent::time - fadeOut->fade.duration;
         fadeOut->address.set( 0x275 );
         fadeOut->key = fadeKey;
         manager->postEvent( fadeOut, false );

         FadeEvent *fadeIn = new FadeEvent;
         ColorF fadeInColor( 0.0f, 0.0f, 0.0f );
         fadeIn->fade.color = fadeInColor;
         fadeIn->fade.duration = (float) atof( argv[ 4 ] );
         fadeIn->fade.mode = 1;
         fadeIn->SimEvent::time = seekTime;
         fadeIn->address.set( 0x275 );
         fadeIn->key = fadeKey;
         manager->postEvent( fadeIn, false );
         break;
      }

      //------------------------------------------------------------------ 37 editWG
      // editWG group[A|B|C] wp1 wp2 ...: the first locally owned Vehicle of the plugin's world (the damage walk)
      // has the group's twelve membership bytes cleared and each following argument's first character,
      // less '1', set as a member mount.  Usage with no argument (it lists A|B|C, the code accepts A..D, the four
      // groups); "illegal weapon group" outside A..D; "player not found" without a vehicle.
      // A vehicle whose WeaponArray is unset ends the command silently.
      case Cmd_editWG:
         {
         if( argc == 1 )
         {
            console->printf( "editWG:  group[A|B|C] wp1 wp2 wp3..." );
            break;
         }
         Vehicle *vehicle = 0;
         SimSetIterator it( manager );
         for( ; *it; ++it )
         {
            vehicle = dynamic_cast<Vehicle *>( *it );
            if( vehicle && vehicle->isLocallyOwned() )
               break;
            vehicle = 0;
         }
         if( vehicle )
         {
            WeaponArray *weapons = vehicle->weaponArray;
            if( !weapons )
               break;
            Int32 group = argv[1][0] - 'A';
            if( group < 0 || group > 3 )
            {
               console->printf( "editWG:  illegal weapon group" );
               break;
            }
            SSWeaponGroupSlots *weaponGroup = weapons->getWeaponGroup( group );
            weaponGroup->clearTable();
            for( Int32 i = 0; i < argc - 2; i++ )
               weaponGroup->setSlot( argv[ i + 2 ][0] - '1', true );
         }
         else
            console->printf( "editWG:  player not found" );
         }
         break;

      //------------------------------------------------------------------ 40 toggleFPS
      case Cmd_toggleFPS:
         console->setBoolVariable( "ConsoleWorld::DisplayFPS",
                                   console->getBoolVariable( "ConsoleWorld::DisplayFPS", false ) ? false : true );
         break;
      //------------------------------------------------------------------ 41..44 player queries
      // One idiom: the plugin world's PlayerManager (dynamic_cast), argc 2, then
      // the rep: below 0xc00 a client id (findEntryById, R3: the rep vector), at or above it a
      // vehicle's object id (dynamic_cast to Vehicle, then
      // findEntryByVehicle, the ClientRep stand-in's rep).  Original rep fields: kills,
      // deaths, ping (always 0 in the original image: R3 reads the rep, not the Tribes
      // ClientRep::ping) and the name (inline).
      case Cmd_getKills:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getKills( id );" );
               return "0";
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
               {
                  Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( n ) );
                  rep = pm->findEntryByVehicle( vehicle );
               }
            if( !rep )
               return "0";
            sprintf( m_text, "%d", rep->kills );
            return m_text;
         }

      case Cmd_getDeaths:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 )
            {
               console->printf( "getDeaths( id );" );
               return "0";
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
               {
                  Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( n ) );
                  rep = pm->findEntryByVehicle( vehicle );
               }
            if( !rep )
               return "0";
            sprintf( m_text, "%d", rep->deaths );
            return m_text;
         }

      case Cmd_getPing:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getPing( id );" );
               return "0";
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
               {
                  Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( n ) );
                  rep = pm->findEntryByVehicle( vehicle );
               }
            if( !rep )
               return "0";
            sprintf( m_text, "%d", rep->ping );
            return m_text;
         }

      // getName answers tag 0x1fc77's string when there is no such player.
      case Cmd_getName:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getName( id );" );
               return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
               {
                  Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( n ) );
                  rep = pm->findEntryByVehicle( vehicle );
               }
            if( !rep )
               return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
            return rep->name;
         }

      //------------------------------------------------------------------ 45 getMarkerName
      // ESNavMarker by numeric id on the plugin world; its name.
      case Cmd_getMarkerName:
         if( argc != 2 )
         {
            console->printf( "getMarkerName( id )" );
            return "";
         }
         {
            Int32 n = atoi( argv[1] );
            ESNavMarker *marker = dynamic_cast<ESNavMarker *>( manager->findObject( n ) );
            if( !marker )
            {
               console->printf( "not a valid nav marker" );
               return "";
            }
            return marker->nameString;
         }

      //------------------------------------------------------------------ 46 getObjectName
      // By numeric id on the server world (no null test of it); the object's name.
      case Cmd_getObjectName:
         if( argc != 2 )
         {
            console->printf( "getObjectName: objectId" );
            break;
         }
         {
            SimObject *obj = ( serverManager ? serverManager->findObject( (SimObjectId)atoi( argv[1] ) ) : 0 );
            if( obj )
               return obj->getName();
            return "";
         }

      //------------------------------------------------------------------ 47 getObjectId
      case Cmd_getObjectId:
         if( argc != 2 )
         {
            console->printf( "getObjectId: objectName" );
            break;
         }
         {
            SimObject *obj = ( serverManager ? serverManager->findObject( argv[1] ) : 0 );
            if( obj )
            {
               sprintf( m_text, "%d", obj->getId() );
               return m_text;
            }
            return "";
         }

      //------------------------------------------------------------------ 48 getSquad
      // the getName idiom with the rep's inline squad as the answer:
      // usage "getSquad( id );" and tag 0x1fc77 (resolveTag) on a bad call or
      // no such player.  R4: the squad is filled at the add (clientAdded).
      case Cmd_getSquad:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getSquad( id );" );
               return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
               {
                  Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( n ) );
                  rep = pm->findEntryByVehicle( vehicle );
               }
            if( !rep )
               return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
            return rep->squad;
         }
      //------------------------------------------------------------------ 49 getTeam
      // A client id answers the rep's team mask; an object id on the server world answers a Vehicle's team
      // mask or a StaticShape's team (an original byte member; the Tribes StaticShape, a
      // GameBase with getTeam(), is deleted and this StaticShape is the original one).  "Neutral" otherwise.  The "does not exist"
      // printf passes no argument for its %i, as in the original.
      case Cmd_getTeam:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getTeam( id );" );
               return "Neutral";
            }
            PlayerRep *rep;
            Int32 n = atoi( argv[1] );
            if( n < 0xc00 )
               rep = pm->findEntryById( n );
            else
            {
               SimObject        *obj = ( serverManager ? serverManager->findObject( n ) : 0 );
               Vehicle *veh = dynamic_cast<Vehicle *>( obj );
               if( veh )
                  return maskToTagString( (UInt8)veh->team, serverManager );
               StaticShape *shape = dynamic_cast<StaticShape *>( obj );
               if( shape != 0 )
                  return maskToTagString( shape->teamMask, serverManager );
               if( !obj )
                  console->printf( "GetTeam: Object %i does not exist" );
               else
                  console->printf( "GetTeam: Object %i of type %x is not a vehicle or staticshape",
#ifdef __clang__
                                   n, (unsigned int)obj->getType() );
#else
                                   n, obj->getType() );
#endif
#line 2075
               return "Neutral";
            }
            if( !rep || !rep->team )
               return "Neutral";
            return maskToTagString( rep->team, manager );
         }

      //------------------------------------------------------------------ 50 getTeamNameFromTeamId
      case Cmd_getTeamNameFromTeamId:
         if( argc != 2 )
         {
            console->printf( "getTeamNameFromTeamId( id );" );
            return "Neutral";
         }
         {
            Int32 n = atoi( argv[1] );
            return maskToTagString( (UInt8)n, manager );
         }

      //------------------------------------------------------------------ 51 getTeamColorFromBits
      case Cmd_getTeamColorFromBits:
         if( argc != 2 )
         {
            console->printf( "getTeamColorFromBits( color );" );
            return "0";
         }
         {
            Int32 n = atoi( argv[1] );
            sprintf( m_text, "%d", bitMaskToIndex( (UInt8)n ) );
            return m_text;
         }

      //------------------------------------------------------------------ 52 getTeamBitsFromColor
      case Cmd_getTeamBitsFromColor:
         if( argc != 2 )
         {
            console->printf( "getTeamBitsFromColor( color );" );
            return "0";
         }
         {
            Int32 n = atoi( argv[1] );
            sprintf( m_text, "%d", (UInt32)teamMaskFromTreeIndex( n ) );
            return m_text;
         }
      //------------------------------------------------------------------ 54 getTeamAvgPing
      case Cmd_getTeamAvgPing:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getTeamAvgPing( id );" );
               return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
            }
            Int32 team = atoi( argv[1] );
            Vector<PlayerRep *> reps( pm->playerReps );
            float total = 0;
            Int32 count = 0;
            for( Int32 i = 0; i < reps.size(); i++ )
               if( reps[i]->team == team )
               {
                  count++;
                  total += reps[i]->ping;
               }
            if( count )
               total = total / count;
            sprintf( m_text, "%.1f", (double) total );
            return m_text;                                                 // ~Vector, then the answer
         }

      //------------------------------------------------------------------ 55 getTeamKills
      case Cmd_getTeamKills:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getTeamKills( id );" );
               return "0";
            }
            Int32 team = atoi( argv[1] );
            Vector<PlayerRep *> reps( pm->playerReps );
            Int32 total = 0;
            for( Int32 i = 0; i < reps.size(); i++ )
               if( reps[i]->team == team )
                  total += reps[i]->kills;
            sprintf( m_text, "%d", total );
            return m_text;                                                 // ~Vector, then the answer
         }

      //------------------------------------------------------------------ 56 getTeamDeaths
      case Cmd_getTeamDeaths:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( argc != 2 || !pm )
            {
               console->printf( "getTeamKills( id );" );                   // original prints getTeamKills' usage
               return "0";
            }
            Int32 team = atoi( argv[1] );
            Vector<PlayerRep *> reps( pm->playerReps );
            Int32 total = 0;
            for( Int32 i = 0; i < reps.size(); i++ )
               if( reps[i]->team == team )
                  total += reps[i]->deaths;
            sprintf( m_text, "%d", total );
            return m_text;                                                 // ~Vector, then the answer
         }

      //------------------------------------------------------------------ 57 getVehicleHUDName
      // A Vehicle by numeric id on the plugin world: resolveTeamDisplayTag(vehicle, -1);
      // otherwise tag 0x1fc77's string.
      case Cmd_getVehicleHUDName:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( (SimObjectId)atoi( argv[1] ) ) );
            if( veh )
               return veh->getDisplayName( -1 );
            return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
         }
         console->printf( "GetVehicleHUDName( vehicleId );" );
         return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );

      //------------------------------------------------------------------ 58 getHUDName
      // Type 0x4200 -> a Vehicle's team display tag; else type 0x1000 -> a original shape's
      // state display name (StaticShape::getDisplayName); else tag 0x1fc77.
      case Cmd_getHUDName:
         if( argc == 2 )
         {
            Int32 objectId = atoi( argv[1] );
            SimObject *obj = manager->findObject( objectId );
            if( obj )
            {
               if( obj->getType() & SSVehicleLikeObjectTypes )
               {
                  Vehicle *veh = dynamic_cast<Vehicle *>( obj );
                  if( veh )
                     return veh->getDisplayName( -1 );
               }
               else if( obj->getType() & SSStaticShapeObjectType )
               {
                  StaticShape *shape = dynamic_cast<StaticShape *>( obj );
                  if( shape )
                     return shape->getDisplayName( -1 );
               }
            }
            return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
         }
         console->printf( "GetHUDName( objectId );" );
         return SimTagDictionary::getString( manager, IDSTR_UNKNOWN );

      //------------------------------------------------------------------ 59 isShutdown
      // "true" for a Vehicle (by name on the server world) whose recharge-enabled byte (in the reactor state
      // block) is clear.
      case Cmd_isShutdown:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( argv[1] ) : 0 ) );
            if( veh && !( (UInt8 *)veh )[0x9d0] )
               return "true";
         }
         else
            console->printf( "isShutdown( vehicle );" );
         return "false";

      //------------------------------------------------------------------ 60 isCloaked
      // A Vehicle by name on the server world: the cloak bit of its status flags.
      case Cmd_isCloaked:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( argv[1] ) : 0 ) );
            if( veh )
               return veh->cloakBitSet() ? "true" : "false";
            console->printf( "isCloaked: cannot locate vehicle %s", argv[1] );
         }
         else
            console->printf( "isCloaked(<Vehicle ID>);" );
         return "false";
      //------------------------------------------------------------------ 61 getDistance
      // Two objects by name on the server world, each asked for its transform (query 0x401), the
      // length of p1 - p2 through avar.
      case Cmd_getDistance:
         if( argc == 3 )
         {
            SimObject *o1 = ( serverManager ? serverManager->findObject( argv[1] ) : 0 );
            SimObject *o2 = ( serverManager ? serverManager->findObject( argv[2] ) : 0 );
            if( o1 && o2 )
            {
               SimObjectTransformQuery q1;
               SimObjectTransformQuery q2;
               if( o1->processQuery( &q1 ) && o2->processQuery( &q2 ) )
               {
                  float distance = m_dist( q1.tmat.p, q2.tmat.p );
                  return avar( "%f", distance );
               }
            }
         }
         else
            console->printf( "getDistance( obj1, obj2 );" );
         return "0";

      //------------------------------------------------------------------ 62 getGroupDistance
      // The closest pair between two objects or sets (SimSet casts), from 1e31
      // (0x72fc6f7c); "0" unless something came under 1e21.  Four shapes, written
      // out separately as in the original: set x set (one reused query, lenf, a member equal to the outer
      // one skipped), set x object, object x set (both with len and a fresh pair of queries per
      // member) and object x object (the length assigned outright).
      case Cmd_getGroupDistance:
         if( argc == 3 )
         {
            SimObject *a = ( serverManager ? serverManager->findObject( argv[1] ) : 0 );
            SimObject *b = ( serverManager ? serverManager->findObject( argv[2] ) : 0 );
            if( !a || !b )
            {
               console->printf( "getDistance( obj1, obj2 );" );
               break;
            }
            float   best = 1.0e31f;
            SimSet *setA = dynamic_cast<SimSet *>( a );
            SimSet *setB = dynamic_cast<SimSet *>( b );
            if( setA && setB )
            {
               SimObjectTransformQuery q;
               for( int i = 0; i < setA->size(); i++ )
               {
                  SimObject *objA = ( *setA )[i];
                  if( !objA->processQuery( &q ) )
                     continue;
                  Point3F posA = q.tmat.p;
                  for( int j = 0; j < setB->size(); j++ )
                  {
                     if( ( *setB )[j] == objA )
                        continue;
                     if( !( *setB )[j]->processQuery( &q ) )
                        continue;
                     else
                     {
                        float len = m_distf( posA, q.tmat.p );
                        if( len < best )
                           best = len;
                     }
                  }
               }
            }
            else if( setA )
            {
               for( int i = 0; i < setA->size(); i++ )
               {
                  SimObject *objA = ( *setA )[i];
                  SimObjectTransformQuery qa;
                  SimObjectTransformQuery qb;
                  if( objA == b || !objA->processQuery( &qa ) || !b->processQuery( &qb ) )
                     continue;
                  float len = m_dist( qa.tmat.p, qb.tmat.p );
                  if( len < best )
                     best = len;
               }
            }
            else if( setB )
            {
               for( int j = 0; j < setB->size(); j++ )
               {
                  SimObject *objB = ( *setB )[j];
                  SimObjectTransformQuery qa;
                  SimObjectTransformQuery qb;
                  if( a == objB || !a->processQuery( &qa ) || !objB->processQuery( &qb ) )
                     continue;
                  float len = m_dist( qa.tmat.p, qb.tmat.p );
                  if( len < best )
                     best = len;
               }
            }
            else
            {
               SimObjectTransformQuery qa;
               SimObjectTransformQuery qb;
               if( a != b && a->processQuery( &qa ) && b->processQuery( &qb ) )
               {
                  best = m_dist( qa.tmat.p, qb.tmat.p );
               }
            }
            if( best < 1.0e21f )
               return avar( "%f", (double)best );
         }
         return "0";
      //------------------------------------------------------------------ 53 setTeam
      // Server only.  setTeam( id/name, team ): the team string to a mask (tagStringToMask), the
      // object by numeric id when the argument is positive, else by name.  A Vehicle: its client's
      // rep takes the mask (this tree's rep holds a team INDEX: bitMaskToIndex) and the
      // change is broadcast (broadcastPlayerInfoToAll), the vehicle's team mask takes it, mask
      // bit 2 and buildDisplayName (on SSHercObject here, the tree's only Vehicle
      // class).  A StaticShape: its setTeam virtual (the Tribes GameBase::setTeam here,
      // which takes an index).  An ESNavMarker: setColorIndex(teamMaskToColorIndex) and "False".
      case Cmd_setTeam:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            console->printf( "focus server first" );
            break;
         }
         if( argc != 3 )
         {
            console->printf( "setTeam( id/name, team );" );
            return "False";
         }
         {
            Int32      mask = tagStringToMask( argv[2], manager );
            Int32      n    = 0;
            n = atoi( argv[1] );
            SimObject *obj = NULL;
            if( n > 0 )
               obj = manager->findObject( n );
            else
               obj = manager->findObject( argv[1] );
            Vehicle *veh = dynamic_cast<Vehicle *>( obj );
            if( veh )
            {
               PlayerManager *pm = PlayerManager::get( manager );
               PlayerRep *rep = pm->findEntryByVehicle( veh );
               if( rep )
               {
                  rep->team = mask;
                  pm->broadcastPlayerInfoToAll( rep );
               }
               UInt8 team = mask;
               veh->team = team;
               veh->setMaskBits( Vehicle::NetMaskCommon );
               static_cast<Herc *>( veh )->buildDisplayName();
               break;
            }
            else
            {
               StaticShape *shape = dynamic_cast<StaticShape *>( obj );
               if( shape )
               {
                  shape->setTeamMask( mask );
                  break;
               }
               ESNavMarker *marker = dynamic_cast<ESNavMarker *>( obj );
               if( marker )
                  marker->setColorIndex( teamColourCodeFromMask( mask ) );
            }
            return "False";
         }
      //------------------------------------------------------------------ 65/66/68 heal/damage/reloadObject
      // The target by name on the plugin's own world; the value parsed and the trigger event (type
      // 0x420; action 3 Heal, damageObject the same with the value negated, action 4 Reload) built
      // on the stack before the null test, then processEvent
      // (a virtual).  Usage to the global Console.
      case Cmd_healObject:
         if( argc != 3 )
         {
            Console->printf( "healObject( targetId, fValue );" );
            return "False";
         }
         {
            SimObject      *target = manager->findObject( argv[1] );
            SimTriggerEvent ev( SimTriggerEvent::Heal, atof( argv[2] ) );
            if( target )
               target->processEvent( &ev );
         }
         break;

      case Cmd_damageObject:
         if( argc != 3 )
         {
            Console->printf( "damageObject( targetId, fValue );" );
            return "False";
         }
         {
            SimObject      *target = manager->findObject( argv[1] );
            SimTriggerEvent ev( SimTriggerEvent::Heal, -atof( argv[2] ) );
            if( target )
               target->processEvent( &ev );
         }
         break;

      //------------------------------------------------------------------ 67 damageArea
      // The blast centre is the object's position (a SimMovement's transform, else a
      // SimCollideable's transform.p) plus the offset, the event a
      // stack SimDamageEvent (type 0x433, Concussion, origin -1), then applyBlastInRadius
      // (this tree's ssDpApplyBlastInRadius) with mask loaded (gProjectileBlastMask), impulse 1000,
      // exclude -1, on the plugin's world.
      case Cmd_damageArea:
         if( argc != 7 )
         {
            Console->printf( "damageArea( objectId, posx, posy, posz, radius, damage );" );
            return "False";
         }
         {
            Point3F    centre( 0.0f, 0.0f, 0.0f );
            SimObject *obj = NULL;
            obj = manager->findObject( argv[1] );
            if( obj )
            {
               SimMovement *mover = dynamic_cast<SimMovement *>( obj );
               if( mover )
                  centre = mover->transform.p;
               else
               {
                  SimCollideable *coll = dynamic_cast<SimCollideable *>( obj );
                  if( coll )
                     centre = coll->getTransform().p;
                  else
                  {
                     console->printf( "damageArea:  illegal object" );
                     break;
                  }
               }
            }
            SimDamageEvent ev;
            ev.origin      = -1;
            ev.damageType  = SimDamageEvent::Concussion;
            ev.damageValue = atof( argv[6] );
            centre.x += atof( argv[2] );
            centre.y += atof( argv[3] );
            centre.z += atof( argv[4] );
            float   radius = atof( argv[5] );
            applyBlastInRadius( &centre, Point3F( 0.0f, 0.0f, 0.0f ), gProjectileBlastMask, radius, 1000.0f,
                                &ev, -1, manager );
         }
         break;

      case Cmd_reloadObject:
         if( argc != 3 )
         {
            Console->printf( "reloadObject( targetId, fValue );" );
            return "False";
         }
         {
            SimObject      *target = manager->findObject( argv[1] );
            SimTriggerEvent ev( SimTriggerEvent::Reload, atof( argv[2] ) );
            if( target )
               target->processEvent( &ev );
         }
         break;
      //------------------------------------------------------------------ 63 randomInt
      // min .. max inclusive from the plugin's Random: getInt(min, max(min, max + 1)) --
      // the low bound is min as given, not the smaller of the two.
      case Cmd_randomInt:
         if( argc != 3 )
         {
            Console->printf( "randomInt( min, max );" );
            return "0";
         }
         {
            int r;
            int lo = atoi( argv[1] );
            int top = max( atoi( argv[2] ) + 1, lo );
            r = m_random.getInt( lo, top );
            sprintf( m_text, "%d", r );
            return m_text;
         }

      //------------------------------------------------------------------ 64 randomFloat
      case Cmd_randomfloat:
         if( argc != 3 )
         {
            Console->printf( "randomFloat( limit );" );
            return "0.0";
         }
         {
            float r;
            float lo   = atof( argv[1] );
            float top  = max( (float) atof( argv[2] ), lo + 0.001f );
            r = m_random.getFloat( lo, top );
            sprintf( m_text, "%f", (double)r );
            return m_text;
         }
      //------------------------------------------------------------------ 69 playSound
      // Read (R3: the rep vector exists, so every exit is reachable).
      //   argc >= 4, else usage (on the callback's console); the == 5 and == 7 tests
      //   after that test can never pass and are kept, as in the original.
      //   new Sfx::SoundEvent (0x134 B, type 0x40f): msg = Play,
      //   name = argv[2] (strcpy), profileId = atoi(argv[3]), flags |= 1, |= 8.
      //   argc 5: findObject(argv[4]) and its 0x401 transform query:
      //   msg = PlayAt (2), pt = tmat.p.  argc 7: msg = PlayAt, pt = atof(argv[4..6]).
      //   argv[1] == "0": the PlayerManager (0x273 -> PlayerManagerId); an empty rep
      //   vector posts the original to { 0, 0x15, 0 } (the local sound manager);
      //   otherwise one copy per rep (the implicit copy ctor) to
      //   { 0, 0x15, rep id } and the original deleted (flag 3).  Else findEntryById(
      //   atoi(argv[1])) and the original posted to { 0, 0x15, rep id }; on a miss it is neither
      //   posted nor deleted (it jumps to the common exit), as in the original.
      case Cmd_playSound:
         if( argc < 4 && argc != 5 && argc != 7 )
         {
            console->printf( "playSound( id, soundName, soundProfile, {,object or (x,y,z position) } );" );
            break;
         }
         {
            Sfx::SoundEvent *ev = new Sfx::SoundEvent;
            ev->msg = Sfx::SoundEvent::Play;
            strcpy( ev->name, argv[2] );
            ev->profileId = atoi( argv[3] );
            ev->flags.set( SimEvent::Guaranteed );
            ev->flags.set( SimEvent::Ordered );
            if( argc == 5 )
            {
               SimObject *obj = manager->findObject( argv[4] );
               SimObjectTransformQuery q;                         // = 0x401
               if( obj && obj->processQuery( &q ) )
               {
                  ev->msg = Sfx::SoundEvent::PlayAt;
                  ev->pt  = q.tmat.p;
               }
            }
            else if( argc == 7 )
            {
               ev->msg  = Sfx::SoundEvent::PlayAt;
               ev->pt.x = atof( argv[4] );
               ev->pt.y = atof( argv[5] );
               ev->pt.z = atof( argv[6] );
            }

            if( !strcmp( argv[1], "0" ) )
            {
               PlayerManager *pm = PlayerManager::get( manager );
               if( pm->playerReps.end() != pm->playerReps.begin() )
               {
                  for( PlayerRep **it = pm->playerReps.begin(); it != pm->playerReps.end(); it++ )
                  {
                     Sfx::SoundEvent *copy = new Sfx::SoundEvent;
                     *copy = *ev;
                     copy->address.set( SimSoundFXObjectId, (*it)->id );
                     manager->postCurrentEvent( copy );
                  }
                  delete ev;
               }
               else
               {
                  ev->address.set( SimSoundFXObjectId, 0 );
                  manager->postCurrentEvent( ev );
               }
            }
            else
            {
               Int32 id = atoi( argv[1] );
               PlayerManager *pm = PlayerManager::get( manager );
               PlayerRep *rep = pm->findEntryById( id );
               if( rep )                                          // on a miss the event is leaked
               {
                  ev->address.set( SimSoundFXObjectId, rep->id );
                  manager->postCurrentEvent( ev );
               }
            }
         }
         break;
      //------------------------------------------------------------------ 81..85 playerManager::*
      // The plugin world's PlayerManager and its rep vector (R3: the
      // same vector here, in add order).  Original rep: the id, the name and the
      // vehicle (PlayerRep::vehicle).  getPlayerCount reads the manager with
      // no null test, as in the original.  Read.
      case Cmd_PM_getPlayerCount:
         {
            sprintf( m_text, "%d", PlayerManager::get( manager )->getNumPlayers() );
            return m_text;
         }

      case Cmd_PM_getPlayer:
         if( argc != 2 )
         {
            Console->printf( "playerManager::getPlayer(index)" );
            break;
         }
         {
            Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();
            Int32 n = atoi( argv[1] );
            if( n < 0 || reps.size() <= n )
               break;
            strcpy( m_text, reps[n]->name );
            return m_text;
         }

      case Cmd_PM_getPlayerNum:
         if( argc != 2 )
         {
            Console->printf( "playerManager::getPlayerNum(index)" );
            break;
         }
         {
            Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();
            Int32 n = atoi( argv[1] );
            if( n >= 0 && reps.size() > n )
            {
               sprintf( m_text, "%d", reps[n]->id );
               return m_text;
            }
            sprintf( m_text, "0" );
            return m_text;
         }

      case Cmd_PM_playerNumToVehicleId:
         if( argc != 2 )
         {
            Console->printf( "playerManager::playerNumToVehicleId(playerNum)" );
            sprintf( m_text, "0" );
            return m_text;
         }
         {
            PlayerRep *rep = PlayerManager::get( manager )->findEntryById( atoi( argv[1] ) );
            if( rep && rep->vehicle )
               sprintf( m_text, "%d", rep->vehicle->getId() );
            else
               m_text[0] = 0;
            return m_text;
         }

      // The vehicle's owner client id; 0x800 (no client) answers "0".
      case Cmd_PM_vehicleIdToPlayerNum:
         if( argc != 2 )
         {
            Console->printf( "playerManager::vehicleIdToPlayerNum(vehicleId)" );
            sprintf( m_text, "0" );
            return m_text;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( (SimObjectId)atoi( argv[1] ) ) );
            if( !veh )
            {
               Console->printf( "vehicle id %d not found", atoi( argv[1] ) );
               sprintf( m_text, "0" );
               return m_text;
            }
            Int32 owner = veh->ownerClientId;
            if( owner == 0x800 )
               sprintf( m_text, "0" );
            else
               sprintf( m_text, "%d", owner );
            return m_text;
         }

      //------------------------------------------------------------------ 86 getConnection
      // Read.  argc 2 AND the plugin's manager is world 1 (the server), else
      // the usage on the global console. The PlayerManager (0x273 -> PlayerManagerId),
      // findEntryById( atoi(argv[1]) ): its connection string strcpy'd into the reply buffer,
      // or "" on a miss.
      case Cmd_getConnection:
         if( argc != 2 || SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "getConnection(playerNum) only on server" );
            break;
         }
         {
            PlayerRep *rep = PlayerManager::get( manager )->findEntryById( atoi( argv[1] ) );
            if( rep )
               strcpy( m_text, rep->connection );
            else
               m_text[0] = 0;
            return m_text;
         }
      //------------------------------------------------------------------ 169 convertSpaces
      // Into the file-static buffer, spaces to underscores, no bound (as in the original).
      case Cmd_convertSpaces:
         if( argc != 2 )
            return "";
         {
            const char *src = argv[1];
            char       *dst = sConvertSpacesBuffer;
            while( *src && dst < sConvertSpacesBuffer + sizeof( sConvertSpacesBuffer ) - 1 )
            {
               if( *src == ' ' )
               {
                  *dst = '_';
                  dst++;
                  src++;
               }
               else
               {
                  *dst = *src;
                  src++;
                  dst++;
               }
            }
            *dst = 0;
            return sConvertSpacesBuffer;
         }

      //------------------------------------------------------------------ 87 fileWrite
      // fileWrite(filename, o[verwrite]|append, strings...): each string written as is, then "\r\n".
      case Cmd_fileWrite:
         if( argc < 4 )
         {
            Console->printf( "fileWrite(filename, append/overwrite, string0, ... , stringn)" );
            return "False";
         }
         {
            FileRWStream fs( true );
            fs.open( argv[1], false );
            if( fs.getStatus() != STRM_OK )
            {
               Console->printf( "fileWrite: error opening \"%s\"", argv[1] );
               return "False";
            }
            if( argv[2][0] == 'o' || argv[2][0] == 'O' )
               fs.setPosition( 0 );
            else
               fs.setPosition( fs.getSize() );
            for( int i = 3; i < argc; i++ )
               fs.write( strlen( argv[i] ), argv[i] );
            fs.write( 2, "\r\n" );
            if( fs.getStatus() != STRM_OK )
            {
               Console->printf( "fileWrite: error writing to \"%s\"", argv[1] );
               return "False";
            }
         }
         break;

      //------------------------------------------------------------------ 88 getDate
      // With no argument _strdate; with any, ctime() less its newline.  Into the plugin's reply buffer.
      case Cmd_getDate:
         if( argc == 1 )
            _strdate( m_text );
         else
         {
            time_t t;
            time( &t );
            strcpy( m_text, ctime( &t ) );
            m_text[ strlen( m_text ) - 1 ] = 0;
         }
         return m_text;

      //------------------------------------------------------------------ 89 getTime
      case Cmd_getTime:
         _strtime( m_text );
         return m_text;

      //------------------------------------------------------------------ 90 getCurrentTime
      // The plugin world's clock truncated to an integer.
      case Cmd_getCurrentTime:
         sprintf( m_text, "%d", (int)manager->getCurrentTime() );
         return m_text;
      //------------------------------------------------------------------ 94 getFancyDeathMessage
      // A suicide (the two names equal, strcmp inlined) picks deathMessage::generic<n>; otherwise
      // one of active + passive, the pick being GetTickCount() modulo the count (unsigned).  The
      // chosen console variable is the sprintf format; an empty one, or no generic messages,
      // answer NULL.  Passive formats take (destroyed, destroyer), active (destroyer, destroyed).
      case Cmd_getFancyDeathMessage:
         if( argc != 3 )
         {
            Console->printf( "getFancyDeathMessage(destroyedName, destroyerName)" );
            break;
         }
         {
            const char *destroyed = argv[1];
            const char *destroyer = argv[2];
            if( !strcmp( destroyed, destroyer ) )
            {
               Int32 count = atoi( Console->getVariable( "deathMessage::genericCount" ) );
               if( count > 0 )
               {
                  UInt32 pick = (UInt32)GetTickCount() % (UInt32)count;
                  sprintf( m_text, "deathMessage::generic%d", pick );
                  const char *fmt = Console->getVariable( m_text );
                  if( *fmt )
                  {
                     _snprintf( m_text, sizeof( m_text ) - 1, fmt, destroyed ); m_text[ sizeof( m_text ) - 1 ] = 0;   // stable build: bounded
                     return m_text;
                  }
               }
               return 0;
            }
            Int32  active  = atoi( Console->getVariable( "deathMessage::activeCount" ) );
            Int32  passive = atoi( Console->getVariable( "deathMessage::passiveCount" ) );
            Int32  total   = active + passive; if( total == 0 ) return 0;   // stable build: no messages, no division by 0
            UInt32 pick    = (UInt32)GetTickCount() % (UInt32)total;
            if( (Int32)pick >= active )
            {
               pick -= active;
               sprintf( m_text, "deathMessage::passive%d", pick );
               const char *fmt = Console->getVariable( m_text );
               if( *fmt )
               {
                  _snprintf( m_text, sizeof( m_text ) - 1, fmt, destroyed, destroyer ); m_text[ sizeof( m_text ) - 1 ] = 0;
                  return m_text;
               }
            }
            else
            {
               sprintf( m_text, "deathMessage::active%d", pick );
               const char *fmt = Console->getVariable( m_text );
               if( *fmt )
               {
                  _snprintf( m_text, sizeof( m_text ) - 1, fmt, destroyer, destroyed ); m_text[ sizeof( m_text ) - 1 ] = 0;
                  return m_text;
               }
            }
            return 0;
         }

      //------------------------------------------------------------------ 95 showVersion
      case Cmd_showVersion:
         {
            char version[ 12 ];
            formatVersionString( version );
            Console->printf( "Version %s", version );
         }
         break;

      //------------------------------------------------------------------ 96 strlen
      case Cmd_strlen:
         {
            int len;
            if( argc < 2 )
               len = 0;
            else
               len = strlen( argv[1] );
            sprintf( m_text, "%d", len );
            return m_text;
         }

      //------------------------------------------------------------------ 97 strAlign
      // strAlign(width, l[eft]|right, string): the string without its spaces (stripSpaces)
      // into a new[]'d buffer of max(width, strlen) + 1; longer than width -> cut to
      // width, else padded by a "%-<w>s" / "%<w>s" format built first.
      case Cmd_strAlign:
         if( argc != 4 )
         {
            Console->printf( "strAlign(width, left/right, string)" );
            break;
         }
         {
            Int32 width = min( (Int32) sizeof( m_text ) - 1, max( (Int32) 0, (Int32) atoi( argv[1] ) ) );   // stable build: held to m_text
            char *buf   = new char[ ( ( (Int32)strlen( argv[3] ) < width ) ? width : (Int32)strlen( argv[3] ) ) + 1 ];
            stripSpaces( buf, argv[3] );
            if( (Int32)strlen( buf ) > width )
            {
               strncpy( m_text, buf, width );
               m_text[ width ] = 0;
            }
            else
            {
               char fmt[32];
               if( argv[2][0] == 'l' || argv[2][0] == 'L' )
                  sprintf( fmt, "%%-%ds", width );
               else
                  sprintf( fmt, "%%%ds", width );
               sprintf( m_text, fmt, buf );
            }
            delete [] buf;
            return m_text;
         }

      //------------------------------------------------------------------ 92 listHostilities
      case Cmd_listHostilities:
         buildMaskCombinationTable( manager );
         break;

      //------------------------------------------------------------------ 98 TRMissionObjStatus
      case Cmd_TRMissionObjStatus:
         if( argc == 1 )
            return Console->getVariable( "$Client::TrainingMissionStatus" );
         Console->printf( "TRMissionObjStatus() returns \"ALL_COMPLETED\", \"ONE_OR_MORE_FAILED\", \"IN_PROGRESS\"" );
         break;

      //------------------------------------------------------------------ 99 missionObjStatus
      // The single-player mission's primary objectives folded to one word.  No live
      // lead pilot (the roster's first slot, active flag) reads as failed; an empty list is
      // "NO_PRIMARY_OBJS"; any objective at "Failed" is "ONE_OR_MORE_FAILED"; otherwise all of them
      // "Ignore" or "Completed" is "ALL_COMPLETED" and the rest "IN_PROGRESS".
      case Cmd_missionObjStatus:
         if( argc != 1 )
         {
            Console->printf( "missionObjStatus() returns \"ALL_COMPLETED\", \"ONE_OR_MORE_FAILED\", \"IN_PROGRESS\", \"NO_PRIMARY_OBJS\"" );
            break;
         }
         if( !gCampaignRoster.pilots[ SS_CAMPAIGN_PLAYER_SLOT ] || !gCampaignRoster.pilots[ SS_CAMPAIGN_PLAYER_SLOT ]->active )
            return "ONE_OR_MORE_FAILED";
         if( !gSsPrimaryObjectives.size() )
         {
            Console->printf( "No mission objectives loaded" );
            return "NO_PRIMARY_OBJS";
         }
         {
            bool allCompleted = true;
            for( Int32 i = 0; i < gSsPrimaryObjectives.size(); i++ )
            {
               if( SimTagDictionary::getString( IDSTR_OBJ_FAILED ) == gSsPrimaryObjectives[ i ]->status )
                  return "ONE_OR_MORE_FAILED";
               if( SimTagDictionary::getString( IDSTR_OBJ_IGNORE ) != gSsPrimaryObjectives[ i ]->status
                   && SimTagDictionary::getString( IDSTR_OBJ_COMPLETED ) != gSsPrimaryObjectives[ i ]->status )
                  allCompleted = false;
            }
            if( allCompleted )
               return "ALL_COMPLETED";
            return "IN_PROGRESS";
         }
      //------------------------------------------------------------------ 91 setHostile
      // Server only.  The first team's hostility row is cleared and set against each named team
      // (tagStringToMask; clearTeamMaskRelations = clearTeamHostility,
      // setTeamMaskRelation = setTeamHostility); then a SimMessageEvent (0x401,
      // message 10) is posted to the plugin world's PlayerManager.
      case Cmd_setHostile:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setHostile: only in server" );
            break;
         }
         if( argc < 2 )
         {
            Console->printf( "setTeamHostility colorInQuestion hostileColor1 ... hostileColorN" );
            break;
         }
         {
            UInt8 team = tagStringToMask( argv[1], manager );
            if( !team )
            {
               Console->printf( "setHostilities: unknown team \"%s\"", argv[1] );
               break;
            }
            clearTeamHostility( team );
            for( int i = 2; i < argc; i++ )
            {
               UInt8 other = tagStringToMask( argv[i], manager );
               if( !other )
                  Console->printf( "setTeamHostility: unknown team \"%s\"", argv[i] );
               else
                  setTeamHostility( team, other, true );
            }
            SimMessageEvent::post( PlayerManager::get( manager ), 0xa );
         }
         break;

      //------------------------------------------------------------------ 101 setHudTimer
      // Read.  argc 5 or 6, else usage (on the global console).
      // The original PlayerManager (0x273); argc 6 takes the id atoi(argv[5]) once, argc 5
      // each rep's id from the rep vector.  The loop is bounded by
      // the vector's count in BOTH cases, so even the one-player form posts nothing with no reps.  Per
      // post: new HudTimerEvent (inc/ssHudTimerEvent.h, inline ctor), time = atof(argv[1]); direction =
      // -1 for argv[2][0] 'D' 'd' '-', else 1; text = argv[3]; timerMask = 0, then |= 1/2/4 per '1' '2'
      // '3' of argv[4] and = 7 per 'A' 'a'; address { 0, 0x275, id }; manager->postCurrentEvent.
      case Cmd_setHudTimer:
         if( argc != 5 && argc != 6 )
         {
            Console->printf( "setHudTimer: elapse direction header timerSet [playerId]" );
            break;
         }
         {
            Vector<PlayerRep *> &reps = PlayerManager::get( manager )->getPlayerList();
            const bool onePlayer = ( argc == 6 );
            Int32 playerId;
            if( onePlayer )
               playerId = atoi( argv[ 5 ] );
            for( Int32 n = 0; n < reps.size(); n++ )
            {
               if( !onePlayer )
                  playerId = reps[ n ]->id;
               HudTimerEvent *timerEvent = new HudTimerEvent;
               timerEvent->time = (float) atof( argv[ 1 ] );
               switch( argv[ 2 ][ 0 ] )
               {
                  case 'U': case 'u': case '+': case '1':
                     timerEvent->direction = 1;
                     break;
                  case 'D': case 'd': case '-':
                     timerEvent->direction = -1;
                     break;
                  default:
                     timerEvent->direction = 1;
                     break;
               }
               strncpy( timerEvent->text, argv[ 3 ], sizeof( timerEvent->text ) - 1 ); timerEvent->text[ sizeof( timerEvent->text ) - 1 ] = 0;   // stable build: bounded
               const Int32 timerSetLength = strlen( argv[ 4 ] );
               timerEvent->timerMask = 0;
               for( Int32 i = 0; i < timerSetLength; i++ )
               {
                  switch( argv[ 4 ][ i ] )
                  {
                     case '1': timerEvent->timerMask |= 1; break;
                     case '2': timerEvent->timerMask |= 2; break;
                     case '3': timerEvent->timerMask |= 4; break;
                     case 'A': case 'a': timerEvent->timerMask = 7; break;
                  }
               }
               timerEvent->address.set( SS_HUD_TIMER_EVENT_ADDRESSEE, playerId );   // SimAddress::set inline
               manager->postCurrentEvent( timerEvent );
               if( onePlayer )
                  break;
            }
         }
         break;

      //------------------------------------------------------------------ 102 playAnimSequence
      // playAnimSequence( shape-id, seq-num [, forward] ) on the plugin's world.  The object's type word picks the
      // half: a StaticShape (0x1000) plays the sequence, a vehicle (0x200) replicates it; "-", "0", "F" and "f" in
      // front of the optional third argument play it backwards.
      case Cmd_playAnimSequence:
         if( argc != 3 && argc != 4 )
         {
            Console->printf( "playAnimSequence: shape-id seq-num [forward(t/f)]" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[ 1 ] );
            if( !obj )
            {
               Console->printf( "playAnimSequence: can't find object \"%s\"", argv[ 1 ] );
               break;
            }
            Int32 sequence = atoi( argv[ 2 ] );
            bool  forward  = true;
            if( argc > 3 )
               switch( argv[ 3 ][ 0 ] )
               {
                  case '-':
                  case '0':
                  case 'F':
                  case 'f':
                     forward = false;
               }
            if( ( obj->getType() & SS_STATIC_SHAPE_OBJECT_TYPE ) )
            {
               static_cast<StaticShape *>( obj )->playAnimSequence( sequence, forward );
               break;
            }
            if( ( obj->getType() & SimVehicleObjectType ) )
            {
               static_cast<Vehicle *>( obj )->playSequenceAndReplicate( sequence, forward );
               break;
            }
            Console->printf( "playAnimSequence: \"%s\" is neither a StaticShape nor Vehicle", argv[ 1 ] );
         }
         break;

      //------------------------------------------------------------------ 103 stopAnimSequence
      // stopAnimSequence( shape-id, seq-num ): a StaticShape stops the sequence, a vehicle drops it and marks its ghosts dirty.
      case Cmd_stopAnimSequence:
         if( argc != 3 )
         {
            Console->printf( "stopAnimSequence: shape-id seq-num" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[ 1 ] );
            if( !obj )
            {
               Console->printf( "stopAnimSequence: can't find object \"%s\"", argv[ 1 ] );
               break;
            }
            Int32 sequence = atoi( argv[ 2 ] );
            if( ( obj->getType() & SS_STATIC_SHAPE_OBJECT_TYPE ) )
            {
               static_cast<StaticShape *>( obj )->stopAnimSequence( sequence );
               break;
            }
            if( ( obj->getType() & SimVehicleObjectType ) )
            {
               static_cast<Vehicle *>( obj )->markGhostsDirty( sequence );
               break;
            }
            Console->printf( "stopAnimSequence: \"%s\" is neither a StaticShape nor Vehicle", argv[ 1 ] );
         }
         break;

      //------------------------------------------------------------------ 104 setAnimSequence
      // setAnimSequence( shape-id, seq-num, pos ): a StaticShape only; the thread jumps to position pos.
      case Cmd_setAnimSequence:
         if( argc != 4 )
         {
            Console->printf( "setAnimSequence: shape-id seq-num pos" );
            break;
         }
         {
            StaticShape *shape = dynamic_cast<StaticShape *>( manager->findObject( argv[ 1 ] ) );
            if( !shape )
            {
               Console->printf( "setAnimSequence:  not a static shape id" );
               break;
            }
            Int32 sequence = atoi( argv[ 2 ] );
            float position = atof( argv[ 3 ] );
            shape->setAnimSequence( sequence, position );
         }
         break;

      //------------------------------------------------------------------ 105 isGroupDestroyed
      // "True" unless one of the named objects (server world) -- or, for a SimSet,
      // one of its members, walked recursively with SimSetIterator -- is a live
      // vehicle (type 0x200) or a static object (type 0x1000) whose destroyed bit is
      // clear.  A name that resolves to nothing is "False".
      case Cmd_isGroupDestroyed:
         if( argc < 2 )
         {
            Console->printf( "isGroupDestroyed: groupId [, objectId, groupId,...] " );
            break;
         }
         {
         for( int i = 1; i < argc; i++ )
         {
            SimObject *obj = ( serverManager ? serverManager->findObject( argv[i] ) : 0 );
            if( obj )
            {
               SimSet *set = dynamic_cast<SimSet *>( obj );
               if( set )
               {
                  for( SimSetIterator it( set ); *it; ++it )
                  {
                     if( ( ( *it )->getType() & SimVehicleObjectType ) )
                        return "False";
                     if( ( ( *it )->getType() & SSStaticShapeObjectType ) )
                     {
                        SimObject *member = *it;
                        if( staticObjectNotDestroyed( member ) )
                           return "False";
                     }
                  }
               }
               else
               {
                  if( ( obj->getType() & SimVehicleObjectType ) )
                     return "False";
                  if( ( obj->getType() & SSStaticShapeObjectType ) )
                  {
                     SimObject *shape = obj;
                     if( staticObjectNotDestroyed( shape ) )
                        return "False";
                  }
               }
            }
            else
            {
               Console->printf( "isGroupDestroyed: object not found: %s", argv[i] );
               return "False";
            }
         }
         }
         return "True";

      //------------------------------------------------------------------ 106 objectsWithinRadius
      // objectsWithinRadius( id..., x, y, radius ): how many of the ids (atof then _ftol) are
      // SimMovements ( = SimMovement here) whose 2-D distance from
      // (x, y) is under radius (squared, m_asm_dot2), on the plugin's world.
      case Cmd_objectsWithinRadius:
         if( argc < 5 )
         {
            Console->printf( "objectsWithinRadius: (object-id) x y radius" );
            break;
         }
         {
            float x  = atof( argv[argc - 3] );
            float y  = atof( argv[argc - 2] );
            float r2 = atof( argv[argc - 1] );
            r2 = r2 * r2;
            int count = 0;
            for( int i = 1; i < argc - 3; i++ )
            {
               Int32          id    = (Int32)atof( argv[i] );
               SimMovement *mover = dynamic_cast<SimMovement *>( manager->findObject( id ) );
               if( !mover )
               {
                  Console->printf( "objectsWithinRadius: can't find pos of object %i", id );
                  continue;
               }
               Point2F d;
               Point3F *pos = &mover->transform.p;
               d.x = pos->x;
               d.y = pos->y;
               d.x -= x;
               d.y -= y;
               if( m_dot( d, d ) < r2 )
                  count++;
            }
            itoa( count, m_text, 10 );
            return m_text;
         }
      //------------------------------------------------------------------ 78 PlayerDropNavMarker
      // playerDropNavMarker(x,y): the client world's PlayerPacketStreamClient (0x27c, cast
      // with no null test) hands over its control object; with one, the drop is requested on it
      // (requestNavMarkerDrop) and the answer is "true".  Every other path answers "false".
      case Cmd_PlayerDropNavMarker:
         if( argc == 3 )
         {
            if( clientManager )
            {
               PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>( clientManager->findObject( PlayerPSCId ) );
               Vehicle *controlObject = psc ? psc->ssGetControlObject() : 0;   // stable build: no game, no stream
               if( controlObject )
               {
                  controlObject->requestNavMarkerDrop( Point2F( atof( argv[ 1 ] ), atof( argv[ 2 ] ) ) );
                  return "true";
               }
            }
         }
         else
            Console->printf( "playerDropNavMarker(x,y)" );
         return "false";

      //------------------------------------------------------------------ 77 setNavMarker
      // setNavMarker(markerId, active [, client]): the ESNavMarker by name on the
      // plugin's world, setDisplayable for '1'/'t'/'T'; with a fourth argument the
      // marker event (postNavMarkerEvent, flag = the displayable byte) goes to every rep for "-",
      // else to the one rep the id names (client id below 0xc00, else a vehicle's client).  The
      // original rep's id cell is &rep->id here; R3: the rep vector itself, in its order.
      case Cmd_setNavMarker:
         if( argc != 3 && argc != 4 )
         {
            Console->printf( "setNavMarker(markerId,active)" );
            break;
         }
         {
            ESNavMarker *marker = dynamic_cast<ESNavMarker *>( manager->findObject( argv[1] ) );
            if( !marker )
            {
               Console->printf( "setNavMarker: not a nav marker" );
               break;
            }
            char c = argv[2][0];
            marker->setDisplayable( c == '1' || c == 't' || c == 'T' );
            if( argc != 4 )
               break;
            PlayerManager *pm = PlayerManager::get( manager );
            if( argv[3][0] == '-' && pm->playerReps.end() != pm->playerReps.begin() )
            {
               for( PlayerRep **it = pm->playerReps.begin(); it != pm->playerReps.end(); it++ )
                  esPostNavMarkerOrderEvent( manager, marker, (const Int32 *)&(*it)->id, marker->displayable );
               break;
            }
            PlayerRep *rep = 0;
            Int32 n = atoi( argv[3] );
            if( pm && n < 0xc00 )
               rep = pm->findEntryById( n );
            else
            {
               Vehicle *veh = dynamic_cast<Vehicle *>( manager->findObject( n ) );
               if( veh )
                  rep = pm->findEntryByVehicle( veh );
            }
            if( rep )
               esPostNavMarkerOrderEvent( manager, marker, (const Int32 *)&rep->id, marker->displayable );
         }
         break;
      //------------------------------------------------------------------ 118 setHudMapViewOffset
      // On the server world's PlayerManager: saveMapViewAndFlush(pm, x - 4096, y + 4096)
      // which stores the origin and sends HudMapViewOffsetEvent (0x46e) to
      // every rep.
      case Cmd_setHudMapViewOffset:
         if( argc != 3 )
         {
            console->printf( "setHudMapViewOffset(originX, originY);" );
            break;
         }
         if( !serverManager )
         {
            console->printf( "setHudMapViewOffset requires a server" );
            break;
         }
         {
            PlayerManager *pm = PlayerManager::get( serverManager );
            pm->saveMapViewAndFlush( Point2F( atof( argv[1] ) - 4096.0f, atof( argv[2] ) + 4096.0f ) );   // call (ssMapViewSave.cpp): the origin pair is built on the stack by value
         }
         break;

      //------------------------------------------------------------------ 119 setGameInfo
      // storeManagerString(pm, mesg) on the server world's PlayerManager.
      case Cmd_setGameInfo:
         if( argc != 2 )
         {
            console->printf( "setGameInfo(mesg);" );
            break;
         }
         if( !serverManager )
         {
            console->printf( "setGameInfo requires a server" );
            break;
         }
         {
            // the server world's PlayerManager, cast and used with no null
            // test (as in the original), then storeManagerString( pm, argv[1] ) -- R4, PlayerManager.cpp.
            PlayerManager *pm = PlayerManager::get( serverManager );
            pm->storeManagerString( argv[1] );
         }
         break;

      //------------------------------------------------------------------ 123 joinServer
      // Usage to the console argument; everything else through the global Console.
      case Cmd_joinServer:
         if( argc < 2 || argc > 4 )
         {
            console->printf( "joinServer(<connectstring>, <opt, password>, <opt, error gui>);" );
            break;
         }
         {
            Console->setBoolVariable( "Gui::ServerCreated", false );
            char buffer[256];
            sprintf( buffer, "GuiLoadContentCtrl(\"simCanvas\",\"%s\");",
                     ( argc == 4 ) ? argv[3] : "MainMenu.gui" );
            Console->setVariable( "Gui::OnErrScreen", buffer );
            Console->setIntVariable( "Gui::OnExitWaitRoom", IDGUI_MAIN_MENU );
            Console->setIntVariable( "Gui::WaitRoomCancelText", IDSTR_DISCONNECT );
            Console->setVariable( "Gui::OnGameExit", "disconnect();" );
            Console->setVariable( "$client::Password", ( argc > 2 ) ? argv[2] : "" );
            Console->setBoolVariable( "Gui::LoadingFromJoin", true );
            Console->setIntVariable( "$client::team", 4 );
            Console->setVariable( "$client::ConnectTo", argv[1] );
            Console->evaluate( "connect($client::ConnectTo);", true, 0, 0 );
         }
         return "True";

      //------------------------------------------------------------------ 124 copyVolToDisk
      // On the client world: a volume that resolves onto the CD is copied to the working directory and mounted.
      case Cmd_copyVolToDisk:
         if( argc != 2 )
         {
            console->printf( "copyVolToDisk(<volName>);" );
            break;
         }
         if( !clientManager )
            break;
         if( getResourceFullPath( clientManager, stringTable.insert( argv[1], false ) ) )
         {
            console->printf( "copied \"%s\" to disk", argv[1] );
            break;
         }
         console->printf( "\"%s\" already on disk", argv[1] );
         break;

      //------------------------------------------------------------------ 125 flushVolFromDisk
      // The undo: dropped from the copied list, unmounted, and the copy deleted.
      case Cmd_flushVolFromDisk:
         if( argc != 2 )
         {
            console->printf( "flushVolFromDisk(<volName>);" );
            break;
         }
         if( !clientManager )
            break;
         if( resolveResourcePath( clientManager, stringTable.insert( argv[1], false ) ) )
         {
            console->printf( "flushed \"%s\" to disk", argv[1] );
            break;
         }
         console->printf( "\"%s\" not on disk", argv[1] );
         break;

      //------------------------------------------------------------------ 126 loadMissionSoundVolume
      // Mounts the current mission brief's sound volume on the client world;
      // the script loadMission in stdlib.cs calls it between exec of the mission and loadObject.
      case Cmd_loadMissionSoundVolume:
         if( argc != 1 )
         {
            console->printf( "loadMissionSoundVolume();" );
            break;
         }
         if( clientManager )
            resolveCurrentMissionPath( clientManager );
         break;
      //------------------------------------------------------------------ 120/121/122 Pick*
      // One body: kind 0 for pick, 1 (vehicles) for PickVehicle (0x79), 2 (live static objects)
      // for PickStaticShape (0x7a).  Candidates from every named object or set
      // (countMatchingObjectsRecursive), then rand() % count after one srand(GetTickCount()).
      case Cmd_Pick:
      case Cmd_PickVehicle:
      case Cmd_PickStaticShape:
         {
            Int32 kind = 0;
            if( id == Cmd_PickVehicle )
               kind = 1;
            else if( id == Cmd_PickStaticShape )
               kind = 2;
            if( argc == 1 )
            {
               console->printf( "pick(%%obj1 | %%set1, ..., %%objN | %%setN) returns random vehicle and/or staticShape from list and sets of objects" );
               sprintf( m_text, "0" );
               return m_text;
            }
            VectorPtr<SimObject *> list;
            for( int i = 1; i < argc; i++ )
            {
               SimObject *obj = manager->findObject( argv[i] );
               if( obj )
                  countMatchingObjectsRecursive( obj, &list, kind );
            }
            if( list.size() == 0 )
            {
               Console->printf( "pick() no objects to pick from" );
               sprintf( m_text, "0" );
               return m_text;
            }
            static bool sPickSeeded = false;
            if( !sPickSeeded )
            {
               srand( GetTickCount() );
               sPickSeeded = true;
            }
            SimObject *pick = list[ rand() % list.size() ];
            sprintf( m_text, "%d", pick->getId() );
            return m_text;
         }

      //------------------------------------------------------------------ 127 cdAudioNew
      // On the client world: the CDAudio named "redbook"; when
      // absent, new CDAudio, added and named, then opened on
      // the "simCanvas" SimCanvas.  "True" opened, else deleted.
      case Cmd_cdAudioNew:
         if( clientManager )
         {
            SimCanvas *canvas = dynamic_cast<SimCanvas *>( clientManager->findObject( "simCanvas" ) );
            CDAudio   *cd     = dynamic_cast<CDAudio *>( clientManager->findObject( sRedbookName ) );
            if( !cd )
            {
               cd = new CDAudio;
               clientManager->addObject( cd );
               clientManager->assignName( cd, sRedbookName );
               if( cd->open( canvas ) )
                  return "True";
               clientManager->deleteObject( cd );
               console->printf( "Err, could not open a device." );
            }
            else
               console->printf( "cdAudio object already created" );
            return "true";
         }
         return "false";

      //------------------------------------------------------------------ 129..131 cdAudioStop / FadeStop / StoponEndCurTrack
      // Three arms of one shape, no argument read: the plugin
      // world's PlayerManager (findObject 0x273, __DynamicCast) or "False"; a
      // CDAudioCommandEvent on the stack -- its constructor's command = 1, count = 0, then command = the
      // mode: 1 stop, 2 fade stop, 3 stop at the end of the current track -- handed to the manager's
      // processEvent (a virtual); "True".
      //
      // The manager's half is processEvent's case 0x471.  It reads count and the track list
      // only -- it clears the cycle vector and refills it, here with no tracks, whatever the command --
      // and then posts a copy of the event, command included, to every rep.  This tree's transcription
      // of that case is PlayerManager::setCdAudioCycle (the per-rep copy is its missing half, owed in
      // PlayerManager.cpp, not here); this tree's PlayerManager::processEvent has no 0x471 case, so the
      // event's payload goes to the case directly, as cdAudioCycle's does.
      case Cmd_cdAudioStop:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
            {
               CDAudioCommandEvent ev;
               ev.command = CDAudioStop;
               pm->processEvent( &ev );
               return "True";
            }
         }
         return "False";

      case Cmd_cdAudioFadeStop:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
            {
               CDAudioCommandEvent ev;
               ev.command = CDAudioRestartPlaylist;
               pm->processEvent( &ev );
               return "True";
            }
         }
         return "False";

      case Cmd_cdAudioStoponEndCurTrack:
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
            {
               CDAudioCommandEvent ev;
               ev.command = CDAudioClearPlaylist;
               pm->processEvent( &ev );
               return "True";
            }
         }
         return "False";
      //------------------------------------------------------------------ 132 cdAudioGetVolume
      // As in the original: the getter's address is pushed for the %f (the out-of-line copy of
      // Redbook::getDesiredVolume), so the printed number is garbage.
      case Cmd_cdAudioGetVolume:
         Console->printf( "%f", Redbook::getDesiredVolume );
         return "True";

      //------------------------------------------------------------------ 133 registerCdAudioTrack
      case Cmd_registerCdAudioTrack:
         if( argc != 3 )
         {
            Console->printf( "registerCdAudioTrack(%trackNo, %trackName)" );
            break;
         }
         {
            Int32 track = atoi( argv[1] );
            if( track < 1 || track >= 20 )
            {
               Console->printf( "registerCdAudioTrack: bad track no. \"%s\"", argv[1] );
               break;
            }
            if( strlen( argv[2] ) > 31 )
            {
               Console->printf( "registerCdAudioTrack: track name max 31 chars" );
               break;
            }
            SSCdTrackName rec;
            rec.track = track;
            strcpy( rec.name, argv[2] );
            sCdTrackNames.push_back( rec );
         }
         break;

      //------------------------------------------------------------------ 128 cdAudioCycle
      // Each argument a track number, or a registered name (stricmp over the table); the event is
      // type 0x471 mode 0 with count = argc - 1, handed to the plugin world's PlayerManager
      // (processEvent).  This tree's handler for that event's server half is
      // PlayerManager::setCdAudioCycle, which receives the same track list.
      case Cmd_cdAudioCycle:
         if( argc >= 2 )
         {
            PlayerManager *pm = PlayerManager::get( manager );
            if( pm )
            {
               CDAudioCommandEvent ev;
               ev.command = CDAudioSetPlaylist;
               for( int i = 1; i < argc; i++ )
               {
                  Int32 track = atoi( argv[i] );
                  if( !track )
                  {
                     for( int j = 0; j < sCdTrackNames.size(); j++ )
                        if( !stricmp( sCdTrackNames[j].name, argv[i] ) )
                        {
                           track = sCdTrackNames[j].track;
                           break;
                        }
                     if( !track )
                        Console->printf( "ERROR: cdAudioCycle: unregistered track \"%s\"", argv[i] );
                  }
                  ev.tracks[ i - 1 ] = track;
               }
               ev.count = argc - 1;
               pm->processEvent( &ev );
               return "True";
            }
            return "False";
         }
         else
            console->printf( "cdAudioCycle <track num 1> <track num 2> <track num n>" );
         return "False";

      //------------------------------------------------------------------ 134 preLoad
      // All the preload arms first refuse with "False" when $pref::preLoad (default true) is off.
      case Cmd_preLoad:
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            return "False";
         manager->preLoad();
         break;

      //------------------------------------------------------------------ 139 PreLoadEcho
      // The plugin world's preload manager (id 0x30): with no argument echoPreLoadedList; with a
      // file name the list, sorted (m_qsort, compareByString), one name per line.
      case Cmd_PreLoadEcho:
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            return "False";
         {
            SimPreLoadManager *plm = SimPreLoadManager::get( manager );
            if( !plm )
               break;
            if( argc == 1 )
            {
               plm->echoPreLoadedList();
               break;
            }
            FileWStream fs( true );
            if( fs.open( argv[1] ) )
            {
               Vector<const char *> list( 5 );
               plm->getPreLoadedList( list );
               m_qsort( list.address(), list.size(), 4, compareByString );
               for( int i = 0; i < list.size(); i++ )
               {
                  fs.write( strlen( list[i] ), list[i] );
                  fs.write( (Int8)'\n' );
               }
               fs.close();
            }
         }
         break;

      //------------------------------------------------------------------ 135/137/136 preLoadFile/DTS/MaterialList
      // The preload manager (id 0x30) on the plugin world; "True" whether or not
      // it exists.  preLoadDTS prints preLoadFile's usage string, as in the original (0x6dfb93).
      case Cmd_preLoadFile:
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            return "False";
         if( argc == 2 )
         {
            SimPreLoadManager *plm = SimPreLoadManager::get( manager );
            if( plm )
               plm->preLoad( argv[1], false );
            return "True";
         }
         else
            console->printf( "preLoadFile(<filename>);" );
         return "False";

      case Cmd_preLoadDTS:
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            return "False";
         if( argc == 2 )
         {
            SimPreLoadManager *plm = SimPreLoadManager::get( manager );
            if( plm )
               plm->preLoadTSShape( argv[1], false );
            return "True";
         }
         else
            console->printf( "preLoadFile(<filename>);" );
         return "False";

      case Cmd_preLoadMaterialList:
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            return "False";
         if( argc == 2 )
         {
            SimPreLoadManager *plm = SimPreLoadManager::get( manager );
            if( plm )
               plm->preLoadMaterialList( argv[1], false );
            return "True";
         }
         else
            console->printf( "preLoadMaterialList(<filename>);" );
         return "False";

      //------------------------------------------------------------------ 140 roundingErrorTest
      // The twelve floats are a local copy of a constant table; each line is printf'd as its own
      // format.  (x + 0.05f) * 10.0f truncated, times an 80-bit 0.1, computed twice as in the original.
      case Cmd_roundingErrorTest:
         {
            float values[12] =
            {
               10.01f, 10.02f, 10.03f, 10.04f, 10.05f, 10.06f,
               10.07f, 10.08f, 10.09f, 10.044f, 10.045f, 10.046f
            };
            for( int i = 0; i < 12; i++ )
            {
               char buf[256];
               sprintf( buf, "orig: %f, precision: %.1f, truncated: %f, truncated precision: %.1f",
                        (double)values[i], (double)values[i],
                        (double)( (long)( ( values[i] + 0.05f ) * 10.0f ) * 0.1L ),
                        (double)( (long)( ( values[i] + 0.05f ) * 10.0f ) * 0.1L ) );
               console->printf( buf );
            }
         }
         return "True";

      //------------------------------------------------------------------ 141 FPU_showCW
      // Prints the x87 control word the ML library reads (m_fpuGetControlState, a sign-extended word).
      case Cmd_FPU_showCW:
         console->printf( "FPU_showCW: control word is set to 0x%x", (Int32) m_fpuGetControlState() );
         break;

      //------------------------------------------------------------------ 142 FPU_setCW
      // FPU_setCW( <hex value> ): sscanf "%x" into a WORD-sized local, loaded as a word, then the ML setter
      // (m_fpuSetControlState, fclex ; fldcw) and the control word read back.
      case Cmd_FPU_setCW:
         if( argc == 2 )
         {
            Int32 controlWord;
            sscanf( argv[ 1 ], "%x", &controlWord );
            m_fpuSetControlState( controlWord );
            console->printf( "FPU_setCW: control word is set to 0x%x", (Int32) m_fpuGetControlState() );
            break;
         }
         console->printf( "FPU_setCW( <hex value>)" );
         break;
      //------------------------------------------------------------------ 143 isMultiplayer
      case Cmd_isMultiplayer:
         if( !gCampaignRoster.saveGameLoaded )
            return "true";
         return "false";

      //------------------------------------------------------------------ 144 setStaticShapeShortName
      // setStaticShapeShortName(shapeId, string): the StaticShape the id names takes the string as its default
      // display name; an id of 0 or one that is no StaticShape does nothing.
      case Cmd_setStaticShapeShortName:
         if( argc != 3 )
         {
            console->printf( "setStaticShapeShortName(shapeId, string)" );
            break;
         }
         {
            Int32 shapeId = atoi( argv[1] );
            if( !shapeId )
               break;
            StaticShape *shape = dynamic_cast<StaticShape *>( manager->findObject( shapeId ) );
            if( shape )
               shape->setDisplayName( argv[2] );
         }
         break;

      //------------------------------------------------------------------ 145 setStaticShapeLongName
      // The same for the preferred display name.
      case Cmd_setStaticShapeLongName:
         if( argc != 3 )
         {
            console->printf( "setStaticShapeLongName(shapeId, string)" );
            break;
         }
         {
            Int32 shapeId = atoi( argv[1] );
            if( !shapeId )
               break;
            StaticShape *shape = dynamic_cast<StaticShape *>( manager->findObject( shapeId ) );
            if( shape )
               shape->setPreferredDisplayName( argv[2] );
         }
         break;

      //------------------------------------------------------------------ 18 purgeDebris
      // Both worlds (getManager 1 then 2): every top-level object that is neither a
      // SimDebrisCloud nor a SimExplosionCloud and carries
      // CorpseObjectType (1 << 30) is unregistered and deleted, the index stepped back.
      case Cmd_purgeDebris:
         {
         for( int w = SimGame::SERVER; w <= SimGame::CLIENT; w++ )
         {
            SimManager *mgr = SimGame::get()->getManager( SimGame::WorldType( w ) );
            if( !mgr )
               continue;
            for( int i = 0; i < mgr->size(); i++ )
            {
               SimObject *obj = ( *mgr )[i];
               if( dynamic_cast<SimDebrisCloud *>( obj ) )
                  continue;
               if( dynamic_cast<SimExplosionCloud *>( obj ) )
                  continue;
               if( !( obj->getType() & CorpseObjectType ) )
                  continue;
               mgr->unregisterObject( obj );
               delete obj;
               i--;
            }
         }
         }
         break;

      //------------------------------------------------------------------ 146 lockUserInput
      // The client world's "simCanvas" (SimGui::Canvas): the lock flag is set.
      case Cmd_lockUserInput:
         if( argc == 2 )
         {
            if( clientManager )
            {
               bool flag;
               if( stricmp( argv[1], "true" ) )
               {
                  if( stricmp( argv[1], "false" ) )
                  {
                     Console->printf( "lockUserInput(<true / false>);" );
                     return "false";
                  }
                  else
                     flag = false;
               }
               else
                  flag = true;
               SimGui::Canvas *canvas =
                  dynamic_cast<SimGui::Canvas *>( clientManager->findObject( "simCanvas" ) );
               if( canvas )
               {
                  canvas->captureAllInputs( flag );
                  return "true";
               }
               else
               {
                  Console->printf( "lockUserInput: unable to locate root canvas" );
                  return "false";
               }
            }
         }
         else
            Console->printf( "lockUserInput(<true / false>);" );
         return "false";
      //------------------------------------------------------------------ 147 getVehicleNavMarkerLocation
      // A Vehicle by numeric id on the server world; its nav marker asked for its transform
      // (query 0x401); "x y z" of the answer's position.
      case Cmd_getVehicleNavMarkerLocation:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( (SimObjectId)atoi( argv[1] ) ) : 0 ) );
            if( veh && veh->navMarker )
            {
               SimObjectTransformQuery q;
               if( ( (SimObject *)veh->navMarker )->processQuery( &q ) )
               {
                  sprintf( m_text, "%f %f %f", q.tmat.p.x, q.tmat.p.y, q.tmat.p.z );
                  return m_text;
               }
               else
                  Console->printf( "getVehicleNavMarkerLocation: could not process query" );
            }
            else
               Console->printf( "getVehicleNavMarkerLocation: could not locate vehicle" );
         }
         else
            Console->printf( "getVehicleNavMarkerLocation(<Vehicle ID>);" );
         return "false";

      //------------------------------------------------------------------ 148 getVehicleNavMarkerId
      case Cmd_getVehicleNavMarkerId:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( (SimObjectId)atoi( argv[1] ) ) : 0 ) );
            if( veh && veh->navMarker )
            {
               sprintf( m_text, "%d", ( (SimObject *)veh->navMarker )->getId() );
               return m_text;
            }
            return "0";
         }
         Console->printf( "getVehicleNavMarkerId(<Vehicle ID>);" );
         return "false";

      //------------------------------------------------------------------ 155 getCurrentTargetID
      // The id of the vehicle's tracked target, "0" without one.
      case Cmd_getCurrentTargetID:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( (SimObjectId)atoi( argv[1] ) ) : 0 ) );
            if( veh && veh->trackedTarget )
            {
               sprintf( m_text, "%d", veh->trackedTarget->getId() );
               return m_text;
            }
            return "0";
         }
         Console->printf( "getCurrentTargetID(<Vehicle ID>);" );
         return "0";

      //------------------------------------------------------------------ 156 getShieldDirStr
      // The shield record's current weight (1.0f - blendHigh) as "%f", "0.0" for a non-vehicle.
      case Cmd_getShieldDirStr:
         if( argc == 2 )
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( ( serverManager ? serverManager->findObject( (SimObjectId)atoi( argv[1] ) ) : 0 ) );
            if( veh )
            {
               sprintf( m_text, "%f", (double)veh->shieldRecord.getCurrentWeight() );
               return m_text;
            }
            return "0.0";
         }
         Console->printf( "getShieldDirStr(<Vehicle ID>);" );
         return "0.0";

      //------------------------------------------------------------------ 150 stopPlayerVehicle
      // stopPlayerVehicle(<Player ID>): the client world's PlayerPacketStreamClient (0x27c, cast with no null test) hands
      // over its control object; that object is sent IDACTION_STOP (500019) with value 1.0f through its own processEvent -- the
      // body GuiCanvas::onActivateApp runs when the application loses focus -- and the answer is "true".  The argument is not read.
      case Cmd_stopPlayerVehicle:
         if( argc == 2 )
         {
            if( clientManager )
            {
               PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>( clientManager->findObject( PlayerPSCId ) );
               Vehicle *controlObject = psc ? psc->ssGetControlObject() : 0;   // stable build: no game, no stream
               if( controlObject )
               {
                  SimActionEvent stopEvent;
                  stopEvent.fValue = 1.0f;
                  stopEvent.action = IDACTION_STOP;
                  controlObject->processEvent( &stopEvent );
                  return "true";
               }
            }
         }
         else
            Console->printf( "stopPlayerVehicle(<Player ID>);" );
         return "false";

      //------------------------------------------------------------------ 149 dist
      // Two "x y z" strings (not initialised before the sscanf, as in the original); |a - b| to the
      // plugin's reply buffer.
      case Cmd_dist:
         if( argc == 3 )
         {
            Point3F a, b;
            sscanf( argv[1], "%f %f %f", &a.x, &a.y, &a.z );
            sscanf( argv[2], "%f %f %f", &b.x, &b.y, &b.z );
            sprintf( m_text, "%f", m_dist( a, b ) );
            return m_text;
         }
         Console->printf( "dist(<x y z>, <x y z>);" );
         return "false";

      //------------------------------------------------------------------ 157 flushDustManager
      // The client world's DustManager (object 0x28e) drops every pooled effect record.
      case Cmd_flushDustManager:
         if( clientManager )
         {
            DustManager *dust = resolveEffectSubsystem( clientManager );
            if( dust )
            {
               dust->releaseAllPooledEffects();
               return "true";
            }
            Console->printf( "flushDustManager: could not locate dust manager" );
         }
         else
            Console->printf( "flushDustManager: no client manager" );
         return "false";
      //------------------------------------------------------------------ 151 setWidescreen
      // HudManager::setViewportFlags(argv[1] == "true", argc == 3 && argv[2] == "true").
      case Cmd_setWidescreen:
         if( argc < 2 || ( stricmp( argv[1], "true" ) && stricmp( argv[1], "false" ) ) )
         {
            Console->printf( "setWidescreen(<bool>);" );
            break;
         }
         {
            bool second = false;
            if( argc == 3 )
               second = !stricmp( argv[2], "true" );
            SimGui::HudManager::setViewportFlags( !stricmp( argv[1], "true" ), second );
         }
         break;

      //------------------------------------------------------------------ 152 setHudLabel
      // setHudLabel(index, txt, posX, posY, visible): on the client's HUD manager (getTSControl), when there is one,
      // label `index` takes the text, the position fraction ( posX, posY ) and the visibility ("true" in any case).
      case Cmd_setHudLabel:
         if( argc != 6 )
         {
            Console->printf( "setHudLabel(index, txt, posX, posY, visible);" );
            break;
         }
         {
            SimGui::HudManager *hud = SimGui::HudManager::get();
            if( !hud )
               break;
            const Int32 labelIndex = atoi( argv[ 1 ] );
            hud->setCameraLabelText( labelIndex, argv[ 2 ] );
            hud->setCameraLabelPositionFraction( labelIndex,
               Point2F( (float) atof( argv[ 3 ] ), (float) atof( argv[ 4 ] ) ) );
            hud->setCameraLabelVisible( labelIndex, !stricmp( argv[ 5 ], "true" ) );
         }
         break;

      //------------------------------------------------------------------ 153 heapCheck
      // AssertISV( heapcheck() != _HEAPCORRUPT ) at the original file and line (code\esBasePlugin.cpp
      // line 3911, 0xf47; 1.004's file has three lines more above it, 3914), then "Heap is clean".
      case Cmd_heapCheck:
#ifdef __clang__
         if( (BOOL)( heapcheck() != _HEAPCORRUPT ) == AFAILED )   // compat heapcheck (borland_rtl.c), as 1.004
#else
         if( (BOOL)( heapcheck() != _HEAPCORRUPT ) == AFAILED )
#endif
#line 4021
            Assert.process( ASSERT_ISV, "code\\esBasePlugin.cpp",
#if STARSIEGE_VERSION >= 1004
                            0xf4a,
#else
                            0xf47,
#endif
                            "Heap corrupt, report to Starsiege team" );
         Console->printf( "Heap is clean" );
         break;

      //------------------------------------------------------------------ 154 resetLastHitBy
      case Cmd_resetLastHitBy:
         if( argc != 2 )
         {
            Console->printf( "resetLastHitBy(vehicleId);" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( (SimObjectId)atoi( argv[1] ) ) );
            if( veh )
               veh->lastAttackerId = 0;
         }
         break;

      //------------------------------------------------------------------ 158 getCDRomDrive
      // Rescans the CD-ROM drives (SSCdRomInfo::read, record) and answers the path it left.
      case Cmd_getCDRomDrive:
         g_ssCdRom.read( manager );
         return g_ssCdRom.path;

      //------------------------------------------------------------------ 159 checkForFile
      // Every argument must be on the search path (SearchPathA, 0x400-byte buffer); a missing one
      // raises a message box built from tags 0x20149 / 0x20148 and exits.  argc / argv themselves
      // are stepped, as in the original.
      case Cmd_checkForFile:
         {
            DWORD size = 0x400;
            char  found[ 1024 ];
            char *filePart;
            argc--;
            argv++;
            while( argc )
            {
               if( !SearchPathA( NULL, argv[0], NULL, size, found, &filePart ) )
               {
                  sprintf( found, SimTagDictionary::getString( manager, IDSTR_MISSING_FILE_ERROR ), argv[0] );
                  MessageBoxA( NULL, found, SimTagDictionary::getString( manager, IDSTR_MISSING_FILE_TITLE ), MB_ICONHAND );
                  exit( 1 );
               }
               argc--;
               argv++;
            }
         }
         break;

      //------------------------------------------------------------------ 160 checkDirectXVersion
      // NT 4 needs Service Pack 3 or later (strstr / atol on szCSDVersion), older NT and Windows
      // before 4 complain; Windows 95 (4.0) proves DirectX 5 by creating a primary surface and
      // asking it for IDirectDrawSurface3.  Each complaint is a MB_ICONSTOP|MB_YESNO
      // box from two tags and idyes exits.
      case Cmd_checkDirectXVersion:
         {
            const char  *caption;
            const char  *text;
            OSVERSIONINFO osvi;
            osvi.dwOSVersionInfoSize = sizeof( OSVERSIONINFO );
            GetVersionEx( &osvi );
            if( osvi.dwPlatformId == VER_PLATFORM_WIN32_NT )
            {
               if( osvi.dwMajorVersion == 4 )
               {
                  const char *csd = osvi.szCSDVersion;
                  if( *csd )
                  {
                     const char *sp = strstr( csd, "Service Pack " );
                     if( sp )
                     {
                        const char *num = sp + strlen( "Service Pack " );
                        if( atol( num ) >= 3 )
                           return "true";
                     }
                  }
                  caption = SimTagDictionary::getString( manager, IDSTR_MISSING_NTSP3_TITLE );
                  text = SimTagDictionary::getString( manager, IDSTR_MISSING_NTSP3_ERROR );
                  if( MessageBoxA( NULL, text, caption, MB_ICONSTOP | MB_YESNO ) == IDYES )
                     exit( 1 );
                  break;
               }
               if( osvi.dwMajorVersion >= 4 )
                  break;
               caption = SimTagDictionary::getString( manager, IDSTR_MISSING_NTV4_TITLE );
               text = SimTagDictionary::getString( manager, IDSTR_MISSING_NTV4_ERROR );
               if( MessageBoxA( NULL, text, caption, MB_ICONSTOP | MB_YESNO ) == IDYES )
                  exit( 1 );
               break;
            }
            if( osvi.dwPlatformId != VER_PLATFORM_WIN32_WINDOWS )
               break;
            if( osvi.dwMajorVersion == 4 )
            {
               if( osvi.dwMinorVersion != 0 )
                  break;
               bool                 quit     = false;
               HRESULT              hr;
               LPDIRECTDRAW         dd       = 0;
               LPDIRECTDRAWSURFACE  surface  = 0;
               LPDIRECTDRAWSURFACE3 surface3 = 0;
               HMODULE lib = LoadLibraryA( "DDRAW.DLL" );
               if( lib )
               {
                  SSDirectDrawCreateFn create =
                     (SSDirectDrawCreateFn)GetProcAddress( lib, "DirectDrawCreate" );
                  if( create )
                  {
                     hr = create( NULL, &dd, NULL );
                     if( hr >= 0 )
                     {
                        DDSURFACEDESC desc;
                        memset( &desc, 0, sizeof( desc ) );
                        desc.dwSize         = sizeof( desc );
                        desc.dwFlags        = DDSD_CAPS;
                        desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
                        hr = dd->SetCooperativeLevel( NULL, DDSCL_NORMAL );
                        if( hr >= 0 )
                        {
                           hr = dd->CreateSurface( &desc, &surface, NULL );
                           if( hr >= 0 )
                           {
                              hr = surface->QueryInterface( IID_IDirectDrawSurface3, (void **)&surface3 );
                              if( hr >= 0 )
                              {
                                 if( surface3 )
                                    surface3->Release();
                                 if( surface )
                                    surface->Release();
                                 if( dd )
                                    dd->Release();
                                 if( lib )
                                    FreeLibrary( lib );
                                 return "true";
                              }
                           }
                        }
                     }
                  }
               }
               if( surface3 )
                  surface3->Release();
               if( surface )
                  surface->Release();
               if( dd )
                  dd->Release();
               if( lib )
                  FreeLibrary( lib );
               caption = SimTagDictionary::getString( manager, IDSTR_MISSING_DX5_TITLE );
               text = SimTagDictionary::getString( manager, IDSTR_MISSING_DX5_ERROR );
               quit = ( MessageBoxA( NULL, text, caption, MB_ICONSTOP | MB_YESNO ) == IDYES );
               if( quit )
                  exit( 1 );
               break;
            }
            if( osvi.dwMajorVersion >= 4 )
               break;
            caption = SimTagDictionary::getString( manager, IDSTR_MISSING_W95_TITLE );
            text = SimTagDictionary::getString( manager, IDSTR_MISSING_W95_ERROR );
            if( MessageBoxA( NULL, text, caption, MB_ICONSTOP | MB_YESNO ) == IDYES )
               exit( 1 );
         }
         break;

      //------------------------------------------------------------------ 161 checkDisk
      // Not run from a fixed disk (GetDriveTypeA(NULL) != DRIVE_FIXED): message box (tags 0x20152 /
      // 0x20153) and exit.  ssGameClasses.cpp registers its own checkDisk.
      case Cmd_checkDisk:
         if( GetDriveTypeA( NULL ) != DRIVE_FIXED )
         {
            MessageBoxA( NULL, SimTagDictionary::getString( manager, IDSTR_NOT_HD_TITLE ),
                         SimTagDictionary::getString( manager, IDSTR_NOT_HD_ERROR ), MB_ICONHAND );
            exit( 1 );
         }
         break;

      //------------------------------------------------------------------ 162 getWindowTitle
      case Cmd_getWindowTitle:
         {
            HWND wnd = GetForegroundWindow();
            GetWindowTextA( wnd, m_text, 0x50 );
         }
         return m_text;

      //------------------------------------------------------------------ 163 getNavMarkerStatus
      // The ESNavMarker's displayable byte.
      case Cmd_getNavMarkerStatus:
         if( argc == 2 )
         {
            ESNavMarker *marker = dynamic_cast<ESNavMarker *>( manager->findObject( argv[1] ) );
            if( marker )
               return marker->displayable ? "true" : "false";
            Console->printf( "getNavMarkerStatus: not a nav marker" );
         }
         else
            Console->printf( "getNavMarkerStatus(<Nav Marker ID>);" );
         return "false";

      //------------------------------------------------------------------ 164 setHudChatDisplayType
      // setHudChatDisplayType(<Type ID>): on the client world only, the chat window (id 0x27a)
      // takes the size preset atoi(argv[1]); a refused preset and a missing window are reported on the
      // global console and every path but success answers "false".
      case Cmd_setHudChatDisplayType:
         if( clientManager )
         {
            if( argc == 2 )
            {
               SimGui::HudMtrChatRecieve *chat = dynamic_cast<SimGui::HudMtrChatRecieve *>(
                  clientManager->findObject( (SimObjectId) ChatDisplayId ) );
               if( chat )
               {
                  if( chat->setViewModeAndRefresh( atoi( argv[ 1 ] ) ) )
                     return "true";
                  Console->printf( "setHudChatDisplayType: cannot set display type %d", atoi( argv[ 1 ] ) );
               }
               else
                  Console->printf( "setHudChatDisplayType: cannot locate chat window" );
            }
            else
               Console->printf( "setHudChatDisplayType(<Type ID>);" );
         }
         return "false";
      //------------------------------------------------------------------ 167 checkDiskFreeSpace
      // sizeInMB against the free space of the current drive: GetDiskFreeSpaceExA when KERNEL32
      // exports it, else GetDiskFreeSpaceA's 32-bit product; too little raises tag 0x1ff4b's box.
      // ssGameClasses.cpp registers its own checkDiskFreeSpace.
      case Cmd_checkDiskFreeSpace:
         if( argc != 2 )
         {
            Console->printf( "checkDiskFreeSpace(<sizeInMB>);" );
            break;
         }
         {
            Int32 needMB = atoi( argv[1] );
            if( needMB <= 0 )
            {
               Console->printf( "checkDiskFreeSpace(<sizeInMB>); requires sizeInMB > 0" );
               break;
            }
            SSGetDiskFreeSpaceExFn freeSpaceEx = 0;
            HMODULE kernel = LoadLibraryA( "KERNEL32.DLL" );
            if( kernel )
               freeSpaceEx = (SSGetDiskFreeSpaceExFn)GetProcAddress( kernel, "GetDiskFreeSpaceExA" );
            ULARGE_INTEGER avail;
            if( freeSpaceEx )
            {
               ULARGE_INTEGER total, totalFree;
               if( !freeSpaceEx( NULL, &avail, &total, &totalFree ) )
               {
                  Console->printf( "call to GetDiskFreeSpaceEx() failed" );
                  break;
               }
            }
            else
            {
               DWORD sectorsPerCluster, bytesPerSector, freeClusters, totalClusters;
               if( !GetDiskFreeSpaceA( NULL, &sectorsPerCluster, &bytesPerSector, &freeClusters,
                                       &totalClusters ) )
               {
                  Console->printf( "call to GetDiskFreeSpaceEx() failed" );
                  break;
               }
               avail.QuadPart = sectorsPerCluster * bytesPerSector * freeClusters;
            }
            if( kernel )
               FreeLibrary( kernel );
            if( (unsigned __int64)(__int64)needMB < avail.QuadPart / 0x100000 )
               break;
            MessageBoxA( NULL, SimTagDictionary::getString( IDSTR_LOW_DISK_SPACE_WARNING ), NULL, MB_ICONHAND );
         }
         break;

      //------------------------------------------------------------------ 168 createSSMutex
      // One instance: CreateMutexA(NULL, TRUE, "StarSiege"); exit when it fails or already exists.
      case Cmd_createSSMutex:
         {
            if( !CreateMutexA( NULL, TRUE, "StarSiege" ) || GetLastError() == ERROR_ALREADY_EXISTS )
               exit( 1 );
         }
         break;

      //------------------------------------------------------------------ 165 regOk
      // The registry value is there: "true".  It is not: stock 1.000 to 1.004 changed $Version's second
      // character to '.' and posted a SimMessageEvent to a made-up object address (manager + 0x8218 +
      // 16652 * (GetTickCount() % 100000)), due 240 to 419 s later: a planted crash for a folder copied without
      // its installer's registry key (the community's "5-Min & Portable Crash Fix" comments the call out of
      // console.cs).  Stable build: say it in the console, leave $Version alone, plant nothing.
      case Cmd_regOk:
         if( argc != 3 )
         {
            Console->printf( "regOk(<path>,<tag>);" );
            break;
         }
         {
            char     value[ 1024 ];
            Registry reg;
            if( reg.open( argv[1], false ) )
            {
               DWORD size = 0x400;
               if( reg.readString( argv[2], value, size ) )
               {
                  reg.close();
                  return "true";
               }
               reg.close();
            }
            Console->printf( "regOk: no registry value %s in %s (a copied folder); the stock game's delayed crash is off", argv[2], argv[1] );
#line 4344
            return "true";
         }

      //------------------------------------------------------------------ 166 regEqual
      case Cmd_regEqual:
         if( argc != 4 )
         {
            Console->printf( "regEqual(<path>,<tag>,<value>);" );
            break;
         }
         {
            char     value[ 1024 ];
            Registry reg;
            if( reg.open( argv[1], false ) )
            {
               DWORD size  = 0x400;
               bool  equal = false;
               if( reg.readString( argv[2], value, size ) && !strcmp( value, argv[3] ) )
                  equal = true;
               reg.close();
               if( equal )
                  return "true";
               return "false";
            }
         }
         // No break: a registry path that will not open falls into isEqualIP, as in the original.

      //------------------------------------------------------------------ 171 isEqualIP
      // isEqualIP( "IP:a.b.c.d:port", "IP:mask" ): five fields each (strtok ".:"); a zero mask
      // field matches anything.
      case Cmd_isEqualIP:
         if( argc != 3 )
         {
            Console->printf( "isEqualIP( address, mask );" );
            Console->printf( "  where mask is IP:xx.xx.xx.xx:port  0=ignore" );
            break;
         }
         {
            char  buf[ 128 ];
            Int32 address[5];
            Int32 mask[5];
            strncpy( buf, argv[1], sizeof( buf ) - 1 );
            buf[ sizeof( buf ) - 1 ] = 0;
            char *p = buf;
            if( strnicmp( buf, "IP:", 3 ) )
               return "FALSE";
            p += 3;
            for( int i = 0; i < 5; i++, p = 0 )
            {
               char *tok = strtok( p, ".:" );
               if( !tok )
               {
                  Console->printf( "IsEqualIP: malformed address (IP:xx.xx.xx.xx:port): '%s'", argv[1] );
                  return "FALSE";
               }
               address[i] = atoi( tok );
            }
            strncpy( buf, argv[2], sizeof( buf ) - 1 );
            buf[ sizeof( buf ) - 1 ] = 0;
            p = buf;
            if( strnicmp( buf, "IP:", 3 ) )
               return "FALSE";
            p += 3;
            for( int j = 0; j < 5; j++, p = 0 )
            {
               char *tok = strtok( p, ".:" );
               if( !tok )
               {
                  Console->printf( "IsEqualIP: malformed mask (IP:xx.xx.xx.xx:port): '%s'", argv[2] );
                  return "FALSE";
               }
               mask[j] = atoi( tok );
            }
            for( int k = 0; k < 5; k++ )
               if( mask[k] && mask[k] != address[k] )
                  return "FALSE";
            return "TRUE";
         }
#if STARSIEGE_VERSION >= 1004

      //------------------------------------------------------------------ 172 ignorePlayer
      // ignorePlayer( playerId [, true|false] ): 1.004.  The chat scheduler drops what the player sends.
      case Cmd_ignorePlayer:
         if( argc == 2 || argc == 3 )
         {
            ChatScheduler *scheduler = ChatScheduler::find( manager );
            Int32 playerId = atoi( argv[1] );
            bool  ignore   = true;
            if( argc == 3 )
               ignore = ( stricmp( argv[2], "true" ) == 0 );
            if( scheduler )                     // stable build (1.004 path): no chat scheduler, nothing to ignore
               scheduler->ignorePlayer( playerId, ignore );
#line 4435
         }
         break;
#endif
      //@@NEXT@@
   }
   return "true";
}


//---------------------------------------------------------------------------------------------
// countMatchingObjectsRecursive (a file static of
// esBasePlugin.cpp).  Collects pick candidates: a SimSet recurses into each
// member; a vehicle (type 0x200) is taken for kind 0 or 1; otherwise a static object (type
// 0x1000) whose destroyed bit is clear is taken for kind 0 or 2.  The arguments are the object,
// the list and the kind.
//@WRITTEN 0x004bd60c countMatchingObjectsRecursive
static void countMatchingObjectsRecursive( SimObject *obj, VectorPtr<SimObject *> *list, Int32 kind )
{
   SimSet *set = dynamic_cast<SimSet *>( obj );
   if( set )
   {
      for( int i = 0; i < set->size(); i++ )
         countMatchingObjectsRecursive( ( *set )[i], list, kind );
      return;
   }
   // The type word is read through the object's BitSet32 and the
   // two kind tests branch straight off the bit tests; the destroyed byte is a bool.
   if( ( objectTypeBits( &obj->type ) & SimVehicleObjectType ) && ( kind == 0 || kind == 1 ) )
   {
      list->push_back( obj );
      return;
   }
   if( ( objectTypeBits( &obj->type ) & SSStaticShapeObjectType ) && staticObjectNotDestroyed( obj )
       && ( kind == 0 || kind == 2 ) )
      list->push_back( obj );
}

//---------------------------------------------------------------------------------------------
// stripSpaces (a file static of esBasePlugin.cpp, just past
// the dispatcher).  Copies src into dst without its spaces.
//@WRITTEN 0x004bd6e0 stripSpaces
static void stripSpaces( char *dst, const char *src )
{
   Int32 n = 0;
   char *out = dst;
   while( *src )
   {
      if( *src != ' ' )
      {
         *out = *src;
         n++;
         out++;
      }
      src++;
   }
   dst[ n ] = 0;
}

