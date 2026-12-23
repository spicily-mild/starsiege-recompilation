//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

#include <ssControlAxisQueries.h>   // the header statics lead the module, axis first
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include "objbase.h"
#include <ssCampaignSquadState.h>
#include <ssMissionBriefState.h>
#include <ssMissionVolumes.h>
namespace SimGui { void destroyHudPreviewLighting(); }
#include <ddraw.h>
#include <g_ddraw.h>

#include <std.h>
#include "simConsolePlugin.h"
#include "gfxPlugin.h"
#include "interiorPlugin.h"
#include "TerrainPlugin.h"
#include "skyPlugin.h"
#include "netPlugin.h"
#include "soundFXPlugin.h"
#include "preferencePlugin.h"
#include "simGuiPlugin.h"
#include "simInputPlugin.h"
#include "simTreePlugin.h"
#include "MissionPlugin.h"
#include "tedPlugin.h"
#include "shellOpenPlugin.h"
#include "simShapePlugin.h"
#include "LSPlugin.h"
#include "RedBookPlugin.h"
#include "fearMissionPlugin.h"

#include "esfPlugin.h"
#include "simTelnetPlugin.h"
#include "simWinConsolePlugin.h"
#include <FearDynamicDataPlugin.h>
#include <simdebris.h>
#include "simGame.h"
#include "netPacketStream.h"
#include "simCanvas.h"
#include <fearplayerpsc.h>
#include <soundFX.h>
#include "simguicanvas.h"
#include "ircPlugin.h"
#include "movPlayPlugin.h"
#include <hercPlugin.h>
#include "ESCSDelegate.h"            // its Vector<SSTimedString> follows hercPlugin.h's Vector<FormationDefinition>
#include <ssDatPluginInline.h>
#include <simInterior.h>
#include <simExplosion.h>
#include <ssInputBindList.h>
#include <esBasePlugin.h>
#include <chatPlugin.h>
#include <forceScopeHandler.h>
#include "FearDcl.h"
#include "simWorld.h"
// (the vehicle definition stand-in commands are gone: DatPlugin::init registers every name)
// (the cloak/engine/mount Info stand-ins are gone: DatPlugin::init registers those names)
extern void stopCurrentSfx();
extern void freeCachedBitmapTable();
#if STARSIEGE_VERSION >= 1004
extern bool gDatScriptsLoading;   // ssDatPlugin.cpp
#endif
// Referenced again, and it must be referenced rather than forced.  This was commented out because
// pulling esfObjectPersTags.obj in dragged SimTrigger, SimInteriorShape, SimShapeGroup,
// SimMovingShape, SimMagnet, SimSoundSource, SimDropPoint and SimShape with it, whose TUs were not
// built at the time -- 18 unresolved externals.  The unbuilt-TU audit has since added them.
//
// Exactly the fault that hit SimSky. A plain reference pulls the module out of the library in
// library order, which is the order the initialisers expect.
#include <databasePlugin.h>
#include <ssInputConfig.h>

#include "main.h"
#include <link.h>
#include <dir.h>
#include <gwDeviceManager.h>
#include <cdAudio.h>
#include "ssCdRomInfo.h"
#include "registry.h"
#include "simTagDictionary.h"
#include "ssTags.h"
#include <ssDetailPreferences.h>
#include <ssActionCoordinator.h>
#include <SimPlaceContainer.h>
#include <simConsoleEvent.h>
#include <simVolume.h>
#include <simPreLoadManager.h>
#include <simPlanet.h>
#include <simTerrain.h>
#include <ssControlAxis.h>

// for detecting DirectX requirements
typedef HRESULT (WINAPI *DIRECTDRAWCREATE)(GUID *, LPDIRECTDRAW *, IUnknown *);

// The module's one GUID: handed to SimGame::setGameGuid by the startup routine.
GUID gStarsiegeGameGuid = { 0x8a20bbe1, 0xe610, 0x11cf, { 0xb2, 0xa9, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };

//----------------------------------------------------------------------------

// The module's statics with constructors, in the order of the original static initialiser:
// the CD-ROM record (ssCdRomInfo.h), then the application.
SSCdRomInfo g_ssCdRom;
ESMain Main;


//-------------------------------------------------------------------------------------------------
// The startup sweep: ESMain's constructor deletes every *.dat and then every *.dml file in the
// working directory (DeleteFileA) -- the temporaries the
// game writes there (terrain.dat).  Two findfirst/findnext loops over one ffblk,
// the loop rotated: the test sits at the bottom.
//-------------------------------------------------------------------------------------------------
// findObject( SimDatabaseObjectId ) through the vtable, nothing refers to it.
static SimObject *findDatabaseObject( SimManager *manager )
{
   return manager->findObject( (SimObjectId) SimDatabaseObjectId );
}

// The link forcers for two modules.
ForceLink(netCSDelegate);
ForceLink(IRCPlugin);

//@WRITTEN 0x00401218 deleteStaleDataFiles
static void deleteStaleDataFiles()
{
   ffblk ff;
   bool done;
   for (done = findfirst("*.dat", &ff, 0) != 0; !done; done = findnext(&ff) != 0)
      DeleteFile(ff.ff_name);
   for (done = findfirst("*.dml", &ff, 0) != 0; !done; done = findnext(&ff) != 0)
      DeleteFile(ff.ff_name);
}


//@WRITTEN 0x0040129c SSCdRomInfo::read
bool SSCdRomInfo::read( SimManager *manager )
{
   char root[ 4 ] = "C:\\";
   DWORD drives = GetLogicalDrives();
   g_ssCdRom.foundMask = 0;
   g_ssCdRom.path = "";
   drives >>= 2;                                          // A: and B: are floppies

   if( g_ssCdRom.label1 == NULL )
   {
      g_ssCdRom.label1 = SimTagDictionary::getString( manager, IDSTR_CD_NAME_1 );
      g_ssCdRom.label2 = SimTagDictionary::getString( manager, IDSTR_CD_NAME_2 );
   }

   if( !oemInstall )
   {
      Registry registry;
      if( registry.open( "/HKEY_LOCAL_MACHINE/Software/Dynamix/Starsiege", false ) )
      {
         char installType[ 64 ];
         installType[ 0 ] = 0;
         registry.readString( "InstallType", installType, 64 );
         if( strcmp( installType, "OEM" ) == 0 )
            oemInstall = true;
      }
   }

   while( drives )
   {
      if( ( drives & 1 ) && GetDriveType( root ) == DRIVE_CDROM )
      {
         char volume[ 64 ];
         volume[ 0 ] = 0;
         SetErrorMode( SEM_FAILCRITICALERRORS );
         GetVolumeInformation( root, volume, 63, NULL, NULL, NULL, NULL, 0 );
         if( stricmp( volume, g_ssCdRom.label1 ) == 0 )
         {
            Console->setVariable( "$CDROM_drive", root );
            g_ssCdRom.path = Console->getVariable( "$CDROM_drive" );
            g_ssCdRom.foundMask = 1;
            break;
         }
         if( stricmp( volume, g_ssCdRom.label2 ) == 0 )
         {
            Console->setVariable( "$CDROM_drive", root );
            g_ssCdRom.path = Console->getVariable( "$CDROM_drive" );
            g_ssCdRom.foundMask = 2;
            break;
         }
      }
      root[ 0 ]++;
      drives >>= 1;
   }

   if( oemInstall )
   {
      if( ( g_ssCdRom.foundMask & 2 ) || ( g_ssCdRom.foundMask & 1 ) )
         g_ssCdRom.foundMask |= 3;
   }

   Console->evaluate( "exec(\"repath.cs\");", true );
   return drives != 0;
}

//@ 0x004014ac
bool SSCdRomInfo::isOnDrive( UInt32 driveMask )
{
   char letter = '@';
   for( ; driveMask != 0; driveMask >>= 1 )
      letter++;
   return g_ssCdRom.path != NULL && letter == *g_ssCdRom.path;
}

// The auto-detail input and the smoothed frame time of the detail
// preferences (ssInterp.cpp); endFrame advances them.
float ssPrefAutoDetail = 0.0f;
float ssFxAverageFrame = 0.0f;
// The simulation step, 0.1; shared with ssSubsysSensor.cpp and ssShellControls.cpp.
double gSSSimStep = 0.1;

//------------------------------------------------------------------------------
// EarthSiegeGame::init.  The body is SimGame::init and then 29 registrations, each `operator new(size)`,
// a null test, the constructor, and SimGame::registerPlugin.
// The plugins, in registration order:
//    1 GFXPlugin
//    2 TerrainPlugin
//    3 InteriorPlugin
//    4 SkyPlugin
//    5 NetPlugin
//    6 SoundFXPlugin
//    7 RedbookPlugin
//    8 MovPlayPlugin
//    9 SimInputPlugin
//   10 SimGui::Plugin
//   11 ToolPlugin (a TBarCallback member)
//   12 SimTreePlugin
//   13 MissionPlugin
//   14 FearMissionPlugin
//   15 HercPlugin  (inc/ssHercPlugin.h)
//   16 ShellOpenPlugin
//   17 LSPlugin
//   18 TedPlugin
//   19 SimWinConsolePlugin
//   20 SimTelnetPlugin
//   21 SimShapePlugin
//   22 DatPlugin  (inc/ssDatPlugin.h)
//   23 DatabasePlugin    (inc/ssDatabasePlugin.h)
//   24 InputConfig::Plugin      (inc/ssInputConfig.h)
//   25 IRCPlugin
//   26 ESFPlugin
//   27 ESBasePlugin
//   28 ChatPlugin    (inc/ssChatPlugin.h)
//   29 DynamicDataPlugin
// Every registration this tree can make is made, in this order.  The Tribes FearPlugin (no original class, no
// descriptor, none of its variable names or commands in Starsiege.exe) is gone: sqrt is the engine's, and the one
// "rebuildCommandMap" string in the original image is invokeRebuildCommandMap's executef argument, a call
// site, not a registration.
//------------------------------------------------------------------------------
//@WRITTEN 0x004014d4 EarthSiegeGame::init
void EarthSiegeGame::init()
{
   SimGame::init();

   // Install all the plugins, in the original order (the table above). No ScriptPlugin, AI::Plugin,
   // or PreferencePlugin: Starsiege.exe has none of them.
   registerPlugin(new GFXPlugin);
   registerPlugin(new TerrainPlugin);
   registerPlugin(new InteriorPlugin);
   registerPlugin(new SkyPlugin);
   registerPlugin(new NetPlugin);
   registerPlugin(new SoundFXPlugin);
   registerPlugin(new RedbookPlugin);
   registerPlugin(new MovPlayPlugin);
   registerPlugin(new SimInputPlugin);
   registerPlugin(new SimGui::Plugin);
   registerPlugin(new ToolPlugin);
   registerPlugin(new SimTreePlugin);
   registerPlugin(new MissionPlugin);
   registerPlugin(new FearMissionPlugin);
   registerPlugin(new HercPlugin);
   registerPlugin(new ShellOpenPlugin);
   registerPlugin(new LSPlugin);
   registerPlugin(new TedPlugin);
   registerPlugin(new SimWinConsolePlugin);
   registerPlugin(new SimTelnetPlugin);
   registerPlugin(new SimShapePlugin);
   registerPlugin(new DatPlugin);
   registerPlugin(new DatabasePlugin);
   registerPlugin(new InputConfig::Plugin);
   registerPlugin(new IRCPlugin);
   registerPlugin(new ESFPlugin);
   registerPlugin(new ESBasePlugin);
   registerPlugin(new ChatPlugin);
   registerPlugin(new DynamicDataPlugin);
}


//----------------------------------------------------------------------------

// The game vtable overrides this entry where the SimGame vtable keeps its own.  Timer is virtualized by
// the pin runner, retaining the within-frame elapsed-time boundary.
void EarthSiegeGame::endFrame()
{
   float virtualNow = manager->getCurrentTime();
   ssFxAverageFrame = (timer.getElapsed() - absFrameStart) * 0.9f + 0.1f * ssFxAverageFrame;
   float response;
   if(ssFxAverageFrame > 0.08167f)
      response = -1.0f;
   else if(ssFxAverageFrame < 0.05167f)
      response = 1.0f;
   else
      response = 1.0f - ((ssFxAverageFrame - 0.06667f) + 0.015f) * ( 2.0L / 0.03f );   // 2 over the 0.03 band between 0.05167 and 0.08167
   ssSceneryDetailSet.advanceTimedInterpolations(virtualNow, response, ssPrefAutoDetail);
   ssVehicleDetailSet.advanceTimedInterpolations(virtualNow, response, ssPrefAutoDetail);
   ssFxDetailSet.advanceTimedInterpolations(virtualNow, response, ssPrefAutoDetail);
   SimGame::endFrame();
}


//@WRITTEN 0x00401a7c ESMain::ESMain
ESMain::ESMain()
{
   game = 0;
   nonfocusTimeout = 32;
   deleteStaleDataFiles();
}

//@WRITTEN 0x00401aa4 ESMain::~ESMain
ESMain::~ESMain()
{
}

// The process's unhandled-exception filter (installed by ESMain::initApplication below).  It
// unloads Glide, then destroys the server and the client delegate (virtual dtor, slot 7, flag 2: no delete) so
// their connections close before the process dies.  Returns 1, EXCEPTION_EXECUTE_HANDLER.
//@WRITTEN 0x00401ad0 shutdownDeviceManagerAndSurfaces
static LONG WINAPI shutdownDeviceManagerAndSurfaces(LPEXCEPTION_POINTERS)
{
   deviceManager.unloadGlide();
   if( gServerCSDelegate )
      gServerCSDelegate->~ESCSDelegate();
   if( gClientCSDelegate )
      gClientCSDelegate->~ESCSDelegate();
   return 1;
}


//@WRITTEN 0x00401b14 ESMain::initApplication
bool ESMain::initApplication()
{
   SetUnhandledExceptionFilter( shutdownDeviceManagerAndSurfaces );
   return true;
}


// NetStats: the client world's object (0x4c bytes, nothing of its own).
class NetStats : public SimObject
{
public:
   ~NetStats();
};

//@WRITTEN 0x00401b24 ESMain::initInstance
bool ESMain::initInstance()
{
   return startGame();
}

// Everything initInstance does (initInstance itself is the 8-byte
// forwarder above).  The lock semaphore, the game, SimGame::init, the game guid, the search path,
// "TimeScale", the writeable path list, the client world built by hand (no newClient()), the
// preference variables, Scripts.vol, the command-line variables, console.cs.
//@ 0x00401b2c
bool ESMain::startGame()
{
   hSem = CreateSemaphore(NULL, 0, 100, "STARSIEGE_LOCK");
   game = new EarthSiegeGame;

   game->init();
   game->setGameGuid(gStarsiegeGameGuid);
   game->setDefaultSearchPath("Scripts;.");
   game->setFloatVariable("TimeScale", 1.0f);

   // The writeable path: root first, then the campaign directories.  Replaces Tribes'
   // "recordings;temp;config;base\missions;base\recordings;base\gui".
   if( ResourceManager::sm_pManager )
   {
      char path[ 1024 ] = ".;temp;keymaps;vehicles;recordings;multiplayer;savedGames;training";
      int len = strlen( path );
      buildCampaignDirList( path + len, 0x3ff - len );
      ResourceManager::sm_pManager->setWriteablePath( path );
   }

   // The client world, with its sets, in the original order.  The default timer set is replaced
   // first; its interval is the float 0x3d088888, one ULP below 1.0f / 30.0f.
   SimWorld *world = new SimWorld;
   SimManager *manager = world->getManager();
   SimSet *oldTimerSet = dynamic_cast<SimSet *>( manager->findObject( SimTimerSetId ) );
   if( oldTimerSet )
   {
      manager->unregisterObject( oldTimerSet );
      delete oldTimerSet;
   }
   SSTimerSet *timerSet = new SSTimerSet( 0.03333333f, SimTimerSetId );
   timerSet->setFullSetMasks( 0x40480300, 0x22000000 );
   timerSet->setDoubleSetMasks( 0, 0 );
   manager->addObject( timerSet );

   manager->addObject( new ActionCoordinator );
   manager->addObject( new SimSet( false ), 0x271 );
   manager->addObject( new SimSet( false ), "squad" );
   manager->addObject( new Database );
   manager->addObject( new SimConsoleScheduler );
   manager->addObject( new NetStats );
   manager->addObject( new SimObject, 0x28c );

   SimExplosion::defaultFxObjectType = 0x40000000;
   Box3F box( Point3F( -1.0e10f, -1.0e10f, -1.0e10f ),
              Point3F(  1.0e10f,  1.0e10f,  1.0e10f ) );
   manager->addObject( new SimPlaceContainer( box, 0x21000000, false ) );
   manager->addObject( new SimPlaceContainer( box, 0x40400100, false ) );

   game->setWorld( SimGame::CLIENT, world );
   game->focus( SimGame::CLIENT );

   // registerPrefVariables runs after client focus and before console.cs.
   registerPreferences();

   // stable build: on a dedicated server ("-s file" on the command line, read as console.cs reads it) the console's
   // scroll-back buffer is off: only the GUI console reads it, and a dedicated server has none.  Set before
   // console.cs, so that a script or the host's server file can turn it on again (true = stock).
   if( GWMain::processedCmdLine.size() >= 2 && !strcmp( GWMain::processedCmdLine[ 0 ], "-s" ) )
      game->setBoolVariable( "$Console::logBufferEnabled", false );

#line 429
   // Scripts.vol holds console.cs itself.
   SimVolume *scriptsVolume = new SimVolume;
   manager->addObject( scriptsVolume );
   scriptsVolume->open( "Scripts.vol" );

   char varName[256];
   int argc = 0;
   Vector<const char *>::iterator i;
   for(i = GWMain::processedCmdLine.begin(); i != GWMain::processedCmdLine.end(); i++)
   {
      sprintf(varName, "$cargv%d", argc + 1);
      argc++;
      game->setVariable(varName, *i);
   }
   game->setIntVariable("$cargc", argc + 1);                  // the original count is one more than the loop counted

#if STARSIEGE_VERSION >= 1004
   gDatScriptsLoading = true;   // console.cs executes the game's data scripts
#endif
   Console->evaluate("exec(\"console.cs\");", true);
#if STARSIEGE_VERSION >= 1004
   gDatScriptsLoading = false;
#endif
   return true;
}


//----------------------------------------------------------------------------
// The whole frame is: startFrame; when a saved game is loaded
// and the frame clock jumped more than 0.1 s past the previous frame's time, the clock is pulled
// back to previous + 0.1 (forceSetTime, frame also set); advanceToTime with the frame time;
// render; endFrame.  Nothing else runs here:
// the net send/receive happens inside each world's manager advance, from the two events
// SimWorld::advanceToTime posts when the time changed, and input is processed by
// the render's frame-end notify.  The Tribes driver this replaces is gone.
//@WRITTEN 0x00402074 ESMain::onIdle
void ESMain::onIdle()
{
   double lastTime = game->getTime();
   game->startFrame();
   double frameTime = game->getTime();

   bool slipped = gCampaignRoster.saveGameLoaded && lastTime + gSSSimStep < frameTime;
   if(slipped)
   {
      frameTime = lastTime + gSSSimStep;
      game->forceSetTime(frameTime, true);
   }

   game->advanceToTime(frameTime);
   game->render();
   game->endFrame();
}


//----------------------------------------------------------------------------

//@WRITTEN 0x0040211c ESMain::onExit
void ESMain::onExit()
{
   stopCurrentSfx();
   flushMissionBrief();
   resolveCurrentMissionPath(SimGame::get()->getManager(SimGame::CLIENT));
   freeCachedBitmapTable();
   SimGui::destroyHudPreviewLighting();
   delete game;
   game = 0;
   freeGridPolyStore();
   CloseHandle(hSem);
}


static bool lastForeground = true;

//---------------------------------------------------------------------------------------------
// ESMain::messageLoop.  It replaces
// GWMain::messageLoop: no checkFocus test, a "$CmdLineServer" branch that sleeps whatever the focus, and on a
// change of the app-active flag the redbook playlist is saved or restored.
//---------------------------------------------------------------------------------------------
extern CDAudio *getRedbookDevice();

//@WRITTEN 0x00402170 ESMain::messageLoop
int ESMain::messageLoop()
{
   while( processMessage() )
   {
      if( Console->getBoolVariable( "$CmdLineServer", false ) )
         MsgWaitForMultipleObjects( 0, NULL, false, nonfocusTimeout, QS_ALLINPUT );
      else
      {
         HWND window = GetForegroundWindow();
         if( window )
         {
            DWORD wndProcessId;
            GetWindowThreadProcessId( window, &wndProcessId );
            foreground = ( wndProcessId == processId );
            if( foreground != lastForeground )
            {
               lastForeground = foreground;
               CDAudio *device = getRedbookDevice();
               if( device )
                  device->saveOrRestorePlaylistOnFocus();
            }
            if( !foreground )
               MsgWaitForMultipleObjects( 0, NULL, false, nonfocusTimeout, QS_ALLINPUT );
         }
      }
      onIdle();
   }
   onExit();
   return exitCode;
}
//@ 0x0040222c
//---------------------------------------------------------------------------------------------
// Calling order.  A server world must already exist -- `newServer()` -- before this runs.  The
// original code does not check for one and neither does this: getManager(server) returns NULL when
// there is no server world, and the findObject below then faults on it.  That fault kills neither
// the process nor the frame loop and prints nothing at all; it abandons the console script
// mid-line and leaves the game running with a black screen and no telnet listener.  It reads as
// "initializeServer hangs", and was attributed to three other causes before it was measured.
//
// With newServer() first, this runs to completion and registers its 8 objects; the server manager
// then holds 28 objects and the main menu still renders.
void initializeServer()
{
   SimManager *manager = SimGame::get()->getManager( SimGame::SERVER );

   // Constructed first, registered seventh.  Deliberate: see the note at the top of the file.
   SimTagDictionary *tagDictionary = new SimTagDictionary;

   // Replace the existing timer set, if there is one.  The code casts the result of
   // findObject to SimSet* -- the cast's target type descriptor records size 0x60,
   // which is SimSet, not the 0x80 of the SSTimerSet that is about to replace it.
   SimSet *oldTimerSet = dynamic_cast<SimSet *>( manager->findObject( SimTimerSetId ) );
   if( oldTimerSet )
   {
      manager->unregisterObject( oldTimerSet );
      delete oldTimerSet;
   }

   // The timer set's period is one ulp below 1.0f/30.0f (0x3d088889).  The time-slice gates the
   // Herc, Tank and Flyer tick shims apply to the events this set delivers push 0x3d088889.
   // 0.03333333f rounds to 0x3d088888 (0.0333333313); 1.0f/30.0f rounds to 0x3d088889.
   SSTimerSet *timerSet = new SSTimerSet( 0.03333333f, SimTimerSetId );
   timerSet->setFullSetMasks( 0x40080000, 0 );
   timerSet->setDoubleSetMasks( 0x00400300, 0x22000000 );

   manager->addObject( timerSet );
   manager->addObject( tagDictionary );

   manager->addObject( new Database );
   manager->addObject( new SimConsoleScheduler );
   manager->addObject( new ForceScopeHandler );
   manager->addObject( new SimPreLoadManager );

   // Set here, between the last manager registration and the containers, exactly as in the original.
   SimExplosion::defaultFxObjectType = 0x40000000;

   // The two corners, normalised into (min, max) by Box3F's own constructor.  With these constants the
   // clamping cannot change either corner, but it is real code in the original and is reproduced
   // rather than folded away.
   Box3F box( Point3F( -1.0e10f, -1.0e10f, -1.0e10f ),      // 0xd01502f9
              Point3F(  1.0e10f,  1.0e10f,  1.0e10f ) );    // 0x501502f9

   manager->addObject( new SimPlaceContainer( box, 0x21000000, false ) );
   manager->addObject( new SimPlaceContainer( box, 0x40400100, false ) );
}

//@ 0x004024fc
//---------------------------------------------------------------------------------------------
// forceRenderSingleFrame.
//
// This is the second of the three functions that MissionLighting.cpp stubs out under
// #else // Starsiege, and it sits right after initializeServer, which
// is the first of the three: consecutive stubs in one source file.
//
// The virtual that renders is SimCanvasSet::render -- confirmed by resolving SimCanvasSet's
// vtable through its RTTI record rather than by assuming which slot render occupies.
// The code calls it through the object's own vtable with no type check, which is the same
// static_cast idiom simWorld.cpp already uses for this id.
void forceRenderSingleFrame()
{
   SimManager *manager = SimGame::get()->getManager( SimGame::CLIENT );
   if( !manager )
      return;

   SimObject *obj = manager->findObject( (SimObjectId)SimCanvasSetId );
   if( !obj )
      return;

   static_cast<SimCanvasSet *>( obj )->render();
}

#if STARSIEGE_VERSION >= 1004
// 1.004's "$hackfix::vehicleTurnEpsilon" (0.11f): no code of the image reads it.  It sits between
// ssSensorAiModule's virtual tables and the vehicle net unit's data, so ssVehicleNet.cpp defines it.
extern float ssVehicleTurnEpsilon;
#endif

//@ 0x00402524
void registerPreferences()
{
   // The original routine reloads the global Console for every addVariable call.
   Console->addVariable(0, "$pref::softwareTranslucency", CMDConsole::Bool,
                        &SimExplosion::SoftwareTranslucency);
   Console->addVariable(0, "$pref::neverDrawShadows", CMDConsole::Bool,
                        &SimPlanet::neverDrawShadows);
   Console->addVariable(0, "$pref::sceneryDetail", CMDConsole::Unit,
                        &ssSceneryDetailSet.input);
   Console->addVariable(0, "$pref::vehicleDetail", CMDConsole::Unit,
                        &ssVehicleDetailSet.input);
   Console->addVariable(0, "$pref::fxDetail", CMDConsole::Unit,
                        &ssFxDetailSet.input);
   Console->addVariable(0, "$pref::autoDetail", CMDConsole::Unit,
                        &ssPrefAutoDetail);
   Console->addVariable(0, "$pref::OpenGL::visDistCap", CMDConsole::Float,
                        &SimTerrain::PrefOpenGLVisibleDistanceCap);
   Console->addVariable(0, "$pref::backturnReversed", CMDConsole::Bool,
                        &ssPrefBackturnReversed);
   Console->addVariable(0, "$pref::canvasCursorTrapped", CMDConsole::Bool,
                        &SimGui::Canvas::canvasCursorTrapped);
#if STARSIEGE_VERSION >= 1004
   Console->addVariable(0, "$hackfix::vehicleTurnEpsilon", CMDConsole::Float,
                        &ssVehicleTurnEpsilon);
#endif
}

//@ 0x00402600
NetStats::~NetStats()
{
}


//------------------------------------------------------------------------------
// The compiler-generated bodies this TU emits; none has a source body of its own:
// the implicit destructors and vtables of the plugin classes EarthSiegeGame::init news (ESFPlugin, SimShapePlugin,
// MovPlayPlugin, SkyPlugin, InteriorPlugin, HercPlugin, ChatPlugin, DatabasePlugin), EarthSiegeGame's
// destructor and adjustors,
// and the vector instances for Box2F, SimCanvas*, SimMovement::MovementState, SSOrderEntry,
// VectorPtr<SimObject*>, <SimNetObject*>, <ActionName*>.

